/* Test only the time-limited helper lifecycle. Never start the AppKit session. */
#define main sessionMain
#include "windowless.c"
#undef main
#undef NDEBUG
#include <assert.h>
#include <fcntl.h>
#include <sys/time.h>
#include <sys/wait.h>

int main(void){
    char *bad[]={"test","--during-live","2","../bad"};
    assert(sessionMain(4,bad)==2);
    char path[]="./ticket-XXXXXX";
    int fd=mkstemp(path);assert(fd>=0);
    manager=getpid();strlcpy(token,path,sizeof token);
    assert(valid());
    manager=1;assert(!valid());manager=getpid();
    assert(!fchmod(fd,0644));assert(!valid());
    assert(!fchmod(fd,0600));assert(valid());
    struct timeval t[2]={{time(NULL)-10,0},{time(NULL)-10,0}};
    assert(!futimes(fd,t));assert(!valid());
    assert(!futimes(fd,NULL));assert(valid());
    acknowledge=true;
    assert(!fstat(fd,&initial)&&valid());
    int lock=signal_ready();
    assert(lock>=0);close(lock);
    assert(!fchmod(fd,0644)&&signal_ready()<0&&!fchmod(fd,0600));
    assert(!link(path,"extra-hard-link")&&signal_ready()<0&&!unlink("extra-hard-link"));
    assert(!rename(path,"moved-token"));
    assert(!symlink("moved-token",path)&&signal_ready()<0&&!unlink(path));
    int other=open(path,O_CREAT|O_EXCL|O_RDWR,0600);
    assert(other>=0&&signal_ready()<0);
    close(other);assert(!unlink(path)&&!rename("moved-token",path));
    assert(!futimes(fd,t)&&signal_ready()<0&&!futimes(fd,NULL));
    assert(pwrite(fd,"x",1,0)==1&&signal_ready()<0&&!ftruncate(fd,0));
    assert(!fstat(fd,&initial)&&initial.st_size==0&&valid());
    puts("PASS readiness requires the original private, single-link, empty, unexpired lease");
    pid_t child=fork();assert(child>=0);
    if(!child){alarm(2);guard_loop(NULL);_exit(3);}
    usleep(160000);
    int status=0;assert(waitpid(child,&status,WNOHANG)==0);
    assert(!unlink(path));assert(!valid());
    assert(waitpid(child,&status,0)==child&&WIFEXITED(status)&&WEXITSTATUS(status)==0);
    close(fd);
    puts("PASS • helper guard, invalid lease, owner, permissions, stale lease, refresh, automatic exit after release");
    return 0;
}
