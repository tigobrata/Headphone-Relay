/* Synthetic state and buffers. Never open a device. */
#define UNIT_TEST
#include "handoff.c"
#undef NDEBUG
#include <assert.h>
#define S 1000000000ULL
int main(void){
    assert(paired("fixture:input","fixture:output"));
    assert(!paired("other:input","fixture:output"));
    assert(!paired("fixture","fixture:output")&&!paired(":input",":output")&&!paired("",""));
    MicWindow m={0};
    assert(!consider_mic(&m,S,1,1,3,7,0,1)); /* USB selected */
    assert(consider_mic(&m,2*S,1,1,3,3,0,1)); /* reconnect */
    assert(!consider_mic(&m,2*S+1,1,1,3,3,0,1)); /* no fight */
    assert(!consider_mic(&m,3*S,0,1,0,0,0,1));
    assert(!consider_mic(&m,4*S,1,1,3,3,1,1));
    assert(!consider_mic(&m,5*S,1,1,3,3,0,1));
    assert(!consider_mic(&m,6*S,2,1,3,3,0,0));
    assert(!consider_mic(&m,7*S,3,0,3,3,0,1));
    assert(!consider_mic(&m,9*S,4,1,0,0,0,1));
    assert(!consider_mic(&m,15*S,4,1,3,3,0,1));
    assert(!excited(11*S,S));
    assert(edit_warm(11*S,S,1,1,0));
    assert(edit_warm(31*S-1,S,1,1,0)&&!edit_warm(31*S,S,1,1,0));
    assert(!edit_warm(11*S,S,0,1,0)&&!edit_warm(11*S,S,1,0,0));
    assert(!edit_warm(11*S,S,1,1,1)&&!edit_warm(11*S,0,1,1,0));
    assert(!edit_warm(11*S,12*S,1,1,0));
    /* Real callback sizes observed on the Mac. 10 seconds of zeroes, then
       stereo sentinel frames. No sockets or physical audio. */
    for(unsigned n=480;n<=512;n+=32){
        ring_init(&samples);
        reader_init(&cursor,0,48000,48000,512+n);
        float block[1024]={0},out[1024]={0};
        unsigned got=0;
        for(unsigned j=0;j<1100;j++){
            while(ring_end(&samples)<(j+1)*n+512){
                if(ring_end(&samples)>=480000){block[0]=0.5f;block[1]=-0.5f;}
                ring_push(&samples,block,512);
            }
            assert(ring_pull(&samples,&cursor,out,n)==n);
            for(unsigned k=0;k<n;k++){
                if(out[k*2]){assert(out[k*2]==-out[k*2+1]);got++;}
            }
        }
        assert(got>0&&cursor.alignments==0);
    }
    puts("PASS 10s edit, stereo resume 480 and 512, mic priority, cold focus, blur, timeout, opt-in and matched reconnect");
}
