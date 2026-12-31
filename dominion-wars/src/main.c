#define _GNU_SOURCE
#define _FILE_OFFSET_BITS 64
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <unistd.h>
#include <string.h>
#include <ctype.h>
#include <malloc.h>
#include <time.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <sys/stat.h>
#include <sys/ucontext.h>
#include <asm/ldt.h>
#include <stdarg.h>
#include <math.h>
#include "api.h"
typedef unsigned U;
typedef unsigned short W;
typedef unsigned char B;
typedef unsigned long long Q;
#define WIN __attribute__((stdcall,force_align_arg_pointer))
#define P(x) ((void*)(x))
#define S(x) ((char*)(x))
#define A(x) ((U*)(x))
#define V(x) (*(U*)(x))
#define LOG(...) fprintf(stderr,__VA_ARGS__)
#define ST(code) case id_##code
static int trace,headless;
static U error,tls[256],tlsn=1,teb[1024];
static void crash(int sig,siginfo_t *info,void *p) {
    greg_t *r=((ucontext_t*)p)->uc_mcontext.gregs;
    LOG("Error %d en %08x dir %p eax %x ebx %x ecx %x edx %x esi %x edi %x esp %x ebp %x\n",sig,r[REG_EIP],info->si_addr,r[REG_EAX],r[REG_EBX],r[REG_ECX],r[REG_EDX],r[REG_ESI],r[REG_EDI],r[REG_ESP],r[REG_EBP]);
    for(int i=0;i<30;i++)LOG(" %x",A(r[REG_ESP])[i]);
    LOG("\n");_exit(128+sig);
}
static Q usec(void){
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC,&ts);
    return ts.tv_sec*1000000ULL+ts.tv_nsec/1000;
}
static U ticks(void){return (U)(usec()/1000);}
static char path[1024];
static char *local(const char *s){
    if(s[0] && s[1]==':') s+=2;
    while(*s=='/'||*s=='\\')s++;
    if(strstr(s,"..")||strlen(s)>1000) return NULL;
    char *t=path;
    while(*s){*t++=*s=='\\'?'/':tolower((B)*s);s++;}
    *t=0;
    return path;
}
#include "save.h"
static U wndproc,quit;
#include "video.h"
#include "audio.h"
static U dispatch(U id,U *r) {
    U a=r[1],b=r[2],c=r[3],d=r[4],e=r[5],f=r[6];
    switch(id){
    ST(BitBlt):return bitcopy(P(a),b,c,d,e,P(f),r[7],r[8]);
    ST(GetVersion):return 0x0a280105;
    ST(GetStartupInfoA):memset(P(a),0,68);V(a)=68;return 0;
    ST(GetModuleHandleA):return 0x400000;
    ST(GetCommandLineA):return (U)"C:\\ds9dw.exe";
    ST(GetModuleFileNameA):return snprintf(P(b),c,"C:\\ds9dw.exe");
    ST(GetCurrentDirectoryA):return snprintf(P(b),a,"C:\\");
    ST(GetFullPathNameA):{U n=snprintf(P(c),b,"C:\\%s",S(a));if(d)V(d)=(U)strrchr(S(c),'\\')+1;return n;}
    ST(GetEnvironmentStringsW):return 0;
    ST(GetEnvironmentStrings):return (U)"PATH=C:\\\0\0";
    ST(GetStdHandle):return 0;
    ST(GetFileType):return a<1024&&handles[a]?1:2;
    ST(GetACP):ST(GetOEMCP):return 1252;
    ST(GetCPInfo):memset(P(b),0,20);V(b)=1;return 1;
    ST(MultiByteToWideChar):{
        U n=d==-1?strlen(P(c))+1:d;
        if(e)for(U k=0;k<n && k<f;k++)((W*)e)[k]=((B*)c)[k];
        return n;}
    ST(WideCharToMultiByte):{
        U n=d;
        if(n==-1){n=1;while(((W*)c)[n-1])n++;}
        if(e)for(U k=0;k<n && k<f;k++)((B*)e)[k]=((W*)c)[k];
        return n;}
    ST(GetStringTypeW):memset(P(d),0,2*c);return 1;
    ST(GetStringTypeA):memset(P(e),0,2*d);return 1;
    ST(GetTickCount):ST(timeGetTime):return ticks();
    ST(QueryPerformanceCounter):*(Q*)a=usec();return 1;
    ST(QueryPerformanceFrequency):*(Q*)a=1000000;return 1;
    ST(GetSystemTimeAsFileTime):*(Q*)a=fileTime(time(NULL));return 0;
    ST(GetLocalTime):ST(GetSystemTime):systemTime(P(a),time(NULL),id==id_GetLocalTime);return 0;
    ST(FileTimeToLocalFileTime):{
        time_t t=*(Q*)a/10000000ULL-11644473600ULL;
        struct tm z;
        if(!localtime_r(&t,&z))return 0;
        *(Q*)b=*(Q*)a+z.tm_gmtoff*10000000LL;
        return 1;}
    ST(FileTimeToSystemTime):systemTime(P(b),*(Q*)a/10000000ULL-11644473600ULL,0);return 1;
    ST(GetTimeZoneInformation):memset(P(a),0,172);return 0;
    ST(GetCurrentThreadId):return 1;
    ST(GetCurrentThread):return -2;
    ST(GetCurrentProcess):return -1;
    ST(GetLastError):return error;
    ST(SetLastError):error=a;return 0;
    ST(TlsAlloc):return tlsn++;
    ST(TlsSetValue):if(a<256)tls[a]=b;return 1;
    ST(TlsGetValue):error=0;return a<256?tls[a]:0;
    ST(InterlockedIncrement):return ++V(a);
    ST(InterlockedDecrement):return --V(a);
    ST(HeapCreate):return 5;
    ST(HeapAlloc):return (U)((b&8)?calloc(1,c):malloc(c));
    ST(HeapFree):free(P(c));return 1;
    ST(HeapSize):return malloc_usable_size(P(c));
    ST(HeapReAlloc):return (U)realloc(P(c),d);
    ST(GlobalAlloc):return (U)calloc(1,b);
    ST(GlobalFree):free(P(a));return 0;
    ST(GlobalLock):ST(GlobalHandle):return a;
    ST(GlobalMemoryStatus):{
        U mem[]={32,20,512<<20,400<<20,1024<<20,800<<20,0x7ffeffff,0x60000000};
        memcpy(P(a),mem,sizeof(mem));return 0;}
    ST(VirtualAlloc):{
        static U cursor=0x30000000;
        if(a && !(c&0x2000))return a;
        if(!a){a=cursor;cursor+=(b+65535)&~65535;}
        void *p=mmap(P(a),b,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0);
        return p==MAP_FAILED?0:(U)p;}
    ST(VirtualFree):if(c==0x4000 && b)madvise(P(a),b,MADV_DONTNEED);return 1;
    ST(GetDriveTypeA):return a && toupper(*S(a))=='D'?5:3;
    ST(GetFileAttributesA):{
        const char *name=saveBase(S(a));
        if(saveName(name))return saveAttributes(name,0);
        struct stat st;char *n=local(P(a));return n && !stat(n,&st)?(S_ISDIR(st.st_mode)?16:32):~0u;}
    ST(CreateFileA):return openFile(P(a),b,e);
    ST(ReadFile):if(a>=1024||!handles[a]){error=6;return 0;}
        V(d)=fread(P(b),1,c,handles[a]);return !ferror(handles[a]);
    ST(WriteFile):return writeFile(a,P(b),c,P(d));
    ST(FlushFileBuffers):
        if(a>=1024||!writers[a])return 0;
        return writeResult(a,!fflush(handles[a])&&!fsync(fileno(handles[a])));
    ST(SetEndOfFile):
        if(a>=1024||!writers[a])return 0;
        return writeResult(a,!fflush(handles[a])&&!ftruncate(fileno(handles[a]),ftell(handles[a])));
    ST(SetFilePointer):
        if(a>=1024||!handles[a]){error=6;return ~0u;}
        if(fseek(handles[a],(int)b,d)){writeResult(a,0);return ~0u;}
        if(c)V(c)=0;
        return ftell(handles[a]);
    ST(CloseHandle):return closeFile(a);
    ST(CreateFileMappingA):return a+1024;
    ST(MapViewOfFile):{
        if(a<1024||a>=2048||!handles[a-1024])return 0;
        int fd=fileno(handles[a-1024]);struct stat st;
        if(fstat(fd,&st))return 0;
        void *p=mmap(NULL,e?e:st.st_size,PROT_READ|PROT_WRITE,MAP_PRIVATE,fd,d);
        return p==MAP_FAILED?0:(U)p;}
    ST(FindFirstFileA):return findFirst(P(a),P(b));
    ST(FindNextFileA):return findNext(a,P(b));
    ST(FindClose):findClose(a);return 1;
    ST(DeleteFileA):{
        const char *name=saveBase(S(a));
        if(saveName(name))return saveAttributes(name,1);
        error=5;return 0;}
    ST(RegOpenKeyExA):LOG("Registro %s\n",S(b));V(e)=0x109;return 0;
    ST(RegCloseKey):return 0;
    ST(RegQueryValueExA):{
        LOG("Clave %s\n",S(b));
        const char *v=!strcasecmp(S(b),"MediaPath")?"D:\\":!strcasecmp(S(b),"ExePath")?"C:\\":NULL;
        if(!v)return 2;
        if(d)V(d)=1;
        if(e && V(f)>strlen(v))strcpy(P(e),v);
        V(f)=strlen(v)+1;return 0;}
    ST(GetUserNameA):ST(GetComputerNameA):snprintf(P(a),V(b),"Linux");V(b)=6;return 1;
    ST(lstrcpyA):return (U)strcpy(P(a),P(b));
    ST(lstrlenA):return strlen(P(a));
    ST(wsprintfA):return vsprintf(P(a),P(b),(va_list)(r+3));
    ST(OutputDebugStringA):LOG("%s",S(a));return 0;
    ST(Sleep):usleep(a*1000);return 0;
    ST(ExitProcess):ST(TerminateProcess):LOG("Salida %d\n",a);exit(a);
    ST(LoadLibraryA):LOG("Biblioteca %s\n",S(a));return 0;
    ST(GetProcAddress):return 0;
    ST(CoInitialize):return 0;
    ST(CoCreateInstance):return 0x80040154;
    ST(WSOCK32_115):return 10091;
    ST(DSOUND_1):return soundDevice(b);
    ST(_BinkSetSoundSystem):ST(_BinkOpenDirectSound):return 1;
    ST(_BinkDDSurfaceType):return 10;
    ST(_BinkOpen):return openTrack(P(a),b);
    ST(_BinkCopyToBuffer):return copyVideoFrame(P(a),P(b),(int)c,d,e,f,r[7]);
    ST(_BinkPause):ST(_BinkGoto):ST(_BinkWait):ST(_BinkNextFrame):
    ST(_BinkDoFrame):ST(_BinkSetVolume):ST(_BinkClose):return trackControl(id,P(a),b);
    ST(FindWindowA):ST(IsIconic):return 0;
    ST(GetKeyState):return keymap[a&255];
    ST(GetSystemMetrics):return a==0?800:a==1?600:0;
    ST(GetClientRect):memcpy(P(b),(int[]){0,0,800,600},16);return 1;
    ST(SetRect):memcpy(P(a),r+2,16);return 1;
    ST(RegisterClassExA):wndproc=A(a)[2];return 1;
    ST(CreateWindowExA):openWindow();LOG("Ventana %s\n",S(c));return 0x1001;
    ST(DefWindowProcA):return 0;
    ST(PostQuitMessage):quit=1;return 0;
    ST(TranslateMessage):return translateMessage(A(a));
    ST(PeekMessageA):return pollmsg(A(a),e);
    ST(DispatchMessageA):return ((U(WIN*)(U,U,U,U))wndproc)(V(a),A(a)[1],A(a)[2],A(a)[3]);
    ST(MessageBoxA):ST(MessageBoxExA):LOG("Mensaje %s | %s\n",S(c),S(b));return 1;
    ST(DirectDrawEnumerateA):return enumDD(a,b);
    ST(DirectDrawCreate):return createDD(a,b,c);
    default:return 1;
    }
}
U platform(U id,U *r){
    if(trace>1 && (frames<9||frames==60||frames==280) && id!=id_EnterCriticalSection && id!=id_LeaveCriticalSection)LOG("%08x %s %x %x %x %x\n",r[0],symbols[id],r[1],r[2],r[3],r[4]);
    return dispatch(id,r);
}
__asm__(".global _start\n_start: xor %ebp,%ebp; pop %esi; mov %esp,%ecx; and $-16,%esp; push %eax; push %esp; push %edx; push $0; push $0; push %ecx; push %esi; push $main; call __libc_start_main; hlt");
int main(int argc,char **argv){
    trace=getenv("DW_TRACE")?atoi(getenv("DW_TRACE")):0;
    headless=0;
    devMode=getenv("DW_DEV")!=NULL;
    if(devMode)saveRoot="saves-dev";
    struct sigaction sa={.sa_sigaction=crash,.sa_flags=SA_SIGINFO};
    sigaction(SIGSEGV,&sa,NULL);sigaction(SIGFPE,&sa,NULL);sigaction(SIGILL,&sa,NULL);
    mallopt(M_MMAP_MAX,0);
    teb[0]=-1;teb[6]=(U)teb;
    struct user_desc t={.entry_number=-1,.base_addr=(U)teb,.limit=4095,.seg_32bit=1,.useable=1};
    if(syscall(SYS_set_thread_area,&t)){perror("TLS");return 1;}
    unsigned short fs=t.entry_number*8+3;
    __asm__ volatile("mov %0,%%fs"::"r"(fs));
    LOG("Dominion Wars | Linux i386 | edición 1.01 USA\n");
    return ((int(*)(void))0x4abd7a)();
}
