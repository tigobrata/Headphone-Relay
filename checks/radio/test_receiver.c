/* No Bluetooth access. The only provider is the isolated in-memory test stand.
   Its lease ends on pipe EOF. A production backend must enforce its own expiry. */
#include "receiver.h"
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>
#include <sys/wait.h>

static Observation enabled(uint64_t t){
    return (Observation){.now=t,.generation=1,.allowed=R_ELIGIBLE,.support=R_ALL,
                         .native_ms=30,.healthy=true};
}
static Action advance(Controller *c,Observation s,unsigned result) {
    Action a=rx_update(c,s);
    assert(a.kind==result);
    if(a.kind)assert(a.serial&&a.generation);
    return a;
}
static void open_request(Controller *c){
    *c=(Controller){0};
    for(int t=1;t<=3001;t+=500)
        advance(c,enabled(t),t==3001?R_TRY15:R_NONE);
    assert(c->mode==R_PENDING);
}
static void confirm(Controller *c){
    Observation s=enabled(3041);
    s.new_report=true;s.request=1;s.report_ms=15;
    advance(c,s,R_NONE); assert(c->mode==R_VERIFIED);
}
static void tests(void){
    Controller c;
    for(unsigned fields=0;fields<=R_ALL;fields++){
        for(unsigned allowed=0;allowed<=R_ELIGIBLE;allowed++){
            c=(Controller){0};
            for(unsigned t=1;t<=3001;t+=500){
                Observation s=enabled(t);s.support=fields;s.allowed=allowed;
                advance(&c,s,fields==R_ALL&&allowed==R_ELIGIBLE&&t==3001?R_TRY15:R_NONE);
            }
        }
    }
    for(unsigned k=0;k<19;k++){
        for(unsigned started=0;started<=1;started++){
            open_request(&c);
            if(started)confirm(&c);
            Observation s=enabled(3501);
            if(k<6)s.allowed^=1u<<k;
            else if(k<11)s.support^=1u<<(k-6);
            else if(k==11)s.generation=2;
            else if(k==12)s.healthy=false;
            else if(k==13)s.native_ms=60;
            else if(k==14)s.now=50;
            else if(k==15)s.now=6000;
            else {
                s.new_report=true;s.request=1;s.report_ms=(unsigned[]){0,65535,30}[k-16];
            }
            Action a=advance(&c,s,R_RELEASE);
            assert(a.generation==1&&a.serial==1&&!rx_held(&c));
            advance(&c,enabled(4001),R_NONE);
            assert(c.mode!=R_VERIFIED);
        }
    }
    open_request(&c);
    Observation s=enabled(3001);
    s.new_report=true;s.request=1;s.report_ms=15;
    advance(&c,s,R_NONE);assert(c.mode==R_PENDING);
    s.now=4001;s.request=999;advance(&c,s,R_NONE);assert(c.mode==R_PENDING);
    s.request=1;s.now=5002;advance(&c,s,R_RELEASE);
    s.report_ms=30;s.now=7003;advance(&c,s,R_NONE);assert(c.mode==R_LOCKED);
    advance(&c,enabled(36000),R_NONE);
    open_request(&c);confirm(&c);
    for(unsigned t=3100;t<=4710;t+=100)advance(&c,enabled(t),R_NONE);
    advance(&c,enabled(4742),R_RELEASE);
    open_request(&c);confirm(&c);
    for(unsigned trial=1;trial<=3;trial++){
        s=enabled(c.last+10);s.healthy=false;
        advance(&c,s,R_RELEASE);
        s=enabled(c.last+50);s.new_report=true;s.report_ms=30;s.request=trial;
        advance(&c,s,R_NONE); assert(c.mode==R_IDLE);
        while(c.last<c.next-500)advance(&c,enabled(c.last+500),R_NONE);
        advance(&c,enabled(c.next),trial==3?R_NONE:R_TRY15);
        if(trial==3)assert(!rx_held(&c)&&c.attempts==3);
        else{
            s=enabled(c.last+10);s.new_report=true;s.report_ms=15;s.request=trial;
            advance(&c,s,R_NONE);assert(c.mode==R_PENDING);
            s.now+=1;s.request++;advance(&c,s,R_NONE);assert(c.mode==R_VERIFIED);
        }
    }
    puts("PASS 2048 permission combinations, 38 session losses, stale responses, invalid time, missing feedback, bounded retries");
}
static void death(bool crash){
    int f[2];assert(!pipe(f));
    pid_t pid=fork();assert(pid>=0);
    if(pid==0){
        close(f[0]);Controller c;open_request(&c);
        Action a=rx_action(&c,R_TRY15);assert(write(f[1],&a,sizeof a)==sizeof a);
        if(crash){raise(SIGKILL);_exit(1);}
        close(f[1]);_exit(0);
    }
    close(f[1]);Action a={0};
    assert(read(f[0],&a,sizeof a)==sizeof a&&a.generation==1&&a.serial==1&&a.kind==R_TRY15);
    unsigned provider=15;
    if(!read(f[0],&a,sizeof a))provider=30;
    close(f[0]);int status=0;assert(waitpid(pid,&status,0)==pid);
    assert(provider==30&&(crash?(WIFSIGNALED(status)&&WTERMSIG(status)==SIGKILL):
                                 (WIFEXITED(status)&&WEXITSTATUS(status)==0)));
    puts(crash?"PASS test owner death":"PASS test owner exit");
}
int main(int argc,char **argv){
    if(argc==1){tests();death(false);death(true);return 0;}
    /* Receive de-identified snapshots over stdin for historical comparisons. */
    Controller c={0};
    unsigned t,on,native,ok,cap,a,b;
    while(scanf("%u %u %u %u %u %u %u",&t,&on,&native,&ok,&cap,&a,&b)==7){
        Observation s=enabled(t);s.allowed=on?R_ELIGIBLE:0;s.native_ms=native;
        s.healthy=ok;s.support=cap;s.new_report=(a!=0);s.request=a;s.report_ms=b;
        Action out=rx_update(&c,s);
        if(out.kind||c.mode==R_VERIFIED)printf("%u %u %u\n",t,out.kind,c.mode);
    }
    return feof(stdin)?0:2;
}
