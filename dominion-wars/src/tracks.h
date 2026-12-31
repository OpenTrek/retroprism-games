// Bink playback:
// 1. In-memory 4x4 BIKi resources are CD audio tracks decoded to PCM via FFmpeg.
// 2. File-based .bik movies stream audio into the host mixer and delegate
//    24-bit HD video decoding (or optional video-hd/*.mp4 overrides) to the
//    64-bit OpenGL renderer, with an RGB565 CPU fallback when DW_CPU is set.
typedef struct {
    // First four fields match the RAD Bink header layout read by ds9dw.exe:
    // +0x00 Width, +0x04 Height, +0x08 Frames, +0x0c FrameNum.
    U width,height,total,current;
    U lastFrame,fpsNum,fpsDen,openFlags;
    Voice audio;
    int paused,isVideo,hasAudio;
    U framesDecoded,serial;
    int destX,destY;
    Q startUsec,pauseUsec;
    B *pcmBuf;
    size_t pcmCap;
    int audioFd,audioStarted;
    pid_t audioPid;
    pthread_t audioThread;
    int videoFd;
    pid_t videoPid;
    B *rgb;
    size_t rgbBytes;
    char file[1024];
} Track;

static Track *currentVideoTrack;
static uint32_t nextVideoSerial;

static char *ffmpegBin(void){
    char *bin=getenv("RP_FFMPEG"); // Set by a packaged runtime.
    return bin&&*bin?bin:"/usr/bin/ffmpeg";
}

static int readAll(int fd,B *buf,size_t need){
    size_t got=0;
    while(got<need){
        ssize_t n=read(fd,buf+got,need-got);
        if(n<0&&errno==EINTR)continue;
        if(n<=0)return 0;
        got+=(size_t)n;
    }
    return 1;
}

static int decodeTrack(Voice *v,B *data,U bytes){
    int src=memfd_create("dw-input",MFD_CLOEXEC);
    int dst=memfd_create("dw-pcm",MFD_CLOEXEC);
    int ok=0;
    if(src<0||dst<0||write(src,data,bytes)!=(ssize_t)bytes||lseek(src,0,SEEK_SET)<0)goto end;
    char *args[]={ffmpegBin(),"-nostdin","-loglevel","error","-f","bink",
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

static void *streamVideoAudio(void *arg){
    Track *t=arg;
    size_t pos=t->audio.size;
    while(pos<t->pcmCap){
        size_t chunk=t->pcmCap-pos;
        if(chunk>32768)chunk=32768;
        ssize_t n=read(t->audioFd,t->pcmBuf+pos,chunk);
        if(n<0&&errno==EINTR)continue;
        if(n<=0)break;
        pos+=(size_t)n;
        pthread_mutex_lock(&gate);
        t->audio.size=(U)(pos&~(size_t)3);
        pthread_mutex_unlock(&gate);
    }
    if(t->audioFd>=0){close(t->audioFd);t->audioFd=-1;}
    return NULL;
}

static void stopVideoAudio(Track *t){
    if(t->audioPid>0)kill(t->audioPid,SIGKILL);
    if(t->audioStarted){
        pthread_join(t->audioThread,NULL);
        t->audioStarted=0;
    }
    if(t->audioFd>=0){close(t->audioFd);t->audioFd=-1;}
    if(t->audioPid>0){
        while(waitpid(t->audioPid,NULL,0)<0&&errno==EINTR){}
        t->audioPid=-1;
    }
    if(t->pcmBuf){
        munmap(t->pcmBuf,t->pcmCap);
        t->pcmBuf=NULL;
        t->pcmCap=0;
    }
}

static int startVideoAudio(Track *t){
    if(!enableSound())return 0;
    double dur=(double)t->total*t->fpsDen/t->fpsNum;
    if(!(dur>0.0&&dur<7200.0))dur=300.0;
    size_t cap=(size_t)((dur+4.0)*RATE)*4;
    if(cap<65536)cap=65536;
    if(cap>192*1024*1024)cap=192*1024*1024;
    cap=(cap+4095)&~(size_t)4095;
    B *buf=mmap(NULL,cap,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    if(buf==MAP_FAILED)return 0;
    int pfd[2];
    if(pipe2(pfd,O_CLOEXEC)){munmap(buf,cap);return 0;}
    int devnull=open("/dev/null",O_RDONLY|O_CLOEXEC);
    char *args[]={ffmpegBin(),"-nostdin","-loglevel","error","-f","bink",
        "-i",t->file,"-map","0:a:0","-vn","-ac","2","-ar","44100",
        "-f","s16le","pipe:1",NULL};
    pid_t pid=spawnAudio(args,devnull>=0?devnull:0,pfd[1]);
    if(devnull>=0)close(devnull);
    close(pfd[1]);
    if(pid<0){close(pfd[0]);munmap(buf,cap);return 0;}
    // Pre-buffer ~90 ms so audio playback starts immediately with frame 1.
    size_t pre=0,want=16384;
    if(want>cap)want=cap;
    while(pre<want){
        ssize_t n=read(pfd[0],buf+pre,want-pre);
        if(n<0&&errno==EINTR)continue;
        if(n<=0)break;
        pre+=(size_t)n;
    }
    if(pre<4){
        close(pfd[0]);
        kill(pid,SIGKILL);
        while(waitpid(pid,NULL,0)<0&&errno==EINTR){}
        munmap(buf,cap);
        return 0;
    }
    t->pcmBuf=buf;
    t->pcmCap=cap;
    t->audioFd=pfd[0];
    t->audioPid=pid;
    t->audio.data=buf;
    t->audio.size=(U)(pre&~(size_t)3);
    t->audio.pcm=(PCM){1,2,RATE,4*RATE,4,16,0};
    t->hasAudio=1;
    if(!pthread_create(&t->audioThread,NULL,streamVideoAudio,t)){
        t->audioStarted=1;
    }else{
        close(t->audioFd);
        t->audioFd=-1;
    }
    return 1;
}

static void stopCpuVideo(Track *t){
    if(t->videoPid>0)kill(t->videoPid,SIGKILL);
    if(t->videoFd>=0){close(t->videoFd);t->videoFd=-1;}
    if(t->videoPid>0){
        while(waitpid(t->videoPid,NULL,0)<0&&errno==EINTR){}
        t->videoPid=-1;
    }
}

static int startCpuVideo(Track *t){
    stopCpuVideo(t);
    int pfd[2];
    if(pipe2(pfd,O_CLOEXEC))return 0;
    int devnull=open("/dev/null",O_RDONLY|O_CLOEXEC);
    char *args[]={ffmpegBin(),"-nostdin","-loglevel","error","-f","bink",
        "-i",t->file,"-map","0:v:0","-an","-pix_fmt","rgb24",
        "-f","rawvideo","pipe:1",NULL};
    pid_t pid=spawnAudio(args,devnull>=0?devnull:0,pfd[1]);
    if(devnull>=0)close(devnull);
    close(pfd[1]);
    if(pid<0){close(pfd[0]);return 0;}
    t->videoFd=pfd[0];
    t->videoPid=pid;
    return 1;
}

static double videoElapsed(Track *t){
    if(!t||!t->isVideo)return 0.0;
    if(t->framesDecoded==0)return 0.0;
    Q now=t->paused&&t->pauseUsec?t->pauseUsec:usec();
    double wall=now>t->startUsec?(double)(now-t->startUsec)*1e-6:0.0;
    if(t->hasAudio&&output>=0){
        pthread_mutex_lock(&gate);
        int playing=t->audio.playing;
        double apos=t->audio.pos/RATE;
        pthread_mutex_unlock(&gate);
        if(playing&&apos>0.0&&fabs(wall-apos)>0.06)
            return apos;
    }
    return wall;
}

static float currentVideoSeconds(void){
    return currentVideoTrack?(float)videoElapsed(currentVideoTrack):videoTimeSec;
}

static U openVideoFile(const char *winPath,U flags){
    const char *setting=getenv("DW_VIDEO");
    if(setting&&!strcmp(setting,"0"))return 0;
    char *rel=local(winPath);
    if(!rel)return 0;
    int fd=open(rel,O_RDONLY|O_CLOEXEC);
    if(fd<0){
        if(trace)LOG("Video BIK no encontrado: %s (%s)\n",winPath,rel);
        return 0;
    }
    struct stat st;
    B hdr[44];
    int ok=!fstat(fd,&st)&&st.st_size>=44&&readAll(fd,hdr,44);
    close(fd);
    if(!ok||memcmp(hdr,"BIK",3)||hdr[3]<'f'||hdr[3]>'i')return 0;
    U *h=A(hdr);
    U total=h[2],w=h[5],hh=h[6],fpsNum=h[7],fpsDen=h[8],audioTracks=h[10];
    if(!total||total>200000||w<16||w>2048||hh<16||hh>2048||!fpsNum||!fpsDen)return 0;
    Track *t=calloc(1,sizeof(Track));
    if(!t)return 0;
    t->width=w;t->height=hh;t->total=total;t->current=1;
    t->fpsNum=fpsNum;t->fpsDen=fpsDen;t->openFlags=flags;
    t->isVideo=1;t->audioFd=-1;t->audioPid=-1;t->videoFd=-1;t->videoPid=-1;
    t->destX=(int)V(0x5d3f60);t->destY=(int)V(0x5d3f64);
    t->startUsec=usec();
    snprintf(t->file,sizeof(t->file),"%s",rel);
    if(audioTracks)startVideoAudio(t);
    if(t->hasAudio){
        pthread_mutex_lock(&gate);
        addVoice(&t->audio);
        pthread_mutex_unlock(&gate);
    }
    if(gpu){
        t->serial=++nextVideoSerial;
        if(!t->serial)t->serial=++nextVideoSerial;
        U len=(U)strlen(t->file);
        sendPacket((Packet){.op=VIDEO_OPEN,.id=t->serial,.count=len,
                            .x=t->destX,.y=t->destY,.w=(int32_t)w,.h=(int32_t)hh,
                            .depth=(float)((double)fpsNum/fpsDen)});
        fwrite(t->file,1,len,gpu);
        fflush(gpu);
    }else{
        t->rgbBytes=(size_t)w*hh*3;
        t->rgb=calloc(1,t->rgbBytes);
        if(!t->rgb||!startCpuVideo(t)){
            if(t->hasAudio){
                pthread_mutex_lock(&gate);
                unlinkVoice(&t->audio);
                pthread_mutex_unlock(&gate);
                stopVideoAudio(t);
            }
            free(t->rgb);
            free(t);
            return 0;
        }
    }
    videoOpenCount++;
    currentVideoTrack=t;
    videoClockFn=currentVideoSeconds;
    LOG("Video BIK %s %ux%u %u cuadros %.2f fps%s\n",
        t->file,w,hh,total,(double)fpsNum/fpsDen,t->hasAudio?" + audio":"");
    return (U)t;
}

static U openTrack(B *data,U flags){
    if(!data)return 0;
    if(!(flags&0x4000000))return openVideoFile((const char*)data,flags);
    if(memcmp(data,"BIKi",4))return 0;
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
    t->audioFd=-1;t->audioPid=-1;t->videoFd=-1;t->videoPid=-1;
    pthread_mutex_lock(&gate);
    addVoice(&t->audio);
    pthread_mutex_unlock(&gate);
    return (U)t;
}

static U copyVideoFrame(Track *t,void *dest,int pitch,U destHeight,U destX,U destY,U flags){
    (void)flags;
    if(!t||!t->isVideo)return 0;
    t->destX=(int)destX;
    t->destY=(int)destY;
    if(gpu){
        videoSerial=t->serial;
        videoX=(int)destX;
        videoY=(int)destY;
        videoTimeSec=(float)videoElapsed(t);
        videoActive=1;
        videoClosing=0;
        return 0;
    }
    if(!t->rgb||!dest||pitch<=0)return 0;
    int maxW=pitch/2;
    int maxH=destHeight>600?600:(int)destHeight;
    if(maxH<(int)(destY+t->height)&&maxH<(int)t->height)maxH=(int)t->height;
    int copyW=(int)t->width,copyH=(int)t->height;
    if((int)destX>=maxW||(int)destY>=600)return 0;
    if((int)destX+copyW>maxW)copyW=maxW-(int)destX;
    if((int)destY+copyH>600)copyH=600-(int)destY;
    for(int y=0;y<copyH;y++){
        const B *src=t->rgb+(size_t)y*t->width*3;
        W *out=(W*)((B*)dest+(size_t)(destY+y)*pitch)+destX;
        for(int x=0;x<copyW;x++){
            out[x]=pack565(src[3*x],src[3*x+1],src[3*x+2]);
        }
    }
    return 0;
}

static U trackControl(U id,Track *t,U arg){
    if(!t)return 0;
    U result=0;
    Voice *v=&t->audio;
    if(t->isVideo){
        switch(id){
        ST(_BinkGoto):{
            U frame=arg>0&&arg<=t->total?arg:1;
            t->current=frame;
            double sec=(double)(frame-1)*t->fpsDen/t->fpsNum;
            t->startUsec=usec()-(Q)(sec*1e6);
            if(t->paused)t->pauseUsec=usec();
            if(t->hasAudio){
                pthread_mutex_lock(&gate);
                double samplePos=sec*RATE;
                double maxSamples=v->size/4.0;
                v->pos=samplePos<maxSamples?samplePos:0.0;
                pthread_mutex_unlock(&gate);
            }
            if(t->framesDecoded>0){
                t->framesDecoded=0;
                if(!gpu)startCpuVideo(t);
            }
            break;}
        ST(_BinkPause):{
            int pause=arg!=0;
            if(pause&&!t->paused)t->pauseUsec=usec();
            else if(!pause&&t->paused){
                if(t->pauseUsec)t->startUsec+=usec()-t->pauseUsec;
                t->pauseUsec=0;
            }
            t->paused=pause;
            if(t->hasAudio){
                pthread_mutex_lock(&gate);
                v->playing=!t->paused;
                pthread_mutex_unlock(&gate);
            }
            break;}
        ST(_BinkSetVolume):
            if(t->hasAudio){
                pthread_mutex_lock(&gate);
                v->left=v->right=clampi((int)arg,0,32768)/32768.f;
                pthread_mutex_unlock(&gate);
            }
            break;
        ST(_BinkWait):{
            if(t->paused)return 1;
            if(t->framesDecoded==0)return 0;
            double elapsed=videoElapsed(t);
            double target=(double)(t->current-1)*t->fpsDen/t->fpsNum;
            result=elapsed+0.002<target?1:0;
            break;}
        ST(_BinkDoFrame):
            if(t->framesDecoded==0)t->startUsec=usec();
            if(!gpu&&t->videoFd>=0&&t->rgb){
                if(!readAll(t->videoFd,t->rgb,t->rgbBytes)){
                    t->current=t->total;
                    break;
                }
            }
            t->framesDecoded++;
            t->lastFrame=t->current;
            break;
        ST(_BinkNextFrame):
            if(t->current<t->total)t->current++;
            break;
        ST(_BinkClose):
            if(t->hasAudio){
                pthread_mutex_lock(&gate);
                unlinkVoice(v);
                pthread_mutex_unlock(&gate);
                stopVideoAudio(t);
            }
            stopCpuVideo(t);
            free(t->rgb);
            if(videoOpenCount>0)videoOpenCount--;
            if(currentVideoTrack==t){
                currentVideoTrack=NULL;
                videoClockFn=NULL;
            }
            if(gpu){
                if(videoSerial==t->serial&&videoActive)videoClosing=1;
                sendPacket((Packet){.op=VIDEO_CLOSE,.id=t->serial});
            }
            free(t);
            break;
        }
        return result;
    }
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
