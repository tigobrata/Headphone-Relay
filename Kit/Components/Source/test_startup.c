/* Synthetic opening, changing output and first attack. No device I/O. */
#define UNIT_TEST 1
#include "audio.h"
#include "voice.h"
#include "bus.h"
#include "recording.h"
#undef NDEBUG
#include <assert.h>
enum { SOURCE=6, POD=7, BUS=8, MIC=9, BLOCK=512 };
#define PERIOD 10666667ULL
#define T0 2000000000ULL
static Q tm,request,next_in;
static U opened,channel,tap,graph_error,configured;
static double hz;
static IOProc writer;
static void advance(Q t);
static int virtual_wait(unsigned us){advance(tm+(Q)us*1000);return 0;}
static U setup_us,registered,disposed,inject;
static IOProc ios[2];
static Status create_sim(U id,IOProc fn,void *ctx,void **result){
    assert(id==POD&&registered<2);
    if(inject==9)return -1;
    ios[registered]=fn;*result=ios+registered++;
    if(registered==1){
        advance(tm+setup_us*1000ULL);
        if(inject>=1&&inject<=5)graph_error=inject;
        if(inject==6)configured=256;
        if(inject==7)hz=44100;
    }
    return 0;
}
static Status audio_prop(U dev,const Address *addr,U q,const void *ignored,U *size,void *v){
    assert(dev==POD&&addr->key=='tran'&&*size==4);
    *(U*)v='blue';return 0;
}
static Status dispose_sim(U id,void *tag){
    assert(id==POD&&tag==ios&&!opened&&!disposed);disposed++;return 0;
}
static Status start_sim(U id,void *tag){
    assert(id==POD&&tag==ios+opened&&opened<registered);
    if(inject==8)return -1;
    if(!opened){writer=ios[0];request=tm;}
    ++opened;return 0;
}
static U prop(U d,U k){
    if(k=='fsiz')return configured;
    if(k=='gone'&&d==MIC)return graph_error==3;
    return 0;
}
#define nanos() tm
#define usleep(n) virtual_wait(n)
#define rate(d) hz
#define destination() (graph_error==1?0:POD)
#define source_state(b) (graph_error==2?BUSY:LIVE)
#define integer prop
#define mic_for(d) MIC
#define private_bus(...) (graph_error!=4)
#define access(...) (graph_error==5?0:-1)
#include "handoff.c"
#undef usleep
#undef access
#undef nanos
#undef rate
#undef source_state
#undef destination
#undef mic_for
#undef private_bus
#undef integer
static float snd[1024],signalOut[1024];
static Buffers feed={1,{{2,4096,snd}}},sink={1,{{2,4096,signalOut}}};
static void advance(Q t){
    assert(t>=tm);
    while(next_in<=t){
        tm=next_in;next_in+=PERIOD;
        memset(snd,0,sizeof snd);
        if(inputTicks==0){snd[2*tap+channel]=.5f;snd[2*tap+1-channel]=-.25f;}
        assert(receive(SOURCE,NULL,&feed,NULL,NULL,NULL,NULL)==0);
    }
    tm=t;
}
static void reset(void){
    /* Each opening starts with an empty ring. */
    atomic_store(&samples.end,0);atomic_store(&samples.writing,0);
    output=(Client){0};keeper=(Client){0};bridge->lastInput=0;inID=SOURCE;
    inputSize=512;inputTicks=lastSound=startFrame=0;inHz=hz=48000;
    configured=BLOCK;pending=false;done=false;muted=true;fault=false;
    inject=disposed=registered=opened=0;request=0;writer=NULL;tm=next_in=T0;lastOutput=0;
    graph_error=0;
}
static void safety(void){
    for(int i=1;i<=7;i++){
        reset();advance(T0);assert(pending);graph_error=i;
        if(i==6)pending=false;
        if(i==7)done=1;
        assert(!open_sink(POD,SOURCE)&&!opened&&!writer);
    }
}
int main(void){
    AudioObjectGetPropertyData=audio_prop;
    AudioDeviceCreateIOProcID=create_sim;
    AudioDeviceDestroyIOProcID=dispose_sim;
    AudioDeviceStart=start_sim;
    wake=dispatch_semaphore_create(0);assert(wake);
    ring_init(&samples);
    tap=410;channel=0;
    safety();
    setup_us=3500;
    for(U i=1;i<=9;i++){
        reset();advance(T0);inject=i;
        assert(!open_sink(POD,SOURCE)&&!opened&&!writer&&!output.dev&&registered==disposed);
    }
    for(int mode=0;mode<3;mode++){
        reset();advance(T0);
        if(mode==0)hz=44100;
        if(mode==1)configured=256;
        if(mode==2)inputSize=1024;
        assert(open_sink(POD,SOURCE)&&opened==2&&writer==send_audio);
        assert(request>=T0+PERIOD&&!attackUntil);
    }
    for(int late=0;late<=1;late++){
        reset();advance(T0+120000ULL);
        assert(open_sink(POD,SOURCE)&&opened==2&&writer==send_audio);
        /* The control thread used to wait for the full input reserve
           before the 3.5 ms registration. Keep the reserve, overlap the work. */
        assert(request>=T0+PERIOD&&request<T0+PERIOD+600000ULL);
        assert(cursor.target==1024&&cursor.played==0&&ring_end(&samples)>=1024);
        advance(request+(late?107000000ULL:0));
        writer(POD,NULL,NULL,NULL,&sink,NULL,NULL);
        assert(signalOut[2*tap]==.5f&&signalOut[2*tap+1]==-.25f);
        assert(!attackUntil&&cursor.played==512&&!shortReads);
        advance(tm+PERIOD);
        writer(POD,NULL,NULL,NULL,&sink,NULL,NULL);
        for(U j=0;j<1024;j++)assert(signalOut[j]==0.f);
        assert(!shortReads&&!missedFrames&&!fault);
    }
    /* A retained warm edit re-arms the one onset wake. Ring, reader, onset
       frame and clock stay put; an onset that beat the re-arm is never warm. */
    {
        reset();advance(T0);assert(pending);
        assert(open_sink(POD,SOURCE)&&output.dev==POD);
        advance(tm+40*PERIOD);
        while(!dispatch_semaphore_wait(wake,0)){}
        Q last=lastSound,head=ring_end(&samples),first=startFrame,at=tm;Reader kept=cursor;
        assert(!retain_edit(false,last)&&pending);
        assert(retain_edit(true,last)&&!pending);
        assert(ring_end(&samples)==head&&startFrame==first&&lastSound==last&&tm==at&&cursor.pos==kept.pos&&
               cursor.ready==kept.ready&&cursor.played==kept.played&&cursor.alignments==kept.alignments&&cursor.target==kept.target);
        advance(tm+PERIOD);assert(!pending&&dispatch_semaphore_wait(wake,0));
        memset(snd,0,sizeof snd);snd[2*tap]=.5f;tm+=PERIOD;
        assert(!receive(SOURCE,NULL,&feed,NULL,NULL,NULL,NULL));
        assert(pending&&lastSound==tm&&startFrame==ring_end(&samples)-BLOCK&&!dispatch_semaphore_wait(wake,0));
        assert(!receive(SOURCE,NULL,&feed,NULL,NULL,NULL,NULL)&&dispatch_semaphore_wait(wake,0));
        assert(!retain_edit(true,last)&&pending);
    }
    puts("PASS cold open, overlapping registration with full reserve, handoff and mic changes, canceled registration, format fallback, no attack replay and warm-edit re-arm");
    return 0;
}
