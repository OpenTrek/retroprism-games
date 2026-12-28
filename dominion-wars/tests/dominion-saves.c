// Exercise the guest's disk API without the retail executable or an X server.
#define _GNU_SOURCE
#define _FILE_OFFSET_BITS 64
#include <assert.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

typedef unsigned U;
typedef unsigned char B;
typedef unsigned short W;
typedef unsigned long long Q;
static U error;
#define LOG(...) fprintf(stderr,__VA_ARGS__)
static char *local(const char *s){return (char *)s;}
#include "save.h"

static U startSave(const char *name,const char *data){
    U id=openFile(name,0x40000000,2),written=0;
    assert(id!=~0u);
    assert(writeFile(id,data,strlen(data),&written)&&written==strlen(data));
    return id;
}
static void checkData(const char *name,const char *expected){
    U id=openFile(name,0x80000000,3),written=42;
    assert(id!=~0u);
    char bytes[64]={0};
    assert(fread(bytes,1,sizeof(bytes),handles[id])==strlen(expected));
    assert(!strcmp(bytes,expected));
    assert(!writeFile(id,"x",1,&written)&&!written);
    assert(closeFile(id));
}
static void checkTimer(void){
    SaveTimer t={0};
    U start=~0u-200; // Win32 tick rollover during a battle.
    assert(!autoSaveDue(&t,start,1,7,7,3,1));
    assert(!autoSaveDue(&t,start,2,3,3,3,1));
    assert(!autoSaveDue(&t,start,1,3,3,0,0));
    assert(!autoSaveDue(&t,start+299999,1,3,3,0,0));
    assert(autoSaveDue(&t,start+300000,1,3,3,0,0));
    assert(!autoSaveDue(&t,start+300001,1,3,3,0,0));
    assert(!autoSaveDue(&t,start+300002,1,3,2,3,0));
    assert(autoSaveDue(&t,start+300003,1,2,2,3,0));
    assert(!autoSaveDue(&t,start+700000,1,2,2,3,0));
    assert(!autoSaveDue(&t,start+700001,1,3,3,3,0));
    assert(autoSaveDue(&t,start+700002,1,3,3,3,1));
    assert(!autoSaveDue(&t,start+700003,1,2,2,12,1));
}
int main(void){
    checkTimer();
    char dir[]="/tmp/retroprism-saves-XXXXXX";
    assert(mkdtemp(dir)&&!chdir(dir));
    U data[80];
    assert(findFirst("*.sav",data)==~0u);
    assert(openFile("..\\bad.sav",0x40000000,2)==~0u);
    assert(openFile("rs/test.sav",0x40000000,2)==~0u);
    assert(openFile("options.ds9",0x40000000,2)==~0u);
    assert(openFile("123456789012345678901.sav",0x40000000,2)==~0u);
    U save=startSave("C:\\Fed01AS1.sav","original");
    assert(findFirst("*.sav",data)==~0u);
    assert(closeFile(save));
    assert(saveAttributes("fed01as1.SAV",0)==32);
    save=startSave(".\\FED01AS1.SAV","partial");
    checkData("fed01as1.sav","original");
    // Force a real short write in this process only.
    struct rlimit previous;
    assert(!getrlimit(RLIMIT_FSIZE,&previous));
    struct rlimit limit=previous;
    limit.rlim_cur=8;
    assert(signal(SIGXFSZ,SIG_IGN)!=SIG_ERR&&!setrlimit(RLIMIT_FSIZE,&limit));
    U written;
    assert(!writeFile(save,"data",4,&written)&&written<4);
    assert(!setrlimit(RLIMIT_FSIZE,&previous));
    assert(!closeFile(save));
    checkData("Fed01AS1.sav","original");
    assert(!closeFile(startSave("Fed01AS1.sav","")));
    checkData("Fed01AS1.sav","original");
    assert(closeFile(startSave("fed01as1.sav","updated")));
    checkData("FED01AS1.SAV","updated");
    assert(closeFile(startSave("AutoSave.sav","automatic")));
    assert(!symlink("Fed01AS1.sav","saves/link.sav"));
    assert(openFile("link.sav",0x40000000,2)==~0u);
    assert(openFile("link.sav",0x80000000,3)==~0u);
    assert(!saveAttributes("link.sav",1));
    assert(findFirst("fed01as1.SAV",data)==FindLiteral);
    assert(!strcmp((char*)data+44,"Fed01AS1.sav")&&data[8]==7);
    Q modified;
    memcpy(&modified,data+5,sizeof(modified));
    assert(modified>fileTime(0));
    W date[8];
    systemTime(date,0,0);
    assert(date[0]==1970&&date[1]==1&&date[3]==1&&date[4]==0);
    for(int pass=0;pass<2;pass++){
        U handle=findFirst("C:\\*.SAV",data);
        assert(handle==FindSaves);
        int seen=0,count=0;
        do{
            const char *name=(char*)data+44;
            if(!strcmp(name,"AutoSave.sav"))seen|=1;
            if(!strcmp(name,"Fed01AS1.sav"))seen|=2;
            count++;
        }while(findNext(handle,data));
        assert(error==18&&seen==3&&count==2);
        findClose(handle);
    }
    assert(saveAttributes("autosave.SAV",1));
    assert(saveAttributes("Fed01AS1.sav",1));
    assert(!unlink("saves/link.sav")&&!rmdir("saves"));
    assert(!symlink(".","saves"));
    assert(openFile("test.sav",0x40000000,2)==~0u);
    assert(!unlink("saves")&&!chdir("/")&&!rmdir(dir));
}
