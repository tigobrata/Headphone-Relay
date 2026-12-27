/* Small native AppKit controls for the local utilities. */
#pragma once
#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
#include <limits.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <sys/file.h>
#include <spawn.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <pwd.h>
#include <dlfcn.h>
extern int proc_pidpath(int,void*,unsigned);
typedef void *Obj;
typedef struct {double x,y,w,h;} Box;
typedef long I;
static Obj (*cls)(const char*),(*sel)(const char*),msg;
#define FN(T,...) ((T(*)(Obj,Obj,##__VA_ARGS__))msg)
#define N(a,b) FN(Obj)(a,sel(b))
#define O(a,b,c) FN(Obj,Obj)(a,sel(b),c)
#define SET(a,b,c) FN(void,Obj)(a,sel(b),c)
#define NUM(a,b,c) FN(void,I)(a,sel(b),c)
#define BOOL(a,b,c) FN(void,signed char)(a,sel(b),c)
static Obj str(const char *x){return FN(Obj,const char*)(cls("NSString"),sel("stringWithUTF8String:"),x);}
static Obj obj(const char *name){return N(cls(name),"alloc");}
static Obj color(double r,double g,double b,double a){return FN(Obj,double,double,double,double)(cls("NSColor"),sel("colorWithSRGBRed:green:blue:alpha:"),r,g,b,a);}
static Obj label(Obj parent,Box rect,const char *label,double point,double weight,Obj ink){
    Obj t=O(cls("NSTextField"),"labelWithString:",str(label));
    FN(void,Box)(t,sel("setFrame:"),rect);SET(t,"setTextColor:",ink);
    SET(t,"setFont:",FN(Obj,double,double)(cls("NSFont"),sel("systemFontOfSize:weight:"),point,weight));
    SET(parent,"addSubview:",t);return t;
}
static Obj app,pool;
static bool native(void){
    if(!dlopen("/System/Library/Frameworks/AppKit.framework/AppKit",RTLD_NOW|RTLD_GLOBAL))return false;
    cls=dlsym(RTLD_DEFAULT,"objc_getClass");sel=dlsym(RTLD_DEFAULT,"sel_registerName");
    msg=dlsym(RTLD_DEFAULT,"objc_msgSend");if(!cls||!sel||!msg)return false;
    pool=N(obj("NSAutoreleasePool"),"init");app=N(cls("NSApplication"),"sharedApplication");
    FN(signed char,I)(app,sel("setActivationPolicy:"),0);
    return app!=NULL;
}
static void events(double wait){
    Obj p=N(obj("NSAutoreleasePool"),"init");
    Obj event=FN(Obj,unsigned long,Obj,Obj,signed char)(app,sel("nextEventMatchingMask:untilDate:inMode:dequeue:"),~0UL,
       FN(Obj,double)(cls("NSDate"),sel("dateWithTimeIntervalSinceNow:"),wait),str("kCFRunLoopDefaultMode"),1);
    if(event)SET(app,"sendEvent:",event);
    FN(void)(app,sel("updateWindows"));N(p,"drain");
}
static char *envp[6],homeenv[PATH_MAX+10],home[PATH_MAX],ownBundle[PATH_MAX];
static bool paths(const char *exe){
    struct passwd *me=getpwuid(getuid());
    if(getuid()==0||getuid()!=geteuid()||!me||!me->pw_dir||me->pw_dir[0]!='/'||
        strlcpy(home,me->pw_dir,sizeof home)>=sizeof home||strchr(home,'\n'))return false;
    snprintf(homeenv,sizeof homeenv,"HOME=%s",home);
    envp[0]="PATH=/usr/bin:/bin:/usr/sbin:/sbin";envp[1]=homeenv;envp[2]="LC_ALL=en_US.UTF-8";
    if(proc_pidpath(getpid(),ownBundle,sizeof ownBundle)<=0)return false;
    size_t n=strlen(ownBundle),m=strlen(exe);
    if(n<=m||strcmp(ownBundle+n-m,exe))return false;
    ownBundle[n-m]=0;return true;
}
static bool verify(char *bundle){
    char *args[]={"/usr/bin/codesign","--verify","--strict","--deep","--all-architectures",bundle,NULL};
    pid_t pid;int status=0;
    if(posix_spawn(&pid,args[0],NULL,NULL,args,envp))return false;
    while(waitpid(pid,&status,0)<0)if(errno!=EINTR)return false;
    return WIFEXITED(status)&&WEXITSTATUS(status)==0;
}
