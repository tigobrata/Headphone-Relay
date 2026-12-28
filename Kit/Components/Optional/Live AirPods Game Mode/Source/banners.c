/* Optional, per-user. Watch actual Game Mode transitions for all apps while
   Relay is on. Only invoke Close for a matching Notification Center banner.
   Never press the default action, send input or persist notification text. */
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
#include <poll.h>
#include <sys/stat.h>
#include <sys/file.h>
typedef void *Ref;
typedef uint64_t U64;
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
extern uint32_t notify_register_file_descriptor(const char*,int*,int,int*);
static char watcher[PATH_MAX],state[PATH_MAX],root[PATH_MAX];
static const char modeKey[]="com.apple.system.console_mode_changed";
static const char centerPath[]="/System/Library/CoreServices/NotificationCenter.app/Contents/MacOS/NotificationCenter";
static int token=-1;
static int mode(void){
    U64 s=0;
    if(token==-1&&notify_register_check(modeKey,&token))return -1;
    return notify_get_state(token,&s)?-1:(s!=0);
}
static bool load(void){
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
    return snprintf(watcher,sizeof watcher,"%s/Library/Application Support/Live AirPods Game Mode/Watcher",home)<(int)sizeof watcher &&
           snprintf(state,sizeof state,"%slive-audio-gm.state",root)<(int)sizeof state;
}
static bool same(int pid,const char *path){
    char s[4096];return pid>1&&proc_pidpath(pid,s,sizeof s)>0&&!strcmp(s,path);
}
/* Resolve only Notification Center. Do not enumerate games or the front app. */
static int center(void){
    runLoop(*defaultMode,0.002,0);
    Ref apps=ARG(cls("NSRunningApplication"),"runningApplicationsWithBundleIdentifier:",str("com.apple.notificationcenterui"));
    if(NUMBER(apps,"count")!=1)return 0;
    Ref p=OBJ(apps,"firstObject");
    int pid=CALL(int,p,0)(p,sel("processIdentifier"));
    return same(pid,centerPath)?pid:0;
}
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+1.e-9*t.tv_nsec;}
static bool valid_report(const char *data,long long t,int *owner){
    long long stamp=0;int pid=0,offset=0;
    if(sscanf(data,"%9d %12lld %n",&pid,&stamp,&offset)!=2||pid<2||!offset||
       !data[offset]||stamp<=0||stamp>t||t-stamp>18||!strncmp(data+offset,"Stopped.",8))return false;
    *owner=pid;return true;
}
static int active_watcher(void){
    int fd=open(state,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
    if(fd<0)return 0;
    struct stat s;
    char data[256]={0};
    bool safe=!fstat(fd,&s)&&s.st_uid==getuid()&&S_ISREG(s.st_mode)&&s.st_nlink==1&&
        !(s.st_mode&077)&&s.st_size>0&&s.st_size<(off_t)sizeof data&&read(fd,data,sizeof data-1)==s.st_size;
    close(fd);
    int pid=0;
    return safe&&valid_report(data,time(NULL),&pid)&&same(pid,watcher)?pid:0;
}
typedef struct {int owner,nc,on;double until;} Window;
static Window window;
static bool transition(int before,int after){
    return (before==0&&after==1)||(before==1&&after==0);
}
static bool allowed(Window w,double at,int owner,int nc,int signal){
    return w.owner>1&&w.owner==owner&&w.nc>1&&w.nc==nc&&w.on==signal&&
        (signal==1||signal==0)&&at<w.until;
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
        if(banner(e,on)&&trusted()&&same(window.nc,centerPath)){
            int owner=active_watcher(),signal=mode();
            if(on==window.on&&allowed(window,now(),owner,window.nc,signal))
                result=perform(e,a)==0?1:-1;
        }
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
        printf("Accessibility=%d gameObserver=%d center=%d mode=%d\n",
            trusted(),active_watcher()>1,center()>1,mode());
        drain(p);return 0;
    }
    if(argc==2&&!strcmp(argv[1],"--login")){
        for(int i=0;i<600&&!trusted();i++)sleep(1);
    }else if(argc!=1)return 2;
    if(!trusted()){drain(p);return 3;}
    drain(p);
    char file[PATH_MAX];if(snprintf(file,sizeof file,"%slive-airpods-banner.lock",root)>=(int)sizeof file)return 4;
    int lock=open(file,O_RDWR|O_NOFOLLOW|O_CREAT|O_CLOEXEC,0600);
    struct stat chk;
    if(lock<0||fstat(lock,&chk)||!S_ISREG(chk.st_mode)||chk.st_nlink!=1||
       chk.st_uid!=getuid()||(chk.st_mode&077))return 5;
    for(int i=0;flock(lock,LOCK_EX|LOCK_NB);i++){
        if(i>90)return 5;
        sleep(1);
    }
    if(ftruncate(lock,0)==0)dprintf(lock,"%d\n",getpid());
    /* Listen to the mode signal, never to the notification database.
       Skip anything already visible at startup. No AX traversal at idle.
       A periodic read covers missed notifications and macOS sleep. */
    int fd=-1,notice=-1;
    if(notify_register_file_descriptor(modeKey,&fd,0,&notice))fd=-1;
    int last=mode();
    for(;;){
        int duration=window.owner?45:fd>=0?8000:450;
        struct pollfd item={.fd=fd,.events=POLLIN};
        int r=poll(&item,fd>=0?1:0,duration);
        if(r<0){if(errno==EINTR)continue;return 6;}
        if(r>0){
            int event;
            if(!(item.revents&POLLIN)||read(fd,&event,sizeof event)!=sizeof event)return 6;
        }
        int next=mode();
        if(next!=last){
            window=(Window){0};
            if(transition(last,next)){
                int owner=active_watcher();
                if(owner&&trusted())window=(Window){owner,0,next,now()+4.25};
            }
            last=next;
        }
        if(!window.owner)continue;
        if(now()>=window.until||window.owner!=active_watcher()||!trusted()){
            window=(Window){0};continue;
        }
        p=pool();
        if(!window.nc)window.nc=center();
        if(window.nc){
            if(!same(window.nc,centerPath)||scan(window.nc,next,1))window=(Window){0};
        }
        drain(p);
    }
}
#endif
