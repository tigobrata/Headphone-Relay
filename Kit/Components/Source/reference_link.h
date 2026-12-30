/* Separate empty per-user file. Two disjoint POSIX lock ranges convey
   session intent and the last confirmed rendering mode. No preference,
   device identifier or samples are written. A dead process loses its lock.
   This is a UI hint, never a permission, an install receipt, or a route. */
#pragma once
#include "reference.h"
#include <sys/stat.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <limits.h>
#define REF_SPAN (1LL<<60)
typedef struct {int fd;off_t slot;} RefLink;
#define REF_LINK_INIT { .fd=-1 }
static void ref_close(RefLink *l){
    if(l->fd>=0)close(l->fd);
    *l=(RefLink)REF_LINK_INIT;
}
static bool ref_file_ok(const struct stat *s){
    return S_ISREG(s->st_mode)&&s->st_uid==getuid()&&s->st_size==0&&s->st_nlink==1&&(s->st_mode&07777)==0600;
}
static bool ref_open(RefLink *l,const char *dir,bool create){
    char path[PATH_MAX];struct stat d,f,a;
    if(!dir||*dir!='/'||snprintf(path,sizeof path,"%s/headphone-relay-reference.lock",dir)>=(int)sizeof path||
        stat(dir,&d)||!S_ISDIR(d.st_mode)||d.st_uid!=getuid()||(d.st_mode&077))goto fail;
    if(l->fd<0){
        if(!lstat(path,&a)){if(!ref_file_ok(&a))return false;}
        else if(errno!=ENOENT||!create)return false;
        else l->fd=open(path,O_RDWR|O_CREAT|O_EXCL|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK,0600);
        if(l->fd<0)l->fd=open(path,O_RDWR|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
    }
    if(l->fd<3||fstat(l->fd,&f)||!ref_file_ok(&f)||lstat(path,&a)||!ref_file_ok(&a)||
       a.st_dev!=f.st_dev||a.st_ino!=f.st_ino)goto fail;
    return true;
fail:
    ref_close(l);return false;
}
static bool ref_publish(RefLink *l,bool ack,off_t token){
    if(l->fd<0||token<0||token>=REF_SPAN)return false;
    off_t base=ack?REF_SPAN:0;
    off_t pos=token?base+token:0;
    if(l->slot==pos)return true;
    if(l->slot){
        struct flock old={.l_start=l->slot,.l_len=1,.l_type=F_UNLCK,.l_whence=SEEK_SET};
        if(fcntl(l->fd,F_SETLK,&old))goto fail;
        l->slot=0;
    }
    if(!pos)return true;
    struct flock k={.l_start=pos,.l_len=1,.l_type=F_WRLCK,.l_whence=SEEK_SET};
    if(fcntl(l->fd,F_SETLK,&k))goto fail;
    l->slot=pos;return true;
fail:
    ref_close(l);return false;
}
static off_t ref_read(RefLink *l,bool ack){
    off_t base=ack?REF_SPAN:0;
    struct flock k={.l_start=base,.l_len=REF_SPAN,.l_type=F_WRLCK,.l_whence=SEEK_SET};
    if(l->fd<3||fcntl(l->fd,F_GETLK,&k)||k.l_type!=F_WRLCK||k.l_pid<=1||
       k.l_len!=1||k.l_start<=base||k.l_start>=base+REF_SPAN)return 0;
    return k.l_start-base;
}
/* Nonsecret device discriminator. Match Core Audio UID, not mutable name
   or reusable numerical object ID. User confirms the model in Settings. */
static off_t ref_pair(uint32_t dev){
    char uid[512]={0};
    if(!dev||!strprop(dev,'uid ',uid,sizeof uid)||!*uid)return 0;
    uint64_t k=14695981039346656037ULL;
    for(const unsigned char *p=(unsigned char*)uid;*p;p++)k=(k^*p)*1099511628211ULL;
    return (off_t)((k&((1ULL<<58)-1))<<2);
}
static unsigned ref_match(off_t request,off_t pair){
    if(!pair||!request||(request&~(off_t)3)!=pair)return REF_OFF;
    return (unsigned)(request&3); /* 0 off, 1 reference, 2 original, 3 difference */
}
