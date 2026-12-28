/* Switch.command returns one verified snapshot under the same ownership
   rules used for On and Off. A mode alone never proves a route or signal. */
#pragma once
static bool integrated,useShort,universal;
static int operatingMode;
static bool live_files(void){
    return present(RELAY "installed-by-live-airpods")||present(RELAY "Paused.plist")||
           present(AGENT "stereo.plist")||present(RELAY "Live AirPods.app");
}
static bool installed(void){
    return live_files()||present(ADDON "receipts")||present(AGENT "game-mode.plist");
}
static bool live_route(void){return integrated&&operatingMode!=ALL_APPS;}
static bool is_mode(int op){return op==AUTOMATIC||op==LIVE_ONLY||op==ALL_APPS;}
static bool is_setup(int op){return op==NATIVE||op==SETUP||op==ADD_LIVE||op==ADD_ONLY;}
static enum Status read_status(int rc,const char *line){
    operatingMode=NONE;integrated=universal=useShort=false;
    if(rc)return rc==3?DIRECT:rc==4?INCOMPLETE:ERROR_STATE;
    static const struct {const char *name;int mode;bool live;} configs[]={
        {"automatic native",AUTOMATIC,false},{"automatic live",AUTOMATIC,true},
        {"ableton live",LIVE_ONLY,true},{"universal live",ALL_APPS,true},
        {"universal native",ALL_APPS,false}
    };
    bool on=!strncmp(line,"on ",3);
    if(!on&&strncmp(line,"off ",4))return ERROR_STATE;
    for(size_t i=0;i<sizeof configs/sizeof *configs;i++){
        if(strcmp(line+(on?3:4),configs[i].name))continue;
        operatingMode=configs[i].mode;
        integrated=configs[i].live;
        useShort=integrated&&operatingMode==AUTOMATIC;
        universal=operatingMode!=LIVE_ONLY;
        return on?READY:STOPPED;
    }
    return ERROR_STATE;
}
static bool on_handoff(void){
    char p[PATH_MAX];struct stat st;
    return scratch[0]!='/'||snprintf(p,sizeof p,"%slive-airpods-monitor.pause",scratch)>=(int)sizeof p||
        !lstat(p,&st)||errno!=ENOENT;
}
static bool automatic_allowed(void){
    return useShort&&state==READY&&!busy()&&!quitting&&!switching&&!after_lower&&!requested&&!latency_running();
}
/* Reacquire on login, resume or observer restart. Release the live lock
   immediately on loss of readiness. A saved option is never proof of a signal. */
static double retryAt;
static void sync_universal(double now){
    bool suspending=job==OFF||job==HANDOFF||job==REMOVE||job==RESET||job==RESET_NATIVE||job==LIVE_ONLY||job==NATIVE||job==ADD_ONLY||job==SETUP;
    if(!universal||state!=READY||quitting||switching||(after_lower&&after_lower!=ALL_APPS)||suspending||on_handoff()){
        manual_disable();retryAt=0;return;
    }
    if(!manual_enabled()&&now>=retryAt){
        retryAt=manual_enable()?0:now+1.;
    }
}
