#pragma once
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <strings.h>

// Retail 1.01 opens bare filenames relative to the game root. Keep writes in
// the profile's saves directory, even when a name comes from the UI.
enum { SaveNameMax=20+4, FindSaves=0x3013, FindLiteral=0x3012 };
typedef struct {
    int dir, failed;
    char name[SaveNameMax+1], temporary[64];
} SaveWrite;
static FILE *handles[1024];
static SaveWrite *writers[1024];
static DIR *search;

// USA 1.01 states. Only checkpoint a running single-player battle or the
// transition into its Escape menu. Menus and loads must not replace the slot.
enum { EscapeMenu=2, Battle=3, AutoSaveMs=5*60*1000 };
typedef struct { U since; int active; } SaveTimer;
static int autoSaveDue(SaveTimer *timer,U now,U mode,U state,U next,U resume,int closing){
    if(mode!=1){timer->active=0;return 0;}
    if(state!=next)return 0;
    if(state!=Battle){
        int pause=timer->active&&state==EscapeMenu&&resume==Battle;
        timer->active=0;
        return pause;
    }
    if(!timer->active){timer->since=now;timer->active=1;}
    if(!closing&&now-timer->since<AutoSaveMs)return 0;
    timer->since=now;
    return 1;
}

static const char *saveBase(const char *s){
    if(!strncasecmp(s,"C:\\",3)||!strncasecmp(s,"C:/",3))s+=3;
    if(!strncmp(s,".\\",2)||!strncmp(s,"./",2))s+=2;
    return s;
}
static int saveName(const char *s){
    size_t n=strlen(s);
    if(n<5||n>SaveNameMax||strcasecmp(s+n-4,".sav"))return 0;
    if(s[0]=='.'||strstr(s,"..")||strpbrk(s,"/\\:*?\"<>|"))return 0;
    for(;*s;s++)if((B)*s<32)return 0;
    return 1;
}
// Development sessions keep their own slots so a jump never overwrites a game.
static const char *saveRoot="saves";
static int saveDirectory(int create){
    if(create&&mkdir(saveRoot,0700)&&errno!=EEXIST)return -1;
    return open(saveRoot,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
}
// Resolve existing names without changing their displayed capitalization.
static int saveLookup(int dir,const char *base,char *name,struct stat *st){
    if(!saveName(base))return -1;
    strcpy(name,base);
    int fd=dup(dir);
    if(fd<0)return -1;
    DIR *list=fdopendir(fd);
    if(!list){close(fd);return -1;}
    struct dirent *ent;
    errno=0;
    while((ent=readdir(list)))if(!strcasecmp(ent->d_name,base)){
        strcpy(name,ent->d_name);
        break;
    }
    int failed=!ent&&errno;
    closedir(list);
    if(failed)return -1;
    if(fstatat(dir,name,st,AT_SYMLINK_NOFOLLOW))return errno==ENOENT?0:-1;
    return S_ISREG(st->st_mode)?1:-1;
}
static U saveAttributes(const char *base,int removeFile){
    char name[SaveNameMax+1];struct stat st;
    int dir=saveDirectory(0);
    int ok=dir>=0&&saveLookup(dir,base,name,&st)==1;
    if(ok&&removeFile)ok=unlinkat(dir,name,0)==0;
    if(dir>=0)close(dir);
    if(!ok)error=2;
    return removeFile?(U)ok:(ok?32:~0u);
}

static FILE *saveOpen(const char *base,int writing,U disposition,SaveWrite **writer){
    int dir=saveDirectory(writing);
    char name[SaveNameMax+1];struct stat st;
    if(dir<0){error=writing?5:2;return NULL;}
    int found=saveLookup(dir,base,name,&st);
    error=5;
    if(found<0)goto fail;
    if(!writing){
        if(!found){error=2;goto fail;}
        int fd=openat(dir,name,O_RDONLY|O_NOFOLLOW|O_CLOEXEC);
        if(fd<0)goto fail;
        FILE *file=fdopen(fd,"rb");
        if(!file){close(fd);goto fail;}
        close(dir);
        return file;
    }
    // The game's fopen("wb") uses CREATE_ALWAYS. Never truncate a good
    // save until all data has reached disk and the file is closed.
    if(disposition!=2)goto fail;
    SaveWrite *w=calloc(1,sizeof(*w));
    if(!w)goto fail;
    w->dir=dir;
    strcpy(w->name,name);
    static unsigned serial;
    snprintf(w->temporary,sizeof(w->temporary),".writing-%u-%u",(unsigned)getpid(),++serial);
    int fd=openat(dir,w->temporary,O_RDWR|O_CREAT|O_EXCL|O_CLOEXEC|O_NOFOLLOW,0600);
    if(fd<0){free(w);goto fail;}
    FILE *file=fdopen(fd,"w+b");
    if(!file){
        close(fd);
        unlinkat(dir,w->temporary,0);
        free(w);
        goto fail;
    }
    // The retail CRT already buffers its output. Surface short writes to it.
    setvbuf(file,NULL,_IONBF,0);
    *writer=w;
    return file;
fail:
    close(dir);
    return NULL;
}

static U openFile(const char *s,U access,U disposition){
    U i=16;
    while(i<1024&&handles[i])++i;
    if(i==1024){error=4;return ~0u;}
    const char *base=saveBase(s);
    int writing=(access&0x40000000u)!=0;
    if(saveName(base)){
        handles[i]=saveOpen(base,writing,disposition,&writers[i]);
    }else{
        char *n=local(s);
        if(writing){error=5;return ~0u;}
        handles[i]=n?fopen(n,"rb"):NULL;
        if(!handles[i])error=2;
    }
    if(!handles[i]){
        // The game checks for a previous save before creating a new slot.
        if(writing||error!=2||!saveName(base))
            LOG("No se pudo abrir %s (acceso %x, modo %u, error %u)\n",s,access,disposition,error);
        return ~0u;
    }
    LOG("%s %s\n",writing?"Escritura":"Lectura",s);
    error=0;
    return i;
}

static U writeResult(U i,int ok){
    if(!ok){
        if(i<1024&&writers[i])writers[i]->failed=1;
        error=errno==ENOSPC?112:29;
    }
    return ok;
}
static U writeFile(U i,const void *data,U count,U *written){
    if(written)*written=0;
    if(i>=1024||!writers[i]){error=5;return 0;}
    size_t n=fwrite(data,1,count,handles[i]);
    if(written)*written=n;
    return writeResult(i,n==count);
}
static U closeFile(U i){
    if(i>=1024||!handles[i])return 1;
    FILE *f=handles[i];handles[i]=NULL;
    SaveWrite *w=writers[i];
    if(!w)return !fclose(f);
    writers[i]=NULL;
    struct stat st;
    int ok=!w->failed&&!ferror(f)&&!fflush(f)&&!fstat(fileno(f),&st)
           &&st.st_size>0&&!fsync(fileno(f));
    if(fclose(f))ok=0;
    if(ok)ok=renameat(w->dir,w->temporary,w->dir,w->name)==0;
    if(!ok){unlinkat(w->dir,w->temporary,0);error=29;}
    LOG("Partida %s: %s\n",w->name,ok?"guardada":"falló la escritura");
    close(w->dir);
    free(w);
    return ok;
}

// Win32 timestamps are 100 ns intervals since 1601, including on i386.
static Q fileTime(time_t t){return ((Q)t+11644473600ULL)*10000000ULL;}
static void systemTime(W *out,time_t seconds,int localTime){
    struct tm z;
    if(localTime)localtime_r(&seconds,&z);else gmtime_r(&seconds,&z);
    W fields[]={z.tm_year+1900,z.tm_mon+1,z.tm_wday,z.tm_mday,z.tm_hour,z.tm_min,z.tm_sec,0};
    memcpy(out,fields,sizeof(fields));
}
static void findData(U *out,const char *name,const struct stat *st){
    memset(out,0,320);
    out[0]=S_ISDIR(st->st_mode)?16:32;
    Q times[]={fileTime(st->st_ctime),fileTime(st->st_atime),fileTime(st->st_mtime)};
    memcpy(out+1,times,sizeof(times));
    out[8]=st->st_size;
    snprintf((char*)out+44,260,"%s",name);
}
static void findClose(U id){
    if(id==FindSaves&&search){closedir(search);search=NULL;}
}
static U findNext(U id,U *out){
    if(id==FindSaves&&search){
        struct dirent *entry;
        while((entry=readdir(search))){
            struct stat st;
            const char *name=entry->d_name;
            if(saveName(name)&&!fstatat(dirfd(search),name,&st,AT_SYMLINK_NOFOLLOW)&&S_ISREG(st.st_mode)){
                findData(out,name,&st);
                return 1;
            }
        }
    }
    error=18;
    return 0;
}
static U findFirst(const char *pattern,U *out){
    const char *base=saveBase(pattern);
    struct stat st;
    if(!strcasecmp(base,"*.sav")){
        // The save/load menu counts files, closes, then enumerates again.
        findClose(FindSaves);
        int dir=saveDirectory(0);
        if(dir>=0){
            search=fdopendir(dir);
            if(!search)close(dir);
            if(findNext(FindSaves,out))return FindSaves;
            findClose(FindSaves);
        }
    }else if(saveName(base)){
        char name[SaveNameMax+1];
        int dir=saveDirectory(0);
        if(dir>=0){
            int found=saveLookup(dir,base,name,&st);
            close(dir);
            if(found==1){findData(out,name,&st);return FindLiteral;}
        }
    }else{
        char *n=local(pattern);
        if(n&&!stat(n,&st)){
            findData(out,strrchr(n,'/')?strrchr(n,'/')+1:n,&st);
            return FindLiteral;
        }
    }
    error=2;
    return ~0u;
}
