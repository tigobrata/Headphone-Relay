/* Synthetic callback scheduling only. No audio devices or user samples. */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include "clock_buffer.h"
static Ring ring;
static float data[4096],out[4096];
static void push(unsigned n){
    for(unsigned i=0;i<n;++i){data[2*i]=.25f;data[2*i+1]=-.25f;}
    ring_push(&ring,data,n);
}
static unsigned simulate(unsigned block,unsigned hz,unsigned extra,unsigned stall){
    unsigned target=queue_goal(block,hz,hz,block)+extra;assert(target==2*block+extra);
    ring_init(&ring);
    Reader q;
    reader_init(&q,0,hz,hz,target);
    push(target);
    unsigned shortReads=0,pending=0;
    for(unsigned j=0;j<6200;j++){
        unsigned delivered=ring_pull(&ring,&q,out,block);
        if(delivered<block)shortReads++;
        for(unsigned k=0;k<delivered;k++)assert(isfinite(out[2*k])&&out[2*k]==-out[2*k+1]);
        for(unsigned k=delivered;k<block;k++)assert(out[2*k]==0&&out[2*k+1]==0);
        ++pending;
        if(j%313>=stall){push(pending*block);pending=0;}
    }
    printf("rate %u, %u frames, target %.2f ms, %u delayed blocks, %u short reads, %u realignments\n",
        hz,block,1000.*target/hz,stall,shortReads,q.alignments);
    return shortReads;
}
int main(void){
    assert(queue_goal(1024,48000,48000,1024)==2048);
    assert(queue_goal(480,44100,48000,512)==953);
    for(unsigned hz=44100;hz<=48000;hz+=3900)
      for(unsigned block=480;block<=512;block+=32){
        assert(simulate(block,hz,0,0)==0);
        assert(simulate(block,hz,0,2)>0);
        assert(simulate(block,hz,block,2)==0);
        assert(simulate(block,hz,block,3)>0);
      }
    puts("PASS • more reserve is a test control only, the shipping target remains unchanged");
}
