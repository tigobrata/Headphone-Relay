#pragma once
#include "reference_link.h"
/* The control thread owns the link. Audio sees just two lock-free
   integer registers. The DSP state is reset only with the stream stopped. */
static RefLink refSink=REF_LINK_INIT;
static RefDSP refDSP;
static _Atomic unsigned refWanted,refRendered;
_Static_assert(ATOMIC_INT_LOCK_FREE==2,"Reference needs lock-free integers");
static off_t refSinkPair;
static char refDir[PATH_MAX];
static void ref_disconnect(void){
    ref_close(&refSink);refSinkPair=0;refWanted=refRendered=REF_OFF;
}
static void ref_poll(U dev,bool capture,bool initial){
    unsigned want=REF_OFF;
    if(!capture&&dev&&ref_open(&refSink,refDir,false)){
        off_t request=ref_read(&refSink,false);
        if(request){
            if(!refSinkPair)refSinkPair=ref_pair(dev);
            want=ref_match(request,refSinkPair);
        }
        if(!ref_publish(&refSink,true,(!initial&&want&&refRendered==want)?refSinkPair+want:0))want=0;
        if(!request)ref_close(&refSink);
    }else ref_close(&refSink);
    refWanted=want;
    if(initial){refRendered=0;ref_init(&refDSP,outHz,want);}
}
