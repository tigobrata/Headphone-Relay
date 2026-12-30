/* No physical hardware calls. Use the actual receipt, Core Foundation
   compositions and production controller against a fake Core Audio graph. */
#define UNIT_TEST
#include "recording.h"
#undef NDEBUG
#include <assert.h>

enum { BUS=2, BH, PODS, MIC, SPEAKER, LIVE_APP, RECORDER, READER, STREAM };
static bool duplex,liveTap;
static bool direct,capture,voice,readBH,foreign,stalled,failWrite,noList,relayStopped;
static U selected=PODS,writes;
static const char *pods="mock:output";
static Obj xml(const char *text){
    Obj data=makeData(NULL,text,strlen(text));assert(data);
    Obj value=parse(NULL,data,0,NULL,NULL);CFRelease(data);assert(value);
    return value;
}
static Status graph(U d,const Address *a,U q,const void *ignored,U *size,void *out){
#define RETURN_BYTES(p,n) do{if(out){assert(*size>=(n));memcpy(out,p,n);}*size=(n);return 0;}while(0)
#define UINT(v) do{U value=(v);RETURN_BYTES(&value,sizeof value);}while(0)
#define OBJECT(v) do{Obj value=(v);RETURN_BYTES(&value,sizeof value);}while(0)
    switch(a->key){
    case 'dOut':UINT(selected);
    case 'dIn ':case 'sOut':UINT(SPEAKER);
    case 'prs#':if(noList)return -1;{U procs[]={LIVE_APP,RECORDER,READER};RETURN_BYTES(procs,sizeof procs);}
    case 'dev#':{U devs[]={BUS,BH,PODS,MIC,SPEAKER};RETURN_BYTES(devs,sizeof devs);}
    case 'piri':UINT(d==LIVE_APP?duplex:d==RECORDER?capture:d==READER&&readBH);
    case 'piro':UINT(d==LIVE_APP);
    case 'ppid':UINT(100000+d);
    case 'pdv#':if(d==LIVE_APP&&a->scope==OUTPUT&&!stalled)UINT(direct?PODS:BH);
        if(d==LIVE_APP&&duplex&&a->scope==INPUT){
            if(liveTap){U devices[]={BH,BUS};RETURN_BYTES(devices,sizeof devices);}
            UINT(BH);
        }
        if(d==READER&&readBH&&a->scope==INPUT)UINT(BH);
        return -1;
    case 'pbid':if(d==LIVE_APP)OBJECT(xml("<string>com.ableton.live</string>"));
        if(d==RECORDER)OBJECT(xml("<string>com.apple.replayd</string>"));
        return -1;
    case 'uid ':if(d==BUS)OBJECT(xml("<string>" BUS_ID "</string>"));
        if(d==BH)OBJECT(xml("<string>" BH_UID "</string>"));
        if(d==PODS)OBJECT(xml("<string>mock:output</string>"));
        if(d==MIC)OBJECT(xml("<string>mock:input</string>"));
        return -1;
    case 'lnam':if(d==BUS)OBJECT(xml("<string>Live AirPods</string>"));
        if(d==PODS)OBJECT(xml("<string>AirPods</string>"));
        return -1;
    case 'atap':if(liveTap&&d==BUS)UINT(123);return -1;
    case 'tran':UINT(d==BUS?'grup':d==BH?'virt':d==SPEAKER?'bltn':'blue');
    case 'livn':UINT(1);
    case 'gone':UINT(d!=MIC||voice);
    case 'nsrt':{double rate=48000;RETURN_BYTES(&rate,sizeof rate);}
    case 'stm#':if(a->scope==INPUT&&d!=MIC&&d!=BH)return -1;UINT(STREAM);
    case 'sfmt':{Format f={.id='lpcm',.flags=1,.frameBytes=8,.bits=32,.channels=2};RETURN_BYTES(&f,sizeof f);}
    case 'agrp':UINT(foreign?SPEAKER:direct?PODS:BH);
    case 'grup':if(foreign)OBJECT(xml("<array><string>other</string></array>"));
        if(direct)OBJECT(xml("<array><string>mock:output</string></array>"));
        OBJECT(xml("<array><string>" BH_UID "</string></array>"));
    case 'acom':OBJECT(composition(direct?pods:BH_UID,!direct));
    default:return -1;
    }
#undef RETURN_BYTES
#undef OBJECT
#undef UINT
}
static Status size_of(U d,const Address *a,U q,const void *p,U *size){return graph(d,a,q,p,size,NULL);}
static Status change(U d,const Address *a,U q,const void *p,U size,const void *data){
    assert(d==BUS&&a->key=='acom'&&size==sizeof(Obj)&&!foreign);
    Obj expected=composition(direct?BH_UID:pods,false);
    assert(eq(expected,*(Obj const*)data));CFRelease(expected);
    if(failWrite)return -1;
    if(!direct)assert(relayStopped);
    relayStopped=false;direct=!direct;writes++;return 0;
}
static void release_relay(void){relayStopped=true;}
static bool step(Recording *r,Q now){
    U ap=destination();
    r->stopRelay=release_relay;
    bool seen=other_capture(BH,-1);
    if(!seen&&!r->inFlight&&!r->attempted)return false;
    return follow_recording(r,now,BUS,BH,ap,source_state(BH)==LIVE,
                            !voice,seen&&active_capture(),-1);
}
int main(void){
    assert(load_audio()&&libraries());
    AudioObjectGetPropertyData=graph;AudioObjectGetPropertyDataSize=size_of;
    AudioObjectSetPropertyData=change;
    bool block=true;
    assert(!scan_capture(BH,-1,&block)&&!block);
    duplex=true;
    assert(scan_capture(BH,-1,&block)&&!block&&other_capture(BH,-1)&&other_reader(BH,-1));
    capture=true;assert(scan_capture(BH,-1,&block)&&block&&active_capture());capture=false;
    readBH=true;assert(scan_capture(BH,-1,&block)&&block);readBH=false;
    stalled=true;assert(scan_capture(BH,-1,&block)&&block);stalled=false;
    liveTap=true;assert(scan_capture(BH,-1,&block)&&block);liveTap=false;
    assert(scan_capture(BH,-1,&block)&&!block);
    noList=true;assert(!scan_capture(BH,-1,&block)&&block);noList=false;
    duplex=false;
    puts("PASS duplex Live protects routes without bypassing EQ, replayd, second reader, tap, wrong output and missing graph block EQ");
    char name[]="recording-test.XXXXXXXX";assert(mkdtemp(name));
    Recording r={.dir=open(name,O_DIRECTORY|O_RDONLY)};
    assert(r.dir>=0);
    for(int bits=0;bits<32;bits++){
        Recording trial={.inFlight=bits&1,.attempted=bits&2};
        enum RouteAction result=recording_action(trial,bits&4,bits&8,bits&16);
        assert((result==ATTACH_DIRECT)==(bits==28));
        assert((result==CHECK_DIRECT)==((bits&21)==21));
        assert((result==RESTORE_BUS)==((bits&1)&&(bits&20)!=20));
    }
    assert(!step(&r,1)&&!direct&&!writes);
    capture=true;readBH=true;assert(!step(&r,2)&&!writes);readBH=false;
    voice=true;assert(!step(&r,3)&&!writes);voice=false;
    foreign=true;assert(!step(&r,2000000000ULL)&&!writes);foreign=false;
    int fd=openat(r.dir,"recording-mode",O_WRONLY|O_CREAT|O_EXCL,0600);assert(fd>=0);close(fd);
    assert(!step(&r,4000000000ULL)&&!writes);
    assert(!unlinkat(r.dir,"recording-mode",0));
    Q t=6000000000ULL;
    assert(step(&r,t)&&direct&&writes==1&&match(r.dir,pods));
    assert(step(&r,t+1)&&r.settled&&writes==1);
    noList=true;assert(step(&r,t+2)&&r.settled&&writes==1);noList=false;
    assert(step(&r,t+100000000ULL)&&r.settled&&writes==1);
    stalled=true;assert(step(&r,t+110000000ULL)&&direct);stalled=false;
    assert(step(&r,t+150000000ULL)&&r.settled&&writes==1);
    t+=200000000ULL;
    capture=false;assert(step(&r,t)&&direct);
    t+=900000000ULL;assert(!step(&r,t)&&!direct&&writes==2&&absent_at(r.dir,routeReceipt));
    capture=true;assert(step(&r,++t)&&direct);
    selected=SPEAKER;assert(!step(&r,++t)&&!direct&&writes==4);
    selected=PODS;assert(step(&r,++t)&&writes==5&&direct);
    voice=true;assert(!step(&r,++t)&&!direct);voice=false;
    assert(step(&r,++t)&&direct);
    foreign=true;assert(step(&r,++t)&&direct&&match(r.dir,pods));
    foreign=false;assert(shutdown_recording(&r)&&!direct);
    capture=false;step(&r,++t);capture=true;assert(step(&r,++t)&&direct);
    t+=6000000000ULL;
    stalled=true;assert(!step(&r,t)&&!direct);stalled=false;
    t+=7000000000ULL;
    capture=false;step(&r,t);capture=true;failWrite=true;
    assert(!step(&r,t+1)&&!direct&&absent_at(r.dir,routeReceipt));failWrite=false;
    capture=false;step(&r,t+2);capture=true;assert(step(&r,t+3)&&direct);
    Recording restart={.dir=r.dir,.inFlight=true,.attempted=true};
    assert(!step(&restart,t+4)&&!direct&&absent_at(r.dir,routeReceipt));
    close(r.dir);assert(!rmdir(name));
    puts("PASS • system capture, single output, handoff, mic, busy reader, legacy receipt, foreign route, timeout, rollback and crash recovery");
}
