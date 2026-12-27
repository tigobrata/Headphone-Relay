/* Per-user, opt-in. Only touch the Close action of a Game Mode banner posted
   just after a local Live AirPods session changes. No clicks, keystrokes or logs
   of notification contents. Unknown signals and competing games are left alone. */
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <fcntl.h>
#include <limits.h>
#include <errno.h>
#include <time.h>
#include <dlfcn.h>
#include <sys/event.h>
#include <sys/stat.h>
#include <sys/file.h>
#include "audio.h"
typedef void *Ref;
typedef uint64_t U64;
typedef struct {int ours,other,nc,frontLive;} Apps;
static Ref (*sel)(const char*),(*cls)(const char*),(*pool)(void);
static void (*drain)(Ref),(*drop)(Ref);
static Ref send;
static Ref *defaultMode;
static int (*runLoop)(Ref,double,unsigned char);
#define CALL(ret,obj,name,...) ((ret (*)(Ref,Ref,##__VA_ARGS__))send)
#define OBJ(o,n) CALL(Ref,o,n)((o),sel(n))
#define ARG(o,n,a) CALL(Ref,o,n,Ref)((o),sel(n),(a))
#define NUMBER(o,n) CALL(long,o,n)((o),sel(n))
static Ref str(const char *ascii){return ARG(cls("NSString"),"stringWithUTF8String:",(Ref)ascii);}
static const char *utf(Ref s){
    if(!s||!CALL(bool,s,0,Ref)(s,sel("isKindOfClass:"),cls("NSString")))return "";
    const char *p=CALL(const char*,s,0)(s,sel("UTF8String"));return p?p:"";
}
static long (*typeID)(Ref),(*arrayType)(void),(*count)(Ref);
static Ref (*at)(Ref,long);
static Ref (*makeAX)(int);
static int (*copyAX)(Ref,Ref,Ref*),(*actions)(Ref,Ref*),(*perform)(Ref,Ref),(*limitAX)(Ref,float);
static bool (*trusted)(void);
extern int proc_pidpath(int,void*,uint32_t);
extern uint32_t notify_register_check(const char*,int*),notify_get_state(int,U64*);
static char watcher[PATH_MAX],session[PATH_MAX],state[PATH_MAX],root[PATH_MAX];
static int token=-1;
static int mode(void){
    U64 s=0;
    if(token==-1&&notify_register_check("com.apple.system.console_mode_changed",&token))return -1;
    return notify_get_state(token,&s)?-1:(s!=0);
}
static bool load(void){
    if(!load_audio())return false;
    if(!dlopen("/System/Library/Frameworks/AppKit.framework/AppKit",RTLD_NOW|RTLD_GLOBAL)||
       !dlopen("/System/Library/Frameworks/ApplicationServices.framework/ApplicationServices",RTLD_NOW|RTLD_GLOBAL))return false;
#define GET(v,n) if(!(v=dlsym(RTLD_DEFAULT,n)))return false
    GET(sel,"sel_registerName");GET(cls,"objc_getClass");GET(send,"objc_msgSend");
    GET(pool,"objc_autoreleasePoolPush");GET(drain,"objc_autoreleasePoolPop");
    GET(drop,"CFRelease");GET(typeID,"CFGetTypeID");GET(arrayType,"CFArrayGetTypeID");
    GET(count,"CFArrayGetCount");GET(at,"CFArrayGetValueAtIndex");
    GET(makeAX,"AXUIElementCreateApplication");GET(copyAX,"AXUIElementCopyAttributeValue");
    GET(actions,"AXUIElementCopyActionNames");GET(perform,"AXUIElementPerformAction");
    GET(defaultMode,"kCFRunLoopDefaultMode");GET(runLoop,"CFRunLoopRunInMode");
    GET(limitAX,"AXUIElementSetMessagingTimeout");GET(trusted,"AXIsProcessTrusted");
#undef GET
    const char *home=getenv("HOME");
    if(!home||!confstr(_CS_DARWIN_USER_TEMP_DIR,root,sizeof root))return false;
    return snprintf(watcher,sizeof watcher,"%s/Library/Application Support/Headphone Relay Universal Game Mode/Watcher",home)<(int)sizeof watcher &&
           snprintf(session,sizeof session,"%s/Library/Application Support/Headphone Relay Universal Game Mode/Live Session.app/Contents/MacOS/Session",home)<(int)sizeof session &&
           snprintf(state,sizeof state,"%shr-universal-gm.state",root)<(int)sizeof state;
}
static bool same(int pid,const char *path){
    char s[4096];return pid>1&&proc_pidpath(pid,s,sizeof s)>0&&!strcmp(s,path);
}
static bool flag(Ref bundle,const char *key){
    Ref val=ARG(bundle,"objectForInfoDictionaryKey:",str(key));
    if(!val||!CALL(bool,val,0,Ref)(val,sel("respondsToSelector:"),sel("boolValue")))return false;
    return CALL(bool,val,0)(val,sel("boolValue"));
}
static Apps apps(void){
    refresh_source_choice(); /* Each scan, including the revalidation right before Close. */
    Ref w=OBJ(cls("NSWorkspace"),"sharedWorkspace");
    runLoop(*defaultMode,0.002,0); /* NSWorkspace updates its app list on the main run loop. */
    Ref list=OBJ(w,"runningApplications");Apps a={0};
    Ref front=OBJ(w,"frontmostApplication");
    int frontPid=front?CALL(int,front,0)(front,sel("processIdentifier")):0;
    a.frontLive=focused_source(source_device(),frontPid);
    long n=NUMBER(list,"count");
    if(n<=0||n>2500){a.other=1;return a;}
    for(long i=0;i<n;i++){
        Ref p=CALL(Ref,list,0,long)(list,sel("objectAtIndex:"),i);
        const char *bid=utf(OBJ(p,"bundleIdentifier"));
        int pid=CALL(int,p,0)(p,sel("processIdentifier"));
        if(!strcmp(bid,"com.apple.notificationcenterui")){a.nc=pid;continue;}
        if(!strcmp(bid,"local.hr-universal-game-session")&&same(pid,session)){a.ours++;continue;}
        Ref url=OBJ(p,"bundleURL");if(!url)continue;
        Ref b=ARG(cls("NSBundle"),"bundleWithURL:",url);if(!b)continue;
        const char *cat=utf(ARG(b,"objectForInfoDictionaryKey:",str("LSApplicationCategoryType")));
        if(strcasestr(cat,"games")||flag(b,"GCSupportsGameMode")||flag(b,"LSSupportsGameMode"))a.other=1;
    }
    return a;
}
static Ref attr(Ref x,const char *key){
    Ref value=NULL;return copyAX(x,str(key),&value)?NULL:value;
}
static bool eq(Ref x,const char *key,const char *s){
    Ref v=attr(x,key);if(!v)return false;
    bool ok=!strcmp(utf(v),s);drop(v);return ok;
}
static bool title_ok(const char *s,int on){
    return !strcmp(s,on?"Game Mode: On":"Game Mode: Off") ||
           !strcmp(s,on?"Game Mode On":"Game Mode Off") ||
           !strcmp(s,on?"Game Mode Enabled":"Game Mode Disabled") ||
           !strcmp(s,on?"Modo de jogo ativado":"Modo de jogo desativado");
}
static bool close_action(const char *a){
    return !strcmp(a,"AXClose")||!strcmp(a,"Name:Close")||!strncmp(a,"Name:Close\n",11)||
           !strcmp(a,"Name:Fechar")||!strncmp(a,"Name:Fechar\n",12);
}
static bool banner(Ref e,int on){
    if(!eq(e,"AXSubrole","AXNotificationCenterBanner"))return false;
    Ref d=attr(e,"AXDescription");if(!d)return false;
    const char *description=utf(d);
    bool prefix=(!strncmp(description,"Game Mode",9) && strstr(description+9,"Game Mode"))||
        (!strncmp(description,"Modo de jogo",12)&&strstr(description+12,"Modo de jogo"));
    drop(d);if(!prefix)return false;
    Ref ch=attr(e,"AXChildren");if(!ch)return false;
    bool matched=false;
    if(typeID(ch)==arrayType()&&count(ch)>=1){
        Ref first=at(ch,0);
        if(eq(first,"AXRole","AXStaticText")){
            Ref v=attr(first,"AXValue");
            if(v){matched=title_ok(utf(v),on);drop(v);}
        }
    }
    drop(ch);return matched;
}
static int close_one(Ref e,int on){
    Ref acts=NULL;
    if(actions(e,&acts)||!acts)return -1;
    int result=-1;
    if(typeID(acts)==arrayType())for(long i=0;i<count(acts);i++){
        Ref a=at(acts,i);
        if(!close_action(utf(a)))continue;
        /* Revalidate right before the one targeted action. Never press the default action. */
        Apps p=apps();
        if(p.frontLive&&!p.other&&p.ours==on&&mode()==on&&banner(e,on))result=perform(e,a)==0?1:-1;
        break;
    }
    drop(acts);return result;
}
static int search(Ref e,int level,int on,int act,int *left){
    if(--(*left)<0||level>7)return 0;
    if(level==1&&!eq(e,"AXSubrole","AXSystemDialog"))return 0;
    if(level&&eq(e,"AXSubrole","AXNotificationCenterBanner")){
        if(!banner(e,on))return 0;
        return act?close_one(e,on):1;
    }
    Ref a=attr(e,level?"AXChildren":"AXWindows");
    if(!a)return 0;
    int found=0;
    if(typeID(a)==arrayType())for(long i=0;i<count(a)&&i<10&&!found;i++)
        found=search(at(a,i),level+1,on,act,left);
    drop(a);return found;
}
static int scan(int nc,int on,int act){
    Ref app=makeAX(nc);if(!app)return 0;
    limitAX(app,.075f);
    int left=48,found=search(app,0,on,act,&left);drop(app);return found;
}
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+1.e-9*t.tv_nsec;}
enum Signal{MISSING,REST,OWN,BLOCKED};
static enum Signal read_signal(int *owner){
    int fd=open(state,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
    if(fd<0)return MISSING;
    struct stat s;
    char data[256]={0},note[140]={0};
    bool safe=!fstat(fd,&s)&&s.st_uid==getuid()&&S_ISREG(s.st_mode)&&s.st_nlink==1&&
        s.st_size>0&&s.st_size<(off_t)sizeof data&&read(fd,data,sizeof data-1)==s.st_size;
    close(fd);
    int pid=0;long stamp=0;
    if(!safe||sscanf(data,"%d %ld %139[^\n]",&pid,&stamp,note)!=3||!same(pid,watcher))return MISSING;
    *owner=pid;
    if(!strncmp(note,"Idle.",5)||!strncmp(note,"Handoff requested.",18)||!strncmp(note,"Stopped.",8))
        return REST;
    if((!strcmp(note,"Playing. Game Mode signal on. Verify Bluetooth timing separately.")||
        !strcmp(note,"Editing in Live. Game Mode retained. AirPods output released."))&&
       stamp<=time(NULL)&&time(NULL)-stamp<=7)return OWN;
    return BLOCKED;
}
static bool allowed(int prev,int next,int sameWatcher,int held,int own,int games,int signal){
    if(!sameWatcher||games||signal<0)return false;
    if(next==OWN)return prev!=OWN&&own==1&&signal==1;
    return prev==OWN&&next==REST&&held&&own==0&&signal==0;
}
static void wait_event(int q,int ms){
    int fd=open(state,O_EVTONLY|O_NOFOLLOW|O_CLOEXEC);
    if(q>=0&&fd>=0){
        struct kevent e;
        EV_SET(&e,fd,EVFILT_VNODE,EV_ADD|EV_CLEAR|EV_ONESHOT,NOTE_DELETE|NOTE_RENAME|NOTE_WRITE,0,NULL);
        struct timespec limit={ms/1000,(ms%1000)*1000000L};
        if(kevent(q,&e,1,&e,1,&limit)<0)usleep(60000);
    }else usleep(300000);
    if(fd>=0)close(fd);
}
#ifndef UNIT_TEST
int main(int argc,char **argv){
    if(!load())return 2;
    Ref p=pool();
    if(argc==2&&!strcmp(argv[1],"--request")){
        /* Only the interactive installer can request consent. Never prompt at login. */
        Ref *key=dlsym(RTLD_DEFAULT,"kAXTrustedCheckOptionPrompt");
        Ref *yes=dlsym(RTLD_DEFAULT,"kCFBooleanTrue");
        bool (*check)(Ref)=dlsym(RTLD_DEFAULT,"AXIsProcessTrustedWithOptions");
        if(!key||!yes||!check)return 7;
        Ref options=CALL(Ref,0,0,Ref,Ref)(cls("NSDictionary"),sel("dictionaryWithObject:forKey:"),*yes,*key);
        check(options);usleep(300000);drain(p);return 0;
    }
    if(argc==2&&!strcmp(argv[1],"--check")){
        Apps a=apps();int pid=0;
        printf("Accessibility=%d gameObserver=%d helper=%d otherGame=%d center=%d mode=%d\n",
            trusted(),read_signal(&pid)!=MISSING,a.ours,a.other,a.nc>0,mode());
        drain(p);return 0;
    }
    if(argc==2&&!strcmp(argv[1],"--login")){
        for(int i=0;i<600&&!trusted();i++)sleep(1);
    }else if(argc!=1)return 2;
    if(!trusted()){drain(p);return 3;}
    drain(p);
    char file[PATH_MAX];if(snprintf(file,sizeof file,"%shr-universal-banner.lock",root)>=(int)sizeof file)return 4;
    int lock=open(file,O_RDWR|O_NOFOLLOW|O_CREAT|O_CLOEXEC,0600);
    struct stat chk;
    if(lock<0||fstat(lock,&chk)||!S_ISREG(chk.st_mode)||chk.st_nlink!=1||
       chk.st_uid!=getuid()||(chk.st_mode&077))return 5;
    for(int i=0;flock(lock,LOCK_EX|LOCK_NB);i++){
        if(i>90)return 5;
        sleep(1);
    }
    if(ftruncate(lock,0)==0)dprintf(lock,"%d\n",getpid());
    int q=kqueue(),pid=0,last=read_signal(&pid),owner=pid;
    int held=0,on=0,previous=last,watch=0,nc=0,armed=0;
    double until=0;
    while(true){
        int next=read_signal(&pid);
        if(next!=last||owner!=pid){
            previous=last;watch=(owner==pid)&&(next==OWN||(next==REST&&last==OWN&&held));
            on=next==OWN;armed=0;until=now()+1.95;
            if(next!=REST)held=0;
            last=next;owner=pid;
        }
        if(watch&&now()<until){
            p=pool();
            if(!armed){
                Apps a=apps();nc=a.nc;
                if(a.other||!a.frontLive)watch=held=0;
                else if(nc&&allowed(previous,next,1,held,a.ours,a.other,mode())){
                    held=on;
                    /* Ignore a banner already visible when this transition was detected. */
                    if(scan(nc,on,0))watch=0;
                    else armed=1;
                }
            }else{
                int closed=scan(nc,on,1);
                if(closed){
                    watch=0;
                    char stamp[120];int length=snprintf(stamp,sizeof stamp,"%d %lld %s %s\n",getpid(),(long long)time(NULL),on?"start":"stop",closed>0?"dismissed":"abstained");
                    if(length>0&&length<(int)sizeof stamp&&pwrite(lock,stamp,length,0)==length)ftruncate(lock,length);
                }
            }
            drain(p);
        }else watch=0;
        wait_event(q,watch?45:750);
    }
}
#endif
