/* Synthetic callback schedule and recorded callback times. No audio or hardware. */
#include "cadence.h"
#include "receiver.h"
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(int argc,char **argv){
    if(argc==1){
        int trials=0;
        for(int ppm=-400;ppm<=400;ppm+=100){
            Sender s={0}; Slot x[2];
            int64_t frame=0;
            for(int i=0;i<6000;i++){
                double stamp=20000+i*(512*10000./480)*(1.+ppm*.000001);
                double jitter=(i%57)*7.;
                int n=paced(&s,512*i,stamp,stamp-5270+jitter,100.,7000.,x);
                assert(n==1+(i%15==14));
                for(int j=0;j<n;j++){
                    assert(x[j].first==frame&&x[j].ready<=x[j].due&&x[j].due<=x[j].deadline);
                    frame+=480;
                }
            }
            assert(frame==6000*512);trials++;
        }
        for(unsigned i=0;i<10;i++){
            Sender s={0};Slot x[2];
            assert(paced(&s,0,20000.,14500.,100.,7000.,x)==1);
            Sender original=s;Slot first=x[0];
            assert(paced(&s,i==0?1024:512,i==1?NAN:i==2?33000:30666.67,
                         i==3?31000:i==4?INFINITY:i==5?12299:25000.,
                         i==6?-1:i==7?NAN:i==8?20000.:100.,i==9?9500:7000,x)<0);
            assert(!memcmp(&s,&original,sizeof s)&&!memcmp(x,&first,sizeof first));
            Controller c={.mode=R_VERIFIED,.connection=1,.last=1,.expires=1750,.serial=9};
            Observation o={.now=20,.generation=1,.allowed=R_ELIGIBLE,.support=R_ALL,.native_ms=30,.healthy=false};
            Action action=rx_update(&c,o);
            assert(action.kind==R_RELEASE&&action.generation==1&&action.serial==9);
        }
        printf("PASS %d drift runs, 54000 callbacks, 57600 paced test packets, 10 failures revoked without partial advance\n",trials);
        return 0;
    }
    Sender s={0};Slot out[2];
    int i=0,count=0,bursts=0;double stamp,wall,gap=0,slack=1e9,prior=0;
    while(scanf("%lf %lf",&stamp,&wall)==2){
        int n=paced(&s,512*i,stamp,wall,100,7000,out);
        assert(n>0&&n<=2);
        bursts+=n==2;
        for(int k=0;k<n;k++){
            assert(out[k].first==480*count&&out[k].ready<=out[k].due);
            if(count)gap=fmax(gap,fabs((out[k].due-prior)-10000));
            prior=out[k].due;
            slack=fmin(slack,out[k].due-out[k].ready);count++;
        }
        i++;
    }
    assert(feof(stdin)&&count==512*i/480&&i>200);
    printf("%d %d %d %.3f %.3f\n",i,count,bursts,slack,gap);
}
