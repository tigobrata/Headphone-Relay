/* latency_session.h: nonblocking client for the low-latency route session.
   Include once after the system includes. Single-threaded, with no AppKit use.
   Protocol (same as RouteGuard): the parent spawns `<helper> --session` and writes
   'D' to its stdin to arm it. The helper prints CONNECTING, WARMING, READY, CAPTURING,
   RETURNING and then RESTORED | CANCELLED | ERROR <text> | RECOVER. Exit codes:
   0 ok, 2 preflight, 3 error with the route closed, 6 recover. Closing stdin (our
   control pipe) asks it to restore and exit. Exiting the parent does the same.
   State: latency_pid > 0 until we reap it. latency_live is set only between READY
   and the next line or a stop. latency_label is the current UI text.
   Safety: every pipe end has FD_CLOEXEC and is >= 3. The child gets only fd 0/1
   (pipes) and fd 2 (/dev/null), via POSIX_SPAWN_CLOEXEC_DEFAULT. 'D' is written
   while we still hold the read end, so no SIGPIPE is possible. No signals are sent.
   waitpid only ever targets our own unreaped child. */
#ifndef LATENCY_SESSION_H
#define LATENCY_SESSION_H
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

static pid_t latency_pid;
static int latency_control=-1,latency_report=-1;
static bool latency_live,latency_halting;
static size_t latency_used;
static char latency_buf[256],latency_last[256],latency_note[256];
static const char *latency_label="Off";

static void latency_close(int *fd){if(*fd>=0)close(*fd);*fd=-1;}
static bool latency_running(void){return latency_pid>0;}
static bool latency_ready(void){return latency_pid>0&&latency_live&&!latency_halting;}
/* True while a running helper is stopping or has reported RETURNING. */
static bool latency_restoring(void){return latency_pid>0&&(latency_halting||!strcmp(latency_last,"RETURNING"));}
static const char *latency_status(void){return latency_label;}

/* Present fixed status messages supplied by the bundled guard. */
static void latency_say(const char *m){
    snprintf(latency_note,sizeof latency_note,"%s",m);
    latency_label=latency_note;
}
static void latency_take(const char *s){
    if(!*s)return;
    snprintf(latency_last,sizeof latency_last,"%s",s);
    bool capturing=!strcmp(s,"CAPTURING");
    latency_live=!latency_halting&&(capturing||!strcmp(s,"READY"));
    if(latency_live)latency_label=capturing?"Recording · One audio path":"Lower latency active";
    else if(!strcmp(s,"RETURNING"))latency_label="Restoring standard audio…";
    else if(!latency_halting&&!strcmp(s,"CONNECTING"))latency_label="Connecting to AirPods…";
    else if(!latency_halting&&!strcmp(s,"WARMING"))latency_label="Verifying Game Mode…";
}
static void latency_drain(void){
    char chunk[256];ssize_t n;
    while(latency_report>=0&&(n=read(latency_report,chunk,sizeof chunk))>0)
        for(ssize_t i=0;i<n;i++){
            if(chunk[i]=='\n'){latency_buf[latency_used]=0;latency_used=0;latency_take(latency_buf);}
            else if(latency_used+1<sizeof latency_buf)latency_buf[latency_used++]=chunk[i];
        }
}

static bool latency_start(const char *absolute_helper,char **environment){
    if(latency_pid>0||!absolute_helper||absolute_helper[0]!='/')return false;
    int f[4]={-1,-1,-1,-1}; /* control read, control write, report read, report write */
    bool bad=pipe(f)||pipe(f+2);
    for(int i=0;i<4;i++)if(f[i]>=0){int h=fcntl(f[i],F_DUPFD_CLOEXEC,3);close(f[i]);f[i]=h;bad=bad||h<0;}
    int fl=bad?-1:fcntl(f[2],F_GETFL);
    bad=bad||fl<0||fcntl(f[2],F_SETFL,fl|O_NONBLOCK)<0;
    pid_t pid=0;
    if(!bad){
        posix_spawn_file_actions_t fa;posix_spawnattr_t at;sigset_t mask;sigemptyset(&mask);
        char *none[]={NULL},*args[]={(char*)absolute_helper,(char*)"--session",NULL};
        bool fok=!posix_spawn_file_actions_init(&fa),aok=!posix_spawnattr_init(&at);
        bad=!fok||!aok||posix_spawn_file_actions_adddup2(&fa,f[0],0)||posix_spawn_file_actions_adddup2(&fa,f[3],1)||
            posix_spawn_file_actions_addopen(&fa,2,"/dev/null",O_WRONLY,0)||posix_spawnattr_setsigmask(&at,&mask)||
            posix_spawnattr_setflags(&at,(short)(POSIX_SPAWN_CLOEXEC_DEFAULT|POSIX_SPAWN_SETSIGMASK))||
            posix_spawn(&pid,absolute_helper,&fa,&at,args,environment?environment:none);
        if(fok)posix_spawn_file_actions_destroy(&fa);
        if(aok)posix_spawnattr_destroy(&at);
    }
    if(!bad){ /* Arm only after a successful spawn. f[0] is still open, so this cannot EPIPE. */
        ssize_t w;
        do w=write(f[1],"D",1);while(w<0&&errno==EINTR);
        if(w!=1)latency_close(&f[1]); /* the helper sees EOF, exits 2, and update reports -1 */
    }
    latency_close(&f[0]);latency_close(&f[3]);
    if(bad){
        latency_close(&f[1]);latency_close(&f[2]);
        latency_label="Couldn’t start the helper. Reopen the app.";
        return false;
    }
    latency_pid=pid;latency_control=f[1];latency_report=f[2];
    latency_used=0;latency_last[0]=0;latency_live=latency_halting=false;
    latency_label="Checking playback…";
    return true;
}

/* Safe to call at any time. The helper restores the route when its stdin closes. */
static void latency_stop(void){
    latency_live=false;
    if(latency_pid<=0||latency_halting)return;
    latency_halting=true;
    latency_close(&latency_control);
    latency_label="Stopping…";
}

static int latency_update(void){
    if(latency_pid<=0)return 0;
    int st=0;
    latency_drain();
    pid_t p=waitpid(latency_pid,&st,WNOHANG);
    if(!p||(p<0&&errno==EINTR))return 0;
    latency_drain(); /* the child exited, so all of its output is already buffered */
    if(latency_used){latency_buf[latency_used]=0;latency_used=0;latency_take(latency_buf);}
    latency_close(&latency_control);latency_close(&latency_report);
    latency_pid=0;latency_live=latency_halting=false;
    int code=p>0&&WIFEXITED(st)?WEXITSTATUS(st):-1;
    const char *s=latency_last;
    bool err=!strncmp(s,"ERROR ",6);
    if(!code&&(!strcmp(s,"RESTORED")||!strcmp(s,"CANCELLED"))){latency_label="Normal audio restored";return 1;}
    if((code==3&&err)||(code==2&&(err||!*s))){
        latency_say(err?s+6:"Couldn’t start the helper. Reopen the app.");
        return -1;
    }
    latency_label="Stop playback and check the audio route.";
    return -2;
}
#endif
