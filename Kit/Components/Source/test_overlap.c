/* Exclusive proof after shared AirPods. The actual status writer on a
   simulated clock and a fake Core Audio process graph. No device I/O. */
#undef NDEBUG
#include <assert.h>
#include "audio.h"
static Q virtualTime;
static Q simulation_time(void){return virtualTime;}
#define nanos() simulation_time()
#define UNIT_TEST 1
static int failNext,published;
static char shown[1024]; /* the last published report */
static int simulate_publish(const char *src,const char *dst){
    if(failNext){failNext=0;return -1;}
    FILE *f=fopen(src,"r");assert(f);
    size_t n=fread(shown,1,sizeof shown-1,f);shown[n]=0;
    assert(n>0&&!fclose(f));
    published++;
    return rename(src,dst);
}
#define rename simulate_publish
#include "handoff.c"
#undef rename
#include "automatic.h"

/* This monitor, a browser on the same AirPods, Live on BlackHole, and a
   process whose state cannot be read. */
enum {MONITOR=201,BROWSER=202,ENGINE=203,ODD=204};
static bool browser,odd,hidden,stalled;
static U probes;
static Status sizes(U o,const Address *a,U q,const void *p,U *len){
    if(o==SYSTEM&&a->key=='prs#'){probes++;*len=(odd?4:3)*sizeof(U);return 0;}
    if(o>=MONITOR&&o<=ENGINE&&a->key=='pdv#'&&a->scope==OUTPUT){*len=sizeof(U);return 0;}
    return -1;
}
static Status values(U o,const Address *a,U q,const void *p,U *len,void *v){
    U k=a->key,*w=v;
    if(o==103&&a->scope==OUTPUT&&(k=='ltnc'||k=='saft')&&*len==4){*w=k=='ltnc'?7680:0;return 0;}
    if(o==SYSTEM&&k=='prs#'){U ps[]={MONITOR,BROWSER,ENGINE,ODD};assert(*len<=sizeof ps);memcpy(v,ps,*len);return 0;}
    if(*len!=4||o<MONITOR||o>ENGINE)return -1;
    if(k=='piro'){*w=o==MONITOR?!hidden:o==BROWSER?browser:1;return 0;}
    if(k=='pdv#'){*w=o==ENGINE?102:103;return 0;}
    if(k=='ppid'){*w=o==MONITOR?(U)getpid():o+1000;return 0;}
    return -1;
}
/* The mark of the last published report, -1 without one. */
static long tag(void){
    const char *m=strstr(shown," exclusive=");
    if(!m)return -1;
    assert(!strstr(m+1," exclusive=")&&strstr(shown,"\nsource=")<m);
    char *end;long v=strtol(m+11,&end,10);
    assert(!strncmp(end," shared=1 ",10));
    return v;
}
static void tick(bool audible){
    virtualTime+=120000000ULL;inputTicks+=11;if(!stalled)outputTicks+=11;
    if(audible)lastSound=virtualTime;
    warm=!audible&&virtualTime-lastSound>=grace;
    report("playing");
}
static void opening(bool shared){
    output=keeper=(Client){0};warm=false;report("idle, AirPods released");
    input=(Client){102};output=keeper=(Client){103};openings++;
    inputTicks=outputTicks=0;shortReads=missedFrames=longestShort=0;
    browser=shared;odd=hidden=stalled=capturing=false;
    virtualTime+=120000000ULL;lastSound=virtualTime;warm=false;
    report("playing");
}
/* Ticks to the first published proof, or -1 within the limit. */
static int until_proof(bool audible,int limit){
    for(int i=1;i<=limit;i++){
        int before=published;tick(audible);
        if(published!=before&&tag()>0)return i;
    }
    return -1;
}
/* The strike mark of the last published report, -1 without one. Only
   ever directly before exclusive=0 shared=1. */
static long strike_tag(void){
    const char *m=strstr(shown," strike=");
    if(!m)return -1;
    assert(!strstr(m+1," strike=")&&strstr(shown,"\nsource=")<m);
    char *end;long v=strtol(m+8,&end,10);
    assert(v>0&&v<=999999999L&&!strncmp(end," exclusive=0 shared=1 ",22));
    return v;
}
/* Short notes, w ms every p ms from origin, none from cutoff, read by a
   control tick step ms on. lastSound is the end of the latest note,
   usually between two ticks. */
static Q origin,cutoff;
static void note_tick(Q step,Q p,Q w){
    virtualTime+=step*1000000ULL;inputTicks+=11;if(!stalled)outputTicks+=11;
    Q last=virtualTime<cutoff?virtualTime:cutoff-1,span=p*1000000ULL;
    if(last>=origin){
        Q end=origin+(last-origin)/span*span+w*1000000ULL;
        lastSound=end<virtualTime?end:virtualTime;
    }
    warm=virtualTime-lastSound>=grace;
    report("playing");
}
/* Ticks of the current notes to the published confirm, -1 within limit. */
static int until_confirm(Q step,Q p,Q w,int limit){
    long pend=-1;
    for(int i=1;i<=limit;i++){
        int was=published;note_tick(step,p,w);
        if(published==was)continue;
        long n=strike_tag();
        if(n>0&&pend<0)pend=n;
        else if(n>0&&n==pend+1)return i;
    }
    return -1;
}
/* Released, then notes until the announcement. Returns its serial. */
static long strike_pending(void){
    opening(true);
    for(int i=0;i<10;i++)tick(true);
    browser=false;tick(false);
    origin=virtualTime+100000000ULL;cutoff=~0ULL;
    for(int i=0;i<40;i++){
        int was=published;note_tick(120,1000,32);
        if(published!=was&&strike_tag()>0)return strike_tag();
    }
    return -1;
}
/* Notes in the overlap, then the browser stops and the notes go on. Ms
   from the release to the confirming write, -1 within limit ms. Checks
   every published report on the way. */
static long notes_after(Q step,Q p,Q w,Q phase,Q limit){
    opening(true);
    origin=virtualTime+phase*1000000ULL;cutoff=~0ULL;
    for(int i=0;i<20;i++){note_tick(step,p,w);assert(tag()==0&&strike_tag()<0);}
    browser=false;
    Q release=virtualTime,pendAt=0;
    long pend=-1;int writes=0;
    for(Q t=0;t<limit;t+=step){
        Q before=lastSound;int was=published,seq=sequence;
        note_tick(step,p,w);
        if(published==was)continue;
        long n=strike_tag();
        assert(tag()==0);
        if(sequence==seq)writes++;
        if(n<0){assert(pend<0&&sequence!=seq);continue;}         /* heartbeats only */
        if(pend<0){pend=n;pendAt=virtualTime;assert(lastSound>before);continue;}
        if(n==pend){assert(sequence!=seq);continue;}              /* a heartbeat carries it */
        /* The next serial only, on a new note, 480 ms on, two extra writes in all. */
        assert(n==pend+1&&lastSound>before&&virtualTime-pendAt>=480000000ULL&&writes<=2);
        int heard=0;
        for(Q o=origin;o<=virtualTime;o+=p*1000000ULL)if(o+step*1000000ULL>release)heard++;
        assert(heard>=4);
        return (long)((virtualTime-release)/1000000ULL);
    }
    return -1;
}
static bool same_report(OutputReport a,OutputReport b){
    return a.pid==b.pid&&a.src==b.src&&a.sink==b.sink&&a.opening==b.opening&&a.seq==b.seq&&
        a.blocks==b.blocks&&a.warm==b.warm&&a.priorBeat==b.priorBeat&&a.phrase==b.phrase&&
        a.recovered==b.recovered&&a.missing==b.missing&&a.longest==b.longest;
}
int main(void){
    AudioObjectGetPropertyData=values;AudioObjectGetPropertyDataSize=sizes;
    virtualTime=10000000000ULL;
    inID=102;outID=103;inputSize=outputSize=512;inHz=outHz=48000;
    char dir[]="./overlap.XXXXXX";
    assert(mkdtemp(dir));
    assert(snprintf(stateFile,sizeof stateFile,"%s/status",dir)<(int)sizeof stateFile);

    /* No other client: byte for byte the earlier reports, sampled only on
       the opening, its debounce and each heartbeat. */
    opening(false);assert(tag()==-1);
    int seq=sequence;U p=probes;
    for(int i=0;i<170;i++){tick(true);assert(tag()==-1);}
    assert(sequence==seq+4&&probes-p<=8);
    puts("PASS no overlap: no mark, heartbeat schedule and sequence unchanged, 7 reads in 20 s");

    /* A browser already shares the AirPods. Every playing report says so.
       It stops at the second heartbeat. Proof within 600 ms of fresh
       exclusive sound, announced on the same report, then carried. */
    opening(true);assert(tag()==0);
    seq=sequence;
    for(int i=0;i<43;i++){tick(true);assert(tag()==0);}
    assert(sequence==seq+1);
    char canon[1024];strcpy(canon,shown);
    OutputReport before,after;assert(auto_observe(canon,&before));
    Q beat=lastReport;seq=sequence;int pub=published;
    browser=false;
    int k=until_proof(true,8);
    long serial=tag();
    assert(k>=4&&k<=5&&serial>0&&published==pub+1&&sequence==seq&&lastReport==beat);
    char expect[1024];const char *z=strstr(canon," exclusive=0 ");assert(z);
    snprintf(expect,sizeof expect,"%.*s exclusive=%ld%s",(int)(z-canon),canon,serial,z+12);
    assert(!strcmp(expect,shown));
    assert(auto_observe(shown,&after)&&same_report(before,after));
    for(int i=0;i<45&&sequence==seq;i++)tick(true);
    assert(sequence==seq+1&&tag()==serial&&published==pub+2);
    assert(lastReport-beat>=5000000000ULL&&lastReport-beat<5120000000ULL);
    puts("PASS released overlap: proof in 480-600 ms, same sequence, blocks and fields, one write, next heartbeat on time");

    /* A long overlap keeps sampling at every other tick, never writes. */
    opening(true);p=probes;pub=published;
    for(int i=0;i<84;i++){tick(true);assert(tag()==0);}
    assert(probes-p>=35&&probes-p<=48&&published==pub+2);
    puts("PASS 10 s shared: 44 bounded reads, two heartbeats only");

    /* Live stops first, then the browser. Silence never proves. */
    opening(true);
    for(int i=0;i<20;i++)tick(true);
    tick(false);browser=false;p=probes;
    for(int i=0;i<60;i++){tick(false);assert(tag()<=0&&(warm||tag()==0));}
    assert(warm&&tag()==-1&&probes-p<=1);
    puts("PASS stale grace: silence after the overlap keeps waiting, warm reports carry no mark");

    /* At most 240 ms of sound after release, then a pause within the grace.
       Only a later full run proves. */
    opening(true);
    for(int i=0;i<10;i++)tick(true);
    browser=false;
    for(int i=0;i<3;i++){tick(true);assert(tag()==0);}
    for(int i=0;i<8;i++){tick(false);assert(tag()==0);}
    assert(!warm&&until_proof(true,8)==4);
    puts("PASS a brief blip after release adds nothing; fresh sound restarts the full 350 ms");

    /* The browser returns during the proof, then during the watcher's
       confirm. Each time the next heartbeat waits, and a new run brings a
       new serial. */
    opening(true);
    for(int i=0;i<10;i++)tick(true);
    browser=false;tick(true);tick(true);browser=true;
    assert(until_proof(true,12)<0);
    browser=false;
    assert(until_proof(true,8)>0);
    long first=tag();
    browser=true;seq=sequence;
    for(int i=0;i<45&&sequence==seq;i++)tick(true);
    assert(sequence==seq+1&&tag()==0);
    browser=false;
    assert(until_proof(true,8)>0&&tag()==first+1);
    puts("PASS a returning client voids the run and the carried serial; each later run proves anew");

    /* A pause during the watcher's confirm withdraws the announcement at
       once on the same report, only once. Later fresh sound proves anew. */
    opening(true);
    for(int i=0;i<4;i++)tick(true);
    browser=false;
    assert(until_proof(true,8)>0);
    long held=tag();seq=sequence;pub=published;
    tick(true);assert(published==pub);
    tick(false);assert(published==pub+1&&tag()==0&&sequence==seq);
    tick(false);assert(published==pub+1);
    assert(until_proof(true,8)==4&&tag()==held+1&&sequence==seq);
    puts("PASS a pause after the proof withdraws it in one write, without a new sequence");

    /* Unknown state, or this monitor not yet visible, never proves. */
    opening(true);
    for(int i=0;i<4;i++)tick(true);
    browser=false;odd=true;
    assert(until_proof(true,20)<0&&tag()==0);
    odd=false;hidden=true;
    assert(until_proof(true,20)<0);
    hidden=false;
    assert(until_proof(true,8)>0);
    puts("PASS unreadable process state and an unseen own client fail closed");

    /* A late control tick, a stall or capture restart the run. */
    opening(true);
    for(int i=0;i<4;i++)tick(true);
    browser=false;tick(true);tick(true);tick(true);
    virtualTime+=300000000ULL;
    assert(until_proof(true,8)==4);
    opening(true);
    for(int i=0;i<4;i++)tick(true);
    browser=false;stalled=true;
    assert(until_proof(true,12)<0);
    stalled=false;assert(until_proof(true,8)>0);
    opening(true);
    for(int i=0;i<4;i++)tick(true);
    browser=false;capturing=true;
    assert(until_proof(true,12)<0&&tag()==0);
    capturing=false;assert(until_proof(true,8)==4);
    puts("PASS late tick, stalled output and capture each need a new 350 ms run");

    /* A failed announcement is retried on the next tick, still verified. */
    opening(true);
    for(int i=0;i<4;i++)tick(true);
    browser=false;failNext=1;pub=published;seq=sequence;
    assert(until_proof(true,10)>=5&&!failNext&&published==pub+1&&sequence==seq);
    puts("PASS a failed announcement retries once, without a new sequence");

    /* Second way. Short notes after the release, read at 120 and 125 ms
       ticks in many phases, the notes mostly between two ticks. The third
       note announces strike=N with exclusive=0, a later note 480 ms on
       announces N+1, each in one write without a new sequence. */
    const Q kinds[][2]={{1000,32},{1325,32},{500,220}};
    for(int c=0;c<3;c++)for(Q step=120;step<=125;step+=5)for(Q phase=0;phase<kinds[c][0];phase+=97){
        long ms=notes_after(step,kinds[c][0],kinds[c][1],phase,6000+4*kinds[c][0]);
        assert(ms>0&&ms<=(long)(4*kinds[c][0]+2*step));
    }
    puts("PASS separate notes after release: strike=N on the third, N+1 on a later note, 32/1000, 32/1325, 220/500 at 120-125 ms");

    /* After the confirm: N+1 is withdrawn once 480 ms on, then heartbeats
       only, exclusive=0 and no strike while the notes go on, bounded reads.
       The end of the notes writes nothing more before the quiet edge. */
    assert(notes_after(120,1000,32,300,12000)>0);
    {
        Q at=virtualTime,withdrawn=0;int extra=0;p=probes;
        for(int i=0;i<84;i++){
            int was=published,s=sequence;note_tick(120,1000,32);
            if(published==was)continue;
            assert(strike_tag()<0&&tag()==0);
            if(sequence==s){extra++;withdrawn=virtualTime;}
        }
        assert(extra==1&&withdrawn-at>=480000000ULL&&withdrawn-at<600000000ULL&&probes-p<=24);
        cutoff=virtualTime;pub=published;seq=sequence;
        for(int i=0;i<30;i++){note_tick(120,1000,32);assert(strike_tag()<0&&(sequence!=seq||published==pub));}
        assert(warm);
    }
    puts("PASS the confirm is checked through the debounce, withdrawn once, then the run stays spent");

    /* One, two or three separate notes (or one 220 ms sound) after the
       release, then silence. Never a confirm. Three announce once and are
       withdrawn once, at least 1.65 s after the last sound. */
    for(int count=1;count<=3;count++)for(Q w=32;w<=220;w+=188){
        opening(true);
        for(int i=0;i<10;i++)tick(true);
        browser=false;tick(false);
        origin=virtualTime+200000000ULL;cutoff=origin+(Q)(count-1)*1000000000ULL+1;
        long pend=-1;int extra=0;Q withdrawn=0;
        for(int i=0;i<60;i++){
            int was=published,s=sequence;
            note_tick(120,1000,w);
            if(published==was)continue;
            long n=strike_tag();
            assert(tag()<=0);
            if(sequence==s)extra++;
            if(n>0){assert(!withdrawn&&(pend<0||n==pend));pend=n;}
            else if(pend>0&&!withdrawn)withdrawn=virtualTime;
        }
        assert(warm);
        if(count<3)assert(pend<0&&!extra);
        else assert(pend>0&&withdrawn-lastSound>=1650000000ULL&&extra<=2);
    }
    puts("PASS one note, two separate blips, one brief sound or three notes then silence never confirm");

    /* Notes 1.7 s apart never add up. Old timestamps never count, even as
       they advance. Without an overlap short notes add no mark or reads. */
    opening(true);for(int i=0;i<10;i++)tick(true);browser=false;tick(false);
    origin=virtualTime+100000000ULL;cutoff=~0ULL;
    for(int i=0;i<100;i++){note_tick(120,1700,32);assert(strike_tag()<0&&tag()==0);}
    opening(true);for(int i=0;i<10;i++)tick(true);browser=false;tick(false);
    for(int i=0;i<60;i++){
        virtualTime+=120000000ULL;inputTicks+=11;outputTicks+=11;
        if(i%4==0)lastSound=virtualTime-400000000ULL;
        warm=virtualTime-lastSound>=grace;report("playing");
        assert(strike_tag()<0);
    }
    opening(false);p=probes;
    origin=virtualTime+100000000ULL;cutoff=~0ULL;
    for(int i=0;i<84;i++){note_tick(120,1000,32);assert(tag()==-1&&strike_tag()<0);}
    assert(probes-p<=8);
    puts("PASS 1.7 s gaps, old timestamps and notes without an overlap add nothing");

    /* The browser returns after the announcement: withdrawn on the next
       tick in one write. A later run needs three new notes, a new serial. */
    {
        long pend=strike_pending();assert(pend>0);
        pub=published;browser=true;
        note_tick(120,1000,32);
        assert(published==pub+1&&strike_tag()<0&&tag()==0);
        for(int i=0;i<20;i++){note_tick(120,1000,32);assert(strike_tag()<0);}
        browser=false;
        long again=-1,confirm=-1;
        for(int i=0;i<60&&confirm<0;i++){
            int was=published;note_tick(120,1000,32);
            if(published==was)continue;
            long n=strike_tag();
            if(n>0&&again<0)again=n;else if(n>0&&n!=again)confirm=n;
        }
        assert(again>=pend+2&&confirm==again+1);
    }
    /* A late tick ends an announced run at once. */
    {
        long pend=strike_pending();assert(pend>0);
        pub=published;
        note_tick(420,1000,32);
        assert(published==pub+1&&strike_tag()<0&&tag()==0);
    }
    puts("PASS a returning client or a late tick withdraws the announcement; a later run proves anew");

    /* A stalled output, capture or unreadable process state never counts
       a note. Each later run needs four fresh notes again. */
    for(int c=0;c<3;c++){
        opening(true);for(int i=0;i<10;i++)tick(true);browser=false;tick(false);
        stalled=c==0;capturing=c==1;odd=c==2;
        origin=virtualTime+100000000ULL;cutoff=~0ULL;
        for(int i=0;i<60;i++){note_tick(120,1000,32);assert(strike_tag()<0);}
        stalled=capturing=odd=false;
        int k=until_confirm(120,1000,32,60);
        assert(k>=3*1000/120&&k<=5*1000/120+2);
    }
    puts("PASS stalled output, capture and unknown state fail closed");

    /* Continuous sound after the announcement proves the original way
       and replaces the strike mark. */
    {
        long pend=strike_pending();assert(pend>0);
        /* The announcement tick already saw a fresh input 28 ms ago.
           Protect the full 350 ms from that tick, even if a separate
           initial observation isn't required for sustained playback. */
        Q confirmedFrom=virtualTime;
        assert(virtualTime>=lastSound&&virtualTime-lastSound<60000000ULL);
        int k=until_proof(true,6);
        assert(k>0&&virtualTime-confirmedFrom>=350000000ULL&&
               virtualTime-confirmedFrom<=600000000ULL&&strike_tag()<0&&tag()>pend);
    }
    /* A failed confirm write is retried on the next tick, still read. */
    {
        long pend=strike_pending();assert(pend>0);
        Q span=1000000000ULL,next=origin+((virtualTime-origin)/span+1)*span;
        while(virtualTime+120000000ULL<next){
            int was=published;note_tick(120,1000,32);
            assert(published==was||strike_tag()==pend);
        }
        failNext=1;pub=published;
        note_tick(120,1000,32);
        assert(!failNext&&published==pub);
        note_tick(120,1000,32);
        assert(published==pub+1&&strike_tag()==pend+1&&tag()==0);
    }
    puts("PASS continuous proof replaces the strike mark; a failed confirm retries once");

    /* A new opening forgets the overlap. */
    opening(false);assert(tag()==-1);
    for(int i=0;i<45;i++){tick(true);assert(tag()==-1);}
    puts("PASS a later opening without another client reports as before");

    assert(!unlink(stateFile)&&!rmdir(dir));
    return 0;
}
