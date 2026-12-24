/* This test runs the real child descriptor handoff. No audio devices.
   During the measurement the forwarding thread never runs. */
#define UNIT_TEST
#include "handoff.c"
#undef NDEBUG
#include <assert.h>
static float pairs[1024],result[1024];
static int writer(void){
    if(!accept_bridge()){perror("attach");return 9;}
    signalFD=3;inID=1;inHz=48000;
    Buffers b={1,{{2,sizeof pairs,pairs}}};
    for(U j=0;j<6202;j++){
        for(U i=0;i<512;i++){pairs[2*i]=(float)(1+j*512+i);pairs[2*i+1]=-pairs[2*i];}
        while(bridge->sourceLate<j){if(getppid()<=1)return 7;usleep(20);}
        bridge->lastInput=0;
        receive(1,NULL,&b,NULL,NULL,NULL,NULL);
    }
    detach_bridge();close(3);return 0;
}
int main(int argc,char **argv){
    if(argc==2)return writer();
    assert(!accept_bridge());
    alarm(12);
    int ctrl=-1,st=0;
    pid_t pid=spawn_reader("--test-shared",&ctrl);
    if(pid<=0)perror("spawn");
    assert(pid>0);
    uint32_t goal=queue_goal(512,48000,48000,512);
    assert(goal==1024);
    reader_init(&cursor,0,48000,48000,goal);
    for(U j=0;j<6200;j++){
        bridge->sourceLate=j+1;
        while(inputTicks<j+2){
            pid_t r=waitpid(pid,&st,WNOHANG);
            if(r>0&&inputTicks<j+2){fprintf(stderr,"reader exit %d\n",st);return 6;}
            if(r>0)pid=-1;
            usleep(20);
        }
        assert(pending&&lastSound&&startFrame==0);
        assert(ring_end(&samples)==(Q)(j+2)*512);
        assert(ring_pull(&samples,&cursor,result,512)==512);
        for(U i=0;i<512;i++){assert(result[2*i]==(float)(1+j*512+i));assert(result[2*i+1]==-result[2*i]);}
    }
    bridge->sourceLate=6201;
    char c=0;
    assert(recv(ctrl,&c,1,0)==1&&c=='o');
    assert(pid>1&&waitpid(pid,&st,0)==pid&&WIFEXITED(st)&&!WEXITSTATUS(st));
    assert(recv(ctrl,&c,1,0)==0);
    close(ctrl);detach_bridge();assert(bridge==&inactive);
    puts("PASS • two-process transport fixture, 6200 blocks, zero loss with control thread absent, 1024-frame goal");
    return 0;
}
