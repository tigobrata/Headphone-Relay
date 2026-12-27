#pragma once
#define BUS_ID "local.headphonerelay.universal.output"
static U find_bus(void){
    U devs[128],n=ids(SYSTEM,'dev#',GLOBAL,devs,128);char name[256];
    for(U i=0;i<n;i++)if(strprop(devs[i],'uid ',name,sizeof name)&&!strcmp(name,BUS_ID))return devs[i];
    return 0;
}
static bool private_bus(U bus,U bh){
    U members[16],streams[16];
    return bus&&bh&&bus!=integer(SYSTEM,'dOut')&&bus!=integer(SYSTEM,'dIn ')&&bus!=integer(SYSTEM,'sOut')&&
        integer(bus,'tran')=='grup'&&ids(bus,'agrp',GLOBAL,members,16)==1&&members[0]==bh&&
        ids(bus,'stm#',INPUT,streams,16)==0&&stereo(bus,OUTPUT);
}
enum { FREE, LIVE, BUSY, UNSAFE };
/* Some audio drivers expose the aggregate, others only its underlying member.
   A running, output-only aggregate is mandatory either way. BlackHole alone
   is never evidence that this app selected the relay. Reject shared inputs. */
static bool uses_output(U process,U member,U bus){
    U devs[128],n=ids(process,'pdv#',OUTPUT,devs,128);
    for(U k=0;k<n;k++)if(devs[k]==member||(bus&&devs[k]==bus))return true;
    return false;
}
static int source_owner(U dev,char owner[static 256],U *pid){
    owner[0]=0;*pid=0;
    if(!dev||integer(SYSTEM,'dIn ')==dev||integer(SYSTEM,'dOut')==dev||integer(SYSTEM,'sOut')==dev
        ||!integer(dev,'livn')||!stereo(dev,INPUT)||!(rate(dev)==48000||rate(dev)==44100))return UNSAFE;
    U bus=find_bus();
    if(bus&&(bus==integer(SYSTEM,'dOut')||bus==integer(SYSTEM,'dIn ')||bus==integer(SYSTEM,'sOut')))return UNSAFE;
    U ps[512],n=ids(SYSTEM,'prs#',GLOBAL,ps,512);
    if(!n)return UNSAFE;
    for(U j=0;j<n;j++){
        U q=ps[j],p=integer(q,'ppid');if(p==(U)getpid())continue;
        if(!integer(q,'piro')||!uses_output(q,dev,bus))continue;
        char bid[256];
        if(p<2||!strprop(q,'pbid',bid,sizeof bid)||!bid[0]||!source_allowed(bid)||(owner[0]&&strcmp(owner,bid))){
            owner[0]=0;*pid=0;return BUSY;
        }
        if(!owner[0]){strlcpy(owner,bid,256);*pid=p;}
    }
    if(!owner[0])return FREE;
    if(!private_bus(bus,dev)||!integer(bus,'gone')){
        owner[0]=0;*pid=0;return BUSY;
    }
    return LIVE;
}
static int source_state(U dev){char owner[256];U pid;return source_owner(dev,owner,&pid);}

/* A foreground window can extend a session only while its application
   still owns this output. No window titles or screen content are read. */
static bool focused_source(U bh,int pid){
    if(pid<=1)return false;
    char owner[256];U first;
    refresh_source_choice();
    if(source_owner(bh,owner,&first)!=LIVE)return false;
    if(first==(U)pid)return true;
    U ps[512],count=ids(SYSTEM,'prs#',GLOBAL,ps,512),bus=find_bus();
    for(U i=0;i<count;i++){
        U q=ps[i];char bundle[256];
        if(integer(q,'ppid')==(U)pid&&integer(q,'piro')&&uses_output(q,bh,bus)&&
           strprop(q,'pbid',bundle,sizeof bundle)&&!strcmp(bundle,owner))return true;
    }
    return false;
}
