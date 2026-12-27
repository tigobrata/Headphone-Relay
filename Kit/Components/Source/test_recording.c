/* No physical hardware calls. Use the actual receipt, Core Foundation
   compositions and production controller against a fake Core Audio graph.
   Bundle IDs below are fixtures, not read from running apps. */
#define UNIT_TEST
#include "recording.h"
#undef NDEBUG
#include <assert.h>

enum { BUS=2, BH, PODS, MIC, SPEAKER, LIVE_APP, RECORDER, READER, STREAM, PEER };
/* PEER is a second writer. Through the bus it is reported on the current
   member, like the DAW. Directly on the AirPods it is always reported there. */
enum { PEER_OFF, PEER_BUS, PEER_PODS };
static bool direct,capture,voice,readBH,foreign,stalled,failWrite,noList,relayStopped;
static U selected=PODS,writes;
static const char *pods="mock:output";
static const char *liveID="com.ableton.live",*peerID;
static int peerOut;
static Obj xml(const char *text){
    Obj data=makeData(NULL,text,strlen(text));assert(data);
    Obj value=parse(NULL,data,0,NULL,NULL);CFRelease(data);assert(value);
    return value;
}
static Obj plain(const char *s){
    char text[300];assert(snprintf(text,sizeof text,"<string>%s</string>",s)<(int)sizeof text);
    return xml(text);
}
static Status graph(U d,const Address *a,U q,const void *ignored,U *size,void *out){
#define RETURN_BYTES(p,n) do{if(out){assert(*size>=(n));memcpy(out,p,n);}*size=(n);return 0;}while(0)
#define UINT(v) do{U value=(v);RETURN_BYTES(&value,sizeof value);}while(0)
#define OBJECT(v) do{Obj value=(v);RETURN_BYTES(&value,sizeof value);}while(0)
    switch(a->key){
    case 'dOut':UINT(selected);
    case 'dIn ':case 'sOut':UINT(SPEAKER);
    case 'prs#':if(noList)return -1;{U procs[]={LIVE_APP,RECORDER,READER,PEER};RETURN_BYTES(procs,sizeof procs);}
    case 'dev#':{U devs[]={BUS,BH,PODS,MIC,SPEAKER};RETURN_BYTES(devs,sizeof devs);}
    case 'piri':UINT(d==RECORDER?capture:d==READER&&readBH);
    case 'piro':UINT(d==LIVE_APP||(d==PEER&&peerOut!=PEER_OFF));
    case 'ppid':UINT(100000+d);
    case 'pdv#':if(d==LIVE_APP&&a->scope==OUTPUT&&!stalled)UINT(direct?PODS:BH);
        if(d==PEER&&a->scope==OUTPUT&&peerOut!=PEER_OFF)UINT(peerOut==PEER_PODS||direct?PODS:BH);
        if(d==READER&&readBH&&a->scope==INPUT)UINT(BH);
        return -1;
    case 'pbid':if(d==LIVE_APP&&liveID)OBJECT(plain(liveID));
        if(d==PEER&&peerID)OBJECT(plain(peerID));
        if(d==RECORDER)OBJECT(xml("<string>com.apple.replayd</string>"));
        return -1;
    case 'uid ':if(d==BUS)OBJECT(xml("<string>" BUS_ID "</string>"));
        if(d==BH)OBJECT(xml("<string>" BH_UID "</string>"));
        if(d==PODS)OBJECT(xml("<string>mock:output</string>"));
        if(d==MIC)OBJECT(xml("<string>mock:input</string>"));
        return -1;
    case 'lnam':if(d==BUS)OBJECT(xml("<string>Headphone Relay</string>"));
        if(d==PODS)OBJECT(xml("<string>AirPods</string>"));
        return -1;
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
    refresh_source_choice(); /* As the monitor does at the top of each control pass. */
    U ap=destination();
    r->stopRelay=release_relay;
    bool seen=other_capture(BH,-1);
    if(!seen&&!r->inFlight&&!r->attempted)return false;
    return follow_recording(r,now,BUS,BH,ap,source_state(BH)==LIVE,
                            !voice,seen&&active_capture(),-1);
}

static int folder;
static Q clock_at=100000000000ULL;
static void writers(const char *daw,const char *peer,int route){
    liveID=daw;peerID=peer;peerOut=route;stalled=false;
}
/* A fresh controller with capture running never switches. No receipt, no
   write, and a retry after the backoff still refuses. */
static void refused(const char *daw,const char *peer,int route){
    writers(daw,peer,route);
    Recording d={.dir=folder};U before=writes;
    assert(!step(&d,clock_at+=2000000000ULL)&&!direct&&writes==before&&!d.inFlight&&!d.sourcePid);
    assert(!step(&d,clock_at+=2000000000ULL)&&!direct&&writes==before&&!d.inFlight);
    assert(absent_at(folder,routeReceipt));
    writers("com.ableton.live",NULL,PEER_OFF);
}
/* Attach and settle. The route is pinned to the first owning process. */
static Recording routed(const char *daw,const char *peer,int route){
    writers(daw,peer,route);
    Recording d={.dir=folder};U before=writes;
    assert(step(&d,clock_at+=2000000000ULL)&&direct&&writes==before+1&&match(folder,pods));
    assert(d.sourcePid==100000+LIVE_APP&&!strcmp(d.sourceID,daw));
    assert(step(&d,++clock_at)&&d.settled&&direct);
    return d;
}
/* Capture ends, the debounce passes and BlackHole returns. */
static void released(Recording *d){
    U before=writes;
    capture=false;assert(step(d,++clock_at)&&direct&&d->settled);
    assert(!step(d,clock_at+=900000000ULL)&&!direct&&writes==before+1&&absent_at(folder,routeReceipt));
    assert(!d->sourcePid&&!d->sourceID[0]);
    capture=true;writers("com.ableton.live",NULL,PEER_OFF);
}
/* Ownership evidence is gone while direct. Hold only for the debounce, then
   restore. Even with a clean graph, no second attempt during this capture. */
static void lost(Recording *d){
    U before=writes;
    assert(step(d,++clock_at)&&direct);
    assert(!step(d,clock_at+=600000000ULL)&&!direct&&writes==before+1&&absent_at(folder,routeReceipt));
    writers("com.ableton.live",NULL,PEER_OFF);
    assert(!step(d,clock_at+=2000000000ULL)&&!direct&&writes==before+1);
    capture=false;step(d,++clock_at);capture=true;
}
static void daw_cases(void){
    Recording d;
    /* Approved DAWs, exact IDs, one writer each. */
    d=routed("com.ableton.live",NULL,PEER_OFF);released(&d);
    d=routed("com.apple.logic10",NULL,PEER_OFF);released(&d);
    d=routed("com.image-line.flstudio",NULL,PEER_OFF);released(&d);
    /* Several instances of one approved ID, and an ordinary app already on
       the AirPods, keep their existing behavior. */
    d=routed("com.ableton.live","com.ableton.live",PEER_BUS);released(&d);
    d=routed("com.apple.logic10","com.apple.logic10",PEER_BUS);released(&d);
    d=routed("com.image-line.flstudio","example.browser",PEER_PODS);released(&d);
    d=routed("example.videoeditor",NULL,PEER_OFF);released(&d);
    sourceChoice=(SourceChoice){.mode=HR_PIN,.id="com.ableton.live"};
    refused("example.unapproved",NULL,PEER_OFF);
    refused("com.ableton.live.mock",NULL,PEER_OFF);
    refused("COM.APPLE.LOGIC10",NULL,PEER_OFF);
    sourceChoice=(SourceChoice){.mode=HR_AUTO};
    refused("com.apple.replayd",NULL,PEER_OFF);
    refused(NULL,NULL,PEER_OFF);
    /* Mixed approved IDs, or any foreign writer, on the virtual source. */
    refused("com.ableton.live","com.apple.logic10",PEER_BUS);
    refused("com.apple.logic10","com.image-line.flstudio",PEER_BUS);
    refused("com.image-line.flstudio","example.browser",PEER_BUS);
    refused("com.apple.logic10",NULL,PEER_BUS);
    /* An approved DAW already on the AirPods would make the proof ambiguous. */
    refused("com.ableton.live","com.ableton.live",PEER_PODS);
    d=routed("com.ableton.live","com.apple.logic10",PEER_PODS);released(&d);
    /* Lost ownership after settling. */
    d=routed("com.image-line.flstudio",NULL,PEER_OFF);stalled=true;lost(&d);
    d=routed("com.ableton.live","com.ableton.live",PEER_BUS);stalled=true;lost(&d);
    d=routed("com.ableton.live",NULL,PEER_OFF);peerID="com.apple.logic10";peerOut=PEER_PODS;stalled=true;lost(&d);
    d=routed("com.apple.logic10",NULL,PEER_OFF);liveID="com.image-line.flstudio";lost(&d);
    d=routed("com.apple.logic10",NULL,PEER_OFF);liveID="example.unapproved";lost(&d);
    d=routed("com.ableton.live",NULL,PEER_OFF);liveID=NULL;lost(&d);
    /* During the transition another instance of the same DAW reaching the
       AirPods is not proof. The original process never arrives. */
    writers("com.ableton.live",NULL,PEER_OFF);
    d=(Recording){.dir=folder};U before=writes;Q start=clock_at+=2000000000ULL;
    assert(step(&d,start)&&direct&&writes==before+1);
    stalled=true;peerID="com.ableton.live";peerOut=PEER_PODS;
    assert(step(&d,start+1)&&direct&&!d.settled);
    assert(step(&d,start+5000000000ULL)&&direct&&!d.settled);
    assert(!step(&d,start+5600000000ULL)&&!direct&&!d.settled&&writes==before+2&&absent_at(folder,routeReceipt));
    writers("com.ableton.live",NULL,PEER_OFF);
    capture=false;step(&d,start+5600000001ULL);capture=true;clock_at=start+5600000002ULL;
    /* A crash leaves no pinned owner, so a receipt is only ever restored. */
    d=routed("com.apple.logic10",NULL,PEER_OFF);
    Recording restart={.dir=folder,.inFlight=true,.attempted=true};
    assert(!restart.sourcePid&&!step(&restart,++clock_at)&&!direct&&absent_at(folder,routeReceipt));
}
int main(void){
    assert(load_audio()&&libraries());
    AudioObjectGetPropertyData=graph;AudioObjectGetPropertyDataSize=size_of;
    AudioObjectSetPropertyData=change;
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
    puts("PASS • system capture, single output, handoff, mic, busy reader, legacy receipt, foreign route, timeout, rollback and crash recovery");
    folder=r.dir;daw_cases();
    close(r.dir);assert(!rmdir(name));
    puts("PASS • Live, Logic, FL and arbitrary app, same-ID instances, pin, unnamed and mixed writers refused, owner process pinned through the switch, lost ownership restores");
}
