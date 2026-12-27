// USA release audio. Read only data supplied by the game.
#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <pthread.h>
#include <sys/wait.h>
extern U table9[],table10[];
static U deviceSound[]={(U)table9,1};
enum {RATE=44100, BLOCK=512, INVALID=0x80070057};
typedef struct {
    W format,channels;
    U rate,bps;
    W align,bits,extra;
} PCM;
typedef struct Voice {
    U *vt, refs,flags;
    struct Voice *next;
    PCM pcm;
    U size,freq,playing,loop,lockAt,lockSize;
    int volume,pan;
    float left,right;
    double pos;
    B *data,*write;
} Voice;
static Voice *voices;
static pthread_mutex_t gate=PTHREAD_MUTEX_INITIALIZER;
static int started,output=-1;
static pid_t player;
static float master=0.55f;
static float gain(int v){return v<=-10000?0:powf(10,clampi(v,-10000,0)/2000.f);}
static void levels(Voice *v){
    v->left=gain(v->volume-(v->pan>0?v->pan:0));
    v->right=gain(v->volume+(v->pan<0?v->pan:0));
}
static void addVoice(Voice *v){
    v->vt=table10;v->refs=1;v->freq=v->pcm.rate;
    levels(v);
    v->next=voices;voices=v;
}
static void unlinkVoice(Voice *v){
    Voice **p=&voices;
    while(*p&&*p!=v)p=&(*p)->next;
    if(*p)*p=v->next;
}
static int validPCM(PCM p){
    return p.format==1 && (p.channels==1||p.channels==2) &&
           (p.bits==8||p.bits==16) && p.align==p.channels*p.bits/8 &&
           p.rate>=1000 && p.rate<=192000;
}
static inline float sample(Voice *v,U frame,U channel){
    U idx=frame*v->pcm.channels+channel;
    return v->pcm.bits==8?((int)v->data[idx]-128)*256:((int16_t*)v->data)[idx];
}
static void mixVoice(Voice *v,float *mix){
    if(!v->playing||!v->data)return;
    U n=v->size/v->pcm.align;
    double step=(double)v->freq/RATE;
    for(U i=0;i<BLOCK;i++){
        if(v->pos>=n){
            if(!v->loop){v->playing=0;v->pos=0;break;}
            v->pos=fmod(v->pos,n);
        }
        U j=(U)v->pos,k=j+1<n?j+1:(v->loop?0:j);
        float t=v->pos-j;
        U ch=v->pcm.channels-1;
        float l=sample(v,j,0)*(1-t)+sample(v,k,0)*t;
        float r=ch?sample(v,j,ch)*(1-t)+sample(v,k,ch)*t:l;
        mix[i*2]+=v->left*l;
        mix[i*2+1]+=v->right*r;
        v->pos+=step;
    }
}
static void *speaker(void *unused){
    (void)unused;
    unsigned block=0;
    int peak=0;
    for(;;){
        float mix[BLOCK*2]={0};
        int16_t out[BLOCK*2];
        pthread_mutex_lock(&gate);
        for(Voice *v=voices;v;v=v->next)mixVoice(v,mix);
        pthread_mutex_unlock(&gate);
        for(U i=0;i<BLOCK*2;i++){
            int s=clampi((int)(mix[i]*master),-32768,32767);
            if(abs(s)>peak)peak=abs(s);
            out[i]=s;
        }
        if(trace&&++block%86==0){LOG("Audio pico %d\n",peak);peak=0;}
        // Keep voice timers running if the audio device disconnects so
        // the simulation can finish each line of dialogue.
        if(output<0){usleep(BLOCK*1000000/RATE);continue;}
        int done=0;
        while(done<(int)sizeof(out)){
            int w=write(output,(B*)out+done,sizeof(out)-done);
            if(w<0&&errno==EINTR)continue;
            if(w<=0){
                close(output);
                output=-1;
                waitpid(player,NULL,WNOHANG);
                LOG("Salida de audio cerrada. La partida sigue en silencio.\n");
                break;
            }
            done+=w;
        }
    }
    return NULL;
}
// The child uses standard streams only. The mixer never blocks X11.
static pid_t spawnAudio(char **argv,int in,int out){
    posix_spawn_file_actions_t act;
    posix_spawn_file_actions_init(&act);
    posix_spawn_file_actions_adddup2(&act,in,0);
    if(out>=0)posix_spawn_file_actions_adddup2(&act,out,1);
    posix_spawn_file_actions_addclosefrom_np(&act,3);
    pid_t pid;
    int err=posix_spawn(&pid,argv[0],&act,NULL,argv,environ);
    posix_spawn_file_actions_destroy(&act);
    return err?-1:pid;
}
#ifndef RP_AUDIO_OUTPUT
#define RP_AUDIO_OUTPUT "./audio-output"
#define RP_VOLUME "DW_VOLUME"
#endif
static int enableSound(void){
    if(started)return started>0;
    started=-1;
    const char *vol=getenv(RP_VOLUME);
    if(vol)master=clampi(atoi(vol),0,100)/100.f;
    if(master==0)return 0;
    int fd[2];
    if(pipe2(fd,O_CLOEXEC))return 0;
    fcntl(fd[1],F_SETPIPE_SZ,4096);
    char *args[]={RP_AUDIO_OUTPUT,NULL};
    pid_t pid=spawnAudio(args,fd[0],-1);
    close(fd[0]);
    if(pid<0){close(fd[1]);LOG("Falta el reproductor SDL2\n");return 0;}
    signal(SIGPIPE,SIG_IGN);
    player=pid;
    output=fd[1];
    pthread_t thread;
    if(pthread_create(&thread,NULL,speaker,NULL)){close(output);return 0;}
    pthread_detach(thread);
    started=1;
    return 1;
}
static U soundDevice(U dest){
    if(!enableSound())return 0x88780078;
    V(dest)=(U)deviceSound;
    return 0;
}
static U newBuffer(U *desc,U dst,Voice *copy){
    PCM fmt={1,2,RATE,RATE*4,4,16,0};
    U flags=copy?copy->flags:desc[1],bytes=copy?copy->size:desc[2];
    if(copy)fmt=copy->pcm;
    else if(desc[4])memcpy(&fmt,P(desc[4]),16);
    if(trace)LOG("DS buffer %x %u bytes %u Hz %u bits %u canales fmt=%u align=%u\n",flags,bytes,fmt.rate,fmt.bits,fmt.channels,fmt.format,fmt.align);
    if(!validPCM(fmt)||bytes>64000000||(!(flags&1)&&bytes<fmt.align))return INVALID;
    Voice *v=calloc(1,sizeof(Voice));
    if(!v)return 0x8007000e;
    v->flags=flags;v->pcm=fmt;v->size=bytes;
    if(bytes){
        v->data=malloc(bytes);
        v->write=malloc(bytes);
        if(!v->data||!v->write){free(v->data);free(v->write);free(v);return 0x8007000e;}
        if(copy)memcpy(v->data,copy->data,bytes);
        else memset(v->data,fmt.bits==8?128:0,bytes);
        memcpy(v->write,v->data,bytes);
    }
    addVoice(v);
    V(dst)=(U)v;
    return 0;
}
static U handleSound(U method,U *r){
    Voice *v=P(r[1]);
    U a=r[2],b=r[3],c=r[4];
    if(trace>1 && method!=1009 && method!=1004)LOG("DS %u %x %x %x %x @%x\n",method,r[1],a,b,c,r[0]);
    switch(method){
    case 900:case 1000:return 0x80004002;
    case 901:return ++deviceSound[1];
    case 902:return deviceSound[1]?--deviceSound[1]:0;
    case 903:return newBuffer(P(a),b,NULL);
    case 904:if(a&&V(a)>=16){A(a)[1]=0x80f;A(a)[2]=100;A(a)[3]=100000;}break;
    case 905:return newBuffer(NULL,b,P(a));
    case 1001:return ++v->refs;
    case 1002:
        if(--v->refs)return v->refs;
        unlinkVoice(v);free(v->data);free(v->write);free(v);break;
    case 1003:A(a)[1]=v->flags;A(a)[2]=v->size;break;
    case 1004:{
        U pos=(U)v->pos*v->pcm.align;
        if(a)V(a)=v->size?pos%v->size:0;
        if(b)V(b)=v->size?(pos+(v->freq/50)*v->pcm.align)%v->size:0;
        break;}
    case 1005:if(c)V(c)=18;if(a)memcpy(P(a),&v->pcm,b<18?b:18);break;
    case 1006:V(a)=v->volume;break;
    case 1007:V(a)=v->pan;break;
    case 1008:V(a)=v->freq;break;
    case 1009:V(a)=v->playing?(v->loop?5:1):0;break;
    case 1011:{
        if(r[8]&2){a=0;b=v->size;}
        if(!v->write||a>=v->size||b>v->size)return INVALID;
        v->lockAt=a;v->lockSize=b;
        U part=b>v->size-a?v->size-a:b;
        V(c)=(U)v->write+a;V(r[5])=part;
        if(r[6])V(r[6])=b>part?(U)v->write:0;
        if(r[7])V(r[7])=b-part;
        break;}
    case 1012:
        v->loop=c&1;v->playing=1;
        if(trace)LOG("DS play %u bytes %u Hz vol=%d pan=%d loop=%u\n",v->size,v->freq,v->volume,v->pan,v->loop);
        break;
    case 1013:if(a>=v->size)return INVALID;v->pos=a/v->pcm.align;break;
    case 1014:if(v->flags&1)memcpy(&v->pcm,P(a),16);break;
    case 1015:v->volume=clampi((int)a,-10000,0);levels(v);break;
    case 1016:v->pan=clampi((int)a,-10000,10000);levels(v);break;
    case 1017:v->freq=a?(U)clampi(a,100,200000):v->pcm.rate;break;
    case 1018:v->playing=0;break;
    case 1019:{
        // For 16-bit PCM the byte swap exhausts the counter and the game
        // passes zero to Unlock. Retain the range requested by Lock.
        U off=v->lockAt,n=v->lockSize;
        if(!n || a!=(U)v->write+off)return INVALID;
        U first=n>v->size-off?v->size-off:n;
        memcpy(v->data+off,v->write+off,first);
        if(first<n)memcpy(v->data,v->write,n-first);
        v->lockSize=0;
        break;}
    }
    return 0;
}
U sound(U method,U *r){
    pthread_mutex_lock(&gate);
    U result=handleSound(method,r);
    pthread_mutex_unlock(&gate);
    return result;
}
#ifndef RP_PCM_ONLY
#include "tracks.h"
#endif
