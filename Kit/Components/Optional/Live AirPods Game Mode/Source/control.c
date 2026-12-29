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
    return path(state,"live-airpods-monitor.state")&&path(pauseFile,"live-airpods-monitor.pause")&&
           path(status,"live-audio-gm.state");
}
#include "manual.h"
static void release_request(void){
    if(session>=0){
        unlink(lease);close(session);session=-1;
    }
}
static bool request(void){
    if(!path(lease,"live-audio-gm.XXXXXX"))return false;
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
    if(!path(tmp,"live-audio-gm.state.XXXXXX"))return;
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
enum Decision { WAIT, STABILIZE, START, EXISTING, HELD, FAILED, UNKNOWN };
#define CONFIRM_NS 350000000ULL
#define LOSS_NS 800000000ULL
typedef struct { bool engaged; Q absent; } PolicyWatch;

/* Only start when the same output is free of other playback. The monitor
   can be draining silence after an export while a browser owns the sound.
   This does not terminate an existing lease or change the audio route. */
static bool exclusive_start(int monitor){
    U dev=destination(),ps[512],count=ids(SYSTEM,'prs#',GLOBAL,ps,512);
    if(!dev||!count||monitor<2)return false;
    bool seen=false;
    for(U i=0;i<count;i++){
        U active=0,devices[128];
        if(get(ps[i],'piro',GLOBAL,&active,sizeof active)!=sizeof active)return false;
        if(!active)continue;
        U n=ids(ps[i],'pdv#',OUTPUT,devices,128);
        if(!n)return false;
        for(U j=0;j<n;j++)if(devices[j]==dev){
            if(integer(ps[i],'ppid')!=(U)monitor)return false;
            seen=true;
        }
    }
    return seen;
}
/* Unknown never authorizes a launch or a positive signal. Once verified,
   tolerate a short dropout of the policy reading only, as RouteGuard does.
   All device, Live, lease and user-release checks still take precedence. */
static bool policy_lost(PolicyWatch *watch,int mode,Q now,Q start){
    if(mode==1){watch->engaged=true;watch->absent=0;return false;}
    if(!watch->engaged)return now>=start&&now-start>=8000000000ULL;
    if(!watch->absent)watch->absent=now;
    return now>=watch->absent&&now-watch->absent>=LOSS_NS;
}
static int wait_until(Q now,Q until,int ms){
    if(now>=until)return 1;
    Q step=(until-now+999999ULL)/1000000ULL;
    return step<(Q)ms?(int)step:ms;
}
static enum Decision decide(bool wanted,bool own,bool blocked,int mode,Q now,Q candidate,Q next){
    if(!wanted)return WAIT;
    if(blocked)return FAILED;
    if(own)return HELD;
    if(mode>0)return EXISTING;
    if(mode<0)return UNKNOWN;
    if(now<candidate||now-candidate<CONFIRM_NS||now<next)return STABILIZE;
    return START;
}
/* Before a new request only. A blip cannot arm a request just because a
   second app stops: as before, wait for a new playback report. A newer
   monitor marks every playing report once another client shared the
   output. Waiting or a stale serial never arms, and a recent new serial of
   fresh exclusive sound ends the wait at once. The monitor withdraws it
   if that run ends. The full confirm window still follows.
   Second way, newest monitors only: strike=N on a waiting report, three
   separate fresh notes with only that monitor on the output. N alone
   starts nothing. A recent N holds: the full confirm window runs, START
   never comes, for at most STRIKE_AGE. The monitor writes the very next
   serial only on a later fresh note of the same uninterrupted run, at
   least 480 ms after N. That serial, recent, ends the wait only after this
   observer held N. Any other recent serial holds anew, from the start of
   the window. A stale serial, a mark-free report or another client waits.
   Returns 0 to go on, 1 to wait, 2 to hold. */
static int shared_wait(Stream *deferred,Stream x,bool sole){
    if(sole&&x.strike){
        bool same=deferred->strike&&deferred->pid==x.pid&&deferred->src==x.src&&deferred->sink==x.sink;
        if(same&&x.recent&&x.strike==(deferred->strike<999999999u?deferred->strike+1:1))return 0;
        if(same&&x.lasting&&x.strike==deferred->strike)return 2;
        *deferred=x;
        if(x.recent)return 2;
        deferred->strike=0;return 1;
    }
    if(!sole||x.waiting||(x.resume&&!x.recent))*deferred=x;
    else if(x.resume&&x.recent&&x.resume!=deferred->resume)*deferred=(Stream){0};
    deferred->strike=0;
    return deferred->pid==x.pid&&deferred->seq==x.seq;
}
static const char *reason(Checks s){
    if(s.released)return "Handed off";
    if(!s.fresh)return "No fresh Live playback";
    if(!s.headset)return "No active stereo AirPods";
    if(!s.sameOutput)return "Monitor not on those AirPods";
    if(!s.bus)return "Dedicated Live output unavailable";
    if(!s.live)return "No exclusive Live source";
    if(s.warm)return "Editing in Live, keeping existing output only";
    return "Live playing through stereo AirPods";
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
/* Only check whether the system exposes a usable process list. Do not fetch
   process IDs, open a device, start a session, or read audio during setup. */
static bool live_process_support(void){
    Address processes={'prs#',GLOBAL,0};
    U size=0;
    return !AudioObjectGetPropertyDataSize(SYSTEM,&processes,0,NULL,&size)
        && size%sizeof(U)==0 && size<=512*sizeof(U);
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
    if(argc==2&&!strcmp(argv[1],"--live-support"))return live_process_support()?0:3;
    if(argc==2&&!strcmp(argv[1],"--focus-check")){
        int front=front_pid();
        printf("Active Live instance on dedicated output=%d, idle report=%d, stereo selected=%d\n",
              live_foreground(source_device(),front),idle_monitor(state)!=0,destination()!=0);
        return 0;
    }
    if(argc==2&&!strcmp(argv[1],"--observe")){observe(45);return 0;}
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
    char lock[PATH_MAX];if(!path(lock,"live-audio-gm.lock"))return 5;
    int lockfd=open(lock,O_CREAT|O_RDWR|O_CLOEXEC|O_NOFOLLOW,0600);
    if(lockfd<0||flock(lockfd,LOCK_EX|LOCK_NB))return 6;
    signal(SIGTERM,finish);signal(SIGINT,finish);signal(SIGHUP,finish);
    int q=kqueue();if(q>=0)fcntl(q,F_SETFD,FD_CLOEXEC);
    manual_open(q);
    Q candidate=0,next=0,started=0,heartbeat=0;
    Heartbeat beat={0};bool blocked=false;EditSession edit={0};
    PolicyWatch watch={0};bool manualOnly=false;
    Stream deferred={0},opening={0};
    while(!done){
        int fd=subscribe(q);
        Q now=nanos();
        Stream x={0}; Checks s=snapshot(state,pauseFile,&x);
        bool armed=manual_requested();
        bool force=armed&&!s.released&&manual_target();
        bool fresh=s.fresh&&advancing(&beat,x,now);
        bool audible=eligible_session(s)&&fresh;
        /* Monitor IDs are local to its process. Never carry the debounce,
           or an existing request, through a monitor or route replacement. */
        bool changed=candidate&&fresh&&(x.pid!=opening.pid||x.src!=opening.src||x.sink!=opening.sink);
        bool replaced=changed&&session>=0;
        if(changed)candidate=0;
        bool shared=false,hold=false;
        if(audible&&(session<0||manualOnly)&&!blocked){
            unsigned held=deferred.strike;
            int gate=shared_wait(&deferred,x,exclusive_start(x.pid));
            /* Confirm on a new note only after the full window. Do not
               wait out the rest of the window in the silence after it
               if policy was busy, unknown or the observer woke late. */
            if(!gate&&x.strike&&(!candidate||now<candidate||now-candidate<CONFIRM_NS||now<next)){
                deferred=x;
                gate=2;
            }
            /* A pending note series can neither delay a manual request
               nor take it over when the user turns the override off.
               A manual start gets its own full confirmation window. */
            if(gate==2&&(force||session>=0)){
                if(held&&session<0)candidate=0;
                deferred.strike=0;
                gate=1;
            }
            shared=gate==1;hold=gate==2;
            if(shared)audible=false;
            /* A newly held strike serial, or the original proof after a
               hold, starts the whole window. Only N+1 keeps N's window. */
            if(deferred.strike!=held&&(hold||!x.strike))candidate=0;
        }else deferred.strike=0;
        bool editing=false;
        if(s.warm){
            /* The monitor is passing silence. A radio interruption, handoff or
               observer restart must never launch a new session from silence. */
            bool valid=fresh&&s.headset&&s.sameOutput&&s.bus&&s.live&&!s.released;
            editing=hold_decision(&edit,session>=0,1,destination(),x.pid,
                valid&&live_foreground(source_device(),front_pid()),valid,now);
        }else if(!audible)editing=keep_edit(&edit,session>=0,s.released,state,now);
        if(audible&&!hold)edit=(EditSession){.owner=x.pid,.sink=destination()};
        /* Reuse the one existing session. A manual request is never
           proof of a real Live stream for the automatic route guard. */
        bool liveWanted=(audible||editing)&&!replaced;
        bool desired=liveWanted||force;
        manualOnly=force&&!liveWanted;
        if(desired&&!candidate){candidate=now;opening=x;}
        int mode=desired?policy():-1;
        int delay=editing?400:desired?250:armed?650:8000;
        /* A hold never starts. It ends on the monitor's next write. */
        switch(decide(desired,session>=0,blocked,mode,now,candidate,hold?~0ULL:next)){
        case WAIT:
            if(session>=0){release_request();next=now+2000000000ULL;}
            candidate=0;blocked=false;forget(&edit);
            report(s.released?"Handoff requested. No helper.":armed?
                "Manual. Waiting for stereo AirPods.":shared?
                "Waiting for Live playback without other audio.":"Idle. No Game Mode request.");
            break;
        /* A different game's positive signal cannot count toward our
           startup check. Require the whole window once that signal ends. */
        case EXISTING:candidate=0;report(manualOnly?"Manual. Game Mode already active.":"Game Mode already active. No helper started.");break;
        case UNKNOWN:candidate=0;report(manualOnly?"Manual. Game Mode unavailable.":"Game Mode signal unavailable. No helper started.");break;
        case STABILIZE:{
            if(manualOnly)report("Manual. Requesting Game Mode.");
            Q due=candidate+CONFIRM_NS;
            /* Wake at the actual safety deadline, without polling faster
               throughout the session. Repeat the full gate on that wake.
               A hold keeps the normal interval: the report change wakes it. */
            if(!hold)delay=wait_until(nanos(),due>next?due:next,delay);
            break;
        }
        case START:
            if(!done&&request()){
                started=heartbeat=nanos();watch=(PolicyWatch){0};
                report(manualOnly?"Manual. Requesting Game Mode.":"Playing. Requested Game Mode.");
            }else{blocked=true;report("Launch failed. Waiting for the next playback.");}
            break;
        case HELD:
            if(access(lease,F_OK)||(now-heartbeat>=1000000000ULL&&futimes(session,NULL))){
                release_request();blocked=true;report("Helper stopped. Waiting for the next playback.");
            }else if(policy_lost(&watch,mode,now,started)){
                release_request();blocked=true;
                report(watch.engaged?"Game Mode unavailable. Waiting for the next playback.":
                    "Game Mode did not engage. No more requests this playback.");
            }else{
                if(watch.absent)delay=wait_until(nanos(),watch.absent+LOSS_NS,delay);
                if(now-heartbeat>=1000000000ULL)heartbeat=now;
                if(manualOnly)report(mode==1?"Manual. Game Mode signal on.":
                    mode<0?"Manual. Game Mode unavailable.":"Manual. Requesting Game Mode.");
                else if(mode==1&&editing&&s.warm)report("Playing. Game Mode signal on. Verify Bluetooth timing separately.");
                else if(mode==1&&editing)report("Editing in Live. Game Mode retained. AirPods output released.");
                else if(mode==1)report("Playing. Game Mode signal on. Verify Bluetooth timing separately.");
                else if(mode<0)report("Playing. Requested Game Mode, signal unavailable.");
                else report("Playing. Requested Game Mode.");
            }
            break;
        case FAILED:report(manualOnly?"Manual. Game Mode unavailable.":"Game Mode unavailable. Waiting for the next playback.");break;
        }
        wait_for_change(q,fd,delay);
    }
    manual_close();release_request();report("Stopped. No Game Mode request.");return 0;
}
#endif
