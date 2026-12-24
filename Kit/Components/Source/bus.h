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
static int removal_check(void){
    U bus=find_bus(),bh=source_device();
    if(!bus)return 0;
    if(integer(bus,'gone')||integer(SYSTEM,'dOut')==bus||integer(SYSTEM,'dIn ')==bus||integer(SYSTEM,'sOut')==bus)return 10;
    if(!bh||!private_bus(bus,bh)||integer(SYSTEM,'dIn ')==bh||integer(SYSTEM,'dOut')==bh||integer(SYSTEM,'sOut')==bh)return 9;
    return 0;
}
static int manage_bus(bool remove){
    if(remove){int status=removal_check();if(status)return status;}
    U bh=source_device(),bus=find_bus();
    if(remove&&!bus)return 0;
    if(!bh||bh==integer(SYSTEM,'dOut')||bh==integer(SYSTEM,'dIn ')||bh==integer(SYSTEM,'sOut'))return 9;
    void *cf=dlopen("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation",RTLD_NOW);
    void *ca=dlopen("/System/Library/Frameworks/CoreAudio.framework/CoreAudio",RTLD_NOW);
    if(!cf||!ca)return 8;
    Status (*destroy)(U)=dlsym(ca,"AudioHardwareDestroyAggregateDevice");
    if(!destroy)return 8;
    if(bus){
        if(!private_bus(bus,bh))return 8;
        if(!remove){puts("Live AirPods stereo output is ready.");return 0;}
        if(integer(bus,'gone')||integer(SYSTEM,'dOut')==bus||integer(SYSTEM,'sOut')==bus){
            fputs("The Live AirPods device is in use. Change Live's output first.\n",stderr);return 10;
        }
        return destroy(bus)?11:0;
    }
    U all[128],n=ids(SYSTEM,'dev#',GLOBAL,all,128);char name[256];
    for(U i=0;i<n;i++)if(strprop(all[i],'lnam',name,sizeof name)&&!strcmp(name,"Live AirPods"))return 12;
    static const char xml[]="<plist version=\"1.0\"><dict>"
      "<key>name</key><string>Live AirPods</string><key>uid</key><string>" BUS_ID "</string>"
      "<key>private</key><integer>0</integer><key>stacked</key><integer>1</integer>"
      "<key>master</key><string>BlackHole2ch_UID</string><key>subdevices</key><array>"
      "<dict><key>uid</key><string>BlackHole2ch_UID</string><key>channels-in</key><integer>0</integer>"
      "<key>channels-out</key><integer>2</integer></dict></array></dict></plist>";
    void *(*makeData)(void*,const void*,long)=dlsym(cf,"CFDataCreate");
    void *(*parse)(void*,const void*,unsigned long,void*,void*)=dlsym(cf,"CFPropertyListCreateWithData");
    Status (*create)(const void*,U*)=dlsym(ca,"AudioHardwareCreateAggregateDevice");
    if(!makeData||!parse||!create)return 8;
    void *data=makeData(NULL,xml,sizeof xml-1);
    void *props=data?parse(NULL,data,0,NULL,NULL):NULL;
    if(data)CFRelease(data);
    if(!props)return 8;
    int rc=create(props,&bus);CFRelease(props);
    if(rc||!bus)return 8;
    for(int i=0;i<30;i++){
        usleep(100000);
        if(private_bus(bus,bh)){puts("Created Live AirPods with BlackHole 2ch only.");return 0;}
    }
    if(!integer(bus,'gone'))destroy(bus);
    return 9;
}
