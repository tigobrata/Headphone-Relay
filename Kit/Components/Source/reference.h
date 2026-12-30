/* Studio Reference, monitor EQ. No allocations, locks, logging,
   I/O or coefficient design in the audio callback. Only the monitor sink uses it. */
#pragma once
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
enum { REF_OFF=0, REF_PRO2=1, REF_ORIGINAL=2, REF_DIFFERENCE=3 };
typedef struct { double a,b,c,d,e; } RefPeak;
typedef struct { double s,t; } RefMemory;
typedef struct {
    double originalGain,referenceGain;
    RefPeak peaks[6];
    RefMemory z[2][6];
    unsigned mode,from,progress,fade;
} RefDSP;
static void ref_clear(RefDSP *r){memset(r->z,0,sizeof r->z);}
static void ref_init(RefDSP *r,double rate,unsigned mode){
    *r=(RefDSP){0};
    if(rate!=44100 && rate!=48000)return;
    /* 10^(-0.1/20) / sum(abs(impulse)) for bounded full-scale samples.
       Keep the same -0.62 dB pink-noise match on the dry side. */
    r->referenceGain=rate==44100?.6287729749814484:.6304978904963023;
    r->originalGain=rate==44100?.5854554688865636:.5870615513069608;
    const double band[6][2]={{250,-1.75},{2000,.5},{150,-2},{5750,-3},{500,-1.25},{4000,1.75}};
    for(int i=0;i<6;i++){
        double w=2*M_PI*band[i][0]/rate,alpha=sin(w)/2.8;
        double gain=pow(10.,band[i][1]/40.),k=1+alpha/gain,b=-2*cos(w)/k;
        r->peaks[i]=(RefPeak){(1+alpha*gain)/k,b,(1-alpha*gain)/k,b,(1-alpha/gain)/k};
    }
    r->fade=(unsigned)(rate*.025+.5);
    r->mode=r->from=mode<=REF_DIFFERENCE?mode:REF_OFF;
    r->progress=r->fade;
}
static inline double ref_sample(RefDSP *r,int ch,double v){
    for(int i=0;i<6;i++){
        const RefPeak *p=&r->peaks[i];
        RefMemory *m=&r->z[ch][i];
        double y=p->a*v+m->s;
        m->s=p->b*v-p->d*y+m->t;
        m->t=p->c*v-p->e*y;
        v=y;
    }
    return v;
}
static inline double ref_mix(const RefDSP *r,unsigned mode,double dry,double wet){
    const double original=dry*r->originalGain,reference=wet*r->referenceGain;
    /* Subtract the same two Float32 samples the listener compares.
       Both derive from this frame and a single continuously running EQ.
       No independent gain, polarity flip, normalization or buffer. */
    switch(mode){
        case REF_PRO2:return reference;
        case REF_ORIGINAL:return original;
        case REF_DIFFERENCE:return (float)original-(float)reference;
        default:return dry;
    }
}
static unsigned ref_process(RefDSP *r,float *out,unsigned frames,unsigned want){
    if(!r->fade)return REF_OFF;
    if(want>REF_DIFFERENCE)want=REF_OFF;
    if(!want&&!r->mode&&r->progress==r->fade)return REF_OFF;
    for(unsigned i=0;i<frames;i++){
        if(r->progress==r->fade){
            if(want!=r->mode){
                r->from=r->mode;r->mode=want;r->progress=0;
            }else if(!want)break;
        }
        double x=r->progress==r->fade?1.:(double)++r->progress/r->fade;
        x=x*x*(3.-2.*x);
        for(int ch=0;ch<2;ch++){
            float *f=&out[i*2+ch];
            double v=isfinite(*f)?fmax(-1.,fmin(1.,*f)):0.;
            double wet=ref_sample(r,ch,v);
            double b=ref_mix(r,r->mode,v,wet);
            if(x<1.){
                double a=ref_mix(r,r->from,v,wet);
                b=a+(b-a)*x;
            }
            *f=(float)fmax(-1.,fmin(1.,b));
        }
        if(!r->mode&&r->progress==r->fade)ref_clear(r);
    }
    for(int i=0;i<2;i++)for(int j=0;j<6;j++){
        RefMemory *m=&r->z[i][j];
        if(fabs(m->s)<1e-28)m->s=0;
        if(fabs(m->t)<1e-28)m->t=0;
    }
    return r->progress==r->fade?r->mode:REF_OFF;
}
