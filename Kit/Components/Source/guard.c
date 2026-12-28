/* Time-bounded Game Mode leases. The control process owns the audio route
 * until its parent closes the pipe. No physical input or output IOProc. */
#include "direct_route.h"
#include <sys/time.h>
#include <sys/wait.h>
#include <spawn.h>
#include <poll.h>
extern int proc_pidpath(int,void*,uint32_t);
extern uint32_t notify_register_check(const char *,int *);
extern uint32_t notify_get_state(int,uint64_t *);
static volatile sig_atomic_t stopping;
static void handle_stop(int sig){stopping=1;}
static char leaseName[PATH_MAX], tmpRoot[PATH_MAX], helperPath[PATH_MAX];
static int leaseFd=-1, stateToken=-1;
static int mode(void){
    if(stateToken==-1 && notify_register_check("com.apple.system.console_mode_changed",&stateToken))return -1;
    uint64_t value=0;
    return notify_get_state(stateToken,&value)?-1:(value!=0);
}
static bool basepaths(void){
    struct stat s;
    if(!confstr(_CS_DARWIN_USER_TEMP_DIR,tmpRoot,sizeof tmpRoot)||stat(tmpRoot,&s)||
        !S_ISDIR(s.st_mode)||s.st_uid!=getuid()||(s.st_mode&077))return false;
    char path[PATH_MAX];
    if(proc_pidpath(getpid(),path,sizeof path)<=0)return false;
    char *slash=strrchr(path,'/');
    if(!slash)return false;
    *slash=0;
    int n=snprintf(helperPath,sizeof helperPath,"%s/../Resources/Kit/Components/Optional/Live AirPods Game Mode/Payload/Live Session.app",path);
    return n>0&&n<sizeof helperPath&&!lstat(helperPath,&s)&&S_ISDIR(s.st_mode);
}
static bool owned_lease(void){
    struct stat st,fd;
    return leaseFd>=0&&!fstat(leaseFd,&fd)&&!lstat(leaseName,&st)&&S_ISREG(st.st_mode)
        &&st.st_uid==getuid()&&st.st_nlink==1&&!(st.st_mode&077)&&st.st_ino==fd.st_ino&&st.st_dev==fd.st_dev;
}
static void release_lease(void){
    if(owned_lease())unlink(leaseName);
    if(leaseFd>=0)close(leaseFd);
    leaseFd=-1;
}
static bool acquire_lease(void){
    if(snprintf(leaseName,sizeof leaseName,"%slive-audio-gm.XXXXXX",tmpRoot)>=sizeof leaseName)return false;
    leaseFd=mkstemp(leaseName);
    if(leaseFd<0||!owned_lease()||fcntl(leaseFd,F_SETFD,FD_CLOEXEC))return false;
    char parent[32];
    snprintf(parent,sizeof parent,"%d",getpid());
    char *args[]={"/usr/bin/open","-g","-n",helperPath,"--args","--during-live",parent,leaseName+strlen(leaseName)-6,NULL};
    char *env[]={"PATH=/usr/bin:/bin:/usr/sbin:/sbin",NULL};
    posix_spawn_file_actions_t actions;
    if(posix_spawn_file_actions_init(&actions))return false;
    pid_t launch=0;
    int bad=posix_spawn_file_actions_addopen(&actions,0,"/dev/null",O_RDONLY,0)||
            posix_spawn_file_actions_addopen(&actions,1,"/dev/null",O_WRONLY,0)||
            posix_spawn(&launch,args[0],&actions,NULL,args,env);
    posix_spawn_file_actions_destroy(&actions);
    if(bad||launch<=1)return false;
    Q limit=nanos()+2300000000ULL;
    int status=0;
    for(;;){
        int w=waitpid(launch,&status,WNOHANG);
        if(w==launch)return WIFEXITED(status)&&WEXITSTATUS(status)==0;
        if(w<0&&errno!=EINTR)return false;
        if(stopping||nanos()>limit){
            kill(launch,SIGKILL);
            while(waitpid(launch,&status,0)<0&&errno==EINTR){}
            return false;
        }
        usleep(20000);
    }
}
static int open_temp(const char *file,int flags){
    char path[PATH_MAX];
    if(snprintf(path,sizeof path,"%s%s",tmpRoot,file)>=sizeof path)return -1;
    int f=open(path,flags|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC,0600);
    if(f<0)return -1;
    struct stat s;
    if(fstat(f,&s)||s.st_uid!=getuid()||s.st_nlink!=1||(s.st_mode&077)||!S_ISREG(s.st_mode)){
        close(f);return -1;
    }
    return f;
}
static int lifecycle(bool check){
    int f=open_temp("live-airpods-lifecycle.lock",O_RDWR|(check?0:O_CREAT));
    if(f<0)return -1;
    struct flock lock={.l_start=0,.l_len=0,.l_type=F_WRLCK,.l_whence=SEEK_SET};
    if(fcntl(f,F_SETLK,&lock)<0){close(f);return -1;}
    return f;
}
static bool paused(void){
    char path[PATH_MAX];struct stat st;
    return snprintf(path,sizeof path,"%slive-airpods-monitor.pause",tmpRoot)>=sizeof path||
        !lstat(path,&st)||errno!=ENOENT;
}
static int stable_idle(void){
    int f=open_temp("live-airpods-monitor.state",O_RDONLY);
    if(f<0)return 0;
    char data[1024]={0};
    ssize_t n=read(f,data,sizeof(data)-1);
    close(f);
    unsigned source=0;
    int pid=0,parsed=0;
    if(n<=0||sscanf(data,"%d idle, AirPods released\nsource=%u output=0 keep=0 inputBlocks=%n",&pid,&source,&parsed)!=2||
        !parsed||pid<2||source!=source_device()||!strstr(data," capture=0")||kill(pid,0))return 0;
    char exe[PATH_MAX],want[PATH_MAX];
    struct passwd *me=getpwuid(getuid());
    if(!me||!me->pw_dir||proc_pidpath(pid,exe,sizeof exe)<=0||
       snprintf(want,sizeof want,"%s/Library/Application Support/Live AirPods/Live AirPods.app/Contents/MacOS/LiveAirPods",me->pw_dir)>=sizeof want||
       strcmp(want,exe))return 0;
    return pid;
}
static bool requested_stop(int timeout){
    struct pollfd poller={.fd=0,.events=POLLIN};
    int r=poll(&poller,1,timeout);
    return stopping||r>0||(r<0&&errno!=EINTR);
}
static const char *before(int *id){
    if(!destination())return "Select your stereo AirPods in Mac Sound.";
    if(paused())return "Resume on Mac before starting the test.";
    *id=stable_idle();
    if(!*id)return "Stop Live and wait for the relay to release the AirPods.";
    if(mode()!=0)return "Wait for Game Mode to switch off, then try again.";
    return NULL;
}
static int run_guard(bool check){
    int monitor=0;
    const char *issue=before(&monitor);
    if(issue){printf("ERROR %s\n",issue);return 3;}
    int lock=lifecycle(check);
    if(lock<0){puts("ERROR Wait for other relay changes to finish.");return 3;}
    DirectRoute r={0};
    issue=direct_prepare(&r);
    bool active=false,attempted=false;
    if(!issue&&!check){
        for(int i=0;i<5;i++){
            if(requested_stop(80)){issue="Test cancelled.";break;}
            if(monitor!=stable_idle()||paused()||mode()!=0){issue="Playback or Game Mode changed. Stop Live and retry.";break;}
        }
        if(!issue){
            puts("CONNECTING");
            attempted=true;
            issue=direct_attach(&r);
        }
        Q begin=nanos(),beat=begin,absent=0;
        bool asked=false,capture=false;
        while(!issue&&!requested_stop(70)){
            if(kill(monitor,0)||paused()){issue="The relay stopped or yielded the AirPods.";break;}
            issue=direct_poll(&r);
            if(issue)break;
            Q now=nanos();
            if(!direct_ready(&r)){
                if(!active&&now-begin>5500000000ULL)issue="Live did not connect to the AirPods. Try again with playback stopped.";
                continue;
            }
            if(!asked){
                if(mode()!=0||!acquire_lease()){issue="Could not start a dedicated Game Mode session.";break;}
                asked=true;beat=nanos();begin=beat;puts("WARMING");
                continue;
            }
            if(!owned_lease()||(now-beat>=700000000ULL&&futimes(leaseFd,NULL))){
                issue="Game Mode ended.";break;
            }
            if(now-beat>=700000000ULL)beat=now;
            if(mode()==1){
                absent=0;
                if(!active||capture!=r.capturing){
                    capture=r.capturing;active=true;puts(capture?"CAPTURING":"READY");
                }
            }else{
                if(!absent)absent=now;
                if((active&&now-absent>800000000ULL)||(!active&&now-begin>6500000000ULL)){
                    issue="Game Mode did not stay on. Check setup in Headphone Relay.";break;
                }
            }
        }
        if(attempted)puts("RETURNING");
        release_lease();
    }
    bool closed=direct_close(&r);
    close(lock);
    if(!closed){puts("RECOVER");return 6;}
    /* A phone, a call or a competing player is a normal end to the
       experiment. Never pull focus from that app with an error alert. */
    if(active&&(issue==DIRECT_LOST||issue==DIRECT_CAPTURE||issue==DIRECT_OTHER||
        issue==DIRECT_LIVE_GONE||issue==DIRECT_LIVE_OUTPUT))issue=NULL;
    if(issue){printf("ERROR %s\n",issue);return 3;}
    if(check){puts("AVAILABLE");return 0;}
    puts(attempted?"RESTORED":"CANCELLED");
    return 0;
}
int main(int argc,char **argv){
    if(argc!=2||getuid()==0||getuid()!=geteuid())return 2;
    bool check=!strcmp(argv[1],"--check");
    if(!check&&strcmp(argv[1],"--session"))return 2;
    signal(SIGPIPE,SIG_IGN);signal(SIGINT,handle_stop);signal(SIGTERM,handle_stop);signal(SIGHUP,handle_stop);
    umask(077);setvbuf(stdout,NULL,_IONBF,0);
    if(!check){
        struct stat st;
        char arm=0;
        if(fstat(0,&st)||!S_ISFIFO(st.st_mode)||read(0,&arm,1)!=1||arm!='D')return 2;
    }
    if(!basepaths()||!load_audio()||!libraries()){puts("ERROR This test is unavailable on this Mac.");return 2;}
    return run_guard(check);
}
