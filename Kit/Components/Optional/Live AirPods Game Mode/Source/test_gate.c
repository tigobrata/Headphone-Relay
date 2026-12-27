#define UNIT_TEST
#include "control.c"
#undef NDEBUG
#include <assert.h>

static int live=1,music=1,selected=1,realAirPods=1,pid=7412,mixed=0,mode=48000,appValid=1;
static int buddy=1, onBus=0, busActive=1, defaultAlert=19;
/* Fixture bundle IDs for process 21 (source writer) and 23 (second writer,
   on the source only when mixed). NULL means the ID cannot be read. */
static const char *liveID="com.ableton.live",*buddyID="example.browser";
static Status readMock(U o,const Address *a,U q,const void *arg,U *length,void *data){
    U k=a->key,s=a->scope;
#define GIVE(ptr,n) do{if(data){if(*length<(n))return -1;memcpy(data,(ptr),(n));}*length=(n);return 0;}while(0)
#define BOOLVAL(v) do{U ret=(v);GIVE(&ret,4);}while(0)
#define STR(v) do{const char *str=v;GIVE(&str,sizeof str);}while(0)
    if(o==1){
        if(k=='dOut')BOOLVAL(selected?12:19);
        if(k=='sOut')BOOLVAL(defaultAlert);
        if(k=='dIn ')BOOLVAL(50);
        if(k=='dev#'){U devs[]={11,12,13,19};GIVE(devs,sizeof devs);}
        if(k=='prs#'){U ps[]={21,22,23};GIVE(ps,sizeof ps);}
    }
    if(o==11&&k=='uid ')STR("BlackHole2ch_UID");
    if(o==13&&k=='uid ')STR(BUS_ID);
    if(o==12&&k=='lnam')STR(realAirPods?"Sample AirPods Pro":"Other headphones");
    if(o==13&&k=='agrp')BOOLVAL(11);
    if(k=='tran')BOOLVAL(o==11?'virt':o==12?'blue':o==13?'grup':'bltn');
    if(o==13&&k=='gone')BOOLVAL(busActive);
    if(k=='livn'||k=='gone')BOOLVAL(1);
    if(k=='nsrt'){double r=(o==12)?mode:48000;GIVE(&r,sizeof r);}
    if(k=='stm#'&&((o==11&&s==INPUT)||((o==12||o==13)&&s==OUTPUT)))BOOLVAL(41);
    if(o==41&&k=='sfmt'){Format f={48000,'lpcm',9,8,1,8,2,32,0};GIVE(&f,sizeof f);}
    if(k=='ppid')BOOLVAL(o==22?pid:o+200);
    if(k=='piro')BOOLVAL(o==21?live:o==22?music:buddy);
    if(k=='pbid'){
        const char *id=o==21?liveID:o==22?(appValid?"local.hr-universal-stereo":"example.browser"):o==23?buddyID:"example.browser";
        if(!id)return -1;
        STR(id);
    }
    if(o==21&&onBus&&k=='pdv#'&&s==OUTPUT)BOOLVAL(13);
    if(k=='pdv#'&&s==OUTPUT)BOOLVAL(o==21||((o==23)&&mixed)?11:12);
    return -1;
}
static Status sizeMock(U o,const Address *a,U q,const void *arg,U *length){return readMock(o,a,q,arg,length,NULL);}
static unsigned char stringMock(const void *src,char *out,long len,U enc){return strlcpy(out,src,len)<len;}
static void drop(const void *p){}
static bool allowed(void){
    Stream s={0};Checks c=snapshot("playing.fixture","pause.fixture",&s);
    return eligible_session(c);
}
static void fixture(const char *msg){
    FILE *f=fopen("playing.fixture","w");assert(f);fputs(msg,f);fclose(f);
}
int main(void){
    AudioObjectGetPropertyData=readMock;AudioObjectGetPropertyDataSize=sizeMock;
    CFStringGetCString=stringMock;CFRelease=drop;
    char dir[]="./case-XXXXXX";assert(mkdtemp(dir));assert(!chdir(dir));
    const char *on="7412 playing\nsource=65 output=110 keep=110 inputBlocks=30 outputBlocks=1 underruns=0 sequence=9\n";
    Stream s;
    assert(playing(on,0,&s)&&s.pid==7412);
    assert(!playing(on,9,&s)&&!playing(on,-1,&s));
    assert(!playing("7412 playing\nsource=65 output=0 sequence=8\n",0,&s));
    assert(!allowed());
    fixture("7412 idle, AirPods released\nsource=65 output=0 sequence=7\n");assert(!allowed());
    assert(!idle_monitor("playing.fixture"));
    char full[224];snprintf(full,sizeof full,"%d idle, AirPods released\nsource=65 output=0 keep=0 inputBlocks=300 sequence=8\n",getpid());
    fixture(full);assert(idle_monitor("playing.fixture")==getpid());
    assert(live_foreground(11,221)&&!live_foreground(11,222)&&!live_foreground(11,223));
    EditSession edit={0};
    assert(!hold_decision(&edit,0,1,12,7412,1,1,123));
    edit=(EditSession){.owner=7412,.sink=12};
    for(Q elapsed=0;elapsed<3600ULL;elapsed+=10)
        assert(hold_decision(&edit,1,1,12,7412,1,1,elapsed*1000000000ULL));
    Q t0=3700000000000ULL;
    assert(hold_decision(&edit,1,1,12,7412,0,1,t0));
    assert(hold_decision(&edit,1,1,12,7412,1,1,t0+1000000000ULL));
    assert(hold_decision(&edit,1,1,12,7412,0,1,t0+2000000000ULL));
    assert(!hold_decision(&edit,1,1,12,7412,0,1,t0+3600000000ULL));
    assert(!hold_decision(&edit,1,1,12,7412,1,1,t0+4000000000ULL));
    for(int k=0;k<6;k++){
        edit=(EditSession){.owner=7412,.sink=12};
        assert(!hold_decision(&edit,k!=0,k!=1,k==2?0:k==3?77:12,k==4?200:7412,1,k!=5,t0));
        assert(!edit.owner);
    }
    puts("PASS • one hour of windowed editing, focus debounce, another Live, idle without playback, route change, release and monitor loss");
    fixture(on);assert(allowed());
    const char *paused="7412 playing\nsource=65 output=110 keep=110 inputBlocks=17417 outputBlocks=3278 underruns=3 sequence=9 realignments=7 warm=1 openings=1\n";
    fixture(paused);assert(!allowed());
    Checks a=snapshot("playing.fixture","pause.fixture",&s);
    assert(a.live&&a.sameOutput&&a.warm&&s.warm);
    edit=(EditSession){.owner=s.pid,.sink=12};
    assert(hold_decision(&edit,1,1,12,s.pid,1,1,t0));
    assert(!hold_decision(&edit,1,1,12,s.pid,1,0,t0+1));
    assert(!hold_decision(&edit,0,1,12,s.pid,1,1,t0+2));
    assert(!eligible_session(a));
    fixture("7412 playing\nsource=65 output=110 keep=110 inputBlocks=1 sequence=9 warm=invalid openings=1\n");
    assert(!allowed());
    fixture("7412 playing\nsource=65 output=110 keep=110 inputBlocks=1 sequence=10 warm=0 openings=1\n");
    assert(allowed());
    puts("PASS • silent grace can only retain, never start or reclaim after a Bluetooth interruption");
    live=0;music=0;assert(!allowed()); /* browser only */
    live=1;assert(!allowed()); /* Live engine idle alongside browser */
    live=0;music=1;assert(!allowed()); /* stale relay with no Live */
    live=1;selected=0;assert(!allowed());
    selected=1;realAirPods=0;assert(!allowed());
    realAirPods=1;mode=24000;assert(!allowed());mode=44100;assert(allowed());
    mode=48000;pid=123;assert(!allowed());pid=7412;
    appValid=0;assert(!allowed());appValid=1;
    mixed=1;assert(!allowed());mixed=0;assert(allowed());
    /* Any identifiable app, with or without a known DAW name. */
    const char *approved[]={"com.ableton.live","com.apple.logic10","com.image-line.flstudio","example.browser","org.example.future.audio"};
    for(int i=0;i<5;i++){
        const char *other=approved[(i+1)%3];
        liveID=approved[i];
        assert(allowed()&&live_foreground(11,221)&&!live_foreground(11,222)&&!live_foreground(11,223));
        /* Another instance of the same ID on the source shares ownership. */
        mixed=1;buddyID=approved[i];assert(allowed()&&live_foreground(11,221)&&live_foreground(11,223));
        /* A different approved DAW, an unknown app or an unnamed writer on the source. */
        buddyID=other;assert(!allowed()&&!live_foreground(11,221)&&!live_foreground(11,223));
        buddyID="example.foreign";assert(!allowed()&&!live_foreground(11,221));
        buddyID=NULL;assert(!allowed()&&!live_foreground(11,221));
        /* A different approved DAW only on the AirPods neither blocks nor gains focus. */
        mixed=0;buddyID=other;assert(allowed()&&live_foreground(11,221)&&!live_foreground(11,223));
        buddyID="example.browser";
        /* Lost ownership: the DAW stops writing the source. */
        live=0;assert(!allowed()&&!live_foreground(11,221));live=1;assert(allowed());
    }
    busActive=0;assert(!allowed());busActive=1;
    defaultAlert=13;assert(!allowed());defaultAlert=11;assert(!allowed());defaultAlert=19;
    onBus=1;assert(allowed()&&live_foreground(11,221));onBus=0;
    sourceChoice=(SourceChoice){.mode=HR_PIN,.id="com.ableton.live"};
    const char *invalid[]={"example.unapproved","com.ableton.live.mock","COM.APPLE.LOGIC10","com.image-line.flstudio ","",NULL};
    for(int i=0;i<6;i++){liveID=invalid[i];assert(!allowed()&&!live_foreground(11,221));}
    liveID="com.ableton.live";assert(allowed());
    sourceChoice=(SourceChoice){.mode=HR_AUTO};
    liveID="com.apple.replayd";assert(!allowed());liveID="com.ableton.live";
    puts("PASS • Live, Logic, FL, browser and unknown app, aggregate and member, pin, name collision, default, mixed and stale writers, focus, release");
    assert(!close(open("pause.fixture",O_CREAT|O_RDWR,0600)));assert(!allowed());unlink("pause.fixture");
    assert(allowed());unlink("playing.fixture");assert(!allowed());
    assert(!chdir(".."));assert(!rmdir(dir));
    Heartbeat beat={0};Stream t={7412,65,110,1};
    assert(advancing(&beat,t,0)&&!advancing(&beat,t,9000000000ULL));
    t.seq++;assert(advancing(&beat,t,9000000001ULL));
    assert(decide(false,true,false,1,500000000,0,0)==WAIT);
    assert(decide(true,false,false,1,500000000,0,0)==EXISTING);
    assert(decide(true,false,false,0,300000000,0,0)==STABILIZE);
    assert(decide(true,false,false,0,500000000,0,0)==START);
    assert(decide(true,true,false,1,500000000,0,0)==HELD);
    assert(decide(true,false,true,0,500000000,0,0)==FAILED);
    puts("PASS • actual gate + mock HAL • idle, absent, browser, stale, solo Live, combined playback, handoff, mic mode, other output, foreign source, clock and state transitions");
    return 0;
}
