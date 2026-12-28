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
#include <fcntl.h>
static pid_t manager;
static char token[PATH_MAX];
/* Only RouteGuard asks for readiness. Bind the fresh, zero-length lease
   to its original inode before AppKit starts. Normal watcher calls keep
   the existing protocol. The guard thread only reads these values. */
static struct stat initial;
static bool acknowledge;
static bool same_token(const struct stat *s){
    return S_ISREG(s->st_mode)&&s->st_uid==getuid()&&s->st_nlink==1&&
        (s->st_mode&07777)==0600&&s->st_size==0&&
        s->st_dev==initial.st_dev&&s->st_ino==initial.st_ino;
}
static int valid(void){
    struct stat f;
    if(manager<2||kill(manager,0)||lstat(token,&f)||!S_ISREG(f.st_mode)||
       f.st_uid!=getuid()||f.st_nlink!=1||(f.st_mode&077))return 0;
    if(acknowledge&&!same_token(&f))return 0;
    double elapsed=difftime(time(NULL),f.st_mtimespec.tv_sec);
    return elapsed>=0 && elapsed<5;
}
/* A read lock can extend beyond EOF. It disappears on exit, even if the
   helper crashes. Never write to the file named by the command line. */
static int signal_ready(void){
    if(!acknowledge||!valid())return -1;
    int fd=open(token,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
    if(fd<0)return -1;
    struct stat s;
    struct flock r={.l_start=0,.l_len=1,.l_whence=SEEK_SET,.l_type=F_RDLCK};
    if(fstat(fd,&s)||!same_token(&s)||!valid()||fcntl(fd,F_SETLK,&r)<0||!valid()){
        close(fd);return -1;
    }
    return fd;
}
static void *guard_loop(void *arg){
    while(valid())usleep(120000);
    _exit(0);
}
int main(int argc,char **argv){
    char root[PATH_MAX];
    acknowledge=argc==4&&!strcmp(argv[1],"--during-live-ready");
    if(argc!=4||(!acknowledge&&strcmp(argv[1],"--during-live"))||!confstr(_CS_DARWIN_USER_TEMP_DIR,root,sizeof root))return 2;
    manager=(pid_t)strtol(argv[2],NULL,10);
    if(strlen(argv[3])!=6||strspn(argv[3],"0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ")!=6)return 2;
    int n=snprintf(token,sizeof token,"%slive-audio-gm.%s",root,argv[3]);
    if(n<=0||n>=(int)sizeof token||(acknowledge&&lstat(token,&initial))||!valid())return 2;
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
    /* Keep this descriptor open for the remainder of this process. */
    if(acknowledge&&signal_ready()<0)return 7;
    ((void(*)(void*,void*))msg)(app,sel("run"));
    return 0;
}
