/* This is an optional application restriction, never proof of routing.
   The live Core Audio graph must also show a single producer on our running
   output-only bus. The same code is compiled into the independent helpers. */
#pragma once
#include <stdbool.h>
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <pwd.h>
#include <time.h>

#define HR_SOURCE_FILE "source-app"
#define HR_SOURCE_PREFIX "HRSource1 "
enum { HR_ID_SIZE=256, HR_BLOCK=-1, HR_AUTO=0, HR_PIN=1 };
typedef struct {int mode;char id[HR_ID_SIZE];} SourceChoice;
static SourceChoice sourceChoice;
static bool source_id_valid(const char *id){
    if(!id)return false;
    size_t n=strnlen(id,HR_ID_SIZE);
    if(!n||n==HR_ID_SIZE||id[0]=='.'||id[n-1]=='.'||!strchr(id,'.')||strstr(id,".."))return false;
    for(size_t i=0;i<n;i++){
        unsigned char c=id[i];
        if(!(c>='a'&&c<='z')&&!(c>='A'&&c<='Z')&&!(c>='0'&&c<='9')&&!strchr("-._",c))return false;
    }
    const char *reserved[]={"local.live-airpods","local.hr-universal","local.headphonerelay.","com.apple.audio.","com.apple.coreaudio","com.apple.replayd","com.apple.ScreenCaptureKit.","com.apple.screencapture"};
    for(size_t i=0;i<sizeof reserved/sizeof reserved[0];i++)
        if(!strncasecmp(id,reserved[i],strlen(reserved[i])))return false;
    return true;
}
static bool source_allowed(const char *id){
    return source_id_valid(id)&&(sourceChoice.mode==HR_AUTO||
           (sourceChoice.mode==HR_PIN&&!strcmp(id,sourceChoice.id)));
}
static int source_directory(void){
    struct passwd *me=getpwuid(getuid());
    if(!me||!me->pw_dir||getuid()!=geteuid()||getuid()==0)return -1;
    int flags=O_DIRECTORY|O_NOFOLLOW|O_RDONLY|O_CLOEXEC;
    int fd=open(me->pw_dir,flags);
    const char *path[]={"Library","Application Support","Headphone Relay Universal"};
    for(size_t i=0;fd>=0&&i<3;i++){
        int next=openat(fd,path[i],flags);close(fd);fd=next;
        struct stat st;
        if(fd>=0&&(fstat(fd,&st)||st.st_uid!=getuid())){close(fd);return -1;}
    }
    return fd;
}
static SourceChoice source_choice_at(int dir){
    SourceChoice bad={.mode=HR_BLOCK};
    if(dir<0)return bad;
    int fd=openat(dir,HR_SOURCE_FILE,O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
    if(fd<0)return errno==ENOENT?(SourceChoice){.mode=HR_AUTO}:bad;
    char data[HR_ID_SIZE+sizeof HR_SOURCE_PREFIX];
    const size_t head=sizeof HR_SOURCE_PREFIX-1;
    struct stat s;
    bool ok=!fstat(fd,&s)&&S_ISREG(s.st_mode)&&s.st_uid==getuid()&&s.st_nlink==1&&
        (s.st_mode&07777)==0600&&s.st_size>(off_t)(head+1)&&s.st_size<(off_t)sizeof data&&
        read(fd,data,sizeof data)==s.st_size;
    close(fd);
    if(!ok||memcmp(data,HR_SOURCE_PREFIX,head)||data[s.st_size-1]!='\n'||memchr(data,0,s.st_size))return bad;
    data[s.st_size-1]=0;
    if(!source_id_valid(data+head))return bad;
    SourceChoice answer={.mode=HR_PIN};
    strlcpy(answer.id,data+head,sizeof answer.id);
    return answer;
}
/* Only a deliberate change in Settings persists an identifier. A bad record
   blocks playback instead of silently switching back to all applications. */
static bool source_change_at(int dir,SourceChoice before,const char *id){
    if(dir<0||before.mode==HR_BLOCK||(id&&!source_id_valid(id)))return false;
    SourceChoice current=source_choice_at(dir);
    if(current.mode!=before.mode||strcmp(current.id,before.id))return false;
    if(!id)return current.mode==HR_AUTO||!unlinkat(dir,HR_SOURCE_FILE,0);
    if(current.mode==HR_PIN&&!strcmp(current.id,id))return true;
    char tmp[64],text[HR_ID_SIZE+sizeof HR_SOURCE_PREFIX];
    int n=snprintf(text,sizeof text,HR_SOURCE_PREFIX "%s\n",id);
    if(n<=0||n>=(int)sizeof text)return false;
    snprintf(tmp,sizeof tmp,".source-%08x%08x",arc4random(),arc4random());
    int fd=openat(dir,tmp,O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC|O_WRONLY,0600);
    if(fd<0)return false;
    bool ok=!fchmod(fd,0600)&&write(fd,text,n)==n&&!fsync(fd);
    if(close(fd))ok=false;
    SourceChoice check=source_choice_at(dir);
    if(ok&&check.mode==before.mode&&!strcmp(check.id,before.id)&&
       !renameatx_np(dir,tmp,dir,HR_SOURCE_FILE,current.mode==HR_AUTO?RENAME_EXCL:0))return true;
    unlinkat(dir,tmp,0);
    return false;
}
static void refresh_source_choice(void){
#ifndef UNIT_TEST
    /* Control thread only. No preferences, locks or file I/O in sample callbacks. */
    static struct timespec previous;
    struct timespec now;
    if(!clock_gettime(CLOCK_MONOTONIC,&now)){
        if(previous.tv_sec&&now.tv_sec>=previous.tv_sec&&now.tv_sec-previous.tv_sec<2&&
           (now.tv_sec-previous.tv_sec)*1000000000LL+now.tv_nsec-previous.tv_nsec<300000000LL)return;
        previous=now;
    }
    int fd=source_directory();
    sourceChoice=source_choice_at(fd);
    if(fd>=0)close(fd);
#endif
}
