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
    load_choices();assert(!useShort&&!universal&&!save_choice(UNIVERSAL,true));
    assert(!mkdir("Library",0700)&&!mkdir("Library/Application Support",0700));
    assert(!mkdir(RELAY,0700));
    empty("live-audio-gm.manual");
    state=READY;
    assert(!automatic_allowed());
    for(int s=0;s<2;s++)for(int u=0;u<2;u++){
        choosePlayback(s?SHORTER:STANDARD);
        choosePlayback(u?GLOBAL_ON:GLOBAL_OFF);
        useShort=universal=false;load_choices();
        assert(useShort==s&&universal==u);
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
    }
    state=STOPPED;choosePlayback(STANDARD);choosePlayback(GLOBAL_OFF);
    load_choices();assert(!universal&&!useShort);
    choosePlayback(GLOBAL_ON);sync_universal(110);assert(universal&&!manual_enabled());
    state=READY;sync_universal(111);assert(manual_enabled()&&!automatic_allowed());
    after_lower=OFF;sync_universal(111);assert(!manual_enabled());after_lower=0;
    assert(!unlink("live-audio-gm.manual"));sync_universal(112);assert(!manual_enabled());
    empty("live-audio-gm.manual");sync_universal(112.2);assert(!manual_enabled());
    sync_universal(114);assert(manual_enabled());
    choosePlayback(GLOBAL_OFF);assert(!manual_enabled()&&!unlink("live-audio-gm.manual"));
    const char *path=RELAY "universal.enabled";
    empty("original");assert(!symlink("original",path));
    assert(!save_choice(UNIVERSAL,true)&&!save_choice(UNIVERSAL,false));
    assert(!unlink(path)&&!link("original",path));
    assert(!save_choice(UNIVERSAL,false)&&!unlink(path)&&!unlink("original"));
    empty(path);assert(!chmod(path,0644));load_choices();
    assert(!universal&&!save_choice(UNIVERSAL,false)&&!unlink(path));
    assert(!rmdir(RELAY)&&!rmdir("Library/Application Support")&&!rmdir("Library"));
    assert(!chdir("..")&&!rmdir(sample));
    puts("PASS 128 combinations of Live eligibility, Universal, logout, Off, reset, handoff and permission boundaries");
}
