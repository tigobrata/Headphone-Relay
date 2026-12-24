/* Holding an existing session while editing must not acquire an output or the
   user's headphones. Never cold-start on focus, route selection or silence. */
#pragma once
#include "route.h"
typedef struct {int owner;U sink;Q blurred;int released;} EditSession;
static void forget(EditSession *s){*s=(EditSession){0};}
static bool hold_decision(EditSession *s,int own,int outputIdle,U sink,int owner,
                          int liveFocused,int legitimate,Q now){
    if(!own||!outputIdle||!legitimate||!s->owner||owner!=s->owner||!sink||sink!=s->sink){
        forget(s);return false;
    }
    if(liveFocused){s->blurred=0;return true;}
    if(!s->blurred)s->blurred=now;
    if(now>=s->blurred&&now-s->blurred<1500000000ULL)return true;
    forget(s);return false;
}
static int idle_monitor(const char *file){
    int fd=open(file,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
    if(fd<0)return 0;
    struct stat s;
    char data[768]={0};
    bool safe=!fstat(fd,&s)&&S_ISREG(s.st_mode)&&s.st_uid==getuid()&&s.st_nlink==1&&
        s.st_size>0&&s.st_size<(off_t)sizeof(data)&&read(fd,data,sizeof(data)-1)==s.st_size;
    close(fd);
    if(!safe)return 0;
    int pid=0,parsed=0;unsigned src=0;
    if(sscanf(data,"%d idle, AirPods released\nsource=%u output=0 keep=0 inputBlocks=%n",&pid,&src,&parsed)!=2||
       !parsed||pid<2||!src||kill(pid,0))return 0;
    return pid;
}
/* Read only the active application PID. No screen recordings or Accessibility. */
static int front_pid(void){
    typedef void *Obj;
    static Obj (*sel)(const char*),(*cls)(const char*),(*pool)(void);
    static void (*drain)(Obj);
    static Obj msg,*defaultMode;
    static int (*pump)(Obj,double,unsigned char);
    static int ok=0;
    if(!ok){
        ok=-1;
        if(!dlopen("/System/Library/Frameworks/AppKit.framework/AppKit",RTLD_NOW|RTLD_GLOBAL))return 0;
#define LOAD_FOCUS(k,n) if(!(k=dlsym(RTLD_DEFAULT,n)))return 0
        LOAD_FOCUS(sel,"sel_registerName");LOAD_FOCUS(cls,"objc_getClass");
        LOAD_FOCUS(pool,"objc_autoreleasePoolPush");LOAD_FOCUS(drain,"objc_autoreleasePoolPop");
        LOAD_FOCUS(msg,"objc_msgSend");LOAD_FOCUS(defaultMode,"kCFRunLoopDefaultMode");
        LOAD_FOCUS(pump,"CFRunLoopRunInMode");
#undef LOAD_FOCUS
        ok=1;
    }
    if(ok<0)return 0;
    Obj p=pool();
    Obj space=((Obj(*)(Obj,Obj))msg)(cls("NSWorkspace"),sel("sharedWorkspace"));
    pump(*defaultMode,.002,0);
    Obj app=((Obj(*)(Obj,Obj))msg)(space,sel("frontmostApplication"));
    int pid=app?((int(*)(Obj,Obj))msg)(app,sel("processIdentifier")):0;
    drain(p);return pid;
}
static bool live_foreground(U bh,int pid){
    U ps[512],count=ids(SYSTEM,'prs#',GLOBAL,ps,512);
    for(U i=0;i<count&&pid>1;i++){
        U q=ps[i];char bundle[256];
        if(integer(q,'ppid')==(U)pid&&integer(q,'piro')&&targets(q,bh,OUTPUT)&&
           strprop(q,'pbid',bundle,sizeof bundle)&&!strcmp(bundle,"com.ableton.live"))return true;
    }
    return false;
}
static bool keep_edit(EditSession *s,int own,int paused,const char *file,Q now){
    int owner=own&&!paused?idle_monitor(file):0;
    if(!owner||owner!=s->owner){forget(s);return false;}
    U sink=destination(),bh=source_device(),bus=find_bus();
    bool legitimate=sink&&sink==s->sink&&bh&&private_bus(bus,bh)&&integer(bus,'gone')&&
        integer(bh,'gone')&&source_state(bh)==LIVE;
    return hold_decision(s,own,1,sink,owner,legitimate&&live_foreground(bh,front_pid()),legitimate,now);
}
