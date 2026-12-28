/* Exercise the actual status writer and consumer on a simulated clock.
   A first miss after a quiet edge revokes even a previously clean report.
   Refuse to carry that report forward if an atomic replacement fails. */
#undef NDEBUG
#include <assert.h>
#include "audio.h"
static Q virtualTime;
static Q simulation_time(void){return virtualTime;}
#define nanos() simulation_time()
#define UNIT_TEST 1
static int failNext;
static int simulate_publish(const char *src,const char *dst){
    if(failNext){failNext=0;return -1;}
    return rename(src,dst);
}
#define rename simulate_publish
#include "handoff.c"
#undef rename
#include "automatic.h"
static U queries;
static Status read_sim(U obj, const Address *a, U q,const void *ignored, U *len,void *v){
    assert(obj==103&&a->scope==OUTPUT&&*len==4);
    assert(a->key=='ltnc'||a->key=='saft');
    *(U*)v=a->key=='ltnc'?7680:0; queries++;return 0;
}
/* No process list: the exclusive check reads unknown and adds no mark. */
static Status no_list(U obj,const Address *a,U q,const void *ignored,U *len){return -1;}
static bool quiet_report_matches(bool recovered){
    char data[1024]={0};OutputReport r={0};
    FILE *f=fopen(stateFile,"r");
    assert(f&&fread(data,1,sizeof data-1,f)>0);assert(!fclose(f));
    return auto_observe(data,&r)&&r.warm&&!!r.recovered==recovered;
}
static void tick(bool audible){
    virtualTime+=120000000;inputTicks+=11;outputTicks+=11;
    if(audible)lastSound=virtualTime;
    warm=!audible&&virtualTime-lastSound>=grace;
    report("playing");
}
static void trial(bool early,bool failure){
    output=keeper=(Client){0};warm=false;report("idle, AirPods released");
    input=(Client){102};output=keeper=(Client){103};openings++;
    inputTicks=outputTicks=0;
    shortReads=missedFrames=longestShort=(early?1:0);
    for(int k=0;k<200;k++)tick(k<175);
    assert(quiet_report_matches(early));
    int last=sequence;
    failNext=failure;
    shortReads++;missedFrames++;longestShort=1;
    tick(false);
    assert(!failNext&&sequence==last+1);
    if(failure){
        assert(access(stateFile,F_OK)<0&&errno==ENOENT);
        tick(false);assert(sequence==last+2);
    }
    assert(!quiet_report_matches(false)&&!quiet_report_matches(true));
}
static void group_with_late_block(bool failure){
    output=keeper=(Client){0};warm=false;report("idle, AirPods released");
    input=(Client){102};output=keeper=(Client){103};openings++;
    shortReads=missedFrames=longestShort=inputTicks=outputTicks=sinkLate=bridge->sourceLate=0;
    for(int k=0;k<=32;k++)tick(k<=12&&k%4==0);
    char data[1024];double age;OutputReport first,last;
    assert(auto_read(stateFile,data,sizeof data,&age)&&auto_observe(data,&first)&&first.bursts);
    /* A delayed callback just after the quiet edge revokes this evidence
       before a switch. Failed writes must also retire the old report. */
    failNext=failure;sinkLate=1;tick(false);
    if(failure){
        assert(!failNext&&access(stateFile,F_OK)<0&&errno==ENOENT);
        tick(false);
    }
    assert(auto_read(stateFile,data,sizeof data,&age)&&auto_observe(data,&last));
    assert(!last.bursts&&!continuing_silence(first,last));
    sinkLate=0;
}
int main(void){
    AudioObjectGetPropertyData=read_sim;AudioObjectGetPropertyDataSize=no_list;
    virtualTime=10000000000ULL;
    inID=102;outID=103;inputSize=outputSize=512;inHz=outHz=48000;
    char dir[]="./publication.XXXXXX";
    assert(mkdtemp(dir));
    assert(snprintf(stateFile,sizeof stateFile,"%s/status",dir)<(int)sizeof stateFile);
    trial(false,false);trial(true,false);trial(false,true);trial(true,true);
    /* Fail the first update after a warm edit. Do not leave a stale
       quiet record for the route guard while a fresh note plays. */
    for(int k=0;k<2;k++){
        output=keeper=(Client){0};warm=false;report("idle, AirPods released");
        output=keeper=(Client){103};openings++;
        shortReads=missedFrames=longestShort=inputTicks=outputTicks=0;
        for(int i=0;i<200;i++)tick(i<175);
        assert(quiet_report_matches(false));
        int before=sequence;
        failNext=1;capturing=k;
        tick(!capturing);
        assert(!failNext&&sequence==before+1);
        assert(access(stateFile,F_OK)<0&&errno==ENOENT);
        tick(!capturing);
        assert(sequence==before+2&&!quiet_report_matches(false));
        capturing=false;
    }
    group_with_late_block(false);group_with_late_block(true);
    assert(queries>0&&!AudioDeviceStart);
    assert(!unlink(stateFile)&&!rmdir(dir));
    puts("PASS late misses revoke both clean and recovered pauses. A failed publication retries on the next tick.");
    return 0;
}
