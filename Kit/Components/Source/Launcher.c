/* The panel and menu bar share one action dispatcher and one verified state.
   Closing the panel leaves the menu bar and Dock controls available.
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
#include "latency_session.h"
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
static Obj statusItem,barButton,barMenu,icons[4];
static Obj popover,miniTitle,miniState,miniPower,miniOpen;
static bool auditionOnly;
static bool background,quitting,reopen,wasVisible,switching;
static int after_lower;
static int present(const char *relative){
    struct stat s;
    char f[PATH_MAX];
    return snprintf(f,sizeof f,"%s/%s",base,relative)<sizeof f&&!lstat(f,&s);
}
#define RELAY "Library/Application Support/Live AirPods/"
#define ADDON "Library/Application Support/Live AirPods Game Mode/"
#define AGENT "Library/LaunchAgents/local.live-airpods-"
#define GM "./Optional/Live AirPods Game Mode/"
enum Action { NONE,CHECK,ON,OFF,SETUP,HANDOFF,FINISH,RECOVER,MIC,NOMIC,
              FILTER,NOFILTER,PERMISSION,REPORT,RESET,REMOVE,HELP,DRIVER,SETTINGS,AUTOMATIC,LIVE_ONLY,ALL_APPS,NATIVE,ADD_LIVE,ADD_ONLY,RESET_NATIVE,EQ_OFF,EQ_ON,EQ_COMPARE,EQ_DIFFERENCE,COUNT };
enum Status { LOOKING,FRESH,INCOMPLETE,READY,STOPPED,DIRECT,ERROR_STATE };
static enum Status state=LOOKING;
#include "automatic_ui.h" /* supplies automatic_due() and automatic_reset() */
#include "manual_ui.h" /* Force Game Mode request lock; independent of the lower route */
static bool lower_watch;
static void lower_reset(void){lower_watch=false;automatic_reset();}
/* Read-only menu text. Never consults the policy. */
static const char *lower_label(void){
    if(latency_ready())return "Lower latency";
    if(latency_restoring())return "Restoring standard audio…";
    if(latency_running()&&*latency_last)return "Lower latency · Connecting…";
    return "Standard audio";
}
static const struct { char *script,*arg;const char *action,*explanation; } commands[COUNT]={
 [CHECK]={"./Switch.command","status"},
 [AUTOMATIC]={"./Switch.command","automatic"},
 [LIVE_ONLY]={"./Switch.command","ableton"},
 [ALL_APPS]={"./Switch.command","universal"},
 [NATIVE]={"./Switch.command","native","Turn On","Choose AirPods in Mac Sound. Relay starts at login and requests Game Mode across apps, even during pauses. Background work can slow down.\n\nOne approval lets games use Game Mode without focus or full screen for everyone on this Mac. Those settings remain when Relay is off. Reset Setup restores them."},
 [ADD_LIVE]={"./Switch.command","add","Add Ableton","Pause playback and recording. This adds the Live AirPods output for silent handoff and supported recordings. It uses BlackHole 2ch and needs microphone permission for that virtual input. This selects Automatic mode for all apps."},
 [ADD_ONLY]={"./Switch.command","live-only","Set Up Ableton","Pause playback and recording. This adds the Live AirPods output and switches Game Mode to follow Live playback. It uses BlackHole 2ch and needs microphone permission for that virtual input."},
 [RESET_NATIVE]={"./Uninstall.command",NULL,"Reset","Remove the login helpers and restore the saved Game Mode settings. macOS may ask for approval. Headphone Relay will stay in Applications."},
 [ON]={"./Switch.command","on"},[OFF]={"./Switch.command","off"},
 [SETUP]={"./Install.command",NULL,"Set Up","Pause playback and recording. Keep BlackHole 2ch installed for the Live AirPods output.\n\nThe menu bar switch and audio services start at login. Allow microphone access for the BlackHole virtual input. During supported screen recordings, Live can switch directly to AirPods.\n\nApprove Game Mode once. This lets games run in Game Mode in the background or outside full screen for everyone on this Mac, even with Relay off. It can slow other apps. Reset Setup restores both settings."},
 [HANDOFF]={"./Handoff.command"},
 [FINISH]={"./Recording.command","restore","Restore","Stop Live playback and any recording first. This returns Live to normal monitoring."},
 [RECOVER]={"./Recording.command","recover","Recover","Stop playback and recording. Select the original AirPods. If the relay device contains only those AirPods, restore BlackHole 2ch even if the recording receipt is missing. If the device is gone, preserve the receipt for recovery."},
 [MIC]={"./Microphone.command","enable","Enable","When reconnecting AirPods during a Live session selects their idle microphone, switch the Mac’s default input to its built-in mic. This affects every app."},
 [NOMIC]={"./Microphone.command","disable"},
 [FILTER]={GM "Payload/Filter.zsh","repair","Enable","This installs or updates the optional helper. While Relay is on, Live Banner Filter checks Notification Center for Game Mode alerts in all apps, including games, and tries to close them. Banners may flash or stay visible. This requires broad Accessibility access. Audio works without it."},
 [NOFILTER]={GM "Payload/Filter.zsh","remove","Remove","Stop and remove Live Banner Filter. Revoke its permission under Privacy & Security → Accessibility."},
 [PERMISSION]={GM "Payload/Filter.zsh","check"},
 [REPORT]={"./Status.command"},
 [RESET]={"./Manage.command","off","Reset","Stop Headphone Relay and remove its login helpers. Restore any saved Mac-wide settings. You may need to approve this on the Mac. Your Live sets and BlackHole stay in place."},
 [REMOVE]={"./Uninstall.command",NULL,"Uninstall","If you use Live AirPods, first choose another output in Ableton. Remove Relay’s setup and restore its saved Game Mode settings. Your projects and drivers stay in place. Move the app to the Trash afterwards."}
};

static pid_t child;
static int job,pipeFD=-1;
static size_t used;
static char answer[8192];
static bool busy(void){return child>0;}
#include "choices.h"
static I prompt(const char *title,const char *body,const char *button,const char *alternate){
    Obj alert=N(obj("NSAlert"),"init");
    if(window&&FN(signed char)(window,sel("isVisible"))){
        BOOL(app,"activateIgnoringOtherApps:",1);
        SET(window,"makeKeyAndOrderFront:",NULL);
    }
    SET(alert,"setMessageText:",str(title));
    Obj info=str(body);if(info)SET(alert,"setInformativeText:",info);
    O(alert,"addButtonWithTitle:",str(button?button:"OK"));
    if(alternate)O(alert,"addButtonWithTitle:",str(alternate));
    I result=FN(I)(alert,sel("runModal"));N(alert,"release");return result;
}
static bool dialog(const char *title,const char *body,const char *button){
    return prompt(title,body,button,button?"Cancel":NULL)==1000;
}
static void choose(Obj self,Obj cmd,Obj sender){
    int action=(int)FN(I)(sender,sel("tag"));
    bool panelAction=action==SETTINGS||(action>=EQ_OFF&&action<=EQ_DIFFERENCE);
    if(!quitting&&!requested&&(!busy()||(job==CHECK&&panelAction)))requested=action;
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
#include "reference_ui.h"
static bool allow_short_with_reference(void){return !ref_held()&&automatic_allowed();}
/* Disabled status row with no action. The checkmark appears only while active. */
static Obj lowerRow(Obj menu){
    Obj item=menuItem(menu,ref_held()?ref_route_note():latency_ready()?"Lower latency active":lower_label(),0);
    BOOL(item,"setEnabled:",0);
    NUM(item,"setState:",latency_ready());
    return item;
}
/* One selection in both menus. The checkmark follows the verified saved mode.
   A separate read-only line reports the actual route, including fallback. */
static void choiceRows(Obj menu){
    Obj modes=group(menu,"Operating Mode");
    static const struct {int op;const char *title,*help;} choices[]={
        {AUTOMATIC,"Automatic","All apps. When Live AirPods is set up, use the shorter route when safe."},
        {LIVE_ONLY,"Ableton Only","Follow Live playback and editing. Use standard audio."},
        {ALL_APPS,"Universal Only","All apps through normal AirPods. Pause the dedicated Live output."}
    };
    for(int i=0;i<3;i++){
        int op=choices[i].op;
        bool needsSetup=op==LIVE_ONLY&&!integrated;
        Obj item=menuItem(modes,needsSetup?"Ableton Only…":choices[i].title,needsSetup&&state==STOPPED?NONE:op);
        NUM(item,"setState:",op==operatingMode);
        SET(item,"setToolTip:",str(needsSetup?"Turn Relay on to set up the dedicated Live output.":choices[i].help));
    }
    divide(modes);
    const char *description=operatingMode==LIVE_ONLY?"Follows Live playback":
        operatingMode==ALL_APPS&&integrated?"Live AirPods is paused":
        ref_held()?"All apps · Standard Live audio":integrated?"All apps + automatic Live routing":"All apps on your AirPods";
    menuItem(modes,description,NONE);
    if(universal)menuItem(modes,"Game Mode can slow background work",NONE);
    if(state==READY&&live_route())lowerRow(modes);
}
static bool start(int op);
static void dispatch(int op);
static void choosePlayback(int op){
    if(!is_mode(op)||op==operatingMode||ref_waiting()||quitting||busy()||switching||after_lower||
       (state!=READY&&state!=STOPPED))return;
    if(op==LIVE_ONLY&&!integrated){
        if(state==READY)dispatch(ADD_ONLY);
        return;
    }
    if(op==AUTOMATIC&&ref_selection()&&
       !dialog("Keep Studio Reference on?","Automatic can use Game Mode across apps. Live will stay on standard audio until you choose Studio Reference → Off.","Keep Studio Reference"))return;
    if(integrated&&op==ALL_APPS){
        if(!dialog("Pause the Live AirPods output?","Live will be silent on that output until you switch back. For normal playback, choose your AirPods in Live. That route can fall back to speakers during handoff.","Use Universal Only"))return;
    }else if(latency_running()&&!dialog("Switch to standard audio?","Pause Live first. Changing routes can briefly interrupt playback.","Use Ableton Only"))return;
    lower_reset();
    if(latency_running()){after_lower=op;latency_stop();return;}
    if(op==LIVE_ONLY)manual_disable();
    if(!start(op))dialog("Couldn’t change mode","Reopen Headphone Relay and try again.",NULL);
}
/* Read installation identity from the signed app bundle, even with no
   audio setup. Opening About never dispatches a monitor command. */
static Obj infoValue(const char *key){
    Obj bundle=N(cls("NSBundle"),"mainBundle");
    Obj value=O(bundle,"objectForInfoDictionaryKey:",str(key));
    if(!value||!FN(signed char,Obj)(value,sel("isKindOfClass:"),cls("NSString"))||
       !FN(I)(value,sel("length")))return str("Unknown");
    return value;
}
static Obj versionLabel(void){
    Obj version=infoValue("CFBundleShortVersionString");
    Obj text=O(version,"stringByAppendingString:",str("  ·  "));
    Obj channel=O(text,"stringByAppendingString:",infoValue("HRReleaseChannel"));
    return O(O(channel,"stringByAppendingString:",str("  ·  ")),"stringByAppendingString:",infoValue("CFBundleVersion"));
}
static Obj aboutOptions(void){
    Obj opts=N(cls("NSMutableDictionary"),"dictionary");
    FN(void,Obj,Obj)(opts,sel("setObject:forKey:"),infoValue("CFBundleDisplayName"),str("ApplicationName"));
    FN(void,Obj,Obj)(opts,sel("setObject:forKey:"),versionLabel(),str("ApplicationVersion"));
    FN(void,Obj,Obj)(opts,sel("setObject:forKey:"),infoValue("CFBundleVersion"),str("Version"));
    return opts;
}
static void showAbout(Obj self,Obj cmd,Obj sender){
    if(quitting)return;
    if(popover)N(popover,"close");
    BOOL(app,"activateIgnoringOtherApps:",1);
    SET(app,"orderFrontStandardAboutPanelWithOptions:",aboutOptions());
}
static Obj aboutItem(Obj menu){
    Obj title=O(str("About "),"stringByAppendingString:",infoValue("CFBundleDisplayName"));
    Obj item=FN(Obj,Obj,Obj,Obj)(menu,sel("addItemWithTitle:action:keyEquivalent:"),title,sel("showAbout:"),str(""));
    SET(item,"setTarget:",target);
    return item;
}
static Obj versionButton(Obj host){
    Obj stamp=view("NSButton",(Box){auditionOnly?36:14,4,328,21});
    BOOL(stamp,"setBordered:",0);
    Obj title=versionLabel();
    Obj attributes=N(cls("NSMutableDictionary"),"dictionary");
    Obj font=FN(Obj,double,double)(cls("NSFont"),sel("systemFontOfSize:weight:"),11.,.1);
    FN(void,Obj,Obj)(attributes,sel("setObject:forKey:"),font,str("NSFont"));
    FN(void,Obj,Obj)(attributes,sel("setObject:forKey:"),color(.62,.72,.69,1),str("NSColor"));
    Obj styled=FN(Obj,Obj,Obj)(obj("NSAttributedString"),sel("initWithString:attributes:"),title,attributes);
    SET(stamp,"setAttributedTitle:",styled);N(styled,"release");
    SET(stamp,"setTarget:",target);SET(stamp,"setAction:",sel("showAbout:"));
    SET(stamp,"setToolTip:",str("Show version and build number"));
    SET(stamp,"setAccessibilityLabel:",O(str("About "),"stringByAppendingString:",infoValue("CFBundleDisplayName")));
    SET(stamp,"setAccessibilityHelp:",title);
    SET(host,"addSubview:",stamp);N(stamp,"release");
    return stamp;
}
/* An old receipt can survive a permission change. Do not mark the option
   active unless this bundle's exact helper is alive and holds its lock. */
static bool currentFilter(void){
    const char *part="Live Banner Filter.app/Contents/MacOS/BannerGuard";
    char exe[PATH_MAX],local[PATH_MAX],lock[PATH_MAX],pidText[32]={0},path[PATH_MAX]={0};
    if(snprintf(exe,sizeof exe,"%s/" ADDON "%s",base,part)>=(int)sizeof exe||
       snprintf(local,sizeof local,GM "Payload/%s",part)>=(int)sizeof local||
       snprintf(lock,sizeof lock,"%slive-airpods-banner.lock",scratch)>=(int)sizeof lock)return false;
    int fd=open(lock,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
    if(fd<0)return false;
    struct stat st;int pid=0;
    bool ok=!fstat(fd,&st)&&S_ISREG(st.st_mode)&&st.st_uid==getuid()&&st.st_nlink==1&&
        !(st.st_mode&077)&&st.st_size>0&&st.st_size<sizeof pidText&&read(fd,pidText,st.st_size)==st.st_size&&
        sscanf(pidText,"%9d",&pid)==1&&pid>1&&flock(fd,LOCK_SH|LOCK_NB)<0&&errno==EWOULDBLOCK&&
        proc_pidpath(pid,path,sizeof path)>0&&!strcmp(path,exe);
    close(fd);
    if(!ok)return false;
    int f=open(exe,O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK);
    int g=open(local,O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK);
    struct stat a,b;
    ok=f>=0&&g>=0&&!fstat(f,&a)&&!fstat(g,&b)&&S_ISREG(a.st_mode)&&S_ISREG(b.st_mode)&&
       a.st_uid==getuid()&&a.st_nlink==1&&a.st_size>0&&a.st_size==b.st_size&&b.st_size<=1024*1024;
    char x[8192],y[8192];
    for(off_t at=0;ok&&at<a.st_size;at+=sizeof x){
        ssize_t n=read(f,x,sizeof x);
        ok=n==(ssize_t)((a.st_size-at)<(off_t)sizeof x?(a.st_size-at):(off_t)sizeof x)&&
           read(g,y,sizeof y)==n&&!memcmp(x,y,n);
    }
    if(f>=0)close(f);
    if(g>=0)close(g);
    return ok;
}
static void bannerRows(Obj menu){
    bool exists=present(ADDON "filter-receipt"),ready=exists&&currentFilter();
    NUM(menuItem(menu,exists&&!ready?"Set Up Banner Filter…":"Hide Game Mode banners…",ready?NOFILTER:FILTER),"setState:",ready);
    if(exists&&!ready)menuItem(menu,"Remove Banner Filter…",NOFILTER);
}
static void settings(void){
    Obj menu=N(O(obj("NSMenu"),"initWithTitle:",str("Settings")),"autorelease");
    if(state==READY||state==STOPPED){
        choiceRows(menu);
        ref_menu(menu);
        if(state==READY){
            if(!integrated)menuItem(menu,"Set Up Ableton…",ADD_LIVE);
            divide(menu);
            bannerRows(menu);
            if(live_route())menuItem(menu,on_handoff()?"Resume on Mac":"Release for iPhone",HANDOFF);
        }
    }
    if(latency_running()){
        divide(menu);aboutItem(menu);
        FN(signed char,Obj,Point,Obj)(menu,sel("popUpMenuPositioningItem:atLocation:inView:"),NULL,(Point){0,-5},gear);
        return;
    }
    if(state==READY&&live_route()){
        Obj privacy=group(menu,"Preferences");
        bool mic=present(RELAY "prefer-internal-mic");
        NUM(menuItem(privacy,"Prefer Mac microphone…",mic?NOMIC:MIC),"setState:",mic);
        menuItem(menu,"Audio status",REPORT);
    }
    if(state!=FRESH&&state!=LOOKING){
        Obj service=group(menu,"Maintenance");
        if(state==ERROR_STATE||state==INCOMPLETE)menuItem(service,"Turn Off",OFF);
        if(state==DIRECT||state==ERROR_STATE||present(RELAY "auto-recording"))
            menuItem(service,"Recover interrupted recording…",RECOVER);
        if(state!=DIRECT){
            menuItem(service,"Reset Setup…",((state==READY||state==STOPPED)?integrated:live_files())?RESET:RESET_NATIVE);
            divide(service);
            menuItem(service,"Uninstall Headphone Relay…",REMOVE);
        }
        divide(menu);
    }
    aboutItem(menu);
    menuItem(menu,"Setup guide",HELP);
    if(live_files()&&(state==INCOMPLETE||state==ERROR_STATE))menuItem(menu,"Get BlackHole 2ch ↗",DRIVER);
    FN(signed char,Obj,Point,Obj)(menu,sel("popUpMenuPositioningItem:atLocation:inView:"),NULL,(Point){0,-5},gear);
}
static const char *playback_status(void){
    char path[PATH_MAX],line[512];struct stat st;
    const char *waiting="Waiting for Game Mode";
    if(snprintf(path,sizeof path,"%slive-audio-gm.state",scratch)>=sizeof path)return waiting;
    int fd=open(path,O_NOFOLLOW|O_NONBLOCK|O_RDONLY|O_CLOEXEC);
    if(fd<0)return waiting;
    bool ok=!fstat(fd,&st)&&S_ISREG(st.st_mode)&&st.st_nlink==1&&st.st_uid==getuid()&&
         st.st_size>0&&st.st_size<sizeof line&&read(fd,line,st.st_size)==st.st_size;
    close(fd);if(!ok)return waiting;
    line[st.st_size]=0;
    int pid=0,offset=0;long long stamp=0,now=time(NULL);
    if(sscanf(line,"%9d %12lld %n",&pid,&stamp,&offset)!=2||pid<2||!offset||
       stamp>now||stamp<now-22||kill(pid,0))return "Check the Game Mode helper";
    const char *m=line+offset;
    if(strstr(m,"Game Mode signal on.")||strstr(m,"Game Mode already active."))return "Standard · Game Mode on";
    if(strstr(m,"failed")||strstr(m,"stopped")||strstr(m,"unavailable")||strstr(m,"did not engage"))
        return "Playing · Game Mode unavailable";
    return waiting;
}
#include "capture.h"
/* UI only. The monitor deliberately keeps its broad capture flag for
   routing. Check for an external reader before warning about recording.
   Never change the audio graph or authorize a route from this hint. */
static bool panel_capture(U bh){
    U ps[512],count=ids(SYSTEM,'prs#',GLOBAL,ps,512);
    if(!bh||!count)return false;
    pid_t own=0;
    for(U i=0;i<count;i++){
        U p=ps[i];char name[128];
        if(integer(p,'piri')&&!integer(p,'piro')&&targets(p,bh,INPUT)&&
           strprop(p,'pbid',name,sizeof name)&&!strcmp(name,"local.live-airpods-stereo")){
            own=(pid_t)integer(p,'ppid');break;
        }
    }
    bool blocked=false;
    return scan_capture(bh,own,&blocked)&&blocked;
}
static bool external_reader(void){
    static bool ready;
    if(!ready)ready=load_audio();
    return ready&&panel_capture(source_device());
}
static const char *route(void){
    if(!live_route()){
        if(on_handoff())return "Paused for iPhone";
        if(!manual_enabled())return "Waiting for Game Mode helper";
        const char *status=manual_status();
        if(!strcmp(status,"Waiting for stereo AirPods"))return "Select AirPods in Mac Sound";
        if(!strcmp(status,"Game Mode signal on"))return "Game Mode on · All apps";
        return status;
    }
    if(ref_waiting())return ref_route_note();
    if(latency_running()&&(*latency_last||latency_restoring()))return latency_status();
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
    if(!strcmp(text,"recording direct"))return ref_selection()?"Recording · Reference bypassed":"Recording · One audio path";
    if(!strcmp(text,"connecting recording"))return "Connecting for recording…";
    if(!strcmp(text,"check recording route"))return "Check recording recovery";
    if(ref_selection()&&!strcmp(text,"playing")){
        if(ref_confirmed())return ref_selection()==REF_DIFFERENCE?"Difference · Original − Reference":ref_selection()==REF_PRO2?"Studio Reference · AirPods Pro 2":"Original · Comparison level";
        if(recording&&external_reader())return "Another app is reading audio";
        return "Reference pending · Check AirPods";
    }
    if(!strcmp(text,"playing"))return recording&&external_reader()?"Another app is reading audio":warm?"Ready to resume in Live":playback_status();
    if(!strcmp(text,"awaiting stereo AirPods"))return "Waiting for stereo AirPods";
    if(universal&&(!strcmp(text,"awaiting Live")||!strcmp(text,"idle, AirPods released")||
       !strcmp(text,"awaiting stereo AirPods")))return on_handoff()?"Paused for iPhone":
        manual_enabled()?manual_status():"Waiting for Game Mode helper";
    if(!strcmp(text,"awaiting Live"))return "Waiting for Ableton Live";
    if(!strcmp(text,"paused for handoff"))return "Paused for iPhone";
    if(!strcmp(text,"yielding to headset microphone"))return "AirPods microphone in use";
    if(!strcmp(text,"idle, AirPods released"))return "Ready for playback";
    if(!strcmp(text,"shared bus blocked"))return "Another app is using BlackHole";
    if(!strcmp(text,"check BlackHole"))return "Check BlackHole 2ch";
    if(!strcmp(text,"virtual input unavailable"))return "Check microphone access";
    return "Reconnecting audio";
}
static void drawBar(void){
    if(!barButton)return;
    bool changing=switching||(busy()&&job!=CHECK);
    int index=changing?3:state==READY?1:state==STOPPED?0:2;
    const char *names[]={"Headphone Relay is off. Show controls.","Headphone Relay is on. Show controls.",
                         "Open Headphone Relay","Updating Headphone Relay…"};
    SET(barButton,"setImage:",icons[index]);
    SET(barButton,"setTitle:",str(icons[index]?"":index==1?"On":index==0?"Off":"HR"));
    SET(barButton,"setAccessibilityLabel:",str(names[index]));
    SET(barButton,"setToolTip:",str(names[index]));
    BOOL(barButton,"setEnabled:",1);
}
static void paint(void){
    drawBar();
    bool on=state==READY,toggle=on||state==STOPPED,wait=busy();
    const char *name=on?"On":state==STOPPED?"Off":state==DIRECT?"Restore audio":
        state==FRESH?"Headphone Relay":state==INCOMPLETE?"Finish setup":state==LOOKING?"Headphone Relay":"Check setup";
    const char *status=on?route():state==STOPPED?(integrated?"Live AirPods is silent":"Ready when you are"):state==DIRECT?"Previous audio route found":
        state==FRESH?"Lower AirPods latency across apps":state==INCOMPLETE?"Set up Game Mode":state==LOOKING?"Checking setup…":"Open Settings to review the installation";
    if(wait&&job!=CHECK)status=job==OFF?"Turning off…":job==ON?"Turning on…":is_setup(job)?"Setting up…":"Updating…";
    SET(scene,"setImage:",art[on]);
    SET(heading,"setStringValue:",str(name));SET(detail,"setStringValue:",str(status));
    BOOL(power,"setHidden:",!toggle);BOOL(power,"setEnabled:",toggle&&!wait);
    NUM(power,"setState:",on);
    SET(power,"setImage:",tracks[on]);SET(power,"setAlternateImage:",tracks[on]);
    NUM(power,"setTag:",on?OFF:ON);
    const char *hint=on?"Turn Headphone Relay off":"Turn Headphone Relay on";
    SET(power,"setAccessibilityLabel:",str("Headphone Relay"));
    SET(power,"setAccessibilityHelp:",str(hint));SET(power,"setToolTip:",str(hint));
    BOOL(primary,"setHidden:",toggle||state==LOOKING);BOOL(primary,"setEnabled:",!wait);
    SET(primary,"setTitle:",str(state==FRESH?"Turn On…":state==INCOMPLETE?"Set Up…":state==DIRECT?"Restore…":"Check again"));
    NUM(primary,"setTag:",state==FRESH||state==INCOMPLETE?(live_files()?SETUP:NATIVE):state==DIRECT?FINISH:CHECK);
    ref_button(on,wait&&job!=CHECK);
    BOOL(gear,"setEnabled:",!wait||job==CHECK);
    if(miniPower){
        SET(miniTitle,"setToolTip:",str(status));
        SET(miniState,"setStringValue:",str(switching||state==LOOKING?"…":toggle?name:""));
        BOOL(miniState,"setHidden:",!toggle&&state!=LOOKING);
        BOOL(miniPower,"setHidden:",!toggle);
        BOOL(miniPower,"setEnabled:",toggle&&!wait);
        NUM(miniPower,"setState:",on);
        SET(miniPower,"setImage:",tracks[on]);
        SET(miniPower,"setAlternateImage:",tracks[on]);
        NUM(miniPower,"setTag:",on?OFF:ON);
        SET(miniPower,"setAccessibilityLabel:",str("Headphone Relay"));
        SET(miniPower,"setAccessibilityHelp:",str(hint));
        SET(miniPower,"setToolTip:",str(hint));
        BOOL(miniOpen,"setHidden:",toggle||state==LOOKING);
        BOOL(miniOpen,"setEnabled:",!wait);
    }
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
    if(op==ON||op==OFF)switching=true;
    pipeFD=fds[0];child=pid;used=0;answer[0]=0;job=op;paint();return true;
}
static void refresh(void){
    if(latency_running()){paint();return;}
    if(present(RELAY "recording-mode"))state=DIRECT;
    else if(!installed())state=FRESH;
    else if(start(CHECK))return;
    else state=ERROR_STATE;
    switching=false;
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
        switching=false;
        state=read_status(rc,answer);
        if(ref_waiting()){
            if(!ref_resume(state==READY&&live_route()?ref_pair(destination()):0)&&!quitting)
                dialog("Studio Reference stayed off","Check your selected AirPods and Live output before trying again.",NULL);
        }else if(state!=READY||!live_route())ref_end();
        paint();return;
    }
    if(op==REMOVE&&!rc){quitting=true;return;}
    if(is_setup(op)&&rc==5){
        if(dialog("Set up BlackHole 2ch first","Only the dedicated Ableton output needs this free driver. Keep it separate from Mac Sound input and output. After installing it, return to Headphone Relay and repeat the Ableton setup.","Open driver website"))dispatch(DRIVER);
    }else if(is_setup(op)&&rc&&strstr(answer,"Canceled or unavailable.")){
        dialog("Setup needs approval","Game Mode needs one approval. Turn on Headphone Relay when you’re ready.",NULL);
    }else if(rc)dialog("Couldn’t finish the change",used?answer:"Check the setup guide and try again.",NULL);
    else if(op==REPORT||op==PERMISSION||op==RECOVER||op==HANDOFF||op==FILTER)
        dialog(op==REPORT?"Audio status":op==PERMISSION||op==FILTER?"Banner filter":"Headphone Relay",answer,NULL);
    else if(op==NATIVE||op==SETUP){
        const char *next=op==NATIVE?"Choose your AirPods in Mac Sound. You can close this window. For silent iPhone handoff in Live, choose Settings → Set Up Ableton.":
            "Choose AirPods in Mac Sound. In Live, use Live AirPods at 48 kHz and 512 samples. You can close this window.";
        if(!currentFilter()){
            char body[650];
            snprintf(body,sizeof body,"%s\n\nYou can let Live Banner Filter dismiss Game Mode banners across all apps. Banners can flash. This requires broad Accessibility access.",next);
            if(prompt("Headphone Relay is on",body,"Done","Hide Banners…")==1001&&start(FILTER))return;
        }else dialog("Headphone Relay is on",next,NULL);
    }else if(op==ADD_LIVE||op==ADD_ONLY){
        dialog("Choose Live AirPods in Ableton","In Live → Settings → Audio, choose Live AirPods as output at 48 kHz and 512 samples. Keep your actual AirPods selected in Mac Sound.",NULL);
    }
    refresh();
}
static void dispatch(int op){
    if(op<=NONE||op>=COUNT||busy())return;
    if(op==SETTINGS){settings();return;}
    if(op==EQ_OFF||op==EQ_ON||op==EQ_COMPARE||op==EQ_DIFFERENCE){ref_choose(op);paint();return;}
    if(op==OFF||(op==HANDOFF&&ref_waiting()))ref_end();
    if(is_mode(op)){choosePlayback(op);paint();return;}
    if(op==OFF||op==HANDOFF){lower_reset();manual_disable();}
    /* The opt-in filter runs independently of the audio clients. */
    if(latency_running()&&op!=FILTER&&op!=NOFILTER&&op!=PERMISSION){
        if(op==OFF||op==HANDOFF){
            if(!after_lower||op==OFF)after_lower=op;
            latency_stop();paint();
        }
        return;
    }
    if(op==CHECK){refresh();return;}
    if(op==HELP||op==DRIVER){
        Obj url=op==HELP?O(cls("NSURL"),"fileURLWithPath:",O(str(resources),"stringByAppendingPathComponent:",str("Guide.txt"))):
                         O(cls("NSURL"),"URLWithString:",str("https://existential.audio/blackhole/"));
        FN(signed char,Obj)(N(cls("NSWorkspace"),"sharedWorkspace"),sel("openURL:"),url);return;
    }
    const char *title=op==NATIVE?"Turn on Headphone Relay?":
        op==ADD_LIVE?"Set up Ableton Live?":op==ADD_ONLY?"Use Ableton Only?":op==SETUP?"Set up Headphone Relay?":
        op==FILTER?"Filter Game Mode banners for all apps?":
        op==NOFILTER?"Remove the banner filter?":op==MIC?"Prefer the Mac microphone?":
        op==FINISH?"Restore audio?":op==RECOVER?"Recover the recording route?":
        (op==RESET||op==RESET_NATIVE)?"Reset setup?":"Uninstall Headphone Relay?";
    if(commands[op].action&&!dialog(title,commands[op].explanation,commands[op].action))return;
    if(op==RESET||op==RESET_NATIVE||op==REMOVE){ref_end();manual_disable();} /* only once confirmed */
    if(!start(op))dialog("Couldn’t start the change","Reopen Headphone Relay and try again.",NULL);
}

static void pollLatency(void){
    if(!latency_running())return;
    if(quitting)latency_stop();
    const char *before=latency_status();
    int result=latency_update();
    if(!result){
        if(before!=latency_status())paint();
        return;
    }
    int follow=after_lower;after_lower=0;
    lower_reset();
    if(quitting){ref_end();return;}
    if(ref_waiting()){
        bool confirmed=ref_returned(result);
        if(!confirmed&&result!=-2)
            dialog("Studio Reference stayed off","Standard audio could not be confirmed. Check the output before retrying.",NULL);
    }
    /* Preflight refusals and closed-route errors fall back quietly. Only a failed restore alerts. */
    if(result==-2)ref_end();
    if(result==-2)dialog("Check the audio output","Stop playback, then choose Restore in Headphone Relay.",NULL);
    if(result!=-2&&is_mode(follow)){
        if(follow==LIVE_ONLY)manual_disable();
        if(!start(follow))refresh();
    }else if(result!=-2&&(follow==OFF||follow==HANDOFF))dispatch(follow);
    else refresh();
}
/* Quietly start the bundled guard. Called only from the live panel loop.
   Never activates the app or alerts. */
static void beginLower(void){
    if(!allow_short_with_reference())return;
    char exe[PATH_MAX];
    if(snprintf(exe,sizeof exe,"%s/../../Helpers/RouteGuard",resources)>=sizeof exe||
       !latency_start(exe,env)){
        lower_reset();return;
    }
    after_lower=0;paint();
}

/* An AppKit pop-up runs a nested event loop. Consume its selection
   immediately after it returns, before a periodic check can overtake it.
   During a running status check retain the one pending choice. */
static void dispatch_pending(void){
    while(requested&&!quitting&&!busy()){
        int action=requested;requested=NONE;
        dispatch(action);
    }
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
static bool popoverShown(void){return popover&&FN(signed char)(popover,sel("isShown"));}
static void dismissPopover(void){if(popoverShown())FN(void)(popover,sel("close"));}
static void openPanel(Obj self,Obj cmd,Obj sender){dismissPopover();reopen=true;}
static signed char reopenPanel(Obj self,Obj cmd,Obj application,signed char visible){
    reopen=true;return 0;
}
static void quitPanel(Obj self,Obj cmd,Obj sender){quitting=true;}
static I terminatePanel(Obj self,Obj cmd,Obj application){
    manual_disable();
    if(busy()){quitting=true;return 0;}
    /* The independent guard restores on pipe EOF, including logout.
       Do not cancel a system restart or enter a nested termination loop. */
    if(latency_running()){quitting=true;latency_stop();}
    return 1;
}
// Opening the status item is always read-only. An explicit button press
// shares the same dispatcher, busy state and verified status as the window.
static void makePopover(void){
    popover=N(obj("NSPopover"),"init");
    NUM(popover,"setBehavior:",1); // NSPopoverBehaviorTransient
    Obj vc=N(obj("NSViewController"),"init");
    Obj host=view("NSView",(Box){0,0,208,42});
    Obj dark=O(cls("NSAppearance"),"appearanceNamed:",str("NSAppearanceNameDarkAqua"));
    if(dark){SET(host,"setAppearance:",dark);SET(popover,"setAppearance:",dark);}
    miniTitle=label(host,(Box){12,11,117,20},"Headphone Relay",13,.23,color(.97,.99,.98,1));
    miniState=label(host,(Box){125,11,28,20},"",12,.08,color(.77,.83,.80,1));
    NUM(miniState,"setAlignment:",1);
    miniPower=button((Box){157,7,40,28},NONE);
    NUM(miniPower,"setButtonType:",3);imageButton(miniPower);
    SET(host,"addSubview:",miniPower);
    miniOpen=button((Box){129,7,69,28},NONE);
    NUM(miniOpen,"setBezelStyle:",1);
    SET(miniOpen,"setTitle:",str("Open…"));
    SET(miniOpen,"setAction:",sel("openPanel:"));
    SET(host,"addSubview:",miniOpen);
    SET(vc,"setView:",host);SET(popover,"setContentViewController:",vc);
    N(vc,"release");N(host,"release");
}
static void hitBar(Obj self,Obj cmd,Obj sender){
    Obj event=N(app,"currentEvent");
    if(FN(I)(event,sel("type"))==4||(FN(I)(event,sel("modifierFlags"))&(1L<<18))){
        dismissPopover();
        FN(signed char,Obj,Point,Obj)(barMenu,sel("popUpMenuPositioningItem:atLocation:inView:"),NULL,(Point){0,-5},barButton);
        return;
    }
    if(popoverShown()){dismissPopover();return;}
    if(!popover)makePopover();
    paint();
    FN(void,Box,Obj,I)(popover,sel("showRelativeToRect:ofView:preferredEdge:"),(Box){0},barButton,1);
}
// AppKit can clip a status item on a crowded display even when isVisible
// is true. Keep a second way to reach the same action from the running app.
static void dockSwitch(Obj self,Obj cmd,Obj sender){
    int shown=(int)FN(I)(sender,sel("tag"));
    if(busy()||quitting||requested)return;
    if((shown==OFF&&state==READY)||(shown==ON&&state==STOPPED))requested=shown;
}
static Obj dockMenu(Obj self,Obj cmd,Obj application){
    if(auditionOnly)return NULL;
    Obj menu=N(N(obj("NSMenu"),"init"),"autorelease");
    BOOL(menu,"setAutoenablesItems:",0);
    if(state==READY||state==STOPPED){
        Obj item=menuItem(menu,state==READY?"Turn Headphone Relay Off":"Turn Headphone Relay On",state==READY?OFF:ON);
        SET(item,"setAction:",sel("dockSwitch:"));
        BOOL(item,"setEnabled:",!switching&&!quitting&&!busy());
        if(!busy()&&!switching&&!quitting)choiceRows(menu);
        divide(menu);
    }
    Obj item=menuItem(menu,"Open Headphone Relay…",0);
    SET(item,"setTarget:",target);
    SET(item,"setAction:",sel("openPanel:"));
    return menu;
}
static void installBar(void){
    Obj bar=N(cls("NSStatusBar"),"systemStatusBar");
    statusItem=N(FN(Obj,double)(bar,sel("statusItemWithLength:"),-1.0),"retain");
    SET(statusItem,"setAutosaveName:",str("HeadphoneRelay"));
    barButton=N(statusItem,"button");
    if(!barButton)return;
    const char *symbols[]={"speaker.slash","headphones","headphones.badge.exclamationmark","ellipsis"};
    for(int i=0;i<4;i++){
        Obj icon=FN(Obj,Obj,Obj)(cls("NSImage"),sel("imageWithSystemSymbolName:accessibilityDescription:"),str(symbols[i]),str("Headphone Relay"));
        icons[i]=N(icon,"retain");
        BOOL(icon,"setTemplate:",1);
    }
    SET(barButton,"setTarget:",target);
    SET(barButton,"setAction:",sel("hitBar:"));
    FN(I,I)(barButton,sel("sendActionOn:"),(1L<<2)|(1L<<4));
    barMenu=N(obj("NSMenu"),"init");
    Obj item=menuItem(barMenu,"Open Headphone Relay…",0);
    SET(item,"setTarget:",target);SET(item,"setAction:",sel("openPanel:"));
    aboutItem(barMenu);
    divide(barMenu);
    item=menuItem(barMenu,"Quit Headphone Relay",0);
    SET(item,"setTarget:",target);SET(item,"setAction:",sel("quitPanel:"));
    drawBar();
}
static void mainMenu(void){
    Obj menu=N(obj("NSMenu"),"init"),sub=group(menu,"Headphone Relay");
    aboutItem(sub);divide(sub);
    Obj item=menuItem(sub,"Settings…",SETTINGS);
    SET(item,"setKeyEquivalent:",str(","));
    divide(sub);
    for(int i=0;i<2;i++){
        item=menuItem(sub,i?"Quit Headphone Relay":"Close Window",0);
        SET(item,"setKeyEquivalent:",str(i?"q":"w"));
        SET(item,"setTarget:",i?target:NULL);SET(item,"setAction:",sel(i?"quitPanel:":"performClose:"));
    }
    SET(app,"setMainMenu:",menu);
}
#include "audition.h"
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
    if(!method(handler,sel("showAbout:"),(void*)showAbout,"v@:@")||
       !method(handler,sel("hitBar:"),(void*)hitBar,"v@:@")||
       !method(handler,sel("applicationDockMenu:"),(void*)dockMenu,"@@:@")||
       !method(handler,sel("dockSwitch:"),(void*)dockSwitch,"v@:@")||
       !method(handler,sel("openPanel:"),(void*)openPanel,"v@:@")||
       !method(handler,sel("quitPanel:"),(void*)quitPanel,"v@:@")||
       !method(handler,sel("applicationShouldHandleReopen:hasVisibleWindows:"),(void*)reopenPanel,"c@:@c")||
       !method(handler,sel("applicationShouldTerminate:"),(void*)terminatePanel,"q@:@"))return 3;
    reg(handler);target=N(handler,"new");SET(app,"setDelegate:",target);
    if(auditionOnly){int result=audition();N(pool,"drain");return result;}
    art[0]=imageFile("Rest");art[1]=imageFile("Active");
    tracks[0]=imageFile("Off");tracks[1]=imageFile("On");
    if(!art[0]||!art[1]||!tracks[0]||!tracks[1])return 3;
    Box f={0,0,356,324};
    window=FN(Obj,Box,I,I,signed char)(obj("NSWindow"),sel("initWithContentRect:styleMask:backing:defer:"),f,32775L,2L,0);
    BOOL(window,"setReleasedWhenClosed:",0);BOOL(window,"setMovableByWindowBackground:",1);
    SET(window,"setTitle:",infoValue("CFBundleDisplayName"));BOOL(window,"setTitlebarAppearsTransparent:",1);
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
    refButton=button((Box){220,56,131,28},EQ_ON);
    NUM(refButton,"setBezelStyle:",1);NUM(refButton,"setControlSize:",1);
    SET(host,"addSubview:",refButton);
    differenceButton=button((Box){220,26,131,28},EQ_DIFFERENCE);
    NUM(differenceButton,"setBezelStyle:",1);NUM(differenceButton,"setControlSize:",1);
    SET(host,"addSubview:",differenceButton);
    versionButton(host);
    mainMenu();N(app,"finishLaunching");N(window,"center");
    if(background&&!installed())return 0;
    installBar();paint();refresh();
    reopen=!background;
    Obj mode=str("kCFRunLoopDefaultMode");
    double next=0,verifyAt=0;
    while(!quitting||busy()||latency_running()){
        if(reopen&&!quitting){
            reopen=false;dismissPopover();
            SET(window,"makeKeyAndOrderFront:",NULL);
            BOOL(app,"activateIgnoringOtherApps:",1);
            if(!busy())refresh();
        }
        Obj turn=N(obj("NSAutoreleasePool"),"init");
        Obj event=FN(Obj,unsigned long,Obj,Obj,signed char)(app,sel("nextEventMatchingMask:untilDate:inMode:dequeue:"),~0UL,
           FN(Obj,double)(cls("NSDate"),sel("dateWithTimeIntervalSinceNow:"),busy()||latency_running()?.055:automatic_wait(.38)),mode,1);
        if(event)SET(app,"sendEvent:",event);
        if(busy())pollTask();
        dispatch_pending();
        pollLatency();
        /* A CHECK keeps state READY until it finishes, so routine verification never drops it. */
        sync_universal(FN(double)(cls("NSDate"),sel("timeIntervalSinceReferenceDate")));
        if(ref_waiting()&&(quitting||state!=READY||!live_route()))ref_end();
        if(ref_selection()&&(quitting||state!=READY||!live_route()||!ref_open(&refPanel,scratch,false)))ref_end();
        if(allow_short_with_reference()){
            lower_watch=true;
            if(automatic_due())beginLower();
        }else if(lower_watch&&(quitting||state!=READY||!useShort))lower_reset();
        bool visible=FN(signed char)(window,sel("isVisible"))||FN(signed char)(window,sel("isMiniaturized"));
        if(!visible&&wasVisible&&state==FRESH)quitting=true;
        wasVisible=visible;
        visible=visible||popoverShown();
        double now=FN(double)(cls("NSDate"),sel("timeIntervalSinceReferenceDate"));
        if(!busy()&&!quitting&&!latency_running()&&now>next){
            if(!visible&&!installed()&&state!=FRESH)quitting=true;
            next=now+(visible?1:3);
            if(state==READY){
                if(!verifyAt)verifyAt=now+20;
                if((visible&&now>=verifyAt)||present(RELAY "recording-mode")||(live_route()&&present(RELAY "Paused.plist"))||present("Library/Application Support/Headphone Relay Switch/paused")){
                    verifyAt=now+20;refresh();
                }
                else if(visible){
                    ref_button(true,false);
                    Obj text=str(route());SET(detail,"setStringValue:",text);
                    if(miniTitle)SET(miniTitle,"setToolTip:",text);
                }
            }else if((state==DIRECT&&!present(RELAY "recording-mode"))||(state==STOPPED&&!present("Library/Application Support/Headphone Relay Switch/paused")))refresh();
        }
        N(app,"updateWindows");N(turn,"drain");
    }
    if(lower_watch)lower_reset(); /* quit decided later in the final turn */
    ref_end();manual_disable();
    N(pool,"drain");return 0;
}
int main(int argc,char **argv){
    background=argc==2&&!strcmp(argv[1],"--menu-bar");
    bool check=argc==2&&!strcmp(argv[1],"--check");
    if((argc!=1&&!check&&!background)||getuid()==0||getuid()!=geteuid())return 2;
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
        if(!check&&!background){
            char *err[]={"/usr/bin/osascript","-e","display alert \"Headphone Relay could not verify its files\" message \"Use a complete, original copy. Nothing was installed.\" as critical",NULL};
            execve(err[0],err,env);
        }
        return 6;
    }
    if(check){
        char *args[]={"/bin/zsh","-f","./Switch.command","check",NULL};
        execve(args[0],args,env);return 7;
    }
    char personal[PATH_MAX];
    if(snprintf(personal,sizeof personal,"%s/Applications/Headphone Relay.app",base)>=(int)sizeof personal)return 5;
    if(strcmp(exe,"/Applications/Headphone Relay.app")&&strcmp(exe,personal)){
        if(background)return 4;
        auditionOnly=true;
        return panel();
    }
    if(snprintf(lock,sizeof lock,"%sheadphone-relay-panel.lock",scratch)>=sizeof lock)return 2;
    int fd=open(lock,O_CREAT|O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC,0600);
    struct stat info;
    if(fd<0||fstat(fd,&info)||!S_ISREG(info.st_mode)||info.st_uid!=getuid()||info.st_nlink!=1||
       flock(fd,LOCK_EX|LOCK_NB))return 4;
    int rc=panel();close(fd);return rc;
}
