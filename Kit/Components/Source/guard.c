/* Time-bounded Game Mode leases. The control process owns the audio route
 * until its parent closes the pipe. No physical input or output IOProc. */
#include "direct_route.h"
#include "automatic.h"
#include "front.h"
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
static bool requested_stop(int timeout){
    struct pollfd poller={.fd=0,.events=POLLIN};
    int r=poll(&poller,1,timeout);
    return stopping||r>0||(r<0&&errno!=EINTR);
}
static pid_t helperPID;
static bool owned_lease(void){
    struct stat st,fd;
    return leaseFd>=0&&!fstat(leaseFd,&fd)&&!lstat(leaseName,&st)&&S_ISREG(st.st_mode)
        &&st.st_uid==getuid()&&st.st_nlink==1&&!(st.st_mode&077)&&st.st_ino==fd.st_ino&&st.st_dev==fd.st_dev;
}
static void release_lease(void){
    if(owned_lease())unlink(leaseName);
    if(leaseFd>=0)close(leaseFd);
    leaseFd=-1;helperPID=0;
}
/* The launch command exits before the companion necessarily initializes.
   Look for a read lock on our own lease. A file left by a dead process
   cannot retain the lock. A global Game Mode flag is not an acknowledgement. */
static pid_t ready_owner(void){
    struct flock lock={.l_start=0,.l_len=1,.l_whence=SEEK_SET,.l_type=F_WRLCK};
    struct stat fd;
    if(!owned_lease()||fstat(leaseFd,&fd)||fd.st_size||(fd.st_mode&07777)!=0600||
       fcntl(leaseFd,F_GETLK,&lock)<0)return -1;
    if(lock.l_type==F_UNLCK)return 0;
    if(lock.l_type!=F_RDLCK||lock.l_pid<=1||lock.l_whence!=SEEK_SET||
       lock.l_start||lock.l_len!=1)return -1;
    /* Only the first acknowledgement performs path lookup. The live lock
       must keep the same owner through every subsequent poll. */
    if(helperPID)return lock.l_pid==helperPID?helperPID:-1;
    char actual[PATH_MAX],expected[PATH_MAX];struct stat a,b;
    int n=snprintf(expected,sizeof expected,"%s/Contents/MacOS/Session",helperPath);
    if(n<=0||n>=(int)sizeof expected||proc_pidpath(lock.l_pid,actual,sizeof actual)<=0||
       lstat(expected,&a)||!S_ISREG(a.st_mode)||lstat(actual,&b)||
       a.st_dev!=b.st_dev||a.st_ino!=b.st_ino)return -1;
    return lock.l_pid;
}
static bool session_alive(void){
    return helperPID>1&&ready_owner()==helperPID;
}
static bool wait_for_session(Q limit){
    Q deadline=nanos()+1000000000ULL;
    if(limit<deadline)deadline=limit;
    while(nanos()<deadline&&!requested_stop(0)){
        pid_t pid=ready_owner();
        if(pid<0)return false;
        if(pid>1){
            helperPID=pid;
            return nanos()<deadline&&!futimes(leaseFd,NULL)&&session_alive();
        }
        Q now=nanos();
        if(now>=deadline)return false;
        int ms=(int)((deadline-now+999999ULL)/1000000ULL);
        if(requested_stop(ms<20?ms:20))return false;
    }
    return false;
}
static bool acquire_lease(void){
    if(snprintf(leaseName,sizeof leaseName,"%slive-audio-gm.XXXXXX",tmpRoot)>=sizeof leaseName)return false;
    leaseFd=mkstemp(leaseName);
    if(leaseFd<0||!owned_lease()||fcntl(leaseFd,F_SETFD,FD_CLOEXEC))return false;
    Q limit=nanos()+2300000000ULL;
    char parent[32];
    snprintf(parent,sizeof parent,"%d",getpid());
    char *args[]={"/usr/bin/open","-g","-n",helperPath,"--args","--during-live-ready",parent,leaseName+strlen(leaseName)-6,NULL};
    char *env[]={"PATH=/usr/bin:/bin:/usr/sbin:/sbin",NULL};
    posix_spawn_file_actions_t actions;
    if(posix_spawn_file_actions_init(&actions))return false;
    pid_t launch=0;
    int bad=posix_spawn_file_actions_addopen(&actions,0,"/dev/null",O_RDONLY,0)||
            posix_spawn_file_actions_addopen(&actions,1,"/dev/null",O_WRONLY,0)||
            posix_spawn(&launch,args[0],&actions,NULL,args,env);
    posix_spawn_file_actions_destroy(&actions);
    if(bad||launch<=1)return false;
    int status=0;
    for(;;){
        int w=waitpid(launch,&status,WNOHANG);
        if(w==launch)return WIFEXITED(status)&&WEXITSTATUS(status)==0&&wait_for_session(limit);
        if(w<0&&errno!=EINTR)return false;
        if(requested_stop(0)||nanos()>=limit){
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
static bool installed_process(int pid,const char *suffix){
    char exe[PATH_MAX],want[PATH_MAX];
    struct passwd *me=getpwuid(getuid());
    if(pid<2||kill(pid,0)||!me||!me->pw_dir||proc_pidpath(pid,exe,sizeof exe)<=0||
       snprintf(want,sizeof want,"%s/Library/Application Support/%s",me->pw_dir,suffix)>=sizeof want)return false;
    return !strcmp(want,exe);
}
static bool report_at(const char *file,char *data,size_t size,double *age){
    char path[PATH_MAX];
    return snprintf(path,sizeof path,"%s%s",tmpRoot,file)<sizeof path&&auto_read(path,data,size,age);
}
static bool quiet_output(OutputReport *r){
    char data[1024];double age;
    /* A warm edge follows 2.3 seconds of silence while Live is in front.
       Require a recent transition and a nontrivial run. The monitor sends
       fresh reports every 5 s; never use a previous connection to arm. */
    return report_at("live-airpods-monitor.state",data,sizeof data,&age)&&
        auto_parse(data,r)&&r->warm&&r->blocks>=430&&
        installed_process(r->pid,"Live AirPods/Live AirPods.app/Contents/MacOS/LiveAirPods");
}
static int game_owner(void){
    char data[512];double age;
    int pid=0,at=0;long long stamp=0;
    if(!report_at("live-audio-gm.state",data,sizeof data,&age)||
       sscanf(data,"%9d %15lld %n",&pid,&stamp,&at)!=2||!at||
       strcmp(data+at,"Playing. Game Mode signal on. Verify Bluetooth timing separately.\n")||
       !installed_process(pid,"Live AirPods Game Mode/Watcher"))return 0;
    time_t now=time(NULL);
    if(stamp>now||now-stamp>7)return 0;
    /* The watcher only emits this message while holding its own lease.
       An OS-wide Game Mode signal or another game's session is insufficient. */
    return mode()==1?pid:0;
}
/* Membership comes from Core Audio. For two engines also require the same
   running executable. No project names or Live preferences are inspected. */
static bool matching_install(DirectRoute *r){
    if(!r->partnerPid)return true;
    char a[PATH_MAX],b[PATH_MAX];
    struct stat s;
    return r->livePid>1&&r->partnerPid>1&&r->livePid!=r->partnerPid&&
        r->livePid<=INT_MAX&&r->partnerPid<=INT_MAX&&
        !kill((int)r->livePid,0)&&!kill((int)r->partnerPid,0)&&
        proc_pidpath((int)r->livePid,a,sizeof a)>0&&proc_pidpath((int)r->partnerPid,b,sizeof b)>0&&
        !strcmp(a,b)&&!lstat(a,&s)&&S_ISREG(s.st_mode);
}
static bool still_quiet(OutputReport first,int watcher,DirectRoute *r){
    OutputReport last;
    if(!r->livePid||front_pid()!=(int)r->livePid||paused()||!watcher||watcher!=game_owner())return false;
    return matching_install(r)&&quiet_output(&last)&&continuing_silence(first,last)&&r->ap==destination();
}
/* The last check, inside direct_attach_final after the gate, receipt and
   capture checks, immediately before the member write. Fresh sound may
   have been published while those ran. Same session, lease, pause, stop. */
typedef struct {OutputReport first;int watcher;DirectRoute *r;} FinalQuiet;
static bool final_quiet(void *context){
    FinalQuiet *f=context;
    return !requested_stop(0)&&owned_lease()&&session_alive()&&
        still_quiet(f->first,f->watcher,f->r)&&!paused()&&!requested_stop(0);
}
static int run_guard(bool check){
    OutputReport first={0};
    int watcher=game_owner();
    if(!watcher||!quiet_output(&first)||paused()){
        puts(check?"STANDARD":"CANCELLED");return check?3:0;
    }
    int monitor=first.pid;
    int lock=lifecycle(check);
    if(lock<0){puts(check?"STANDARD":"CANCELLED");return check?3:0;}
    DirectRoute r={0};
    int front=front_pid();
    const char *issue=direct_prepare_pair(&r,(U)monitor,front>1?(U)front:0);
    bool active=false,attempted=false;
    if(!issue&&!still_quiet(first,watcher,&r))issue=DIRECT_CHANGED;
    if(!issue&&!check){
        /* Keep the existing Game Mode session while we take over its lease.
           Do not request it from a cold start or from another game's signal. */
        for(int i=0;i<5;i++){
            if(requested_stop(80)||!still_quiet(first,watcher,&r)){issue=DIRECT_CHANGED;break;}
        }
        if(!issue){
            puts("CONNECTING");
            if(!acquire_lease()||!owned_lease()||requested_stop(0)||
               !still_quiet(first,watcher,&r)||requested_stop(0)||!session_alive())issue=DIRECT_CHANGED;
        }
        if(!issue){
            FinalQuiet final={first,watcher,&r};
            issue=direct_attach_final(&r,final_quiet,&final);
            attempted=r.written;
        }
        Q begin=nanos(),beat=begin,absent=0;
        bool capture=false;
        while(!issue&&!requested_stop(70)){
            if(kill(monitor,0)||paused()){issue=DIRECT_LOST;break;}
            issue=direct_poll(&r);
            if(issue)break;
            Q now=nanos();
            if(!session_alive()||(now-beat>=700000000ULL&&futimes(leaseFd,NULL))){
                issue=DIRECT_INTERRUPTED;break;
            }
            if(now-beat>=700000000ULL)beat=now;
            if(!direct_ready(&r)){
                if(active){active=false;puts("WARMING");}
                if(now-begin>5500000000ULL&&!r.settled)issue=DIRECT_UNSETTLED;
                continue;
            }
            if(mode()==1){
                absent=0;
                if(!active||capture!=r.capturing){
                    capture=r.capturing;active=true;puts(capture?"CAPTURING":"READY");
                }
            }else{
                if(!absent)absent=now;
                if(active){active=false;puts("WARMING");}
                if(now-absent>800000000ULL)issue=DIRECT_INTERRUPTED;
            }
        }
        if(attempted)puts("RETURNING");
        release_lease();
    }
    bool closed=direct_close(&r);
    close(lock);
    if(!closed){puts("RECOVER");return 6;}
    if(check){puts(issue?"STANDARD":"AVAILABLE");return issue?3:0;}
    /* Every safe refusal returns to regular playback. No operator action. */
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
    if(!basepaths()||!load_audio()||!libraries()){puts("ERROR Standard audio");return 2;}
    return run_guard(check);
}
