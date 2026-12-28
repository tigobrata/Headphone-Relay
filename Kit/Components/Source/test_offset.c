/* No I/O. Compare the normal monitor's ring with the queue-free control at
   the same block boundary. This measures sample positions only. It excludes
   producer/consumer phase, HAL scheduling, device and acoustic delays. */
#include <stdbool.h>
#include <stdio.h>
#undef NDEBUG
#include <assert.h>
#include "clock_buffer.h"
static Ring r;
static Reader q;
static float z[2048],src[1024],out[1024];
static int location(const float *b,int ch){
    for(int k=0;k<512;k++)if(b[2*k+ch]!=0)return k;
    return -1;
}
static void compare(unsigned depth){
    unsigned before=depth-512;
    assert(before<=1024);
    int low=4096,high=0,count=0;
    for(int tap=0;tap<512;tap++)for(int ch=0;ch<2;ch++){
        /* A fresh read head at the queue tail avoids reinitializing the whole ring. */
        reader_init(&q,ring_end(&r),48000,48000,1024);
        ring_push(&r,z,before);
        src[2*tap+ch]=.125f;
        ring_push(&r,src,512);
        int bypass=location(src,ch),hit=-1,empty=0;assert(bypass==tap);
        for(int turn=0;turn<3;turn++){
            assert(ring_pull(&r,&q,out,512)==512);
            if(!turn)assert(q.ready==depth);
            for(int j=0;j<512;j++){
                if(out[2*j+ch]!=0){assert(hit==-1);hit=j+512*turn;}
                if(out[2*j+1-ch]!=0)empty++;
            }
            ring_push(&r,z,512);
        }
        assert(hit>=0&&empty==0&&hit-bypass==before);
        int diff=hit-bypass;
        if(diff>high)high=diff;
        if(diff<low)low=diff;
        src[2*tap+ch]=0;++count;
    }
    printf("pre-pull %u, %d impulses, offset compared with same-block pass through [%d,%d] samples, %.3f ms, no losses or channel leaks\n",depth,count,low,high,low/48.);
}
int main(void){
    ring_init(&r);assert(queue_goal(512,48000,48000,512)==1024);
    compare(512);compare(849);compare(1024);
    return 0;
}
