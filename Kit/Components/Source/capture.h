/* Process and device activity only. No permission prompts, recordings,
   enumeration of windows, or access to the contents of a tap. */
#pragma once
#include "audio.h"
static bool risky_source(bool running,bool internal,const char *id,bool tapOnly,bool virtualReader){
    if(!running||internal)return false;
    return !strcmp(id,"com.apple.replayd")||tapOnly||virtualReader;
}
/* Live may open the source in both directions. Its own duplex handle
   still blocks route changes, but cannot read EQ applied at the AirPods
   sink. Check all remaining readers before allowing sink correction. */
static bool scan_capture(U bh,pid_t reader,bool *blockReference){
    bool seen=false;
    U procs[512],count=ids(SYSTEM,'prs#',GLOBAL,procs,512);
    for(U i=0;i<count;i++){
        U proc=procs[i];
        if(!integer(proc,'piri'))continue;
        U pid=integer(proc,'ppid');
        if(pid==(U)getpid()||(reader>1&&pid==(U)reader))continue;
        char id[256]={0};strprop(proc,'pbid',id,sizeof id);
        U devs[64],n=ids(proc,'pdv#',INPUT,devs,64);
        bool hasTap=false,readsVirtual=false;
        for(U j=0;j<n;j++){
            U d=devs[j],taps[32];
            if(bh&&d==bh)readsVirtual=true;
            if(integer(d,'tran')=='grup'&&ids(d,'atap',GLOBAL,taps,32)>0)hasTap=true;
        }
        if(!risky_source(true,false,id,hasTap,readsVirtual))continue;
        seen=true;
        if(!blockReference)return true;
        if(readsVirtual&&!hasTap&&n==1&&!strcmp(id,"com.ableton.live")&&
           integer(proc,'piro')&&targets(proc,bh,OUTPUT))continue;
        *blockReference=true;
        return true;
    }
    if(blockReference)*blockReference=!count;
    return seen;
}
static bool other_capture(U bh,pid_t reader){
    return scan_capture(bh,reader,NULL);
}
