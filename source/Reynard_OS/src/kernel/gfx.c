// Reynard OS - software rasteriser: clipped fills, anti-aliased shapes, blits.
#include "kernel.h"
u32 shade(u32 c,int p){ return p<0?mix(c,0xFF000000u,(u32)(-p*255/100)):mix(c,0xFFFFFFFFu,(u32)(p*255/100)); }
bool surf_new(Surf*s,int w,int h){ w=MAX(w,1);h=MAX(h,1); s->px=kmalloc((size_t)w*(size_t)h*4); if(!s->px){*s=(Surf){0};return false;} s->w=s->stride=w;s->h=h;g_noclip(s);return true; }
void surf_free(Surf*s){kfree(s->px);s->px=NULL;s->w=s->h=0;}
Surf surf_sub(Surf*s,int x,int y,int w,int h){Surf r={s->px+y*s->stride+x,w,h,s->stride,0,0,w,h};return r;}
void g_clip(Surf*s,int x,int y,int w,int h){s->cx0=CLAMP(x,0,s->w);s->cy0=CLAMP(y,0,s->h);s->cx1=CLAMP(x+w,s->cx0,s->w);s->cy1=CLAMP(y+h,s->cy0,s->h);}
void g_noclip(Surf*s){s->cx0=s->cy0=0;s->cx1=s->w;s->cy1=s->h;}
bool rect_hit(Rect r,int x,int y){return x>=r.x&&y>=r.y&&x<r.x+r.w&&y<r.y+r.h;}
Rect rect_and(Rect a,Rect b){int x0=MAX(a.x,b.x),y0=MAX(a.y,b.y),x1=MIN(a.x+a.w,b.x+b.w),y1=MIN(a.y+a.h,b.y+b.h);return (Rect){x0,y0,MAX(x1-x0,0),MAX(y1-y0,0)};}
Rect rect_or(Rect a,Rect b){if(a.w<=0||a.h<=0)return b;if(b.w<=0||b.h<=0)return a;int x0=MIN(a.x,b.x),y0=MIN(a.y,b.y),x1=MAX(a.x+a.w,b.x+b.w),y1=MAX(a.y+a.h,b.y+b.h);return (Rect){x0,y0,x1-x0,y1-y0};}

static void span(Surf*s,int x0,int x1,int y,u32 c){ // clipped horizontal run honouring colour alpha
  if(y<s->cy0||y>=s->cy1)return; x0=MAX(x0,s->cx0);x1=MIN(x1,s->cx1); if(x1<=x0)return;
  u32*p=s->px+y*s->stride+x0; u32 a=c>>24; int n=x1-x0;
  if(a==255)fill32(p,c,n);
  else if(a){ a+=a>>7;u32 ia=256-a,rb=(c&0xFF00FF)*a,gg=(c&0xFF00)*a; for(int i=0;i<n;i++){u32 d=p[i];p[i]=0xFF000000u|(((d&0xFF00FF)*ia+rb)>>8&0xFF00FF)|(((d&0xFF00)*ia+gg)>>8&0xFF00);} }
}
static inline void cov(Surf*s,int x,int y,u32 c,float a){
  if(a<=0||x<s->cx0||x>=s->cx1||y<s->cy0||y>=s->cy1)return; if(a>1)a=1; u32*p=s->px+y*s->stride+x; *p=mix(*p,c,(u32)(a*(float)(c>>24)+.5f));
}
void g_px(Surf*s,int x,int y,u32 c,int a){cov(s,x,y,c,(float)a/255);}
void g_clear(Surf*s,u32 c){g_fill(s,0,0,s->w,s->h,c);}
void g_fill(Surf*s,int x,int y,int w,int h,u32 c){for(int j=MAX(y,s->cy0);j<MIN(y+h,s->cy1);j++)span(s,x,x+w,j,c);}
void g_vgrad(Surf*s,int x,int y,int w,int h,u32 a,u32 b){for(int j=MAX(y,s->cy0);j<MIN(y+h,s->cy1);j++)span(s,x,x+w,j,mix(a,b,(u32)((j-y)*255/MAX(h-1,1))));}
void g_frame(Surf*s,int x,int y,int w,int h,u32 c){g_fill(s,x,y,w,1,c);g_fill(s,x,y+h-1,w,1,c);g_fill(s,x,y+1,1,h-2,c);g_fill(s,x+w-1,y+1,1,h-2,c);}
void g_rrect_grad(Surf*s,int x,int y,int w,int h,int r,u32 c0,u32 c1){
  r=MIN(r,MIN(w,h)/2); if(x>=s->cx1||x+w<=s->cx0)return;
  for(int j=MAX(y,s->cy0);j<MIN(y+h,s->cy1);j++){
    u32 c=c0==c1?c0:(mix(c0,c1,(u32)((j-y)*255/MAX(h-1,1)))&0xFFFFFF)|(c0&0xFF000000u); int k=j-y; if(k>=h-r)k=h-1-k;
    if(k>=r){span(s,x,x+w,j,c);continue;}
    float dy=(float)r-(float)k-.5f; float ex=(float)r-fsqrt(MAX((float)r*(float)r-dy*dy,0)); int in=(int)ex+2; if(in>r)in=r;
    for(int i=0;i<in;i++){float dx=(float)r-(float)i-.5f,a=(float)r-fsqrt(dx*dx+dy*dy)+.5f;cov(s,x+i,j,c,a);cov(s,x+w-1-i,j,c,a);}
    span(s,x+in,x+w-in,j,c);
  }
}
void g_rrect(Surf*s,int x,int y,int w,int h,int r,u32 c){g_rrect_grad(s,x,y,w,h,r,c,c);}
void g_rframe(Surf*s,int x,int y,int w,int h,int r,u32 c){
  r=MIN(r,MIN(w,h)/2); g_fill(s,x+r,y,w-2*r,1,c);g_fill(s,x+r,y+h-1,w-2*r,1,c);g_fill(s,x,y+r,1,h-2*r,c);g_fill(s,x+w-1,y+r,1,h-2*r,c);
  for(int j=0;j<r;j++)for(int i=0;i<r;i++){float dx=(float)r-(float)i-.5f,dy=(float)r-(float)j-.5f,d=fsqrt(dx*dx+dy*dy)-((float)r-.5f),a=1-fabs_(d);
    if(a>0){cov(s,x+i,y+j,c,a);cov(s,x+w-1-i,y+j,c,a);cov(s,x+i,y+h-1-j,c,a);cov(s,x+w-1-i,y+h-1-j,c,a);}}
}
void g_ellipse(Surf*s,float cx,float cy,float rx,float ry,u32 c){
  if(rx<=0||ry<=0)return; int y0=MAX((int)k_floor(cy-ry-1),s->cy0),y1=MIN((int)(cy+ry+2),s->cy1); float m=MIN(rx,ry);
  for(int y=y0;y<y1;y++){ float dy=((float)y+.5f-cy)/ry,q=1-dy*dy; float hw=q>0?rx*fsqrt(q):0; int in0=(int)k_floor(cx-hw+2),in1=(int)k_floor(cx+hw-2);
    float qo=((m+1)/m)*((m+1)/m)-dy*dy; if(qo<=0)continue; float ho=rx*fsqrt(qo)+1; int x0=(int)k_floor(cx-ho),x1=(int)(cx+ho+1); if(q<=0.02f||in1<=in0)in0=in1=x1;
    for(int x=x0;x<in0;x++){float dx=((float)x+.5f-cx)/rx;cov(s,x,y,c,(1-fsqrt(dx*dx+dy*dy))*m+.5f);}
    if(in1>in0){span(s,in0,in1,y,c);for(int x=in1;x<=x1;x++){float dx=((float)x+.5f-cx)/rx;cov(s,x,y,c,(1-fsqrt(dx*dx+dy*dy))*m+.5f);}}
  }
}
void g_circle(Surf*s,float cx,float cy,float r,u32 c){g_ellipse(s,cx,cy,r,r,c);}
void g_ring(Surf*s,float cx,float cy,float r,float t,u32 c){
  float o=r+t/2+1,in=r-t/2-1; int y0=MAX((int)k_floor(cy-o),s->cy0),y1=MIN((int)(cy+o+1),s->cy1);
  for(int y=y0;y<y1;y++){float dy=(float)y+.5f-cy,q=o*o-dy*dy;if(q<=0)continue;float ho=fsqrt(q),qi=in*in-dy*dy,hi=in>0&&qi>0?fsqrt(qi):0;
    for(int x=(int)k_floor(cx-ho);x<=(int)(cx+ho);x++){float dx=(float)x+.5f-cx;if(hi>1&&dx>-hi+1&&dx<hi-1){x=(int)(cx+hi-1);continue;}cov(s,x,y,c,t/2-fabs_(fsqrt(dx*dx+dy*dy)-r)+.5f);}}
}
void g_line(Surf*s,float x0,float y0,float x1,float y1,float w,u32 c){ // round-capped stroke
  float hw=w/2,dx=x1-x0,dy=y1-y0,l2=dx*dx+dy*dy,e=hw+1; int ya=MAX((int)k_floor(MIN(y0,y1)-e),s->cy0),yb=MIN((int)(MAX(y0,y1)+e+1),s->cy1);
  for(int y=ya;y<yb;y++){ float py=(float)y+.5f,lo=MIN(x0,x1),hi=MAX(x0,x1);
    if(fabs_(dy)>.01f){ float a=x0+dx*CLAMP((py-e-y0)/dy,0.f,1.f),b=x0+dx*CLAMP((py+e-y0)/dy,0.f,1.f); lo=MIN(a,b);hi=MAX(a,b); }
    int xa=MAX((int)k_floor(lo-e),s->cx0),xb=MIN((int)(hi+e+1),s->cx1);
    for(int x=xa;x<xb;x++){float px=(float)x+.5f-x0,qy=py-y0,t=l2>0?(px*dx+qy*dy)/l2:0;t=CLAMP(t,0.f,1.f);float ex=px-t*dx,ey=qy-t*dy,d=hw+.5f-fsqrt(ex*ex+ey*ey);if(d>0)cov(s,x,y,c,d);}
  }
}
void g_thin(Surf*s,int x0,int y0,int x1,int y1,u32 c){ // integer anti-aliased hairline
  int dx=iabs(x1-x0),dy=iabs(y1-y0); u32 a=c>>24; if(MAX(dx,dy)>8000)return;
  #define P(X,Y,A) do{int _x=(X),_y=(Y);if(_x>=s->cx0&&_x<s->cx1&&_y>=s->cy0&&_y<s->cy1){u32*_p=s->px+_y*s->stride+_x;*_p=mix(*_p,c,(A)*a/255);}}while(0)
  if(dx>=dy){ if(x0>x1){int t=x0;x0=x1;x1=t;t=y0;y0=y1;y1=t;} int g=dx?((y1-y0)<<16)/dx:0,y=y0<<16; for(int x=x0;x<=x1;x++,y+=g){u32 f=(u32)(y>>8)&255;P(x,y>>16,255-f);P(x,(y>>16)+1,f);} }
  else{ if(y0>y1){int t=x0;x0=x1;x1=t;t=y0;y0=y1;y1=t;} int g=((x1-x0)<<16)/dy,x=x0<<16; for(int y=y0;y<=y1;y++,x+=g){u32 f=(u32)(x>>8)&255;P(x>>16,y,255-f);P((x>>16)+1,y,f);} }
}
void g_poly(Surf*s,const float*p,int n,u32 c){ // even-odd, 4 vertical samples, exact horizontal coverage
  float ymin=1e9f,ymax=-1e9f,xmin=1e9f,xmax=-1e9f; for(int i=0;i<n;i++){ymin=MIN(ymin,p[i*2+1]);ymax=MAX(ymax,p[i*2+1]);xmin=MIN(xmin,p[i*2]);xmax=MAX(xmax,p[i*2]);}
  int y0=MAX((int)k_floor(ymin),s->cy0),y1=MIN((int)(ymax+1),s->cy1),bx0=MAX((int)k_floor(xmin),s->cx0),bx1=MIN((int)(xmax+2),s->cx1); if(bx1<=bx0)return;
  static float acc[2052]; // difference buffer (UI thread and boot only)
  if(bx1-bx0>2048)bx1=bx0+2048; float alpha=(float)(c>>24)/4; float X0=(float)bx0,W=(float)(bx1-bx0);
  for(int y=y0;y<y1;y++){ bool any=false; int lo=bx1-bx0,hi=0;
    for(int q=0;q<4;q++){ float sy=(float)y+((float)q+.5f)/4,xs[32];int k=0;
      for(int i=0,j=n-1;i<n;j=i++){float ya=p[j*2+1],yb=p[i*2+1];if((ya<=sy)!=(yb<=sy)&&k<32){float x=p[j*2]+(p[i*2]-p[j*2])*(sy-ya)/(yb-ya);int m=k++;while(m&&xs[m-1]>x){xs[m]=xs[m-1];m--;}xs[m]=x;}}
      for(int i=0;i+1<k;i+=2){ float a=CLAMP(xs[i]-X0,0.f,W),b=CLAMP(xs[i+1]-X0,0.f,W); if(b<=a)continue;
        if(!any){any=true;memset(acc,0,(size_t)(bx1-bx0+2)*4);}
        int ia=(int)a,ib=(int)b; float fa=a-(float)ia,fb=b-(float)ib; acc[ia]+=1-fa;acc[ia+1]+=fa;acc[ib]-=1-fb;acc[ib+1]-=fb; lo=MIN(lo,ia);hi=MAX(hi,ib+1); } }
    if(!any)continue; float r=0;u32*row=s->px+y*s->stride+bx0; hi=MIN(hi,bx1-bx0-1);
    for(int x=lo;x<=hi;x++){ r+=acc[x]; if(r>.01f){ if(r>3.99f&&alpha>63.7f){int e=x+1;while(e<=hi&&acc[e]==0)e++;fill32(row+x,c,e-x);x=e-1;} else row[x]=mix(row[x],c,(u32)(r*alpha)); } }
  }
}
void g_polyt(Surf*s,const s8*q,int n,float ox,float oy,float sx,float sy,u32 c){float p[96];n=MIN(n,48);for(int i=0;i<n;i++){p[i*2]=ox+(float)q[i*2]*sx;p[i*2+1]=oy+(float)q[i*2+1]*sy;}g_poly(s,p,n,c);}

void g_blit(Surf*d,int x,int y,const Surf*s){
  int x0=MAX(x,d->cx0),x1=MIN(x+s->w,d->cx1); if(x1<=x0)return;
  for(int j=MAX(y,d->cy0);j<MIN(y+s->h,d->cy1);j++)copy32(d->px+j*d->stride+x0,s->px+(j-y)*s->stride+x0-x,x1-x0);
}
void g_blita(Surf*d,int x,int y,const Surf*s,int al){ // per-pixel alpha times constant
  int x0=MAX(x,d->cx0),x1=MIN(x+s->w,d->cx1);
  for(int j=MAX(y,d->cy0);j<MIN(y+s->h,d->cy1);j++){u32*a=d->px+j*d->stride;const u32*b=s->px+(j-y)*s->stride-x;for(int i=x0;i<x1;i++){u32 c=b[i],k=c>>24;if(!k)continue;if(al<255)k=k*(u32)al/255;a[i]=k==255?c:mix(a[i],c,k);}}
}
void g_blits(Surf*d,Rect r,const Surf*s,int al){ // scaled, constant alpha
  if(r.w<=0||r.h<=0)return; int x0=MAX(r.x,d->cx0),x1=MIN(r.x+r.w,d->cx1); u32 sx=((u32)s->w<<16)/(u32)r.w;
  for(int j=MAX(r.y,d->cy0);j<MIN(r.y+r.h,d->cy1);j++){const u32*b=s->px+(s64)(j-r.y)*s->h/r.h*s->stride;u32*a=d->px+j*d->stride;u32 u=(u32)(x0-r.x)*sx+sx/2;
    if(al>=255)for(int i=x0;i<x1;i++,u+=sx)a[i]=b[u>>16]; else for(int i=x0;i<x1;i++,u+=sx)a[i]=mix(a[i],b[u>>16],(u32)al);}
}
// Gaussian box shadow: separable, so each pixel is a product of two table reads.
void g_shadow(Surf*s,Rect b,int oy,int al){
  enum{R=22}; static u8 t[2*R+1]; if(!t[2*R])for(int i=0;i<=2*R;i++){double x=(i-R)/(double)R*2.6;double g=1/(1+k_exp(-1.9*x));t[i]=(u8)(g*255);}
  int y0=b.y+oy,y1=y0+b.h; static u8 hx[4096]; int xa=MAX(b.x-R,s->cx0),xb=MIN(b.x+b.w+R,s->cx1); if(xb<=xa||xb-xa>4096)return;
  for(int x=xa;x<xb;x++)hx[x-xa]=t[CLAMP(MIN(x-b.x,b.x+b.w-1-x)+R,0,2*R)];
  for(int y=MAX(y0-R,s->cy0);y<MIN(y1+R,s->cy1);y++){ u32 v=t[CLAMP(MIN(y-y0,y1-1-y)+R,0,2*R)]*(u32)al/255; bool inside=y>=b.y+12&&y<b.y+b.h-12&&b.x+b.w>xa; /* never jump backwards when only the right-hand shadow is clipped in */ u32*p=s->px+y*s->stride;
    for(int x=xa;x<xb;x++){ if(inside&&x==MAX(b.x,xa)){x=b.x+b.w-1;continue;} u32 a=hx[x-xa]*v/255; u32 ia=256-a,c=p[x]; p[x]=0xFF000000u|(((c&0xFF00FF)*ia>>8)&0xFF00FF)|(((c&0xFF00)*ia>>8)&0xFF00); } }
}
// Recover per-pixel alpha from the same drawing on black and on white.
void surf_alpha_from(Surf*o,const Surf*k,const Surf*w){
  for(int i=0;i<o->w*o->h;i++){ int a=255-((int)(w->px[i]>>8&255)-(int)(k->px[i]>>8&255)); a=CLAMP(a,0,255); u32 c=k->px[i]; if(a<8){o->px[i]=0;continue;} u32 r=MIN((c>>16&255)*255/(u32)a,255),g=MIN((c>>8&255)*255/(u32)a,255),b=MIN((c&255)*255/(u32)a,255); o->px[i]=(u32)a<<24|r<<16|g<<8|b; }
}
