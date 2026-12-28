/* Isolated panel lifetime and wake checks. No Core Audio, AppKit or games. */
#define UNIT_TEST 1
#define proc_pidpath fake_panel_path
#include "control.c"
#undef proc_pidpath
#include <sys/socket.h>
#undef NDEBUG
#include <assert.h>

static int panelOK=1;
int fake_panel_path(int pid,void *path,uint32_t cap){
    assert(pid>1);
    return (int)strlcpy(path,panelOK?"/test/Headphone Relay.app/Contents/MacOS/LiveAirPodsSetup":
                                      "/test/Other.app/Contents/MacOS/Other",cap);
}
static void expect(int fd,char expected){
    char c=0;
    assert(read(fd,&c,1)==1&&c==expected);
}
static void check_wake(int q){
    int comm[2];assert(!socketpair(AF_UNIX,SOCK_STREAM,0,comm));
    pid_t pid=fork();assert(pid>=0);
    if(!pid){
        close(comm[0]);close(q);close(manualFD);
        int f=open(manualName,O_RDWR|O_NONBLOCK|O_NOFOLLOW|O_CLOEXEC);
        struct flock l={.l_start=0,.l_len=1,.l_whence=SEEK_SET,.l_type=F_WRLCK};
        assert(f>=0&&!fcntl(f,F_SETLK,&l)&&!futimes(f,NULL));
        assert(write(comm[1],"r",1)==1);
        expect(comm[1],'q');
        _exit(0); /* no explicit unlock */
    }
    close(comm[1]);expect(comm[0],'r');
    struct kevent e;struct timespec t={1,0};
    assert(kevent(q,NULL,0,&e,1,&t)==1&&e.ident==(uintptr_t)manualFD&&(e.fflags&NOTE_ATTRIB));
    assert(manual_requested());panelOK=0;assert(!manual_requested());panelOK=1;
    assert(!link(manualName,"alias"));assert(!manual_requested());assert(!unlink("alias"));
    assert(manual_requested());
    assert(write(comm[0],"q",1)==1);close(comm[0]);
    int result;assert(waitpid(pid,&result,0)==pid&&WIFEXITED(result)&&!WEXITSTATUS(result));
    assert(!manual_requested());
}
int main(void){
    char dir[]="./manual-XXXXXX";assert(mkdtemp(dir)&&!chdir(dir));
    strcpy(root,"./");int q=kqueue();assert(q>=0);
    manual_open(q);assert(manual_file()&&!manual_requested());
    check_wake(q);check_wake(q);
    assert(!rename(manualName,"moved"));
    int f=open(manualName,O_CREAT|O_EXCL|O_RDWR,0600);assert(f>=0);close(f);
    assert(!manual_file()&&!manual_requested());manual_close();
    assert(!unlink(manualName)&&!unlink("moved"));
    assert(!symlink("missing",manualName));
    manual_open(q);assert(!manual_file()&&!manual_requested());
    assert(!unlink(manualName));
    f=open(manualName,O_CREAT|O_EXCL|O_RDWR,0600);
    assert(f>=0&&write(f,"x",1)==1);close(f);
    manual_open(q);assert(!manual_file()&&!manual_requested());
    assert(!unlink(manualName));
    close(q);assert(!chdir("..")&&!rmdir(dir));
    puts("PASS manual wake on two activations, identity, release on exit, ownership and replacement checks");
    return 0;
}
