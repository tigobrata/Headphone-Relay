/* Single-producer and single-consumer stereo queue. No allocation on the audio threads. */
#pragma once
#include <stdatomic.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#define LENGTH 131072u
#define MASK (LENGTH-1)
_Static_assert(ATOMIC_LLONG_LOCK_FREE==2,"64-bit atomics required");
typedef struct { _Atomic uint64_t end,writing,slot[LENGTH]; } Ring;
typedef struct {
    double pos,step,hz,mean,correction,ready;
    uint32_t target,starved,alignments;
    uint64_t played;
} Reader;
/* Original two-block latency target. No extra scheduling reserve. */
static uint32_t queue_goal(uint32_t output,double inHz,double outHz,uint32_t input){
    return (uint32_t)ceil(output*inHz/outHz)+input;
}
static void ring_init(Ring *r){
    atomic_store(&r->end,0);atomic_store(&r->writing,0);
    for(uint32_t i=0;i<LENGTH;i++)atomic_store_explicit(&r->slot[i],0,memory_order_relaxed);
}
static uint64_t ring_end(Ring *r){return atomic_load_explicit(&r->end,memory_order_acquire);}
static uint64_t ring_push(Ring *r,const float *s,uint32_t n){
    uint64_t end=ring_end(r);
    atomic_store(&r->writing,end+n);
    for(uint32_t i=0;i<n;i++){
        uint64_t pair; memcpy(&pair,s+2*i,8);
        atomic_store_explicit(&r->slot[(end+i)&MASK],pair,memory_order_relaxed);
    }
    atomic_store_explicit(&r->end,end+n,memory_order_release);return end+n;
}
static void reader_init(Reader *q,uint64_t start,double in,double out,uint32_t target){
    *q=(Reader){.pos=(double)start,.step=in/out,.hz=out,.target=target,.mean=target};
}
static double reader_position(Reader *q){return q->pos;}
static inline void frame(Ring *r,uint64_t index,float *v){
    uint64_t pair=atomic_load_explicit(&r->slot[index&MASK],memory_order_relaxed);
    memcpy(v,&pair,8);
}
static inline void interpolate(Ring *r,double at,float *s){
    uint64_t i=(uint64_t)at;
    double part=at-i;
    frame(r,i,s);
    if(part>0){
        float next[2];frame(r,i+1,next);
        s[0]+=(next[0]-s[0])*part;s[1]+=(next[1]-s[1])*part;
    }
}
static uint32_t ring_pull(Ring *r,Reader *q,float *out,uint32_t n){
    uint64_t end=ring_end(r);
    double amount=(double)end-q->pos;
    double previous=q->pos;
    uint32_t overlap=0;
    /* A Bluetooth timing step can leave many blocks queued. Clock drift correction
       at a few hundred ppm cannot clear them in musical time. Only skip forward.
       Allow a whole extra source block of normal scheduling jitter. */
    double margin=fmax((double)q->target,q->step*q->hz*.004);
    if(amount>=q->target+margin || amount<0){
        if(amount<0)q->pos=(double)end;
        else{
            q->pos=(double)(end-q->target);
            if(!q->starved && amount<LENGTH-2*n-2){
                overlap=(uint32_t)fmin(n,fmin(q->hz*.0025,(q->pos-previous)/q->step));
            }
            q->alignments++;
        }
        q->mean=q->target;q->correction=0;
    }
    q->ready=(double)end-q->pos;
    uint64_t first=(uint64_t)(overlap?previous:q->pos);
    /* Smooth asynchronous hardware clock differences. Do not chase individual callback jitter. */
    double dt=n/q->hz;
    q->mean+=fmin(1.,dt/.6)*((double)end-q->pos-q->mean);
    double err=q->mean-q->target;
    double dead=fmax(1.,q->target*.17);
    double adjust=fabs(err)>dead?copysign(fmin(.0006,(fabs(err)-dead)/q->hz*.25),err):0;
    if(q->played>q->hz*.4)q->correction+=fmin(1.,dt*1.5)*(adjust-q->correction);
    double step=q->step*(1.+q->correction);
    uint32_t k=0;
    for(;k<n;k++){
        uint64_t i=(uint64_t)q->pos;
        double fract=q->pos-i;
        if(i>=end||(fract>0&&i+1>=end))break;
        float *s=out+2*k;
        interpolate(r,q->pos,s);
        if(k<overlap){
            float old[2];
            interpolate(r,previous+step*k,old);
            double a=(double)(k+1)/overlap;
            a=a*a*(3.-2.*a);
            s[0]+=(old[0]-s[0])*(1.-a);
            s[1]+=(old[1]-s[1])*(1.-a);
        }else if(q->starved && k<32){
            float a=(float)(k+1)/32.f;
            s[0]*=a;s[1]*=a;
        }
        if(!isfinite(s[0]))s[0]=0;
        if(!isfinite(s[1]))s[1]=0;
        q->pos+=step;
    }
    if(atomic_load(&r->writing)>first+LENGTH){k=0;q->pos=ring_end(r);}
    if(k<n){
        uint32_t fade=k<32?k:32;
        for(uint32_t j=0;j<fade;j++){
            float a=(float)j/fade;
            out[2*(k-1-j)]*=a;out[2*(k-1-j)+1]*=a;
        }
        memset(out+2*k,0,8*(n-k));
    }
    q->starved=(k<n);
    q->played+=k;
    return k;
}
