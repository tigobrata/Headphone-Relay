/* File preview when opened outside Applications. No installer, menu-bar
   service, microphone, system audio tap, Game Mode change, or project edits.
   Select a local stereo file. Decode a bounded excerpt off the audio thread. */
#pragma once
enum { TRY_CHOOSE=601, TRY_PLAY, TRY_SWAP, TRY_DIFFERENCE };
static struct {
    float *pcm;
    U frames,dev; double hz; off_t pair;
    _Atomic U pos,mode;
    _Atomic bool halt;
    RefDSP eq; Client client;
} trial;
static bool trial_load(Obj url,double hz){
    if(!url||trial.client.dev||(hz!=44100&&hz!=48000)||!FN(signed char)(url,sel("isFileURL")))return false;
    const char *path=FN(const char*)(url,sel("fileSystemRepresentation"));
    struct stat s;
    if(!path||lstat(path,&s)||!S_ISREG(s.st_mode)||s.st_size<=0||s.st_size>4294967296LL)return false;
    void *lib=dlopen("/System/Library/Frameworks/AudioToolbox.framework/AudioToolbox",RTLD_NOW);
    if(!lib)return false;
    Status (*openFile)(Obj,void**)=dlsym(lib,"ExtAudioFileOpenURL");
    Status (*getProp)(void*,U,U*,void*)=dlsym(lib,"ExtAudioFileGetProperty");
    Status (*setProp)(void*,U,U,const void*)=dlsym(lib,"ExtAudioFileSetProperty");
    Status (*seekFile)(void*,int64_t)=dlsym(lib,"ExtAudioFileSeek");
    Status (*readFile)(void*,U*,Buffers*)=dlsym(lib,"ExtAudioFileRead");
    Status (*dispose)(void*)=dlsym(lib,"ExtAudioFileDispose");
    void *file=NULL;float *pcm=NULL;bool ok=false;
    if(!openFile||!getProp||!setProp||!seekFile||!readFile||!dispose||openFile(url,&file)||!file)goto done;
    Format in={0},fmt={.rate=hz,.id='lpcm',.flags=9,.packetBytes=8,.framesPerPacket=1,.frameBytes=8,.channels=2,.bits=32};
    U n=sizeof in;
    if(getProp(file,'ffmt',&n,&in)||n!=sizeof in||in.channels!=2||!(in.rate>=8000&&in.rate<=384000))goto done;
    int64_t total=0;n=sizeof total;
    if(getProp(file,'#frm',&n,&total)||n!=sizeof total||total<=0||total>INT64_C(4000000000)||
       setProp(file,'cfmt',sizeof fmt,&fmt))goto done;
    int64_t begin=(total-(int64_t)(30*in.rate))/2;
    if(begin>0&&seekFile(file,begin))goto done;
    U cap=(U)(30*hz),count=0;
    pcm=calloc(cap,8);if(!pcm)goto done;
    while(count<cap){
        U limit=cap-count<4096?cap-count:4096,got=limit;
        Buffers block={1,{{2,limit*8,pcm+2*count}}};
        if(readFile(file,&got,&block)||got>limit)goto done;
        if(!got)break;
        count+=got;
    }
    if(count<hz/5)goto done;
    /* A fixed fade at both edges. A/B preserves the same playhead. */
    for(U i=0;i<count;i++){
        double edge=fmin(i,count-1-i);
        double g=.7*fmin(1.,edge/(.020*hz));
        for(U c=0;c<2;c++){
            float v=pcm[i*2+c];
            if(!isfinite(v))goto done;
            pcm[i*2+c]=(float)(g*fmax(-1.,fmin(1.,v)));
        }
    }
    free(trial.pcm);trial.pcm=pcm;pcm=NULL;trial.frames=count;trial.hz=hz;
    trial.pos=0;ok=true;
done:
    if(file&&dispose)dispose(file);
    free(pcm);dlclose(lib);return ok;
}
static CALLBACK(trial_send){
    silence(out);
    if(trial.halt||dev!=trial.dev||!valid(out)){trial.halt=true;return 0;}
    U n=out->b->bytes/8,pos=trial.pos;
    if(!trial.pcm||pos>=trial.frames){trial.halt=true;return 0;}
    if(n>trial.frames-pos)n=trial.frames-pos;
    memcpy(out->b->data,trial.pcm+pos*2,n*8);
    ref_process(&trial.eq,out->b->data,n,trial.mode);
    trial.pos=pos+n;
    if(pos+n>=trial.frames)trial.halt=true;
    return 0;
}
static void trial_stop(void){
    trial.halt=true;
    if(!stop_client(&trial.client))_exit(75);
    trial.dev=0;
}
static bool trial_matches(U dev){
    return dev&&destination()==dev&&trial.pair&&trial.pair==ref_pair(dev)&&rate(dev)==trial.hz;
}
static bool trial_play(void){
    if(trial.client.dev||!trial.pcm)return false;
    U dev=destination();
    if(!trial_matches(dev))return false;
    trial.dev=dev;
    if(trial.pos>=trial.frames)trial.pos=0;
    ref_init(&trial.eq,trial.hz,trial.mode);
    trial.halt=false;
    if(ref_audio_start(&trial.client,dev,trial_send)||!trial_matches(dev)){trial_stop();return false;}
    return true;
}
static Obj trial_button(Obj host,Box r,int tag,const char *s){
    Obj b=button(r,tag);
    NUM(b,"setBezelStyle:",1);SET(b,"setTitle:",str(s));SET(host,"addSubview:",b);
    return b;
}
static Obj trial_label(Obj host,double y,const char *s,double size,double weight,Obj ink){
    Obj t=label(host,(Box){10,y,380,30},s,size,weight,ink);
    NUM(t,"setAlignment:",1);return t;
}
static int audition(void){
    Box f={0,0,400,342};
    window=FN(Obj,Box,I,I,signed char)(obj("NSWindow"),sel("initWithContentRect:styleMask:backing:defer:"),f,32775L,2L,0);
    BOOL(window,"setReleasedWhenClosed:",0);BOOL(window,"setMovableByWindowBackground:",1);
    SET(window,"setTitle:",str("Headphone Relay"));BOOL(window,"setTitlebarAppearsTransparent:",1);
    SET(window,"setBackgroundColor:",color(.055,.078,.073,1));
    SET(window,"setAppearance:",O(cls("NSAppearance"),"appearanceNamed:",str("NSAppearanceNameDarkAqua")));
    Obj host=N(window,"contentView"),mint=color(.43,.91,.76,1),pale=color(.81,.86,.84,1);
    trial_label(host,265,"Studio Reference",25,.34,color(.99,1.,1.,1));
    trial_label(host,231,"AirPods Pro 2   ·   Noise Cancellation",14,.18,mint);
    Obj description=trial_label(host,200,"Compare 30 seconds from the middle of a stereo mix.",13,0,pale);
    Obj status=trial_label(host,173,"Both use extra headroom. Start at low volume.",12,0,pale);
    Obj chooseFile=trial_button(host,(Box){20,135,180,34},TRY_CHOOSE,"Choose Audio File…");
    Obj play=trial_button(host,(Box){200,135,180,34},TRY_PLAY,"Play");
    Obj swap=trial_button(host,(Box){20,100,360,34},TRY_SWAP,"Hear Original");
    Obj diff=trial_button(host,(Box){20,65,360,34},TRY_DIFFERENCE,"Hear Difference");
    BOOL(diff,"setEnabled:",false);
    trial_label(host,28,"For Live, move this app to Applications and reopen.",12,0,pale);
    versionButton(host);
    Obj menu=N(obj("NSMenu"),"init"),sub=group(menu,"Headphone Relay");
    aboutItem(sub);divide(sub);
    Obj item=menuItem(sub,"Quit Headphone Relay",NONE);
    SET(item,"setTarget:",target);SET(item,"setAction:",sel("quitPanel:"));SET(item,"setKeyEquivalent:",str("q"));
    SET(app,"setMainMenu:",menu);
    BOOL(play,"setEnabled:",false);BOOL(swap,"setEnabled:",false);
    N(app,"finishLaunching");N(window,"center");
    SET(window,"makeKeyAndOrderFront:",NULL);BOOL(app,"activateIgnoringOtherApps:",1);
    unsigned side=REF_PRO2;trial.mode=side;
    bool available=load_audio();
    Q verifyOutput=0;
    while(!quitting&&FN(signed char)(window,sel("isVisible"))){
        Obj turn=N(obj("NSAutoreleasePool"),"init");
        Obj event=FN(Obj,unsigned long,Obj,Obj,signed char)(app,sel("nextEventMatchingMask:untilDate:inMode:dequeue:"),~0UL,
           FN(Obj,double)(cls("NSDate"),sel("dateWithTimeIntervalSinceNow:"),trial.client.dev?.1:.4),str("kCFRunLoopDefaultMode"),1);
        if(event)SET(app,"sendEvent:",event);
        if(trial.client.dev&&(trial.halt||nanos()>=verifyOutput)){
            if(trial.halt||!trial_matches(trial.dev))trial_stop();
            verifyOutput=nanos()+100000000ULL;
        }
        int action=requested;requested=NONE;
        if(quitting||!FN(signed char)(window,sel("isVisible"))){N(turn,"drain");break;}
        if(action==TRY_CHOOSE&&!trial.client.dev){
            U dev=available?destination():0;off_t pair=ref_pair(dev);
            if(!pair)dialog("Select stereo AirPods Pro 2","Choose your AirPods in Mac Sound before opening a file. No speaker fallback is used.",NULL);
            else{
                Obj pick=N(cls("NSOpenPanel"),"openPanel");
                BOOL(pick,"setCanChooseDirectories:",0);BOOL(pick,"setAllowsMultipleSelection:",0);
                SET(pick,"setMessage:",str("Choose a local stereo mix. Audio stays in memory."));
                if(FN(I)(pick,sel("runModal"))==1){
                    if(destination()!=dev||ref_pair(dev)!=pair||!trial_load(N(pick,"URL"),rate(dev)))
                        dialog("Couldn’t open this mix","Choose a local stereo WAV, AIFF or other supported stereo file with the same AirPods selected.",NULL);
                    else trial.pair=pair;
                }
            }
        }else if(action==TRY_PLAY){
            if(trial.client.dev)trial_stop();
            else if(!trial_play())dialog("Check your AirPods","Select the same stereo AirPods again, then reopen the file if the sample rate changed.",NULL);
        }else if(action==TRY_SWAP){
            side=compare_choice(side,compare_action(side));trial.mode=side;
        }else if(action==TRY_DIFFERENCE&&trial.pcm)trial.mode=trial.mode==REF_DIFFERENCE?side:REF_DIFFERENCE;
        if(trial.pcm){
            char stamp[120];U pos=trial.pos;
            snprintf(stamp,sizeof stamp,"%s   ·   %02u / %02u sec",trial.client.dev?"Playing":pos>=trial.frames?"Finished":pos?"Paused":"Ready",(U)(pos/trial.hz),(U)ceil(trial.frames/trial.hz));
            SET(description,"setStringValue:",str(trial.mode==REF_DIFFERENCE?"Original − Reference · Keep volume low":trial.mode==REF_PRO2?"Studio Reference · Correction on":"Original · Comparison level"));
            SET(status,"setStringValue:",str(stamp));
            BOOL(play,"setEnabled:",true);BOOL(swap,"setEnabled:",true);
            BOOL(chooseFile,"setEnabled:",!trial.client.dev);
            SET(play,"setTitle:",str(trial.client.dev?"Pause":pos>=trial.frames?"Replay":pos?"Resume":"Play"));
            SET(swap,"setTitle:",str(side==REF_ORIGINAL?"Hear Reference":"Hear Original"));
            BOOL(diff,"setEnabled:",true);
            SET(diff,"setTitle:",str(trial.mode==REF_DIFFERENCE?"End Difference":"Hear Difference"));
        }
        N(app,"updateWindows");N(turn,"drain");
    }
    trial_stop();free(trial.pcm);trial.pcm=NULL;return 0;
}
