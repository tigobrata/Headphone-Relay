/* Exercise only the menu intent and read-only messages, in a disposable directory. */
#define main unused_panel_main
#define proc_pidpath fake_pidpath
#include "Launcher.c"
#undef proc_pidpath
#undef main
#undef NDEBUG
#include <assert.h>

int fake_pidpath(int pid,void *buf,unsigned length){
    if(pid!=8102)return 0;
    return snprintf(buf,length,"%s/" ADDON "Watcher",base);
}
static void check_msg(int pid,int gap,const char *note,const char *expect){
    FILE *f=fopen("live-audio-gm.state","w");assert(f);
    assert(fprintf(f,"%d %lld %s\n",pid,(long long)time(NULL)-gap,note)>0&&!fclose(f));
    assert(!strcmp(manual_status(),expect));
}
int main(void){
    char sample[]="./toggle-XXXXXX";
    assert(mkdtemp(sample)&&!chdir(sample));
    assert(getcwd(scratch,sizeof scratch)&&strlcat(scratch,"/",sizeof scratch)<sizeof scratch);
    strcpy(base,"/fixture");
    const char *file="live-audio-gm.manual";
    assert(!manual_enabled()&&!manual_enable());
    int fd=open(file,O_RDWR|O_CREAT|O_EXCL,0600);assert(fd>=0&&!close(fd));
    universal=true;state=STOPPED;sync_universal(1);assert(!manual_enabled());
    state=READY;switching=true;universal=true;sync_universal(2);assert(!manual_enabled());
    switching=false;after_lower=HANDOFF;universal=true;sync_universal(2);assert(!manual_enabled());
    after_lower=0;universal=true;sync_universal(2);assert(manual_enabled());
    universal=true;sync_universal(2);assert(manual_enabled());
    check_msg(8102,0,"Manual. Game Mode signal on.","Game Mode signal on");
    check_msg(8102,0,"Manual. Requesting Game Mode.","Requesting Game Mode…");
    check_msg(8102,0,"Manual. Waiting for stereo AirPods.","Waiting for stereo AirPods");
    check_msg(8102,0,"Manual. Game Mode already active.","Game Mode already active");
    check_msg(8102,0,"Manual. Game Mode unavailable.","Game Mode unavailable");
    check_msg(8102,0,"Playing. Game Mode signal on. Verify Bluetooth timing separately.","Playing · Game Mode signal on");
    check_msg(8102,0,"Manual. Game Mode signal on. ???","Request pending");
    check_msg(8102,8,"Manual. Game Mode signal on.","Status uncertain");
    check_msg(8102,-12,"Manual. Game Mode signal on.","Status uncertain");
    check_msg(3102,0,"Manual. Game Mode signal on.","Status uncertain");
    assert(manual_enabled()&&!latency_running()&&!busy()&&!requested);
    universal=false;sync_universal(2);assert(!manual_enabled());
    universal=true;sync_universal(2);assert(manual_enabled());
    assert(!unlink(file));
    fd=open(file,O_RDWR|O_CREAT|O_EXCL,0600);assert(fd>=0&&!close(fd));
    universal=false;sync_universal(2);assert(!manual_enabled());
    assert(!chmod(file,0644)&&!manual_enable());
    assert(!chmod(file,0600)&&!link(file,"alias")&&!manual_enable()&&!unlink("alias"));
    assert(!unlink(file)&&!symlink("live-audio-gm.state",file)&&!manual_enable());
    assert(!unlink(file)&&!unlink("live-audio-gm.state")&&!chdir("..")&&!rmdir(sample));
    puts("PASS request intent, safe files, manual status identity and freshness, no route changes");
    return 0;
}
