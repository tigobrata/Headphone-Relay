/* No processes, device I/O, or real playback. Exercise the exact statefile
   parser and trigger with controlled timestamps and the shipping cadence. */
#include "automatic.h"
#undef NDEBUG
#include <assert.h>

static OutputReport example(bool warm,unsigned seq,unsigned long long blocks){
    char s[768];
    snprintf(s,sizeof s,
       "120 playing\nsource=64 output=115 keep=115 inputBlocks=1207 outputBlocks=%llu underruns=0 "
       "inputFrames=512 outputFrames=512 queued=1024 outputEstimateMs=192.00 sequence=%u "
       "realignments=7 warm=%d openings=1 missingFrames=0 longestShort=0 shared=1 sourceLate=0 sinkLate=0 capture=0\n",
       blocks,seq,warm);
    OutputReport r;
    assert(auto_parse(s,&r)&&r.warm==warm&&r.seq==seq&&r.blocks==blocks);
    char *bad=strstr(s,"capture=0");bad[8]='1';assert(!auto_parse(s,&r));bad[8]='0';
    bad=strstr(s,"inputFrames=512");bad[12]='2';assert(!auto_parse(s,&r));bad[12]='5';
    bad=strstr(s,"underruns=0");bad[10]='1';assert(!auto_parse(s,&r));bad[10]='0';
    assert(auto_parse(s,&r));return r;
}
/* A quiet edge from a newer monitor, carrying tenths of audio in its phrase.
   Capture still fails. On a playing report, or out of range, it reads 0. */
static OutputReport phrased(unsigned seq,unsigned long long blocks,unsigned tenths){
    char s[768];
    snprintf(s,sizeof s,
       "120 playing\nsource=64 output=115 keep=115 inputBlocks=1207 outputBlocks=%llu underruns=0 "
       "inputFrames=512 outputFrames=512 queued=1024 outputEstimateMs=192.00 sequence=%u "
       "realignments=7 warm=1 openings=1 missingFrames=0 longestShort=0 shared=1 sourceLate=0 sinkLate=0 "
       "priorBeat=0 phrase=%u capture=0\n",blocks,seq,tenths);
    OutputReport r;
    char *bad=strstr(s,"capture=0");bad[8]='1';assert(!auto_parse(s,&r));bad[8]='0';
    bad=strstr(s,"warm=1");bad[5]='0';assert(auto_parse(s,&r)&&!r.warm&&!r.phrase);bad[5]='1';
    assert(auto_parse(s,&r)&&r.warm&&r.seq==seq&&r.blocks==blocks&&r.phrase==(tenths>=14&&tenths<=50?tenths:0));
    return r;
}
/* Panel polls every 0.38 s through the 37.5 repro at 48 kHz / 512: phrase
   one from 0 s to its quiet edge at 4.32 s, a focused pause, phrase two for
   4.32 s, then quiet. Returns the number of attempts. */
static int audition(OutputReport p1,OutputReport q1,OutputReport p2,OutputReport q2,double pause){
    Opportunity o={0};int starts=0;
    for(int k=0;k<50;k++){
        double t=.1+.38*k;
        starts+=auto_step(&o,t<4.32?p1:t<4.32+pause?q1:t<8.64+pause?p2:q2,t);
    }
    return starts;
}
static Opportunity playing(void){
    Opportunity o={0};
    assert(!auto_step(&o,example(false,1,16),1));
    assert(!auto_step(&o,example(false,2,488),6));
    assert(o.played);return o;
}
/* The same opening with cumulative startup counts. tail runs from priorBeat=
   up to capture=0, where a newer monitor puts its startup evidence. */
static char line[768];
static const char *startup(bool warm,unsigned seq,unsigned long long blocks,
                           unsigned reads,unsigned frames,unsigned longest,const char *tail){
    snprintf(line,sizeof line,
       "120 playing\nsource=64 output=115 keep=115 inputBlocks=%llu outputBlocks=%llu underruns=%u "
       "inputFrames=512 outputFrames=512 queued=1024 outputEstimateMs=192.00 sequence=%u "
       "realignments=7 warm=%d openings=1 missingFrames=%u longestShort=%u shared=1 sourceLate=0 sinkLate=0 "
       "%s capture=0\n",blocks+800,blocks,reads,seq,warm,frames,longest,tail);
    return line;
}
/* Ten startup misses with qualified evidence. The same counts without it,
   as every older monitor wrote them, never parse. */
static OutputReport recovered(bool warm,unsigned seq,unsigned long long blocks){
    OutputReport r;
    assert(auto_parse(startup(warm,seq,blocks,10,1117,221,"priorBeat=0 recovered=10/1117/221"),&r));
    assert(r.recovered&&r.warm==warm&&r.seq==seq&&r.blocks==blocks&&!r.priorBeat&&!r.phrase);
    OutputReport seen;
    assert(auto_observe(line,&seen)&&seen.recovered);
    assert(!auto_parse(startup(warm,seq,blocks,10,1117,221,"priorBeat=0"),&seen));
    assert(!auto_observe(line,&seen));
    return r;
}
static void separated_groups(void){
    OutputReport a=example(false,1,1),b=example(false,3,697),q1,q2,bad;
    const char *proof="priorBeat=0 bursts=1";
    assert(auto_parse(startup(true,2,405,0,0,0,proof),&q1)&&q1.bursts&&!q1.phrase);
    assert(auto_observe(startup(true,4,1102,0,0,0,proof),&q2)&&q2.bursts);
    assert(audition(a,q1,b,q2,3.12)==1);
    assert(!audition(a,q1,b,q2,9.5));
    assert(!audition(a,q1,b,phrased(4,1102,18),3.12));
    assert(!audition(a,phrased(2,405,18),b,q2,3.12));
    assert(!audition(a,q1,b,example(true,4,1102),3.12));
    assert(!audition(a,q1,example(false,4,697),q2,3.12));
    assert(!continuing_silence(q1,example(true,2,405)));
    assert(!continuing_silence(example(true,1,12),q1));
    assert(continuing_silence(q1,example(true,3,875)));
    assert(!auto_parse(startup(false,2,405,0,0,0,proof),&bad));
    assert(!auto_parse(startup(true,2,405,1,12,12,proof),&bad));
    const char *invalid[]={"priorBeat=1 bursts=1","priorBeat=0 bursts=10","bursts=1",
        "priorBeat=0 bursts=1 bursts=1","priorBeat=0 bursts=1 capture=1",
        "priorBeat=0 bursts=1 phrase=17","priorBeat=0 phrase=19 bursts=1",
        "priorBeat=0 recovered=1/10/10 bursts=1","priorBeat=0 bursts=1 warm=0"};
    for(size_t i=0;i<sizeof invalid/sizeof *invalid;i++)
        assert(!auto_observe(startup(true,2,405,0,0,0,invalid[i]),&bad));
}
int main(void){
    separated_groups();
    /* 380 ms polling would otherwise round 1.2 s up to 1.52 s. A near
       deadline schedules a fresh observation, without skipping any check. */
    Opportunity wait=playing();
    assert(auto_panel_wait(&wait,6,.38)==.38);
    OutputReport quietReport=example(true,3,804);
    assert(!auto_step(&wait,quietReport,8));
    assert(auto_panel_wait(&wait,7.99,.38)==.38);
    assert(auto_panel_wait(&wait,8.76,.38)==.38);
    double delay=auto_panel_wait(&wait,9.14,.38);
    assert(delay>.05999&&delay<.06001);
    assert(auto_panel_wait(&wait,9.199,.38)==.002);
    assert(!auto_step(&wait,quietReport,9.199));
    assert(auto_step(&wait,quietReport,9.201));
    assert(auto_panel_wait(&wait,9.202,.38)==.38);
    OutputReport r={0};
    assert(!auto_parse("120 idle, AirPods released\n",&r));
    assert(!auto_parse("120 recording direct\n",&r));
    assert(!auto_parse("120 playing\nsource=64 output=115 keep=115\n",&r));
    /* The monitor can publish before Core Audio delivers the first callback.
       The launcher may observe this edge. It cannot authorize a switch. */
    const char *fresh="120 playing\nsource=64 output=115 keep=115 inputBlocks=1207 outputBlocks=0 underruns=0 "
       "inputFrames=512 outputFrames=0 queued=0 outputEstimateMs=0.00 sequence=1 "
       "realignments=0 warm=0 openings=1 missingFrames=0 longestShort=0 shared=1 sourceLate=0 sinkLate=0 capture=0\n";
    assert(!auto_parse(fresh,&r));
    assert(auto_observe(fresh,&r));
    Opportunity start={0};
    assert(!auto_step(&start,r,1)&&!auto_step(&start,r,5.9)&&!start.played);
    assert(!auto_step(&start,example(false,2,472),6.1)&&start.played);
    assert(!auto_step(&start,example(true,3,596),7.4));
    assert(auto_step(&start,example(true,3,596),8.7));
    const char *invalid[]={"warm=","outputBlocks=","capture=","underruns=","missingFrames=","outputFrames="};
    for(size_t i=0;i<sizeof(invalid)/sizeof(*invalid);i++){
        char copy[768];strcpy(copy,fresh);
        strstr(copy,invalid[i])[strlen(invalid[i])]='1';
        assert(!auto_observe(copy,&r));
    }
    assert(auto_observe(fresh,&r));start=(Opportunity){0};
    assert(!auto_step(&start,r,1));
    assert(!auto_step(&start,example(true,2,600),7));
    assert(!auto_step(&start,example(true,2,600),9));
    assert(!start.played);
    OutputReport w=example(true,3,762);
    /* A skipped edge could conceal capture, resume, or a new pause. */
    for(unsigned gap=1;gap<=4;gap++){
        Opportunity skip=playing();
        assert(!auto_step(&skip,example(true,3+gap,762),9));
        assert(!auto_step(&skip,example(true,3+gap,762),11));
        skip=playing();
        assert(!auto_step(&skip,w,9));
        assert(!auto_step(&skip,example(true,4+gap,1240),11));
        assert(!auto_step(&skip,example(true,4+gap,1240),13));
    }
    /* One verified heartbeat immediately before quiet may be coalesced.
       A short delta, additional missed event, or missing proof cancels. */
    for(int k=0;k<6;k++){
        Opportunity trial=playing();
        OutputReport after=example(true,4,974);
        after.priorBeat=true;
        if(k==1)after.priorBeat=false;
        if(k==2)after.blocks=863;
        if(k==3)after.blocks=1100;
        if(k==4)after.seq++;
        if(k==5)after.opening++;
        assert(!auto_step(&trial,after,11.3));
        assert(auto_step(&trial,after,12.6)==(k==0));
    }
    Opportunity brief=playing();
    assert(!auto_step(&brief,w,9));
    assert(!auto_step(&brief,example(true,4,850),11));
    assert(!auto_step(&brief,example(true,4,850),13));
    assert(auto_observe(fresh,&r));brief=(Opportunity){0};
    assert(!auto_step(&brief,r,1));
    assert(!auto_step(&brief,example(false,2,8),6.1)&&!brief.played);
    Opportunity o={0};
    for(int i=1;i<=200;i++)assert(!auto_step(&o,w,i*.3)); /* silence */
    o=(Opportunity){0};
    assert(!auto_step(&o,example(false,1,2),1));
    assert(!auto_step(&o,example(true,2,240),3.4));
    assert(!auto_step(&o,example(true,2,240),5.4)); /* brief blip */
    for(int i=0;i<8;i++){
        o=playing();OutputReport bad=w;
        switch(i){
        case 0:bad.src++;break;
        case 1:bad.sink++;break;
        case 2:bad.pid++;break;
        case 3:bad.opening++;break;
        case 4:bad.blocks=100;break;
        case 5:bad.seq=2;break;
        case 6:bad.seq=1;break;
        case 7:bad.warm=false;break;
        }
        assert(!auto_step(&o,bad,9));assert(!auto_step(&o,bad,11));
    }
    o=playing();
    assert(!auto_step(&o,w,9)&&!auto_step(&o,w,10));
    assert(!auto_step(&o,example(false,4,865),10.05)); /* resumed */
    assert(!auto_step(&o,example(true,5,1090),12.5));
    assert(!auto_step(&o,example(true,5,1090),14));
    assert(continuing_silence(w,w));
    assert(continuing_silence(w,example(true,4,1231)));
    assert(!continuing_silence(w,example(true,5,1231)));
    assert(!continuing_silence(w,example(false,4,1231)));
    assert(!continuing_silence(w,example(true,4,789)));
    int trials=0;
    for(int i=0;i<1000;i++){
        o=playing();int starts=0;
        double step=.25+.00025*i;
        for(int j=0;j<75;j++)starts+=auto_step(&o,w,9+j*step);
        assert(starts==1);trials+=starts;
    }
    /* Two two-second phrases about 5.4 s apart: exactly one attempt, from
       the zero-block opening report or a 512-frame one, never a retry. */
    OutputReport zero,q1=phrased(2,405,20),p2=example(false,3,697),q2=phrased(4,1102,19);
    assert(auto_observe(fresh,&zero));
    assert(audition(zero,q1,p2,q2,3.12)==1);
    assert(audition(example(false,1,1),phrased(2,406,20),example(false,3,698),phrased(4,1103,19),3.12)==1);
    assert(audition(zero,phrased(2,405,15),p2,phrased(4,1102,15),3.12)==1);
    assert(!phrased(2,405,51).phrase&&!phrased(2,405,999).phrase);
    /* The heartbeat path is unchanged when evidence is present. */
    o=playing();
    assert(!auto_step(&o,phrased(3,762,40),9)&&auto_step(&o,phrased(3,762,40),10.3));
    /* Never from an older monitor, one phrase, taps, a blip, too little in
       total, a long pause, a missed report, another opening, output that
       stalled or ran implausibly long, or too little elapsed time. */
    OutputReport moved=p2;moved.opening++;
    assert(!audition(zero,example(true,2,405),p2,example(true,4,1102),3.12));
    assert(!audition(zero,q1,p2,example(true,4,1102),3.12));
    assert(!audition(zero,example(true,2,405),p2,q2,3.12));
    assert(!audition(zero,phrased(2,405,1),p2,phrased(4,1102,1),3.12));
    assert(!audition(zero,phrased(2,405,13),p2,q2,3.12));
    assert(!audition(zero,q1,p2,phrased(4,1102,13),3.12));
    assert(!audition(zero,phrased(2,405,14),p2,phrased(4,1102,15),3.12));
    assert(audition(zero,q1,p2,q2,4.3)==1);
    assert(!audition(zero,q1,p2,q2,9.5));
    assert(!audition(zero,q1,example(false,4,697),phrased(5,1102,19),3.12));
    assert(!audition(zero,q1,moved,q2,3.12));
    assert(!audition(zero,q1,example(false,3,405),phrased(4,810,19),3.12));
    assert(!audition(zero,phrased(2,319,20),p2,q2,3.12));
    assert(!audition(zero,q1,p2,phrased(4,1016,19),3.12));
    assert(!audition(zero,q1,p2,phrased(4,1298,19),3.12));
    o=(Opportunity){0};assert(!auto_step(&o,zero,.1));
    for(int k=0;k<30;k++)assert(!auto_step(&o,q1,4.4+.38*k));
    o=(Opportunity){0};
    assert(!auto_step(&o,zero,.1)&&!auto_step(&o,q1,4.4)&&!auto_step(&o,p2,7.5));
    for(int k=0;k<12;k++)assert(!auto_step(&o,q2,10.4+.38*k)); /* 2.9 s phrase report */
    /* One verified heartbeat can keep the first phrase alive during an edit.
       A heartbeat implausibly early after the first quiet edge must cancel. */
    o=(Opportunity){0};
    assert(!auto_step(&o,zero,.1)&&!auto_step(&o,q1,4.4)&&!auto_step(&o,example(true,3,874),9.5));
    assert(!auto_step(&o,example(false,4,1100),12.0));
    assert(!auto_step(&o,phrased(5,1505,19),16.4)&&auto_step(&o,phrased(5,1505,19),17.8));
    OutputReport late=phrased(5,1305,19);
    o=(Opportunity){0};
    assert(!auto_step(&o,zero,.1)&&!auto_step(&o,q1,4.4)&&!auto_step(&o,example(true,3,874),5.4));
    assert(!auto_step(&o,example(false,4,900),6.4));
    for(int k=0;k<12;k++)assert(!auto_step(&o,late,10.8+.38*k));
    /* Resuming before 1.2 s of quiet cancels; a following blip cannot pair. */
    OutputReport blip=phrased(6,1510,2);
    o=(Opportunity){0};
    assert(!auto_step(&o,zero,.1)&&!auto_step(&o,q1,4.4)&&!auto_step(&o,p2,7.5));
    assert(!auto_step(&o,q2,11.9)&&o.played&&!auto_step(&o,q2,12.6));
    assert(!auto_step(&o,example(false,5,1180),12.8)&&!o.played);
    for(int k=0;k<12;k++)assert(!auto_step(&o,blip,16.2+.38*k));
    /* Startup misses. A nonzero report from an older monitor, or one whose
       evidence was revoked, stays ineligible. Only bounded counts echoed
       exactly, last before capture=0 after priorBeat=0, on a 512-frame
       output past about 12 s of blocks, pass. Clean reports never carry it. */
    OutputReport x;
    assert(!auto_parse(startup(true,9,3278,1,116,116,"priorBeat=0"),&x)&&!auto_observe(line,&x));
    assert(!auto_parse(startup(false,9,3278,3,300,116,"priorBeat=0"),&x)&&!auto_observe(line,&x));
    assert(auto_parse(startup(true,9,1200,1,116,116,"priorBeat=0 recovered=1/116/116"),&x)&&x.recovered&&x.warm);
    assert(auto_parse(startup(false,9,1200,1,116,116,"priorBeat=0 recovered=1/116/116"),&x)&&x.recovered&&!x.warm);
    assert(auto_parse(startup(true,9,1000,10,5120,512,"priorBeat=0 recovered=10/5120/512"),&x)&&x.recovered);
    const char *forged[]={
        "priorBeat=0 recovered=1/116/115","priorBeat=0 recovered=2/116/116","priorBeat=0 recovered=1/117/116",
        "priorBeat=0 recovered=01/116/116","priorBeat=0 recovered=1/116","priorBeat=0 recovered=1/116/116x",
        "priorBeat=0 recovered=1//116","priorBeat=0 recovered=/116/116","priorBeat=0 recovered=-1/116/116",
        "priorBeat=0 recovered=1/116/116/1","priorBeat=0 recovered=1/116/116 recovered=1/116/116",
        "priorBeat=0  recovered=1/116/116","priorBeat=1 recovered=1/116/116","priorBeat=0 phrase=40 recovered=1/116/116",
        "priorBeat=0 recovered=1/116/116 phrase=40","recovered=1/116/116 priorBeat=0","priorBeat=0 recovered=1/116/116\n",
        "priorBeat=0 recovered=1000000000/116/116","priorBeat=0 recovered=1/116/116 priorBeat=0"};
    for(size_t i=0;i<sizeof(forged)/sizeof(*forged);i++){
        assert(!auto_parse(startup(true,9,1200,1,116,116,forged[i]),&x));
        assert(!auto_observe(line,&x));
    }
    const unsigned implausible[][3]={{11,1200,221},{1,513,513},{2,1,1},{1,117,116},{1,100,116},{0,116,116},{1,0,0},{1,116,0}};
    for(size_t i=0;i<sizeof(implausible)/sizeof(*implausible);i++){
        const unsigned *c=implausible[i];
        char tail[64];snprintf(tail,sizeof tail,"priorBeat=0 recovered=%u/%u/%u",c[0],c[1],c[2]);
        assert(!auto_parse(startup(true,9,1200,c[0],c[1],c[2],tail),&x)&&!auto_observe(line,&x));
    }
    assert(!auto_parse(startup(true,9,1200,0,0,0,"priorBeat=0 recovered=0/0/0"),&x));
    assert(!auto_parse(startup(true,9,1200,0,0,0,"priorBeat=0 recovered=1/116/116"),&x));
    assert(auto_parse(startup(true,9,1200,0,0,0,"priorBeat=0"),&x)&&!x.recovered);
    assert(!auto_parse(startup(true,9,999,1,116,116,"priorBeat=0 recovered=1/116/116"),&x));
    assert(!auto_observe(startup(false,1,0,1,116,116,"priorBeat=0 recovered=1/116/116"),&x));
    startup(true,9,1200,1,116,116,"priorBeat=0 recovered=1/116/116");
    char *bad=strstr(line,"inputFrames=512");bad[12]='2';assert(!auto_parse(line,&x)&&!auto_observe(line,&x));bad[12]='5';
    bad=strstr(line,"outputFrames=512");bad[13]='2';assert(!auto_parse(line,&x)&&!auto_observe(line,&x));bad[13]='5';
    bad=strstr(line,"capture=0");bad[8]='1';assert(!auto_parse(line,&x)&&!auto_observe(line,&x));bad[8]='0';
    bad=strstr(line,"shared=1");bad[7]='0';assert(!auto_parse(line,&x));bad[7]='1';
    assert(auto_parse(line,&x)&&x.recovered);
    assert(!auto_parse(startup(true,9,1200,2,99,99,"priorBeat=0 recovered=2/99/99"),&x));
    const char *ambiguous[]={"priorBeat=1","phrase=18","capture=1","inputFrames=256",
        "shared=0","outputBlocks=0","outputFrames=0","longestShort=66","warm=0",
        "openings=2","missingFrames=0","sequence=9","underruns=2"};
    for(size_t i=0;i<sizeof ambiguous/sizeof *ambiguous;i++){
        char extra[128];
        snprintf(extra,sizeof extra,"%s priorBeat=0 recovered=1/116/116",ambiguous[i]);
        assert(!auto_parse(startup(true,9,1200,1,116,116,extra),&x));
        assert(!auto_observe(line,&x));
    }
    /* Even two separately plausible reports must name the same misses. */
    OutputReport other;
    assert(auto_parse(startup(true,8,2370,10,1118,221,"priorBeat=0 recovered=10/1118/221"),&other));
    assert(!continuing_silence(recovered(true,7,1900),other));
    o=(Opportunity){0};
    assert(!auto_step(&o,recovered(false,5,1200),20.5));
    assert(auto_parse(startup(false,6,1672,10,1117,220,"priorBeat=0 recovered=10/1117/220"),&other));
    assert(!auto_step(&o,other,25.6)&&!o.played);
    /* The panel still needs its ordinary heartbeat, then the focused quiet
       window, and makes exactly one attempt. RouteGuard's continuation
       check accepts only the same recovered opening. */
    o=(Opportunity){0};
    assert(!auto_step(&o,recovered(false,5,1200),20.5));
    assert(!auto_step(&o,recovered(false,6,1672),25.6)&&o.played);
    assert(!auto_step(&o,recovered(true,7,1900),28.0));
    assert(auto_step(&o,recovered(true,7,1900),29.3));
    assert(!auto_step(&o,recovered(true,7,1900),29.7));
    assert(continuing_silence(recovered(true,7,1900),recovered(true,7,1900)));
    assert(continuing_silence(recovered(true,7,1900),recovered(true,8,2370)));
    assert(!continuing_silence(example(true,7,1900),recovered(true,8,2370)));
    assert(!continuing_silence(recovered(true,7,1900),example(true,8,2370)));
    /* Without a heartbeat, from one report alone, or too soon: nothing. */
    o=(Opportunity){0};
    assert(!auto_step(&o,recovered(false,5,1200),20.5));
    for(int k=0;k<20;k++)assert(!auto_step(&o,recovered(true,6,1300),21+.38*k));
    o=(Opportunity){0};
    assert(!auto_step(&o,recovered(false,5,1200),20.5)&&!auto_step(&o,recovered(false,6,1672),22.0)&&!o.played);
    /* No priorBeat bridge over a skipped heartbeat and no phrase pairing. */
    o=(Opportunity){0};
    assert(!auto_step(&o,recovered(false,5,1200),20.5)&&!auto_step(&o,recovered(false,6,1672),25.6)&&o.played);
    assert(!auto_step(&o,recovered(true,8,2140),30.0));
    assert(!auto_step(&o,recovered(true,8,2140),31.3)&&!o.played);
    assert(!audition(recovered(false,1,1100),recovered(true,2,1505),recovered(false,3,1797),recovered(true,4,2202),3.12));
    /* A clean history does not carry over to recovered reports. */
    o=playing();
    assert(!auto_step(&o,recovered(true,3,1200),9)&&!auto_step(&o,recovered(true,3,1200),10.5));
    printf("PASS %d warm pauses with one start each, no cold, stale, short, active, interrupted or changed session starts\n",trials);
    return 0;
}
