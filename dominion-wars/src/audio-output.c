// The i386 mixer sends stereo PCM to the system SDL2 library on x86-64.
#include <SDL2/SDL.h>
#include <unistd.h>
#include <stdio.h>
#include <errno.h>
#ifndef RP_AUDIO_TITLE
#define RP_AUDIO_TITLE "Dominion Wars"
#endif
int main(void){
    SDL_SetHint(SDL_HINT_APP_NAME,RP_AUDIO_TITLE);
    if(SDL_Init(SDL_INIT_AUDIO)<0)goto fail;
    SDL_AudioSpec spec={.freq=44100,.format=AUDIO_S16LSB,.channels=2,.samples=512};
    SDL_AudioDeviceID dev=SDL_OpenAudioDevice(NULL,0,&spec,NULL,0);
    if(!dev)goto fail;
    fprintf(stderr,"SDL2 output: %s, 44100 Hz, stereo\n",SDL_GetCurrentAudioDriver());
    SDL_PauseAudioDevice(dev,0);
    for(;;){
        unsigned char buf[2048];
        int n=0;
        while(n<sizeof(buf)){
            ssize_t m=read(STDIN_FILENO,buf+n,sizeof(buf)-n);
            if(m<0 && errno==EINTR)continue;
            if(m<=0)goto done;
            n+=m;
        }
        while(SDL_GetQueuedAudioSize(dev)>2*sizeof(buf)){
            if(SDL_GetAudioDeviceStatus(dev)!=SDL_AUDIO_PLAYING)goto fail;
            SDL_Delay(2);
        }
        if(SDL_QueueAudio(dev,buf,n)<0)goto fail;
    }
done:
    SDL_CloseAudioDevice(dev);
    SDL_Quit();
    return 0;
fail:
    fprintf(stderr,"Audio playback failed: %s\n",SDL_GetError());
    SDL_Quit();
    return 1;
}
