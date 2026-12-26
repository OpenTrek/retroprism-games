#include "hud.hpp"
#include "type.hpp"
#include <cstdio>
#include <cstdlib>
#define GL_GLEXT_PROTOTYPES
#include <GL/glcorearb.h>

namespace hud {
constexpr int W=800,H=600,atlasWidth=4096,atlasHeight=2048;
constexpr int dx[]={-1,0,1,-1,1,-1,0,1},dy[]={-1,-1,-1,0,0,1,1,1};

void Fonts::add(int font,const catalog::Bytes &data){
    const int count=data.read<uint16_t>(0);
    catalog::require(count<=96);
    for(int i=1;i<count&&i<95;++i){
        size_t a=2+12*i;
        int w=data.read<uint16_t>(a+4),h=data.read<uint16_t>(a+6);
        size_t offset=data.word(a+8);
        if(!w||h<5||i+32=='|')continue;
        catalog::require(w<=32&&h<=40&&offset+size_t(w*h)<=data.size());
        auto start=data.begin()+offset;
        // 0xfe is a separate palette entry in several numeric glyphs.
        int peak=0;
        for(int j=0;j<w*h;++j)if(start[j]<=8)peak=std::max<int>(peak,start[j]);
        if(!peak||std::count(start,start+w*h,peak)<3)continue;
        int anchor=std::find(start,start+w*h,peak)-start;
        int last=w*h-1;
        while(last>0&&start[last]!=peak)--last;
        int ax=anchor%w,ay=anchor/w,key=0;
        for(int k=0;k<8;++k){
            int x=ax+dx[k],y=ay+dy[k];
            if(x>=0&&x<w&&y>=0&&y<h&&start[y*w+x]==peak)key|=1<<k;
        }
        auto &bucket=index[key];
        // LCARS fonts store duplicate uppercase and lowercase shapes.
        if(std::any_of(bucket.begin(),bucket.end(),[&](const Glyph &g){
            return g.w==w&&g.h==h&&std::equal(g.mask.begin(),g.mask.end(),start);
        }))continue;
        char code=char(i+32);
        bucket.push_back({code,font,w,h,data.read<int16_t>(a+2),ax,ay,peak,
                          (last/w)*W+last%w,{start,start+w*h}});
    }
}

static bool same(const Glyph &g,const uint16_t *src,uint16_t ink){
    if(src[g.probe]!=ink)return false;
    // Reject fragments of a larger solid shape before testing the palette.
    for(int i=0;i<g.h;i++)
        if(src[i*W-1]==ink||src[i*W+g.w]==ink)return false;
    for(int i=0;i<g.w;i++)
        if(src[i-W]==ink||src[i+g.h*W]==ink)return false;
    int palette[10]={-1,-1,-1,-1,-1,-1,-1,-1,-1,-1};
    for(int y=0;y<g.h;++y)for(int x=0;x<g.w;++x){
        int level=g.mask[y*g.w+x],c=src[y*W+x];
        if((level==g.peak)!=(c==ink))return false;
        if(level){
            if(level>8)level=9;
            if(palette[level]>=0&&palette[level]!=c)return false;
            palette[level]=c;
        }
    }
    return true;
}

const std::vector<Letter>& Fonts::extract(std::vector<uint16_t> &src,bool menu){
    matches.clear();
    if(src.size()!=W*H)return matches;
    used.assign(W*H,0);
    for(int y=1;y<H-1;++y)for(int x=1;x<W-1;++x){
        int at=y*W+x;
        uint16_t color=src[at];
        if((!menu&&!color)||src[at-1]==color||src[at-W]==color)continue;
        int key=0;
        for(int k=0;k<8;++k)if(src[at+dy[k]*W+dx[k]]==color)key|=1<<k;
        for(auto &g:index[key]){
            int l=x-g.ax,t=y-g.ay;
            if(l<1||t<1||l+g.w>=W||t+g.h>=H)continue;
            if((menu&&g.font==0)||(!menu&&t<414&&t+g.h>414))continue;
            if(!same(g,&src[t*W+l],color))continue;
            // Only clear known ink over a recoverable background. Ignore
            // partial, occluded and textured characters instead of guessing.
            auto base=menu?src[t*W+l-1]:0;
            bool clear=true;
            for(int j=0;j<g.h&&clear;++j){
                auto row=&src[(t+j)*W+l];
                if(menu&&(row[-1]!=base||row[g.w]!=base)){clear=false;break;}
                for(int i=0;i<g.w;++i)if(!g.mask[j*g.w+i]&&row[i]!=base){clear=false;break;}
            }
            if(clear)matches.push_back({&g,l,t,color});
        }
    }
    // Keep archive strike order on ties between identical-sized masks.
    // Accept the largest complete shape first. Isolated strokes and short
    // menu patterns also need another character on the same line.
    std::stable_sort(matches.begin(),matches.end(),[](auto &a,auto &b){
        return a.glyph->mask.size()>b.glyph->mask.size();
    });
    size_t n=0;
    for(auto m:matches){
        auto &g=*m.glyph;
        int p=m.y*W+m.x;
        bool busy=false;
        for(int y=0;y<g.h&&!busy;++y)
            for(int x=0;x<g.w;++x)if(used[p+y*W+x]){busy=true;break;}
        if(busy)continue;
        for(int y=0;y<g.h;++y)std::fill_n(&used[p+y*W],g.w,1);
        matches[n++]=m;
    }
    matches.resize(n);
    std::sort(matches.begin(),matches.end(),[](auto a,auto b){
        return std::pair(a.y-a.glyph->top,a.x)<std::pair(b.y-b.glyph->top,b.x);
    });
    auto near=[](Letter a,Letter b){
        return std::max(a.glyph->w,b.glyph->w)>=3&&
               a.y-a.glyph->top==b.y-b.glyph->top&&b.x-a.x-a.glyph->w<=8;
    };
    n=0;
    for(size_t i=0;i<matches.size();++i){
        auto m=matches[i];
        auto &g=*m.glyph;
        if((menu||g.w==1||g.font==0)&&!(i&&near(matches[i-1],m))&&
           !(i+1<matches.size()&&near(m,matches[i+1])))continue;
        matches[n++]=m;
    }
    matches.resize(n);
    for(auto &m:matches){
        auto &g=*m.glyph;
        for(int y=0;y<g.h;++y){
            auto row=&src[(m.y+y)*W+m.x];
            for(int x=0;x<g.w;++x)if(g.mask[y*g.w+x])
                row[x]=menu?row[-1]:0;
        }
    }
    return matches;
}

// Stroke centers follow the individual strikes in group 20. In particular,
// the 12-pixel A has a round shoulder while the other strikes taper. The
// rightmost column of that face is normally only 3/8 covered.
bool technical(cairo_t *cr,char code,int face,double width,double height){
    if(face<4||face>8||!((code>='A'&&code<='Z')||(code>='0'&&code<='9')))return false;
    const double pen[]={1.,1.32,1.76,1.87,2.53};
    double d=pen[face-4],r=d*.5;
    double w=width-(face==5&&width>2&&code!='E'&&code!='F'&&code!='L'?.62:0.);
    double h=height;
    if(code=='I'){cairo_rectangle(cr,0,0,face==5?1.375:w,h);cairo_fill(cr);return true;}
    double L=r,R=w-r,T=r,B=h-r,C=w*.5,M=face==4?4.5:face==5?5.6:face==6?6.9:face==7?7.9:11.5;
    double a=std::min((R-L)*.5,h*.13),b=std::min(h*.126,1.2*a);
    auto move=[&](double x,double y){cairo_move_to(cr,x,y);};
    auto line=[&](double x,double y){cairo_line_to(cr,x,y);};
    auto curve=[&](double x,double y,double u,double v,double p,double q){cairo_curve_to(cr,x,y,u,v,p,q);};
    auto bar=[&](double x,double y,double u,double v){move(x,y);line(u,v);};
    auto top=[&](double y){
        curve(L,y+.35*b,L+.35*a,y,L+a,y);line(R-a,y);curve(R-.35*a,y,R,y+.35*b,R,y+b);
    };
    auto bottom=[&](double y){
        curve(R,y-.35*b,R-.35*a,y,R-a,y);line(L+a,y);curve(L+.35*a,y,L,y-.35*b,L,y-b);
    };
    auto bowl=[&](double y,double z){
        move(L,y);line(R-a,y);curve(R,y,R,y+.45*b,R,y+b);line(R,z-b);
        curve(R,z-.35*b,R-.35*a,z,R-a,z);line(L,z);
    };
    auto loop=[&](double y,double z){
        move(L,y+b);top(y);line(R,z-b);bottom(z);cairo_close_path(cr);
    };
    cairo_save(cr);
    cairo_set_line_width(cr,d);
    cairo_set_line_join(cr,CAIRO_LINE_JOIN_MITER);
    cairo_set_miter_limit(cr,2.7);
    switch(code){
    case 'A':
        if(face==5){move(L,h);line(L,T+b);top(T);line(R,h);}
        else{
            double bend=face==4?h*.44:face==6?h*.4:face==7?h*.52:h;
            move(L,h);line(L,bend);line(C,0);line(R,bend);line(R,h);
            bar(C,0,C,r);
        }
        {
            const double crossbar[]={5.5,5.6,9.7,13.85,19.35};
            bar(L,crossbar[face-4],R,crossbar[face-4]);
        }
        break;
    case 'B':bar(L,0,L,h);bowl(T,M);bowl(M,B);break;
    case 'C':case 'G':
        move(R,h*.28);line(R,T+b);curve(R,T+.35*b,R-.35*a,T,R-a,T);
        line(L+a,T);curve(L+.35*a,T,L,T+.35*b,L,T+b);
        line(L,B-b);curve(L,B-.35*b,L+.35*a,B,L+a,B);
        if(code=='C'){line(R-a,B);curve(R-.35*a,B,R,B-.35*b,R,B-b);line(R,h*.72);}
        else{line(R,B);line(R,h*.53);line(C,h*.53);}
        break;
    case 'D':bar(L,0,L,h);bowl(T,B);break;
    case 'E':case 'F':
        bar(L,0,L,h);bar(L,T,w,T);bar(L,M,face>=6?w*.89:w,M);
        if(code=='E')bar(L,B,w,B);
        break;
    case 'H':bar(L,0,L,h);bar(R,0,R,h);bar(L,M,R,M);break;
    case 'J':move(R,0);line(R,B-b);curve(R,B,R-a,B,0,B);break;
    case 'K':bar(L,0,L,h);bar(R,0,L,M+.2);bar(L,M,R,h);break;
    case 'L':move(L,0);line(L,B);line(w,B);break;
    case 'M':bar(L,0,L,h);bar(R,0,R,h);move(L,T);line(C,h*(face<=5?.48:.69));line(R,T);break;
    case 'N':bar(L,0,L,h);bar(R,0,R,h);bar(L,h*.085,R,h*.90);break;
    case 'O':loop(T,B);break;
    case 'P':bar(L,0,L,h);bowl(T,face==5?6.5:M+.6);break;
    case 'Q':loop(T,B-r);bar(C,h*.76,R,h);break;
    case 'R':bar(L,0,L,h);bowl(T,M);move(C,M);curve(R,M,R,M+.5*b,R,M+b);line(R,h);break;
    case 'S':
        move(R,h*.32);line(R,T+b);curve(R,T,R-a,T,C,T);curve(L,T,L,T+b,L,T+1.2*b);
        line(L,.35*h);curve(L,.46*h,R,.53*h,R,.64*h);
        line(R,B-b);bottom(B);line(L,.68*h);break;
    case 'T':bar(0,T,w,T);bar(C,T,C,h);break;
    case 'U':move(R,0);line(R,B-b);bottom(B);line(L,0);break;
    case 'V':move(L,0);line(C,h);line(R,0);break;
    case 'W':
        move(L,0);line(L,h-r);line(C,h*(face<=5?.57:.32));line(R,h-r);line(R,0);break;
    case 'X':bar(L,0,R,h);bar(R,0,L,h);break;
    case 'Y':move(L,0);line(C,h*.44);line(R,0);bar(C,h*.44,C,h);break;
    case 'Z':move(0,T);line(R,T);line(L,B);line(w,B);break;
    case '0':
        if(face==4)cairo_rectangle(cr,L,T,R-L,B-T);
        else loop(T,B);
        break;
    case '1':move(0,T);line(R,T);line(R,h);break;
    case '2':
        move(L,.32*h);line(L,T+b);top(T);line(R,.32*h);
        curve(R,.44*h,L,.51*h,L,.68*h);line(L,B);line(w,B);break;
    case '3':move(L,h*.29);line(L,T+b);top(T);line(R,M-b);
        curve(R,M,R-a,M,C,M);curve(R,M,R,M+b,R,M+b);
        line(R,B-b);bottom(B);line(L,h*.72);break;
    case '4':move(w,h*.57);line(L,h*.57);line(L,h*.34);line(R-.55*r,T);line(R-.55*r,h);break;
    case '5':move(w,T);line(L,T);line(L,M);line(R-a,M);curve(R,M,R,M+b,R,M+b);
        line(R,B-b);bottom(B);line(L,h*.72);break;
    case '6':loop(M,B);move(L,M+b);line(L,T+b);top(T);break;
    case '7':move(0,T);line(R,T);line(L,h*.77);line(L,h);break;
    case '8':loop(T,M);loop(M,B);break;
    case '9':loop(T,M);move(R,M-b);line(R,B-b);bottom(B);break;
    }
    cairo_stroke(cr);
    cairo_restore(cr);
    return true;
}

// Reconnect the single-pixel plotter faces directly from their stroke
// graph. Use a diagonal only when no orthogonal stroke joins its ends.
static void plotter(cairo_t *cr,const Glyph &g){
    auto ink=[&](int x,int y){
        return x>=0&&x<g.w&&y>=0&&y<g.h&&g.mask[y*g.w+x]*2>=g.peak;
    };
    cairo_set_line_width(cr,1.);
    cairo_set_line_cap(cr,CAIRO_LINE_CAP_ROUND);
    for(int y=0;y<g.h;++y)for(int x=0;x<g.w;++x)if(ink(x,y)){
        bool end=true;
        for(int k=0;k<8;++k){
            int u=x+dx[k],v=y+dy[k];
            if(!ink(u,v)||(u!=x&&v!=y&&(ink(x,v)||ink(u,y))))continue;
            end=false;
            if(v<y||(v==y&&u<x))continue;
            cairo_move_to(cr,x+.5,y+.5);cairo_line_to(cr,u+.5,v+.5);
        }
        if(end||((ink(x+1,y)||ink(x-1,y))&&(ink(x,y-1)||ink(x,y+1)))){
            cairo_move_to(cr,x,y+.5);cairo_line_to(cr,x+1,y+.5);
        }
    }
    cairo_stroke(cr);
}

Fonts::~Fonts(){if(atlas)glDeleteTextures(1,&atlas);}
void Fonts::prepare(const catalog::Archive &archive){
    for(int font:{4,5,6,7,8,1,0})add(font,archive.font(font));
    // 9/5 and 12/5 scaling repeat after exactly five guest positions.
    // Rasterize the paths once for every possible origin. Screen-space
    // quads then read one coverage value per display pixel, without filtering.
    std::vector<unsigned char> mask(atlasWidth*atlasHeight);
    auto surface=cairo_image_surface_create_for_data(mask.data(),CAIRO_FORMAT_A8,atlasWidth,atlasHeight,atlasWidth);
    auto cr=cairo_create(surface);
    cairo_set_source_rgb(cr,1,1,1);
    int x=0,y=0,row=0,count=0;
    for(auto &bucket:index)for(auto &g:bucket){
        ++count;
        for(int i=0;i<50;++i){
            int sx=i>=25?12:9,fx=i%5,fy=i/5%5;
            int w=(sx*g.w+fx+4)/5,h=(9*g.h+fy+4)/5;
            if(x+w>atlasWidth){x=0;y+=row;row=0;}
            g.tiles[i]={x,y,w,h};
            cairo_save(cr);
            cairo_translate(cr,x+fx*.2,y+fy*.2);
            cairo_scale(cr,sx*.2,1.8);
            cairo_rectangle(cr,0,0,g.w,g.h);
            cairo_clip(cr);
            if(!technical(cr,g.code,g.font,g.w,g.h))plotter(cr,g);
            cairo_restore(cr);
            x+=w;row=std::max(row,h);
        }
    }
    cairo_surface_flush(surface);
    bool valid=cairo_status(cr)==CAIRO_STATUS_SUCCESS&&y+row<=atlasHeight&&count;
    cairo_destroy(cr);
    cairo_surface_destroy(surface);
    catalog::require(valid);
    glGenTextures(1,&atlas);
    glBindTexture(GL_TEXTURE_2D,atlas);
    glTexImage2D(GL_TEXTURE_2D,0,GL_R8,atlasWidth,atlasHeight,0,GL_RED,GL_UNSIGNED_BYTE,mask.data());
    GLint red[]={GL_RED,GL_RED,GL_RED,GL_RED};
    glTexParameteriv(GL_TEXTURE_2D,GL_TEXTURE_SWIZZLE_RGBA,red);
    if(getenv("DW_UI_TRACE"))fprintf(stderr,"UI font atlas: %d shapes, %d rows\n",count,y+row);
}

void Fonts::update(std::vector<uint16_t> &src,bool menu){
    if(!atlas)return;
    // The artwork adapter removes animated titles before this pass. When
    // only the highlight changes, reuse both the cleaned menu and its quads.
    if(menu&&!previousMenu.empty()&&src==previousMenu){
        src=cleanMenu;
        return;
    }
    if(menu)previousMenu=src;
    else previousMenu.clear();
    quads.clear();
    extract(src,menu);
    if(menu)cleanMenu=src;
    if(getenv("DW_UI_TRACE"))fprintf(stderr,"UI glyphs: %zu\n",matches.size());
    for(auto &m:matches){
        bool wide=!menu&&m.y<414;
        int x=m.x*(wide?12:9),y=m.y*9;
        auto &tile=m.glyph->tiles[(wide?25:0)+5*(y%5)+x%5];
        int left=x/5+(wide?0:240),top=y/5;
        unsigned c=m.color;
        unsigned tint=0xff000000|((c>>11)*255/31<<16)|(((c>>5)&63)*255/63<<8)|((c&31)*255/31);
        for(int i:{0,1,3,0,3,2}){
            int dx=i&1?tile.w:0,dy=i&2?tile.h:0;
            quads.push_back({float(left+dx),float(top+dy),0,1,tint,0,
                             float(tile.u+dx)/atlasWidth,float(tile.v+dy)/atlasHeight});
        }
    }
}
unsigned Fonts::draw(retro::gl::Canvas &canvas){
    if(quads.empty())return 0;
    glViewport(0,0,1920,1080);
    glScissor(0,0,1920,1080);
    canvas.begin(quads.data(),quads.size(),1920,1080);
    canvas.draw(0,quads.size(),atlas,retro::gl::Premultiplied);
    return quads.size()/3;
}
}
