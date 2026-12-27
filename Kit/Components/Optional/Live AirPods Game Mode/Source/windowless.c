/* Companion used only during a qualified Live AirPods session.
   It owns no audio I/O, never activates a window, and exits when its lease ends. */
#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <signal.h>
#include <stdbool.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <pthread.h>
#include <limits.h>
#include <dlfcn.h>
static pid_t manager;
static char token[PATH_MAX];
static int valid(void){
    struct stat f;
    if(manager<2||kill(manager,0)||lstat(token,&f)||!S_ISREG(f.st_mode)||
       f.st_uid!=getuid()||f.st_nlink!=1||(f.st_mode&077))return 0;
    double elapsed=difftime(time(NULL),f.st_mtimespec.tv_sec);
    return elapsed>=0 && elapsed<5;
}
static void *guard_loop(void *arg){
    while(valid())usleep(120000);
    _exit(0);
}
int main(int argc,char **argv){
    char root[PATH_MAX];
    if(argc!=4||strcmp(argv[1],"--during-live")||!confstr(_CS_DARWIN_USER_TEMP_DIR,root,sizeof root))return 2;
    manager=(pid_t)strtol(argv[2],NULL,10);
    if(strlen(argv[3])!=6||strspn(argv[3],"0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ")!=6)return 2;
    int n=snprintf(token,sizeof token,"%shr-universal-gm.%s",root,argv[3]);
    if(n<=0||n>=(int)sizeof token||!valid())return 2;
    pthread_t guard;
    if(pthread_create(&guard,NULL,guard_loop,NULL))return 3;
    if(!dlopen("/System/Library/Frameworks/AppKit.framework/AppKit",RTLD_NOW|RTLD_GLOBAL))return 4;
    void *(*cls)(const char *)=dlsym(RTLD_DEFAULT,"objc_getClass");
    void *(*sel)(const char *)=dlsym(RTLD_DEFAULT,"sel_registerName");
    void *msg=dlsym(RTLD_DEFAULT,"objc_msgSend");
    void *(*push)(void)=dlsym(RTLD_DEFAULT,"objc_autoreleasePoolPush");
    if(!cls||!sel||!msg||!push||!valid())return 5;
    push();
    void *app=((void*(*)(void*,void*))msg)(cls("NSApplication"),sel("sharedApplication"));
    if(!app||!valid())return 6;
    ((void(*)(void*,void*))msg)(app,sel("run"));
    return 0;
}
