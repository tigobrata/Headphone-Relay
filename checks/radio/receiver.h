/* Private experiment. Decisions only. No driver, device I/O, persistence or
   wire commands. Input is a monotonic snapshot from one session owner.
   A request is permissible only via a verified, expiring OS override.
   A provider is responsible for revoking the override on owner death. */
#pragma once
#include <stdint.h>
#include <stdbool.h>

enum { R_IDLE, R_NATIVE, R_PENDING, R_VERIFIED, R_RESTORING, R_LOCKED };
enum { R_NONE, R_TRY15, R_RELEASE };
enum { R_SESSION=1, R_EXPIRY=2, R_OWNER=4, R_STEREO=8, R_HAS15=16, R_ALL=31 };
enum { R_ENABLED=1, R_PLAYING=2, R_SELECTED=4, R_GAME=8, R_NO_CONFLICT=16,
       R_CLEAN=32, R_ELIGIBLE=63 };
typedef struct {
    uint64_t now, generation, request;
    unsigned allowed, support, native_ms, report_ms;
    bool new_report, healthy;
} Observation;
typedef struct {
    uint64_t connection, last, since, expires, next, serial;
    unsigned mode, attempts;
    bool clean;
} Controller;
typedef struct { uint64_t generation, serial; unsigned kind; } Action;
static Action rx_action(Controller *c,unsigned action) {
    return (Action){c->connection,c->serial,action};
}
static bool rx_held(const Controller *c) {
    return c->mode==R_PENDING||c->mode==R_VERIFIED;
}
static Action rx_release(Controller *c,uint64_t now) {
    c->clean=false;
    if(!rx_held(c))return rx_action(c,R_NONE);
    c->mode=R_RESTORING;
    c->since=now;c->expires=now+2000;
    c->next=now+(c->attempts==1?10000:30000);
    return rx_action(c,R_RELEASE); /* Revoke this exact lease. Never force a global value. */
}
static Action rx_update(Controller *c,Observation s) {
    const uint64_t t=s.now;
    if(c->connection!=s.generation){
        /* Old revocation refers only to the token of the old session. */
        Action old=rx_release(c,t);
        *c=(Controller){.connection=s.generation,.last=t};
        if(old.kind)return old;
    }
    bool invalid=!t||t<c->last||t>UINT64_MAX-60000;
    bool expired=c->last&&t>=c->last&&t-c->last>1700;
    if(!invalid)c->last=t;
    if(invalid) {
        Action a=rx_release(c,c->last);
        c->mode=R_LOCKED;
        return a;
    }
    if(c->mode==R_LOCKED)return rx_action(c,R_NONE);
    if(c->mode==R_RESTORING){
        if(t>c->expires){c->mode=R_LOCKED;return rx_action(c,R_NONE);}
        if(s.new_report&&s.request==c->serial&&t>c->since&&s.report_ms==s.native_ms&&
           (s.report_ms==30||s.report_ms==60||s.report_ms==150)) {
            c->mode=R_IDLE;c->clean=false;
        }
        return rx_action(c,R_NONE);
    }
    bool allowed=s.generation&&s.allowed==R_ELIGIBLE&&(s.support&R_ALL)==R_ALL&&
                 s.native_ms==30&&s.healthy&&!expired;
    if(!allowed){
        if(rx_held(c))return rx_release(c,t);
        c->clean=false;c->mode=R_IDLE;
        return rx_action(c,R_NONE);
    }
    if(rx_held(c)){
        if(t>c->expires)return rx_release(c,t);
        if(s.new_report&&s.request==c->serial&&t>c->since){
            if(s.report_ms!=15)return rx_release(c,t);
            c->mode=R_VERIFIED;c->expires=t+1700;
        }
        return rx_action(c,R_NONE);
    }
    c->mode=R_NATIVE;
    if(!c->clean){c->clean=true;c->since=t;}
    if(t-c->since<3000||t<c->next||c->attempts>=3)return rx_action(c,R_NONE);
    c->serial++;c->attempts++;c->mode=R_PENDING;c->clean=false;c->since=t;c->expires=t+2000;
    return rx_action(c,R_TRY15);
}
