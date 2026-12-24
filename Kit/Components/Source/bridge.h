/* Direct virtual-reader -> hardware-callback exchange. No audio crosses
   the control socket. Only the two instances of this executable map the
   anonymous object. The parent never accepts a path or opens a listener. */
#pragma once
#include <sys/socket.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <mach-o/dyld.h>
#include <crt_externs.h>
#include <spawn.h>
#include <poll.h>
extern int proc_pidpath(int,void*,unsigned);
typedef struct {
    Ring buffer;
    _Atomic Q ticks,sound,onset;
    _Atomic U frames,sourceLate;
    _Atomic bool armed,invalid;
    Q lastInput;
} Shared;
static Shared inactive,*bridge=&inactive;
#define samples (bridge->buffer)
#define inputTicks (bridge->ticks)
#define lastSound (bridge->sound)
#define startFrame (bridge->onset)
#define inputSize (bridge->frames)
#define pending (bridge->armed)
_Static_assert(ATOMIC_INT_LOCK_FREE==2&&ATOMIC_BOOL_LOCK_FREE==2,"shared atomics required");
static void detach_bridge(void){
    if(bridge!=&inactive){
        Shared *old=bridge;
        bridge=&inactive;
        munmap(old,sizeof *old);
    }
}
static bool attach_bridge(int fd){
    if(bridge!=&inactive)return false;
    struct stat s;
    if(fstat(fd,&s)||s.st_uid!=getuid()||s.st_size<(off_t)sizeof(Shared)||(s.st_mode&077))return false;
    void *p=mmap(NULL,sizeof(Shared),PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
    if(p==MAP_FAILED)return false;
    bridge=p;
    return true;
}
static int new_bridge(void){
    char key[32];
    snprintf(key,sizeof key,"/hr-%08x%08x%08x",arc4random(),arc4random(),arc4random());
    int fd=shm_open(key,O_RDWR|O_CREAT|O_EXCL,0600);
    if(fd<0)return -1;
    if(shm_unlink(key)||ftruncate(fd,sizeof(Shared))||!attach_bridge(fd)){
        int e=errno;close(fd);errno=e;return -1;
    }
    memset(bridge,0,sizeof *bridge);
    ring_init(&samples);
    return fd;
}
static bool accept_bridge(void){
    /* Both input descriptors must come from this same running binary. */
    char ours[4096],parent[4096];
    int kind=0;socklen_t size=sizeof kind;
    struct sockaddr_storage addr;socklen_t len=sizeof addr;
    pid_t pid=getppid();uid_t uid;gid_t gid;
    if(pid<=1||!proc_pidpath(pid,parent,sizeof parent)||!proc_pidpath(getpid(),ours,sizeof ours)
       ||strcmp(ours,parent)||getppid()!=pid||getpeereid(3,&uid,&gid)||uid!=getuid()
       ||getsockopt(3,SOL_SOCKET,SO_TYPE,&kind,&size)||kind!=SOCK_STREAM
       ||getpeername(3,(struct sockaddr *)&addr,&len)||addr.ss_family!=AF_UNIX)return false;
    bool ok=attach_bridge(4);close(4);return ok;
}
static void no_pipe(int fd){int yes=1;(void)setsockopt(fd,SOL_SOCKET,SO_NOSIGPIPE,&yes,sizeof yes);}
/* Only a fixed control socket and unlinked memory descriptor survive exec. */
static pid_t spawn_reader(const char *mode,int *control){
    int fds[2],sock=-1,map=-1,fd=-1;
    char path[PATH_MAX];uint32_t len=sizeof path;
    if(_NSGetExecutablePath(path,&len)||socketpair(AF_UNIX,SOCK_STREAM,0,fds))return -1;
    no_pipe(fds[0]);no_pipe(fds[1]);
    pid_t pid=-1;
    posix_spawn_file_actions_t actions;
    posix_spawnattr_t attrs;
    if((fd=new_bridge())<0||(sock=fcntl(fds[1],F_DUPFD_CLOEXEC,5))<0||
       (map=fcntl(fd,F_DUPFD_CLOEXEC,5))<0||posix_spawn_file_actions_init(&actions))goto out;
    if(!posix_spawnattr_init(&attrs)){
        char *args[]={path,(char*)mode,NULL};
        if(!posix_spawnattr_setflags(&attrs,POSIX_SPAWN_CLOEXEC_DEFAULT)&&
           !posix_spawn_file_actions_adddup2(&actions,sock,3)&&
           !posix_spawn_file_actions_adddup2(&actions,map,4)){
            if(posix_spawn(&pid,path,&actions,&attrs,args,*_NSGetEnviron()))pid=-1;
        }
        posix_spawnattr_destroy(&attrs);
    }
    posix_spawn_file_actions_destroy(&actions);
out:
    if(sock>=0)close(sock);
    if(map>=0)close(map);
    if(fd>=0)close(fd);
    close(fds[1]);
    if(pid<=0){close(fds[0]);detach_bridge();return -1;}
    *control=fds[0];
    return pid;
}
