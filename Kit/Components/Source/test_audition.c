#define main test_launcher_main
#include "Launcher.c"
#undef main
#undef NDEBUG
#include <assert.h>
static void file_case(U sr,int seconds,int ch,double hz){
    char name[]="synthetic-XXXXXX.wav";
    int fd=mkstemps(name,4);assert(fd>=0);
    uint32_t length=sr*seconds*2*ch;
    uint32_t wav[]={0x46464952,length+36,0x45564157,0x20746d66,16,1|(ch<<16),sr,sr*ch*2,ch*2|(16<<16),0x61746164,length};
    assert(write(fd,wav,sizeof wav)==sizeof wav);
    /* Sparse, silent file with a tiny DC test marker in the middle. */
    assert(!ftruncate(fd,44+length));
    int16_t marker[128];for(int i=0;i<128;i++)marker[i]=i%2?-8192:8192;
    assert(pwrite(fd,marker,sizeof marker,44+length/2)==sizeof marker);close(fd);
    char path[PATH_MAX];assert(realpath(name,path));
    Obj url=O(cls("NSURL"),"fileURLWithPath:",str(path));
    bool ok=trial_load(url,hz);
    assert(!unlink(name));
    if(ch!=2){assert(!ok);return;}
    assert(ok&&trial.pcm&&trial.hz==hz);
    assert(abs((int)trial.frames-(int)(hz*(seconds<30?seconds:30)))<4);
    double top=0;int peak=0;
    for(U k=0;k<trial.frames;k++){
        if(fabs(trial.pcm[2*k])>top){top=fabs(trial.pcm[2*k]);peak=k;}
        assert(fabs(trial.pcm[2*k]+trial.pcm[2*k+1])<.00001);
    }
    assert(top>.15&&top<.29&&abs(peak-(int)(trial.frames/2))<160);
    float v[1024]={0}; Buffers block={1,{{2,4096,v}}};
    trial.dev=120;trial.mode=REF_PRO2;trial.halt=false;ref_init(&trial.eq,hz,trial.mode);
    U calls=0;double sum=0;
    while(!trial.halt){
        assert(calls<4000);
        if(calls==8)trial.mode=REF_ORIGINAL;
        if(calls==16)trial.mode=REF_DIFFERENCE;
        if(calls==28)trial.mode=REF_PRO2;
        calls++;
        trial_send(120,NULL,NULL,NULL,&block,NULL,NULL);
        for(int i=0;i<1024;i++){assert(isfinite(v[i]));sum+=fabs(v[i]);}
    }
    assert(sum>3&&trial.pos==trial.frames&&calls==(trial.frames+511)/512);
    trial.pos=0;trial.halt=false;v[0]=1;
    trial_send(121,NULL,NULL,NULL,&block,NULL,NULL);
    assert(trial.halt&&trial.pos==0&&v[0]==0);
    free(trial.pcm);trial.pcm=NULL;
    printf("PASS real decoder, %u -> %.0f Hz, %u frames, center clip and simulated device change\n",sr,hz,trial.frames);
}
int main(void){
    assert(dlopen("/System/Library/Frameworks/Foundation.framework/Foundation",RTLD_NOW|RTLD_GLOBAL));
    cls=dlsym(RTLD_DEFAULT,"objc_getClass");sel=dlsym(RTLD_DEFAULT,"sel_registerName");
    msg=dlsym(RTLD_DEFAULT,"objc_msgSend");assert(cls&&sel&&msg);
    Obj pool=N(obj("NSAutoreleasePool"),"init");
    file_case(44100,1,1,48000);file_case(44100,2,2,48000);
    file_case(48000,32,2,48000);file_case(48000,1,2,44100);
    N(pool,"drain");assert(!AudioDeviceStart&&!AudioObjectSetPropertyData);
    return 0;
}
