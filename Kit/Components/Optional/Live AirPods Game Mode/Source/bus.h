/* Persistent output-only stacked device, containing just BlackHole 2ch. */
#pragma once
#include "audio.h"
#define BUS_ID "local.live-airpods-stereo.bus"
static U find_bus(void){
    U devs[128],n=ids(SYSTEM,'dev#',GLOBAL,devs,128);char name[256];
    for(U i=0;i<n;i++)if(strprop(devs[i],'uid ',name,sizeof name)&&!strcmp(name,BUS_ID))return devs[i];
    return 0;
}
static bool private_bus(U bus,U bh){
    U members[16],streams[16];
    return bus&&bh&&integer(bus,'tran')=='grup'&&ids(bus,'agrp',GLOBAL,members,16)==1&&members[0]==bh&&
        ids(bus,'stm#',INPUT,streams,16)==0&&stereo(bus,OUTPUT);
}
