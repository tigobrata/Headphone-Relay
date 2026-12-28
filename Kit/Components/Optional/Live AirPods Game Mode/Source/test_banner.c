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
    for(int on=0;on<=1;on++){
        Window w=observe((Window){0},0,44,55,on,false,false);
        assert(!w.owner);
        w=observe(w,1,44,55,on,true,false);
        assert(w.until==5.25);
        w=observe(w,2,44,55,on,false,true);
        assert(w.until==5.25);
        w=observe(w,6,44,55,on,false,false);
        assert(!w.owner);
        w=observe(w,7,44,55,on,false,true);
        assert(allowed(w,7.2,44,55,on)&&!allowed(w,7.4,44,55,on));
        assert(!observe(w,7.1,44,67,on,false,false).owner);
        assert(!observe(w,7.1,45,55,on,false,false).owner);
        assert(!observe(w,7.1,0,55,on,true,true).owner);
        assert(!observe(w,7.1,44,55,-1,true,true).owner);
        assert(!observe(w,7.1,44,55,!on,false,false).owner);
    }
    observer=(Ref)123;
    opened((Ref)22,NULL,NULL,NULL);assert(!windowEvent);
    opened(observer,NULL,NULL,NULL);assert(windowEvent);
    observer=NULL;
    assert(!search_event(false,true,1.047,1.7));
    assert(search_event(true,true,1.048,1.7));
    assert(search_event(false,true,1.7,1.7));
    assert(!search_event(false,false,1.8,1.7));
    puts("PASS • both mode edges across apps, fresh observer, same center, bounded window, no unrelated title or default action");
}
