/* Cold-start attack rescue for the first realigned ring_pull. Include after clock_buffer.h.
   Reads only: the Ring and Reader are never written. No allocation, locks, logs or clock calls.
   On true the 512 output frames are the first source block, byte-exact. On false out is untouched. */
#pragma once
enum{COLD_BLOCK=512,COLD_TARGET=1024,COLD_TAIL=32,COLD_STALE=12000};
/* Both channels exactly +0 or -0. Subnormals, NaN, Inf and any other data fail. */
static inline bool cold_zero(uint64_t pair){return (pair&0x7fffffff7fffffffULL)==0;}
static bool cold_rescue(Ring *r,const Reader *q,uint64_t origin,float *out,uint32_t n){
    if(!r||!q||!out||n!=COLD_BLOCK)return false;
    /* Only 48 kHz in and out, 512:512, target 1024, after exactly one realigned block
       with no starvation and no clock correction. Values left by ring_pull are exact. */
    if(q->played!=n||q->alignments!=1||q->target!=COLD_TARGET||q->starved||
       q->hz!=48000.||q->step!=1.||q->ready!=(double)COLD_TARGET||
       q->correction!=0.||q->mean!=(double)COLD_TARGET)return false;
    if(!(q->pos>=0.&&q->pos<9007199254740992.))return false;
    uint64_t pos=(uint64_t)q->pos;
    if((double)pos!=q->pos||pos<origin||pos-origin<(uint64_t)n+COLD_TARGET)return false;
    uint64_t skipped=pos-origin-n;
    uint64_t seen=pos-n+COLD_TARGET; /* ring end observed by that pull */
    if(seen-origin>COLD_STALE)return false;
    uint64_t end=ring_end(r);
    uint64_t writing=atomic_load_explicit(&r->writing,memory_order_acquire);
    /* No ring reset, the silent tail is already written and the origin slot is intact. */
    if(end<seen||end<pos+COLD_TAIL||writing<end||writing>origin+LENGTH)return false;
    /* Stage so that what is validated is exactly what is written, and only after the final check. */
    uint64_t block[COLD_BLOCK];
    bool onset=false;
    for(uint32_t k=0;k<COLD_BLOCK;k++){
        uint64_t pair=atomic_load_explicit(&r->slot[(origin+k)&MASK],memory_order_relaxed);
        uint32_t bits[2];float v[2];
        memcpy(bits,&pair,8);memcpy(v,&pair,8);
        for(int c=0;c<2;c++){
            if((bits[c]&0x7f800000u)==0x7f800000u||!(fabsf(v[c])<=1.f))return false;
            if(fabsf(v[c])>.00032f)onset=true; /* signal_present threshold */
        }
        block[k]=pair;
    }
    if(!onset)return false;
    /* Everything skipped, the returned block and the next 32 frames must be digital zeros. */
    for(uint64_t i=origin+COLD_BLOCK;i<pos+COLD_TAIL;i++)
        if(!cold_zero(atomic_load_explicit(&r->slot[i&MASK],memory_order_relaxed)))return false;
    /* out must be what ring_pull produced from this state: the faded origin frames over zeros,
       then exact zeros. Same overlap formula as ring_pull, 120 frames here. */
    uint32_t fade=(uint32_t)fmin(n,fmin(q->hz*.0025,(double)skipped/q->step));
    for(uint32_t k=0;k<n;k++){
        uint32_t was[2],src[2];
        memcpy(was,out+2*k,8);memcpy(src,block+k,8);
        for(int c=0;c<2;c++){
            uint32_t mag=was[c]&0x7fffffffu;
            if(k<fade?mag>(src[c]&0x7fffffffu):mag!=0)return false;
        }
    }
    atomic_thread_fence(memory_order_acquire);
    uint64_t after=atomic_load_explicit(&r->writing,memory_order_relaxed);
    if(after<writing||after>origin+LENGTH||ring_end(r)<end)return false;
    memcpy(out,block,sizeof block);
    return true;
}
