#pragma once
#include "automatic.h"
static Opportunity opportunity;
static double nextObservation;
static void automatic_reset(void){opportunity=(Opportunity){0};}
static bool automatic_due(void){
    struct timespec clock;
    if(clock_gettime(CLOCK_MONOTONIC,&clock))return false;
    double now=clock.tv_sec+clock.tv_nsec*1.e-9;
    if(now<nextObservation)return false;
    /* Allow an idle panel to be coalesced up to one monitor heartbeat.
       Longer stalls need fresh playback. Do not disable App Nap. */
    if(nextObservation&&now-nextObservation>6.)automatic_reset();
    nextObservation=now+.25;
    char path[PATH_MAX],data[1024];double age;OutputReport r;
    if(snprintf(path,sizeof path,"%slive-airpods-monitor.state",scratch)>=sizeof path||
       !auto_read(path,data,sizeof data,&age)||!auto_parse(data,&r)||
       (r.warm&&age>3.)||kill(r.pid,0)){
        automatic_reset();return false;
    }
    return auto_step(&opportunity,r,now);
}
