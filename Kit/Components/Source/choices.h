/* Preferences are two private, empty files, like prefer-internal-mic.
   They cannot request Game Mode. Only the running and verified panel can
   hold the separate request lock. Never follow links or write a payload. */
#pragma once
enum Choice { SHORT_PATH, UNIVERSAL };
static bool useShort,universal;
static const char *choice_name(enum Choice k){
    return k==SHORT_PATH?"lower-latency.enabled":"universal.enabled";
}
static int choice_dir(void){
    if(base[0]!='/')return -1;
    const char *parts[]={base,"Library","Application Support","Live AirPods"};
    int fd=-1;
    for(int i=0;i<4;i++){
        int next=openat(i?fd:AT_FDCWD,parts[i],O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
        if(fd>=0)close(fd);
        struct stat st;
        if(next<0)return -1;
        if(fstat(next,&st)||!S_ISDIR(st.st_mode)||st.st_uid!=getuid()||(st.st_mode&0022)){
            close(next);return -1;
        }
        fd=next;
    }
    return fd;
}
static int choice_read(int d,enum Choice k){
    struct stat s;
    if(fstatat(d,choice_name(k),&s,AT_SYMLINK_NOFOLLOW))return errno==ENOENT?0:-1;
    return manual_plain(&s)?1:-1;
}
static void load_choices(void){
    int d=choice_dir();
    useShort=d>=0&&choice_read(d,SHORT_PATH)==1;
    universal=d>=0&&choice_read(d,UNIVERSAL)==1;
    if(d>=0)close(d);
}
static bool save_choice(enum Choice k,bool on){
    int d=choice_dir();
    if(d<0)return false;
    int was=choice_read(d,k);
    bool ok=was>=0;
    if(ok&&was!=on){
        if(on){
            int f=openat(d,choice_name(k),O_WRONLY|O_NOFOLLOW|O_CREAT|O_EXCL|O_CLOEXEC,0600);
            ok=f>=0;
            if(ok)close(f);
        }else ok=!unlinkat(d,choice_name(k),0);
    }
    ok=ok&&choice_read(d,k)==on;
    close(d);
    if(ok){if(k==SHORT_PATH)useShort=on;else universal=on;}
    return ok;
}
static bool on_handoff(void){
    char p[PATH_MAX];struct stat st;
    return scratch[0]!='/'||snprintf(p,sizeof p,"%slive-airpods-monitor.pause",scratch)>=(int)sizeof p||
        !lstat(p,&st)||errno!=ENOENT;
}
static bool automatic_allowed(void){
    return useShort&&state==READY&&!busy()&&!quitting&&!switching&&!after_lower&&!requested&&!latency_running();
}
/* Reacquire on login, resume or observer restart. Release the live lock
   immediately on loss of readiness. A saved option is never proof of a signal. */
static double retryAt;
static void sync_universal(double now){
    bool suspending=job==OFF||job==HANDOFF||job==REMOVE||job==RESET||job==SETUP;
    if(!universal||state!=READY||quitting||switching||after_lower||suspending||on_handoff()){
        manual_disable();retryAt=0;return;
    }
    if(!manual_enabled()&&now>=retryAt){
        retryAt=manual_enable()?0:now+1.;
    }
}
