/* Synthetic sample indices only. Exercise playback timing without an output device. */
#include <stdio.h>
#include <stdbool.h>
#undef NDEBUG
#include <assert.h>
#ifdef OLD
#include "../handoff/clock_buffer.h"
#else
#include "clock_buffer.h"
#endif
static Ring ring;
static Reader cursor;
static float samples[32768],out[16384];
static void push(unsigned n){
    assert(n<=sizeof(samples)/sizeof(samples[0])/2);
    uint64_t k=ring_end(&ring);
    for(unsigned i=0;i<n;i++){
        samples[i*2]=(float)(k+i+1)/1000000.f;
        samples[i*2+1]=-samples[i*2];
    }
    ring_push(&ring,samples,n);
}
static unsigned pull(unsigned n){
    assert(n<=sizeof(out)/sizeof(out[0])/2);
    unsigned got=ring_pull(&ring,&cursor,out,n);
    for(unsigned i=0;i<n;i++){
        assert(isfinite(out[i*2])&&isfinite(out[i*2+1]));
        assert(fabs(out[i*2]+out[i*2+1])<1e-6);
    }
    return got;
}
static double delay(void){return ring_end(&ring)-reader_position(&cursor);}
static void start(unsigned n,double in,double dest,unsigned target){
    ring_init(&ring);reader_init(&cursor,0,in,dest,target);
    push(n);
}
static void measured(unsigned waiting,int cold){
    start(1024,48000,48000,1024);
    if(!cold){for(unsigned j=0;j<90;j++){assert(pull(512)==512);push(512);}}
    push(waiting-1024);
    assert(pull(512)==512);
    push(512);
    double immediate=delay();
    for(unsigned j=0;j<500;j++){assert(pull(512)==512);push(512);}
    printf("%5u frames %s -> %7.1f next callback (%4.1fms), %7.1f after 5.3s\n",waiting,cold?"cold":"warm",immediate,immediate/48,delay());
#ifndef OLD
    assert(immediate<=2048 && delay()<=2048 && delay()>=512);
#endif
}
int main(void){
    measured(5632,1);measured(6912,0);measured(9111,0);measured(10500,0);
    measured(8192,0);
    start(1024,48000,48000,1024);
    assert(pull(512)==512);assert(pull(512)==512);
    for(int j=0;j<6;j++){
        assert(!pull(512));for(unsigned k=0;k<1024;k++)assert(out[k]==0.f);
    }
    push(4608);pull(512);push(512);pull(512);
#ifndef OLD
    assert(delay()<=1536);
#endif
    for(unsigned block=64;block<=2048;block*=2){
        start(2*block,48000,48000,2*block);
        for(unsigned j=0;j<500;j++){
            assert(pull(block)==block);
            if(j%8==0)push(2*block);else if(j%8>1)push(block);
            assert(delay()>=block && delay()<=4*block);
        }
    }
    start(882,44100,48000,882);assert(pull(480)==480);
    push(8141);for(int i=0;i<160;i++){assert(pull(480)==480);push(441);}
#ifndef OLD
    assert(delay()<=1764);
#endif
    puts("PASS • phase, no stale replay after starvation, normal jitter, sample-rate conversion");
    return 0;
}
