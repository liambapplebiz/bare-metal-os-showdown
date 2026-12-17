#include "gfx.h"
#include "hw.h"

/* Immediate-mode software renderer. All coordinates pass through a local
   origin and a screen-space clip stack. The cursor never enters the scene. */
int sw,sh;
static u32 frame[1280*800] __attribute__((aligned(64)));
static u32 old_view[1280*800] __attribute__((aligned(64)));
static u32 *scanout;
static int scan_stride,ox,oy;
typedef struct { int l,t,r,b; } Bounds;
static Bounds clips[24];
static int level;
#define clip (clips[level])
static inline bool visible(int x,int y) {
    return x>=clip.l&&x<clip.r&&y>=clip.t&&y<clip.b;
}

static inline u32 *at(int x,int y){return frame+y*sw+x;}
static inline u32 interp(u32 a,u32 b,int t){
    u32 m=0xff00ff;
    u32 v=((a&m)*(256-t)+(b&m)*t)>>8;
    u32 g=((a&0xff00)*(256-t)+(b&0xff00)*t)>>8;
    return (v&m)|(g&0xff00);
}
u32 mix(u32 a,u32 b,int t){
    return t<1?a:t>=255?b:interp(a,b,t+(t>>7));
}
static inline void dot(int x,int y,u32 c,int alpha){
    if(alpha<1||!visible(x,y))return;
    u32 *to=at(x,y);
    *to=alpha>=255?c:interp(*to,c,alpha+(alpha>>7));
}
static inline void flood(u32 *dst,u32 c,int n){
    __asm__ volatile("rep stosl":"+D"(dst),"+c"(n):"a"(c):"memory");
}
static void span(int a,int b,int y,u32 c,int alpha){
    a=max(a,clip.l); b=min(b,clip.r);
    if(a>=b||alpha<=0||y<clip.t||y>=clip.b)return;
    u32 *p=at(a,y);
    if(alpha>=255)flood(p,c,b-a);
    else {
        alpha+=alpha>>7;
        for(int x=a;x<b;x++,p++)*p=interp(*p,c,alpha);
    }
}

void origin(int x,int y){ox=x;oy=y;}
void clip_push(int x,int y,int w,int h){
    x+=ox;y+=oy;
    Bounds sub={max(x,clip.l),max(y,clip.t),min(x+w,clip.r),min(y+h,clip.b)};
    if(level+1<ARRAY_LEN(clips))clips[++level]=sub;
}
void clip_pop(void){if(level>0)--level;}
void pixel(int x,int y,u32 c){x+=ox;y+=oy;if(visible(x,y))*at(x,y)=c;}
void rect(int x,int y,int w,int h,u32 c){
    x+=ox;y+=oy;
    int a=max(x,clip.l),b=min(x+w,clip.r),end=min(y+h,clip.b);
    if(b<=a)return;
    for(int j=max(y,clip.t);j<end;j++)flood(at(a,j),c,b-a);
}
void blend(int x,int y,int w,int h,u32 c,int a){
    x+=ox;y+=oy;
    int end=min(y+h,clip.b);
    for(int j=max(y,clip.t);j<end;j++)span(x,x+w,j,c,a);
}
void glow(int x,int y,int rx,int ry,u32 color,int alpha){
    x+=ox;y+=oy;
    int a=max(x-rx,clip.l),b=min(x+rx+1,clip.r);
    int t=max(y-ry,clip.t),end=min(y+ry+1,clip.b);
    if(b<=a||end<=t||rx<=0||ry<=0)return;
    int xs=(alpha<<18)/(rx*rx),ys=(alpha<<18)/(ry*ry);
    for(int j=t;j<end;j++){
        int row=(alpha<<18)-(j-y)*(j-y)*ys;
        if(row<=0)continue;
        for(int i=a;i<b;i++){
            int f=(row-(i-x)*(i-x)*xs)>>18;
            if(f>0)dot(i,j,color,f);
        }
    }
}
void sprite(int x,int y,int w,int h,const u32 *pixels,int alpha){
    x+=ox;y+=oy;
    int b=min(x+w,clip.r),end=min(y+h,clip.b);
    for(int j=max(clip.t,y);j<end;j++){
        const u32 *row=pixels+(j-y)*w;
        for(int i=max(clip.l,x);i<b;i++){
            u32 p=row[i-x];int a=(p>>24);
            if(a)dot(i,j,p,(a*alpha+127)/255);
        }
    }
}
void gradient(int x,int y,int w,int h,u32 top,u32 bottom){
    x+=ox;y+=oy;
    int end=min(y+h,clip.b);
    for(int j=max(y,clip.t);j<end;j++)
        span(x,x+w,j,mix(top,bottom,(j-y)*255/max(1,h-1)),255);
}
static inline int inset(int r,int row) {
    if(row>=r||r==0)return 0;
    float d=r-row-.5f;
    return iround((r-fsqrt(r*r-d*d))*256.f);
}
/* Left and right ends of each span have eight bits of fractional coverage. */
static void round_box(int x,int y,int w,int h,int r,u32 from,u32 to,int a,bool edge){
    x+=ox;y+=oy;
    r=clamp(r,0,min(w,h)/2);
    if(x+w<=clip.l||x>=clip.r||h<1||w<1)return;
    for(int j=max(0,clip.t-y);j<min(h,clip.b-y);j++){
        int d=min(j,h-1-j),q=inset(r,d);
        int l=x+(q>>8),b=x+w-1-(q>>8),f=q&255;
        u32 c=from==to?from:mix(from,to,j*255/max(h-1,1));
        if(f||edge){
            int alpha=(a*(256-f))>>8;
            dot(l,y+j,c,alpha); if(l!=b)dot(b,y+j,c,alpha);
            ++l;--b;
        }
        if(edge&&d>0){
            int iq=256+inset(max(0,r-1),d-1);
            int limit=x+(iq>>8);
            if(limit>l){
                span(l,limit,y+j,c,a);
                span(x+w-(iq>>8),b+1,y+j,c,a);
            }
            if(iq&255){
                int alpha=(a*(iq&255))>>8;
                dot(limit,y+j,c,alpha);dot(x+w-1-(iq>>8),y+j,c,alpha);
            }
        }else span(l,b+1,y+j,c,a);
    }
}
void roundrect(int x,int y,int w,int h,int r,u32 c){round_box(x,y,w,h,r,c,c,255,false);}
void roundblend(int x,int y,int w,int h,int r,u32 c,int a){round_box(x,y,w,h,r,c,c,a,false);}
void outline(int x,int y,int w,int h,int r,u32 c){round_box(x,y,w,h,r,c,c,255,true);}
void roundgrad(int x,int y,int w,int h,int r,u32 a,u32 b){round_box(x,y,w,h,r,a,b,255,false);}

void disc(int x,int y,int r,u32 c){
    x+=ox;y+=oy;
    if(r<=0){dot(x,y,c,255);return;}
    float radius=r+.22f;
    for(int j=max(-r,clip.t-y);j<=min(r,clip.b-y-1);j++){
        float half=fsqrt(radius*radius-j*j)+.5f;
        int n=(int)half,alpha=(int)((half-n)*255.f);
        span(x-n+1,x+n,y+j,c,255);
        dot(x-n,y+j,c,alpha);dot(x+n,y+j,c,alpha);
    }
}
void ring(int x,int y,int r,int thick,u32 c){
    if(thick>=r){disc(x,y,r,c);return;}
    x+=ox;y+=oy;
    float outer=r+.22f,inner=outer-thick;
    for(int j=max(-r,clip.t-y);j<=min(r,clip.b-y-1);j++){
        float a=fsqrt(outer*outer-j*j)+.5f;
        float b=abs(j)>=inner?0:fsqrt(inner*inner-j*j)+.5f;
        int m=(int)b,n=(int)a,fa=(int)((a-n)*255.f);
        if(m==0)span(x-n+1,x+n,y+j,c,255);
        else{
            int fb=(int)((1.f-b+m)*255.f);
            dot(x-m,y+j,c,fb);dot(x+m,y+j,c,fb);
            span(x-n+1,x-m,y+j,c,255);span(x+m+1,x+n,y+j,c,255);
        }
        dot(x-n,y+j,c,fa);dot(x+n,y+j,c,fa);
    }
}

void line(int x1,int y1,int x2,int y2,int thick,u32 c){
    x1+=ox;x2+=ox;y1+=oy;y2+=oy;
    if(thick<1)return;
    if(x1==x2&&y1==y2){disc(x1-ox,y1-oy,thick/2,c);return;}
    if(thick<=2&&(x1==x2||y1==y2)){
        if(x1==x2)rect(x1-ox-thick/2,min(y1,y2)-oy,thick,abs(y2-y1)+1,c);
        else rect(min(x1,x2)-ox,y1-oy-thick/2,abs(x2-x1)+1,thick,c);
        return;
    }
    bool reverse=abs(y2-y1)>abs(x2-x1);
    if(reverse){int t=x1;x1=y1;y1=t;t=x2;x2=y2;y2=t;}
    if(x1>x2){int t=x1;x1=x2;x2=t;t=y1;y1=y2;y2=t;}
    float dx=x2-x1,dy=y2-y1,k=dy/dx,denom=1.f/(dx*dx+dy*dy);
    float r=thick*.5f+.5f;
    int side=thick+1;
    int first=max(x1-side,reverse?clip.t:clip.l),last=min(x2+side,reverse?clip.b:clip.r);
    for(int x=first;x<last;x++){
        int cy=iround(y1+(clamp(x,x1,x2)-x1)*k);
        int lim=min(cy+side,reverse?clip.r:clip.b);
        for(int y=max(cy-side,reverse?clip.l:clip.t);y<lim;y++){
            float t=((x-x1)*dx+(y-y1)*dy)*denom;
            t=t<0?0:t>1?1:t;
            float u=(x-x1)-t*dx,v=(y-y1)-t*dy;
            float sq=u*u+v*v;
            if(sq<r*r){
                int a=(int)((r-fsqrt(sq))*255);
                if(reverse)dot(y,x,c,a);else dot(x,y,c,a);
            }
        }
    }
}
void triangle(int ax,int ay,int bx,int by,int cx,int cy,u32 c){
    int xx[]={ax+ox,bx+ox,cx+ox,ax+ox}, yy[]={ay+oy,by+oy,cy+oy,ay+oy};
    int start=max(clip.t,min(min(ay,by),cy)+oy),stop=min(clip.b,max(max(ay,by),cy)+oy);
    for(int j=start;j<stop;j++){
        int p[3],n=0;
        for(int i=0;i<3;i++){
            if((yy[i]>j)==(yy[i+1]>j))continue;
            p[n++]=xx[i]+(j-yy[i])*(xx[i+1]-xx[i])/(yy[i+1]-yy[i]);
        }
        if(n==2)span(min(p[0],p[1]),max(p[0],p[1])+1,j,c,255);
    }
}

void blit(int x,int y,int w,int h,const u32 *pixels,int stride){
    x+=ox;y+=oy;
    int a=max(clip.l,x),b=min(x+w,clip.r);
    if(b<=a)return;
    for(int j=max(clip.t,y);j<min(clip.b,y+h);j++)
        memcpy(at(a,j),pixels+(j-y)*stride+(a-x),(b-a)*4);
}
void save_rect(int x,int y,int w,int h,u32 *out){
    x+=ox;y+=oy;
    int a=max(clip.l,x),b=min(x+w,clip.r);
    if(b<=a)return;
    for(int j=max(clip.t,y);j<min(clip.b,y+h);j++)
        memcpy(out+(j-y)*w+(a-x),at(a,j),(b-a)*4);
}
static inline u32 interp4(u32 a,u32 b,int t){
    u32 m=0xff00ff,n=~m;
    u32 low=((a&m)*(256-t)+(b&m)*t)>>8;
    u32 high=(((a>>8)&m)*(256-t)+((b>>8)&m)*t);
    return (low&m)|(high&n);
}
void image(int x,int y,int w,int h,const u32 *src,int iw,int ih,bool transparent){
    if(w<=0||h<=0)return;
    if(w==iw&&h==ih&&!transparent){blit(x,y,w,h,src,iw);return;}
    x+=ox;y+=oy;
    int dl=(iw<<16)/w,dt=(ih<<16)/h;
    int l=max(0,clip.l-x),b=min(w,clip.r-x);
    for(int j=max(0,clip.t-y);j<min(h,clip.b-y);j++){
        int v=clamp((j*dt+(dt>>1)-32768)>>8,0,((ih-1)<<8)-1);
        int sy=(v>>8)*iw,fy=v&255;
        const u32 *row=src+sy;
        for(int i=l;i<b;i++){
            int u=clamp((i*dl+(dl>>1)-32768)>>8,0,((iw-1)<<8)-1);
            const u32 *p=row+(u>>8);int fx=u&255;
            u32 c=interp4(interp4(p[0],p[1],fx),interp4(p[iw],p[iw+1],fx),fy);
            if(transparent)dot(i+x,j+y,c,c>>24);
            else *at(i+x,j+y)=c;
        }
    }
}

/* Procedural penumbra evaluated only along a panel's outer edges. */
void shade(int x,int y,int w,int h,int rad,int spread,int dy,u32 color,int alpha){
    x+=ox;y+=oy+dy;
    int r=clamp(rad,0,min(w,h)/2);
    if(spread<1)return;
    int a=max(clip.l,x-spread),b=min(clip.r,x+w+spread);
    for(int j=max(clip.t,y-spread);j<min(clip.b,y+h+spread);j++){
        int v=max(0,max(y+r-j,j-(y+h-r-1)));
        int d=max(0,v-r);
        int k=spread-d;
        if(k<=0)continue;
        if(v>r||j-y<abs(dy)||y+h-j<=abs(dy))
            span(x+r,x+w-r,j,color,alpha*k*k/(spread*spread));
        for(int i=a;i<b;i++){
            if(i==x+r)i=x+w-r;
            if(i>=b)break;
            if(i>=x+r&&i<x+w-r)continue;
            int u=max(x+r-i,i-(x+w-r-1));
            int q=max(0,(int)fsqrt((float)(u*u+v*v))-r);
            if(q<spread){
                int f=spread-q;
                dot(i,j,color,alpha*f*f/(spread*spread));
            }
        }
    }
}
/* App content can reach the client edge. Preserve the scene in a tiny
   four-corner scratch and apply a coverage mask after compositing the app. */
static u32 corners[3][4][28*28];
static int mask_depth;
void frame_mask(int x,int y,int w,int h,int r,bool save){
    x+=ox;y+=oy;
    int idx=save?mask_depth++:--mask_depth;
    if((unsigned)idx>=ARRAY_LEN(corners))return;
    r=clamp(r,0,28);
    for(int k=0;k<4;k++){
        for(int j=0;j<r;j++){
            int v=k&2?y+h-1-j:y+j;
            if(v<clip.t||v>=clip.b)continue;
            for(int i=0;i<r;i++){
                int u=k&1?x+w-1-i:x+i;
                if(u<clip.l||u>=clip.r)continue;
                u32 *s=&corners[idx][k][j*r+i], *p=at(u,v);
                if(save)*s=*p;
                else{
                    float a=r-i-.5f,b=r-j-.5f;
                    int alpha=iround((fsqrt(a*a+b*b)-r+.5f)*255.f);
                    *p=mix(*p,*s,alpha);
                }
            }
        }
    }
}

extern const u8 art_font[];
static u8 typeface[6*1024*1024] __attribute__((aligned(64)));
typedef struct __attribute__((packed)) {u32 start;u8 advance,w,h,unused;} Glyph;
static void fonts_init(void) {
    const u8 *p=art_font+4;
    u8 *dst=typeface,*end=dst+*(const u32*)art_font;
    while(dst<end){
        int tag=*p++;
        if(tag<128){int n=tag+1;memcpy(dst,p,n);dst+=n;p+=n;}
        else {int n=(tag&63)+3;memset(dst,tag&64?255:0,n);dst+=n;}
    }
}
static const Glyph *face(int size,int style){
    size=clamp(size,11,96);
    if(style==MONO)size=min(size,18);
    if(style==LIGHT)size=max(size,56);
    const u32 *table=(const u32*)typeface+97*style;
    while(size>11&&!table[size])--size;
    return (const Glyph*)(typeface+table[size]);
}
int mono_cell(int size){return (size*3+2)/5;}
static inline int index_of(unsigned char ch){return ch>=32&&ch<127?ch-32:'?'-32;}
int measure(const char *s,int size,int style){
    if(!s||!*s)return 0;
    const Glyph *f=face(size,style);
    int w=0;
    for(;*s;s++)w+=f[index_of(*s)].advance;
    return w;
}
void text(int x,int y,const char *s,int size,int style,u32 c){
    if(!s||!*s)return;
    const Glyph *f=face(size,style);
    x+=ox-2;y+=oy-2;
    int j0=max(0,clip.t-y);
    if(y>=clip.b||y+size+5<clip.t)return;
    for(;*s&&x<clip.r;s++){
        const Glyph *g=&f[index_of(*s)];
        if(*s!=' '&&x+g->w>clip.l){
            int left=max(0,clip.l-x),right=min(g->w,clip.r-x);
            int bottom=min(g->h,clip.b-y);
            const u8 *mask=typeface+g->start;
            for(int j=j0;j<bottom;j++){
                const u8 *p=mask+g->w*j+left;
                u32 *dest=at(x+left,y+j);
                for(int i=left;i<right;i++,p++,dest++){
                    int a=*p;
                    if(a)*dest=a==255?c:interp(*dest,c,a+(a>>7));
                }
            }
        }
        x+=g->advance;
    }
}
void text_center(int x,int y,const char *s,int size,int style,u32 c){
    text(x-measure(s,size,style)/2,y,s,size,style,c);
}
void text_right(int x,int y,const char *s,int size,int style,u32 c){
    text(x-measure(s,size,style),y,s,size,style,c);
}

void gfx_init(u32 addr,int pitch,int width,int height){
    scanout=(u32*)addr;scan_stride=pitch/4;
    sw=width;sh=height;
    clips[0]=(Bounds){0,0,sw,sh};level=0;ox=oy=0;
    fonts_init();
}
void present(int x,int y,int w,int h){
    int a=max(x,0),b=min(x+w,sw),l=max(y,0),r=min(y+h,sh);
    if(a>=b||l>=r)return;
    if(b-a==sw&&scan_stride==sw)memcpy(scanout+l*sw,at(0,l),sw*(r-l)*4);
    else for(int j=l;j<r;j++)memcpy(scanout+j*scan_stride+a,at(a,j),(b-a)*4);
}
/* Cross-fade two complete, already composited scenes. The timer, not a
   fixed frame count, bounds the transition on slower emulators. */
void fade_begin(void){memcpy(old_view,frame,sw*sh*4);}
void fade_end(u32 duration){
    u32 start=millis(),last=start-16;
    for(;;){
        u32 now=millis(),elapsed=now-start;
        if(elapsed>=duration)break;
        if(now-last<15){__asm__ volatile("hlt");continue;}
        last=now;
        int p=(int)(elapsed*256/duration);
        int weight=(p*p*(768-2*p))>>16;
        if(weight<5||weight>251)continue;
        for(int y=0;y<sh;y++){
            int i=y*sw;
            u32 *to=scanout+y*scan_stride;
            for(int x=0;x<sw;x++)to[x]=interp(old_view[i+x],frame[i+x],weight);
        }
    }
    present(0,0,sw,sh);
}
void cursor_update(int x,int y){
    static int prevx=-50,prevy;
    static u32 underneath[32*32];
    x-=2;y-=2;
    if(x!=prevx||y!=prevy)present(prevx,prevy,30,30);
    prevx=x;prevy=y;
    origin(0,0);
    save_rect(x,y,30,30,underneath);
    image(x,y,28,28,art_cursor,56,56,true);
    present(x,y,30,30);
    blit(x,y,30,30,underneath,30);
}
