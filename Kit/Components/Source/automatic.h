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
#include "recovery.h"

typedef struct {
    int pid;
    unsigned src,sink,opening,seq;
    unsigned phrase; /* quiet edge only: tenths of a second of audio just heard */
    unsigned long long blocks;
    bool warm,priorBeat,bursts;
    unsigned recovered,missing,longest; /* exact startup counts, or all zero */
} OutputReport;
/* heard: tenths from the latest qualifying short phrase, heardAt: its quiet edge. */
typedef struct {OutputReport last; double since,quiet,heardAt; unsigned heard; bool played,bursts;} Opportunity;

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
/* One decimal of at most nine digits, no sign or leading zero, then end. */
static const char *report_number(const char *p,unsigned long long *v,char end){
    size_t n=p?strspn(p,"0123456789"):0;
    if(!n||n>9||(n>1&&*p=='0')||p[n]!=end)return NULL;
    *v=0;
    for(size_t i=0;i<n;i++)*v=*v*10+(unsigned)(p[i]-'0');
    return p+n+1;
}
static bool report_count(const char *s,const char *key,unsigned long long *v){
    const char *p=strstr(s,key);
    return p&&report_number(p+strlen(key),v,' ');
}
/* Only a newer monitor writes recovered=, once bounded startup misses are
   followed by qualified fresh evidence (recovery.h). It echoes the counts
   it judged. They must equal this report's cumulative counts, sit last
   before capture=0, follow priorBeat=0 with no phrase, and come with a
   512-frame output past the startup and fresh run. Anything else fails. */
static bool startup_recovered(const char *s,const char *mark,OutputReport *rpt){
    /* Match only an unambiguous status line. Do not mix the identity,
       progress or capture state of two reports. */
    static const char *const fields[]={" outputBlocks="," sequence="," underruns=",
        " missingFrames="," longestShort="," warm="," openings="," inputFrames=",
        " outputFrames="," shared="," priorBeat="," capture="," recovered="};
    if(!mark||strstr(s," phrase=")||strchr(s,'\r')||strchr(s,'\n')!=s+strlen(s)-1)return false;
    for(size_t i=0;i<sizeof fields/sizeof *fields;i++){
        const char *first=strstr(s,fields[i]);
        if(!first||strstr(first+1,fields[i]))return false;
    }
    unsigned long long reads,frames,longest,r,f,l;
    const char *p=mark?report_number(mark+11,&r,'/'):NULL;
    if(p)p=report_number(p,&f,'/');
    if(p)p=report_number(p,&l,' ');
    const char *before=strstr(s," priorBeat=0 recovered=");
    if(!(p&&!strcmp(p-1," capture=0\n")&&before&&before+12==mark&&
        report_count(s," underruns=",&reads)&&report_count(s," missingFrames=",&frames)&&
        report_count(s," longestShort=",&longest)&&reads==r&&frames==f&&longest==l&&
        startup_faults(reads,frames,longest)&&rpt->blocks>=RECOVERY_MIN_BLOCKS&&
        strstr(s," inputFrames=512 outputFrames=512 ")))return false;
    rpt->recovered=(unsigned)reads;rpt->missing=(unsigned)frames;rpt->longest=(unsigned)longest;
    return true;
}
/* This optional marker is valid only on a clean quiet edge. Parse the
   complete payload to reject duplicates, mixed evidence and extra lines. */
static bool burst_report(const char *body,const OutputReport *r){
    unsigned long long in,blocks,queued;
    unsigned seq,aligned,opening;
    int at=0;
    return r->warm&&sscanf(body,
        "inputBlocks=%18llu outputBlocks=%18llu underruns=0 inputFrames=512 outputFrames=512 "
        "queued=%18llu outputEstimateMs=%*20[0-9.] sequence=%9u realignments=%9u warm=1 "
        "openings=%9u missingFrames=0 longestShort=0 shared=1 sourceLate=0 sinkLate=0 "
        "priorBeat=0 bursts=1 capture=0%n",&in,&blocks,&queued,&seq,&aligned,&opening,&at)==6&&
        at>0&&!strcmp(body+at,"\n")&&!memchr(body,'\n',(size_t)at)&&
        in&&blocks==r->blocks&&blocks>=320&&seq==r->seq&&opening==r->opening;
}
static bool parse_report(const char *s,OutputReport *r,bool allowStart){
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
       !strstr(s," shared=1 ")||
       !strstr(s," capture=0\n"))return false;
    r->warm=warm;
    if(strstr(s," bursts")){
        r->bursts=burst_report(s+at,r);
        return r->bursts;
    }
    /* Any counted miss is ineligible, as before, unless the report carries
       matching startup evidence. Then never priorBeat, a phrase or the
       opening report. A clean report never carries that evidence. */
    const char *evidence=strstr(s+at," recovered=");
    if(evidence)return startup_recovered(s+at,evidence,r);
    if(!strstr(s," underruns=0 ")||!strstr(s," missingFrames=0 "))return false;
    r->priorBeat=warm&&strstr(s," priorBeat=1 ");
    /* Optional field from newer monitors. Absent, malformed, out of range or
       on a playing report it reads as 0, leaving the heartbeat path alone. */
    const char *phrase=strstr(s+at," phrase=");
    if(warm&&phrase){
        const char *v=phrase+8;
        size_t n=strspn(v,"0123456789");
        if(n==2&&!strcmp(v+n," capture=0\n")){
            unsigned value=(v[0]-'0')*10+(v[1]-'0');
            if(value>=14&&value<=50)r->phrase=value;
        }
    }
    if(strstr(s," inputFrames=512 outputFrames=512 "))return true;
    /* AudioDeviceStart can return before the first output callback. The
       panel can remember this opening, never count it as playback. Only
       a later 512-frame report can establish progress. The guard always
       requires a confirmed block size, including on the quiet edge. */
    return allowStart&&!warm&&!r->blocks&&strstr(s," inputFrames=512 outputFrames=0 ");
}
static bool auto_parse(const char *s,OutputReport *r){return parse_report(s,r,false);}
static bool auto_observe(const char *s,OutputReport *r){return parse_report(s,r,true);}
static bool same_output(OutputReport a,OutputReport b){
    return a.pid==b.pid&&a.sink==b.sink&&a.src==b.src&&a.opening==b.opening&&
        a.recovered==b.recovered&&a.missing==b.missing&&a.longest==b.longest;
}
/* Accept one normal five-second heartbeat, never a play / pause cycle.
   Both edges of a resumed then re-paused stream would advance seq twice. */
static bool continuing_silence(OutputReport first,OutputReport last){
    if(!first.warm||!last.warm||!same_output(first,last))return false;
    return (first.seq==last.seq&&last.blocks==first.blocks&&last.bursts==first.bursts)||
        (!last.bursts&&last.seq==first.seq+1&&last.blocks>=first.blocks+400&&last.blocks<=first.blocks+600);
}
/* Measured from the first observed warm edge, after the 2.3 s release
   delay. At most one verified five-second heartbeat can bridge an edit. */
#define PHRASE_GAP 8.5
/* One short audition phrase: a play report directly followed by its own
   quiet edge. The monitor attests 1.4 s or more of advancing audio. Never
   inferred from blocks or the 2.3 s quiet; blocks only confirm the output
   ran through that phrase and quiet without a heartbeat. Tenths, or 0. */
static unsigned short_phrase(OutputReport play,OutputReport quiet,double elapsed){
    return !play.warm&&quiet.warm&&quiet.seq==play.seq+1&&quiet.phrase>=14&&elapsed>=3.0&&elapsed<=6.5&&
        quiet.blocks>=play.blocks+320&&quiet.blocks<=play.blocks+600?quiet.phrase:0;
}
#define AUTO_CONFIRM_SECONDS 1.2
/* A wake schedules another observation only. The quiet test in auto_step
   still needs the entire continuous interval. Never spin on early wakes. */
static double auto_panel_wait(const Opportunity *o,double now,double idle){
    if(!o->played||!o->quiet||now<o->quiet)return idle;
    double left=AUTO_CONFIRM_SECONDS-(now-o->quiet);
    if(left>=idle)return idle;
    return left<.002?.002:left;
}
/* Require sustained playback, an advancing report and then an uninterrupted
   quiet interval. Never arm on app launch, AirPods selection, focus alone,
   a short export blip, a recording, or a stale warm report. Sustained means
   a playback heartbeat, or two contiguous short phrases on this opening
   with only a brief focused pause between them. */
static bool auto_step(Opportunity *o,OutputReport r,double now){
    OutputReport old=o->last;
    /* Only bridge a skipped report when the monitor identifies it as a
       regular playback heartbeat directly before this quiet edge. */
    bool beat=!old.warm&&r.warm&&r.priorBeat&&r.seq-old.seq==2&&
        r.blocks>=old.blocks+400&&r.blocks<=old.blocks+600;
    if(!same_output(old,r)||r.seq<old.seq||(r.seq-old.seq>1&&!beat)||r.blocks<old.blocks||now<o->since||
       (r.seq==old.seq&&(r.warm!=old.warm||r.blocks!=old.blocks||r.phrase!=old.phrase||
                        r.priorBeat!=old.priorBeat||r.bursts!=old.bursts))||
       (r.warm&&old.warm&&!continuing_silence(old,r))){
        *o=(Opportunity){.since=now,.last=r};return false;
    }
    o->last=r;
    if(!r.warm){
        if(old.warm){
            /* Keep one short phrase only when this play report directly
               ends a brief pause with the output still advancing. */
            bool keep=!o->played&&r.seq==old.seq+1&&r.blocks>old.blocks&&
                r.blocks-old.blocks<=600&&now>=o->heardAt&&now-o->heardAt<=PHRASE_GAP;
            *o=(Opportunity){.since=now,.last=r,.heard=keep?o->heard:0,.bursts=keep&&o->bursts};
        }
        /* At 48 kHz a healthy five-second heartbeat advances about 469
           blocks. Never qualify from a stalled opening or silence alone. */
        else if(r.seq>old.seq){
            if(r.blocks-old.blocks<400)*o=(Opportunity){.since=now,.last=r};
            else if(now-o->since>=3.0)o->played=true;
        }
        return false;
    }
    if(old.warm&&r.seq!=old.seq){
        /* continuing_silence has already checked identity, sequence and
           block progress. A new play/pause cycle would take two reports. */
        double age=now-o->heardAt;
        if(age<4.0||age>6.0||r.phrase||r.priorBeat){o->heard=0;o->bursts=false;}
    }
    if(beat&&now-o->since>=3.0)o->played=true;
    if(!old.warm){
        /* A second qualifying phrase, 3 s together, stands in for the heartbeat.
           Any other edge replaces or clears the pending first phrase. */
        unsigned heard=short_phrase(old,r,now-o->since);
        if(heard&&o->heard&&o->heard+heard>=30)o->played=true;
        /* Two separate groups, never mixed with sustained phrase time. */
        double elapsed=now-o->since;
        bool bursts=r.bursts&&!r.phrase&&!r.priorBeat&&!r.recovered&&r.seq==old.seq+1&&
            elapsed>=3.0&&elapsed<=6.5&&r.blocks>=old.blocks+320&&r.blocks<=old.blocks+600;
        if(bursts&&o->bursts)o->played=true;
        o->bursts=bursts;o->heard=heard;o->heardAt=now;
    }
    if(!o->played)return false;
    if(!old.warm)o->quiet=now;
    if(!o->quiet||now-o->quiet<AUTO_CONFIRM_SECONDS)return false;
    *o=(Opportunity){0}; /* Exactly one attempt for this playback to pause edge. */
    return true;
}
