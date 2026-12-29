/* No device or session is opened. An empty list is valid on an idle Mac. */
#define UNIT_TEST 1
#include "control.c"
#undef NDEBUG
#include <assert.h>
static Status error;
static U size;
static Status list_size(U device,const Address *addr,U n,const void *q,U *out){
    assert(device==SYSTEM&&addr->key=='prs#'&&addr->element==0&&addr->scope==GLOBAL);
    assert(!n&&!q);
    *out=size;
    return error;
}
int main(void){
    AudioObjectGetPropertyDataSize=list_size;
    assert(live_process_support());
    size=512*sizeof(U);assert(live_process_support());
    size+=sizeof(U);assert(!live_process_support());
    size=3;assert(!live_process_support());
    size=sizeof(U);error=-1;assert(!live_process_support());
    puts("PASS Sonoma process-list support, idle, capacity, malformed and unavailable");
    return 0;
}
