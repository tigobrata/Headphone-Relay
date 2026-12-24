/* No physical input is opened. Match the two halves of one Bluetooth route
   without retaining names or hardware identifiers. Run only on the control thread. */
#pragma once
#include "audio.h"
typedef struct {U sink;Q until;bool attempted;} MicWindow;
static char preference[PATH_MAX];
static bool prefer_internal(void){
    struct stat s;
    return preference[0]&&!lstat(preference,&s)&&S_ISREG(s.st_mode)&&s.st_uid==getuid()&&
        s.st_nlink==1&&!(s.st_mode&077)&&s.st_size==0;
}
static bool paired(const char *mic,const char *sink){
    size_t n=strlen(mic);
    return n>6&&n<256&&!strcmp(mic+n-6,":input")&&strlen(sink)==n+1&&
        !strcmp(sink+n-6,":output")&&!memcmp(mic,sink,n-6);
}
static U mic_for(U ap){
    char uid[256],input[256];U devs[128],streams[8];
    if(!ap||!strprop(ap,'uid ',uid,sizeof uid))return 0;
    U n=ids(SYSTEM,'dev#',GLOBAL,devs,128);
    for(U i=0;i<n;i++){
        U d=devs[i];
        if(d!=ap&&integer(d,'tran')=='blue'&&strprop(d,'uid ',input,sizeof input)&&
           paired(input,uid)&&ids(d,'stm#',INPUT,streams,8))return d;
    }
    return 0;
}
static U built_in(void){
    char uid[256];U devs[128],streams[8],result=0;
    U n=ids(SYSTEM,'dev#',GLOBAL,devs,128);
    for(U i=0;i<n;i++){
        U d=devs[i];
        if(integer(d,'tran')=='bltn'&&integer(d,'livn')&&strprop(d,'uid ',uid,sizeof uid)&&
           !strcmp(uid,"BuiltInMicrophoneDevice")&&ids(d,'stm#',INPUT,streams,8)){
            if(result)return 0;
            result=d;
        }
    }
    return result;
}
static bool any_client_on(U mic){
    U ps[512],n=ids(SYSTEM,'prs#',GLOBAL,ps,512);
    if(!n)return true;
    for(U i=0;i<n;i++)if(integer(ps[i],'piri')&&targets(ps[i],mic,INPUT))return true;
    return false;
}
static bool idle_mic(U d){
    U busy=1;
    return d&&integer(d,'livn')&&get(d,'gone',GLOBAL,&busy,4)==4&&!busy&&!any_client_on(d);
}
/* Only a fresh selection or monitor start opens this window. A later manual
   input choice wins. A call in progress consumes the opportunity. */
static bool consider_mic(MicWindow *m,Q now,U ap,bool allowed,U pairedInput,U current,
                         bool busy,bool enabled){
    if(m->sink!=ap)*m=(MicWindow){ap,now+5000000000ULL,false};
    if(!ap||!allowed||!enabled||busy||now>=m->until)m->attempted=true;
    if(m->attempted||!pairedInput||pairedInput!=current)return false;
    m->attempted=true;
    return true;
}
static bool restore_mic(U ap,U mic){
    U replacement=built_in();
    if(!replacement||!idle_mic(mic)||!idle_mic(replacement)||!prefer_internal()||
       destination()!=ap||mic_for(ap)!=mic||integer(SYSTEM,'dIn ')!=mic)return false;
    Address a={'dIn ',GLOBAL,0};
    return AudioObjectSetPropertyData(SYSTEM,&a,0,NULL,4,&replacement)==0;
}
static bool edit_warm(Q now,Q last,bool alreadyOpen,bool foreground,bool inputBusy){
    return alreadyOpen&&last&&now>=last&&now-last<30000000000ULL&&foreground&&!inputBusy;
}
static bool quiet_for(Q now,Q last,Q interval){
    return !last||(now>=last&&now-last>=interval);
}
