#define UNIT_TEST
#include "handoff.c"
#undef NDEBUG
#include <assert.h>
static void buffers(void){
    static float s[4096],o[4096];
    for(U step=64;step<=2048;step*=2){
        ring_init(&samples);reader_init(&cursor,0,48000,48000,step*2);
        for(U j=0;j<step;j++){s[j*2]=(float)(10+j);s[j*2+1]=-(float)(1+j);}
        ring_push(&samples,s,step);
        for(U n=0;n<1500;n++){
            ring_push(&samples,s,step);
            assert(ring_pull(&samples,&cursor,o,step)==step);
            assert(!memcmp(s,o,step*8));
        }
        assert(ring_pull(&samples,&cursor,o,step)==step);
        assert(!ring_pull(&samples,&cursor,o,step));
        for(U n=0;n<step*2;n++)assert(o[n]==0);
    }
    for(int dir=-1;dir<=1;dir+=2){
        ring_init(&samples);reader_init(&cursor,0,48000,48000,1024);
        ring_push(&samples,s,512);
        for(U j=0;j<24000;j++){
            U frames=512+(j%15==0?dir:0);
            ring_push(&samples,s,frames);
            assert(ring_pull(&samples,&cursor,o,512)==512);
            assert(o[0]>0&&o[1]<0&&ring_end(&samples)-cursor.pos<2048);
        }
    }
    ring_init(&samples);reader_init(&cursor,0,44100,48000,882);ring_push(&samples,s,441);
    for(U j=0;j<200;j++){ring_push(&samples,s,441);assert(ring_pull(&samples,&cursor,o,480)==480);}
    assert(fabs(cursor.pos-88200)<.001);
    for(U i=0;i<128;i++)ring_push(&samples,s,2048);
    assert(ring_pull(&samples,&cursor,o,480)==480);
    assert(ring_end(&samples)-cursor.pos<900);
    puts("stereo, matched rate, wrap, under/overrun, +/-130 ppm, 44.1 to 48 passed");
}
static void gating(void){
    wake=dispatch_semaphore_create(0);
    ring_init(&samples);
    float v[1024]={0}; Buffers b={1,{{2,4096,v}}};
    inID=1234;outID=4321;
    receive(inID,NULL,&b,NULL,NULL,NULL,NULL);
    assert(!pending&&!lastSound);
    v[2]=.002;v[3]=-.0001;
    receive(inID,NULL,&b,NULL,NULL,NULL,NULL);
    assert(pending&&lastSound&&startFrame==512);
    assert(excited(lastSound+2000000000ULL,lastSound));
    assert(!excited(lastSound+2400000000ULL,lastSound));
    reader_init(&cursor,startFrame,48000,48000,512);
    muted=false;
    send_audio(outID,NULL,NULL,NULL,&b,NULL,NULL);
    assert(v[2]==.002f&&v[3]==-.0001f);
    muted=true;send_audio(outID,NULL,NULL,NULL,&b,NULL,NULL);
    for(int i=0;i<1024;i++)assert(!v[i]);
    muted=false;v[0]=1;send_audio(42,NULL,NULL,NULL,&b,NULL,NULL);
    assert(fault&&v[0]==0);
    release_all();
    assert(!pending&&muted&&!inID&&!outID&&ring_end(&samples)==0);
    puts("silence, first active block, hold, mute, wrong device and release passed");
}
int main(void){buffers();gating();return 0;}
