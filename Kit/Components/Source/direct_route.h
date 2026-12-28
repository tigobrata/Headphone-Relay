/* Automatic lower latency in Headphone Relay 0.3.7. During a verified quiet edit on the dedicated
   Live AirPods bus, swap the bus member from BlackHole 2ch to the selected
   AirPods, then put it back. Reuses the protected recording-mode receipt,
   composition and restore helpers of single.c, never the automatic
   (RELAY_MONITOR) receipt. Writes only the bus composition and the receipt.
   No defaults, buffers, mics, other devices or sound. Control thread only.
   Caller: load_audio() and libraries() first, then direct_prepare() (or
   direct_prepare_for/direct_prepare_pair), direct_attach(), direct_poll()
   on a timer, and direct_close() after every prepare, including after any failure. A zeroed DirectRoute is
   also safe to close. NULL means allowed. Reasons are short, fixed text. */
#pragma once
#if defined(RELAY_MONITOR) || defined(BH_UID)
#error "direct_route.h needs its own recording-mode copy of single.c"
#endif
#ifndef UNIT_TEST
#define UNIT_TEST 1
#define DIRECT_ROUTE_OWNS_UNIT_TEST
#endif
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#include "single.c"
#pragma clang diagnostic pop
#ifdef DIRECT_ROUTE_OWNS_UNIT_TEST
#undef UNIT_TEST
#undef DIRECT_ROUTE_OWNS_UNIT_TEST
#endif

typedef struct {
    int dir;                /* Live AirPods folder. Valid only while opened. */
    bool opened,locked,prepared,marked,written,attached,swapSeen,settled,failed,capturing;
    bool pair;                 /* set only by direct_prepare_pair */
    U bus,bh,ap,liveProc,livePid,reader,readerPid;
    U partnerProc,partnerPid;  /* pair only: the non-foreground Live client, or 0 */
    U warmMonitor;             /* verified silent output owner, only before attach */
    Q attachedAt,invalidSince;
    const char *why;
    char uid[256];
} DirectRoute;

static const char DIRECT_UNAVAILABLE[]="The test is unavailable.";
static const char DIRECT_ACCOUNT[]="The test needs a standard user session.";
static const char DIRECT_FOLDER[]="Check the installed monitor folder.";
static const char DIRECT_LOCKED[]="Another route action is running.";
static const char DIRECT_PENDING[]="A recording route is pending. Use Recover recording route.";
static const char DIRECT_BUS[]="Live AirPods output is not ready.";
static const char DIRECT_SOURCE[]="BlackHole 2ch is not ready.";
static const char DIRECT_SELECT[]="Select stereo AirPods as the Mac output.";
static const char DIRECT_FORMAT[]="Use 48 kHz stereo for Live AirPods and AirPods.";
static const char DIRECT_FRAMES[]="Use a 512-sample buffer.";
static const char DIRECT_PLAY[]="Select Live AirPods in Live and leave playback stopped.";
static const char DIRECT_LIVE_INPUT[]="Standard audio with a Live input.";
static const char DIRECT_LIVE_ONE[]="Standard audio for multiple Live sessions.";
static const char DIRECT_LIVE_GONE[]="Live quit or restarted.";
static const char DIRECT_LIVE_OUTPUT[]="Live changed its output.";
static const char DIRECT_CAPTURE[]="Standard audio while another input is active.";
static const char DIRECT_OTHER[]="Standard audio while another app plays.";
static const char DIRECT_MONITOR[]="Live AirPods monitor is not idle.";
static const char DIRECT_HEADSET[]="The output is in use.";
static const char DIRECT_STATUS[]="Audio status is unavailable. Try again.";
static const char DIRECT_CHANGED[]="Audio setup changed. Try again.";
static const char DIRECT_SEQUENCE[]="Prepare the test first.";
static const char DIRECT_RECEIPT[]="Could not save the restore receipt.";
static const char DIRECT_SWITCH[]="Could not switch to AirPods.";
static const char DIRECT_INACTIVE[]="The test is not active.";
static const char DIRECT_LOST[]="AirPods output changed.";
static const char DIRECT_ROUTE_CHANGED[]="Live AirPods output changed.";
static const char DIRECT_RESTORE_CHANGED[]="Restore receipt changed.";
static const char DIRECT_UNSETTLED[]="The test route did not settle.";
static const char DIRECT_INTERRUPTED[]="The test route was interrupted.";

#define DIRECT_SETTLE_NS 3000000000ULL  /* initial bus and status gaps */
#define DIRECT_GAP_NS 550000000ULL      /* same debounce as 0.3.6 after settling */
#define DIRECT_LATE_SWAP_CHECKS 10      /* capped, 100 ms each, restoration only */

/* Seams for unit tests. Production uses the installed folder and monotonic clock. */
static int (*direct_folder)(void)=route_dir;
static Q (*direct_clock)(void)=nanos;

enum { DIRECT_OK, DIRECT_GAP, DIRECT_BAD };
typedef struct {int state;const char *why;} DirectCheck;
static DirectCheck direct_bad(const char *why){return (DirectCheck){DIRECT_BAD,why};}

static const char *direct_fail(DirectRoute *r,const char *why){
    r->failed=true;r->settled=false;r->why=why;return why;
}
static bool direct_absent(int dir,const char *name){
    struct stat s;
    return fstatat(dir,name,&s,AT_SYMLINK_NOFOLLOW)&&errno==ENOENT;
}
static bool direct_default(U dev){
    return dev&&(dev==integer(SYSTEM,'dOut')||dev==integer(SYSTEM,'dIn ')||dev==integer(SYSTEM,'sOut'));
}
static pid_t direct_reader_pid(const DirectRoute *r){return r->readerPid>1?(pid_t)r->readerPid:-1;}

/* Pair-mode Live inventory for one scan. Unpinned: slots in enumeration
   order, resolved by pid afterwards. Pinned: slot 0 is always the
   foreground identity (liveProc/livePid), slot 1 the partner. */
typedef struct {U proc[2],pid[2],n;bool on[2],seen[2],listed;} DirectPair;

/* One output-only Live client in pair mode (input was refused already).
   Invariants: at most two clients, distinct object IDs and pids; pinned
   clients must be exactly the recorded object with exactly its pid (a pid
   of 0 is only a status gap and can never be `on`); every device must be
   `expect` or `transit`. `on` means exactly one device, `expect`. */
static DirectCheck direct_pair_client(DirectRoute *r,DirectPair *g,U p,U pid,U expect,U transit,bool pinned){
    int s;
    if(pinned){
        s=p==r->liveProc?0:r->partnerProc&&p==r->partnerProc?1:-1;
        /* new, replacement, joined or repeated object */
        if(s<0||g->seen[s])return direct_bad(DIRECT_LIVE_GONE);
        if(pid&&pid!=(s?r->partnerPid:r->livePid))return direct_bad(DIRECT_LIVE_GONE);
    }else{
        if(g->n>=2)return direct_bad(DIRECT_LIVE_ONE);
        for(U i=0;i<g->n;i++)
            if(g->proc[i]==p||(pid&&g->pid[i]==pid))return direct_bad(DIRECT_STATUS);
        s=(int)g->n;g->proc[s]=p;g->pid[s]=pid;
    }
    g->seen[s]=true;g->n++;
    U devs[16],k=ids(p,'pdv#',OUTPUT,devs,16);
    for(U j=0;j<k;j++)if(devs[j]!=expect&&!(transit&&devs[j]==transit))return direct_bad(DIRECT_LIVE_OUTPUT);
    /* Duplicate or empty device lists are never `on`. */
    g->on[s]=k==1&&devs[0]==expect&&pid;
    return (DirectCheck){DIRECT_OK,NULL};
}

/* Pair verdict after the full inventory. Unpinned resolves the foreground
   by pid, never by order, and records both identities. OK only when every
   member is on the same single `expect`: a split group is a gap, never ready. */
static DirectCheck direct_pair_end(DirectRoute *r,DirectPair *g,bool pinned){
    bool fg,peer;
    if(pinned){
        if(r->partnerProc&&!g->listed)return direct_bad(DIRECT_LIVE_GONE);   /* partner left */
        fg=g->on[0];peer=!r->partnerProc||g->on[1];
    }else{
        int f=-1;
        for(U i=0;i<g->n;i++){
            if(!g->pid[i])return (DirectCheck){DIRECT_GAP,DIRECT_STATUS};   /* unidentifiable */
            if(g->pid[i]==r->livePid)f=(int)i;
        }
        /* The foreground Live must itself be a client of the bus. */
        if(f<0)return (DirectCheck){g->n?DIRECT_BAD:DIRECT_GAP,DIRECT_PLAY};
        U o=(U)(1-f);
        r->liveProc=g->proc[f];
        r->partnerProc=g->n>1?g->proc[o]:0;r->partnerPid=g->n>1?g->pid[o]:0;
        fg=g->on[f];peer=g->n<2||g->on[o];
    }
    if(!fg||!peer)return (DirectCheck){DIRECT_GAP,g->n?DIRECT_STATUS:DIRECT_PLAY};
    return (DirectCheck){DIRECT_OK,DIRECT_STATUS};
}

/* A sound effect on the Mac speaker need not interrupt an already settled
   route. Require exactly one output, even if a property changes between
   size and data reads. A failed input query cannot prove output-only use. */
static bool direct_one_output(U proc,U dev){
    Address a={'pdv#',OUTPUT,0};
    U bytes=0,actual=0;
    return !AudioObjectGetPropertyDataSize(proc,&a,0,NULL,&bytes)&&bytes==sizeof actual&&
        get(proc,a.key,a.scope,&actual,sizeof actual)==sizeof actual&&actual==dev;
}
static bool direct_value(U obj,U key,U expected){
    U value=0;
    return get(obj,key,GLOBAL,&value,sizeof value)==sizeof value&&value==expected;
}
static bool direct_separate_speaker(const DirectRoute *r,U proc,U pid,const char *id){
    if(!r->written||!r->attached||!r->settled||r->invalidSince||!id[0]||
       !strcmp(id,"com.apple.replayd")||pid<=1||pid>INT_MAX||pid==(U)getpid()||
       pid==r->livePid||pid==r->partnerPid||pid==r->readerPid||pid==r->warmMonitor||
       proc==r->liveProc||proc==r->partnerProc||proc==r->reader)return false;
    U speaker=0;
    if(get(SYSTEM,'sOut',GLOBAL,&speaker,sizeof speaker)!=sizeof speaker||!speaker||
       speaker==r->ap||speaker==r->bus||speaker==r->bh||!direct_one_output(proc,speaker))return false;
    char uid[256];
    return direct_value(speaker,'tran','bltn')&&direct_value(speaker,'livn',1)&&
        direct_value(speaker,'gone',1)&&strprop(speaker,'uid ',uid,sizeof uid)&&
        !strcmp(uid,"BuiltInSpeakerDevice")&&direct_value(proc,'ppid',pid)&&
        direct_value(proc,'piri',0)&&direct_value(proc,'piro',1)&&
        direct_one_output(proc,speaker)&&direct_value(SYSTEM,'sOut',speaker)&&
        direct_value(SYSTEM,'dOut',r->ap);
}

/* Whole-system I/O inventory. Allowed: exactly one Live process, output
   only, on `expect` (or `transit` while settling), and the idle monitor
   reader, input only on BlackHole. A settled route can remain in place
   during supported system capture or separate built-in speaker effects.
   Unpinned (prepare) records identities; pinned requires the same ones.
   Pair mode (r->pair) replaces only the Live rule: one or two Live
   clients, see direct_pair_client/direct_pair_end. All other rules are shared.
   The gate refuses every non-OK result, so no gap survives until attach. */
static DirectCheck direct_scan(DirectRoute *r,U bh,U expect,U transit,bool pinned){
    U ps[512],n=ids(SYSTEM,'prs#',GLOBAL,ps,512);
    if(!n)return (DirectCheck){DIRECT_GAP,DIRECT_STATUS};
    U live=0,livePid=0,reader=0,readerPid=0;
    bool listed=false,gap=false,playing=false,capturing=false,warmWriter=false;
    bool needsWriter=r->warmMonitor&&!r->written;
    U warmDevice=needsWriter?destination():r->ap;
    DirectPair g={0};
    for(U i=0;i<n;i++){
        U p=ps[i];
        if(pinned&&p==r->liveProc)listed=true;
        if(r->pair&&pinned&&r->partnerProc&&p==r->partnerProc)g.listed=true;
        bool in=integer(p,'piri')!=0,out=integer(p,'piro')!=0;
        if(!in&&!out)continue;
        char id[256];
        if(!strprop(p,'pbid',id,sizeof id))id[0]=0;
        U pid=integer(p,'ppid'),devs[16],k;
        if(!strcmp(id,"com.ableton.live")){
            if(in)return direct_bad(DIRECT_LIVE_INPUT);
            if(r->pair){
                DirectCheck c=direct_pair_client(r,&g,p,pid,expect,transit,pinned);
                if(c.state==DIRECT_BAD)return c;
                continue;
            }
            if(live)return direct_bad(pinned?DIRECT_LIVE_GONE:DIRECT_LIVE_ONE);
            if(pinned&&(p!=r->liveProc||(pid&&pid!=r->livePid)))return direct_bad(DIRECT_LIVE_GONE);
            live=p;livePid=pid;
            k=ids(p,'pdv#',OUTPUT,devs,16);
            for(U j=0;j<k;j++)
                if(devs[j]!=expect&&!(transit&&devs[j]==transit))return direct_bad(DIRECT_LIVE_OUTPUT);
            if(k==1&&devs[0]==expect&&pid)playing=true;
            else gap=true;
        }else if(!strcmp(id,"local.live-airpods-stereo")){
            /* The monitor and its virtual-input reader are separate processes.
               Accept only our independently verified warm monitor on the exact
               selected stereo device. Never mark ready until it has let go. */
            if(out&&r->warmMonitor&&pid==r->warmMonitor&&!in&&!r->settled&&!warmWriter){
                k=ids(p,'pdv#',OUTPUT,devs,16);
                if(k!=1||!warmDevice||devs[0]!=warmDevice)return direct_bad(DIRECT_MONITOR);
                warmWriter=true;
                if(r->written)gap=true;
                continue;
            }
            if(out||reader)return direct_bad(DIRECT_MONITOR);
            if(pinned&&(p!=r->reader||(pid&&pid!=r->readerPid)))return direct_bad(DIRECT_MONITOR);
            reader=p;readerPid=pid;
            k=ids(p,'pdv#',INPUT,devs,16);
            for(U j=0;j<k;j++)if(devs[j]!=bh)return direct_bad(DIRECT_CAPTURE);
            if(!k||!pid)gap=true;
        }else if(pinned&&expect==r->ap&&!transit&&out&&!in&&direct_separate_speaker(r,p,pid,id)){
            continue;
        }else if(pinned&&r->settled&&in&&!out&&!strcmp(id,"com.apple.replayd")){
            /* One physical output already, no monitor copy. Do not bounce
               through the regular relay when macOS begins or ends capture.
               Keep conflicting clients and headset use disqualifying. */
            if(!pid)return direct_bad(DIRECT_CAPTURE);
            U mic=mic_for(r->ap);
            k=ids(p,'pdv#',INPUT,devs,16);
            for(U j=0;j<k;j++)
                if(devs[j]==bh||devs[j]==r->bus||devs[j]==r->ap||devs[j]==mic)
                    return direct_bad(DIRECT_CAPTURE);
            capturing=true;
        }else return direct_bad(in?DIRECT_CAPTURE:DIRECT_OTHER);
    }
    if(needsWriter&&(!warmWriter||!reader))return direct_bad(DIRECT_MONITOR);
    r->capturing=capturing;
    if(pinned&&!listed)return direct_bad(DIRECT_LIVE_GONE);
    if(r->pair){
        DirectCheck c=direct_pair_end(r,&g,pinned);
        if(c.state==DIRECT_BAD)return c;
        if(!pinned){r->reader=reader;r->readerPid=readerPid;}
        if(c.state!=DIRECT_OK)return c;
        return (DirectCheck){gap?DIRECT_GAP:DIRECT_OK,DIRECT_STATUS};
    }
    if(!pinned){r->liveProc=live;r->livePid=livePid;r->reader=reader;r->readerPid=readerPid;}
    if(!playing)return (DirectCheck){DIRECT_GAP,live?DIRECT_STATUS:DIRECT_PLAY};
    return (DirectCheck){gap?DIRECT_GAP:DIRECT_OK,DIRECT_STATUS};
}

/* Bus members after the swap. Only the recorded AirPods, or BlackHole
   while settling. Anything else is a foreign device. */
static int direct_members(DirectRoute *r,U bus){
    bool allowBH=!r->settled;
    U mem[16],n=ids(bus,'agrp',GLOBAL,mem,16);
    for(U i=0;i<n;i++)if(mem[i]!=r->ap&&!(allowBH&&mem[i]==r->bh))return DIRECT_BAD;
    Obj list=NULL;
    if(get(bus,'grup',GLOBAL,&list,sizeof list)!=sizeof list||!list)return DIRECT_GAP;
    int state=DIRECT_GAP;
    if(kind(list)==arrayType()){
        long k=count(list);bool mine=k==1;
        for(long i=0;i<k&&state!=DIRECT_BAD;i++){
            Obj item=at(list,i);char uid[256];
            if(kind(item)!=strType()||!CFStringGetCString(item,uid,sizeof uid,0x08000100))state=DIRECT_BAD;
            else if(strcmp(uid,r->uid)){
                if(!allowBH||strcmp(uid,BH_UID))state=DIRECT_BAD;
                mine=false;
            }
        }
        if(state!=DIRECT_BAD&&mine){
            r->swapSeen=true;
            if(n==1&&mem[0]==r->ap)state=DIRECT_OK;
        }
    }
    CFRelease(list);
    return state;
}

/* Every condition for a swap, with no writes. Unpinned records the
   devices and owners. Pinned (attach) requires the same ones. */
static const char *direct_gate(DirectRoute *r,bool pinned){
    if(!direct_absent(r->dir,"recording-mode")||!direct_absent(r->dir,"auto-recording"))return DIRECT_PENDING;
    U bh=source_device(),bus=find_bus(),ap=destination();
    char uid[256];
    if(!bh||direct_default(bh))return DIRECT_SOURCE;
    if(!own(bus)||!pristine(bus,bh))return DIRECT_BUS;
    if(!ap||!strprop(ap,'uid ',uid,sizeof uid)||!safe_uid(uid))return DIRECT_SELECT;
    if(rate(bus)!=48000||rate(bh)!=48000||rate(ap)!=48000||!stereo(bh,INPUT))return DIRECT_FORMAT;
    /* Buffer size is reported per client process. This is this process's view. */
    if(integer(bus,'fsiz')!=512||integer(ap,'fsiz')!=512)return DIRECT_FRAMES;
    U mic=mic_for(ap);
    if((mic&&integer(mic,'gone'))||active_capture())return DIRECT_CAPTURE;
    if((integer(ap,'gone')!=0)!=(r->warmMonitor!=0))return DIRECT_HEADSET;
    if(pinned&&(bus!=r->bus||bh!=r->bh||ap!=r->ap||strcmp(uid,r->uid)))return DIRECT_CHANGED;
    DirectCheck s=direct_scan(r,bh,bh,0,pinned);
    if(s.state!=DIRECT_OK)return s.why;
    if(other_capture(bh,direct_reader_pid(r)))return DIRECT_CAPTURE;
    int state=source_state(bh);
    if(state==BUSY)return DIRECT_OTHER;
    if(state!=LIVE||!integer(bus,'gone')||!integer(bh,'gone'))return DIRECT_PLAY;
    if(!pinned){r->bus=bus;r->bh=bh;r->ap=ap;memcpy(r->uid,uid,sizeof r->uid);}
    return NULL;
}

/* Shared prepare body. `r` is already initialized by the caller. */
static const char *direct_begin(DirectRoute *r){
    if(!AudioObjectGetPropertyData||!CFRelease||!makeData||!hash256)return direct_fail(r,DIRECT_UNAVAILABLE);
    if(getuid()==0||getuid()!=geteuid())return direct_fail(r,DIRECT_ACCOUNT);
    int dir=direct_folder();
    if(dir<0)return direct_fail(r,DIRECT_FOLDER);
    r->dir=dir;r->opened=true;
    if(flock(dir,LOCK_EX|LOCK_NB))return direct_fail(r,DIRECT_LOCKED);
    r->locked=true;
    const char *why=direct_gate(r,false);
    if(why)return direct_fail(r,why);
    r->prepared=true;
    return NULL;
}

/* Strictly one Live client. */
static const char *direct_prepare_for(DirectRoute *r,U warmMonitor){
    *r=(DirectRoute){.dir=-1,.warmMonitor=warmMonitor};
    return direct_begin(r);
}

static const char *direct_prepare(DirectRoute *r){return direct_prepare_for(r,0);}

/* One or two Live clients, only with a verified warm monitor pid and the
   foreground Live pid (both >1, distinct). Every client must be output-only
   on exactly the current BlackHole, and the foreground pid must be one of
   them. livePid/liveProc become the foreground client, partnerPid/
   partnerProc its peer (0 if alone). From then on both identities are
   pinned by object ID and pid; a join, departure, replacement or split
   device aborts or debounces exactly as the single path does.
   Then direct_attach/direct_poll/direct_close as usual. */
static const char *direct_prepare_pair(DirectRoute *r,U warmMonitor,U foregroundPid){
    *r=(DirectRoute){.dir=-1,.warmMonitor=warmMonitor,.livePid=foregroundPid,.pair=true};
    if(warmMonitor<=1)return direct_fail(r,DIRECT_MONITOR);
    if(foregroundPid<=1||foregroundPid==warmMonitor)return direct_fail(r,DIRECT_PLAY);
    return direct_begin(r);
}

/* A refusal before any member write. Retire our own unused receipt now, so
   close has no late write to wait for. A changed receipt stays for close. */
static const char *direct_refuse(DirectRoute *r){
    if(!r->written&&match(r->dir,r->uid)&&retire(r->dir))r->marked=false;
    return direct_fail(r,DIRECT_CHANGED);
}
/* `proceed` (NULL for none) is the caller's last check of its own session.
   It runs after the gate, receipt and capture checks, immediately before
   the only member write. False: no write, receipt retired, DIRECT_CHANGED. */
static const char *direct_attach_final(DirectRoute *r,bool (*proceed)(void *),void *context){
    if(!r->prepared||!r->locked||r->marked||r->attached||r->failed)
        return r->failed&&r->why?r->why:DIRECT_SEQUENCE;
    const char *why=direct_gate(r,true);
    if(why)return direct_fail(r,why);
    if(!mark(r->dir,r->uid))return direct_fail(r,DIRECT_RECEIPT);
    r->marked=true;r->attached=true;r->attachedAt=direct_clock();
    U mic=mic_for(r->ap);
    if(destination()!=r->ap||!pristine(r->bus,r->bh)||active_capture()||(mic&&integer(mic,'gone')))
        return direct_refuse(r);
    if(proceed&&!proceed(context))return direct_refuse(r);
    /* The reader can go away while we persist the receipt and validate
       the session. A cold radio is much slower to attach. Never deliberately
       initiate a cold switch from the automatic path. */
    if(r->warmMonitor&&!integer(r->ap,'gone'))return direct_refuse(r);
    /* A rejected write may still land late, so close checks for it either way. */
    r->written=true;
    if(!set_member(r->bus,BH_UID,r->uid))return direct_fail(r,DIRECT_SWITCH);
    return NULL;
}
/* Unguarded, for the route tests (single-owner and paired). The session uses direct_attach_final. */
static const char *direct_attach(DirectRoute *r){return direct_attach_final(r,NULL,NULL);}

/* Non-blocking. NULL while settling or verified. Lost or changed AirPods,
   mic, conflicting capture or I/O and a different Live fail at once.
   Missing status, bus or Live samples count only as gaps. */
static const char *direct_poll(DirectRoute *r){
    if(r->failed)return r->why?r->why:DIRECT_INACTIVE;
    if(!r->attached||!r->locked)return DIRECT_INACTIVE;
    Q now=direct_clock();
    if(!match(r->dir,r->uid)||!direct_absent(r->dir,"auto-recording"))return direct_fail(r,DIRECT_RESTORE_CHANGED);
    U ap=destination(),bh=source_device(),bus=find_bus();
    char uid[256];
    if(!ap||ap!=r->ap||!strprop(ap,'uid ',uid,sizeof uid)||strcmp(uid,r->uid)||rate(ap)!=48000)
        return direct_fail(r,DIRECT_LOST);
    U mic=mic_for(ap);
    if((mic&&integer(mic,'gone'))||(!r->settled&&active_capture()))return direct_fail(r,DIRECT_CAPTURE);
    if(bh!=r->bh||direct_default(bh))return direct_fail(r,DIRECT_SOURCE);
    if(bus&&(bus!=r->bus||direct_default(bus)))return direct_fail(r,DIRECT_ROUTE_CHANGED);
    int members=bus?direct_members(r,bus):DIRECT_GAP;
    if(members==DIRECT_BAD)return direct_fail(r,DIRECT_ROUTE_CHANGED);
    DirectCheck s=direct_scan(r,bh,ap,r->settled?0:bh,true);
    if(s.state==DIRECT_BAD)return direct_fail(r,s.why);
    /* direct_scan already refuses conflicting I/O processes. The
       generic detector also counts replayd itself, which we can service
       without any change to an already verified one-member route. */
    if(!r->settled&&other_capture(bh,direct_reader_pid(r)))return direct_fail(r,DIRECT_CAPTURE);
    bool ok=members==DIRECT_OK&&s.state==DIRECT_OK&&own(bus)&&only_paired(bus,r->uid)&&
        rate(bus)==48000&&integer(bus,'fsiz')==512&&integer(ap,'fsiz')==512&&
        integer(bus,'gone')&&integer(ap,'gone');
    if(ok){r->settled=true;r->invalidSince=0;return NULL;}
    if(!r->settled)
        return now>=r->attachedAt&&now-r->attachedAt<DIRECT_SETTLE_NS?NULL:direct_fail(r,DIRECT_UNSETTLED);
    if(!r->invalidSince)r->invalidSince=now?now:1;
    return now>=r->invalidSince&&now-r->invalidSince<DIRECT_GAP_NS?NULL:direct_fail(r,DIRECT_INTERRUPTED);
}

static bool direct_ready(DirectRoute *r){
    return r&&r->attached&&r->settled&&!r->invalidSince&&!r->failed;
}

/* reset_route(bus,bh,dir,false) without its console messages and with a
   capped wait for a swap that was accepted but not yet visible. Receipt
   only. No recovery override. Never mutates another member. */
static bool direct_restore(DirectRoute *r){
    /* Until we drop the directory lock, this matching manual receipt is ours.
       A stray automatic marker ends the trial but must never trap the direct member. */
    if(!match(r->dir,r->uid))return false;
    U bus=find_bus(),bh=source_device();char uid[256];
    for(int i=0;;i++){
        if(!own(bus)||bus!=r->bus||!bh||bh!=r->bh||direct_default(bh)||!only(bus,uid))return false;
        if(!pristine(bus,bh))break;
        if(!r->written||r->swapSeen||i>=DIRECT_LATE_SWAP_CHECKS)return retire(r->dir);
        usleep(100000);
    }
    if(strcmp(uid,r->uid)||!match(r->dir,uid))return false;
    if(!set_member(bus,uid,BH_UID)||!await_restore(bus,bh))return false;
    return retire(r->dir);
}

/* Always call. True when nothing was changed or the bus is restored and
   the receipt retired. False leaves the receipt for Recover recording route. */
static bool direct_close(DirectRoute *r){
    bool ok=true;
    if(r->opened){
        if(r->locked&&r->marked)ok=direct_restore(r);
        if(r->locked)flock(r->dir,LOCK_UN);
        close(r->dir);
    }
    *r=(DirectRoute){.dir=-1};
    return ok;
}
