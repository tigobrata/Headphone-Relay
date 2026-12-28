/* Warm catch-up attack rescue for one forced forward realignment in normal output.
   Include after clock_buffer.h and cold.h. Reads only: the Ring and both Readers are
   never written. No allocation, locks, OS calls, logs or clock reads. Stack is one
   512-frame stereo staging block plus scalars. Cost is bounded: under 2,120 slot loads
   and two 512-frame passes, only on a pull that just realigned.

   Assumptions, all checked. Otherwise false and out is untouched:
   - before is a copy of the cursor taken immediately before the real ring_pull,
     after is the cursor that pull left, and out is that pull's own full output.
   - 48 kHz in and out, step exactly 1, 512 frames, target 1024, neither pull starved,
     before.played>=512, after.played=before.played+512, exactly one new alignment.
     Under these bounds ring_pull's forced branch leaves an integer
     after.pos=end-512, ready=mean=1024 and correction=0, and it crossfades the
     first 120 frames from before.pos (old) into end-1024 (new).
   - The forced jump (after.pos-512)-before.pos lies in 1024..1536. before.pos may be
     fractional. The ring end that pull saw is after.pos+512.
   Content, exact bits with no tolerance and no low-level tail removal:
   - Frames [floor(before.pos)-32, floor(before.pos)] and [after.pos, after.pos+32)
     are stereo digital zeros (+0 or -0 on both channels).
   - Between them every frame is a zero except one compact span. The span has at most
     512 frames and no run of 32 or more zero frames inside. Its first frame is after
     floor(before.pos), or one frame later when the phase is within .002 of the next
     frame, because a negative correction (at most .0006) may already have
     interpolated it. Its last frame is no later than the returned block's last frame.
     Every nonzero sample is a normal float with |v|<=1 (no subnormal, Inf or NaN),
     and the peak exceeds .00032 (the signal_present threshold).
   Placement. Frames are copied byte-exact, everything else is +0, nothing is mixed:
   - Starts in the returned window: its normal offset. Only overlap attenuation can
     make this differ from out. An unattenuated block returns false.
   - Straddles the jump target: offset 0.
   - Entirely early and starting in the first 120 frames from floor(before.pos): its
     original offset from floor(before.pos), only if it ends inside the block.
     Otherwise false.
   - Wholly skipped: offset 0.
   true means out was replaced. false means out, the Ring and both Readers are untouched. */
#pragma once
#include <stdbool.h>
enum{PRESSURE_BLOCK=512,PRESSURE_TARGET=1024,PRESSURE_FADE=120,PRESSURE_GUARD=32,
     PRESSURE_SPAN=512,PRESSURE_MIN_JUMP=1024,PRESSURE_MAX_JUMP=1536,PRESSURE_STALE=4096};
/* Channel c magnitude bits. For finite floats these order like |v|. */
static inline uint32_t pressure_mag(uint64_t pair,int c){return (uint32_t)(pair>>(c?32:0))&0x7fffffffu;}
/* A validated frame. Outside [start,last] every scanned frame is a stereo zero. */
static inline uint64_t pressure_at(const uint64_t *span,uint64_t start,uint64_t last,uint64_t i){
    return i>=start&&i<=last?span[i-start]:0;
}
/* Keep the staging block off the normal audio callback stack. */
static __attribute__((noinline)) bool pressure_rescue(Ring *r,const Reader *before,const Reader *after,float *out,uint32_t n){
    if(!r||!before||!after||!out||n!=PRESSURE_BLOCK)return false;
    /* Exactly one new forced alignment in this pull. Ordinary blocks leave here. */
    if(after->alignments==0||after->alignments-1u!=before->alignments)return false;
    if(before->hz!=48000.||after->hz!=48000.||before->step!=1.||after->step!=1.||
       before->target!=PRESSURE_TARGET||after->target!=PRESSURE_TARGET)return false;
    if(before->starved||after->starved||before->played<PRESSURE_BLOCK||
       before->played>UINT64_MAX-PRESSURE_BLOCK||after->played!=before->played+PRESSURE_BLOCK)return false;
    /* Exact values ring_pull leaves after a forced jump. Prior correction is within its cap. */
    if(after->ready!=(double)PRESSURE_TARGET||after->mean!=(double)PRESSURE_TARGET||after->correction!=0.)return false;
    if(!isfinite(before->mean)||!isfinite(before->ready)||!(fabs(before->correction)<=.00061))return false;
    const double limit=4503599627370496.; /* 2^52, so a fractional phase is still exact */
    if(!(before->pos>=(double)PRESSURE_GUARD&&before->pos<limit&&after->pos>=0.&&after->pos<limit))return false;
    uint64_t next=(uint64_t)after->pos;
    if((double)next!=after->pos)return false;
    double jump=(after->pos-PRESSURE_BLOCK)-before->pos; /* exact: both below 2^52 */
    if(!(jump>=PRESSURE_MIN_JUMP&&jump<=PRESSURE_MAX_JUMP))return false;
    /* Same overlap formula as ring_pull. */
    uint32_t fade=(uint32_t)fmin(n,fmin(after->hz*.0025,jump/after->step));
    if(fade!=PRESSURE_FADE)return false;
    uint64_t base=(uint64_t)before->pos;          /* floor, ring_pull's overlap origin */
    uint64_t dest=next-PRESSURE_BLOCK;            /* forced position, end-1024 */
    uint64_t seen=dest+PRESSURE_TARGET;           /* ring end observed by that pull */
    uint64_t low=base-PRESSURE_GUARD,high=next+PRESSURE_GUARD; /* scanned [low,high), all below seen */
    uint64_t end=ring_end(r);
    uint64_t writing=atomic_load_explicit(&r->writing,memory_order_acquire);
    /* No reset or stale state, and nothing that is scanned has been overwritten. */
    if(end<seen||writing<end||writing-seen>PRESSURE_STALE||writing>low+LENGTH)return false;
    uint64_t first=base+1;                        /* never a frame prior interpolation used */
    if(before->pos-(double)base>=1.-.002)first++;
    /* Stage while validating, so what is checked is exactly what is written. */
    uint64_t span[PRESSURE_SPAN];
    uint64_t start=0,last=0;
    bool found=false,loud=false;
    for(uint64_t i=low;i<high;i++){
        uint64_t pair=atomic_load_explicit(&r->slot[i&MASK],memory_order_relaxed);
        if(!(pair&0x7fffffff7fffffffULL)){
            if(found&&i-start<PRESSURE_SPAN)span[i-start]=pair;
            continue;
        }
        if(i<first||i>=next)return false;         /* guards, a used frame, or beyond the block */
        if(found&&(i-last>PRESSURE_GUARD||i-start>=PRESSURE_SPAN))return false; /* separate or long */
        for(int c=0;c<2;c++){
            uint32_t m=pressure_mag(pair,c);
            if(m&&(m<0x00800000u||m>0x3f800000u))return false; /* subnormal, >1, Inf or NaN */
            float v;memcpy(&v,&m,sizeof v);
            if(v>.00032f)loud=true;
        }
        if(!found){found=true;start=i;}
        span[i-start]=pair;
        last=i;
    }
    if(!found||!loud)return false;
    uint32_t len=(uint32_t)(last-start+1),at;
    if(start>=dest)at=(uint32_t)(start-dest);     /* in the returned window, ends by its last frame */
    else if(last>=dest)at=0;                      /* straddles the jump target */
    else if(start-base<PRESSURE_FADE){            /* early, began inside the overlap */
        at=(uint32_t)(start-base);
        if(at+len>PRESSURE_BLOCK)return false;
    }else at=0;                                   /* wholly skipped */
    /* out must be what ring_pull produced from these frames. In the overlap each sample
       is a convex mix, so no larger than its sources. After it, the exact new frame. */
    bool differs=false;
    for(uint32_t k=0;k<PRESSURE_BLOCK;k++){
        uint64_t was,now=pressure_at(span,start,last,dest+k);
        memcpy(&was,out+2*k,sizeof was);
        if(k<fade){
            uint64_t a=pressure_at(span,start,last,base+k),b=pressure_at(span,start,last,base+k+1);
            for(int c=0;c<2;c++){
                uint32_t bound=pressure_mag(now,c);
                if(pressure_mag(a,c)>bound)bound=pressure_mag(a,c);
                if(pressure_mag(b,c)>bound)bound=pressure_mag(b,c);
                if(pressure_mag(was,c)>bound)return false;
            }
        }else if((dest+k>=start&&dest+k<=last)?was!=now:(was&0x7fffffff7fffffffULL)!=0)return false;
        uint64_t put=(k>=at&&k-at<len)?span[k-at]:0;
        for(int c=0;c<2;c++){
            uint32_t x=(uint32_t)(was>>(c?32:0)),y=(uint32_t)(put>>(c?32:0));
            if(x!=y&&((x|y)&0x7fffffffu))differs=true; /* ignore only the sign of a zero */
        }
    }
    if(!differs)return false;
    atomic_thread_fence(memory_order_acquire);
    uint64_t wrote=atomic_load_explicit(&r->writing,memory_order_relaxed);
    if(wrote<writing||wrote-seen>PRESSURE_STALE||wrote>low+LENGTH||ring_end(r)<end)return false;
    for(uint32_t i=len;i-->0;)span[at+i]=span[i];
    for(uint32_t i=0;i<at;i++)span[i]=0;
    for(uint32_t i=at+len;i<PRESSURE_SPAN;i++)span[i]=0;
    memcpy(out,span,sizeof span);
    return true;
}
