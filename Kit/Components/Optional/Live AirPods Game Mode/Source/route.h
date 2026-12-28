/* Read-only check. No audio taps, device changes or sound generation. */
#pragma once
#include "audio.h"
#include "bus.h"

typedef struct {
    int pid;
    unsigned src, sink;
    long seq;
    bool warm;
    /* Newer monitors only, after another client shared this output:
       waiting until it hears fresh exclusive sound, then that run's serial.
       recent: written within PROOF_AGE, so the serial is current. */
    bool waiting, recent;
    unsigned resume;
    /* Newest monitors only, while waiting: the serial of a run of separate
       fresh notes (see shared_wait). lasting: written within STRIKE_AGE. */
    unsigned strike;
    bool lasting;
} Stream;
#define PROOF_AGE 0.75
#define STRIKE_AGE 2.0
typedef struct {
    bool fresh, live, bus, headset, sameOutput, released, warm;
} Checks;

static bool eligible_session(Checks s){
    return s.fresh && s.live && s.bus && s.headset && s.sameOutput && !s.released && !s.warm;
}
static bool playing(const char *text, double age, Stream *x){
    char label[80]={0}; int used=0;
    *x=(Stream){0};
    if(age<0 || age>8 || sscanf(text,"%d %79[^\n]%n",&x->pid,label,&used)!=2 ||
       x->pid<=1 || strcmp(label,"playing") || text[used]!='\n')return false;
    if(sscanf(text+used+1,"source=%u output=%u",&x->src,&x->sink)!=2 ||
       !x->src || !x->sink || x->src==x->sink)return false;
    const char *seq=strstr(text+used," sequence=");
    const char *grace=strstr(text+used," warm=");
    if(grace){
        if(strncmp(grace," warm=0 ",8)&&strncmp(grace," warm=1 ",8))return false;
        x->warm=grace[6]=='1';
    }
    /* Optional. Exactly one decimal of at most nine digits, no leading zero,
       directly before shared=1. Anything else only blocks a new request. */
    const char *mark=strstr(text+used," exclusive=");
    if(mark){
        const char *v=mark+11;
        size_t n=strspn(v,"0123456789");
        unsigned value=0;
        bool ok=n&&n<=9&&(n==1||*v!='0')&&!strncmp(v+n," shared=1 ",10)&&!strstr(v+n," exclusive=");
        for(size_t i=0;ok&&i<n;i++)value=value*10+(unsigned)(v[i]-'0');
        x->resume=ok?value:0;
        x->waiting=!x->resume;
        x->recent=age<=PROOF_AGE;
    }
    /* Second optional mark, strike=, the same decimal form, only directly
       before a single exclusive=0 shared=1. An earlier reader sees only
       exclusive=0 and waits. Never a resume. In any other form it reads as
       0 and only blocks a new request. */
    const char *note=strstr(text+used," strike=");
    if(note){
        const char *v=note+8;
        size_t n=strspn(v,"0123456789");
        unsigned value=0;
        bool ok=mark&&n&&n<=9&&*v!='0'&&v+n==mark&&!strncmp(mark," exclusive=0 shared=1 ",22)&&
            !strstr(mark+1," exclusive=")&&!strstr(v," strike=");
        for(size_t i=0;ok&&i<n;i++)value=value*10+(unsigned)(v[i]-'0');
        x->strike=ok?value:0;
        x->resume=0;x->waiting=true;
        x->recent=age<=PROOF_AGE;
        x->lasting=ok&&age<=STRIKE_AGE;
    }
    return seq && sscanf(seq," sequence=%ld",&x->seq)==1 && x->seq>0;
}
static bool read_playing(const char *path,Stream *x){
    int fd=open(path,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
    if(fd<0)return false;
    struct stat s;
    char data[768]={0};
    bool safe=!fstat(fd,&s)&&S_ISREG(s.st_mode)&&s.st_uid==getuid()&&s.st_nlink==1&&
        s.st_size>0&&s.st_size<(off_t)sizeof(data)&&read(fd,data,sizeof(data)-1)==s.st_size;
    close(fd);
    if(!safe)return false;
    struct timespec now;clock_gettime(CLOCK_REALTIME,&now);
    double age=difftime(now.tv_sec,s.st_mtimespec.tv_sec)+(now.tv_nsec-s.st_mtimespec.tv_nsec)*1e-9;
    return playing(data,age,x);
}
static bool monitor_on(U sink,int pid){
    U ps[512],count=ids(SYSTEM,'prs#',GLOBAL,ps,512);
    for(U i=0;i<count;i++){
        U q=ps[i];char bundle[256];
        if(integer(q,'ppid')==(U)pid && integer(q,'piro') && targets(q,sink,OUTPUT)
          && strprop(q,'pbid',bundle,sizeof bundle)&&!strcmp(bundle,"local.live-airpods-stereo"))return true;
    }
    return false;
}
static Checks snapshot(const char *state,const char *pause,Stream *x){
    Checks result={0};
    result.released=access(pause,F_OK)==0;
    if(result.released||!(result.fresh=read_playing(state,x)))return result;
    result.warm=x->warm;
    /* IDs in the report belong to the monitor. Resolve device IDs anew in our process. */
    U pods=destination();
    result.headset=pods&&integer(pods,'gone');
    if(!result.headset)return result;
    result.sameOutput=monitor_on(pods,x->pid);
    if(!result.sameOutput)return result;
    U bh=source_device(),bus=find_bus();
    result.bus=private_bus(bus,bh)&&integer(bus,'gone')&&integer(bh,'gone');
    result.live=result.bus&&source_state(bh)==LIVE;
    return result;
}
typedef struct {int owner;long seq;Q updated;} Heartbeat;
static bool advancing(Heartbeat *beat,Stream x,Q now){
    if(beat->owner!=x.pid || beat->seq!=x.seq)*beat=(Heartbeat){x.pid,x.seq,now};
    return now>=beat->updated && now-beat->updated<8500000000ULL;
}
