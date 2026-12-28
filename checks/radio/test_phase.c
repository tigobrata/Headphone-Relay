/* Synthetic property backend. Never opens a device. */
#include "../../Kit/Components/Source/audio.h"
#undef NDEBUG
#include <assert.h>
enum { DEVICE=44, OTHER=87 };
static int deny,muted_graph,rate48,block,reads,writes,swapped,deny_restore,blind;
static float local=1.f;
static bool good(U d){assert(d==DEVICE);return !muted_graph;}
static U inspect(U dev,U k,U scope,void *buf,U bytes){
    assert(dev==DEVICE&&k=='ncyc'&&scope==GLOBAL&&bytes==4);
    ++reads;if(blind&&writes)return 0;
    *(float *)buf=local;return 4;
}
static Status change(U d,const Address *a,U n,const void *q,U bytes,const void *b){
    assert(d==DEVICE&&a->key=='ncyc'&&a->scope==GLOBAL&&!a->element&&!n&&!q&&bytes==4);
    float v=*(const float*)b;
    assert(!swapped&&((local==1&&v==.5)||(local==.5&&v==1)));
    writes++;
    if(deny||(v==1&&deny_restore))return -1;
    local=v;return 0;
}
static bool mock_uid(U d,U k,char *s,size_t n){
    assert(d==DEVICE&&k=='uid '&&n>8);
    strcpy(s,swapped?"other":"orig");return true;
}
#define rate(d) (rate48?48000:44100)
#define integer(d,k) block
#define eligible good
#define get inspect
#define strprop mock_uid
#include "phase.h"
static void clear_test(void){
    rate48=1;block=512;deny=reads=writes=muted_graph=swapped=deny_restore=blind=0;
    phase=(PhaseLease){0};local=1;AudioObjectSetPropertyData=change;
}
int main(void){
    for(int k=0;k<8;k++){
        clear_test();
        if(k==0)muted_graph=1;
        if(k==1)rate48=0;
        if(k==2)block=256;
        if(k==3)local=.75;
        if(k==4)AudioObjectSetPropertyData=NULL;
        if(k==5)local=NAN;
        phase_start(k==6?0:DEVICE,k!=7);
        assert(!phase.device&&!writes);
    }
    for(int trial=0;trial<1000;trial++){
        clear_test();
        assert(phase_start(DEVICE,true)&&phase.device==DEVICE&&local==.5&&writes==1);
        assert(!phase_start(OTHER,true)&&writes==1);
        phase_stop(trial%2);assert(local==1&&writes==2&&!phase.device);
        phase_stop(false);assert(writes==2);
        phase_start(DEVICE,true);assert(writes==3-trial%2);
        phase_stop(false);
    }
    clear_test();deny=1;phase_start(DEVICE,true);assert(phase.suspended&&!phase.device&&writes==1&&local==1);
    clear_test();phase_start(DEVICE,true);swapped=1;
    assert(!phase_stop(false)&&!phase_start(DEVICE,true)&&writes==1&&phase.device==DEVICE);
    local=1;assert(phase_start(DEVICE,true)&&writes==1&&phase.device==DEVICE);
    clear_test();phase_start(DEVICE,true);local=.75;
    assert(!phase_stop(false)&&!phase_start(DEVICE,false)&&local==.75&&writes==1&&phase.suspended);
    clear_test();phase_start(DEVICE,true);deny_restore=1;
    assert(!phase_stop(false)&&phase.suspended&&writes==2&&local==.5&&phase.device==DEVICE);
    assert(!phase_start(DEVICE,true)&&!phase_start(DEVICE,false)&&writes==2);
    deny_restore=0;assert(phase_stop(true)&&!phase.device&&writes==3&&local==1);
    assert(phase_start(DEVICE,true)&&local==1&&writes==3);
    clear_test();blind=1;
    assert(!phase_start(DEVICE,true)&&local==.5&&phase.device==DEVICE);
    assert(!phase_start(DEVICE,true)&&!phase_stop(true)&&writes==1);
    blind=0;assert(phase_stop(true)&&writes==2&&!phase.device&&local==1);
    assert(phase_start(DEVICE,true)&&writes==2&&local==1);
    puts("PASS 1000 starts, 8 exclusions, replaced output, foreign value, denied restore and unreadable write block reopen until verified");
}
