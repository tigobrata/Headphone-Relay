/* No devices, processes, files or audio. Drive the monitor's startup
   recovery rule with a virtual 48 kHz / 512 clock and 120 ms control ticks. */
#include "recovery.h"
#undef NDEBUG
#include <assert.h>
#include <stdio.h>

typedef struct {
    Recovery t;
    RecoveryTick k;
    uint64_t start,outPause,inPause;
    bool audible,stallOut,stallIn;
} Run;
/* A new opening: open_sink has zeroed every count. No tick yet. */
static void begin(Run *r,uint32_t opening){
    uint64_t at=r->k.now+5000000000ULL;
    r->k=(RecoveryTick){.now=at,.opening=opening,.sink=115,.steady=true};
    r->start=at;r->outPause=r->inPause=0;
    r->audible=true;r->stallOut=r->stallIn=false;
}
static bool advance(Run *r,uint64_t ms){
    uint64_t ns=ms*1000000ULL;
    r->k.now+=ns;
    if(r->stallOut)r->outPause+=ns;
    if(r->stallIn)r->inPause+=ns;
    uint64_t run=r->k.now-r->start;
    r->k.out=(run-r->outPause)*48000/512/1000000000ULL;
    r->k.in=800+(run-r->inPause)*48000/512/1000000000ULL;
    if(r->audible)r->k.sound=r->k.now;
    return recovery_step(&r->t,r->k);
}
static void miss(Run *r,uint64_t reads,uint64_t frames,uint32_t longest){
    r->k.reads=reads;r->k.frames=frames;r->k.longest=longest;
}
/* Index of the first eligible 120 ms tick, or 0. */
static int until(Run *r,int limit){
    for(int i=1;i<=limit;i++)if(advance(r,120))return i;
    return 0;
}
static int count(Run *r,int ticks){
    int n=0;
    for(int i=0;i<ticks;i++)n+=advance(r,120);
    return n;
}
/* Opening, first tick, then one 116-frame miss on the 0.12 s tick. */
static void one_miss(Run *r,uint32_t opening){
    begin(r,opening);assert(!advance(r,0));
    miss(r,1,116,116);assert(!advance(r,120));
}
int main(void){
    assert(startup_faults(1,1,1)&&startup_faults(1,116,116)&&startup_faults(10,1117,221)&&startup_faults(10,5120,512));
    assert(!startup_faults(0,0,0)&&!startup_faults(0,116,116)&&!startup_faults(11,1200,221));
    assert(!startup_faults(1,116,0)&&!startup_faults(1,513,513)&&!startup_faults(1,115,116));
    assert(!startup_faults(2,1,1)&&!startup_faults(2,233,116)&&!startup_faults(3,2,1));
    assert(recovery_cadence(120000000,11,.5)&&recovery_cadence(120000000,12,.5)&&recovery_cadence(1000000,0,.5));
    assert(!recovery_cadence(120000000,0,.5)&&!recovery_cadence(120000000,40,.5));
    assert(recovery_cadence(12000000000ULL,1125,.1)&&!recovery_cadence(12000000000ULL,900,.1)&&
           !recovery_cadence(12000000000ULL,1400,.1));
    Run r={0};

    /* One startup miss: eligible exactly 12 s of audible playback after it.
       Then playback, the silent tail, a focused pause and a resume stay
       eligible while every tick verifies. A later miss revokes at once and
       for the rest of this opening. A new opening starts from zero. */
    one_miss(&r,1);
    assert(until(&r,200)==100);
    assert(count(&r,100)==100);
    r.audible=false;assert(count(&r,19)==19);
    r.k.warm=true;assert(count(&r,60)==60);
    r.k.warm=false;r.audible=true;assert(count(&r,10)==10);
    r.k.reads=2;r.k.frames=117;assert(!advance(&r,120));
    assert(!until(&r,500));
    begin(&r,2);assert(!advance(&r,0));assert(!until(&r,300)); /* clean: never carries evidence */

    /* Counts already present on an opening's first tick are startup. */
    begin(&r,3);miss(&r,3,300,116);assert(!advance(&r,0));
    assert(until(&r,200)==100);

    /* Ten misses ending at 8.64 s, with realignments: 12 s after the last. */
    one_miss(&r,4);
    assert(!count(&r,70));
    miss(&r,10,1117,221);r.k.aligned=7;assert(!advance(&r,120));
    assert(until(&r,200)==100);

    /* Elapsed silence never counts, however long. */
    begin(&r,5);assert(!advance(&r,0));
    miss(&r,1,116,116);r.audible=false;assert(!advance(&r,120));
    assert(!until(&r,400));
    r.audible=true;assert(until(&r,200)==101);

    /* A brief silence before qualifying restarts the full run. */
    one_miss(&r,6);
    assert(!count(&r,90));
    r.audible=false;assert(!advance(&r,240));r.audible=true;
    assert(until(&r,200)==101);

    /* An early wake before the next block adds nothing and interrupts nothing. */
    one_miss(&r,7);
    assert(!count(&r,50));
    r.audible=false;assert(!advance(&r,5));r.audible=true;
    assert(until(&r,200)==50);

    /* Jittered control ticks at the normal cadence still qualify on time. */
    one_miss(&r,8);
    int i=0;bool ok=false;
    for(;i<200&&!ok;i++)ok=advance(&r,i%2?140:100);
    assert(ok&&i==100);

    /* Before qualifying, capture, another state, size, rate or keeper, a
       warm pause, a late tick, stalled output or input, or a late callback
       during startup each restart the whole 12 s, not from the miss. */
    for(int kind=0;kind<6;kind++){
        one_miss(&r,10+kind);
        assert(!count(&r,50));
        switch(kind){
        case 0:r.k.steady=false;assert(!advance(&r,120));r.k.steady=true;break;
        case 1:r.k.warm=true;assert(!advance(&r,120));r.k.warm=false;break;
        case 2:assert(!advance(&r,400));break;
        case 3:r.stallOut=true;assert(!advance(&r,120));r.stallOut=false;break;
        case 4:r.stallIn=true;assert(!advance(&r,120));r.stallIn=false;break;
        case 5:r.k.sinkLate++;assert(!advance(&r,120));break;
        }
        int first=until(&r,200);
        assert(first>=100&&first<=101);
    }

    /* After qualifying, during a verified quiet edge, each problem revokes
       on that very tick. A later miss, late callback or realignment ends it
       for this opening. Otherwise only a new uninterrupted 12 s of audible
       playback restores it. */
    for(int kind=0;kind<6;kind++){
        one_miss(&r,20+kind);
        assert(until(&r,200)==100);
        r.k.warm=true;r.audible=false;assert(count(&r,10)==10);
        switch(kind){
        case 0:r.k.steady=false;break;
        case 1:r.stallOut=true;break;
        case 2:r.k.sourceLate++;break;
        case 3:r.k.aligned++;break;
        case 4:r.k.reads=2;r.k.frames=117;break;
        case 5:break;
        }
        assert(!advance(&r,kind==5?400:120));
        r.k.steady=true;r.stallOut=false;r.k.warm=false;r.audible=true;
        int again=until(&r,400);
        assert((kind>=2&&kind<=4)?!again:(again>=100&&again<=101));
    }

    /* Repeated misses every 4.8 s: the third one, past startup, spoils it. */
    one_miss(&r,30);
    int hits=0;
    for(int k=1;k<=500;k++){
        if(k%40==0){r.k.reads++;r.k.frames++;}
        hits+=advance(&r,120);
    }
    assert(!hits);

    /* Too many or implausible startup counts never qualify. */
    const uint64_t bad[][3]={{11,1200,221},{1,513,513},{2,1,1},{1,117,116},{1,100,116},{1,116,0}};
    for(int k=0;k<6;k++){
        begin(&r,40+k);assert(!advance(&r,0));
        miss(&r,bad[k][0],bad[k][1],(uint32_t)bad[k][2]);assert(!advance(&r,120));
        assert(!until(&r,400));
    }

    /* Startup ends with block 940, about 10.03 s. */
    one_miss(&r,50);
    assert(!count(&r,81));
    r.k.reads=2;r.k.frames=232;assert(!advance(&r,120)); /* 9.96 s, block 933 */
    assert(until(&r,200)==100);
    one_miss(&r,51);
    assert(!count(&r,82));
    r.k.reads=2;r.k.frames=232;assert(!advance(&r,120)); /* 10.08 s, block 945 */
    assert(!until(&r,400));
    /* Blocks that lag after an early stall cannot stretch it past 10.5 s. */
    one_miss(&r,52);
    r.stallOut=true;assert(!count(&r,10));r.stallOut=false;
    assert(!count(&r,78));
    r.k.reads=2;r.k.frames=232;assert(!advance(&r,120)); /* 10.80 s, block 900 */
    assert(!until(&r,400));

    /* Losing the output forgets everything. The same counts are not carried. */
    one_miss(&r,60);
    assert(until(&r,200)==100);
    r.k.sink=0;assert(!advance(&r,120));
    r.k.sink=115;assert(!until(&r,400));

    puts("PASS startup misses: 12 s of fresh audible blocks, prompt revocation, no silence, later miss, timing or capture credit");
    return 0;
}
