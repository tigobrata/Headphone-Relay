/* No hardware calls and no user folders. Real receipt, Core Foundation
   compositions and route policy against a fake Core Audio graph in a
   temporary folder. No permissions or Xcode needed. */
#include "direct_route.h"
#undef NDEBUG
#include <assert.h>

enum { BUS=2, BH, PODS, MIC, SPEAKER, LIVE_APP, READER, OTHER, LIVE2, STREAM, WARM, THIRD };
static int member,pending,lag;          /* member: 0 BlackHole, 1 AirPods, 2 foreign */
static bool warmWriter,badWriter;
static bool reverseLive,partnerMic,partnerGap,partnerMulti,thirdLive;
static U partnerTarget,partnerPid;
static bool failWrite,noList,stalled,busGap,busMissing,liveOn,liveIn,liveListed,liveTwo,liveOnBus,
            readerIn,readerOut,otherIn,otherOut,replayd,micBusy,podsBusy,hfp;
static U recordInput;
static bool speakerBusy,missingInputState,mixedOutput;
static U effectsTarget,moveOnRead,outputQueries;
static U selected,inputDefault,liveTarget,fsizBus,fsizPods,writes,readerPid;
static double ratePods,rateBus,rateBH;
static const char *pods="mock:output";
static Q now;
static char path[PATH_MAX];
static int folder=-1;

static Obj xml(const char *text){
    Obj data=makeData(NULL,text,(long)strlen(text));assert(data);
    Obj value=parse(NULL,data,0,NULL,NULL);CFRelease(data);assert(value);
    return value;
}
static Obj text(const char *s){char b[512];snprintf(b,sizeof b,"<string>%s</string>",s);return xml(b);}
static Obj list_of(const char *s){char b[512];snprintf(b,sizeof b,"<array><string>%s</string></array>",s);return xml(b);}
static const char *member_uid(int m){return m==0?BH_UID:m==1?pods:"BuiltInSpeakerDevice";}
static U member_dev(int m){return m==0?BH:m==1?PODS:SPEAKER;}

static Status graph(U d,const Address *a,U q,const void *ignored,U *size,void *out){
#define BYTES(p,n) do{if(out){assert(*size>=(n));memcpy(out,p,n);}*size=(n);return 0;}while(0)
#define UINT(v) do{U value_=(v);BYTES(&value_,sizeof value_);}while(0)
#define OBJECT(v) do{Obj value_=(v);BYTES(&value_,sizeof value_);}while(0)
    switch(a->key){
    case 'dOut':UINT(selected);
    case 'dIn ':UINT(inputDefault);
    case 'sOut':UINT(effectsTarget);
    case 'prs#':{
        if(noList)return -1;
        U procs[6],n=0;
        if(liveTwo&&reverseLive)procs[n++]=LIVE2;
        if(liveListed)procs[n++]=LIVE_APP;
        procs[n++]=READER;procs[n++]=OTHER;
        if(liveTwo&&!reverseLive)procs[n++]=LIVE2;
        if(thirdLive)procs[n++]=THIRD;
        if(warmWriter)procs[n++]=WARM;
        BYTES(procs,n*sizeof(U));
    }
    case 'dev#':{
        U devs[]={BUS,BH,PODS,MIC,SPEAKER};
        if(busMissing)BYTES(devs+1,4*sizeof(U));
        BYTES(devs,sizeof devs);
    }
    case 'piri':
        if(d==OTHER&&missingInputState)return -1;
        UINT(d==LIVE_APP?liveIn:d==LIVE2?partnerMic:d==READER?readerIn:d==OTHER?(otherIn||replayd):0);
    case 'piro':UINT(d==LIVE_APP?liveOn:d==READER?readerOut:d==OTHER?otherOut:(d==LIVE2||d==WARM||d==THIRD));
    case 'ppid':UINT(d==READER?readerPid:d==LIVE2?partnerPid:100000+d);
    case 'pbid':
        if(d==LIVE_APP||d==LIVE2||d==THIRD)OBJECT(text("com.ableton.live"));
        if(d==READER||d==WARM)OBJECT(text("local.live-airpods-stereo"));
        if(d==OTHER)OBJECT(text(replayd?"com.apple.replayd":"com.example.player"));
        return -1;
    case 'pdv#':
        if(d==LIVE_APP&&a->scope==OUTPUT&&liveOn&&!stalled){
            if(liveOnBus){U two[]={BUS,BH};BYTES(two,sizeof two);}
            UINT(liveTarget?liveTarget:member_dev(member));
        }
        if(d==LIVE_APP&&a->scope==INPUT&&liveIn)UINT(MIC);
        if(d==THIRD&&a->scope==OUTPUT)UINT(member_dev(member));
        if(d==LIVE2&&a->scope==INPUT&&partnerMic)UINT(MIC);
        if(d==LIVE2&&a->scope==OUTPUT&&!partnerGap){
            if(partnerMulti){U two[]={member_dev(member),member_dev(member)};BYTES(two,sizeof two);}
            UINT(partnerTarget?partnerTarget:member_dev(member));
        }
        if(d==WARM&&a->scope==OUTPUT)UINT(badWriter?SPEAKER:PODS);
        if(d==READER&&a->scope==INPUT&&readerIn)UINT(BH);
        if(d==READER&&a->scope==OUTPUT&&readerOut)UINT(PODS);
        if(d==OTHER&&a->scope==OUTPUT&&otherOut&&mixedOutput){
            U two[]={SPEAKER,PODS};BYTES(two,sizeof two);
        }
        if(d==OTHER&&a->scope==OUTPUT&&otherOut&&out&&moveOnRead&&++outputQueries>=moveOnRead)UINT(PODS);
        if(d==OTHER&&a->scope==OUTPUT&&otherOut)UINT(SPEAKER);
        if(d==OTHER&&a->scope==INPUT&&(otherIn||replayd))UINT(recordInput?recordInput:MIC);
        return -1;
    case 'uid ':
        if(d==BUS)OBJECT(text(BUS_ID));
        if(d==BH)OBJECT(text(BH_UID));
        if(d==PODS)OBJECT(text(pods));
        if(d==MIC)OBJECT(text("mock:input"));
        if(d==SPEAKER)OBJECT(text("BuiltInSpeakerDevice"));
        return -1;
    case 'lnam':
        if(d==BUS)OBJECT(text("Live AirPods"));
        if(d==PODS||d==MIC)OBJECT(text("AirPods"));
        if(d==BH)OBJECT(text("BlackHole 2ch"));
        if(d==SPEAKER)OBJECT(text("MacBook Speakers"));
        return -1;
    case 'tran':UINT(d==BUS?'grup':d==BH?'virt':d==SPEAKER?'bltn':'blue');
    case 'livn':UINT(1);
    case 'gone':UINT(d==BUS?liveOn:d==BH?((member==0&&liveOn)||readerIn):
                     d==PODS?((member==1&&liveOn)||podsBusy):d==MIC?micBusy:
                     d==SPEAKER&&(speakerBusy||(member==2&&liveOn)));
    case 'nsrt':{double v=d==PODS?ratePods:d==BUS?rateBus:d==BH?rateBH:48000;BYTES(&v,sizeof v);}
    case 'fsiz':UINT(d==BUS?fsizBus:d==PODS?fsizPods:512);
    case 'stm#':
        if(a->scope==OUTPUT&&d!=MIC)UINT(STREAM);
        if(a->scope==INPUT&&(d==BH||d==MIC||(d==PODS&&hfp)))UINT(STREAM);
        return -1;
    case 'sfmt':{Format f={.rate=48000,.id='lpcm',.flags=1,.frameBytes=8,.bits=32,.channels=2};BYTES(&f,sizeof f);}
    case 'agrp':if(d!=BUS||busGap)return -1;UINT(member_dev(member));
    case 'grup':
        if(d!=BUS||busGap)return -1;
        /* An accepted composition becomes visible after `lag` reads. */
        if(out&&pending>=0){if(lag)lag--;else{member=pending;pending=-1;}}
        OBJECT(list_of(member_uid(member)));
    case 'acom':if(d!=BUS||busGap)return -1;OBJECT(composition(member_uid(member),member==0));
    default:return -1;
    }
#undef OBJECT
#undef UINT
#undef BYTES
}
static Status size_of(U d,const Address *a,U q,const void *p,U *size){return graph(d,a,q,p,size,NULL);}
static Status change(U d,const Address *a,U q,const void *p,U size,const void *data){
    assert(d==BUS&&a->key=='acom'&&a->scope==GLOBAL&&size==sizeof(Obj));
    Obj toPods=composition(pods,false),toBH=composition(BH_UID,false);
    Obj value=*(Obj const*)data;
    int target=eq(value,toPods)?1:eq(value,toBH)?0:-1;
    CFRelease(toPods);CFRelease(toBH);
    assert(target>=0&&member!=2);
    if(failWrite)return -1;
    writes++;
    if(lag)pending=target;else member=target;
    return 0;
}
static Q clock_now(void){return now;}
static int open_folder(void){return open(path,O_DIRECTORY|O_RDONLY|O_NOFOLLOW|O_CLOEXEC);}
static int no_folder(void){return -1;}
static bool exists(const char *name){struct stat s;return !fstatat(folder,name,&s,AT_SYMLINK_NOFOLLOW);}
static bool locked_elsewhere(void){
    int other=open(path,O_DIRECTORY|O_RDONLY|O_CLOEXEC);assert(other>=0);
    bool busy=flock(other,LOCK_EX|LOCK_NB)!=0;
    if(!busy)flock(other,LOCK_UN);
    close(other);return busy;
}
static void baseline(void){
    speakerBusy=missingInputState=mixedOutput=false;
    effectsTarget=SPEAKER;moveOnRead=outputQueries=0;
    warmWriter=badWriter=reverseLive=partnerMic=partnerGap=partnerMulti=thirdLive=false;
    partnerTarget=0;partnerPid=100000+LIVE2;
    member=0;pending=-1;lag=0;recordInput=0;
    failWrite=noList=stalled=busGap=busMissing=liveIn=liveTwo=liveOnBus=false;
    readerOut=otherIn=otherOut=replayd=micBusy=podsBusy=hfp=false;
    liveOn=liveListed=readerIn=true;
    selected=PODS;inputDefault=SPEAKER;liveTarget=0;fsizBus=fsizPods=512;
    ratePods=rateBus=rateBH=48000;readerPid=100000+READER;writes=0;now=10000000000ULL;
}
/* Prepare must refuse without any write and close must succeed. */
static const char *refuse(void){
    int before=member;DirectRoute r;
    const char *why=direct_prepare(&r);
    assert(why&&!direct_ready(&r)&&direct_poll(&r)==why);
    assert(direct_close(&r)&&!writes&&member==before&&!exists("recording-mode")&&!locked_elsewhere());
    return why;
}
static void test_enter(DirectRoute *r){
    baseline();
    assert(!direct_prepare(r)&&!writes&&!exists("recording-mode")&&locked_elsewhere());
    assert(!direct_attach(r)&&writes==1&&member==1&&match(folder,pods));
    assert(!direct_ready(r));
    now+=50000000ULL;assert(!direct_poll(r)&&direct_ready(r));
}
static void restored(DirectRoute *r,U expectedWrites){
    assert(direct_close(r)&&member==0&&writes==expectedWrites&&!exists("recording-mode")&&!locked_elsewhere());
    assert(direct_poll(r)==DIRECT_INACTIVE&&!direct_ready(r));
}
static void separate_speaker_tests(void){
    DirectRoute r;
    /* No exception during setup or settling, even with a running speaker. */
    baseline();otherOut=speakerBusy=true;assert(refuse()==DIRECT_OTHER);
    baseline();assert(!direct_prepare(&r));otherOut=speakerBusy=true;
    assert(direct_attach(&r)==DIRECT_OTHER);restored(&r,0);
    baseline();assert(!direct_prepare(&r)&&!direct_attach(&r));otherOut=speakerBusy=true;
    assert(direct_poll(&r)==DIRECT_OTHER);restored(&r,2);
    for(int k=0;k<8;k++){
        test_enter(&r);otherOut=speakerBusy=true;
        assert(!direct_poll(&r)&&direct_ready(&r)&&member==1&&writes==1);
        switch(k){
        case 0:
            otherOut=speakerBusy=false;
            assert(!direct_poll(&r)&&direct_ready(&r)&&writes==1);
            restored(&r,2);continue;
        case 1:effectsTarget=PODS;break;
        case 2:missingInputState=true;break;
        case 3:mixedOutput=true;break;
        case 4:moveOnRead=2;break;
        case 5:micBusy=true;break;
        case 6:selected=SPEAKER;break;
        case 7:otherIn=true;break;
        }
        assert(direct_poll(&r)&&!direct_ready(&r)&&member==1&&writes==1);
        restored(&r,2);
    }
    puts("PASS separate effects speaker only after settling, changes and uncertain clients restore");
}
/* Hard conditions while still settling (stalled keeps it unsettled). */
static const char *hard(int k){
    switch(k){
    case 0:selected=SPEAKER;return DIRECT_LOST;
    case 1:hfp=true;return DIRECT_LOST;
    case 2:ratePods=24000;return DIRECT_LOST;
    case 3:micBusy=true;return DIRECT_CAPTURE;
    case 4:replayd=true;return DIRECT_CAPTURE;
    case 5:otherIn=true;return DIRECT_CAPTURE;
    case 6:otherOut=true;return DIRECT_OTHER;
    case 7:readerOut=true;return DIRECT_MONITOR;
    case 8:readerPid++;return DIRECT_MONITOR;
    case 9:liveListed=false;return DIRECT_LIVE_GONE;
    case 10:liveListed=false;liveTwo=true;return DIRECT_LIVE_GONE;
    case 11:liveIn=true;return DIRECT_LIVE_INPUT;
    case 12:stalled=false;liveTarget=SPEAKER;return DIRECT_LIVE_OUTPUT;
    case 13:{int fd=openat(folder,"auto-recording",O_WRONLY|O_CREAT|O_EXCL,0600);assert(fd>=0);close(fd);
        return DIRECT_RESTORE_CHANGED;}
    default:return NULL;
    }
}

static void warm_pair(void){
    baseline();
    liveTwo=warmWriter=podsBusy=true;
}
static void pair_tests(void){
    DirectRoute r;
    /* The single-client entry still rejects the same graph. The foreground
       owner must be identified, and both clients must be accounted for. */
    warm_pair();
    assert(direct_prepare_for(&r,100000+WARM)==DIRECT_LIVE_ONE);restored(&r,0);
    for(int i=0;i<11;i++){
        warm_pair();
        U monitor=100000+WARM,focus=100000+LIVE_APP;
        switch(i){
        case 0:monitor=0;break;
        case 1:focus=0;break;
        case 2:focus=100000+OTHER;break;
        case 3:partnerPid=focus;break;
        case 4:partnerPid=0;break;
        case 5:thirdLive=true;break;
        case 6:partnerMic=true;break;
        case 7:partnerTarget=SPEAKER;break;
        case 8:partnerGap=true;break;
        case 9:partnerMulti=true;break;
        case 10:otherOut=true;break;
        }
        assert(direct_prepare_pair(&r,monitor,focus));restored(&r,0);
    }
    for(int i=0;i<4;i++){
        warm_pair();assert(!direct_prepare_pair(&r,100000+WARM,100000+LIVE2));
        if(i==0)partnerPid++;
        if(i==1)liveListed=false;
        if(i==2)thirdLive=true;
        if(i==3)partnerMic=true;
        assert(direct_attach(&r));restored(&r,0);
    }
    /* A client really pointing at BlackHole independently will not migrate.
       No verified status during the split and always restore on timeout. */
    warm_pair();assert(!direct_prepare_pair(&r,100000+WARM,100000+LIVE_APP));
    assert(!direct_attach(&r));
    warmWriter=readerIn=podsBusy=false;
    partnerTarget=BH;now+=20000000ULL;
    assert(!direct_poll(&r)&&!direct_ready(&r));
    now+=DIRECT_SETTLE_NS;
    assert(direct_poll(&r)==DIRECT_UNSETTLED&&!direct_ready(&r));restored(&r,2);
    for(int owner=0;owner<2;owner++)for(int order=0;order<2;order++)for(int fault=0;fault<10;fault++){
        warm_pair();reverseLive=order;
        U front=100000+(owner?LIVE2:LIVE_APP);
        assert(!direct_prepare_pair(&r,100000+WARM,front));
        assert(r.livePid==front&&r.partnerPid==100000+(owner?LIVE_APP:LIVE2));
        reverseLive=!order;assert(!direct_attach(&r));
        /* One owner may lag behind the other, but cannot take another device. */
        warmWriter=readerIn=podsBusy=false;
        partnerTarget=BH;
        assert(!direct_poll(&r)&&!direct_ready(&r));
        partnerTarget=0;reverseLive=order;
        assert(!direct_poll(&r)&&direct_ready(&r));
        replayd=true;recordInput=STREAM;
        assert(!direct_poll(&r)&&direct_ready(&r)&&r.capturing&&writes==1);
        replayd=false;
        assert(!direct_poll(&r)&&direct_ready(&r)&&!r.capturing);
        switch(fault){
        case 0:partnerPid++;break;
        case 1:liveTwo=false;break;
        case 2:liveListed=false;break;
        case 3:partnerTarget=BH;break;
        case 4:partnerTarget=SPEAKER;break;
        case 5:partnerMic=true;break;
        case 6:thirdLive=true;break;
        case 7:selected=SPEAKER;break;
        case 8:otherOut=true;break;
        case 9:micBusy=true;break;
        }
        assert(direct_poll(&r)&&!direct_ready(&r));restored(&r,2);
    }
    puts("PASS paired Live, 15 no-write refusals, split rollback, 40 capture and handoff cases in both owner orders");
}

/* The session's last check, e.g. fresh sound published during the gate. */
static int finals;static bool finalOk;
static bool late_check(void *context){
    DirectRoute *r=context;
    /* After the gate, receipt and capture checks, before any member write. */
    assert(r->marked&&!r->written&&exists("recording-mode")&&!writes&&member==0);
    finals++;return finalOk;
}
static bool cold_after_check(void *context){
    assert(late_check(context));
    warmWriter=podsBusy=false;
    return true;
}
static void final_tests(void){
    DirectRoute r;
    for(int paired=0;paired<2;paired++){
        if(paired){warm_pair();assert(!direct_prepare_pair(&r,100000+WARM,100000+LIVE_APP));}
        else{baseline();assert(!direct_prepare(&r));}
        finals=0;finalOk=false;
        /* A clean refusal retires the receipt at once. No write, nothing for close to await. */
        assert(direct_attach_final(&r,late_check,&r)==DIRECT_CHANGED&&finals==1);
        assert(!r.marked&&!r.written&&!exists("recording-mode")&&!writes&&member==0);
        assert(direct_poll(&r)==DIRECT_CHANGED&&!direct_ready(&r));
        assert(direct_close(&r)&&!writes&&member==0&&!locked_elsewhere());
    }
    /* A cold sink after the report was accepted cancels both automatic
       routes before the first write. The old virtual path stays unchanged. */
    for(int paired=0;paired<2;paired++){
        warm_pair();liveTwo=paired;
        assert(!direct_prepare_pair(&r,100000+WARM,100000+LIVE_APP));
        finals=0;finalOk=true;
        assert(direct_attach_final(&r,cold_after_check,&r)==DIRECT_CHANGED&&finals==1);
        assert(!r.marked&&!r.written&&!exists("recording-mode")&&!writes&&member==0);
        restored(&r,0);
    }
    puts("PASS cold radio at the final gate cancels without a member write for one or two clients");
    /* A gate refusal never reaches the last check. */
    baseline();assert(!direct_prepare(&r));otherIn=true;finals=0;
    assert(direct_attach_final(&r,late_check,&r)==DIRECT_CAPTURE&&!finals);restored(&r,0);
    /* Passing it is the unguarded attach. */
    baseline();assert(!direct_prepare(&r));finals=0;finalOk=true;
    assert(!direct_attach_final(&r,late_check,&r)&&finals==1&&writes==1&&member==1&&match(folder,pods));
    now+=50000000ULL;assert(!direct_poll(&r)&&direct_ready(&r));
    restored(&r,2);
    puts("PASS last pre-write check, single and paired: clean refusal retires the receipt, no write");
}

int main(void){
    assert(load_audio()&&libraries());
    AudioObjectGetPropertyData=graph;AudioObjectGetPropertyDataSize=size_of;
    AudioObjectSetPropertyData=change;
    const char *tmp=getenv("TMPDIR");
    snprintf(path,sizeof path,"%s/direct-route.XXXXXXXX",tmp&&*tmp?tmp:"/tmp");
    assert(mkdtemp(path));
    folder=open(path,O_DIRECTORY|O_RDONLY|O_CLOEXEC);assert(folder>=0);
    direct_folder=open_folder;direct_clock=clock_now;
    DirectRoute r;

    pair_tests();
    final_tests();
    separate_speaker_tests();
    /* The only permitted overlap is the pinned silent monitor leaving.
       Never report ready while the old output is still open. */
    baseline();podsBusy=warmWriter=true;
    assert(!direct_prepare_for(&r,100000+WARM));
    assert(!direct_attach(&r)&&!direct_poll(&r)&&!direct_ready(&r));
    warmWriter=podsBusy=readerIn=false;
    assert(!direct_poll(&r)&&direct_ready(&r));
    warmWriter=true;assert(direct_poll(&r)==DIRECT_MONITOR);
    restored(&r,2);
    for(int trial=0;trial<10;trial++){
        baseline();podsBusy=warmWriter=true;
        switch(trial){
        case 0:liveTwo=true;break;
        case 1:replayd=true;break;
        case 2:micBusy=true;break;
        case 3:otherOut=true;break;
        case 4:otherIn=true;break;
        case 5:readerIn=false;break;
        case 6:badWriter=true;break;
        case 7:warmWriter=false;break;
        case 8:liveIn=true;break;
        case 9:break;
        }
        assert(direct_prepare_for(&r,100000+WARM+(trial==9)));
        restored(&r,0);
    }
    baseline();podsBusy=warmWriter=true;
    assert(!direct_prepare_for(&r,100000+WARM));
    otherIn=true;assert(direct_attach(&r)==DIRECT_CAPTURE);restored(&r,0);
    puts("PASS automatic route, warm monitor overlap, 11 unsafe cases with no writes");

    /* A zeroed or unprepared route is harmless and never closes fd 0. */
    {
        DirectRoute z={0};int before=fcntl(0,F_GETFD);
        assert(direct_attach(&z)==DIRECT_SEQUENCE&&direct_poll(&z)==DIRECT_INACTIVE&&!direct_ready(&z));
        assert(direct_close(&z)&&fcntl(0,F_GETFD)==before);
    }

    /* Refusals. Nothing written, nothing locked afterwards. */
    baseline();selected=SPEAKER;assert(refuse()==DIRECT_SELECT);
    baseline();hfp=true;assert(refuse()==DIRECT_SELECT);
    baseline();ratePods=44100;assert(refuse()==DIRECT_FORMAT);
    baseline();rateBus=44100;assert(refuse()==DIRECT_FORMAT);
    baseline();rateBH=44100;assert(refuse()==DIRECT_FORMAT);
    baseline();fsizBus=256;assert(refuse()==DIRECT_FRAMES);
    baseline();fsizPods=1024;assert(refuse()==DIRECT_FRAMES);
    baseline();otherOut=true;assert(refuse()==DIRECT_OTHER);
    baseline();otherIn=true;assert(refuse()==DIRECT_CAPTURE);
    baseline();replayd=true;assert(refuse()==DIRECT_CAPTURE);
    baseline();micBusy=true;assert(refuse()==DIRECT_CAPTURE);
    baseline();liveIn=true;assert(refuse()==DIRECT_LIVE_INPUT);
    baseline();liveOn=false;assert(refuse()==DIRECT_PLAY);
    baseline();liveTwo=true;assert(refuse()==DIRECT_LIVE_ONE);
    baseline();liveOnBus=true;assert(refuse()==DIRECT_LIVE_OUTPUT);
    baseline();liveTarget=SPEAKER;assert(refuse()==DIRECT_LIVE_OUTPUT);
    baseline();readerOut=true;assert(refuse()==DIRECT_MONITOR);
    baseline();podsBusy=true;assert(refuse()==DIRECT_HEADSET);
    baseline();noList=true;assert(refuse()==DIRECT_STATUS);
    baseline();stalled=true;assert(refuse()==DIRECT_STATUS);
    baseline();inputDefault=BH;assert(refuse()==DIRECT_SOURCE);
    baseline();member=1;assert(refuse()==DIRECT_BUS);
    baseline();member=2;assert(refuse()==DIRECT_BUS);
    baseline();busMissing=true;assert(refuse()==DIRECT_BUS);
    baseline();readerIn=false;assert(!direct_prepare(&r)&&direct_close(&r)&&!writes);
    baseline();direct_folder=no_folder;assert(refuse()==DIRECT_FOLDER);direct_folder=open_folder;
    for(int i=0;i<2;i++){
        const char *name=i?"auto-recording":"recording-mode";
        baseline();int fd=openat(folder,name,O_WRONLY|O_CREAT|O_EXCL,0600);assert(fd>=0);close(fd);
        assert(direct_prepare(&r)==DIRECT_PENDING&&direct_close(&r)&&!writes&&exists(name));
        assert(!unlinkat(folder,name,0));
    }
    {
        baseline();int other=open(path,O_DIRECTORY|O_RDONLY|O_CLOEXEC);
        assert(other>=0&&!flock(other,LOCK_EX|LOCK_NB));
        assert(direct_prepare(&r)==DIRECT_LOCKED&&direct_close(&r)&&!writes&&!exists("recording-mode"));
        flock(other,LOCK_UN);close(other);
        assert(!locked_elsewhere());
    }

    /* Full cycle. Lock held for the whole session, released on close. */
    test_enter(&r);
    readerIn=false;now+=10000000ULL;assert(!direct_poll(&r)&&direct_ready(&r));
    assert(direct_attach(&r)==DIRECT_SEQUENCE&&direct_ready(&r));
    restored(&r,2);
    assert(direct_close(&r)&&writes==2);

    /* Changes between prepare and attach. */
    baseline();assert(!direct_prepare(&r));selected=SPEAKER;
    assert(direct_attach(&r)==DIRECT_SELECT&&direct_poll(&r)==DIRECT_SELECT);
    assert(direct_close(&r)&&!writes&&!exists("recording-mode"));
    baseline();assert(!direct_prepare(&r));readerPid++;
    assert(direct_attach(&r)==DIRECT_MONITOR&&direct_close(&r)&&!writes);
    baseline();readerIn=false;assert(!direct_prepare(&r));readerIn=true;
    assert(direct_attach(&r)==DIRECT_MONITOR&&direct_close(&r)&&!writes);
    baseline();assert(!direct_prepare(&r));liveListed=false;liveTwo=true;
    assert(direct_attach(&r)==DIRECT_LIVE_GONE&&direct_close(&r)&&!writes);
    baseline();assert(!direct_prepare(&r));podsBusy=true;
    assert(direct_attach(&r)==DIRECT_HEADSET&&direct_close(&r)&&!writes);
    baseline();assert(!direct_prepare(&r));
    {int fd=openat(folder,"recording-mode",O_WRONLY|O_CREAT|O_EXCL,0600);assert(fd>=0);close(fd);}
    assert(direct_attach(&r)==DIRECT_PENDING&&direct_close(&r)&&!writes&&exists("recording-mode"));
    assert(!unlinkat(folder,"recording-mode",0));
    baseline();assert(!direct_prepare(&r));failWrite=true;
    assert(direct_attach(&r)==DIRECT_SWITCH&&exists("recording-mode")&&member==0);
    assert(direct_close(&r)&&!writes&&member==0&&!exists("recording-mode"));

    /* Initial gaps in status, bus and Live are allowed while settling. */
    baseline();assert(!direct_prepare(&r));lag=2;
    assert(!direct_attach(&r)&&writes==1&&member==0);
    now+=100000000ULL;noList=true;assert(!direct_poll(&r)&&!direct_ready(&r));noList=false;
    now+=100000000ULL;busGap=true;assert(!direct_poll(&r)&&!direct_ready(&r));busGap=false;
    now+=100000000ULL;busMissing=true;assert(!direct_poll(&r)&&!direct_ready(&r));busMissing=false;
    now+=100000000ULL;stalled=true;assert(!direct_poll(&r)&&!direct_ready(&r));stalled=false;
    for(int i=0;i<6&&!direct_ready(&r);i++){now+=100000000ULL;assert(!direct_poll(&r));}
    assert(direct_ready(&r)&&member==1);
    restored(&r,2);

    /* No settle within the window. Bus never changed, receipt retired. */
    baseline();assert(!direct_prepare(&r));lag=1000;
    assert(!direct_attach(&r));
    now+=2900000000ULL;assert(!direct_poll(&r));
    now+=200000000ULL;assert(direct_poll(&r)==DIRECT_UNSETTLED&&!direct_ready(&r));
    assert(direct_poll(&r)==DIRECT_UNSETTLED);
    restored(&r,1);lag=0;pending=-1;

    /* An accepted swap that lands after a failure is still undone. */
    baseline();assert(!direct_prepare(&r));lag=3;
    assert(!direct_attach(&r)&&member==0);
    now+=100000000ULL;selected=SPEAKER;assert(direct_poll(&r)==DIRECT_LOST);
    restored(&r,2);

    /* Never tolerated, even during settling gaps. */
    for(int k=0;k<14;k++){
        baseline();assert(!direct_prepare(&r)&&!direct_attach(&r));stalled=true;
        const char *expected=hard(k);
        assert(expected);
        now+=100000000ULL;assert(direct_poll(&r)==expected&&!direct_ready(&r));
        assert(direct_poll(&r)==expected);
        restored(&r,2);
        if(k==13)assert(!unlinkat(folder,"auto-recording",0));
    }

    /* Foreign member, missing receipt or BlackHole as a default: refuse to
       restore without the matching receipt or a safe source. */
    baseline();assert(!direct_prepare(&r)&&!direct_attach(&r));member=2;
    now+=100000000ULL;assert(direct_poll(&r)==DIRECT_ROUTE_CHANGED);
    assert(!direct_close(&r)&&writes==1&&member==2&&match(folder,pods));
    assert(!unlinkat(folder,"recording-mode",0)&&!locked_elsewhere());
    baseline();assert(!direct_prepare(&r)&&!direct_attach(&r));assert(!unlinkat(folder,"recording-mode",0));
    now+=100000000ULL;assert(direct_poll(&r)==DIRECT_RESTORE_CHANGED);
    assert(!direct_close(&r)&&writes==1&&member==1&&!locked_elsewhere());
    baseline();assert(!direct_prepare(&r)&&!direct_attach(&r));inputDefault=BH;
    now+=100000000ULL;assert(direct_poll(&r)==DIRECT_SOURCE);
    assert(!direct_close(&r)&&writes==1&&member==1&&exists("recording-mode"));
    assert(!unlinkat(folder,"recording-mode",0));

    /* After settling: brief status gaps are debounced, then fail. */
    test_enter(&r);
    now+=10000000ULL;noList=true;assert(!direct_poll(&r)&&!direct_ready(&r));
    now+=300000000ULL;assert(!direct_poll(&r));noList=false;
    now+=10000000ULL;assert(!direct_poll(&r)&&direct_ready(&r));
    noList=true;now+=10000000ULL;assert(!direct_poll(&r));
    now+=600000000ULL;assert(direct_poll(&r)==DIRECT_INTERRUPTED);noList=false;
    restored(&r,2);
    test_enter(&r);liveOn=false;
    now+=10000000ULL;assert(!direct_poll(&r)&&!direct_ready(&r));
    now+=600000000ULL;assert(direct_poll(&r)==DIRECT_INTERRUPTED);
    restored(&r,2);
    test_enter(&r);fsizPods=256;
    now+=10000000ULL;assert(!direct_poll(&r));
    now+=600000000ULL;assert(direct_poll(&r)==DIRECT_INTERRUPTED);
    restored(&r,2);
    /* After settling, BlackHole is no longer a transit member. */
    test_enter(&r);member=0;
    now+=10000000ULL;assert(direct_poll(&r)==DIRECT_ROUTE_CHANGED);
    restored(&r,1);
    test_enter(&r);otherOut=true;
    now+=10000000ULL;assert(direct_poll(&r)==DIRECT_OTHER);
    restored(&r,2);

    /* Once ready, a recognized system capture should never force a
       round trip via BlackHole. Calls and handoff still take precedence. */
    test_enter(&r);replayd=true;recordInput=STREAM;
    for(int i=0;i<32;i++){
        replayd=i%4<2;now+=80000000ULL;
        assert(!direct_poll(&r)&&direct_ready(&r)&&writes==1&&member==1);
    }
    replayd=true;selected=SPEAKER;
    assert(direct_poll(&r)==DIRECT_LOST);
    restored(&r,2);
    test_enter(&r);replayd=true;recordInput=STREAM;micBusy=true;
    assert(direct_poll(&r)==DIRECT_CAPTURE);restored(&r,2);
    test_enter(&r);replayd=true;recordInput=BH;
    assert(direct_poll(&r)==DIRECT_CAPTURE);restored(&r,2);
    test_enter(&r);replayd=true;recordInput=MIC;
    assert(direct_poll(&r)==DIRECT_CAPTURE);restored(&r,2);
    test_enter(&r);replayd=true;recordInput=STREAM;otherOut=true;
    assert(direct_poll(&r)==DIRECT_CAPTURE);restored(&r,2);
    test_enter(&r);otherIn=true;recordInput=STREAM;
    assert(direct_poll(&r)==DIRECT_CAPTURE);restored(&r,2);
    /* A lost AirPods route must never be replaced with a speaker. */
    test_enter(&r);selected=0;
    assert(direct_poll(&r)==DIRECT_LOST);restored(&r,2);
    test_enter(&r);selected=SPEAKER;
    assert(direct_poll(&r)==DIRECT_LOST);restored(&r,2);
    puts("PASS • capture transitions, conflicting sources, microphone and handoff");

    close(folder);assert(!rmdir(path));
    puts("PASS • gate, lock, receipt, swap, settle gaps, hard failures, late swap, restore and refusal");
}
