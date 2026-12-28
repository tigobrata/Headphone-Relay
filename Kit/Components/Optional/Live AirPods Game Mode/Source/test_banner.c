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
    assert(close_action("Name:Fechar\nTarget:x")&&!close_action("Name:Close other"));
    assert(title_ok("Modo de jogo ativado",1)&&title_ok("Modo de jogo desativado",0));
    int pid=0;
    assert(valid_report("42 190 Idle. No Game Mode request.\n",200,&pid)&&pid==42);
    assert(valid_report("42 200 Manual. Game Mode signal on.\n",200,&pid));
    assert(!valid_report("42 200 Stopped. No Game Mode request.\n",200,&pid));
    assert(!valid_report("42 151 Idle.\n",200,&pid));
    assert(!valid_report("42 201 Idle.\n",200,&pid));
    assert(!valid_report("0 200 Idle.\n",200,&pid));
    for(int on=0;on<=1;on++){
        assert(transition(!on,on)&&!transition(on,on));
        assert(!transition(-1,on)&&!transition(on,-1));
        Window w={42,66,on,80.0};
        assert(allowed(w,79.8,42,66,on));
        assert(!allowed(w,80,42,66,on)&&!allowed(w,79.8,0,66,on));
        assert(!allowed(w,79.8,43,66,on)&&!allowed(w,79.8,42,67,on));
        assert(!allowed(w,79.8,42,66,!on)&&!allowed(w,79.8,42,66,-1));
    }
    puts("PASS • both mode edges across apps, fresh observer, same center, bounded window, no unrelated title or default action");
}
