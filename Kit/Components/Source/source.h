/* Separate Core Audio clients preserve normal Bluetooth handoff. */
#pragma once
static pid_t child=-1;
static int endpoint=-1;
static pthread_t receiverThread;
static _Atomic bool stoppingSource;
static int read_virtual(void){
    if(!accept_bridge())return 1;
    refresh_source_choice(); /* Main thread of the reader, never the receive callback. */
    U bh=source_device(),bus=find_bus();
    char original[HR_ID_SIZE];U pid=0;
    if(!private_bus(bus,bh)||source_owner(bh,original,&pid)!=LIVE||!integer(bus,'gone'))return 2;
    Client src={0};
    signal(SIGTERM,finish);signal(SIGINT,finish);
    signalFD=3;inID=bh;inHz=rate(bh);
    if(start(&src,bh,receive))return 3;
    pid_t parent=getppid();
    while(!done&&parent>1&&parent==getppid()&&!bridge->invalid){
        struct pollfd s={.fd=3,.events=POLLIN};
        int r=poll(&s,1,160);
        if(r>0||(r<0&&errno!=EINTR))break;
        refresh_source_choice();
        char active[HR_ID_SIZE];
        if(source_owner(bh,active,&pid)!=LIVE||strcmp(active,original)||!integer(bus,'gone'))break;
    }
    stop_client(&src);detach_bridge();close(3);return 0;
}
/* Only stream onset, shutdown and failure use this thread. The two
   audio callbacks continue exchanging data even if it is descheduled. */
static void *forward(void *arg){
    Q last=inputTicks,seen=nanos();
    while(!stoppingSource){
        struct pollfd s={.fd=endpoint,.events=POLLIN};
        int r=poll(&s,1,250);
        if(stoppingSource)break;
        if(r<0&&errno==EINTR)continue;
        if(inputTicks!=last){last=inputTicks;seen=nanos();}
        if(r<0||bridge->invalid||nanos()-seen>2500000000ULL){alert_fault();break;}
        if(!r)continue;
        char c=0;
        if(recv(endpoint,&c,1,0)!=1||c!='o'){if(!stoppingSource)alert_fault();break;}
        dispatch_semaphore_signal(wake);
    }
    return NULL;
}
static void stop_source(void){
    if(child<=0)return;
    stoppingSource=true;
    shutdown(endpoint,SHUT_RDWR);
    if(input.dev)pthread_join(receiverThread,NULL);
    close(endpoint);endpoint=-1;
    int status=0;
    for(int i=0;i<35;i++){
        pid_t rc=waitpid(child,&status,WNOHANG);
        if(rc==child||(rc<0&&errno==ECHILD)){child=-1;break;}
        usleep(10000);
    }
    if(child>0){kill(child,SIGTERM);while(waitpid(child,&status,0)<0&&errno==EINTR){}child=-1;}
    input=(Client){0};
    detach_bridge();
}
static bool launch_source(U bh){
    child=spawn_reader("--virtual-source",&endpoint);
    if(child<=0)return false;
    stoppingSource=false;
    if(pthread_create(&receiverThread,NULL,forward,NULL)){stop_source();return false;}
    input=(Client){bh,NULL};return true;
}
