/* No processes, device I/O, or real playback. Exercise the exact statefile
   parser and trigger with controlled timestamps and the shipping cadence. */
#include "automatic.h"
#undef NDEBUG
#include <assert.h>

static OutputReport example(bool warm,unsigned seq,unsigned long long blocks){
    char s[768];
    snprintf(s,sizeof s,
       "120 playing\nsource=64 output=115 keep=115 inputBlocks=1207 outputBlocks=%llu underruns=0 "
       "inputFrames=512 outputFrames=512 queued=1024 outputEstimateMs=192.00 sequence=%u "
       "realignments=7 warm=%d openings=1 missingFrames=0 longestShort=0 shared=1 sourceLate=0 sinkLate=0 capture=0\n",
       blocks,seq,warm);
    OutputReport r;
    assert(auto_parse(s,&r)&&r.warm==warm&&r.seq==seq&&r.blocks==blocks);
    char *bad=strstr(s,"capture=0");bad[8]='1';assert(!auto_parse(s,&r));bad[8]='0';
    bad=strstr(s,"inputFrames=512");bad[12]='2';assert(!auto_parse(s,&r));bad[12]='5';
    bad=strstr(s,"underruns=0");bad[10]='1';assert(!auto_parse(s,&r));bad[10]='0';
    assert(auto_parse(s,&r));return r;
}
static Opportunity playing(void){
    Opportunity o={0};
    assert(!auto_step(&o,example(false,1,16),1));
    assert(!auto_step(&o,example(false,2,488),6));
    assert(o.played);return o;
}
int main(void){
    OutputReport r={0};
    assert(!auto_parse("120 idle, AirPods released\n",&r));
    assert(!auto_parse("120 recording direct\n",&r));
    assert(!auto_parse("120 playing\nsource=64 output=115 keep=115\n",&r));
    OutputReport w=example(true,3,762);
    Opportunity o={0};
    for(int i=1;i<=200;i++)assert(!auto_step(&o,w,i*.3)); /* silence */
    o=(Opportunity){0};
    assert(!auto_step(&o,example(false,1,2),1));
    assert(!auto_step(&o,example(true,2,240),3.4));
    assert(!auto_step(&o,example(true,2,240),5.4)); /* brief blip */
    for(int i=0;i<8;i++){
        o=playing();OutputReport bad=w;
        switch(i){
        case 0:bad.src++;break;
        case 1:bad.sink++;break;
        case 2:bad.pid++;break;
        case 3:bad.opening++;break;
        case 4:bad.blocks=100;break;
        case 5:bad.seq=2;break;
        case 6:bad.seq=1;break;
        case 7:bad.warm=false;break;
        }
        assert(!auto_step(&o,bad,9));assert(!auto_step(&o,bad,11));
    }
    o=playing();
    assert(!auto_step(&o,w,9)&&!auto_step(&o,w,10));
    assert(!auto_step(&o,example(false,4,865),10.05)); /* resumed */
    assert(!auto_step(&o,example(true,5,1090),12.5));
    assert(!auto_step(&o,example(true,5,1090),14));
    assert(continuing_silence(w,w));
    assert(continuing_silence(w,example(true,4,1231)));
    assert(!continuing_silence(w,example(true,5,1231)));
    assert(!continuing_silence(w,example(false,4,1231)));
    assert(!continuing_silence(w,example(true,4,789)));
    int trials=0;
    for(int i=0;i<1000;i++){
        o=playing();int starts=0;
        double step=.25+.00025*i;
        for(int j=0;j<75;j++)starts+=auto_step(&o,w,9+j*step);
        assert(starts==1);trials+=starts;
    }
    printf("PASS %d warm pauses with one start each, no cold, stale, short, active, interrupted or changed session starts\n",trials);
    return 0;
}
