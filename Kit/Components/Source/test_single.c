#define UNIT_TEST
#include "single.c"
#undef NDEBUG
#include <assert.h>
#include <dirent.h>
int main(void){
    assert(load_audio()&&libraries());
    assert(safe_uid("00-00-00-00-00-00:output"));
    assert(!safe_uid("other'><tag>")&&!safe_uid("")&&!safe_uid("path/test"));
    assert(!composition("other<&",false));
    Obj b=composition(BH_UID,true),a=composition("example:output",false);
    assert(b&&a&&!eq(a,b));CFRelease(a);CFRelease(b);
    char root[]="test-receipt.XXXXXXXX";assert(mkdtemp(root));
    int dir=open(root,O_DIRECTORY|O_RDONLY);assert(dir>=0);
    assert(!match(dir,NULL));assert(mark(dir,"example:output"));assert(!mark(dir,"other"));
    assert(match(dir,NULL)&&match(dir,"example:output")&&!match(dir,"other"));
    assert(!linkat(dir,"recording-mode",dir,"extra",0));assert(!match(dir,NULL));
    assert(!unlinkat(dir,"extra",0)&&!unlinkat(dir,"recording-mode",0));
    assert(!symlinkat("other",dir,"recording-mode"));
    assert(!mark(dir,"other")&&!match(dir,NULL));
    assert(!unlinkat(dir,"recording-mode",0));assert(retire(dir));
    int fd=openat(dir,"recording-mode",O_WRONLY|O_CREAT|O_EXCL,0600);assert(fd>=0);
    assert(write(fd,"short",5)==5);close(fd);
    assert(!match(dir,NULL)&&retire(dir));
    assert(faccessat(dir,"recording-mode",F_OK,0)&&errno==ENOENT);
    assert(mark(dir,"example:output")&&archive_marker(dir));
    assert(faccessat(dir,"recording-mode",F_OK,0)&&errno==ENOENT);
    close(dir);
    DIR *handle=opendir(root);assert(handle);struct dirent *entry;int kept=0;
    while((entry=readdir(handle))){
        if(strncmp(entry->d_name,"Before-RecordingRecovery-",25))continue;
        int saved=openat(dirfd(handle),entry->d_name,O_RDONLY|O_NOFOLLOW|O_DIRECTORY);
        assert(saved>=0);
        fd=openat(saved,"preserved",O_RDONLY|O_NOFOLLOW);assert(fd>=0);
        char bytes[43]={0};ssize_t n=read(fd,bytes,sizeof bytes);
        assert((n==5&&!strcmp(bytes,"short"))||(n==42&&!memcmp(bytes,TAG,10)));close(fd);
        assert(!unlinkat(saved,"preserved",0));close(saved);
        assert(!unlinkat(dirfd(handle),entry->d_name,AT_REMOVEDIR));kept++;
    }
    closedir(handle);assert(kept==2&&!rmdir(root));
    puts("PASS • exact device binding, exclusive receipt, recovery archive, foreign and linked paths");
}
