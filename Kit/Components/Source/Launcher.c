/* One foreground window. All operations use fixed paths inside the sealed bundle.
   The monitor is a separate login service. Closing the window is always safe.
   Load AppKit as in the other C targets. All geometry is in points. */
#include <unistd.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <limits.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <sys/file.h>
#include <errno.h>
#include <fcntl.h>
#include <dlfcn.h>
#include <time.h>
#include <pwd.h>
#include <spawn.h>
#include <signal.h>
extern int proc_pidpath(int,void*,unsigned);
typedef void *Obj;
typedef struct {double x,y,w,h;} Box;
static Obj (*cls)(const char*),(*sel)(const char*),msg;
typedef long I;
#define FN(T,...) ((T(*)(Obj,Obj,##__VA_ARGS__))msg)
#define N(a,b) FN(Obj)(a,sel(b))
#define O(a,b,c) FN(Obj,Obj)(a,sel(b),c)
#define SET(a,b,c) FN(void,Obj)(a,sel(b),c)
#define NUM(a,b,c) FN(void,I)(a,sel(b),c)
#define BOOL(a,b,c) FN(void,signed char)(a,sel(b),c)
#define REAL(a,b,c) FN(void,double)(a,sel(b),c)
static Obj str(const char *x){return FN(Obj,const char*)(cls("NSString"),sel("stringWithUTF8String:"),x);}
static Obj obj(const char *name){return N(cls(name),"alloc");}
static Obj view(const char *name,Box r){return FN(Obj,Box)(obj(name),sel("initWithFrame:"),r);}
static Obj color(double r,double g,double b,double a){return FN(Obj,double,double,double,double)(cls("NSColor"),sel("colorWithSRGBRed:green:blue:alpha:"),r,g,b,a);}
static Obj label(Obj parent,Box rect,const char *label,double point,double weight,Obj ink){
    Obj t=O(cls("NSTextField"),"labelWithString:",str(label));
    FN(void,Box)(t,sel("setFrame:"),rect);
    SET(t,"setTextColor:",ink);
    SET(t,"setFont:",FN(Obj,double,double)(cls("NSFont"),sel("systemFontOfSize:weight:"),point,weight));
    SET(parent,"addSubview:",t);return t;
}
static int verify(const char *app,char **env){
    pid_t pid=fork();
    if(!pid){
        char *const args[]={"/usr/bin/codesign","--verify","--strict","--deep","--all-architectures",(char*)app,NULL};
        execve(args[0],args,env);_exit(127);
    }
    if(pid<1)return 0;
    int result=0;
    while(waitpid(pid,&result,0)<0)if(errno!=EINTR)return 0;
    return WIFEXITED(result)&&!WEXITSTATUS(result);
}

typedef struct {double x,y;} Point;
static Obj window,app,target,gear,heading,detail,power,primary,scene,tracks[2],art[2];
static char *env[8],base[PATH_MAX],scratch[PATH_MAX],resources[PATH_MAX];
static int requested;
static int present(const char *relative){
    struct stat s;
    char f[PATH_MAX];
    return snprintf(f,sizeof f,"%s/%s",base,relative)<sizeof f&&!lstat(f,&s);
}
#define RELAY "Library/Application Support/Live AirPods/"
#define ADDON "Library/Application Support/Live AirPods Game Mode/"
#define AGENT "Library/LaunchAgents/local.live-airpods-"
#define GM "./Optional/Live AirPods Game Mode/"
enum Action { NONE,CHECK,ON,OFF,SETUP,UPDATE,HANDOFF,RECORD,FINISH,RECOVER,MIC,NOMIC,
              GAME,NOGAME,FILTER,NOFILTER,PERMISSION,REPORT,RESET,REMOVE,HELP,DRIVER,SETTINGS,COUNT };
enum Status { LOOKING,FRESH,READY,STOPPED,DIRECT,ERROR_STATE };
static enum Status state=LOOKING;
static const struct { char *script,*arg;const char *action,*explanation; } commands[COUNT]={
 [CHECK]={"./Switch.command","check"},
 [ON]={"./Switch.command","on"},[OFF]={"./Switch.command","off"},
 [SETUP]={"./Install.command",NULL,"Install","Install BlackHole 2ch separately first. Keep it out of the Mac’s default inputs and outputs. Stop playback.\n\nThis adds the Live AirPods output and starts a login monitor. Allow microphone access so the monitor can read BlackHole’s virtual input."},
 [UPDATE]={"./Update Monitor.command",NULL,"Update","Stop Live playback and let effects fade. The monitor will restart. Your previous version will be saved."},
 [HANDOFF]={"./Handoff.command"},
 [RECORD]={"./Recording.command","prepare","Prepare","Stop Live playback and your recorder. Select stereo AirPods in Mac Sound. Live will send audio directly to them at 48 kHz. Bluetooth delay can increase and the AirPods may stay connected.\n\nStart recording when the window says Recording mode. Stop both before choosing Finish recording."},
 [FINISH]={"./Recording.command","restore","Finish","Stop Live playback and the recorder first. This returns Live to normal monitoring."},
 [RECOVER]={"./Recording.command","recover","Recover","Stop playback and recording. Select the original AirPods. If the relay device contains only those AirPods, restore BlackHole 2ch even if the recording receipt is missing. If the device is gone, preserve the receipt for recovery."},
 [MIC]={"./Microphone.command","enable","Enable","When reconnecting AirPods during a Live session selects their idle microphone, switch the Mac’s default input to its built-in mic. This affects every app."},
 [NOMIC]={"./Microphone.command","disable"},
 [GAME]={GM "Enable.command",NULL,"Enable","Experimental on Apple silicon. Administrator approval changes two settings for all users. Windowed and background games can activate Game Mode until you remove it, even with monitoring off. Other apps may slow down.\n\nDuring Live playback the helper requests Game Mode to reduce delay. Apple may show banners."},
 [NOGAME]={GM "Undo.command",NULL,"Remove","Remove the optional filter and Game Mode helper and restore the saved Mac-wide preferences. Administrator approval may be required. Revoke the filter’s Accessibility permission separately."},
 [FILTER]={GM "Payload/Filter.zsh","enable","Enable","Live Banner Filter needs broad Accessibility access. It checks for Game Mode banners around this helper’s transitions while Live is in front. It can miss a banner or dismiss another matching one. Audio works without this permission."},
 [NOFILTER]={GM "Payload/Filter.zsh","remove","Remove","Stop and remove Live Banner Filter. Revoke its permission under Privacy & Security → Accessibility."},
 [PERMISSION]={GM "Payload/Filter.zsh","check"},
 [REPORT]={"./Status.command"},
 [RESET]={"./Manage.command","off","Reset","Stop monitoring and remove optional Game Mode automation. Restore any saved Mac-wide settings. You may need to approve this on the Mac. Your Live sets and BlackHole stay in place."},
 [REMOVE]={"./Uninstall.command",NULL,"Uninstall","Stop playback and choose a different output in every Live window. The monitor, optional helpers and relay device will be removed. BlackHole, saved backups and your Live sets will stay in place."}
};

static pid_t child;
static int job,pipeFD=-1;
static size_t used;
static char answer[8192];
static bool busy(void){return child>0;}
static bool dialog(const char *title,const char *body,const char *button){
    Obj alert=N(obj("NSAlert"),"init");
    SET(alert,"setMessageText:",str(title));
    Obj info=str(body);if(info)SET(alert,"setInformativeText:",info);
    O(alert,"addButtonWithTitle:",str(button?button:"OK"));
    if(button)O(alert,"addButtonWithTitle:",str("Cancel"));
    I result=FN(I)(alert,sel("runModal"));N(alert,"release");return result==1000;
}
static void choose(Obj self,Obj cmd,Obj sender){
    if(!busy()&&!requested)requested=(int)FN(I)(sender,sel("tag"));
}
static Obj menuItem(Obj parent,const char *name,int tag){
    Obj item=FN(Obj,Obj,Obj,Obj)(parent,sel("addItemWithTitle:action:keyEquivalent:"),
                              str(name),tag?sel("choose:"):NULL,str(""));
    if(tag){NUM(item,"setTag:",tag);SET(item,"setTarget:",target);}
    return item;
}
static Obj group(Obj parent,const char *name){
    Obj sub=N(O(obj("NSMenu"),"initWithTitle:",str(name)),"autorelease");
    SET(menuItem(parent,name,0),"setSubmenu:",sub);
    return sub;
}
static void divide(Obj menu){SET(menu,"addItem:",N(cls("NSMenuItem"),"separatorItem"));}
static bool olderMonitor(void){
    char file[PATH_MAX];
    if(snprintf(file,sizeof file,"%s/" RELAY "Live AirPods.app/Contents/Info.plist",base)>=sizeof file)return false;
    Obj info=O(cls("NSDictionary"),"dictionaryWithContentsOfFile:",str(file));
    Obj version=O(info,"objectForKey:",str("CFBundleShortVersionString"));
    return version&&FN(signed char,Obj)(version,sel("isKindOfClass:"),cls("NSString"))&&
        FN(signed char,Obj)(version,sel("hasPrefix:"),str("0.2."));
}
static void settings(void){
    Obj menu=N(O(obj("NSMenu"),"initWithTitle:",str("Settings")),"autorelease");
    bool gm=present(ADDON "original"),filter=present(ADDON "filter-receipt");
    if(state==READY||state==DIRECT||state==ERROR_STATE){
        if(state==READY){
            char pause[PATH_MAX];
            snprintf(pause,sizeof pause,"%slive-airpods-monitor.pause",scratch);
            menuItem(menu,access(pause,F_OK)?"Release for iPhone":"Resume on Mac",HANDOFF);
        }
        Obj rec=group(menu,"Recording");
        if(state==READY)menuItem(rec,"Prepare recording…",RECORD);
        if(state==DIRECT)menuItem(rec,"Finish recording…",FINISH);
        menuItem(rec,"Recover interrupted recording…",RECOVER);
    }
    if(state==READY||state==STOPPED){
        Obj autoMenu=group(menu,"Automation");
        bool mic=present(RELAY "prefer-internal-mic");
        NUM(menuItem(autoMenu,"Prefer Mac microphone",mic?NOMIC:MIC),"setState:",mic);
        if(state==READY){
            NUM(menuItem(autoMenu,"Game Mode…",gm?NOGAME:GAME),"setState:",gm);
            if(gm||filter)NUM(menuItem(autoMenu,"Filter Game Mode banners…",filter?NOFILTER:FILTER),"setState:",filter);
            if(filter)menuItem(autoMenu,"Check filter access",PERMISSION);
        }else if(gm||filter)menuItem(autoMenu,"Remove Game Mode…",NOGAME);
    }
    if(state!=DIRECT){
        Obj service=group(menu,"Maintenance");
        if(state==ERROR_STATE){
            menuItem(service,"Retry turning on",ON);
            menuItem(service,"Retry turning off",OFF);
        }
        if(state==READY&&olderMonitor())menuItem(service,"Update monitor…",UPDATE);
        if(state!=STOPPED)menuItem(service,"Set up audio output…",SETUP);
        if((gm||filter)&&(state==FRESH||state==ERROR_STATE))menuItem(service,"Restore Game Mode settings…",NOGAME);
        if(state!=FRESH){
            menuItem(service,"Turn off and reset automation…",RESET);
            divide(service);
            menuItem(service,"Uninstall Headphone Relay…",REMOVE);
        }
    }
    divide(menu);
    if(state==READY)menuItem(menu,"Audio status",REPORT);
    menuItem(menu,"Setup guide",HELP);
    if(state==FRESH||state==ERROR_STATE)menuItem(menu,"Get BlackHole 2ch ↗",DRIVER);
    FN(signed char,Obj,Point,Obj)(menu,sel("popUpMenuPositioningItem:atLocation:inView:"),NULL,(Point){0,-5},gear);
}
static const char *route(void){
    char path[PATH_MAX],line[640];struct stat st;
    if(snprintf(path,sizeof path,"%slive-airpods-monitor.state",scratch)>=sizeof path)return "Ready for Live";
    int fd=open(path,O_NOFOLLOW|O_NONBLOCK|O_RDONLY|O_CLOEXEC);
    if(fd<0)return "Waiting for the audio monitor";
    bool ok=!fstat(fd,&st)&&S_ISREG(st.st_mode)&&st.st_nlink==1&&st.st_uid==getuid()&&st.st_size>0&&
            st.st_size<sizeof line&&read(fd,line,st.st_size)==st.st_size;
    close(fd);
    if(!ok)return "Check the audio monitor";
    line[st.st_size]=0;
    int pid=0,offset=0;
    if(sscanf(line,"%9d %n",&pid,&offset)!=1||pid<=1||!offset||kill(pid,0))return "Waiting for the audio monitor";
    char *text=line+offset;
    bool warm=strstr(line," warm=1 ")!=NULL,recording=strstr(line," capture=1")!=NULL;
    text[strcspn(text,"\r\n")]=0;
    if(!strcmp(text,"playing"))return recording?"Check the recording source":warm?"Ready to resume in Live":"Live is routed to AirPods";
    if(!strcmp(text,"awaiting stereo AirPods"))return "Waiting for stereo AirPods";
    if(!strcmp(text,"awaiting Live"))return "Waiting for Ableton Live";
    if(!strcmp(text,"paused for handoff"))return "Paused for iPhone";
    if(!strcmp(text,"yielding to headset microphone"))return "AirPods microphone in use";
    if(!strcmp(text,"idle, AirPods released"))return "Ready for playback";
    if(!strcmp(text,"shared bus blocked"))return "Another app is using BlackHole";
    if(!strcmp(text,"check BlackHole"))return "Check BlackHole 2ch";
    if(!strcmp(text,"virtual input unavailable"))return "Check microphone access";
    return "Reconnecting audio";
}
static void paint(void){
    bool on=state==READY,toggle=on||state==STOPPED,wait=busy();
    const char *name=on?"Monitoring on":state==STOPPED?"Monitoring off":state==DIRECT?"Recording mode":
        state==FRESH?"Set up monitoring":state==LOOKING?"Headphone Relay":"Check setup";
    const char *status=on?route():state==STOPPED?"Live AirPods is silent":state==DIRECT?"Live goes directly to your AirPods":
        state==FRESH?"Requires BlackHole 2ch":state==LOOKING?"Checking monitoring…":"Open Settings to review the installation";
    if(wait&&job!=CHECK)status=job==OFF?"Turning off…":job==ON?"Turning on…":job==SETUP?"Setting up audio…":"Updating…";
    SET(scene,"setImage:",art[on||state==DIRECT]);
    SET(heading,"setStringValue:",str(name));SET(detail,"setStringValue:",str(status));
    BOOL(power,"setHidden:",!toggle);BOOL(power,"setEnabled:",toggle&&!wait);
    NUM(power,"setState:",on);
    SET(power,"setImage:",tracks[on]);SET(power,"setAlternateImage:",tracks[on]);
    NUM(power,"setTag:",on?OFF:ON);
    const char *hint=on?"Turn monitoring off":"Turn monitoring on";
    SET(power,"setAccessibilityLabel:",str("Headphone Relay monitoring"));
    SET(power,"setAccessibilityHelp:",str(hint));SET(power,"setToolTip:",str(hint));
    BOOL(primary,"setHidden:",toggle||state==LOOKING);BOOL(primary,"setEnabled:",!wait);
    SET(primary,"setTitle:",str(state==FRESH?"Set Up…":state==DIRECT?"Finish recording…":"Check again"));
    NUM(primary,"setTag:",state==FRESH?SETUP:state==DIRECT?FINISH:CHECK);
    BOOL(gear,"setEnabled:",!wait);
}
// Spawn without a shell command string or caller-supplied environment. Drain
// output even after the bounded display buffer fills so a long task can finish.
static bool start(int op){
    if(busy()||op<=0||op>=COUNT||!commands[op].script)return false;
    int fds[2];
    if(pipe(fds))return false;
    posix_spawn_file_actions_t a;
    if(posix_spawn_file_actions_init(&a)){close(fds[0]);close(fds[1]);return false;}
    char *args[]={"/bin/zsh","-f",commands[op].script,commands[op].arg,NULL};
    pid_t pid=0;
    int failed=fds[0]<3||fds[1]<3||fcntl(fds[0],F_SETFL,O_NONBLOCK)<0||
       posix_spawn_file_actions_addclose(&a,fds[0])||posix_spawn_file_actions_adddup2(&a,fds[1],1)||
       posix_spawn_file_actions_adddup2(&a,fds[1],2)||posix_spawn_file_actions_addclose(&a,fds[1])||
       posix_spawn(&pid,args[0],&a,NULL,args,env);
    posix_spawn_file_actions_destroy(&a);close(fds[1]);
    if(failed||pid<=0){close(fds[0]);return false;}
    pipeFD=fds[0];child=pid;used=0;answer[0]=0;job=op;paint();return true;
}
static void refresh(void){
    if(present(RELAY "recording-mode"))state=DIRECT;
    else if(!present(RELAY "installed-by-live-airpods")&&!present(RELAY "Paused.plist")&&
            !present(AGENT "stereo.plist")&&!present(RELAY "Live AirPods.app"))state=FRESH;
    else if(start(CHECK))return;
    else state=ERROR_STATE;
    paint();
}
static void collect(void){
    char tmp[2048];ssize_t n;
    while((n=read(pipeFD,tmp,sizeof tmp))>0){
        size_t take=(size_t)n<sizeof(answer)-1-used?(size_t)n:sizeof(answer)-1-used;
        memcpy(answer+used,tmp,take);used+=take;answer[used]=0;
    }
}
static void pollTask(void){
    int result=0;
    collect();
    pid_t pid=waitpid(child,&result,WNOHANG);
    if(!pid||(pid<0&&errno==EINTR))return;
    collect();close(pipeFD);pipeFD=-1;child=0;
    int rc=pid>0&&WIFEXITED(result)?WEXITSTATUS(result):-1;
    int op=job;job=NONE;
    while(used&&(answer[used-1]=='\n'||answer[used-1]=='\r'))answer[--used]=0;
    if(op==CHECK){
        state=rc==3?DIRECT:rc?ERROR_STATE:!strcmp(answer,"on")?READY:!strcmp(answer,"off")?STOPPED:ERROR_STATE;
        paint();return;
    }
    if(rc)dialog("Couldn’t finish the change",used?answer:"Check the setup guide and try again.",NULL);
    else if(op==REPORT||op==PERMISSION||op==RECOVER||op==HANDOFF||op==FILTER)
        dialog(op==REPORT?"Audio status":op==PERMISSION||op==FILTER?"Banner filter":"Headphone Relay",answer,NULL);
    else if(op==SETUP)dialog("Choose the output in Ableton Live","Open Live → Settings → Audio and choose Live AirPods (0 In, 2 Out). Use 48 kHz, 512 samples and Main 1/2. For playback only, choose No Device for input.\n\nSelect your AirPods in Mac Sound. You can close this window.",NULL);
    refresh();
}
static void dispatch(int op){
    if(op<=NONE||op>=COUNT||busy())return;
    if(op==SETTINGS){settings();return;}
    if(op==CHECK){refresh();return;}
    if(op==HELP||op==DRIVER){
        Obj url=op==HELP?O(cls("NSURL"),"fileURLWithPath:",O(str(resources),"stringByAppendingPathComponent:",str("Guide.txt"))):
                         O(cls("NSURL"),"URLWithString:",str("https://existential.audio/blackhole/"));
        FN(signed char,Obj)(N(cls("NSWorkspace"),"sharedWorkspace"),sel("openURL:"),url);return;
    }
    const char *title=op==SETUP?"Set up Headphone Relay?":op==GAME?"Enable automatic Game Mode?":
        op==NOGAME?"Restore Game Mode settings?":op==FILTER?"Filter Game Mode banners?":
        op==NOFILTER?"Remove the banner filter?":op==UPDATE?"Update the monitor?":op==MIC?"Prefer the Mac microphone?":
        op==RECORD?"Prepare to record?":op==FINISH?"Finish recording?":op==RECOVER?"Recover the recording route?":
        op==RESET?"Reset automation?":"Uninstall Headphone Relay?";
    if(commands[op].action&&!dialog(title,commands[op].explanation,commands[op].action))return;
    if(!start(op))dialog("Couldn’t start the change","Reopen Headphone Relay and try again.",NULL);
}

static Obj imageFile(const char *name){
    char file[PATH_MAX];
    if(snprintf(file,sizeof file,"%s/Artwork/%s.png",resources,name)>=sizeof file)return NULL;
    return O(obj("NSImage"),"initWithContentsOfFile:",str(file));
}
static Obj button(Box box,int tag){
    Obj b=view("NSButton",box);
    SET(b,"setTarget:",target);SET(b,"setAction:",sel("choose:"));SET(b,"setTitle:",str(""));
    NUM(b,"setTag:",tag);return b;
}
static void imageButton(Obj b){
    BOOL(b,"setBordered:",0);NUM(b,"setImagePosition:",1);NUM(b,"setImageScaling:",3);
}
static void mainMenu(void){
    Obj menu=N(obj("NSMenu"),"init"),sub=group(menu,"Headphone Relay");
    Obj item=menuItem(sub,"Settings…",SETTINGS);
    SET(item,"setKeyEquivalent:",str(","));
    divide(sub);
    for(int i=0;i<2;i++){
        item=menuItem(sub,i?"Quit Headphone Relay":"Close Window",0);
        SET(item,"setKeyEquivalent:",str(i?"q":"w"));
        SET(item,"setTarget:",window);SET(item,"setAction:",sel("performClose:"));
    }
    SET(app,"setMainMenu:",menu);
}
static int panel(void){
    if(!dlopen("/System/Library/Frameworks/AppKit.framework/AppKit",RTLD_NOW|RTLD_GLOBAL))return 3;
    cls=dlsym(RTLD_DEFAULT,"objc_getClass");sel=dlsym(RTLD_DEFAULT,"sel_registerName");
    msg=dlsym(RTLD_DEFAULT,"objc_msgSend");if(!cls||!sel||!msg)return 3;
    Obj pool=N(obj("NSAutoreleasePool"),"init");app=N(cls("NSApplication"),"sharedApplication");
    FN(signed char,I)(app,sel("setActivationPolicy:"),0);
    Obj (*newClass)(Obj,const char*,size_t)=dlsym(RTLD_DEFAULT,"objc_allocateClassPair");
    void (*reg)(Obj)=dlsym(RTLD_DEFAULT,"objc_registerClassPair");
    signed char (*method)(Obj,Obj,void*,const char*)=dlsym(RTLD_DEFAULT,"class_addMethod");
    if(!newClass||!reg||!method)return 3;
    Obj handler=newClass(cls("NSObject"),"HRPanelAction",0);
    if(!handler||!method(handler,sel("choose:"),(void*)choose,"v@:@"))return 3;
    reg(handler);target=N(handler,"new");
    art[0]=imageFile("Rest");art[1]=imageFile("Active");
    tracks[0]=imageFile("Off");tracks[1]=imageFile("On");
    if(!art[0]||!art[1]||!tracks[0]||!tracks[1])return 3;
    Box f={0,0,356,324};
    window=FN(Obj,Box,I,I,signed char)(obj("NSWindow"),sel("initWithContentRect:styleMask:backing:defer:"),f,32775L,2L,0);
    BOOL(window,"setReleasedWhenClosed:",0);BOOL(window,"setMovableByWindowBackground:",1);
    SET(window,"setTitle:",str("Headphone Relay"));BOOL(window,"setTitlebarAppearsTransparent:",1);
    SET(window,"setBackgroundColor:",color(.055,.078,.073,1));
    Obj appearance=O(cls("NSAppearance"),"appearanceNamed:",str("NSAppearanceNameDarkAqua"));
    if(appearance)SET(window,"setAppearance:",appearance);
    Obj host=N(window,"contentView");
    scene=view("NSImageView",f);NUM(scene,"setImageScaling:",1);BOOL(scene,"setAccessibilityElement:",0);
    SET(host,"addSubview:",scene);
    heading=label(host,(Box){6,117,344,35},"",26,.32,color(.98,.995,1,1));
    detail=label(host,(Box){6,90,344,24},"",14,.01,color(.765,.822,.81,1));
    NUM(heading,"setAlignment:",1);NUM(detail,"setAlignment:",1);
    power=button((Box){141,28,74,46},NONE);
    NUM(power,"setButtonType:",3);imageButton(power);SET(host,"addSubview:",power);
    primary=button((Box){81,31,194,40},NONE);
    NUM(primary,"setBezelStyle:",1);NUM(primary,"setControlSize:",3);
    SET(host,"addSubview:",primary);
    gear=button((Box){0,0,29,25},SETTINGS);imageButton(gear);
    Obj pic=FN(Obj,Obj,Obj)(cls("NSImage"),sel("imageWithSystemSymbolName:accessibilityDescription:"),str("gearshape"),str("Settings"));
    SET(gear,"setImage:",pic);NUM(gear,"setImageScaling:",2);SET(gear,"setAccessibilityLabel:",str("Settings"));
    SET(gear,"setToolTip:",str("Settings"));SET(gear,"setContentTintColor:",color(.81,.88,.86,1));
    Obj holder=view("NSView",(Box){0,0,39,25});SET(holder,"addSubview:",gear);
    Obj accessory=N(obj("NSTitlebarAccessoryViewController"),"init");
    NUM(accessory,"setLayoutAttribute:",2);SET(accessory,"setView:",holder);
    SET(window,"addTitlebarAccessoryViewController:",accessory);
    mainMenu();N(app,"finishLaunching");N(window,"center");
    paint();refresh();
    SET(window,"makeKeyAndOrderFront:",NULL);BOOL(app,"activateIgnoringOtherApps:",1);
    Obj mode=str("kCFRunLoopDefaultMode");
    double next=0;
    while(FN(signed char)(window,sel("isVisible"))||FN(signed char)(window,sel("isMiniaturized"))||busy()){
        Obj turn=N(obj("NSAutoreleasePool"),"init");
        Obj event=FN(Obj,unsigned long,Obj,Obj,signed char)(app,sel("nextEventMatchingMask:untilDate:inMode:dequeue:"),~0UL,
           FN(Obj,double)(cls("NSDate"),sel("dateWithTimeIntervalSinceNow:"),busy()?.04:.38),mode,1);
        if(event)SET(app,"sendEvent:",event);
        if(requested){int action=requested;requested=NONE;dispatch(action);}
        if(busy())pollTask();
        double now=FN(double)(cls("NSDate"),sel("timeIntervalSinceReferenceDate"));
        if(!busy()&&now>next&&FN(signed char)(window,sel("isVisible"))){
            next=now+1;
            if(state==READY){
                if(present(RELAY "recording-mode")||present(RELAY "Paused.plist"))refresh();
                else SET(detail,"setStringValue:",str(route()));
            }else if((state==DIRECT&&!present(RELAY "recording-mode"))||(state==STOPPED&&!present(RELAY "Paused.plist")))refresh();
        }
        N(app,"updateWindows");N(turn,"drain");
    }
    N(pool,"drain");return 0;
}
int main(int argc,char **argv){
    bool check=argc==2&&!strcmp(argv[1],"--check");
    if((argc!=1&&!check)||getuid()==0||getuid()!=geteuid())return 2;
    char exe[4096],home[4096],user[1024],tmp[4096],path[4096],lock[PATH_MAX];
    struct passwd *me=getpwuid(getuid());
    if(!me||!me->pw_dir||!me->pw_name||!proc_pidpath(getpid(),exe,sizeof exe))return 3;
    const char *suffix="/Contents/MacOS/LiveAirPodsSetup";
    size_t n=strlen(exe),s=strlen(suffix);
    if(n<=s||strcmp(exe+n-s,suffix))return 4;
    exe[n-s]=0;
    if(snprintf(home,sizeof home,"HOME=%s",me->pw_dir)>=sizeof home||
       snprintf(user,sizeof user,"USER=%s",me->pw_name)>=sizeof user||
       strlcpy(base,me->pw_dir,sizeof base)>=sizeof base||
       snprintf(resources,sizeof resources,"%s/Contents/Resources/Kit",exe)>=sizeof resources||
       snprintf(path,sizeof path,"%s/Components",resources)>=sizeof path)return 5;
    strcpy(tmp,"TMPDIR=");
    size_t size=confstr(_CS_DARWIN_USER_TEMP_DIR,scratch,sizeof scratch);
    if(!size||size>sizeof scratch||strlcat(tmp,scratch,sizeof tmp)>=sizeof tmp)return 5;
    env[0]=home;env[1]=user;env[2]=tmp;env[3]="PATH=/usr/bin:/bin:/usr/sbin:/sbin";env[4]="LANG=en_US.UTF-8";
    if(!verify(exe,env)||chdir(path)){
        if(!check){
            char *err[]={"/usr/bin/osascript","-e","display alert \"Headphone Relay could not verify its files\" message \"Use a complete, original copy. Nothing was installed.\" as critical",NULL};
            execve(err[0],err,env);
        }
        return 6;
    }
    if(check){
        char *args[]={"/bin/zsh","-f","./Switch.command","check",NULL};
        execve(args[0],args,env);return 7;
    }
    if(snprintf(lock,sizeof lock,"%sheadphone-relay-panel.lock",scratch)>=sizeof lock)return 2;
    int fd=open(lock,O_CREAT|O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC,0600);
    struct stat info;
    if(fd<0||fstat(fd,&info)||!S_ISREG(info.st_mode)||info.st_uid!=getuid()||info.st_nlink!=1||
       flock(fd,LOCK_EX|LOCK_NB))return 4;
    int rc=panel();close(fd);return rc;
}
