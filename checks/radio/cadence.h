/* Offline sender clock. For a cooperative stereo transport only, never
   encode, submit or delay audio going through macOS's PCM path. */
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <math.h>
typedef struct {
    int64_t nextFrame;
    double epoch, lastStamp, lastDue, lastWall, tick;
    bool started;
} Sender;
typedef struct { int64_t first; double ready, due, deadline; } Slot;
/* Times in microseconds on the same host clock, counters at 48 kHz.
   480 samples per packet is a test assumption. No callback changes size.
   Account for 512/480 phase walk and one late source delivery budget.
   At 0.5 cycle budget the final source block may be available only 5.3 ms
   before its stamp. 6 ms past the packet's first stamp allows the remaining
   partial block and processing. The assumed transport must have 9 ms left.
   If a block won't fit, veto the entire batch before advancing the cursor. */
static int paced(Sender *s,int64_t sample,double stamp,double wall,
                 double encode,double routeReserve,Slot out[2]){
    if(sample<0||sample>INT64_MAX-2048||!isfinite(stamp)||!isfinite(wall)||
       !isfinite(encode)||!isfinite(routeReserve)||encode<0||routeReserve<0||
       stamp-wall<0||stamp-wall>20000||fabs(stamp)>1e13)return -1;
    Sender q=*s;
    if(!q.started){
        if(sample)return -1;
        q=(Sender){.started=true,.epoch=stamp,.tick=10000./480};
    }else{
        if(sample!=q.nextFrame||wall<=q.lastWall)return -1;
        double step=(stamp-q.lastStamp)/512.;
        if(fabs(step-10000./480)>.05)return -1;
        q.tick+=(step-q.tick)*.08;
        double prediction=q.epoch+512*q.tick;
        if(fabs(stamp-prediction)>100)return -1;
        q.epoch=prediction+.125*(stamp-prediction);
    }
    q.lastStamp=stamp;q.lastWall=wall;
    Slot pending[2];int count=0;
    for(int64_t f=sample/480*480;f+480<=sample+512;f+=480){
        if(count>=2)return -1;
        double start=q.epoch+(f-sample)*q.tick;
        double ready=wall+encode*(count+1);
        double due=start+6000.;
        double deadline=start+15000.-routeReserve;
        if(f&&(due-q.lastDue<9850||due-q.lastDue>10150))return -1;
        if(ready>due||due>deadline)return -1;
        q.lastDue=due;pending[count++]=(Slot){f,ready,due,deadline};
    }
    q.nextFrame=sample+512;
    *s=q;
    for(int k=0;k<count;k++)out[k]=pending[k];
    return count;
}
