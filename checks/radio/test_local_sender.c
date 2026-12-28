/* Run the sender timeline on this Mac against a memory sink. No Bluetooth
   backend. Each item is just a synthetic frame number and two deadlines. */
#include "cadence.h"
#include "receiver.h"
#include <stdio.h>
#include <string.h>
#include <mach/mach_time.h>
#include <pthread/qos.h>
#undef NDEBUG
#include <assert.h>

static mach_timebase_info_data_t tb;
static uint64_t base;
/* libdispatch C ABI for the local SDK-less harness. The timer is owned by
   the one-shot test process. No real-time priority or polling loop. */
extern const char _dispatch_source_type_timer;
extern void *dispatch_get_global_queue(long,unsigned long);
extern void *dispatch_source_create(const void*,uintptr_t,unsigned long,void*);
extern void dispatch_source_set_event_handler_f(void*,void(*)(void*));
extern void dispatch_source_set_timer(void*,uint64_t,uint64_t,uint64_t);
extern void dispatch_resume(void*);
extern void dispatch_source_cancel(void*);
extern void dispatch_release(void*);
extern void *dispatch_semaphore_create(long);
extern long dispatch_semaphore_signal(void*);
extern long dispatch_semaphore_wait(void*,uint64_t);
extern uint64_t dispatch_time(uint64_t,int64_t);
static void *timer,*gate;
static void signal_tick(void *unused){dispatch_semaphore_signal(gate);}
static void close_timer(void){
    if(timer){dispatch_source_cancel(timer);dispatch_release(timer);}
    /* The gate lives until process exit so a queued handler cannot race its release. */
}
static double microseconds(void){
    return (double)(mach_absolute_time()-base)*tb.numer/tb.denom/1000.;
}
static void wait_us(double t){
    assert(t>=0&&t<8000000);
    uint64_t limit=base+(uint64_t)(t*1000.*tb.denom/tb.numer);
    if(!timer){while(mach_absolute_time()<limit)mach_wait_until(limit);return;}
    while(mach_absolute_time()<limit){
        dispatch_source_set_timer(timer,limit,UINT64_MAX,0);
        assert(!dispatch_semaphore_wait(gate,dispatch_time(0,100000000)));
    }
}
static Observation observe(uint64_t ms){
    return (Observation){.now=ms,.generation=1,.request=1,.allowed=R_ELIGIBLE,
                        .support=R_ALL,.native_ms=30,.healthy=true};
}
int main(int argc,char **argv){
    bool strict=argc>=2&&!strcmp(argv[1],"strict");
    bool interactive=strict||(argc>=2&&!strcmp(argv[1],"active"));
    bool inject=argc==3&&!strcmp(argv[2],"stall");
    if(interactive)assert(!pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE,0));
    if(strict){
        gate=dispatch_semaphore_create(0);
        timer=dispatch_source_create(&_dispatch_source_type_timer,0,1,
                      dispatch_get_global_queue(QOS_CLASS_USER_INTERACTIVE,0));
        assert(gate&&timer);
        dispatch_source_set_event_handler_f(timer,signal_tick);
        dispatch_resume(timer);
    }
    double at[900],wall[900],jitter=0,least=1e9,last=0;
    int n=0;
    while(n<900&&scanf("%lf %lf",&at[n],&wall[n])==2){
        assert(at[n]>=0&&at[n]<7500000&&at[n]>wall[n]&&wall[n]>-25000);
        if(n)assert(at[n]>at[n-1]&&wall[n]>wall[n-1]);
        n++;
    }
    assert(n>200&&feof(stdin));
    Sender sender={0};Slot slots[2];
    Controller c={0};
    for(int t=1;t<=3001;t+=500){
        Action a=rx_update(&c,observe(t));assert(a.kind==(t==3001?R_TRY15:R_NONE));
    }
    Observation ack=observe(3051);
    ack.new_report=true;ack.report_ms=15;
    assert(!rx_update(&c,ack).kind&&c.mode==R_VERIFIED);
    assert(!mach_timebase_info(&tb));
    int dispatched=0,collision=0;
    base=mach_absolute_time();
    for(int i=0;i<n;i++){
        /* A clocked test sink can accept one 480-frame group per tick. The
           source may produce two at once. No user audio is needed. */
        int produced=paced(&sender,512*i,at[i]+30000,wall[i]+30000,100,7000,slots);
        assert(produced>0);
        collision+=produced==2;
        for(int k=0;k<produced;k++){
            Slot s=slots[k];
            assert(s.first==dispatched*480&&s.ready<=s.due);
            bool stall=inject&&dispatched==12;
            wait_us(s.due+(stall?5000:0));
            double t=microseconds();
            assert(t>=s.due-1);
            least=fmin(least,s.deadline-t);
            double diff=dispatched?fabs(t-last-10000.):0;
            jitter=fmax(jitter,diff);last=t;
            Observation report=observe(3052+(uint64_t)(t*.001));
            report.new_report=dispatched%75==0;report.report_ms=15;
            report.healthy=t<=s.deadline&&diff<1800.;
            Action a=rx_update(&c,report);
            if(a.kind==R_RELEASE){
                assert(!rx_held(&c));
                Observation rollback=observe(report.now+1);rollback.new_report=true;rollback.report_ms=30;
                assert(rx_update(&c,rollback).kind==R_NONE&&c.mode==R_IDLE);
                printf("MEMORY SINK reverted after %d packets, simulated stall %d, worst offset %.2f us, margin %.2f us\n",dispatched,stall,jitter,least);
                close_timer();return stall?0:3;
            }
            assert(c.mode==R_VERIFIED);dispatched++;
        }
    }
    assert(!inject&&dispatched==n*512/480);
    Observation off=observe(c.last+1);off.allowed=0;
    assert(rx_update(&c,off).kind==R_RELEASE&&!rx_held(&c));
    close_timer();
    printf("MEMORY SINK sent %d timing markers from %d blocks, %d double arrivals spaced, worst interval error %.2f us, minimum slack %.2f us, released\n",dispatched,n,collision,jitter,least);
}
