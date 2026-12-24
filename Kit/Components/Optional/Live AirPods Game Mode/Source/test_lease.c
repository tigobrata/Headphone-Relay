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
