/* The normal monitor publishes a new snapshot at playback edges and every
   five seconds of output. A warm edge means it is still passing silence
   during a focused edit. It is not proof the transport has stopped. */
#pragma once
#include <stdbool.h>
#include <stdio.h>
#include <stdint.h>
#include <fcntl.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

typedef struct {
    int pid;
    unsigned src,sink,opening,seq;
    unsigned long long blocks;
    bool warm;
} OutputReport;
typedef struct {OutputReport last; double since,quiet; bool played;} Opportunity;

static bool auto_read(const char *file,char *data,size_t capacity,double *age){
    int fd=open(file,O_RDONLY|O_NONBLOCK|O_NOFOLLOW|O_CLOEXEC);
    if(fd<0)return false;
    struct stat s;
    struct timespec now;
    bool ok=!fstat(fd,&s)&&S_ISREG(s.st_mode)&&s.st_uid==getuid()&&s.st_nlink==1&&
        !(s.st_mode&077)&&s.st_size>0&&(size_t)s.st_size<capacity&&
        read(fd,data,capacity)==s.st_size&&!memchr(data,0,s.st_size)&&!clock_gettime(CLOCK_REALTIME,&now);
    close(fd);
    if(!ok)return false;
    data[s.st_size]=0;
    *age=difftime(now.tv_sec,s.st_mtimespec.tv_sec)+(now.tv_nsec-s.st_mtimespec.tv_nsec)*1e-9;
    return *age>=0&&*age<=6.5;
}
static bool auto_parse(const char *s,OutputReport *r){
    int at=0;
    unsigned keep=0,warm=0;
    *r=(OutputReport){0};
    if(sscanf(s,"%9d playing\nsource=%9u output=%9u keep=%9u %n",
          &r->pid,&r->src,&r->sink,&keep,&at)!=4||!at||r->pid<2||
          !r->src||!r->sink||r->src==r->sink||r->sink!=keep)return false;
    const char *blocks=strstr(s+at," outputBlocks="),*seq=strstr(s+at," sequence=");
    const char *flags=strstr(s+at," warm=");
    if(!blocks||!seq||!flags||sscanf(blocks," outputBlocks=%18llu",&r->blocks)!=1||
       sscanf(seq," sequence=%9u",&r->seq)!=1||!r->seq||
       sscanf(flags," warm=%1u openings=%9u",&warm,&r->opening)!=2||warm>1||!r->opening||
       !strstr(s," inputFrames=512 outputFrames=512 ")||!strstr(s," shared=1 ")||
       !strstr(s," capture=0\n")||!strstr(s," underruns=0 ")||!strstr(s," missingFrames=0 "))return false;
    r->warm=warm;
    return true;
}
static bool same_output(OutputReport a,OutputReport b){
    return a.pid==b.pid&&a.sink==b.sink&&a.src==b.src&&a.opening==b.opening;
}
/* Accept one normal five-second heartbeat, never a play / pause cycle.
   Both edges of a resumed then re-paused stream would advance seq twice. */
static bool continuing_silence(OutputReport first,OutputReport last){
    if(!first.warm||!last.warm||!same_output(first,last))return false;
    return (first.seq==last.seq&&last.blocks==first.blocks)||
        (last.seq==first.seq+1&&last.blocks>=first.blocks+400&&last.blocks<=first.blocks+600);
}
/* Require sustained playback, an advancing report and then an uninterrupted
   quiet interval. Never arm on app launch, AirPods selection, focus alone,
   a short export blip, a recording, or a stale warm report. */
static bool auto_step(Opportunity *o,OutputReport r,double now){
    OutputReport old=o->last;
    if(!same_output(old,r)||r.seq<old.seq||r.blocks<old.blocks||now<o->since||
       (r.seq==old.seq&&(r.warm!=old.warm||r.blocks!=old.blocks))){
        *o=(Opportunity){.since=now,.last=r};return false;
    }
    o->last=r;
    if(!r.warm){
        if(old.warm)*o=(Opportunity){.since=now,.last=r};
        else if(r.seq>old.seq&&r.blocks>old.blocks&&now-o->since>=3.0)o->played=true;
        return false;
    }
    if(!o->played)return false;
    if(!old.warm)o->quiet=now;
    if(!o->quiet||now-o->quiet<1.2)return false;
    *o=(Opportunity){0}; /* Exactly one attempt for this playback to pause edge. */
    return true;
}
