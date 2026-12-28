#include "bridge.h"
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <X11/XKBlib.h>
static Display *disp;
static Window win;
static Atom closeAtom;
static XImage *ximage;
static U frames;
static U buttons;
static U keymap[256];
static void autoSave(int closing){
    static SaveTimer timer;
    static int saving;
    if(saving||!autoSaveDue(&timer,ticks(),V(0x4c99c8),V(0x4c99f4),
                           V(0x4c99f8),V(0x4db5bc),closing))return;
    // Use the same serializer, resume state and reserved slot as the USA
    // 1.01 WM_ACTIVATE handler. A disk error can pump messages recursively.
    saving=1;
    U previous=V(0x4db5bc);
    V(0x4db5bc)=Battle;
    ((int (*)(const char *))0x44d830)(S(0x4d2ccc));
    V(0x4db5bc)=previous;
    saving=0;
}
static void closeGame(void){
    autoSave(1);
    exit(0);
}
static void openWindow(void){
    if(headless||disp||gpu||initGPU())return;
    disp=XOpenDisplay(NULL);
    if(!disp){LOG("No se puede abrir la pantalla X11\n");exit(2);}
    XkbSetDetectableAutoRepeat(disp,True,NULL);
    int screen=DefaultScreen(disp);
    win=XCreateSimpleWindow(disp,RootWindow(disp,screen),0,0,800,600,0,0,0);
    XStoreName(disp,win,"Star Trek: Deep Space Nine - Dominion Wars | RetroPrism CPU");
    XSizeHints hints={.flags=PMinSize|PMaxSize,.min_width=800,.min_height=600,.max_width=800,.max_height=600};
    XSetWMNormalHints(disp,win,&hints);
    closeAtom=XInternAtom(disp,"WM_DELETE_WINDOW",False);
    XSetWMProtocols(disp,win,&closeAtom,1);
    XSelectInput(disp,win,KeyPressMask|KeyReleaseMask|ButtonPressMask|ButtonReleaseMask|PointerMotionMask|ExposureMask);
    XMapWindow(disp,win);
    ximage=XCreateImage(disp,DefaultVisual(disp,screen),DefaultDepth(disp,screen),ZPixmap,0,calloc(800*600,4),800,600,32,0);
    if(!ximage||ximage->bits_per_pixel!=32)exit(2);
    XFlush(disp);
}
static void display(W *src){
    if(!disp)return;
    U *dst=(U*)ximage->data;
    for(int i=0;i<800*600;i++){U p=src[i];dst[i]=((p&0xf800)<<8)|((p&0x7e0)<<5)|((p&31)<<3);}
    XPutImage(disp,win,DefaultGC(disp,DefaultScreen(disp)),ximage,0,0,0,0,800,600);
    XFlush(disp);
}
#include "dev.h"
static U virtualKey(KeySym k){
    if(k>='a'&&k<='z')return k-32;
    if(k<128)return k;
    if(k>=XK_F1&&k<=XK_F12)return 112+k-XK_F1;
    switch(k){
    case XK_Escape:return 27;case XK_Return:return 13;case XK_Tab:return 9;
    case XK_BackSpace:return 8;case XK_Delete:return 46;
    case XK_Shift_L:case XK_Shift_R:return 16;
    case XK_Control_L:case XK_Control_R:return 17;
    case XK_Alt_L:case XK_Alt_R:return 18;
    case XK_Left:return 37;case XK_Up:return 38;case XK_Right:return 39;case XK_Down:return 40;
    default:return 0;}
}
// The retail message loop calls TranslateMessage before DispatchMessage.
// Escape opens the mission menu through WM_CHAR, once per physical press.
enum { KeyDown=0x100, KeyUp=0x101, CharMessage=0x102, EscapeKey=27 };
static U pendingChar,charParams;
static U keyParams(U type,U key,U scan){
    U flags=type==KeyUp?0xc0000000u:keymap[key]?0x40000000u:0;
    keymap[key]=type==KeyDown?0x8000:0;
    if(key==EscapeKey)scan=1; // Win32 set 1, not the SDL USB usage.
    return 1|(scan<<16)|flags;
}
static U translateMessage(const U *m){
    if(m[1]==KeyDown){
        U key=m[2];
        if(key==EscapeKey && !(m[3]&0x40000000u))pendingChar=key;
        // The retail save-name edit box consumes WM_CHAR, not virtual keys.
        if(!keymap[17]&&!keymap[18]){
            if(key>='A'&&key<='Z')pendingChar=keymap[16]?key:key+32;
            if((key>='0'&&key<='9')||key==' '||key==8||key==13)pendingChar=key;
            if(key=='-')pendingChar=keymap[16]?'_':'-';
        }
        charParams=m[3];
    }
    return m[1]==KeyDown||m[1]==KeyUp;
}
static U pollmsg(U *m,U remove){
    static int start;
    U type=0,key=0,xy=0;
    // Loading from Escape releases the old battle before the last menu
    // update. Drop its stale draw callback once the scene is gone. The
    // game installs fresh callbacks when it enters the next state.
    if(V(0x4c99f4)==EscapeMenu && V(0x4c99f8)==1 &&
       !V(0x709158) && V(0x709100)==0x4022a0)V(0x709100)=0;
    if(wndproc&&start)devApply();
    if(quit){quit=0;type=18;}
    else if(!start && wndproc){start=1;type=28;key=1;}
    else if(pendingChar){
        type=CharMessage;key=pendingChar;xy=charParams;
        if(remove&1)pendingChar=0;
    }
    else if(gpu&&nextEvent<eventCount){
        Input e=events[nextEvent++];
        if(e.type==18 || (e.type==KeyDown && e.key==123))closeGame();
        if(e.type==DevJump){devRequest(e.key,e.x);return 0;}
        type=e.type;
        if(type==KeyDown||type==KeyUp){
            key=e.key&255;
            xy=keyParams(type,key,e.x);
        }else{
            if(type==513||type==516)buttons|=e.key;
            if(type==514||type==517)buttons&=~e.key;
            if(e.key)keymap[e.key]=(buttons&e.key)?0x8000:0;
            key=buttons;
            xy=(W)e.x|((U)e.y<<16);
        }
    }
    else if(disp)while(XPending(disp)){
        XEvent ev;XNextEvent(disp,&ev);
        if(ev.type==ClientMessage && (Atom)ev.xclient.data.l[0]==closeAtom)closeGame();
        if(ev.type==KeyPress||ev.type==KeyRelease){
            key=virtualKey(XLookupKeysym(&ev.xkey,0));
            if(key==123)closeGame();
            type=ev.type==KeyPress?KeyDown:KeyUp;
            xy=keyParams(type,key,ev.xkey.keycode-8);break;
        }
        if(ev.type==MotionNotify||ev.type==ButtonPress||ev.type==ButtonRelease){
            int x=ev.xmotion.x,y=ev.xmotion.y;
            xy=(x&65535)|((U)y<<16);type=512;
            if(ev.type!=MotionNotify){
                int right=ev.xbutton.button==3;
                U bit=right?2:1;
                if(ev.xbutton.button!=1&&!right)continue;
                type+=(ev.type==ButtonPress?1:2)+3*right;
                if(ev.type==ButtonPress)buttons|=bit;else buttons&=~bit;
                keymap[bit]=(buttons&bit)?0x8000:0;
            }
            key=buttons;break;
        }
    }
    if(!type)return 0;
    // The game recenters the pointer. Compensate for pending motion
    // without moving the physical X11 pointer.
    if(type>=512 && type<=518){
        int oldx=*(short*)0x5ed71c+*(short*)0xaaf662;
        int oldy=*(short*)0x5ed71e + *(short*)0xaaf660;
        int x=(short)xy,y=(short)(xy>>16);
        xy=(W)(400+x-oldx)|((U)(W)(300+y-oldy)<<16);

    }
    if(trace)LOG("Evento %u %x %x %x\n",frames,type,key,xy);
    m[0]=0x1001;m[1]=type;m[2]=key;m[3]=xy;m[4]=ticks();m[5]=xy&65535;m[6]=xy>>16;
    return 1;
}
