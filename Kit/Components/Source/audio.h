/* Public Core Audio C interfaces. Use only a specific virtual source and a stereo Bluetooth sink. */
#pragma once
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
#include <unistd.h>
#include <signal.h>
#include <stdatomic.h>
#include <math.h>
#include <time.h>
#include <dlfcn.h>
#include <pthread.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <errno.h>
#include <limits.h>
typedef uint32_t U;
typedef uint64_t Q;
typedef int32_t Status;
typedef struct {U key,scope,element;} Address;
typedef struct {U channels,bytes;void *data;} AudioBuffer;
typedef struct {U n;AudioBuffer b[1];} Buffers;
typedef struct {double sampleTime; Q hostTime;} StampHead;
typedef struct {double rate;U id,flags,packetBytes,framesPerPacket,frameBytes,channels,bits,reserved;} Format;
typedef Status (*IOProc)(U,const StampHead*,const Buffers*,const StampHead*,Buffers*,const StampHead*,void*);
typedef Status (*Listener)(U,U,const Address*,void*);
#define GLOBAL 'glob'
#define INPUT 'inpt'
#define OUTPUT 'outp'
#define SYSTEM 1
#define API(ret,name,...) static ret (*name)(__VA_ARGS__)
API(Status,AudioObjectGetPropertyData,U,const Address*,U,const void*,U*,void*);
API(Status,AudioObjectGetPropertyDataSize,U,const Address*,U,const void*,U*);
API(Status,AudioObjectSetPropertyData,U,const Address*,U,const void*,U,const void*);
API(Status,AudioObjectAddPropertyListener,U,const Address*,Listener,void*);
API(Status,AudioObjectRemovePropertyListener,U,const Address*,Listener,void*);
API(Status,AudioDeviceCreateIOProcID,U,IOProc,void*,void**);
API(Status,AudioDeviceDestroyIOProcID,U,void*);
API(Status,AudioDeviceStart,U,void*);
API(Status,AudioDeviceStop,U,void*);
API(unsigned char,CFStringGetCString,const void*,char*,long,U);
API(void,CFRelease,const void*);
static bool load_audio(void) {
    void *cf=dlopen("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation",RTLD_NOW);
    void *ca=dlopen("/System/Library/Frameworks/CoreAudio.framework/CoreAudio",RTLD_NOW);
    if(!ca||!cf)return false;
#define LOAD(f,n) if(!(n=dlsym(f,#n)))return false
    LOAD(ca,AudioObjectGetPropertyData);LOAD(ca,AudioObjectGetPropertyDataSize);
    LOAD(ca,AudioObjectSetPropertyData);
    LOAD(ca,AudioObjectAddPropertyListener);LOAD(ca,AudioObjectRemovePropertyListener);
    LOAD(ca,AudioDeviceCreateIOProcID);LOAD(ca,AudioDeviceDestroyIOProcID);
    LOAD(ca,AudioDeviceStart);LOAD(ca,AudioDeviceStop);
    LOAD(cf,CFStringGetCString);LOAD(cf,CFRelease);
#undef LOAD
    return true;
}
static U get(U obj,U key,U scope,void *buf,U bytes){
    Address a={key,scope,0};
    if(!obj||AudioObjectGetPropertyData(obj,&a,0,NULL,&bytes,buf))return 0;
    return bytes;
}
static U ids(U obj,U prop,U scope,U *buf,U capacity){
    Address a={prop,scope,0};U len=0;
    if(!obj||AudioObjectGetPropertyDataSize(obj,&a,0,NULL,&len)||len>capacity*4||!len)return 0;
    return get(obj,prop,scope,buf,len)/4;
}
static U integer(U obj,U k){U v=0;get(obj,k,GLOBAL,&v,4);return v;}
static U scoped(U obj,U k,U s){U v=0;get(obj,k,s,&v,4);return v;}
static double rate(U obj){double v=0;get(obj,'nsrt',GLOBAL,&v,8);return v;}
static bool strprop(U obj,U k,char *buf,size_t n){
    void *s=NULL;buf[0]=0;
    if(!get(obj,k,GLOBAL,&s,sizeof s)||!s)return false;
    bool ok=CFStringGetCString(s,buf,(long)n,0x08000100);
    CFRelease(s);return ok;
}
static bool stereo(U dev,U scope){
    U streams[8]={0};Format f={0};
    if(ids(dev,'stm#',scope,streams,8)!=1)return false;
    return get(streams[0],'sfmt',GLOBAL,&f,sizeof f)==sizeof f &&
           f.id=='lpcm'&&(f.flags&1)&&!(f.flags&32)&&f.frameBytes==8&&f.bits==32&&f.channels==2;
}
static U source_device(void){
    U objs[128];U n=ids(SYSTEM,'dev#',GLOBAL,objs,128);char uid[256];
    for(U i=0;i<n;i++)if(integer(objs[i],'tran')=='virt'&&strprop(objs[i],'uid ',uid,sizeof uid)&&!strcmp(uid,"BlackHole2ch_UID"))return objs[i];
    return 0;
}
static bool eligible(U dev){
    char label[512];U streams[8];
    return dev&&integer(dev,'tran')=='blue'&&integer(dev,'livn')&&strprop(dev,'lnam',label,sizeof label)&&
        strcasestr(label,"AirPods")&&stereo(dev,OUTPUT)&&!ids(dev,'stm#',INPUT,streams,8)&&
        (rate(dev)==48000||rate(dev)==44100);
}
static U destination(void){
    U dev=integer(SYSTEM,'dOut');return eligible(dev)?dev:0;
}
static bool targets(U proc,U dev,U scope){
    U devs[128],n=ids(proc,'pdv#',scope,devs,128);
    for(U j=0;j<n;j++)if(devs[j]==dev)return true;
    return false;
}
enum { FREE, LIVE, BUSY, UNSAFE };
static int source_state(U dev){
    if(!dev||integer(SYSTEM,'dIn ')==dev||integer(SYSTEM,'dOut')==dev||integer(SYSTEM,'sOut')==dev
        ||!integer(dev,'livn')||!stereo(dev,INPUT)||!(rate(dev)==48000||rate(dev)==44100))return UNSAFE;
    U ps[512],n=ids(SYSTEM,'prs#',GLOBAL,ps,512);
    if(!n)return UNSAFE;
    bool live=false;
    for(U j=0;j<n;j++){
        U q=ps[j];if(integer(q,'ppid')==(U)getpid())continue;
        if(!integer(q,'piro')||!targets(q,dev,OUTPUT))continue;
        char bid[256];
        if(!strprop(q,'pbid',bid,sizeof bid)||strcmp(bid,"com.ableton.live"))return BUSY;
        live=true;
    }
    return live?LIVE:FREE;
}
typedef struct {U dev;void *tag;} Client;
/* A failed/cancelled registration is still owned until Core Audio
   acknowledges destruction. The monitor must not reset its timing,
   unmap shared samples or open a replacement if cleanup is uncertain. */
static void discard_registration(U dev,void *tag){
    if(AudioDeviceDestroyIOProcID(dev,tag))_exit(75);
}
static Status start(Client *c,U dev,IOProc fn){
    if(!dev||c->dev)return -1;
    void *tag=NULL;Status s=AudioDeviceCreateIOProcID(dev,fn,NULL,&tag);
    if(s)return s;
    if(integer(dev,'tran')=='virt'){
        /* Keep the virtual reader input-only. A duplex client may be
           classified as a high priority communication session on macOS. */
        struct{void *tag; U streams,on;} usage={tag,1,0};
        Address addr={'suse',OUTPUT,0};
        s=AudioObjectSetPropertyData(dev,&addr,0,NULL,sizeof usage,&usage);
        if(s){discard_registration(dev,tag);return s;}
    }
    s=AudioDeviceStart(dev,tag);
    if(s){discard_registration(dev,tag);return s;}
    *c=(Client){dev,tag};return 0;
}
static bool stop_client(Client *c){
    if(!c->dev)return true;
    Status stopped=AudioDeviceStop(c->dev,c->tag);
    Status removed=AudioDeviceDestroyIOProcID(c->dev,c->tag);
    *c=(Client){0};
    return !stopped&&!removed;
}
static Q nanos(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (Q)t.tv_sec*1000000000+t.tv_nsec;}
static bool valid(const Buffers *a){
    return a&&a->n==1&&a->b[0].channels==2&&a->b[0].data&&a->b[0].bytes&&a->b[0].bytes<=65536&&!(a->b[0].bytes%8);
}
static void silence(Buffers *a){if(valid(a))memset(a->b[0].data,0,a->b[0].bytes);}
#define CALLBACK(name) Status name(U dev,const StampHead *now,const Buffers *in,const StampHead *it,Buffers *out,const StampHead *ot,void *unused)
