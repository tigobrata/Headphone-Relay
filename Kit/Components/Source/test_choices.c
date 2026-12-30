/* Installed preference state, runtime ownership and Live eligibility are independent. */
#define main panel_entry
#include "Launcher.c"
#undef main
#undef NDEBUG
#include <assert.h>
static void empty(const char *p){
    int f=open(p,O_WRONLY|O_CREAT|O_EXCL,0600);assert(f>=0&&!close(f));
}
int main(void){
    char sample[]="./choices-XXXXXX";
    assert(mkdtemp(sample)&&!chdir(sample));
    assert(getcwd(base,sizeof base));
    assert(getcwd(scratch,sizeof scratch)&&strlcat(scratch,"/",sizeof scratch)<sizeof scratch);
    assert(!installed());
    assert(!mkdir("Library",0700)&&!mkdir("Library/Application Support",0700));
    assert(!mkdir(ADDON,0700));
    empty(ADDON "receipts");assert(installed()&&!live_files());
    empty("live-audio-gm.manual");
    state=read_status(0,"on automatic live");
    assert(allow_short_with_reference());
    assert(ref_bind(400,REF_PRO2)&&!allow_short_with_reference());
    assert(ref_bind(400,REF_ORIGINAL)&&!allow_short_with_reference());
    ref_end();assert(allow_short_with_reference());
    assert(!unlink("headphone-relay-reference.lock"));
    assert(read_status(0,"on ableton native")==ERROR_STATE);
    assert(read_status(0,"on automatic native junk")==ERROR_STATE);
    assert(read_status(1,"on automatic live")==ERROR_STATE);
    assert(!universal&&!useShort);
    const char *names[]={"automatic native","automatic live","ableton live","universal live","universal native"};
    for(int n=0;n<5;n++){
        bool u=n!=2,s=n==1;
        char line[80];snprintf(line,sizeof line,"on %s",names[n]);
        state=read_status(0,line);
        assert(state==READY&&useShort==s&&universal==u);
        assert(live_route()==(n==1||n==2));
        assert(integrated==(n>0&&n<4));
        for(int i=0;i<32;i++){
            state=READY;sync_universal(100);
            assert(manual_enabled()==u&&automatic_allowed()==s);
            state=STOPPED;sync_universal(101);
            assert(!manual_enabled()&&!automatic_allowed());
            state=READY;
            for(int j=0;j<4;j++){
                int jobs[]={HANDOFF,OFF,RESET,REMOVE};
                job=jobs[j];sync_universal(102);assert(!manual_enabled());job=NONE;
                sync_universal(103);assert(manual_enabled()==u);
            }
            empty("live-airpods-monitor.pause");sync_universal(104);
            assert(!manual_enabled()&&!unlink("live-airpods-monitor.pause"));
            sync_universal(105);assert(manual_enabled()==u);
            quitting=true;sync_universal(106);assert(!manual_enabled()&&!automatic_allowed());
            quitting=false;
        }
        snprintf(line,sizeof line,"off %s",names[n]);
        state=read_status(0,line);sync_universal(110);
        assert(state==STOPPED&&!manual_enabled()&&!automatic_allowed());
    }
    state=read_status(0,"on automatic native");sync_universal(111);
    assert(manual_enabled()&&!automatic_allowed());
    after_lower=OFF;sync_universal(111);assert(!manual_enabled());after_lower=0;
    assert(!unlink("live-audio-gm.manual"));sync_universal(112);assert(!manual_enabled());
    empty("live-audio-gm.manual");sync_universal(112.2);assert(!manual_enabled());
    sync_universal(114);assert(manual_enabled());
    state=read_status(0,"on ableton live");sync_universal(115);
    assert(!manual_enabled()&&!unlink("live-audio-gm.manual"));
    assert(!unlink(ADDON "receipts")&&!rmdir(ADDON)&&!rmdir("Library/Application Support")&&!rmdir("Library"));
    assert(!chdir("..")&&!rmdir(sample));
    puts("PASS 160 operating mode, route eligibility, login, Off, reset and handoff cases");
}
