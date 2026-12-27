/* Live AirPods, a signal-activated monitor for a dedicated BlackHole 2ch bus.
   No speaker fallback or forced connection. The built-in mic preference is opt-in. */
#include "audio.h"
#include "bus.h"
#include "clock_buffer.h"
#include "front.h"
#include "voice.h"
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
        if(strprop(ps[i],'pbid',bid,sizeof bid)&&bid[0]&&source_allowed(bid))fresh[used++]=ps[i];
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
        if(!atomic_load_explicit(&pending,memory_order_acquire)){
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
static bool capturing;
static U captureProcs[512],ncapture;
static void watch_capture(void){
    U now[512],n=ids(SYSTEM,'prs#',GLOBAL,now,512);
    if(n==ncapture&&!memcmp(now,captureProcs,n*sizeof(U)))return;
    for(U i=0;i<ncapture;i++)guard(captureProcs[i],'piri',GLOBAL,false);
    for(U i=0;i<n;i++)guard(now[i],'piri',GLOBAL,true);
    memcpy(captureProcs,now,n*sizeof(U));ncapture=n;
}
static CALLBACK(send_audio){
    silence(out);
    if(dev!=outID||!valid(out)){alert_fault();return 0;}
    if(muted)return 0;
    U n=out->b->bytes/8;
    Q stamp=nanos();
    if(lastOutput && stamp>lastOutput && (stamp-lastOutput)*outHz>1.65e9*n)sinkLate++;
    lastOutput=stamp;
    outputSize=n;
    U delivered=ring_pull(&samples,&cursor,out->b->data,n);
    backlog=(Q)cursor.ready;
    realignments=cursor.alignments;
    if(delivered<n){
        shortReads++;
        missedFrames+=n-delivered;
        if(n-delivered>longestShort)longestShort=n-delivered;
    }
    outputTicks++;
    return 0;
}
static CALLBACK(keep_clock){silence(out);return 0;}
static bool excited(Q now,Q last){
    return last&&(now<last||now-last<grace);
}
static void release_out(void){
    muted=true;
    warm=false;
    pending=false;
    stop_client(&output);stop_client(&keeper);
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
static bool open_sink(U ap,U bh){
    if(!ap||ap!=destination()||bh!=inID||source_state(bh)!=LIVE||!pending)return false;
    outID=ap;outHz=rate(ap);outputTicks=0;shortReads=0;backlog=0;realignments=0;
    U block=integer(ap,'fsiz'); if(!block||block>8192)return false;
    Q first=startFrame,head=ring_end(&samples);
    missedFrames=0;longestShort=0;sinkLate=0;lastOutput=0;bridge->sourceLate=0;
    U target=queue_goal(block,inHz,outHz,inputSize);
    if(head<first)return false;
    if(head-first>inHz/4)first=head>target?head-target:0;
    /* Prime the selected queue once. No timing changes mid-stream. */
    Q until=nanos()+32000000ULL;
    while(!done&&ring_end(&samples)-first<target&&nanos()<until)usleep(600);
    if(done||ring_end(&samples)-first<target||destination()!=ap||source_state(bh)!=LIVE||access(pauseFile,F_OK)==0||
       integer(mic_for(ap),'gone')||!private_bus(find_bus(),bh))return false;
    reader_init(&cursor,first,inHz,outHz,target);
    muted=false;
    if(start(&output,ap,send_audio))return false;
    openings++;
    /* A focused edit may retain this pair. Focus never opens it. */
    if(ap==destination())start(&keeper,ap,keep_clock);
    return true;
}
static void report(const char *state){
    static char previous[64];
    Q now=nanos();
    static bool priorWarm,priorCapture;
    if(!strcmp(previous,state)&&warm==priorWarm&&priorCapture==capturing&&(!output.dev||now-lastReport<5000000000ULL))return;
    priorWarm=warm;priorCapture=capturing;
    snprintf(previous,sizeof previous,"%s",state);
    lastReport=now;
    char tmp[PATH_MAX];
    if(!stateFile[0]||snprintf(tmp,sizeof tmp,"%s.XXXXXX",stateFile)>=(int)sizeof tmp)return;
    int fd=mkstemp(tmp);if(fd<0)return;
    double delay=(output.dev&&inHz>0&&outHz>0)?
       (1000.*backlog/inHz+1000.*(scoped(outID,'ltnc',OUTPUT)+scoped(outID,'saft',OUTPUT)+outputSize)/outHz):0;
    dprintf(fd,"%d %s\nsource=%u output=%u keep=%u inputBlocks=%llu outputBlocks=%llu underruns=%llu inputFrames=%u outputFrames=%u queued=%llu outputEstimateMs=%.2f sequence=%d realignments=%u warm=%d openings=%u missingFrames=%llu longestShort=%u shared=1 sourceLate=%u sinkLate=%u capture=%u\n",
       getpid(),state,input.dev,output.dev,keeper.dev,(unsigned long long)inputTicks,(unsigned long long)outputTicks,
       (unsigned long long)shortReads,inputSize,outputSize,(unsigned long long)backlog,delay,++sequence,(U)realignments,(int)warm,openings,(unsigned long long)missedFrames,(U)longestShort,(U)bridge->sourceLate,(U)sinkLate,(U)capturing);
    close(fd);if(rename(tmp,stateFile))unlink(tmp);
}
static int run(void){
    wake=dispatch_semaphore_create(0);
    if(!wake)return 1;
    signal(SIGINT,finish);signal(SIGTERM,finish);signal(SIGHUP,finish);
    const U keys[]={'dOut','dIn ','sOut','dev#','prs#'};
    for(U i=0;i<5;i++)guard(SYSTEM,keys[i],GLOBAL,true);
    ring_init(&samples);
    Q tick=0,lastIn=0,lastOut=0,voiceUntil=0;
    char boundApp[HR_ID_SIZE]={0};
    SourceChoice previous=sourceChoice;
    Recording rec=open_recording();rec.stopRelay=release_out;
    MicWindow choice={0};
    dirty=true;
    while(!done){
        bool refresh=atomic_exchange(&dirty,false);
        refresh_source_choice(); /* Control thread, once per pass, before any process scan. */
        if(previous.mode!=sourceChoice.mode||strcmp(previous.id,sourceChoice.id)){
            refresh=true;
            previous=sourceChoice;
        }
        U bh=source_device(),ap=destination();
        if(refresh||bh!=observedBH){watch(bh);watch_capture();}
        if(refresh||!tick||nanos()-tick>1200000000ULL)capturing=other_capture(bh,child);
        U bus=find_bus();
        char identity[HR_ID_SIZE];U writer=0;
        int state=source_owner(bh,identity,&writer);
        /* Never inherit a pending onset or warm output from a previous app. */
        if(input.dev&&state==LIVE&&strcmp(boundApp,identity))release_all();
        if(state==LIVE)strlcpy(boundApp,identity,sizeof boundApp);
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
        int waitMs=(ap&&state==BUSY)?1200:8000;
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
                warm=edit_warm(when,last,output.dev!=0,
                    !inputBusy&&live_foreground(bh,front_pid()),inputBusy);
                /* An onset may have arrived while querying NSWorkspace. */
                if(lastSound!=last)warm=false;
                else if(!warm)release_out();
            }
            if(!output.dev&&pending&&excited(nanos(),lastSound)){
                if(!open_sink(ap,bh)){release_all();report("output changed");usleep(180000);continue;}
            }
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
    const char *home=getenv("HOME");
    if(home&&home[0]=='/'&&snprintf(preference,sizeof preference,
        "%s/Library/Application Support/Headphone Relay Universal/prefer-internal-mic",home)>=(int)sizeof preference)
        preference[0]=0;
    if(!confstr(_CS_DARWIN_USER_TEMP_DIR,stateFile,sizeof stateFile)||
       strlcat(stateFile,"hr-universal-monitor.state",sizeof stateFile)>=sizeof stateFile)return 4;
    if(!confstr(_CS_DARWIN_USER_TEMP_DIR,pauseFile,sizeof pauseFile)||
       strlcat(pauseFile,"hr-universal-monitor.pause",sizeof pauseFile)>=sizeof pauseFile)return 4;
    refresh_source_choice(); /* One-shot checks below. run() refreshes on every pass. */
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
    if(!confstr(_CS_DARWIN_USER_TEMP_DIR,lock,sizeof lock)||strlcat(lock,"hr-universal-monitor.lock",sizeof lock)>=sizeof lock)return 4;
    int fd=open(lock,O_CREAT|O_RDWR|O_NOFOLLOW|O_CLOEXEC,0600);
    if(fd<0||flock(fd,LOCK_EX|LOCK_NB))return 5;
    return run();
}
#endif
