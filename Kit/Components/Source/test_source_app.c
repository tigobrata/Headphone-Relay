/* No access to preferences or the user's audio devices. */
#define UNIT_TEST
#include "app_choice.h"
#undef NDEBUG
#include <assert.h>

int main(void){
    char path[]="app-source.XXXXXX";
    assert(mkdtemp(path));
    int dir=open(path,O_DIRECTORY|O_RDONLY);
    assert(dir>=0);
    sourceChoice=source_choice_at(dir);
    assert(sourceChoice.mode==HR_AUTO);
    const char *apps[]={"com.ableton.live","com.apple.logic10","com.image-line.flstudio","org.example.future.editor","org.example.player","org.example.browser.audio"};
    for(unsigned i=0;i<sizeof apps/sizeof apps[0];i++)assert(source_allowed(apps[i]));
    const char *bad[]={"","audio","a.","../x","com.music..x","app.*","a.b/c","a.b\n","local.hr-universal-stereo","local.headphonerelay.universal","com.apple.replayd","com.apple.audio.coreaudiod"};
    for(unsigned i=0;i<sizeof bad/sizeof bad[0];i++){
        assert(!source_allowed(bad[i]));
        assert(!source_change_at(dir,sourceChoice,bad[i]));
    }
    SourceChoice automatic=sourceChoice;
    assert(source_change_at(dir,automatic,apps[3]));
    sourceChoice=source_choice_at(dir);
    assert(sourceChoice.mode==HR_PIN&&source_allowed(apps[3])&&!source_allowed(apps[0]));
    assert(!source_allowed("org.example.future.editor.fake"));
    assert(!source_change_at(dir,automatic,apps[1]));
    assert(source_change_at(dir,sourceChoice,apps[2]));
    sourceChoice=source_choice_at(dir);
    assert(sourceChoice.mode==HR_PIN&&source_allowed(apps[2])&&!source_allowed(apps[3]));
    assert(!linkat(dir,HR_SOURCE_FILE,dir,"linked",0));
    assert(source_choice_at(dir).mode==HR_BLOCK&&!source_change_at(dir,sourceChoice,NULL));
    assert(!unlinkat(dir,"linked",0));
    assert(!fchmodat(dir,HR_SOURCE_FILE,0644,0));
    assert(source_choice_at(dir).mode==HR_BLOCK);
    assert(!fchmodat(dir,HR_SOURCE_FILE,0600,0));
    assert(source_change_at(dir,sourceChoice,NULL));
    assert(source_choice_at(dir).mode==HR_AUTO);
    assert(!symlinkat("untouched",dir,HR_SOURCE_FILE));
    assert(source_choice_at(dir).mode==HR_BLOCK&&!source_change_at(dir,automatic,apps[0]));
    assert(!unlinkat(dir,HR_SOURCE_FILE,0));
    int fd=openat(dir,HR_SOURCE_FILE,O_CREAT|O_WRONLY,0600);assert(fd>=0);
    const char wrong[]="HRSource1 ok.id\0hidden\n";
    assert(write(fd,wrong,sizeof wrong-1)==sizeof wrong-1);close(fd);
    sourceChoice=source_choice_at(dir);
    assert(sourceChoice.mode==HR_BLOCK&&!source_allowed(apps[0])&&!source_change_at(dir,automatic,NULL));
    assert(!unlinkat(dir,HR_SOURCE_FILE,0));close(dir);assert(!rmdir(path));
    puts("PASS - automatic app matching, pin, stale update, change, clear, linked and malformed restrictions fail closed");
}
