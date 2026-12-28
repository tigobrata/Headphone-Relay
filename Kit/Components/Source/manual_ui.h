/* manual_ui.h: explicit Force Game Mode request. Include after `scratch`, `base`
   and ADDON. Intent is only an advisory POSIX write lock on byte 0 of the empty,
   watcher-created scratch file. Never creates, truncates, writes or removes it.
   The fd stays open while requested. Never open that file again while holding:
   closing any fd for it drops the lock. Closing the fd is the release. */
#pragma once
#include <fcntl.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/time.h>
extern int proc_pidpath(int,void*,unsigned);
static int manual_fd=-1;
static bool manual_path(char *p){return scratch[0]=='/'&&snprintf(p,PATH_MAX,"%slive-audio-gm.manual",scratch)<PATH_MAX;}
static bool manual_plain(const struct stat *s){
    return S_ISREG(s->st_mode)&&(s->st_mode&07777)==0600&&s->st_uid==getuid()&&s->st_nlink==1&&s->st_size==0;
}
/* A private directory we own and a plain request file at the path. */
static bool manual_at(const char *p,struct stat *l){
    struct stat d;
    return !stat(scratch,&d)&&S_ISDIR(d.st_mode)&&d.st_uid==getuid()&&!(d.st_mode&077)&&!lstat(p,l)&&manual_plain(l);
}
static bool manual_same(int fd,const char *p){
    struct stat l,f;
    return manual_at(p,&l)&&!fstat(fd,&f)&&manual_plain(&f)&&f.st_dev==l.st_dev&&f.st_ino==l.st_ino;
}
static void manual_disable(void){if(manual_fd>=0)close(manual_fd);manual_fd=-1;}
/* Held and still the same verified file. Drops a replaced or removed request. */
static bool manual_enabled(void){
    char p[PATH_MAX];
    if(manual_fd>=0&&!(manual_path(p)&&manual_same(manual_fd,p)))manual_disable();
    return manual_fd>=0;
}
/* Lock, re-verify, then wake the watcher (NOTE_ATTRIB). Any failure holds nothing. */
static bool manual_enable(void){
    char p[PATH_MAX];struct stat l;
    if(manual_fd>=0)return manual_enabled();
    if(!manual_path(p)||!manual_at(p,&l))return false;
    int fd=open(p,O_RDWR|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
    if(fd<0)return false;
    struct flock k={.l_start=0,.l_len=1,.l_type=F_WRLCK,.l_whence=SEEK_SET};
    if(fd<3||!manual_same(fd,p)||fcntl(fd,F_SETLK,&k)||!manual_same(fd,p)||futimes(fd,NULL)){close(fd);return false;}
    manual_fd=fd;return true;
}
/* Read-only row text. Only a fresh (<=7 s) report from the installed watcher counts. */
static const char *manual_status(void){
    static const char *const said[][2]={
        {"Manual. Waiting for stereo AirPods.","Waiting for stereo AirPods"},
        {"Manual. Requesting Game Mode.","Requesting Game Mode…"},
        {"Manual. Game Mode signal on.","Game Mode signal on"},
        {"Manual. Game Mode already active.","Game Mode already active"},
        {"Manual. Game Mode unavailable.","Game Mode unavailable"},
        {"Playing. Game Mode signal on. Verify Bluetooth timing separately.","Playing · Game Mode signal on"}};
    char p[PATH_MAX],w[PATH_MAX],exe[4096],line[512];struct stat st;
    const char *unsure="Status uncertain";
    if(snprintf(p,sizeof p,"%slive-audio-gm.state",scratch)>=(int)sizeof p||
       snprintf(w,sizeof w,"%s/" ADDON "Watcher",base)>=(int)sizeof w)return unsure;
    int fd=open(p,O_NOFOLLOW|O_NONBLOCK|O_RDONLY|O_CLOEXEC);
    if(fd<0)return unsure;
    bool ok=!fstat(fd,&st)&&S_ISREG(st.st_mode)&&st.st_nlink==1&&st.st_uid==getuid()&&
         st.st_size>0&&st.st_size<(off_t)sizeof line&&read(fd,line,st.st_size)==st.st_size;
    close(fd);if(!ok)return unsure;
    line[st.st_size]=0;line[strcspn(line,"\r\n")]=0;
    int pid=0,offset=0;long long stamp=0,now=time(NULL);
    if(sscanf(line,"%9d %12lld %n",&pid,&stamp,&offset)!=2||pid<2||!offset||stamp>now||now-stamp>7||
       proc_pidpath(pid,exe,sizeof exe)<=0||strcmp(exe,w))return unsure;
    for(size_t i=0;i<sizeof said/sizeof *said;i++)if(!strcmp(line+offset,said[i][0]))return said[i][1];
    return "Request pending";
}
