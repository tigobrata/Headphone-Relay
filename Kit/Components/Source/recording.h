/* The control thread owns this transition. Nothing here runs on an audio
   callback. A generic tap, a mic or a BlackHole reader alone is insufficient
   evidence that both sources are being captured. */
#pragma once
#define RELAY_MONITOR
#include "single.c"
#undef RELAY_MONITOR

/* sourcePid/sourceID pin the process that owned the virtual source when the
   transition started. Memory only. After a crash they are empty, so any
   receipt left behind is restored, never adopted. */
typedef struct {int dir;bool inFlight,attempted,settled;Q deadline,retry,restoreAfter,quietSince,invalidSince;void (*stopRelay)(void);
    U sourcePid;char sourceID[256];} Recording;
enum RouteAction { NORMAL_AUDIO, ATTACH_DIRECT, CHECK_DIRECT, RESTORE_BUS };

static enum RouteAction recording_action(Recording r,bool capture,bool live,bool safe){
    if(r.inFlight)return capture&&safe?CHECK_DIRECT:RESTORE_BUS;
    return capture&&live&&safe&&!r.attempted?ATTACH_DIRECT:NORMAL_AUDIO;
}
static bool other_reader(U bh,pid_t reader){
    U ps[512],n=ids(SYSTEM,'prs#',GLOBAL,ps,512);
    if(!n)return true;
    for(U i=0;i<n;i++){
        if(!integer(ps[i],'piri')||!targets(ps[i],bh,INPUT))continue;
        U pid=integer(ps[i],'ppid');
        if(pid!=(U)getpid()&&(reader<=1||pid!=(U)reader))return true;
    }
    return false;
}
static bool absent_at(int dir,const char *name){
    struct stat s;
    return fstatat(dir,name,&s,AT_SYMLINK_NOFOLLOW)&&errno==ENOENT;
}
static bool lock_route(int dir){
    if(dir<0||flock(dir,LOCK_EX|LOCK_NB))return false;
    if(absent_at(dir,"recording-mode"))return true;
    flock(dir,LOCK_UN);return false;
}
static Recording open_recording(void){
    Recording r={.dir=-1};
    if(getuid()==0||getuid()!=geteuid()||!libraries())return r;
    r.dir=route_dir();
    if(r.dir>=0&&!absent_at(r.dir,routeReceipt)){
        // A crash cannot silently transfer ownership of a foreign device.
        r.inFlight=true;r.attempted=true;
    }
    return r;
}
static bool restore_recording(Recording *r,U bus,U bh){
    if(!r->inFlight)return true;
    if(!lock_route(r->dir))return false;
    bool ok=match(r->dir,NULL)&&!reset_route(bus,bh,r->dir,false);
    flock(r->dir,LOCK_UN);
    if(ok){
        r->inFlight=false;r->settled=false;r->deadline=r->retry=r->restoreAfter=r->quietSince=r->invalidSince=0;
        r->sourcePid=0;r->sourceID[0]=0;
    }
    return ok;
}
static bool attach_recording(Recording *r,U bus,U bh,U ap,pid_t reader,Q now){
    char uid[256],owner[256];U pid=0;
    if(!own(bus)||!pristine(bus,bh)||!strprop(ap,'uid ',uid,sizeof uid)||!safe_uid(uid)||
       !lock_route(r->dir))return false;
    bool ok=false;
    // The source must not have a pre-existing direct connection to the AirPods.
    if(absent_at(r->dir,routeReceipt)&&active_capture()&&source_owner(bh,owner,&pid)==LIVE&&pid>1&&
       !other_reader(bh,reader)&&!already_on(ap,owner)&&destination()==ap&&
       rate(bus)==48000&&rate(bh)==48000&&rate(ap)==48000&&!integer(mic_for(ap),'gone')&&
       pristine(bus,bh)&&mark(r->dir,uid)){
        r->inFlight=true;r->attempted=true;r->deadline=now+5500000000ULL;
        r->sourcePid=pid;strlcpy(r->sourceID,owner,sizeof r->sourceID);
        if(r->stopRelay)r->stopRelay();
        ok=destination()==ap&&active_capture()&&!integer(mic_for(ap),'gone')&&
           pristine(bus,bh)&&set_member(bus,BH_UID,uid);
        if(!ok)r->deadline=0;
    }
    flock(r->dir,LOCK_UN);
    return ok;
}
static bool direct_valid(Recording *r,U bus,U ap){
    char uid[256];
    return ap&&strprop(ap,'uid ',uid,sizeof uid)&&match(r->dir,uid)&&only_paired(bus,uid)&&
           rate(bus)==48000&&integer(bus,'gone')&&integer(ap,'gone')&&owner_on(ap,r->sourcePid,r->sourceID);
}
/* Returns true while a direct route owns the output. Check for handoff
   and voice use even during negotiation. Never open a fallback sink. */
static bool follow_recording(Recording *r,Q now,U bus,U bh,U ap,bool live,
                             bool allowed,bool capture,pid_t reader){
    // A single missed process-list sample is common during reconfiguration.
    // Debounce the end of capture, never loss of output, mic use or handoff.
    if(capture)r->quietSince=0;
    else if(r->inFlight&&r->deadline){
        if(!r->quietSince)r->quietSince=now;
        if(now-r->quietSince<850000000ULL)capture=true;
    }
    if(!capture)r->attempted=false;
    bool safe=allowed&&ap&&bh&&bus&&rate(ap)==48000&&rate(bh)==48000;
    switch(recording_action(*r,capture,live,safe)){
    case NORMAL_AUDIO:return false;
    case ATTACH_DIRECT:
        if(r->dir<0||now<r->retry)return false;
        r->retry=now+1500000000ULL;
        if(attach_recording(r,bus,bh,ap,reader,now))return true;
        if(!r->inFlight)return false;
        break;
    case CHECK_DIRECT:
        if(r->deadline){
            char uid[256];
            if(!strprop(ap,'uid ',uid,sizeof uid)||!match(r->dir,uid))break;
            if(direct_valid(r,bus,ap)){r->settled=true;r->invalidSince=0;return true;}
            if(!r->settled&&now<r->deadline)return true;
            if(r->settled){
                if(!r->invalidSince)r->invalidSince=now;
                if(now-r->invalidSince<550000000ULL)return true;
            }
        }
        break;
    case RESTORE_BUS:
        // If the user selects the headphones again during capture, allow
        // another verified transition after the mic or handoff releases.
        if(!safe)r->attempted=false;
        break;
    }
    r->deadline=0;r->settled=false;
    if(now<r->restoreAfter)return true;
    if(!restore_recording(r,bus,bh))r->restoreAfter=now+3000000000ULL;
    return r->inFlight;
}

static bool shutdown_recording(Recording *r){
    for(int i=0;i<5;i++){
        if(!r->inFlight||restore_recording(r,find_bus(),source_device()))return true;
        if(i<4)usleep(150000);
    }
    return false;
}
