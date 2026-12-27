/* Shared by the monitor control thread and the recovery utility.
   Only touch the dedicated aggregate. Keep one receipt per transition. */
#include "bus.h"
#include "capture.h"
#include "voice.h"
#include <pwd.h>
#include <ctype.h>
typedef const void *Obj;
static Obj (*makeData)(void*,const void*,long);
static Obj (*parse)(void*,Obj,unsigned long,void*,void*);
static unsigned char (*eq)(Obj,Obj);
static long (*count)(Obj);
static Obj (*at)(Obj,long);
static unsigned long (*kind)(Obj),(*arrayType)(void),(*strType)(void);
static unsigned char *(*hash256)(const void *,unsigned int,unsigned char*);
static bool libraries(void){
    void *cf=dlopen("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation",RTLD_NOW);
    if(!cf)return false;
#define RESOLVE(a,b) if(!(a=dlsym(cf,#b)))return false
    RESOLVE(makeData,CFDataCreate); RESOLVE(parse,CFPropertyListCreateWithData);
    RESOLVE(eq,CFEqual);RESOLVE(count,CFArrayGetCount);RESOLVE(at,CFArrayGetValueAtIndex);
    RESOLVE(kind,CFGetTypeID);RESOLVE(arrayType,CFArrayGetTypeID);RESOLVE(strType,CFStringGetTypeID);
#undef RESOLVE
    hash256=dlsym(RTLD_DEFAULT,"CC_SHA256");
    return hash256!=NULL;
}
#define BH_UID "BlackHole2ch_UID"
static const char format[]="<plist version=\"1.0\"><dict>"
"<key>name</key><string>Headphone Relay</string><key>uid</key><string>" BUS_ID "</string>"
"<key>private</key><integer>0</integer><key>stacked</key><integer>1</integer>"
"<key>master</key><string>%s</string><key>subdevices</key><array><dict>"
"<key>uid</key><string>%s</string><key>channels-in</key><integer>%d</integer>"
"<key>channels-out</key><integer>2</integer>%s</dict></array></dict></plist>";
static const char normal[]="<key>don't pad</key><integer>0</integer><key>drift</key><integer>0</integer>"
"<key>drift algorithm</key><integer>0</integer><key>drift quality</key><integer>127</integer>"
"<key>latency-in</key><integer>0</integer><key>latency-out</key><integer>0</integer>"
"<key>name</key><string>BlackHole 2ch</string>";
static bool safe_uid(const char *uid){
    size_t n=strlen(uid);
    if(!n||n>192)return false;
    for(size_t i=0;i<n;i++)if(!isalnum((unsigned char)uid[i])&&!strchr("-:_.",uid[i]))return false;
    return true;
}
static Obj composition(const char *uid,bool normalized){
    if(!safe_uid(uid)||(normalized&&strcmp(uid,BH_UID)))return NULL;
    char xml[2048];
    int n=snprintf(xml,sizeof xml,format,uid,uid,normalized?2:0,normalized?normal:"");
    if(n<=0||n>=(int)sizeof xml)return NULL;
    Obj data=makeData(NULL,xml,n);
    if(!data)return NULL;
    Obj result=parse(NULL,data,0,NULL,NULL);
    CFRelease(data);return result;
}
static bool only(U bus,char *uid){
    Obj list=NULL;
    if(get(bus,'grup',GLOBAL,&list,sizeof list)!=sizeof list||!list)return false;
    bool ok=kind(list)==arrayType()&&count(list)==1&&kind(at(list,0))==strType()&&
        CFStringGetCString(at(list,0),uid,256,0x08000100)&&safe_uid(uid);
    CFRelease(list);return ok;
}
static bool pristine(U bus,U bh){
    Obj current=NULL;
    if(!private_bus(bus,bh)||get(bus,'acom',GLOBAL,&current,sizeof current)!=sizeof current||!current)return false;
    Obj expected=composition(BH_UID,true);
    bool ok=expected&&eq(current,expected);
    if(expected)CFRelease(expected);
    CFRelease(current);
    return ok;
}
static bool own(U bus){
    char label[256];
    return bus&&bus==find_bus()&&integer(bus,'tran')=='grup'&&strprop(bus,'lnam',label,sizeof label)&&!strcmp(label,"Headphone Relay")
        &&bus!=integer(SYSTEM,'dOut')&&bus!=integer(SYSTEM,'dIn ')&&bus!=integer(SYSTEM,'sOut');
}
static bool set_member(U bus,const char *from,const char *to){
    char member[256];
    if(!own(bus)||!only(bus,member)||strcmp(member,from))return false;
    Obj value=composition(to,false);
    if(!value)return false;
    Address a={'acom',GLOBAL,0};
    Status err=AudioObjectSetPropertyData(bus,&a,0,NULL,sizeof value,&value);
    CFRelease(value);
    return !err;
}
static bool await_restore(U bus,U device){
    for(int i=0;i<35;i++){
        usleep(100000);
        if(!own(bus))break;
        if(pristine(bus,device))return true;
    }
    return false;
}
/* Ordinary Mac playback already on the AirPods does not count as a
   source. Direct mode must carry the original app and process. */
static bool owner_on(U dev,U pid,const char *owner){
    if(pid<=1||!source_allowed(owner))return false;
    U ps[512],n=ids(SYSTEM,'prs#',GLOBAL,ps,512);
    for(U i=0;i<n;i++){
        char id[256];
        if(integer(ps[i],'ppid')==pid&&integer(ps[i],'piro')&&targets(ps[i],dev,OUTPUT)&&
           strprop(ps[i],'pbid',id,sizeof id)&&!strcmp(id,owner))return true;
    }
    return false;
}
static bool already_on(U dev,const char *owner){
    U ps[512],n=ids(SYSTEM,'prs#',GLOBAL,ps,512);
    if(!n)return true;
    for(U i=0;i<n;i++){
        char id[256];
        if(integer(ps[i],'piro')&&targets(ps[i],dev,OUTPUT)&&
           (!strprop(ps[i],'pbid',id,sizeof id)||!strcmp(id,owner)))return true;
    }
    return false;
}
static bool active_capture(void){
    U ps[512],n=ids(SYSTEM,'prs#',GLOBAL,ps,512);
    for(U i=0;i<n;i++){
        char id[256];
        if(integer(ps[i],'piri')&&strprop(ps[i],'pbid',id,sizeof id)&&!strcmp(id,"com.apple.replayd"))return true;
    }
    return false;
}
static int fail(const char *what){fprintf(stderr,"%s\n",what);return 2;}
#define TAG "HRsingle03"
#ifdef RELAY_MONITOR
static const char *routeReceipt="auto-recording";
#else
static const char *routeReceipt="recording-mode";
#endif
static bool match(int dir,const char *uid){
    unsigned char buf[43],expected[32];struct stat s;
    int fd=openat(dir,routeReceipt,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
    if(fd<0)return false;
    bool ok=!fstat(fd,&s)&&S_ISREG(s.st_mode)&&s.st_uid==getuid()&&s.st_nlink==1&&!(s.st_mode&077)&&
        s.st_size==42&&read(fd,buf,43)==42&&!memcmp(buf,TAG,10);
    close(fd);
    return ok&&(!uid||(hash256(uid,(unsigned)strlen(uid),expected)&&!memcmp(buf+10,expected,32)));
}
static bool mark(int dir,const char *uid){
    unsigned char proof[42];memcpy(proof,TAG,10);
    if(!hash256(uid,(unsigned)strlen(uid),proof+10))return false;
    char stage[64];
    snprintf(stage,sizeof stage,".recording-%08x%08x",arc4random(),arc4random());
    int fd=openat(dir,stage,O_WRONLY|O_NOFOLLOW|O_CREAT|O_EXCL|O_CLOEXEC,0600);
    if(fd<0)return false;
    bool ok=write(fd,proof,sizeof proof)==sizeof proof&&!fsync(fd);
    close(fd);
    if(ok&&!renameatx_np(dir,stage,dir,routeReceipt,RENAME_EXCL))return true;
    unlinkat(dir,stage,0);return false;
}
static bool only_paired(U bus,const char *uid){
    U ap=destination(),mem[8],streams[8];char current[256];
    return ap&&own(bus)&&rate(ap)==48000&&strprop(ap,'uid ',current,sizeof current)&&!strcmp(uid,current)&&
       ids(bus,'agrp',GLOBAL,mem,8)==1&&mem[0]==ap&&stereo(bus,OUTPUT)&&!ids(bus,'stm#',INPUT,streams,8);
}
static bool archive_marker(int dir){
    struct stat s;
    if(fstatat(dir,routeReceipt,&s,AT_SYMLINK_NOFOLLOW))return errno==ENOENT;
    if(!S_ISREG(s.st_mode)||s.st_uid!=getuid()||s.st_nlink!=1)return false;
    char archive[80];snprintf(archive,sizeof archive,"Before-RecordingRecovery-%08x%08x",arc4random(),arc4random());
    if(mkdirat(dir,archive,0700))return false;
    int dst=openat(dir,archive,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    if(dst<0)return false;
    bool ok=!renameatx_np(dir,routeReceipt,dst,"preserved",RENAME_EXCL);
    close(dst);return ok;
}
static bool retire(int dir){
    if(match(dir,NULL))return !unlinkat(dir,routeReceipt,0);
    return archive_marker(dir);
}
// A failed lookup alone is ambiguous. Require two complete inventories,
// including an identifiable device and every UID, before recovery can
// preserve a receipt for a missing aggregate. Never mutate another device.
static bool missing_from_inventory(void){
    U devs[128],len=0;char uid[256];
    Address key={'dev#',GLOBAL,0};
    if(AudioObjectGetPropertyDataSize(SYSTEM,&key,0,NULL,&len)||!len||len>sizeof devs||
       len%sizeof(U)||get(SYSTEM,'dev#',GLOBAL,devs,len)!=len)return false;
    for(U i=0;i<len/sizeof(U);i++){
        if(!strprop(devs[i],'uid ',uid,sizeof uid)||!uid[0]||!strcmp(uid,BUS_ID))return false;
    }
    return true;
}
static int reset_route(U bus,U bh,int dir,bool recovery){
    if(recovery&&!bus&&match(dir,NULL)&&missing_from_inventory()){
        usleep(300000);
        if(!missing_from_inventory()||active_capture()||!match(dir,NULL)||!archive_marker(dir))
            return fail("Cannot verify the missing output. Check Mac Sound and retry recovery.");
        puts("Live AirPods is missing. The recording receipt was archived. No audio devices were changed. Use Maintenance to set up the output again.");
        return 0;
    }
    char uid[256];
    if(!own(bus)||!bh||!only(bus,uid)||bh==integer(SYSTEM,'dOut')||bh==integer(SYSTEM,'dIn ')||bh==integer(SYSTEM,'sOut'))return fail("Cannot safely restore the device. Check BlackHole 2ch and the system devices.");
    if(!pristine(bus,bh)){
        if(!match(dir,uid)&&!(recovery&&only_paired(bus,uid)))return fail("Receipt or device changed. Reselect the same AirPods and use Recover recording route.");
        if(!set_member(bus,uid,BH_UID)||!await_restore(bus,bh))return fail("Restore did not finish. Stop playback and retry recovery.");
    }
    if(!retire(dir))return fail("Original device restored. Check the recording receipt.");
    puts("Normal monitoring restored. The previous AirPods route is released.");return 0;
}
static int route_dir(void){
    struct passwd *me=getpwuid(getuid());
    if(!me||!me->pw_dir)return -1;
    int dir=open(me->pw_dir,O_DIRECTORY|O_NOFOLLOW|O_RDONLY|O_CLOEXEC);
    struct stat s;
    const char *path[]={"Library","Application Support","Headphone Relay Universal"};
    for(U i=0;i<3;i++){
        int next=openat(dir,path[i],O_DIRECTORY|O_NOFOLLOW|O_RDONLY|O_CLOEXEC);close(dir);dir=next;
        if(dir<0||fstat(dir,&s)||s.st_uid!=getuid()){if(dir>=0)close(dir);return -1;}
    }
    return dir;
}
#if !defined(UNIT_TEST) && !defined(RELAY_MONITOR)
int main(int argc,char **argv){
    if(getuid()==0||getuid()!=geteuid()||argc!=2||!load_audio()||!libraries())return fail("Recording control is unavailable.");
    bool recover=!strcmp(argv[1],"--recover"),release=!strcmp(argv[1],"--release-automatic");
    if(!recover&&!release&&strcmp(argv[1],"--restore"))return 2;
    int dir=route_dir();
    if(dir<0)return fail("Check the installed monitor folder.");
    if(flock(dir,LOCK_EX|LOCK_NB))return fail("Another recording action is running.");
    struct stat s;
    if(!fstatat(dir,"auto-recording",&s,AT_SYMLINK_NOFOLLOW)){
        if((!recover&&!release)||!fstatat(dir,"recording-mode",&s,AT_SYMLINK_NOFOLLOW)||errno!=ENOENT)
            return fail("Recording receipts conflict. Check the installed monitor folder.");
        routeReceipt="auto-recording";
    }else if(release)return errno==ENOENT?0:2;
    if(release){
        // Only finish an interrupted automatic transition. No recovery
        // override, no targeting a different output or another owner.
        if(!match(dir,NULL))return fail("Check the automatic recording receipt.");
    }else if(active_capture())return fail("Stop the recording before recovery.");
    return reset_route(find_bus(),source_device(),dir,recover);
}
#endif
