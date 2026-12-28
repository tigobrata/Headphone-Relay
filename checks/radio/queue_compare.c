/* Matched replay of the immutable two-block reader under alternate clock phases. */
#include "../../Kit/Components/Source/clock_buffer.h"
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
static Ring r;
int main(void){
    int n,m;assert(scanf("%d %d",&n,&m)==2&&n>0&&m>0&&n<2000&&m<2000);
    int input[2000],due[2000];float x[1024],y[1024];
    for(int k=0;k<n;k++)assert(scanf("%d",&input[k])==1&&(!k||input[k]>input[k-1]));
    for(int k=0;k<m;k++)assert(scanf("%d",&due[k])==1&&(!k||due[k]>due[k-1]));
    ring_init(&r);Reader q;int j=0;
    for(int k=0;k<m;k++){
        while(j<n&&input[j]<due[k]){
            for(int t=0;t<512;t++){ x[2*t]=512*j+t;x[2*t+1]=-x[2*t]; }
            ring_push(&r,x,512);j++;
        }
        assert(j>=2);
        if(!k)reader_init(&q,ring_end(&r)-1024,48000,48000,1024);
        double b=q.pos;
        assert(ring_pull(&r,&q,y,512)==512&&q.alignments==0&&!q.starved);
        for(int t=0;t<512;t++)assert(y[2*t]==b+t&&y[2*t+1]==-y[2*t]);
        printf("%d\n",(int)b);
    }
}
