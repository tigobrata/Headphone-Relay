/* Exercise the lock and process check with a test child. No app, UI, audio or system change. */
#define main guardEntry
#define proc_pidpath fake_pidpath
#include "guard.c"
#undef proc_pidpath
#undef main
#undef NDEBUG
#include <assert.h>

static int different;
int fake_pidpath(int pid,void *path,uint32_t cap){
    if(pid<=1)return 0;
    int n=snprintf(path,cap,"%s/Contents/MacOS/%s",helperPath,different?"Other":"Session");
    return n>0&&(unsigned)n<cap?n:0;
}
int main(void){
    char dir[]="./ready.XXXXXX";
    assert(mkdtemp(dir)&&!chdir(dir));
    assert(!mkdir("Contents",0700)&&!mkdir("Contents/MacOS",0700));
    assert(!close(open("Contents/MacOS/Session",O_CREAT|O_EXCL|O_WRONLY,0600)));
    assert(!close(open("Contents/MacOS/Other",O_CREAT|O_EXCL|O_WRONLY,0600)));
    strcpy(helperPath,".");
    strcpy(leaseName,"ticket.XXXXXX");
    leaseFd=mkstemp(leaseName);
    assert(leaseFd>=0&&!fchmod(leaseFd,0600)&&owned_lease()&&ready_owner()==0&&!session_alive());
    int ready[2],quit[2],control[2];
    assert(!pipe(ready)&&!pipe(quit)&&!pipe(control));
    assert(dup2(control[0],0)==0);
    assert(!wait_for_session(nanos()+2000000ULL));
    pid_t child=fork();assert(child>=0);
    if(!child){
        alarm(5);close(ready[0]);close(quit[1]);close(leaseFd);
        int f=open(leaseName,O_RDONLY|O_NOFOLLOW|O_NONBLOCK);
        struct flock lock={.l_start=0,.l_len=1,.l_whence=SEEK_SET,.l_type=F_RDLCK};
        char c;
        if(f<0||fcntl(f,F_SETLK,&lock)||write(ready[1],"r",1)!=1||read(quit[0],&c,1)!=1)_exit(2);
        _exit(0);
    }
    close(ready[1]);close(quit[0]);
    char c;assert(read(ready[0],&c,1)==1&&c=='r');
    different=1;assert(ready_owner()<0&&!wait_for_session(nanos()+1000000000ULL));
    different=0;assert(ready_owner()==child);
    stopping=1;assert(!wait_for_session(nanos()+1000000000ULL));stopping=0;
    assert(wait_for_session(nanos()+1000000000ULL)&&session_alive()&&helperPID==child);
    helperPID=child+1;assert(!session_alive());helperPID=child;
    assert(!rename(leaseName,"saved")&&!session_alive());
    assert(!close(open(leaseName,O_CREAT|O_EXCL|O_WRONLY,0600))&&!session_alive());
    assert(!unlink(leaseName)&&!rename("saved",leaseName)&&session_alive());
    assert(!fchmod(leaseFd,0644)&&!session_alive()&&!fchmod(leaseFd,0600));
    assert(write(quit[1],"q",1)==1);
    int status=0;
    assert(waitpid(child,&status,0)==child&&WIFEXITED(status)&&!WEXITSTATUS(status));
    assert(!session_alive()&&ready_owner()==0);
    close(quit[1]);close(ready[0]);close(control[1]);close(control[0]);
    release_lease();assert(!helperPID&&!owned_lease());
    assert(!unlink("Contents/MacOS/Other")&&!unlink("Contents/MacOS/Session"));
    assert(!rmdir("Contents/MacOS")&&!rmdir("Contents")&&!chdir("..")&&!rmdir(dir));
    puts("PASS live readiness, deadline, cancellation, wrong process, replacement, ownership, exit and removal");
}
