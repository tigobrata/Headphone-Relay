#define UNIT_TEST 1
#include "handoff.c"
#undef NDEBUG
#include <assert.h>
#include <sys/wait.h>

static void response(unsigned hz){
    enum {N=16384};
    static float impulse[N*2],split[N*2],dry[N*2];
    memset(impulse,0,sizeof impulse);impulse[0]=1;
    memcpy(split,impulse,sizeof split);memcpy(dry,impulse,sizeof dry);
    RefDSP a,b;
    ref_init(&a,hz,REF_PRO2);ref_init(&b,hz,REF_PRO2);
    for(int k=0;k<N;k+=512)assert(ref_process(&a,impulse+2*k,512,REF_PRO2)==REF_PRO2);
    for(int k=0;k<N;k+=128)ref_process(&b,split+2*k,128,REF_PRO2);
    double sum=0;
    for(int k=0;k<N;k++){
        if(k)assert(fabs(impulse[0])>fabs(impulse[2*k]));
        assert(isfinite(impulse[2*k])&&impulse[2*k+1]==0);
        sum+=fabs(impulse[2*k]);
        assert(fabs(impulse[2*k]-split[2*k])<1e-20);
    }
    assert(impulse[0]>.4&&impulse[0]<.7&&fabs(20*log10(sum)+.1)<.00001);
    assert(sum*pow(10.,.11/20)>1.);
    assert(fabs(20*log10(a.originalGain/a.referenceGain)+.62)<1e-10);
    /* Difference also stays in range for every full-scale sequence. */
    assert(fabs(a.originalGain-impulse[0])+sum-fabs(impulse[0])<.45);
    for(int k=0;k<N;k++){
        split[2*k]=copysign(1.,impulse[2*(N-1-k)]);
        split[2*k+1]=-split[2*k];
    }
    ref_init(&a,hz,REF_PRO2);ref_process(&a,split,N,REF_PRO2);
    assert(fabs(split[2*N-2]-sum)<1e-6);
    assert(split[2*N-1]==-split[2*N-2]&&split[2*N-2]<1.f);
    ref_init(&a,hz,REF_OFF);ref_process(&a,dry,N,REF_OFF);
    assert(dry[0]==1);
    for(int i=1;i<N*2;i++)assert(dry[i]==0);
    double pink=0,top=0;
    for(int j=0;j<200;j++){
        double f=20*pow(2.,j/20.),w=2*M_PI*f/hz;
        double re=0,im=0;
        for(int k=0;k<4096;k++){re+=cos(k*w)*impulse[2*k];im+=sin(k*w)*impulse[2*k];}
        double mag=hypot(re,im);pink+=mag*mag/200;
        if(mag>top)top=mag;
    }
    ref_init(&a,hz,REF_ORIGINAL);ref_process(&a,dry,N,REF_ORIGINAL);
    double db=20*log10(sqrt(pink)/dry[0]);
    assert(fabs(db)<.02&&top<.75);
    printf("PASS %u Hz onset/peak frame 0, right silent, 128 vs 512, peak bound %.5f, pink match %+.4f dB\n",hz,sum,db);
}
static void residual(unsigned hz){
    RefDSP a,b,d;
    ref_init(&a,hz,REF_ORIGINAL);ref_init(&b,hz,REF_PRO2);
    ref_init(&d,hz,REF_DIFFERENCE);
    float dry[2050],wet[2050],delta[2050];
    unsigned seed=837;double peak=0;unsigned frames=0;
    for(unsigned n=0;n<800;n++){
        unsigned count=1+(n*97)%1025;
        for(unsigned j=0;j<count*2;j++){
            seed=1664525*seed+1013904223;
            float v=n==0?(j?0.f:1.f):(float)((int32_t)seed/2147483648.);
            dry[j]=wet[j]=delta[j]=v;
        }
        unsigned mode=n<120||n>=360?REF_DIFFERENCE:n<240?REF_PRO2:REF_ORIGINAL;
        ref_process(&a,dry,count,REF_ORIGINAL);ref_process(&b,wet,count,REF_PRO2);
        unsigned got=ref_process(&d,delta,count,mode);
        if(n==0)assert(delta[0]==dry[0]-wet[0]&&delta[0]!=0&&delta[1]==0);
        if(!got)continue;
        assert(got==mode);
        /* Skip just the block containing the end of a fade. */
        if(n==0||n>370||(n>130&&n<240)||(n>250&&n<360)||(n>0&&n<120)){
            for(unsigned j=0;j<count*2;j++){
                float target=mode==REF_ORIGINAL?dry[j]:mode==REF_PRO2?wet[j]:dry[j]-wet[j];
                assert(delta[j]==target);
                if(mode==REF_DIFFERENCE)peak=fmax(peak,fabs(target));
            }
            frames+=count;
        }
    }
    assert(frames>350000&&peak>0&&peak<1);
    assert(ref_mix(&d,REF_DIFFERENCE,0,0)==0);
    printf("PASS %u Hz %u stereo frames, exact original minus reference and return to A/B, peak %.4f\n",hz,frames,peak);
}
static void toggle(unsigned hz){
    RefDSP r;ref_init(&r,hz,0);float prev=.7f;
    for(unsigned i=0;i<240000;i++){
        unsigned want=i<8000?0:i<210000?(i/723)%4:0;
        float stereo[2]={.7f,-.7f};
        ref_process(&r,stereo,1,want);
        assert(fabs(stereo[0]-prev)<.002&&stereo[0]==-stereo[1]);prev=stereo[0];
    }
    assert(prev==.7f&&r.mode==0);
    float bad[]={NAN,INFINITY,-100.f,100.f,1.f,-1.f,0.f,0.f};
    ref_init(&r,hz,1);ref_process(&r,bad,4,1);
    for(int j=0;j<8;j++)assert(isfinite(bad[j])&&fabs(bad[j])<=1.);
    printf("PASS %u Hz rapid toggles, finite output, exact return to dry\n",hz);
}
static void callbacks(unsigned mode){
    float in[1024]={0},v[1024]={0},expected[1024]={0};
    Buffers b={1,{{2,4096,v}}};
    inID=1234;outID=4321;inHz=outHz=48000;
    lastOutput=outputTicks=shortReads=missedFrames=realignments=0;attackUntil=0;
    refWanted=mode;ref_init(&refDSP,outHz,mode);
    RefDSP control;ref_init(&control,outHz,mode);
    ring_init(&samples);reader_init(&cursor,0,48000,48000,1024);muted=false;
    in[0]=.5f;ring_push(&samples,in,512);
    uint32_t seed=12345678;
    Q start=nanos();
    for(int block=0;block<8192;block++){
        memcpy(expected,in,sizeof in);
        if(mode)ref_process(&control,expected,512,mode);
        for(int i=0;i<1024;i++){seed=1664525*seed+1013904223;in[i]=(float)((int32_t)seed/2147483648.);}
        ring_push(&samples,in,512);
        send_audio(outID,NULL,NULL,NULL,&b,NULL,NULL);
        assert(!memcmp(expected,v,sizeof expected));
        assert(cursor.pos==(block+1)*512.&&refRendered==mode);
        if(block==0)assert(v[0]!=0&&v[1]==0);
    }
    assert(!shortReads&&!realignments&&cursor.target==1024);
    printf("PASS callback mode %u 4194304 frames, no shift, 0 misses, %.1f us/block including input generation and comparison\n",mode,(nanos()-start)/8192000.);
    muted=true;send_audio(outID,NULL,NULL,NULL,&b,NULL,NULL);
    for(int i=0;i<1024;i++)assert(v[i]==0);
    release_all();assert(!refRendered&&!refWanted);
}
static void linkcheck(void){
    char dir[]="./ref-XXXXXX";assert(mkdtemp(dir)&&!chdir(dir)&&getcwd(refDir,sizeof refDir));
    RefLink panel=REF_LINK_INIT;
    char *file="headphone-relay-reference.lock";
    assert(symlink("no",file)==0&&!ref_open(&panel,refDir,true)&&!unlink(file));
    assert(ref_open(&panel,refDir,true));
    off_t key=REF_SPAN-16;
    int a[2],b[2];assert(!pipe(a)&&!pipe(b));
    pid_t pid=fork();assert(pid>=0);
    if(!pid){
        ref_close(&panel);close(a[1]);close(b[0]);outHz=48000;
        char c;
        while(read(a[0],&c,1)==1){
            refSinkPair=c==3?key-4:key;
            ref_poll(42,c==4,true);
            float probe[16]={.4};
            refRendered=ref_process(&refDSP,probe,8,refWanted);
            ref_poll(42,c==4,false);
            char got=refRendered;
            assert(write(b[1],&got,1)==1);
        }
        _exit(0);
    }
    close(a[0]);close(b[1]);
    for(int i=0;i<100;i++){
        char m=i%6,got=-1,expected=m==1||m==2?m:m==5?REF_DIFFERENCE:0;
        assert(ref_publish(&panel,false,m?key+(m==2?2:m==1?1:REF_DIFFERENCE):0));
        assert(write(a[1],&m,1)==1&&read(b[0],&got,1)==1&&got==expected);
        assert(ref_read(&panel,true)==(expected?key+expected:0));
    }
    close(a[1]);close(b[0]);int status;assert(waitpid(pid,&status,0)==pid&&status==0);
    assert(!ref_read(&panel,true));
    assert(!link(file,"bad")&&!ref_open(&panel,refDir,true)&&panel.fd==-1);
    assert(!unlink("bad")&&!unlink(file));
    assert(!chdir("..")&&!rmdir(dir));
    puts("PASS 100 cross-process request, confirmation, capture and device checks, invalid links refused");
}
int main(void){
    residual(48000);residual(44100);response(48000);response(44100);toggle(48000);toggle(44100);
    callbacks(0);callbacks(1);callbacks(2);callbacks(REF_DIFFERENCE);linkcheck();return 0;
}
