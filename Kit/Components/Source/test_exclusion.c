#define main test_panel_entry
#include "Launcher.c"
#undef main
#undef NDEBUG
#include <assert.h>

static void mark(const char *p){
    int f=open(p,O_WRONLY|O_CREAT|O_EXCL,0600);assert(f>=0&&!close(f));
}
static void session(const char *label){
    latency_pid=123456;latency_halting=latency_live=false;latency_last[0]=0;
    latency_take(label);
}
static void stopped(void){latency_pid=0;latency_live=latency_halting=false;}
int main(void){
    char dir[]="./exclusive-XXXXXX";
    assert(mkdtemp(dir)&&!chdir(dir)&&getcwd(scratch,sizeof scratch)&&getcwd(base,sizeof base));
    assert(strlcat(scratch,"/",sizeof scratch)<sizeof scratch);
    assert(!mkdir("Library",0700)&&!mkdir("Library/Application Support",0700)&&!mkdir(RELAY,0700));
    state=read_status(0,"on automatic live");
    assert(ref_bind(400,REF_PRO2)&&!allow_short_with_reference());
    ref_end();assert(allow_short_with_reference());
    session("READY");assert(!ref_bind(400,REF_PRO2)&&!ref_selection());
    assert(!ref_request(400,REF_ORIGINAL));
    mark(RELAY "recording-mode");
    const char *blocked[]={"CONNECTING","WARMING","CAPTURING","RETURNING",""};
    for(int i=0;i<5;i++){
        session(blocked[i]);assert(!ref_can_switch()&&!ref_request(400,REF_PRO2));
        assert(!latency_halting&&!ref_held()&&!allow_short_with_reference());
    }
    session("READY");
    assert(ref_can_switch()&&ref_request(400,REF_PRO2));
    assert(!ref_selection()&&ref_waiting()&&latency_restoring()&&!allow_short_with_reference());
    assert(!ref_request(404,REF_PRO2)&&!ref_bind(400,REF_ORIGINAL));
    assert(!ref_confirmed()&&refPanel.fd<0);
    stopped();assert(!ref_returned(1)&&!ref_held()); /* leftover receipt */
    assert(!unlink(RELAY "recording-mode"));
    for(int i=0;i<10;i++){
        session("READY");
        assert(ref_request(400,REF_PRO2)&&!ref_selection()&&refPanel.fd<0);
        if(i==0){ref_choose(EQ_OFF);assert(!ref_held());}
        if(i==1)quitting=true;
        if(i==2)mark("live-airpods-monitor.pause");
        stopped();
        if(i==3)assert(!ref_resume(400)); /* cannot skip the confirmation */
        bool ok=ref_returned(i==4?-1:i==5?-2:1);
        assert(ok==(i>=6));
        if(i==6)mark(RELAY "auto-recording");
        if(i==7)state=read_status(0,"off automatic live");
        if(ok)assert(!allow_short_with_reference());
        assert(ref_resume(i==8?404:400)==(i==9));
        if(i==9){
            assert(ref_selection()==REF_PRO2&&!allow_short_with_reference());
            assert(ref_request(400,REF_ORIGINAL)&&!allow_short_with_reference());
            assert(strstr(ref_route_note(),"paused"));
            ref_choose(EQ_OFF);
        }
        if(i==6)assert(!unlink(RELAY "auto-recording"));
        if(i==2)assert(!unlink("live-airpods-monitor.pause"));
        quitting=false;state=read_status(0,"on automatic live");
        assert(!ref_held()&&allow_short_with_reference());
    }
    assert(!unlink("headphone-relay-reference.lock")&&!rmdir(RELAY)&&!rmdir("Library/Application Support")&&!rmdir("Library"));
    assert(!chdir("..")&&!rmdir(dir));
    puts("PASS Reference waits for guard exit and status, cancel, capture, handoff, quit, error, pair change, A/B and automatic re-entry");
    return 0;
}
