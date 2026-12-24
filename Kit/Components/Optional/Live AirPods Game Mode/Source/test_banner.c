#define UNIT_TEST
#include "banners.c"
#undef NDEBUG
#include <assert.h>
int main(void){
    assert(title_ok("Game Mode: On",1)&&title_ok("Game Mode: Off",0));
    assert(!title_ok("Game Mode: On",0)&&!title_ok("Game Mode: Off",1));
    assert(!title_ok("Game Mode: On. Other text",1));
    assert(title_ok("Game Mode On",1)&&title_ok("Game Mode Off",0));
    assert(!title_ok("Game Mode Off",1)&&!title_ok("Game Mode On!",1));
    assert(!title_ok("Message",1)&&!close_action("AXPress")&&close_action("Name:Close\nTarget:x"));
    assert(allowed(BLOCKED,OWN,1,0,1,0,1));
    assert(allowed(OWN,REST,1,1,0,0,0));
    assert(!allowed(OWN,REST,1,1,0,1,0));
    assert(!allowed(REST,OWN,1,0,1,1,1));
    assert(!allowed(BLOCKED,OWN,1,0,0,0,1));
    assert(!allowed(BLOCKED,OWN,1,0,1,0,-1));
    assert(!allowed(REST,OWN,0,0,1,0,1));
    assert(!allowed(OWN,REST,1,0,0,0,0));
    assert(!allowed(REST,REST,1,0,0,0,0));
    assert(!allowed(OWN,OWN,1,1,1,0,1));
    puts("PASS • known helper and alert, no broad close or press, no other games, no ambiguous state, no cross-watcher or spurious stop");
}
