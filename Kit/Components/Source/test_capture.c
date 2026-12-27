#include "capture.h"
#undef NDEBUG
#include <assert.h>
int main(void){
    assert(risky_source(true,false,"com.apple.replayd",false,false));
    assert(!risky_source(false,false,"com.apple.replayd",false,false));
    assert(risky_source(true,false,"unrelated",true,false));
    assert(risky_source(true,false,"",false,true));
    assert(!risky_source(true,true,"local.hr-universal-stereo",false,true));
    assert(!risky_source(true,false,"voice",false,false));
    assert(!risky_source(true,false,"com.apple.CoreSpeech",false,false));
    assert(!risky_source(false,false,"unrelated",true,true));
    puts("PASS • system capture, visible tap, second virtual reader, voice input, stopped capture and our own reader");
}
