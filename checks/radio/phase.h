/* Experimental scheduling hint for just the relay's output process.
   Must be acquired before IOProc registration, restored only after the last
   IOProc stops. Nothing on the Live, virtual, recorder or direct device path
   is configured. Never change the hint during a running callback. */
#pragma once
typedef struct {U device; char uid[512]; bool suspended;} PhaseLease;
static PhaseLease phase;
static float phase_get(U device){
    float x=0;
    return get(device,'ncyc',GLOBAL,&x,sizeof x)==sizeof x?x:0;
}
static bool phase_set(U device,float value){
    const Address key={'ncyc',GLOBAL,0};
    return AudioObjectSetPropertyData&&
        !AudioObjectSetPropertyData(device,&key,0,NULL,sizeof value,&value)&&
        phase_get(device)==value;
}
static bool phase_same(void){
    char uid[sizeof phase.uid];
    return phase.device&&strprop(phase.device,'uid ',uid,sizeof uid)&&!strcmp(uid,phase.uid);
}
static bool phase_stop(bool problem){
    if(!phase.device)return true;
    if(problem)phase.suspended=true;
    if(!phase_same()){phase.suspended=true;return false;}
    float current=phase_get(phase.device);
    if(current==.5f&&phase_same()){
        if(!phase_set(phase.device,1.f))phase.suspended=true;
        current=phase_get(phase.device);
    }
    if(current!=1.f||!phase_same()){
        /* Missing reads, a foreign value and denied restores all retain
           ownership. Do not start another stream on an unverified hint. */
        phase.suspended=true;
        return false;
    }
    phase.device=0;memset(phase.uid,0,sizeof phase.uid);return true;
}
static bool phase_start(U device,bool allow){
    if(!device)return false;
    /* A handoff can remove the output before we can release it. Keep the
       unresolved token, never write to a replacement, and permit playback
       only with a positively confirmed normal deadline on the next client. */
    if(phase.device)return phase.suspended&&phase_get(device)==1.f;
    if(!allow||phase.suspended||!AudioObjectSetPropertyData)return true;
    if(!eligible(device)||rate(device)!=48000||integer(device,'fsiz')!=512||
       phase_get(device)!=1.f||!strprop(device,'uid ',phase.uid,sizeof phase.uid)||!*phase.uid)return true;
    phase.device=device;
    if(!phase_same()||!phase_set(device,.5f))return phase_stop(true);
    return true;
}
