/* Generated PCM in memory. A forced catch-up must not starve the next block,
   duplicate an attack or alter the reader timeline. No HAL or device clients. */
#include <stdbool.h>
#include <stdio.h>
#undef NDEBUG
#include <assert.h>
#include "clock_buffer.h"
#include "cold.h"
#include "pressure.h"

static Ring stream;
static Reader before,after;
static float result[1024],raw[1024],wanted[1024],silent[1024];
static uint64_t origin;
static void mark(uint64_t j,float left,float right){
    uint64_t pair;float v[2]={left,right};
    memcpy(&pair,v,8);
    atomic_store(&stream.slot[(origin+j)&MASK],pair);
}
static void setup(unsigned jump,double part){
    origin=4*LENGTH-233;
    for(uint64_t j=origin-64;j<=origin+2800;j++)atomic_store(&stream.slot[j&MASK],0);
    uint64_t end=origin+jump+1024;
    atomic_store(&stream.end,end);
    atomic_store(&stream.writing,end);
    reader_init(&before,origin,48000.,48000.,1024);
    before.pos+=part;
    before.alignments=1;
    before.played=67*512;
    memset(wanted,0,sizeof wanted);
}
static void render(void){
    after=before;
    assert(ring_pull(&stream,&after,result,512)==512);
    memcpy(raw,result,sizeof raw);
}
static void check(bool expect,unsigned n){
    Reader pre=before,post=after; uint64_t end=ring_end(&stream);
    bool ok=pressure_rescue(&stream,&before,&after,result,n);
    assert(ok==expect);
    assert(!memcmp(result,ok?wanted:raw,sizeof raw));
    assert(!memcmp(&pre,&before,sizeof pre)&&!memcmp(&post,&after,sizeof post));
    assert(end==ring_end(&stream));
    if(ok){
        assert(ring_pull(&stream,&post,result,512)==512);
        assert(!memcmp(result,silent,sizeof silent));
    }
}
int main(void){
    ring_init(&stream);
    const unsigned jumps[]={1024,1356,1536};
    unsigned hits=0;
    for(int mode=0;mode<3;mode++)for(unsigned side=0;side<2;side++){
        unsigned jump=jumps[mode];
        for(unsigned j=35;j<jump+119;j++){
            setup(jump,mode==1?.796:0.);
            mark(j,side?.5f:-.25f,side?-.25f:.5f);
            unsigned k=j<120?j:j>=jump?j-jump:0;
            wanted[2*k+side]=-.25f;
            wanted[2*k+1-side]=.5f;
            render();check(true,512);hits++;
        }
    }
    for(int c=0;c<34;c++){
        setup(1024,0.);
        mark(340,.625f,-.5f);
        switch(c){
            case 0:mark(340,0,0);break;
            case 1:mark(754,.1f,0);break;
            case 2:mark(860,0,1e-37f);break;
            case 3:mark(340,NAN,.2f);break;
            case 4:mark(340,.3f,INFINITY);break;
            case 5:mark(340,1.001f,0);break;
            case 6:mark(1536,0,-.00001f);break;
            case 7:mark((uint64_t)-1,1e-20f,0);break;
            case 8:mark(340,.000001f,0);break;
            case 9:for(int j=350;j<=865;j++)mark(j,.33f,0);break;
            case 22:mark(373,0,.25f);break; // exactly 32 zero frames
            case 23:mark(339,0x1p-149f,.25f);break;
            case 24:mark(340,-1.25f,0.f);break;
            case 25:mark(340,0,0);mark(0,.3f,0);break;
            case 26:mark(340,0,0);mark((uint64_t)-32,.4f,0);mark(200,.375f,0);break;
            case 27:mark(340,0,0);mark(1567,.5f,-.5f);mark(142,.5f,0);break;
            case 28:mark(340,0,0);mark(1250,.125f,-.25f);break; // already identical
            case 29:setup(1025,.9999);mark(1,.5f,-.25f);before.correction=-.0006;break;
            case 30:setup(1537,0);mark(300,.625f,-.5f);break;
        }
        render();
        switch(c){
            case 10:before.played=0;break;
            case 11:after.starved=1;break;
            case 12:before.hz=44100;break;
            case 13:before.target=2048;break;
            case 14:after.step=.9;break;
            case 15:after.pos-=1;break;
            case 16:after.alignments++;break;
            case 17:atomic_store(&stream.writing,origin+LENGTH+3);break;
            case 18:atomic_store(&stream.end,origin+1536);break;
            case 19:result[312]=.44f;memcpy(raw,result,sizeof raw);break;
            case 20:before.pos=NAN;break;
            case 31:atomic_store(&stream.writing,ring_end(&stream)+4097);break;
            case 32:before.correction=.007;break;
            case 33:before.played=UINT64_MAX-303;after.played=before.played+512;break;
        }
        check(false,c==21?480:512);
    }
    for(int where=0;where<4;where++){
        setup(1024,0.);
        unsigned at=where==0?22:where==1?423:where==2?962:1024;
        unsigned to=where==0?at:0, length=where<2?158:512;
        for(unsigned j=0;j<length;j++){
            float v=(float)(j+1)/512.f;
            mark(at+j,v,-v*.5f);
            wanted[(to+j)*2]=v; wanted[(to+j)*2+1]=-v*.5f;
        }
        render();check(true,512);
    }
    printf("PASS %u pressure markers, stereo wrap, no repeats, identical timeline, four extended sounds and 34 rejection cases\n",hits);
}
