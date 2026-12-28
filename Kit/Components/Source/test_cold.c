/* Synthetic cold attacks. No devices, saved audio or real clock. */
#include <stdbool.h>
#include <stdio.h>
#undef NDEBUG
#include <assert.h>
#include "clock_buffer.h"
#include "cold.h"

static Ring testRing;
static Reader q;
static float data[1024], silenceBlock[1024], result[1024], before[1024];
static uint64_t origin;
static void stamp(uint64_t at,float a,float b){
    float s[2]={a,b};uint64_t raw;
    memcpy(&raw,s,sizeof raw);
    atomic_store(&testRing.slot[(origin+at)&MASK],raw);
}
static void setup(unsigned lag,unsigned tap,int channel){
    memset(data,0,sizeof data);
    data[2*tap+channel]=.5f;data[2*tap+1-channel]=-.125f;
    origin=ring_end(&testRing);
    reader_init(&q,origin,48000,48000,1024);
    ring_push(&testRing,data,512);
    for(unsigned i=512;i<lag;i+=512)ring_push(&testRing,silenceBlock,512);
    assert(ring_pull(&testRing,&q,result,512)==512);
    memcpy(before,result,sizeof before);
}
static void verify(bool accept){
    Reader saved=q;
    assert(cold_rescue(&testRing,&q,origin,result,512)==accept);
    assert(!memcmp(result,accept?data:before,sizeof before));
    assert(!memcmp(&saved,&q,sizeof q));
}
int main(void){
    ring_init(&testRing);
    /* Include ring wrap, the 120-frame fade boundary, both channels and
       the observed 5,632-frame late opening. */
    unsigned recovered=0;
    for(int k=0;k<3;k++)for(unsigned i=0;i<512;i++)for(int ch=0;ch<2;ch++){
        setup(k==0?2048:k==1?5632:11776,i,ch);
        verify(true);recovered++;
        ring_push(&testRing,silenceBlock,512);
        assert(ring_pull(&testRing,&q,result,512)==512);
        assert(!memcmp(result,silenceBlock,sizeof result));
        assert(!cold_rescue(&testRing,&q,origin,result,512));
        assert(!memcmp(result,silenceBlock,sizeof result));
        assert(ring_end(&testRing)-(uint64_t)q.pos==512);
    }
    for(int c=0;c<19;c++){
        setup(c==0?1536:c==1?12288:c==2?16896:5632,338,0);
        switch(c){
        case 3:stamp(512,0,.001f);break;
        case 4:stamp(5119,.001f,0);break;
        case 5:stamp(5151,.01f,0);break;
        case 6:stamp(1201,0,1e-35f);break;
        case 7:stamp(780,NAN,0);break;
        case 8:stamp(333,0,INFINITY);break;
        case 9:q.hz=44100;break;
        case 10:q.step=44100./48000;break;
        case 11:q.played++;break;
        case 12:q.pos+=.5;break;
        case 13:q.alignments++;break;
        case 14:q.starved=1;break;
        case 15:q.correction=.00001;break;
        case 16:stamp(338,0,0);break;
        case 17:q.target=2048;break;
        case 18:atomic_store(&testRing.writing,origin+LENGTH+1);break;
        }
        verify(false);
    }
    setup(5632,150,0);stamp(599,-0.f,-0.f);stamp(5152,.5f,-.5f);verify(true);
    setup(5632,511,1);
    assert(!cold_rescue(&testRing,&q,origin,result,480));
    assert(!memcmp(result,before,sizeof result));
    puts("PASS cold onset, both channels, no extra delay, unchanged cursor, no repeat, wrap, nonzero gaps, overwrite, stale starts and different rates");
    assert(recovered==3072);
}
