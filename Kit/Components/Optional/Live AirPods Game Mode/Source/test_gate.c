#define UNIT_TEST
#include "control.c"
#undef NDEBUG
#include <assert.h>

static int live=1,music=1,selected=1,realAirPods=1,pid=7412,mixed=0,mode=48000,appValid=1;
static int buddy=1;
static Status readMock(U o,const Address *a,U q,const void *arg,U *length,void *data){
    U k=a->key,s=a->scope;
#define GIVE(ptr,n) do{if(data){if(*length<(n))return -1;memcpy(data,(ptr),(n));}*length=(n);return 0;}while(0)
#define BOOLVAL(v) do{U ret=(v);GIVE(&ret,4);}while(0)
#define STR(v) do{const char *str=v;GIVE(&str,sizeof str);}while(0)
    if(o==1){
        if(k=='dOut')BOOLVAL(selected?12:19);
        if(k=='sOut')BOOLVAL(19);
        if(k=='dIn ')BOOLVAL(50);
        if(k=='dev#'){U devs[]={11,12,13,19};GIVE(devs,sizeof devs);}
        if(k=='prs#'){U ps[]={21,22,23};GIVE(ps,sizeof ps);}
    }
    if(o==11&&k=='uid ')STR("BlackHole2ch_UID");
    if(o==13&&k=='uid ')STR("local.live-airpods-stereo.bus");
    if(o==12&&k=='lnam')STR(realAirPods?"Sample AirPods Pro":"Other headphones");
    if(o==13&&k=='agrp')BOOLVAL(11);
    if(k=='tran')BOOLVAL(o==11?'virt':o==12?'blue':o==13?'grup':'bltn');
    if(k=='livn'||k=='gone')BOOLVAL(1);
    if(k=='nsrt'){double r=(o==12)?mode:48000;GIVE(&r,sizeof r);}
    if(k=='stm#'&&((o==11&&s==INPUT)||((o==12||o==13)&&s==OUTPUT)))BOOLVAL(41);
    if(o==41&&k=='sfmt'){Format f={48000,'lpcm',9,8,1,8,2,32,0};GIVE(&f,sizeof f);}
    if(k=='ppid')BOOLVAL(o==22?pid:o+200);
    if(k=='piro')BOOLVAL(o==21?live:o==22?music:buddy);
    if(k=='pbid')STR(o==21?"com.ableton.live":o==22&&appValid?"local.live-airpods-stereo":"example.browser");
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
    assert(decide(true,false,false,-1,500000000,0,0)==UNKNOWN);
    assert(decide(true,false,false,0,350000000,0,0)==START);
    assert(decide(true,false,false,0,349999999,0,0)==STABILIZE);
    assert(decide(true,false,false,0,350000000,0,700000000)==STABILIZE);
    assert(wait_until(250000000,350000000,250)==100);
    assert(wait_until(349000001,350000000,250)==1);
    assert(wait_until(250000000,735000000,250)==250);
    assert(!exclusive_start(pid)); /* another client already playing in the AirPods */
    buddy=0;assert(exclusive_start(pid)&&!exclusive_start(9999));
    selected=0;assert(!exclusive_start(pid));selected=1;
    music=0;assert(!exclusive_start(pid));music=1;
    /* Optional mark from a newer monitor, directly before shared=1. */
    const char *head="7412 playing\nsource=65 output=110 keep=110 inputBlocks=30 outputBlocks=1 underruns=0 "
        "sequence=9 warm=0 openings=1 missingFrames=0 longestShort=0";
    char text[512];
    snprintf(text,sizeof text,"%s shared=1 sourceLate=0 sinkLate=0 priorBeat=0 capture=0\n",head);
    assert(playing(text,0,&s)&&!s.waiting&&!s.resume&&!s.recent);
    snprintf(text,sizeof text,"%s exclusive=0 shared=1 sourceLate=0 sinkLate=0 priorBeat=0 capture=0\n",head);
    assert(playing(text,0,&s)&&s.waiting&&!s.resume&&s.seq==9&&!s.warm);
    snprintf(text,sizeof text,"%s exclusive=37 shared=1 sourceLate=0 sinkLate=0 priorBeat=0 capture=0\n",head);
    assert(playing(text,.7,&s)&&!s.waiting&&s.resume==37&&s.recent&&s.seq==9);
    assert(playing(text,.8,&s)&&s.resume==37&&!s.recent);
    const char *marks[]={"exclusive=","exclusive=07","exclusive=1x","exclusive=1234567890","exclusive=-1",
        "exclusive=+1","exclusive=1 exclusive=1","exclusive=1 capture=0","exclusive=1\t"};
    for(size_t i=0;i<sizeof marks/sizeof *marks;i++){
        snprintf(text,sizeof text,"%s %s shared=1 sourceLate=0 sinkLate=0 priorBeat=0 capture=0\n",head,marks[i]);
        assert(playing(text,0,&s)&&s.waiting&&!s.resume);
    }
    snprintf(text,sizeof text,"%s shared=1 exclusive=3 sourceLate=0 sinkLate=0 priorBeat=0 capture=0\n",head);
    assert(playing(text,0,&s)&&s.waiting&&!s.resume);
    /* Earlier monitors exactly as before: a shared report waits for the next one. */
    Stream parked={0},r={.pid=7412,.seq=9};
    assert(!shared_wait(&parked,r,true));
    assert(shared_wait(&parked,r,false)&&shared_wait(&parked,r,true));
    r.seq=10;assert(!shared_wait(&parked,r,true));
    /* Waiting never ends on a new report or silence alone. */
    parked=(Stream){0};r=(Stream){.pid=7412,.seq=11,.waiting=true};
    assert(shared_wait(&parked,r,true));
    r.seq=12;assert(shared_wait(&parked,r,true));
    /* A stale serial keeps waiting. A recent one ends it and holds through
       the 350 ms confirm. Once stale again it waits for a new report. */
    r.waiting=false;r.resume=4;
    assert(shared_wait(&parked,r,true));
    /* A stale run cannot become new by changing its age. */
    r.recent=true;assert(shared_wait(&parked,r,true));
    r.resume=5;assert(!shared_wait(&parked,r,true)&&!parked.pid);
    assert(!shared_wait(&parked,r,true));
    r.recent=false;assert(shared_wait(&parked,r,true)&&parked.resume==5);
    /* Another client during the confirm: that serial cannot end it again,
       a later heartbeat with fresh proof or a new serial can. */
    assert(shared_wait(&parked,r,false));
    r.recent=true;assert(shared_wait(&parked,r,true));
    r.seq=13;assert(!shared_wait(&parked,r,true));
    assert(shared_wait(&parked,r,false));
    r.resume=6;assert(!shared_wait(&parked,r,true));
    r.resume=7;assert(shared_wait(&parked,r,false)); /* never against current shared playback */
    parked=(Stream){.pid=99,.seq=13};r=(Stream){.pid=7412,.seq=13};
    assert(!shared_wait(&parked,r,true));
    puts("PASS • exclusive mark parsing, waiting after overlap, fresh proof, stale or repeated proof and earlier monitors");
    /* Second mark from the newest monitor: strike=, directly before
       exclusive=0. An earlier reader sees exclusive=0 shared=1 and waits. */
    snprintf(text,sizeof text,"%s exclusive=37 shared=1 sourceLate=0 sinkLate=0 priorBeat=0 capture=0\n",head);
    assert(playing(text,0,&s)&&s.resume==37&&!s.strike&&!s.lasting);
    snprintf(text,sizeof text,"%s strike=41 exclusive=0 shared=1 sourceLate=0 sinkLate=0 priorBeat=0 capture=0\n",head);
    assert(strstr(text," exclusive=0 shared=1 "));
    assert(playing(text,.7,&s)&&s.waiting&&!s.resume&&s.strike==41&&s.recent&&s.lasting&&s.seq==9);
    assert(playing(text,1.9,&s)&&s.strike==41&&!s.recent&&s.lasting);
    assert(playing(text,2.1,&s)&&s.strike==41&&!s.recent&&!s.lasting);
    const char *strikes[]={"strike= exclusive=0","strike=0 exclusive=0","strike=07 exclusive=0","strike=4x exclusive=0",
        "strike=1234567890 exclusive=0","strike=-1 exclusive=0","strike=+1 exclusive=0","strike=4 strike=4 exclusive=0",
        "strike=4 exclusive=3","strike=4 exclusive=00","strike=4 exclusive=0 exclusive=0","strike=4  exclusive=0",
        "strike=4\texclusive=0","exclusive=0 strike=4","strike=4 capture=0 exclusive=0","strike=4"};
    for(size_t i=0;i<sizeof strikes/sizeof *strikes;i++){
        snprintf(text,sizeof text,"%s %s shared=1 sourceLate=0 sinkLate=0 priorBeat=0 capture=0\n",head,strikes[i]);
        assert(playing(text,0,&s)&&s.waiting&&!s.resume&&!s.strike&&!s.lasting);
    }
    snprintf(text,sizeof text,"%s exclusive=0 shared=1 strike=4 sourceLate=0 sinkLate=0 priorBeat=0 capture=0\n",head);
    assert(playing(text,0,&s)&&s.waiting&&!s.resume&&!s.strike);
    /* A held strike=N never starts, for at most STRIKE_AGE. Only the very
       next serial, recent, from the same monitor and route ends the wait. */
    Stream held={0},pen={.pid=7412,.src=65,.sink=110,.seq=20,.waiting=true,.recent=true,.lasting=true,.strike=50};
    Stream con=pen;con.strike=51;
    assert(shared_wait(&held,pen,true)==2&&held.strike==50);
    pen.recent=false;assert(shared_wait(&held,pen,true)==2);  /* held while lasting */
    pen.seq=21;assert(shared_wait(&held,pen,true)==2);        /* a heartbeat carries it */
    assert(!shared_wait(&held,con,true)&&!shared_wait(&held,con,true)&&held.strike==50);
    con.recent=false;assert(shared_wait(&held,con,true)==1&&!held.strike); /* a stale confirm waits */
    assert(shared_wait(&held,con,true)==1);
    /* The confirm alone, or a stale N, never starts or holds anything new. */
    held=(Stream){0};con.recent=true;
    assert(shared_wait(&held,con,true)==2&&held.strike==51&&shared_wait(&held,con,true)==2);
    held=(Stream){0};assert(shared_wait(&held,pen,true)==1&&!held.strike);
    /* A skipped serial, another client, a mark-free withdrawal, another
       monitor or route each begin again from a new N. */
    pen.recent=true;
    Stream skip=pen;skip.strike=52;
    held=(Stream){0};assert(shared_wait(&held,pen,true)==2&&shared_wait(&held,skip,true)==2&&held.strike==52);
    held=(Stream){0};assert(shared_wait(&held,pen,true)==2);
    assert(shared_wait(&held,con,false)==1&&!held.strike&&shared_wait(&held,con,true)==2);
    Stream back=pen;back.strike=0;back.lasting=false;
    held=(Stream){0};assert(shared_wait(&held,pen,true)==2);
    assert(shared_wait(&held,back,true)==1&&!held.strike&&shared_wait(&held,con,true)==2);
    Stream away=con;away.pid=7413;
    held=(Stream){0};assert(shared_wait(&held,pen,true)==2&&shared_wait(&held,away,true)==2&&held.strike==51);
    away=con;away.sink=111;
    held=(Stream){0};assert(shared_wait(&held,pen,true)==2&&shared_wait(&held,away,true)==2);
    /* An expired hold waits. The serial wraps as the monitor's does. */
    held=(Stream){0};assert(shared_wait(&held,pen,true)==2);
    pen.recent=pen.lasting=false;assert(shared_wait(&held,pen,true)==1&&!held.strike);
    Stream top=con;top.strike=999999999;
    held=(Stream){0};assert(shared_wait(&held,top,true)==2);
    top.strike=1;assert(!shared_wait(&held,top,true));
    /* The original proof still ends a hold the original way. */
    pen.recent=pen.lasting=true;
    Stream proof={.pid=7412,.src=65,.sink=110,.seq=20,.resume=60,.recent=true};
    held=(Stream){0};assert(shared_wait(&held,pen,true)==2&&!shared_wait(&held,proof,true)&&!held.strike);
    /* The loop passes no START deadline while held. Policy still decides first. */
    assert(decide(true,false,false,0,900000000,0,~0ULL)==STABILIZE);
    assert(decide(true,false,false,1,900000000,0,~0ULL)==EXISTING);
    assert(decide(true,false,false,-1,900000000,0,~0ULL)==UNKNOWN);
    puts("PASS • strike mark parsing, hold without start, confirm only by the next serial, stale, skipped, shared, withdrawn or moved runs");
    PolicyWatch seen={0};
    Q start=1000000000ULL;
    assert(!policy_lost(&seen,-1,start+7999999999ULL,start));
    assert(policy_lost(&seen,-1,start+8000000000ULL,start));
    assert(!policy_lost(&seen,1,start+9000000000ULL,start));
    assert(!policy_lost(&seen,0,start+10000000000ULL,start));
    assert(!policy_lost(&seen,-1,start+10799999999ULL,start));
    assert(policy_lost(&seen,0,start+10800000000ULL,start));
    assert(!policy_lost(&seen,1,start+10900000000ULL,start)&&!seen.absent);
    assert(!policy_lost(&seen,-1,start+11000000000ULL,start));
    assert(!policy_lost(&seen,0,start+11500000000ULL,start));
    assert(policy_lost(&seen,-1,start+11800000000ULL,start));
    puts("PASS • initial safety timer, concurrent playback, unknown policy and bounded interruptions");
    puts("PASS • actual gate + mock HAL • idle, absent, browser, stale, solo Live, combined playback, handoff, mic mode, other output, foreign source, clock and state transitions");
    return 0;
}
