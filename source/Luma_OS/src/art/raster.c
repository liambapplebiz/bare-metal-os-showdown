/* Supersampled scan converter used only by the build. The output of this
   module is raw color/coverage data, with no host code in the disk image. */
typedef unsigned int U;
typedef unsigned char B;
typedef struct { float x, y; } Pt;
typedef struct { float b, g, r, a; } Color;
#define API __declspec(dllexport)
int _fltused=0;
static int W,H,S,kind;
static float xx,xy,x0,y0;
static Color *pixels, ramp[4097];
static float cuts[32768];
static inline float smaller(float a,float b){return a<b?a:b;}
static inline float larger(float a,float b){return a>b?a:b;}
static inline int bounded(int a,int b){return a<0?0:a>b?b:a;}
static inline int nearest(float a){return (int)larger(0.f,a+.49999f);}
static inline Color unpack(U c){
    Color v={(float)(c&255),(float)((c>>8)&255),(float)((c>>16)&255),(c>>24)/255.f};
    return v;
}
static inline Color pre(Color v){
    return (Color){v.b*v.a,v.g*v.a,v.r*v.a,v.a};
}
static inline Color lerp(Color x,Color y,float t){
    return (Color){x.b+t*(y.b-x.b),x.g+t*(y.g-x.g),x.r+t*(y.r-x.r),x.a+t*(y.a-x.a)};
}
static inline void over(Color *v,Color c){
    float t=1.f-c.a;
    *v=(Color){c.b+v->b*t,c.g+v->g*t,c.r+v->r*t,c.a+v->a*t};
}
API void begin(int w,int h,int samples,Color *buffer){
    W=w*samples;H=h*samples;S=samples;pixels=buffer;
}
API void solid(U color){
    kind=0;
    ramp[0]=pre(unpack(color));
}
API void paint(int mode,float x,float y,float a,float b,int n,float *stops,U *colors){
    kind=mode;
    x0=x*S-.5f;y0=y*S-.5f;
    if(kind==1){
        a-=x;b-=y;
        float d=S*(a*a+b*b);
        xx=a/d;xy=b/d;
    }else{
        xx=1.f/(a*S);xy=1.f/(b*S);
    }
    int j=0;
    for(int i=0;i<=4096;i++){
        float t=i/4096.f;
        while(j<n-2 && t>stops[j+1])j++;
        float f=smaller(1.f,larger(0.f,(t-stops[j])/(stops[j+1]-stops[j])));
        ramp[i]=pre(lerp(unpack(colors[j]),unpack(colors[j+1]),f));
    }
}
static inline Color ink(int x,int y){
    if(!kind)return ramp[0];
    float dx=(x-x0)*xx,dy=(y-y0)*xy;
    float t=kind==1?dx+dy:__builtin_sqrtf(dx*dx+dy*dy);
    return ramp[bounded((int)(t*4096.f+.5f),4096)];
}
static inline void span(int y,float l,float r){
    int a=nearest(l),b=bounded(nearest(r),W);
    if(b<=a)return;
    Color *row=pixels+y*W;
    if(!kind && ramp[0].a>=1.f){
        Color c=ramp[0];
        for(int x=a;x<b;x++)row[x]=c;
    }else for(int x=a;x<b;x++)over(row+x,ink(x,y));
}
API void box(float x,float y,float w,float h){
    int stop=bounded(nearest((y+h)*S),H);
    for(int i=nearest(y*S);i<stop;i++)span(i,x*S,(x+w)*S);
}
API void oval(float x,float y,float a,float b){
    if(a<=0||b<=0)return;
    x*=S;y*=S;a*=S;b*=S;
    int stop=bounded(nearest(y+b),H);
    for(int i=nearest(y-b);i<stop;i++){
        float f=(i+.5f-y)/b;
        float d=a*__builtin_sqrtf(larger(0,1-f*f));
        span(i,x-d,x+d);
    }
}
API void polygon(int n,Pt *p){
    if(n<3||n>32768)return;
    float low=H,high=0;
    for(int i=0;i<n;i++){
        low=smaller(low,p[i].y*S);high=larger(high,p[i].y*S);
    }
    int stop=bounded(nearest(high),H);
    for(int y=nearest(low);y<stop;y++){
        float v=(y+.5f)/S;
        int m=0;
        Pt a=p[n-1];
        for(int i=0;i<n;i++){
            Pt b=p[i];
            if((a.y>v)!=(b.y>v)){
                float u=(a.x+(v-a.y)*(b.x-a.x)/(b.y-a.y))*S;
                int j=m;
                while(j>0&&cuts[j-1]>u){cuts[j]=cuts[j-1];j--;}
                cuts[j]=u;m++;
            }
            a=b;
        }
        for(int i=0;i+1<m;i+=2)span(y,cuts[i],cuts[i+1]);
    }
}
/* Round joins and caps. The diameter in the font tool is the stem width. */
API void stroke(int n,Pt *p,float diameter){
    float r=.5f*diameter*S,rr=r*r;
    for(int i=1;i<n;i++){
        float x=p[i-1].x*S,y=p[i-1].y*S,u=p[i].x*S,v=p[i].y*S;
        float dx=u-x,dy=v-y,inv=1.f/larger(.0000001f,dx*dx+dy*dy);
        int bottom=bounded(nearest(larger(y,v)+r),H),right=bounded(nearest(larger(x,u)+r),W);
        int left=nearest(smaller(x,u)-r);
        for(int j=nearest(smaller(y,v)-r);j<bottom;j++){
            float fy=j+.5f-y;
            for(int k=left;k<right;k++){
                float fx=k+.5f-x;
                float t=smaller(1,larger(0,(fx*dx+fy*dy)*inv));
                float a=fx-dx*t,b=fy-dy*t;
                if(a*a+b*b<=rr)over(pixels+j*W+k,ink(k,j));
            }
        }
    }
}
API void finish(B *out,float noise){
    U state=271828183u;
    float inv=1.f/(S*S);
    for(int y=0;y<H;y+=S)for(int x=0;x<W;x+=S){
        Color s={0};
        for(int j=0;j<S;j++){
            Color *p=pixels+(y+j)*W+x;
            for(int i=0;i<S;i++){
                s.r+=p[i].r;s.g+=p[i].g;s.b+=p[i].b;s.a+=p[i].a;
            }
        }
        float f=s.a>0?1.f/s.a:0;
        state^=state<<13;state^=state>>17;state^=state<<5;
        float delta=noise*(((state&65535)+(state>>16))/65535.f-1.f)+.5f;
        *out++=bounded((int)(s.b*f+delta),255);
        *out++=bounded((int)(s.g*f+delta),255);
        *out++=bounded((int)(s.r*f+delta),255);
        *out++=bounded((int)(255*s.a*inv+.5f),255);
    }
}
