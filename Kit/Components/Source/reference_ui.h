#pragma once
/* Only query the selected stereo device on an explicit first selection.
   No microphone, stream, recording API or Bluetooth permissions here. */
#define start ref_audio_start
#include "audio.h"
#undef start
#include "reference_link.h"
static RefLink refPanel=REF_LINK_INIT;
static Obj refButton,differenceButton;
/* The comparison side survives a trip into Difference. */
static unsigned refSide=REF_PRO2;
static unsigned compare_action(unsigned side){return side==REF_ORIGINAL?EQ_ON:EQ_COMPARE;}
static unsigned compare_choice(unsigned side,int op){
    return op==EQ_COMPARE?REF_ORIGINAL:op==EQ_ON?REF_PRO2:side;
}
/* Pending holds no lock. Only a successful guard exit followed by a fresh
   switch status can promote this intent. Abandon it on any conflicting action. */
static off_t refPending;
static bool refRestored;
static bool ref_waiting(void){return refPending!=0;}
static bool ref_held(void){return ref_waiting()||refPanel.slot!=0;}
/* RouteGuard itself owns recording-mode while taking the shorter route.
   During that session CAPTURING, not the receipt alone, indicates capture. */
static bool ref_capture(void){
    return (latency_running()&&!strcmp(latency_last,"CAPTURING"))||
        present(RELAY "auto-recording")||(!latency_running()&&present(RELAY "recording-mode"));
}
static bool ref_can_switch(void){
    return !ref_waiting()&&!after_lower&&!switching&&!quitting&&state==READY&&live_route()&&
           !on_handoff()&&!ref_capture()&&(!latency_running()||
           (latency_ready()&&!strcmp(latency_last,"READY")));
}
static unsigned ref_selection(void){return (unsigned)(refPanel.slot&3);}
static bool ref_confirmed(void){
    return refPanel.slot&&ref_open(&refPanel,scratch,false)&&ref_read(&refPanel,true)==refPanel.slot;
}
static void ref_end(void){refSide=REF_PRO2;refRestored=false;refPending=0;ref_close(&refPanel);}
static bool ref_bind(off_t pair,unsigned mode){
    if(latency_running()||ref_waiting()||!pair||(pair&3)||(mode!=REF_PRO2&&mode!=REF_ORIGINAL&&mode!=REF_DIFFERENCE))return false;
    if(!ref_open(&refPanel,scratch,true)||!ref_publish(&refPanel,false,pair+mode))return false;
    if(mode!=REF_DIFFERENCE)refSide=mode;
    return true;
}
static bool ref_request(off_t pair,unsigned mode){
    if(!ref_can_switch()||!pair||(pair&3))return false;
    if(latency_running()){
        if(mode!=REF_PRO2||ref_held())return false;
        refRestored=false;refPending=pair;lower_reset();latency_stop();return true;
    }
    if(!ref_bind(pair,mode))return false;
    lower_reset();return true;
}
static bool ref_returned(int result){
    if(!refPending)return false;
    if(result!=1||latency_running()||after_lower||quitting||on_handoff()||ref_capture()){
        ref_end();return false;
    }
    refRestored=true;return true;
}
static bool ref_resume(off_t current){
    off_t wanted=refRestored?refPending:0;refPending=0;refRestored=false;
    return wanted&&current==wanted&&!latency_running()&&ref_can_switch()&&ref_bind(wanted,REF_PRO2);
}
static const char *ref_route_note(void){
    if(ref_waiting())return "Switching to standard audio…";
    if(ref_capture())return "Recording · Studio Reference unavailable";
    if(on_handoff())return "Paused for iPhone";
    if(latency_restoring())return "Restoring standard audio…";
    if(latency_running()&&!latency_ready())return "Waiting for the audio route…";
    if(ref_selection())return "Shortest route paused by Studio Reference";
    return "Studio Reference requires standard audio";
}
static void ref_menu(Obj menu){
    if(state!=READY||!live_route())return;
    Obj options=group(menu,"Studio Reference");
    unsigned mode=ref_selection();
    bool can=ref_can_switch();
    NUM(menuItem(options,ref_waiting()?"Cancel Switch":"Off",EQ_OFF),"setState:",!mode&&!ref_waiting());
    const char *title=latency_ready()&&can?"AirPods Pro 2 · Switch routes…":"AirPods Pro 2";
    NUM(menuItem(options,title,can?EQ_ON:NONE),"setState:",mode==REF_PRO2);
    NUM(menuItem(options,"Compare Original",can&&mode?EQ_COMPARE:NONE),"setState:",mode==REF_ORIGINAL);
    NUM(menuItem(options,"Hear Difference",can&&mode?EQ_DIFFERENCE:NONE),"setState:",mode==REF_DIFFERENCE);
    divide(options);
    if(mode==REF_DIFFERENCE)menuItem(options,"Quiet signal · Keep volume low",NONE);
    menuItem(options,ref_route_note(),NONE);
    if(ref_waiting())return;
    if(mode&&!ref_capture()){
        menuItem(options,ref_confirmed()?(mode==REF_DIFFERENCE?"Original − Reference":mode==REF_PRO2?"Correction active":"Original at comparison level"):"Waiting for the selected pair and Live",NONE);
        if(useShort)menuItem(options,"Choose Off to allow the shortest route",NONE);
    }else if(!mode&&can)menuItem(options,"The shortest route skips correction",NONE);
}
static void ref_choose(int op){
    if(op==EQ_OFF){ref_end();lower_reset();return;}
    if(latency_running())latency_drain();
    if(!ref_can_switch())return;
    unsigned mode=op==EQ_DIFFERENCE?(ref_selection()==REF_DIFFERENCE?refSide:REF_DIFFERENCE):compare_choice(refSide,op);
    off_t pair=refPanel.slot&~(off_t)3;
    if(!pair){
        if(op!=EQ_ON)return;
        static bool ready;
        if(!ready)ready=load_audio();
        if(!ready||!(pair=ref_pair(destination()))){
            dialog("Choose your AirPods Pro 2","Select the stereo AirPods in Mac Sound, then try again.",NULL);
            return;
        }
        bool direct=latency_running();
        if(!dialog(direct?"Leave the shortest route?":"Use Studio Reference?",
           "The experimental shortest route skips EQ. Studio Reference uses standard audio, which can add latency. Game Mode stays available. Choose Off to restore automatic routing.\n\nReference and Hear Original play about 4.6 dB quieter to prevent EQ peaks from clipping. Turn down before switching Off or recording.\n\nConfirm you’re using AirPods Pro 2 with Noise Cancellation and other EQ off. Start at low volume. Changing routes may briefly interrupt Live.",
           direct?"Switch to Standard Audio":"Use Studio Reference"))return;
        if(latency_running())latency_drain();
        if(!ref_can_switch()){dialog("Audio route changed","Let the switch or recording finish before trying again.",NULL);return;}
        if(pair!=ref_pair(destination())){dialog("Output changed","Select the original pair and try again.",NULL);return;}
    }
    if(!ref_request(pair,mode)){dialog("Couldn’t start Studio Reference","Check the monitor setup and reopen Headphone Relay.",NULL);return;}

}
static void ref_button(bool on,bool wait){
    if(!refButton)return;
    unsigned mode=ref_selection();
    bool show=on&&live_route(),can=show&&!wait&&ref_can_switch();
    BOOL(refButton,"setHidden:",!show);
    BOOL(refButton,"setEnabled:",can);
    NUM(refButton,"setTag:",mode?compare_action(refSide):EQ_ON);
    SET(refButton,"setTitle:",str(!mode?"Studio Reference…":refSide==REF_PRO2?"Hear Original":"Hear Reference"));
    SET(refButton,"setToolTip:",str(!mode?"Choose AirPods Pro 2 for this session":"Switch the comparison side and leave Difference"));
    if(!differenceButton)return;
    BOOL(differenceButton,"setHidden:",!show||!mode);
    BOOL(differenceButton,"setEnabled:",can&&mode);
    SET(differenceButton,"setTitle:",str(mode==REF_DIFFERENCE?"End Difference":"Hear Difference"));
    SET(differenceButton,"setToolTip:",str(mode==REF_DIFFERENCE?"Return to the previous side at full comparison level":"Original minus Reference. Keep volume low."));
}
