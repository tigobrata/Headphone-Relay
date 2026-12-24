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
