/* Explicit request only. No audio IO, volume, device changes or pairing.
   The existing observer owns the one Game Mode session. A checkmark in
   the panel is represented by a one-byte POSIX lock, never file contents.
   The OS drops the lock on exit, including a panel crash. */
#pragma once
#include <sys/event.h>
static int manualFD=-1;
static bool manualCreated;
static char manualName[PATH_MAX];
static bool manual_file(void){
    struct stat s,p;
    return manualFD>=0&&!fstat(manualFD,&s)&&S_ISREG(s.st_mode)&&s.st_uid==getuid()&&
        s.st_nlink==1&&(s.st_mode&07777)==0600&&s.st_size==0&&
        !lstat(manualName,&p)&&s.st_dev==p.st_dev&&s.st_ino==p.st_ino;
}
static void manual_open(int queue){
    if(queue<0||!path(manualName,"live-audio-gm.manual"))return;
    int flags=O_RDWR|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK;
    manualFD=open(manualName,O_CREAT|O_EXCL|flags,0600);
    manualCreated=manualFD>=0;
    if(manualFD<0&&errno==EEXIST)manualFD=open(manualName,flags);
    if(manualFD<0)return;
    /* A one-off timestamp change from the panel wakes the sleeping watcher.
       No directory watch, audio wake stream or busy idle loop. */
    struct kevent ev;
    EV_SET(&ev,manualFD,EVFILT_VNODE,EV_ADD|EV_CLEAR,NOTE_ATTRIB|NOTE_DELETE|NOTE_RENAME,0,NULL);
    if(!manual_file()||kevent(queue,&ev,1,NULL,0,NULL)<0){
        close(manualFD);manualFD=-1;
    }
}
static void manual_close(void){
    if(manualFD<0)return;
    if(manualCreated&&manual_file())unlink(manualName);
    close(manualFD);manualFD=-1;
}
static bool manual_requested(void){
    struct flock want={.l_start=0,.l_len=1,.l_whence=SEEK_SET,.l_type=F_WRLCK};
    if(manualFD<0||fcntl(manualFD,F_GETLK,&want)<0||want.l_type!=F_WRLCK||
       want.l_start||want.l_len!=1||want.l_pid<=1||!manual_file())return false;
    /* Same-user intent only. Never read a PID or executable from disk.
       The panel has no extra authority over its own user's login agents. */
    char exe[PATH_MAX]={0};
    const char suffix[]="/Headphone Relay.app/Contents/MacOS/LiveAirPodsSetup";
    if(proc_pidpath(want.l_pid,exe,sizeof exe)<=0)return false;
    size_t n=strnlen(exe,sizeof exe);
    return n<sizeof exe&&n>=sizeof suffix&&
        !strcmp(exe+n-(sizeof suffix-1),suffix);
}
/* AirPods can be the system default or a separate physical endpoint
   chosen in an app such as a DAW. Do not ever select the device.
   A non-default endpoint must have an active output client. */
static U manual_target(void){
    U selected=destination();
    if(selected)return selected;
    U ps[512],count=ids(SYSTEM,'prs#',GLOBAL,ps,512),found=0;
    for(U i=0;i<count;i++){
        if(!integer(ps[i],'piro'))continue;
        U devices[128],n=ids(ps[i],'pdv#',OUTPUT,devices,128);
        for(U j=0;j<n;j++){
            U d=devices[j];
            if(d==found||!eligible(d)||!integer(d,'gone'))continue;
            if(found)return 0;
            found=d;
        }
    }
    return found;
}
