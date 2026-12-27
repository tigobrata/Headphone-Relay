/* This controller is an ordinary per-user background process, not a game. */
#include "route.h"
#include "focus.h"
#include <sys/event.h>
#include <sys/time.h>
#include <spawn.h>
#include <sys/wait.h>
#include <crt_externs.h>
extern int proc_pidpath(int,void *,uint32_t);
extern uint32_t notify_register_check(const char *,int *);
extern uint32_t notify_get_state(int,uint64_t *);
static char root[PATH_MAX],state[PATH_MAX],pauseFile[PATH_MAX],lease[PATH_MAX],status[PATH_MAX],helper[PATH_MAX];
static int note=-1,session=-1;
static volatile sig_atomic_t done;
static void finish(int sig){done=1;}
static int policy(void){
    uint64_t active=0;
    if(note==-1&&notify_register_check("com.apple.system.console_mode_changed",&note))return -1;
    return notify_get_state(note,&active)?-1:(active!=0);
}
static int path(char *dest,const char *name){
    int n=snprintf(dest,PATH_MAX,"%s%s",root,name);
    return n>0&&n<PATH_MAX;
}
static bool paths(void){
    struct stat s;
    if(!confstr(_CS_DARWIN_USER_TEMP_DIR,root,sizeof root)||stat(root,&s)||
       s.st_uid!=getuid()||(s.st_mode&077))return false;
    return path(state,"hr-universal-monitor.state")&&path(pauseFile,"hr-universal-monitor.pause")&&
           path(status,"hr-universal-gm.state");
}
static void release_request(void){
    if(session>=0){
        unlink(lease);close(session);session=-1;
    }
}
static bool request(void){
    if(!path(lease,"hr-universal-gm.XXXXXX"))return false;
    session=mkstemp(lease);
    if(session<0)return false;
    fcntl(session,F_SETFD,FD_CLOEXEC);
    char owner[32];snprintf(owner,sizeof owner,"%d",getpid());
    /* Launch Services registers the accessory without bringing it to the front. */
    char *args[]={"/usr/bin/open","-g","-n",helper,"--args","--during-live",owner,lease+strlen(lease)-6,NULL};
    pid_t pid;
    if(posix_spawn(&pid,args[0],NULL,NULL,args,*_NSGetEnviron())!=0){release_request();return false;}
    int rc=0;
    Q deadline=nanos()+3000000000ULL;
    for(;;){
        pid_t finished=waitpid(pid,&rc,WNOHANG);
        if(finished==pid)break;
        if(finished<0&&errno!=EINTR){release_request();return false;}
        if(done||nanos()>deadline){
            release_request();
            kill(pid,SIGKILL); /* Reap only our own stuck open command. */
            while(waitpid(pid,&rc,0)<0&&errno==EINTR){}
            return false;
        }
        usleep(20000);
    }
    if(!WIFEXITED(rc)||WEXITSTATUS(rc)!=0){release_request();return false;}
    return true;
}
static void report(const char *msg){
    static char last[120]; static Q when;
    if(!strcmp(msg,last)&&nanos()-when<5000000000ULL)return;
    snprintf(last,sizeof last,"%s",msg);when=nanos();
    char tmp[PATH_MAX];
    if(!path(tmp,"hr-universal-gm.state.XXXXXX"))return;
    int fd=mkstemp(tmp);
    if(fd<0)return;
    dprintf(fd,"%d %lld %s\n",getpid(),(long long)time(NULL),msg);
    close(fd);if(rename(tmp,status))unlink(tmp);
}
/* Wait for an atomic replacement of the playback report. While active, also
   recheck the selected output and the relay independently of that report. */
static int subscribe(int kq){
    int fd=open(state,O_EVTONLY|O_CLOEXEC|O_NOFOLLOW);
    if(fd<0||kq<0)return fd;
    struct kevent change;
    EV_SET(&change,fd,EVFILT_VNODE,EV_ADD|EV_ONESHOT|EV_CLEAR,NOTE_DELETE|NOTE_RENAME|NOTE_WRITE,0,NULL);
    if(kevent(kq,&change,1,NULL,0,NULL)<0){close(fd);return -1;}
    return fd;
}
static void wait_for_change(int q,int fd,int ms){
    if(q>=0&&fd>=0&&!done){
        struct timespec delay={ms/1000,(ms%1000)*1000000L};
        struct kevent result;
        if(kevent(q,NULL,0,&result,1,&delay)<0&&errno!=EINTR)usleep(120000);
    }else if(!done)usleep(350000);
    if(fd>=0)close(fd);
}
enum Decision { WAIT, STABILIZE, START, EXISTING, HELD, FAILED };
static enum Decision decide(bool wanted,bool own,bool blocked,int mode,Q now,Q candidate,Q next){
    if(!wanted)return WAIT;
    if(blocked)return FAILED;
    if(own)return HELD;
    if(mode>0)return EXISTING;
    if(now-candidate<350000000ULL||now<next)return STABILIZE;
    return START;
}
static const char *reason(Checks s){
    if(s.released)return "Handed off";
    if(!s.fresh)return "No fresh Live playback";
    if(!s.headset)return "No active stereo AirPods";
    if(!s.sameOutput)return "Monitor not on those AirPods";
    if(!s.bus)return "Dedicated Live output unavailable";
    if(!s.live)return "No single source app";
    if(s.warm)return "Editing in the source app, keeping existing output only";
    return "App playing through stereo AirPods";
}
/* Observation is deliberately separate from the login task. It cannot start a helper. */
static void observe(int seconds){
    Q end=nanos()+seconds*1000000000ULL;
    char previous[256]={0};
    do{
        Stream x={0};Checks s=snapshot(state,pauseFile,&x);
        int mode=policy();
        char line[256];
        snprintf(line,sizeof line,"%s  |  Game Mode signal %s",reason(s),mode<0?"unknown":mode?"on":"off");
        if(strcmp(previous,line)){
            time_t now=time(NULL);char stamp[24];
            strftime(stamp,sizeof stamp,"%H:%M:%S",localtime(&now));
            printf("%s  %s\n",stamp,line);fflush(stdout);
            strlcpy(previous,line,sizeof previous);
        }
        if(seconds)usleep(250000);
    }while(nanos()<end);
}
#ifndef UNIT_TEST
int main(int argc,char **argv){
    umask(077);
    if(!paths())return 2;
    if(argc==2&&!strcmp(argv[1],"--mode")){
        int p=policy();
        puts(p<0?"Game Mode status unavailable":p?"Game Mode signal is on":"Game Mode signal is off");
        return 0;
    }
    if(!load_audio())return 3;
    if(argc==2&&!strcmp(argv[1],"--focus-check")){
        int front=front_pid();
        printf("Active Live instance on dedicated output=%d, idle report=%d, stereo selected=%d\n",
              live_foreground(source_device(),front),idle_monitor(state)!=0,destination()!=0);
        return 0;
    }
    if(argc==2&&!strcmp(argv[1],"--observe")){observe(25);return 0;}
    if(argc==2&&!strcmp(argv[1],"--check")){
        observe(0);
        return 0;
    }
    if(argc!=2||argv[1][0]!='/')return 4;
    char exe[PATH_MAX];
    int k=proc_pidpath(getpid(),exe,sizeof exe);
    if(k<=0)return 4;
    char *sep=strrchr(exe,'/');
    if(!sep)return 4;
    *sep=0;
    if(snprintf(helper,sizeof helper,"%s/Live Session.app",exe)>=(int)sizeof helper||
       strcmp(argv[1],helper)||access(helper,R_OK))return 4;
    char lock[PATH_MAX];if(!path(lock,"hr-universal-gm.lock"))return 5;
    int lockfd=open(lock,O_CREAT|O_RDWR|O_CLOEXEC|O_NOFOLLOW,0600);
    if(lockfd<0||flock(lockfd,LOCK_EX|LOCK_NB))return 6;
    signal(SIGTERM,finish);signal(SIGINT,finish);signal(SIGHUP,finish);
    int q=kqueue();if(q>=0)fcntl(q,F_SETFD,FD_CLOEXEC);
    Q candidate=0,next=0,started=0,heartbeat=0;
    Heartbeat beat={0};bool blocked=false;EditSession edit={0};
    while(!done){
        int fd=subscribe(q);
        Q now=nanos();
        Stream x={0}; Checks s=snapshot(state,pauseFile,&x);
        bool fresh=s.fresh&&advancing(&beat,x,now);
        bool audible=eligible_session(s)&&fresh;
        bool editing=false;
        if(s.warm){
            /* The monitor is passing silence. A radio interruption, handoff or
               observer restart must never launch a new session from silence. */
            bool valid=fresh&&s.headset&&s.sameOutput&&s.bus&&s.live&&!s.released;
            editing=hold_decision(&edit,session>=0,1,destination(),x.pid,
                valid&&live_foreground(source_device(),front_pid()),valid,now);
        }else if(!audible)editing=keep_edit(&edit,session>=0,s.released,state,now);
        if(audible)edit=(EditSession){.owner=x.pid,.sink=destination()};
        bool desired=audible||editing;
        if(desired&&!candidate)candidate=now;
        int mode=desired?policy():-1;
        switch(decide(desired,session>=0,blocked,mode,now,candidate,next)){
        case WAIT:
            if(session>=0){release_request();next=now+2000000000ULL;}
            candidate=0;blocked=false;forget(&edit);
            report(s.released?"Handoff requested. No helper.":"Idle. No Game Mode request.");
            break;
        case EXISTING:report("Game Mode already active. No helper started.");break;
        case STABILIZE:break;
        case START:
            if(!done&&request()){
                started=heartbeat=nanos();
                report("Playing. Requested Game Mode.");
            }else{blocked=true;report("Launch failed. Waiting for the next playback.");}
            break;
        case HELD:
            if(access(lease,F_OK)||(now-heartbeat>=1000000000ULL&&futimes(session,NULL))){
                release_request();blocked=true;report("Helper stopped. Waiting for the next playback.");
            }else if(mode==0&&now-started>8000000000ULL){
                release_request();blocked=true;report("Game Mode did not engage. No more requests this playback.");
            }else{
                if(now-heartbeat>=1000000000ULL)heartbeat=now;
                if(mode==1&&editing&&s.warm)report("Playing. Game Mode signal on. Verify Bluetooth timing separately.");
                else if(mode==1&&editing)report("Editing in Live. Game Mode retained. AirPods output released.");
                else if(mode==1)report("Playing. Game Mode signal on. Verify Bluetooth timing separately.");
                else if(mode<0)report("Playing. Requested Game Mode, signal unavailable.");
                else report("Playing. Requested Game Mode.");
            }
            break;
        case FAILED:report("Game Mode unavailable. Waiting for the next playback.");break;
        }
        wait_for_change(q,fd,editing?400:desired?250:8000);
    }
    release_request();report("Stopped. No Game Mode request.");return 0;
}
#endif
