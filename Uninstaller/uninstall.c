/* This app accepts no file arguments. The signed launcher contains a manifest
   of exactly one edition. Only that app's own removal routine may run. */
#include "native.h"
#include <dirent.h>
#include "package.h"
static char target[PATH_MAX],kit[PATH_MAX],userenv[300],tmpenv[PATH_MAX+12];
static struct stat initial;
static bool dialog(const char *title,const char *copy,bool ask){
    Obj alert=N(obj("NSAlert"),"init");
    Obj icon=FN(Obj,Obj,Obj)(cls("NSImage"),sel("imageWithSystemSymbolName:accessibilityDescription:"),str("trash"),str("Uninstall"));
    if(icon)SET(alert,"setIcon:",icon);
    SET(alert,"setMessageText:",str(title));
    SET(alert,"setInformativeText:",str(copy));
    O(alert,"addButtonWithTitle:",str(ask?"Cancel":"OK"));
    if(ask){
        Obj remove=O(alert,"addButtonWithTitle:",str("Uninstall"));
        BOOL(remove,"setHasDestructiveAction:",1);
    }
    I reply=FN(I)(alert,sel("runModal"));
    N(alert,"release");return ask&&reply==1001;
}
static bool hashes(int dir,const char *file,size_t index){
    int f=openat(dir,file,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
    if(f<0)return false;
    struct stat s;
    unsigned char *(*digest)(const void*,unsigned,unsigned char*)=dlsym(RTLD_DEFAULT,"CC_SHA256");
    bool ok=digest&&!fstat(f,&s)&&S_ISREG(s.st_mode)&&s.st_nlink==1&&s.st_size==manifest[index].size&&
        s.st_size>=0&&s.st_size<16777216&&!(s.st_mode&0022)&&
        (s.st_mode&0111)==manifest[index].executable;
    if(ok){
        unsigned char *buf=malloc((size_t)s.st_size+1),sum[32];
        ok=buf&&read(f,buf,(size_t)s.st_size+1)==s.st_size&&digest(buf,(unsigned)s.st_size,sum)&&!memcmp(sum,manifest[index].sum,32);
        free(buf);
    }
    close(f);
    return ok;
}
static bool walk(int parent,const char *part,int *count){
    DIR *d=fdopendir(dup(parent));
    if(!d)return false;
    bool ok=true;
    for(;;){
        errno=0;
        struct dirent *entry=readdir(d);
        if(!entry){if(errno)ok=false;break;}
        const char *name=entry->d_name;
        if(!strcmp(name,".")||!strcmp(name,".."))continue;
        char path[PATH_MAX];struct stat st;
        if(snprintf(path,sizeof path,"%s%s%s",part,*part?"/":"",name)>=sizeof path||
           fstatat(parent,name,&st,AT_SYMLINK_NOFOLLOW)){ok=false;break;}
        size_t i=0;
        while(i<NITEMS&&strcmp(path,manifest[i].name))i++;
        if(i==NITEMS||++*count>NITEMS){ok=false;break;}
        if(S_ISDIR(st.st_mode)&&manifest[i].size<0){
            int sub=openat(parent,name,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
            if(sub<0){ok=false;break;}
            ok=walk(sub,path,count);
            close(sub);
        }else ok=S_ISREG(st.st_mode)&&manifest[i].size>=0&&hashes(parent,name,i);
        if(!ok)break;
    }
    closedir(d);return ok;
}
static bool exact(void){
    struct stat st;int count=0;
    char resolved[PATH_MAX];
    if(!realpath(target,resolved)||strcmp(resolved,target)||lstat(target,&st)||!S_ISDIR(st.st_mode)||
       st.st_dev!=initial.st_dev||st.st_ino!=initial.st_ino||st.st_uid!=getuid())return false;
    int f=open(target,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    if(f<0)return false;
    bool ok=!fstat(f,&st)&&st.st_ino==initial.st_ino&&st.st_dev==initial.st_dev&&
        walk(f,"",&count)&&count==NITEMS;
    close(f);
    return ok&&verify(target);
}
static int find_target(void){
    char alt[PATH_MAX];struct stat a,b;
    if(snprintf(target,sizeof target,"/Applications/%s.app",PRODUCT)>=sizeof target||
       snprintf(alt,sizeof alt,"%s/Applications/%s.app",home,PRODUCT)>=sizeof alt)return -1;
    bool system=!lstat(target,&a);
    if(!system&&errno!=ENOENT)return -1;
    bool local=!lstat(alt,&b);
    if(!local&&errno!=ENOENT)return -1;
    if(system&&local)return -1;
    if(!system&&!local)return 0;
    if(local)strlcpy(target,alt,sizeof target);
    initial=local?b:a;
    if(snprintf(kit,sizeof kit,"%s/Contents/Resources/Kit/Components",target)>=sizeof kit)return -1;
    return exact()?1:-1;
}
static bool running(void){
    Obj apps=O(cls("NSRunningApplication"),"runningApplicationsWithBundleIdentifier:",str(APP_ID));
    return FN(I)(apps,sel("count"))!=0;
}
static bool launch(char *message,size_t n){
    if(!exact()||chdir(kit))return false;
    int p[2];
    if(pipe(p))return false;
    char *args[]={"/bin/zsh","-f","./Uninstall.command",NULL};
    posix_spawn_file_actions_t actions;
    int err=posix_spawn_file_actions_init(&actions);
    pid_t pid=0;
    posix_spawnattr_t attr;
    int attr_error=posix_spawnattr_init(&attr);
    if(!err){
        err=attr_error||posix_spawnattr_setflags(&attr,POSIX_SPAWN_CLOEXEC_DEFAULT)||
            p[0]<3||p[1]<3||fcntl(p[0],F_SETFL,O_NONBLOCK)<0||
            posix_spawn_file_actions_addclose(&actions,p[0])||
            posix_spawn_file_actions_adddup2(&actions,p[1],1)||
            posix_spawn_file_actions_adddup2(&actions,p[1],2)||
            posix_spawn_file_actions_addclose(&actions,p[1])||
            posix_spawn(&pid,args[0],&actions,&attr,args,envp);
        posix_spawn_file_actions_destroy(&actions);
    }
    if(!attr_error)posix_spawnattr_destroy(&attr);
    close(p[1]);(void)chdir("/");
    if(err||pid<=1){close(p[0]);return false;}
    int rc=0;size_t used=0;pid_t done=0;
    while(true){
        char b[1024];ssize_t r;
        while((r=read(p[0],b,sizeof b))>0){
            size_t take=(size_t)r<n-1-used?(size_t)r:n-1-used;
            memcpy(message+used,b,take);used+=take;message[used]=0;
        }
        if(done)break;
        done=waitpid(pid,&rc,WNOHANG);
        if(done<0&&errno==EINTR)done=0;
        if(!done)events(.045);
    }
    close(p[0]);
    return done==pid&&WIFEXITED(rc)&&!WEXITSTATUS(rc);
}
static Obj progress(void){
    Box b={0,0,350,118};
    Obj window=FN(Obj,Box,I,I,signed char)(obj("NSWindow"),sel("initWithContentRect:styleMask:backing:defer:"),b,1L,2L,0);
    SET(window,"setTitle:",str("Uninstall " PRODUCT));
    Obj host=N(window,"contentView"),ink=N(cls("NSColor"),"labelColor");
    label(host,(Box){24,73,308,22},"Removing relay components…",15,.25,ink);
    label(host,(Box){24,49,310,20},"macOS may ask you to approve this step.",13,.01,ink);
    Obj bar=FN(Obj,Box)(obj("NSProgressIndicator"),sel("initWithFrame:"),(Box){24,20,302,17});
    BOOL(bar,"setIndeterminate:",1);SET(host,"addSubview:",bar);SET(bar,"startAnimation:",NULL);
    N(window,"center");SET(window,"makeKeyAndOrderFront:",NULL);N(window,"display");
    return window;
}
static bool recycle(void){
    if(running()||!exact())return false;
    Obj manager=N(cls("NSFileManager"),"defaultManager");
    Obj url=O(cls("NSURL"),"fileURLWithPath:",str(target));
    return url&&FN(signed char,Obj,Obj*,Obj*)(manager,sel("trashItemAtURL:resultingItemURL:error:"),url,NULL,NULL);
}
int main(int argc,char **argv){
    bool check=argc==2&&!strcmp(argv[1],"--check");
    if((argc!=1&&!check)||!paths("/Contents/MacOS/Uninstall")||!verify(ownBundle))return 2;
    struct passwd *me=getpwuid(getuid());
    char tmp[PATH_MAX];size_t len=confstr(_CS_DARWIN_USER_TEMP_DIR,tmp,sizeof tmp);
    if(!len||len>sizeof tmp||!me||!me->pw_name||snprintf(userenv,sizeof userenv,"USER=%s",me->pw_name)>=sizeof userenv)return 2;
    snprintf(tmpenv,sizeof tmpenv,"TMPDIR=%s",tmp);envp[3]=userenv;envp[4]=tmpenv;
    int found=find_target();
    if(check){puts(found==1?"verified":found==0?"absent":"unverified");return found==1?0:3;}
    if(!native())return 2;
    N(app,"finishLaunching");BOOL(app,"activateIgnoringOtherApps:",1);
    if(found!=1){
        dialog(found==0?PRODUCT " is missing":"Check the installed copy",
          found==0?"If you already moved the app to the Trash, put the original app back in Applications and try again. Otherwise there is no app to remove.":"Keep one original copy from this download in Applications. If you have a different build, use its own Settings → Maintenance → Uninstall. Nothing was changed.",false);
        return 3;
    }
    if(running()){
        dialog("Quit " PRODUCT " first","Choose a different audio output in every app. Quit " PRODUCT " with Command-Q, then reopen this uninstaller.",false);
        return 3;
    }
    if(!dialog("Uninstall " PRODUCT "?","Stop playback and select a different output in your audio apps first.\n\nThis removes the relay and login helpers, restores saved Game Mode preferences and moves " PRODUCT " to the Trash. macOS may ask for approval. BlackHole, projects and backups stay in place.",true))return 0;
    char message[8192]={0};
    Obj wait=progress();
    bool removed=!running()&&launch(message,sizeof message);
    SET(wait,"orderOut:",NULL);
    if(!removed){
        dialog("Couldn’t finish uninstalling",*message?message:"Close the relay and check the installed copy before trying again.",false);
        return 4;
    }
    if(strstr(message,"The audio output was left in place:")){
        dialog("Check the audio output","The helpers were removed. The audio device could not be verified and was left in place. Check BlackHole and the output in Audio MIDI Setup. Keep the app and retry after checking the device.",false);
        return 4;
    }
    if(!recycle()){
        dialog("Setup removed","The app could not be moved automatically. Quit it, then move the app and this uninstaller to the Trash in Finder.",false);
        return 5;
    }
    dialog(PRODUCT " removed","BlackHole, your projects and saved backups are untouched. You can move this uninstaller to the Trash.",false);
    return 0;
}
