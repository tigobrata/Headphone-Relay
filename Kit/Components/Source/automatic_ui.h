#pragma once
#include "automatic.h"
static Opportunity opportunity;
static double nextObservation;
static void automatic_reset(void){opportunity=(Opportunity){0};}
/* Shorten only the last idle wait of a qualified edit. Keep the existing
   monitor checks and re-read the status at the full monotonic deadline.
   Neither a coalesced wake nor a UI event can authorize a switch. */
static double automatic_wait(double idle){
    if(!opportunity.played||!opportunity.quiet)return idle;
    struct timespec clock;
    if(clock_gettime(CLOCK_MONOTONIC,&clock))return idle;
    double now=clock.tv_sec+clock.tv_nsec*1.e-9;
    return auto_panel_wait(&opportunity,now,idle);
}
static bool automatic_due(void){
    struct timespec clock;
    if(clock_gettime(CLOCK_MONOTONIC,&clock))return false;
    double now=clock.tv_sec+clock.tv_nsec*1.e-9;
    bool atDeadline=opportunity.played&&opportunity.quiet&&
        now-opportunity.quiet>=AUTO_CONFIRM_SECONDS;
    if(now<nextObservation&&!atDeadline)return false;
    /* Allow an idle panel to be coalesced up to one monitor heartbeat.
       Longer stalls need fresh playback. Do not disable App Nap. */
    if(nextObservation&&now-nextObservation>6.)automatic_reset();
    nextObservation=now+.25;
    char path[PATH_MAX],data[1024];double age;OutputReport r;
    if(snprintf(path,sizeof path,"%slive-airpods-monitor.state",scratch)>=sizeof path||
       !auto_read(path,data,sizeof data,&age)||!auto_observe(data,&r)||
       kill(r.pid,0)){
        automatic_reset();return false;
    }
    if(r.warm&&age>3.){
        /* An unchanged pause can outlive the 3 s trigger window. Preserve
           only an already observed first phrase until the next report.
           A late report never starts, completes or extends a switch. */
        OutputReport last=opportunity.last;
        if(!opportunity.played&&(opportunity.heard||opportunity.bursts)&&last.warm&&same_output(last,r)&&
           r.seq==last.seq&&r.blocks==last.blocks&&r.phrase==last.phrase&&
           r.priorBeat==last.priorBeat&&r.bursts==last.bursts&&now>=opportunity.heardAt&&
           now-opportunity.heardAt<=PHRASE_GAP)return false;
        automatic_reset();return false;
    }
    return auto_step(&opportunity,r,now);
}
