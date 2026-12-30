/* Live AirPods, a signal-activated monitor for a dedicated BlackHole 2ch bus.
   No speaker fallback or forced connection. The built-in mic preference is opt-in. */
#include "audio.h"
#include "bus.h"
#include "clock_buffer.h"
#include "cold.h"
#include "pressure.h"
#include "front.h"
#include "voice.h"
#include "recovery.h"
extern void *dispatch_semaphore_create(long);
extern long dispatch_semaphore_signal(void *);
extern long dispatch_semaphore_wait(void *,Q);
extern Q dispatch_time(Q,int64_t);

static volatile sig_atomic_t done;
static void *wake;
static _Atomic bool dirty, fault, muted;
static _Atomic Q outputTicks, backlog, shortReads;
static _Atomic U realignments;
static _Atomic U outputSize;
#include "bridge.h"
static int signalFD=-1;
static Reader cursor;
/* Set before AudioDeviceStart. Only the output callback consumes this. */
static Q attackUntil;
static Client input,output,keeper;
static U inID,outID;
static double inHz,outHz;
static const Q grace=2300000000ULL;
static char stateFile[PATH_MAX];
static char pauseFile[PATH_MAX];
static Q lastReport;
static int sequence;
static bool warm;

static _Atomic Q missedFrames;
static _Atomic U longestShort,sinkLate;
static Q lastOutput;
static U openings,watchedOutput,watchedMic,watchedInput;
static Status event(U,U,const Address*,void*);
static void listen_device(U *prior,U dev,U prop){
    if(*prior==dev)return;
    Address a={prop,GLOBAL,0};
    if(*prior)AudioObjectRemovePropertyListener(*prior,&a,event,NULL);
    if(dev)AudioObjectAddPropertyListener(dev,&a,event,NULL);
    *prior=dev;
}
static void finish(int sig){done=1;}
static Status event(U object,U count,const Address *addr,void *unused){
    if(!atomic_exchange(&dirty,true))dispatch_semaphore_signal(wake);
    return 0;
}
static void guard(U obj,U key,U scope,bool add){
    Address a={key,scope,0};
    if(add)AudioObjectAddPropertyListener(obj,&a,event,NULL);
    else AudioObjectRemovePropertyListener(obj,&a,event,NULL);
}
static U observed[128],watchCount,observedBH;
static void watch(U bh){
    if(observedBH!=bh){
        if(observedBH){guard(observedBH,'gone',GLOBAL,false);guard(observedBH,'nsrt',GLOBAL,false);}
        if(bh){guard(bh,'gone',GLOBAL,true);guard(bh,'nsrt',GLOBAL,true);}
        observedBH=bh;
    }
    U ps[512],fresh[128],n=ids(SYSTEM,'prs#',GLOBAL,ps,512),used=0;
    for(U i=0;i<n&&used<128;i++){
        char bid[256];
        if(strprop(ps[i],'pbid',bid,sizeof bid)&&!strcmp(bid,"com.ableton.live"))fresh[used++]=ps[i];
    }
    if(used==watchCount&&!memcmp(fresh,observed,used*sizeof(U)))return;
    for(U i=0;i<watchCount;i++){
        guard(observed[i],'pdv#',OUTPUT,false);guard(observed[i],'piro',GLOBAL,false);
    }
    for(U i=0;i<used;i++){
        guard(fresh[i],'pdv#',OUTPUT,true);guard(fresh[i],'piro',GLOBAL,true);
    }
    memcpy(observed,fresh,used*sizeof(U));watchCount=used;
}
static void alert_fault(void){if(!atomic_exchange(&fault,true))dispatch_semaphore_signal(wake);}
static bool signal_present(const float *f,U n){
    /* 0.00032 is about -70 dBFS peak. Only significant audio opens the radio. */
    for(U i=0;i<n*2;i++)if(fabsf(f[i])>.00032f)return true;
    return false;
}
static CALLBACK(receive){
    silence(out);
    if(dev!=inID||!valid(in)){if(signalFD>=0)bridge->invalid=true;else alert_fault();return 0;}
    U n=in->b->bytes/8;
    const float *f=in->b->data;
    Q stamp=nanos();
    if(bridge->lastInput && stamp>bridge->lastInput && (stamp-bridge->lastInput)*inHz>1.65e9*n)bridge->sourceLate++;
    bridge->lastInput=stamp;
    inputSize=n;
    Q end=ring_push(&samples,f,n);
    inputTicks++;
    if(signal_present(f,n)){
        lastSound=stamp;
        /* Pair the sound store and this load with the control thread's
           re-arm and recheck. One side must observe the other's store. */
        if(!atomic_load_explicit(&pending,memory_order_seq_cst)){
            startFrame=end-n;
            atomic_store_explicit(&pending,true,memory_order_release);
            if(signalFD>=0){char onset='o';(void)send(signalFD,&onset,1,MSG_DONTWAIT);}
            else dispatch_semaphore_signal(wake);
        }
    }
    return 0;
}
#include "source.h"
#include "recording.h"
static bool capturing,blockReference=true;
static U captureProcs[512],ncapture;
static void watch_capture(void){
    U now[512],n=ids(SYSTEM,'prs#',GLOBAL,now,512);
    if(n==ncapture&&!memcmp(now,captureProcs,n*sizeof(U)))return;
    for(U i=0;i<ncapture;i++)guard(captureProcs[i],'piri',GLOBAL,false);
    for(U i=0;i<n;i++)guard(now[i],'piri',GLOBAL,true);
    memcpy(captureProcs,now,n*sizeof(U));ncapture=n;
}
#include "reference_sink.h"
static CALLBACK(send_audio){
    silence(out);
    if(dev!=outID||!valid(out)){alert_fault();return 0;}
    if(muted)return 0;
    U n=out->b->bytes/8;
    Q stamp=nanos();
    if(lastOutput && stamp>lastOutput && (stamp-lastOutput)*outHz>1.65e9*n)sinkLate++;
    lastOutput=stamp;
    outputSize=n;
    Q cold=attackUntil;
    uint64_t origin=cold?(uint64_t)cursor.pos:0;
    Reader prior=cursor; /* read-only copy for pressure_rescue */
    U delivered=ring_pull(&samples,&cursor,out->b->data,n);
    if(cold){
        attackUntil=0;
        if(stamp<=cold&&delivered==n&&cursor.alignments==1)
            cold_rescue(&samples,&cursor,origin,out->b->data,n);
    }else if(delivered==n&&cursor.alignments!=prior.alignments)
        pressure_rescue(&samples,&prior,&cursor,out->b->data,n);
    backlog=(Q)cursor.ready;
    realignments=cursor.alignments;
    if(delivered<n){
        shortReads++;
        missedFrames+=n-delivered;
        if(n-delivered>longestShort)longestShort=n-delivered;
    }
    unsigned want=refWanted;
    if(want||refDSP.mode||refDSP.progress!=refDSP.fade){
        if(delivered<n)ref_clear(&refDSP);
        refRendered=ref_process(&refDSP,out->b->data,delivered,want);
        if(delivered<n)ref_clear(&refDSP);
    }else refRendered=0;
    outputTicks++;
    return 0;
}
static CALLBACK(keep_clock){silence(out);return 0;}
static bool excited(Q now,Q last){
    return last&&(now<last||now-last<grace);
}
/* Control thread only. A retained warm edit re-arms the existing first-onset
   wake, so the next onset sends its one nonblocking notification. Re-arm
   first, then the final lastSound check: an onset before the re-arm is seen
   here (never warm, pending as before), one after it wakes the control loop.
   Ring, reader, startFrame, clock, reserve and audio are untouched; the
   callback writes startFrame only, unused while the output stays open. */
static bool retain_edit(bool editWarm,Q last){
    if(editWarm)atomic_store(&pending,false);
    if(atomic_load(&lastSound)==last)return editWarm;
    if(editWarm)atomic_store(&pending,true);
    return false;
}
static void release_out(void){
    muted=true;
    warm=false;
    pending=false;
    bool stopped=stop_client(&output);
    if(!stop_client(&keeper)||!stopped){
        /* Either callback might still be reading shared memory. Do not
           unmap, change timing or start another output. The private monitor
           process owns both callbacks. Its login job handles restart. */
        _exit(75);
    }
    ref_disconnect();
    outID=0;
}
static void release_all(void){
    release_out();stop_source();inID=0;lastSound=0;
    pending=false;ring_init(&samples);
}
static bool open_source(U bh){
    if(source_state(bh)!=LIVE)return false;
    inID=bh;inHz=rate(bh);inputSize=0;inputTicks=0;pending=false;lastSound=0;
    return launch_source(bh);
}
static bool sink_allowed(U ap,U bh){
    return !done&&ap&&ap==destination()&&bh==inID&&pending&&source_state(bh)==LIVE&&
        access(pauseFile,F_OK)!=0&&!integer(mic_for(ap),'gone')&&private_bus(find_bus(),bh);
}
static bool open_sink(U ap,U bh){
    if(output.dev||!sink_allowed(ap,bh))return false;
    outID=ap;outHz=rate(ap);outputTicks=0;shortReads=0;backlog=0;realignments=0;
    U block=integer(ap,'fsiz'); if(!block||block>8192)return false;
    Q first=startFrame,head=ring_end(&samples);
    missedFrames=0;longestShort=0;sinkLate=0;lastOutput=0;bridge->sourceLate=0;
    U target=queue_goal(block,inHz,outHz,inputSize);
    if(head<first)return false;
    bool stale=head-first>inHz/4;
    if(stale)first=head>target?head-target:0;
    /* Register the callback as the second block arrives. Keep the existing
       32 ms fill timeout. Recheck the selected output, handoff state, mic
       and owner before starting the stream. */
    bool standard=block==512&&inputSize==512&&inHz==48000&&outHz==48000&&target==1024;
    /* Keep the native callback time budget. Later callbacks cost half
       a period of output margin, even when the ring never runs dry. */
    void *prepared=NULL;
    Q until=nanos()+32000000ULL;
    if(standard&&head-first<target){
        if(AudioDeviceCreateIOProcID(ap,send_audio,NULL,&prepared)||!prepared)return false;
    }
    while(!done&&ring_end(&samples)-first<target&&nanos()<until)usleep(600);
    if(!sink_allowed(ap,bh)||(prepared&&(inputSize!=512||integer(ap,'fsiz')!=512||
       rate(ap)!=outHz||rate(bh)!=inHz))){
        if(prepared)discard_registration(ap,prepared);
        return false;
    }
    reader_init(&cursor,first,inHz,outHz,target);
    Q onset=lastSound;
    attackUntil=standard&&!stale&&onset?onset+250000000ULL:0;
    ref_poll(ap,blockReference,true);
    muted=false;
    if(prepared){
        if(AudioDeviceStart(ap,prepared)){
            muted=true;discard_registration(ap,prepared);return false;
        }
        output=(Client){ap,prepared};
    }else if(start(&output,ap,send_audio))return false;
    openings++;
    /* A focused edit may retain this pair. Focus never opens it. */
    if(ap==destination())start(&keeper,ap,keep_clock);
    return true;
}
/* The state file may still hold a quiet (warm=1) report that the guard
   accepts. If a replacement fails, try to withdraw that report, even
   if still warm (a missed block or capture could revoke eligibility).
   Retry publication on the next control tick. */
static bool quietOnFile;
/* Separate short sounds are easy to miss between control ticks. Follow
   the last audible input timestamp, never the number of silent blocks.
   One unchanged observation with at least 90 ms of silence separates
   successive hits. Only return evidence on this play's own quiet edge. */
static bool completed_bursts(bool begin,bool clean,Q now,Q sound,Q out){
    static struct {
        Q tick,sound,in,out,first,hit;
        U count,opening,src,sink,align;
        bool gap;
    } b;
    Q in=inputTicks;
    bool format=inputSize==512&&(outputSize==512||(begin&&!out&&!outputSize))&&
        inHz==48000&&outHz==48000;
    if(!clean||!format||!input.dev||!output.dev||keeper.dev!=output.dev||
       !sound||sound>now||bridge->sourceLate||sinkLate){
        b.count=0;return false;
    }
    if(begin){
        b.count=0;
        if(warm||now-sound>250000000ULL)return false;
        b.first=b.hit=sound;b.count=1;b.gap=false;
        b.opening=openings;b.src=input.dev;b.sink=output.dev;b.align=realignments;
    }else{
        if(!b.count)return false;
        if(openings!=b.opening||input.dev!=b.src||output.dev!=b.sink||b.align!=realignments||
           now<=b.tick||now-b.tick>300000000ULL||sound<b.sound||in<=b.in||out<=b.out){
            b.count=0;return false;
        }
        if(warm){
            bool complete=b.count>=4&&b.hit-b.first>=1350000000ULL&&
                sound==b.sound&&now-sound>=2300000000ULL;
            b.count=0;return complete;
        }
        if(sound==b.sound){
            if(now-sound>=90000000ULL)b.gap=true;
        }else{
            if(b.gap){
                if(sound<=b.tick||sound-b.hit>850000000ULL){b.count=0;return false;}
                b.hit=sound;
                if(b.count<4)b.count++;
            }
            b.gap=false;
        }
    }
    b.tick=now;b.sound=sound;b.in=in;b.out=out;
    return false;
}
static void withdraw_quiet(void){
    if(quietOnFile&&stateFile[0]&&(!unlink(stateFile)||errno==ENOENT))quietOnFile=false;
}
static void report(const char *state){
    static char previous[64];
    Q now=nanos();
    static bool priorWarm,priorCapture,lastBeat,priorRecovered,priorMiss,unpublished,markedGroup;
    /* Startup misses, sampled on every control tick. The counts stay as
       they are. Read them before the blocks, so each miss seen here lies
       within those blocks. recovery.h decides. Any change of eligibility
       publishes at once, so a revocation never waits for a heartbeat. */
    static Recovery recovery;
    Q reads=shortReads,frames=missedFrames;U longest=longestShort;
    bool recovered=recovery_step(&recovery,(RecoveryTick){
        .now=now,.sound=lastSound,.in=inputTicks,.out=outputTicks,.reads=reads,.frames=frames,
        .longest=longest,.aligned=realignments,.sourceLate=bridge->sourceLate,.sinkLate=sinkLate,
        .opening=openings,.sink=output.dev,.warm=warm,
        .steady=output.dev&&keeper.dev==output.dev&&!capturing&&!strcmp(state,"playing")&&
            inputSize==512&&outputSize==512&&inHz==48000&&outHz==48000});
    /* The first miss can arrive during an otherwise unchanged quiet
       interval. Invalidate its clean report before the next heartbeat. */
    bool miss=reads||frames;
    bool same=!strcmp(previous,state)&&warm==priorWarm&&priorCapture==capturing&&
        recovered==priorRecovered&&miss==priorMiss;
    /* A late callback during the quiet confirmation may leave the short
       read count unchanged. Revoke a group immediately in that case. */
    if(markedGroup&&(bridge->sourceLate||sinkLate||inputSize!=512||outputSize!=512||
       !output.dev||keeper.dev!=output.dev))same=false;
    /* Short phrase evidence, sampled on every control tick. Count lastSound
       only as it advances between two prompt ticks with sound current at
       both and output progressing. Silence, the onset after a pause or a
       stalled reader adds nothing. A late tick, capture, short read or any
       other state voids the phrase. Only a play edge starts one, and only
       its own clean quiet edge publishes it, once. No content is kept. */
    static Q tickAt,soundAt,outAt,heard;
    static bool counting;
    Q sound=lastSound,out=outputTicks,step=now-tickAt;
    unsigned tenths=0;
    if(warm){
        if(counting&&step<=300000000ULL&&out>outAt&&output.dev&&!priorWarm&&!capturing&&!priorCapture&&
           !strcmp(previous,state)&&keeper.dev==output.dev&&inputSize==512&&outputSize==512&&!shortReads&&!missedFrames)
            tenths=heard>=5000000000ULL?50:(unsigned)(heard/100000000ULL);
        counting=false;
    }else if(output.dev&&!capturing&&!priorCapture&&!strcmp(state,"playing")&&(priorWarm||strcmp(previous,state))){
        heard=0;counting=true;
    }else if(!output.dev||capturing||strcmp(state,"playing")||step>300000000ULL||out<=outAt||shortReads||missedFrames){
        counting=false;
    }else if(counting&&sound>soundAt&&soundAt+60000000ULL>=tickAt&&sound+60000000ULL>=now){
        heard+=sound-soundAt<step?sound-soundAt:step;
    }
    bool bursts=completed_bursts(!warm&&(priorWarm||strcmp(previous,state)),
        !unpublished&&!capturing&&!priorCapture&&!miss&&!recovered&&!strcmp(state,"playing"),
        now,sound,out);
    tickAt=now;soundAt=sound;outAt=out;
    bool publish=!same||unpublished||(output.dev&&now-lastReport>=5000000000ULL);
    /* Exclusive proof after shared AirPods, for the Game Mode watcher.
       Control thread only. No callback, buffer, lock or extra file. Read
       the watcher's own exclusive facts (piro, pdv#, ppid; unknown never
       proves) on a playing edge, its debounce, every playback heartbeat,
       and while another client was seen on this opening. From then on, a
       playing report carries exclusive=0, or the serial of a run of fresh
       sound with only this monitor on the output: current and advancing at
       prompt ticks, input and output progressing, exclusive at every tick,
       for 350 ms. Silence, a stall, a late tick or another client ends the
       run. Each new run is announced once by republishing the remembered
       playing report with its serial, and an announced run that ends is
       withdrawn once with exclusive=0, both with the same sequence, fields
       and heartbeat schedule. Nothing outlives this opening but the serial.
       Second way, after the same overlap only, for separate short notes
       that never sustain that run (32 ms keys a second apart, 220 ms in
       500 ms). A note counts once: lastSound advanced since the previous
       prompt tick, the tick before that had no new sound for 60 ms, and
       only this monitor is on the output at that tick. The note itself may
       fall between ticks. From the first note every tick is read and must
       be calm: exclusive, input and output advancing, no new short read,
       missed frame or late callback, the same opening, 512 frames at
       48 kHz, playing, no warm, capture or continuous proof. Anything
       else, or a tick 1.65 s after the last sound, ends the run. The third
       note announces strike=N before exclusive=0, so an earlier watcher
       still waits. N starts nothing: a newer watcher only begins its own
       350 ms confirm. Only a later fresh note of the same run, at least
       480 ms after that write, announces N+1, which that watcher may
       confirm. Silence never confirms or extends a run. N+1 is checked
       every tick through the watcher's debounce, then withdrawn once; the
       run stays spent until it ends. A run that ends after its
       announcement is withdrawn once and consumes a serial, so N+1 only
       ever follows N within one run. Tradeoff: four separate notes over at
       least about a second, so short-note playback waits longer than
       continuous playback after another client stops. */
    static struct {Q at,sound,in,out,heard,probed,until,faults,said;U sink,opening,serial,hits,pend,show,shown;
        bool seen,other,base,proven,owed,announced,hush;} ov;
    bool fresh=output.dev!=ov.sink||openings!=ov.opening;
    if(fresh){
        U serial=ov.pend?(ov.serial<999999999u?ov.serial+1:1):ov.serial;
        memset(&ov,0,sizeof ov);ov.serial=serial;ov.sink=output.dev;ov.opening=openings;
    }
    bool sounding=output.dev&&!warm&&!strcmp(state,"playing");
    bool even=sounding&&keeper.dev==output.dev&&!capturing&&inputSize==512&&outputSize==512&&inHz==48000&&outHz==48000;
    bool current=sound&&sound+60000000ULL>=now;
    /* Too long without sound since the last tick ends a run of notes. */
    if(ov.hits&&ov.sound+1650000000ULL<now){
        if(ov.pend)ov.serial=ov.serial<999999999u?ov.serial+1:1;
        ov.hits=ov.pend=ov.show=0;ov.said=0;
    }
    bool spent=ov.pend&&!ov.show; /* confirmed and past the debounce */
    int sole=-2; /* -2 not read, -1 unknown, 0 another client, 1 only this monitor */
    if(sounding&&(fresh||publish||ov.owed||now<ov.until||
       (ov.seen&&!ov.proven&&current&&even&&(!ov.other||now-ov.probed>=240000000ULL))||
       (ov.seen&&!ov.proven&&even&&!spent&&(ov.hits||(ov.hush&&sound>ov.sound))))){
        U ps[512],n=ids(SYSTEM,'prs#',GLOBAL,ps,512);
        bool mine=false,other=false,unsure=!n;
        for(U i=0;i<n&&!other;i++){
            U active=0,devs[128],m;
            if(get(ps[i],'piro',GLOBAL,&active,sizeof active)!=sizeof active){unsure=true;continue;}
            if(!active)continue;
            if(!(m=ids(ps[i],'pdv#',OUTPUT,devs,128))){unsure=true;continue;}
            for(U j=0;j<m;j++)if(devs[j]==output.dev){
                if(integer(ps[i],'ppid')==(U)getpid())mine=true;else other=true;
                break;
            }
        }
        sole=other?0:mine&&!unsure?1:-1;
        ov.probed=now;ov.other=sole!=1;
        if(!sole)ov.seen=true;
    }
    if(!ov.seen||!even){ov.base=ov.proven=ov.owed=false;ov.heard=0;}
    else if(ov.base&&now>ov.at&&now-ov.at<=300000000ULL&&inputTicks>ov.in&&out>ov.out&&
            sound>ov.sound&&ov.sound+60000000ULL>=ov.at&&current&&(sole==1||(sole==-2&&ov.proven))){
        ov.heard+=sound-ov.sound<now-ov.at?sound-ov.sound:now-ov.at;
        if(!ov.proven&&ov.heard>=350000000ULL){
            ov.proven=ov.owed=true;ov.serial=ov.serial<999999999u?ov.serial+1:1;
            ov.until=now+480000000ULL;
        }
    }else{ov.base=current&&sole==1;ov.heard=0;ov.proven=ov.owed=false;}
    /* Separate notes. Read every tick from the first note until spent. */
    Q faults=shortReads+missedFrames+bridge->sourceLate+sinkLate;
    bool calm=ov.seen&&even&&!ov.proven&&!ov.owed&&now>ov.at&&now-ov.at<=300000000ULL&&
        sound>=ov.sound&&sound<=now&&
        inputTicks>ov.in&&out>ov.out&&faults==ov.faults&&
        (sole==1||(sole==-2&&(!ov.hits||spent)));
    if(!calm){
        if(ov.pend)ov.serial=ov.serial<999999999u?ov.serial+1:1;
        ov.hits=ov.pend=ov.show=0;ov.said=0;ov.hush=false;
    }else if(sound>ov.sound&&sound>ov.at&&ov.hush&&(sole==1||spent)){
        ov.hush=false;
        if(ov.hits<3)ov.hits++;
        if(ov.hits==3&&!ov.pend){ov.serial=ov.serial<999999999u?ov.serial+1:1;ov.pend=ov.show=ov.serial;}
        else if(ov.pend&&ov.show==ov.pend&&ov.said&&now-ov.said>=480000000ULL&&ov.serial==ov.pend)
            ov.show=ov.serial=ov.serial<999999999u?ov.serial+1:1;
    }else if(sound>ov.sound)ov.hush=false; /* the same sound goes on */
    else if(!current)ov.hush=true;
    /* The confirm was written and checked through the debounce. */
    if(ov.pend&&ov.show&&ov.show!=ov.pend&&ov.shown==ov.show&&now>=ov.until)ov.show=0;
    ov.at=now;ov.sound=sound;ov.in=inputTicks;ov.out=out;ov.faults=faults;
    /* The last published playing report, without the mark. */
    static char copy[768];static int split;static U copySink,copyOpening;
    char mark[48]="";
    bool proof=false,marked=false,group=false;
    if(!publish){
        /* The watcher still needs 350 ms to confirm. Withdraw an
           announced run on the first invalid tick, including silence
           during that wait. Keep the original heartbeat unchanged. A
           strike announcement, its confirm or withdrawal goes the same way. */
        proof=ov.owed&&sole==1;
        if(!proof&&ov.show==ov.shown&&(!ov.announced||ov.proven))return;
        if(!copySink||copySink!=output.dev||copyOpening!=openings)return;
        marked=true;
    }else{
        /* A quiet edge can replace a normal heartbeat between two panel polls.
           Only attest to the immediately preceding clean playback heartbeat.
           Any change of state, capture, or warm status clears that history. */
        bool priorBeat=!unpublished&&warm&&!priorWarm&&!capturing&&lastBeat;
        lastBeat=same&&!unpublished&&output.dev&&!warm&&!capturing&&keeper.dev==output.dev&&
            inputSize==512&&outputSize==512&&!shortReads&&!missedFrames;
        priorWarm=warm;priorCapture=capturing;priorRecovered=recovered;priorMiss=miss;
        snprintf(previous,sizeof previous,"%s",state);
        lastReport=now;
        /* Retry an unpublished edge on the next control tick, including
           revoked evidence. The sequence gap prevents joining across it. */
        unpublished=true;
        sequence++;
        double delay=(output.dev&&inHz>0&&outHz>0)?
           (1000.*backlog/inHz+1000.*(scoped(outID,'ltnc',OUTPUT)+scoped(outID,'saft',OUTPUT)+outputSize)/outHz):0;
        char phrase[16]=""; /* machine-only, omitted unless this quiet edge ends a clean phrase */
        if(tenths>=14)snprintf(phrase,sizeof phrase," phrase=%u",tenths);
        else if(bursts&&!priorBeat&&!shortReads&&!missedFrames){
            snprintf(phrase,sizeof phrase," bursts=1");group=true;
        }
        /* The counts this tick judged. The live counts below must still match. */
        char evidence[64]="";
        if(recovered)snprintf(evidence,sizeof evidence," recovered=%llu/%llu/%u",
           (unsigned long long)reads,(unsigned long long)frames,(U)longest);
        copySink=0;
        split=snprintf(copy,sizeof copy,"%d %s\nsource=%u output=%u keep=%u inputBlocks=%llu outputBlocks=%llu underruns=%llu inputFrames=%u outputFrames=%u queued=%llu outputEstimateMs=%.2f sequence=%d realignments=%u warm=%d openings=%u missingFrames=%llu longestShort=%u",
           getpid(),state,input.dev,output.dev,keeper.dev,(unsigned long long)inputTicks,(unsigned long long)outputTicks,
           (unsigned long long)shortReads,inputSize,outputSize,(unsigned long long)backlog,delay,sequence,(U)realignments,(int)warm,openings,(unsigned long long)missedFrames,(U)longestShort);
        int rest=split>0&&split<(int)sizeof copy?snprintf(copy+split,sizeof copy-split," shared=1 sourceLate=%u sinkLate=%u priorBeat=%u%s%s capture=%u\n",
           (U)bridge->sourceLate,(U)sinkLate,(U)priorBeat,phrase,evidence,(U)capturing):-1;
        if(rest<=0||rest>=(int)sizeof copy-split){withdraw_quiet();return;}
        if(sounding){
            copySink=output.dev;copyOpening=openings;
            if(!same)ov.until=now+480000000ULL; /* the watcher's debounce */
            if(ov.seen){proof=ov.proven&&sole==1;marked=true;}
        }
    }
    /* strike=, only ever directly before exclusive=0 */
    U strike=marked&&!proof?ov.show:0;
    if(marked){
        int at=strike?snprintf(mark,sizeof mark," strike=%u",strike):0;
        snprintf(mark+at,sizeof mark-at," exclusive=%u",proof?ov.serial:0);
    }
    char tmp[PATH_MAX];
    if(!stateFile[0]||snprintf(tmp,sizeof tmp,"%s.XXXXXX",stateFile)>=(int)sizeof tmp){withdraw_quiet();return;}
    int fd=mkstemp(tmp);if(fd<0){withdraw_quiet();return;}
    int wrote=dprintf(fd,"%.*s%s%s",split,copy,mark,copy+split);
    int closed=close(fd);
    if(wrote<0||(size_t)wrote!=strlen(copy)+strlen(mark)||closed||rename(tmp,stateFile)){unlink(tmp);withdraw_quiet();return;}
    quietOnFile=warm; /* a marked rewrite only ever carries a playing report */
    ov.announced=proof;
    if(publish){unpublished=false;markedGroup=group;}
    /* Announced. Keep checking through the watcher's own 350 ms confirm. */
    if(proof&&ov.owed){ov.owed=false;ov.until=now+480000000ULL;}
    /* A written strike=N dates its confirm. A written N+1 is checked the same way. */
    if(strike&&strike!=ov.shown){if(strike==ov.pend)ov.said=now;else ov.until=now+480000000ULL;}
    ov.shown=strike;
}
static int run(void){
    wake=dispatch_semaphore_create(0);
    if(!wake)return 1;
    signal(SIGINT,finish);signal(SIGTERM,finish);signal(SIGHUP,finish);
    const U keys[]={'dOut','dIn ','sOut','dev#','prs#'};
    for(U i=0;i<5;i++)guard(SYSTEM,keys[i],GLOBAL,true);
    ring_init(&samples);
    Q tick=0,lastIn=0,lastOut=0,voiceUntil=0;
    Recording rec=open_recording();rec.stopRelay=release_out;
    MicWindow choice={0};
    dirty=true;
    while(!done){
        bool refresh=atomic_exchange(&dirty,false);
        U bh=source_device(),ap=destination();
        if(refresh||bh!=observedBH){watch(bh);watch_capture();}
        if(refresh||!tick||nanos()-tick>1200000000ULL)capturing=scan_capture(bh,child,&blockReference);
        U bus=find_bus();
        int state=source_state(bh);
        if(state==LIVE&&(!private_bus(bus,bh)||!integer(bus,'gone')))state=FREE;
        bool glitch=atomic_exchange(&fault,false);
        Q now=nanos();
        U pairedIn=mic_for(ap),current=integer(SYSTEM,'dIn ');
        listen_device(&watchedOutput,ap,'nsrt');
        listen_device(&watchedMic,pairedIn,'gone');
        listen_device(&watchedInput,current!=pairedIn?current:0,'gone');
        bool headsetBusy=integer(pairedIn,'gone')!=0;
        if(headsetBusy)voiceUntil=now+900000000ULL;
        bool yielding=headsetBusy||now<voiceUntil;
        if(now-tick>1200000000ULL){
            if(input.dev&&inputTicks==lastIn&&lastIn)glitch=true;
            if(output.dev&&outputTicks==lastOut&&lastOut)glitch=true;
            lastIn=inputTicks;lastOut=outputTicks;tick=now;
        }
        if(!ap&&access(pauseFile,F_OK)==0){
            int f=open(pauseFile,O_RDONLY|O_NONBLOCK|O_NOFOLLOW|O_CLOEXEC);
            if(f>=0){
                struct stat st;char b[7];
                if(!fstat(f,&st)&&S_ISREG(st.st_mode)&&st.st_nlink==1&&st.st_uid==getuid()&&
                   st.st_size==6&&read(f,b,sizeof b)==6&&!memcmp(b,"pause\n",6))unlink(pauseFile);
                close(f);
            }
        }
        bool paused=access(pauseFile,F_OK)==0;
        if(consider_mic(&choice,now,ap,state==LIVE&&!paused,pairedIn,current,yielding,prefer_internal()))
            restore_mic(ap,pairedIn);
        bool directBefore=rec.inFlight;
        if((capturing||rec.inFlight||rec.attempted)&&follow_recording(&rec,now,bus,bh,ap,state==LIVE,
             !paused&&!yielding&&!done,capturing&&active_capture(),child)){
            if(input.dev||output.dev||keeper.dev)release_all();
            report(rec.settled?"recording direct":rec.deadline?"connecting recording":"check recording route");
            if(!done)dispatch_semaphore_wait(wake,dispatch_time(0,150000000));
            continue;
        }
        if(directBefore){dirty=true;continue;}
        if(glitch||!ap||paused||yielding||state!=LIVE||(input.dev&&(bh!=inID||rate(bh)!=inHz))||
            (output.dev&&(outID!=ap||outHz!=rate(ap)))){
            if(input.dev||output.dev||keeper.dev)release_all();
        }
        int waitMs=8000;
        if(glitch){report("retrying");usleep(600000);continue;}
        if(paused){report("paused for handoff");waitMs=500;}
        else if(yielding){report("yielding to headset microphone");waitMs=200;}
        else if(!ap)report("awaiting stereo AirPods");
        else if(state!=LIVE)report(state==FREE?"awaiting Live":state==BUSY?"shared bus blocked":"check BlackHole");
        else{
            if(!input.dev&&!open_source(bh)){release_all();report("virtual input unavailable");usleep(800000);continue;}
            Q when=nanos(),last=lastSound;
            bool inputBusy=integer(current,'gone')&&current!=bh;
            bool checkEdit=output.dev&&quiet_for(when,last,inputBusy?220000000ULL:grace);
            warm=false;
            if(checkEdit){
                bool edit=edit_warm(when,last,output.dev!=0,
                    !inputBusy&&live_foreground(bh,front_pid()),inputBusy);
                /* An onset may have arrived while querying NSWorkspace. */
                warm=retain_edit(edit,last);
                if(!edit&&lastSound==last)release_out();
            }
            if(!output.dev&&pending&&excited(nanos(),lastSound)){
                if(!open_sink(ap,bh)){
                    release_all();report("output changed");usleep(180000);continue;
                }
            }
            if(output.dev)ref_poll(output.dev,blockReference,false);
            report(output.dev?"playing":"idle, AirPods released");
            waitMs=output.dev?120:1200;
        }
        if(!done)dispatch_semaphore_wait(wake,dispatch_time(0,(int64_t)waitMs*1000000));
    }
    release_all();
    bool restored=shutdown_recording(&rec);
    if(rec.dir>=0)close(rec.dir);
    report(restored?"off":"check recording route");return restored?0:6;
}
#ifndef UNIT_TEST
int main(int argc,char **argv){
    if(!load_audio())return 2;
    if(argc==2&&!strcmp(argv[1],"--check-removal"))return removal_check();
    if(argc==2&&!strcmp(argv[1],"--create-output"))return manage_bus(false);
    if(argc==2&&!strcmp(argv[1],"--remove-output"))return manage_bus(true);
    if(argc==2&&!strcmp(argv[1],"--virtual-source"))return read_virtual();
    umask(077);
    size_t dirLen=confstr(_CS_DARWIN_USER_TEMP_DIR,refDir,sizeof refDir);
    if(!dirLen||dirLen>sizeof refDir)refDir[0]=0;
    const char *home=getenv("HOME");
    if(home&&home[0]=='/'&&snprintf(preference,sizeof preference,
        "%s/Library/Application Support/Live AirPods/prefer-internal-mic",home)>=(int)sizeof preference)
        preference[0]=0;
    if(!confstr(_CS_DARWIN_USER_TEMP_DIR,stateFile,sizeof stateFile)||
       strlcat(stateFile,"live-airpods-monitor.state",sizeof stateFile)>=sizeof stateFile)return 4;
    if(!confstr(_CS_DARWIN_USER_TEMP_DIR,pauseFile,sizeof pauseFile)||
       strlcat(pauseFile,"live-airpods-monitor.pause",sizeof pauseFile)>=sizeof pauseFile)return 4;
    if(argc==2&&!strcmp(argv[1],"--test-reader")){
        U bh=source_device();
        if(!private_bus(find_bus(),bh)||source_state(bh)!=LIVE)return 9;
        wake=dispatch_semaphore_create(0);
        ring_init(&samples);
        if(!open_source(bh))return 8;
        usleep(3600000);
        Q blocks=inputTicks;U frames=inputSize;
        release_all();
        printf("Virtual reader blocks %llu frames %u fault %d, no physical outputs\n",(unsigned long long)blocks,frames,(int)fault);
        return blocks&&!fault?0:1;
    }
    if(argc==2&&!strcmp(argv[1],"--check")){
        U bh=source_device(),ap=destination();
        printf("BlackHole=%u state=%d AirPods=%u stereo=%s Hz=%.0f device_ms=%.2f\n",bh,source_state(bh),ap,ap?"yes":"no",rate(ap),ap?scoped(ap,'ltnc',OUTPUT)*1000./rate(ap):0);
        return (bh&&source_state(bh)!=UNSAFE)?0:3;
    }
    if(argc==2&&!strcmp(argv[1],"--probe-virtual")){
        U bh=source_device();
        if(!bh||source_state(bh)!=FREE||integer(bh,'gone'))return 6;
        wake=dispatch_semaphore_create(0);
        ring_init(&samples);
        inID=bh;
        int rc=start(&input,bh,receive);
        usleep(650000);stop_client(&input);
        printf("Virtual device status %d, input blocks %llu, block size %u, invalid %u\n",rc,(unsigned long long)inputTicks,inputSize,(U)fault);
        return (rc||!inputTicks||fault)?7:0;
    }
    if(argc!=1)return 2;
    char lock[PATH_MAX];
    if(!confstr(_CS_DARWIN_USER_TEMP_DIR,lock,sizeof lock)||strlcat(lock,"live-airpods-monitor.lock",sizeof lock)>=sizeof lock)return 4;
    int fd=open(lock,O_CREAT|O_RDWR|O_NOFOLLOW|O_CLOEXEC,0600);
    if(fd<0||flock(fd,LOCK_EX|LOCK_NB))return 5;
    return run();
}
#endif
