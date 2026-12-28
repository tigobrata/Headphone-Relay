/* Fresh eligibility after startup output misses. Control thread only. No
   audio callback, buffer, queue or mode reads or writes any of this. The
   monitor keeps reporting its cumulative underruns and missing frames. This
   only decides whether a later long clean run on the same opening may add
   evidence, which the panel and RouteGuard check against those same counts.
   Nothing is stored. A new opening starts over from its own zeroed counts. */
#pragma once
#include <stdbool.h>
#include <stdint.h>
/* A finite startup burst: one to ten short blocks, each no longer than one
   512-frame block, every count change seen within the first 940 output
   blocks, about 10 s at 48 kHz, and within 10.5 s of the first tick. */
#define RECOVERY_SHORTS 10u
#define RECOVERY_LONGEST 512u
#define RECOVERY_BLOCKS 940u
#define RECOVERY_STARTUP 10500000000ULL
/* Then 12 s of uninterrupted audible progress. A control tick later than
   0.3 s interrupts it. Sound counts only while current at both ticks. */
#define RECOVERY_CLEAN 12000000000ULL
#define RECOVERY_TICK 300000000ULL
#define RECOVERY_CURRENT 60000000ULL
/* Parser floor. A qualified opening has passed about 12 s of blocks. */
#define RECOVERY_MIN_BLOCKS 1000u

static bool startup_faults(uint64_t reads,uint64_t frames,uint64_t longest){
    return reads>=1&&reads<=RECOVERY_SHORTS&&longest>=1&&longest<=RECOVERY_LONGEST&&
        frames>=longest+(reads-1)&&frames<=reads*longest;
}
/* 48 kHz / 512 completes 93.75 blocks per second. Allow a fraction of
   scheduling jitter and three blocks either way. A stall fails. */
static bool recovery_cadence(uint64_t ns,uint64_t blocks,double slack){
    double expect=(double)ns*(48000./512.)*1e-9;
    return (double)blocks+3.>=expect*(1.-slack)&&(double)blocks<=expect*(1.+slack)+3.;
}
typedef struct {
    uint64_t now,sound,in,out;    /* tick, lastSound, input and output blocks */
    uint64_t reads,frames;        /* cumulative short reads and missing frames */
    uint32_t longest,aligned,sourceLate,sinkLate;
    uint32_t opening,sink;        /* this opening, sink 0 without an output */
    bool steady; /* playing on that output and its keeper, 512 in and out at 48 kHz, no capture */
    bool warm;
} RecoveryTick;
typedef struct {
    RecoveryTick last;
    uint64_t opened,since,sinceIn,sinceOut,heard;
    bool open,spoiled,qualified;
} Recovery;
/* One control tick. True while this opening holds bounded startup misses
   followed by qualified fresh evidence. Any change of misses, late
   callbacks or realignments after startup spoils the opening for good.
   A late tick, stalled or irregular blocks, capture, another state, size,
   rate or keeper ends the run at once, and so do silence and a warm pause
   until it has qualified. After that the quiet edge stays eligible only
   while every tick is still verified. Elapsed silence never adds time. */
static bool recovery_step(Recovery *t,RecoveryTick k){
    if(!k.sink||!k.opening){*t=(Recovery){0};return false;}
    RecoveryTick p=t->last;
    bool first=!t->open||k.sink!=p.sink||k.opening!=p.opening;
    if(first){
        /* open_sink zeroes every count. Compare the first tick with zero. */
        *t=(Recovery){.open=true,.opened=k.now};
        p=(RecoveryTick){.now=k.now,.sink=k.sink,.opening=k.opening};
    }
    t->last=k;
    bool event=k.reads!=p.reads||k.frames!=p.frames||k.longest!=p.longest||
        k.aligned!=p.aligned||k.sourceLate!=p.sourceLate||k.sinkLate!=p.sinkLate;
    if(event&&(k.out>RECOVERY_BLOCKS||k.now<t->opened||k.now-t->opened>RECOVERY_STARTUP))t->spoiled=true;
    uint64_t step=k.now-p.now;
    bool current=k.sound&&k.sound+RECOVERY_CURRENT>=k.now;
    bool fresh=!first&&!event&&!t->spoiled&&k.steady&&p.steady&&k.now>p.now&&step<=RECOVERY_TICK&&
        k.in>=p.in&&k.out>=p.out&&k.sound>=p.sound&&
        recovery_cadence(step,k.in-p.in,.5)&&recovery_cadence(step,k.out-p.out,.5)&&
        (t->qualified||(!k.warm&&current));
    if(!fresh){
        t->qualified=false;t->heard=0;t->since=k.now;t->sinceIn=k.in;t->sinceOut=k.out;
        return false;
    }
    if(!t->qualified){
        if(p.sound&&p.sound+RECOVERY_CURRENT>=p.now&&k.sound>p.sound)
            t->heard+=k.sound-p.sound<step?k.sound-p.sound:step;
        uint64_t span=k.now-t->since;
        t->qualified=t->heard>=RECOVERY_CLEAN&&startup_faults(k.reads,k.frames,k.longest)&&
            recovery_cadence(span,k.in-t->sinceIn,.1)&&recovery_cadence(span,k.out-t->sinceOut,.1);
    }
    return t->qualified&&startup_faults(k.reads,k.frames,k.longest);
}
