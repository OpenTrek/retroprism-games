// The 4x4 BIKi resources are audio tracks from the CD. The game selects
// tracks and controls their volume, pause state and looping.
typedef struct {
    U width,height,total,current;
    Voice audio;
    int paused;
} Track;
static int decodeTrack(Voice *v,B *data,U bytes){
    int src=memfd_create("dw-input",MFD_CLOEXEC);
    int dst=memfd_create("dw-pcm",MFD_CLOEXEC);
    int ok=0;
    if(src<0||dst<0||write(src,data,bytes)!=bytes||lseek(src,0,SEEK_SET)<0)goto end;
    char *ffmpeg=getenv("RP_FFMPEG"); // Set by a packaged runtime.
    char *args[]={ffmpeg?ffmpeg:"/usr/bin/ffmpeg","-nostdin","-loglevel","error","-f","bink",
        "-i","pipe:0","-map","0:a:0","-vn","-ac","2","-ar","44100",
        "-f","s16le","pipe:1",NULL};
    pid_t pid=spawnAudio(args,src,dst);
    if(pid<0)goto end;
    int status;
    while(waitpid(pid,&status,0)<0)if(errno!=EINTR)goto end;
    if(!WIFEXITED(status)||WEXITSTATUS(status))goto end;
    off_t n=lseek(dst,0,SEEK_END);
    if(n<=0||n>128*1024*1024||n%4)goto end;
    v->data=mmap(NULL,n,PROT_READ,MAP_PRIVATE,dst,0);
    if(v->data==MAP_FAILED)goto end;
    v->size=n;
    v->pcm=(PCM){1,2,RATE,4*RATE,4,16,0};
    ok=1;
end:
    if(src>=0)close(src);
    if(dst>=0)close(dst);
    return ok;
}
static U openTrack(B *data,U flags){
    if(!(flags&0x4000000)||!data||memcmp(data,"BIKi",4))return 0;
    U *h=A(data);
    if(h[1]<44 || h[1]>32000000 || !h[2] || h[5]!=4 || h[6]!=4 || !enableSound())return 0;
    Track *t=calloc(1,sizeof(Track));
    if(!t)return 0;
    if(!decodeTrack(&t->audio,data,h[1]+8)){
        LOG("No se pudo decodificar la pista Bink con FFmpeg\n");
        free(t);return 0;
    }
    if(trace)LOG("BIK %u bytes -> %u muestras estéreo\n",h[1]+8,t->audio.size/4);
    t->width=t->height=4;t->total=h[2];t->current=1;
    pthread_mutex_lock(&gate);
    addVoice(&t->audio);
    pthread_mutex_unlock(&gate);
    return (U)t;
}
static U trackControl(U id,Track *t,U arg){
    if(!t)return 0;
    U result=0;
    Voice *v=&t->audio;
    pthread_mutex_lock(&gate);
    switch(id){
    ST(_BinkGoto):
        t->current=arg>0&&arg<=t->total?arg:1;
        v->pos=((double)t->current-1)/t->total*(v->size/4);
        break;
    ST(_BinkPause):t->paused=arg!=0;v->playing=!t->paused;break;
    ST(_BinkSetVolume):
        v->left=v->right=clampi((int)arg,0,32768)/32768.f;
        if(trace)LOG("BIK volumen %u\n",arg);
        break;
    ST(_BinkWait):result=t->paused||v->playing;break;
    ST(_BinkDoFrame):t->current=t->total;break;
    ST(_BinkClose):
        unlinkVoice(v);munmap(v->data,v->size);free(t);break;
    }
    pthread_mutex_unlock(&gate);
    return result;
}
