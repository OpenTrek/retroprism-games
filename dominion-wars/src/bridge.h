#include "protocol.h"
#include <sys/socket.h>
#include <spawn.h>
#include <errno.h>
#include <sys/wait.h>
static FILE *gpu;
static int channel;
static int devMode; // DW_DEV: report the campaign position and accept jumps.
static Input events[128];
static U nextEvent,eventCount;
static int receive(void *data,size_t n){
    return recv(channel,data,n,MSG_WAITALL)==(ssize_t)n;
}
static int initGPU(void){
    if(getenv("DW_CPU"))return 0;
    int fd[2];
    if(socketpair(AF_UNIX,SOCK_STREAM|SOCK_CLOEXEC,0,fd))return 0;
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_adddup2(&actions,fd[1],0);
    posix_spawn_file_actions_addclosefrom_np(&actions,3);
    char *args[]={"./renderer",NULL};
    pid_t pid;
    int err=posix_spawn(&pid,args[0],&actions,NULL,args,environ);
    posix_spawn_file_actions_destroy(&actions);
    close(fd[1]);
    channel=fd[0];
    int ready=0;
    if(err||!receive(&ready,sizeof(ready))||ready!=1){
        close(channel);
        if(!err)waitpid(pid,NULL,0);
        LOG("OpenGL no disponible. Usando CPU 800x600.\n");
        return 0;
    }
    signal(SIGPIPE,SIG_IGN);
    gpu=fdopen(channel,"w");
    if(!gpu)exit(2);
    static char buf[262144];
    setvbuf(gpu,buf,_IOFBF,sizeof(buf));
    return 1;
}
static int gpuScene(void){return gpu && V(0x4c99f8)==3;}
static void sendPacket(Packet p){fwrite(&p,sizeof(p),1,gpu);}
static int plasmaActive;
static uint32_t videoSerial,videoOpenCount;
static int videoActive,videoClosing,videoX,videoY;
static float videoTimeSec;
static float (*videoClockFn)(void);
static void clearVideoState(void){
    videoActive=0;
    videoClosing=0;
}
static int swapGPU(W *src){
    int battle=gpuScene();
    int video=!battle&&videoActive&&videoSerial;
    float videoNow=video?(videoClockFn?videoClockFn():videoTimeSec):0.f;
    // QUANTUM writes glyphs directly to the RGB565 surface.
    if(battle){
        sendPacket((Packet){.op=UPLOAD,.id=1,.w=800,.h=600,.count=0});
        fwrite(src,2,800*600,gpu);
        memset(src,0,800*600*2);
    }else if(!video){
        sendPacket((Packet){.op=MENU,.w=800,.h=600});
        fwrite(src,2,800*600,gpu);
    }
    sendPacket((Packet){.op=SWAP,.id=PRESENT_PACED|(battle?PLASMA_FEEDBACK:0),.flags=battle,
                        .count=video?videoSerial:0,
                        .x=devMode?(int32_t)V(0x5ed514):0,.y=devMode?(int32_t)V(0x5ed518):0,
                        .w=video?videoX:0,.h=video?videoY:0,.depth=videoNow});
    if(video&&(videoClosing||!videoOpenCount))clearVideoState();
    nextEvent=0;
    if(fflush(gpu)||!receive(&eventCount,4))exit(3);
    plasmaActive=(eventCount&PLASMA_FEEDBACK)!=0;
    int paced=(eventCount&PRESENT_PACED)!=0;
    eventCount&=~(PLASMA_FEEDBACK|PRESENT_PACED);
    if(eventCount>128||
       (eventCount&&!receive(events,sizeof(Input)*eventCount)))exit(3);
    return paced;
}
