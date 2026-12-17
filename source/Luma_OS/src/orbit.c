#include "ui.h"

/* Orbit. All four surfaces share the same camera, lights and rasterizer. */
enum { MAX_W=1280, MAX_H=800, BAR=56, VERTICES=1024, FACES=VERTICES*2 };
enum { KNOT, LINKS, BLOOM, RIBBON, NMODELS };
static const char *const models[]={"Trefoil","Links","Bloom","Ribbon"};

typedef struct { float x,y,z; } Vec;
typedef struct { int x,y,z; Vec p; } Vertex;
static Vec mesh[VERTICES];
static Vertex screen[VERTICES];
static int rows, cols, model, built=-1;
static float pitch, yaw, spin, vx, vy;
static bool playing=true, dragging, wire;
static int lastx, lasty, zoom=100;
static u32 clock_at, moved_at;

static Vec add(Vec a,Vec b) {return (Vec){a.x+b.x,a.y+b.y,a.z+b.z};}
static Vec sub(Vec a,Vec b) {return (Vec){a.x-b.x,a.y-b.y,a.z-b.z};}
static Vec mul(Vec a,float k) {return (Vec){a.x*k,a.y*k,a.z*k};}
static Vec cross(Vec a,Vec b) {
    return (Vec){a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}
static Vec unit(Vec p) {
    float d=p.x*p.x+p.y*p.y+p.z*p.z;
    return d>1e-12f?mul(p,1.f/fsqrt(d)):(Vec){0,0,1};
}
static float limit(float x,float lo,float hi) {return x<lo?lo:x>hi?hi:x;}
static float sat(float x) {return limit(x,0,1);}

static Vec trefoil(float t) {
    return (Vec){fsin(t)+2*fsin(2*t),fcos(t)-2*fcos(2*t),-fsin(3*t)};
}

/* Columns follow a cross section. The last column on the ribbon is open,
   and its ends join with opposite winding after a single half twist. */
static void build(void) {
    rows=model==KNOT?78:model==LINKS?72:model==BLOOM?36:58;
    cols=model==KNOT?12:model==LINKS?12:model==BLOOM?20:8;
    for(int i=0;i<rows;i++) {
        float u=(2*PI*i)/rows;
        float c=fcos(u),s=fsin(u);
        Vec p={0,0,0},n=p,b=p;
        float radius=0;
        if(model==KNOT) {
            Vec tangent=unit(sub(trefoil(u+.001f),trefoil(u-.001f)));
            n=unit(cross(tangent,(Vec){0,0,1}));
            b=cross(tangent,n);
            p=mul(trefoil(u),.28f);
            radius=.179f;
        } else if(model==LINKS) {
            bool second=i>=rows/2;
            float a=fcos(2*u),d=fsin(2*u);
            n=(Vec){a,.7071f*d,(second?.7071f:-.7071f)*d};
            b=(Vec){0,second?-.7071f:.7071f,.7071f};
            p=add(mul(n,.535f),(Vec){second?.375f:-.375f,0,0});
            radius=.138f;
            /* Radial crossed with the positive ring normal points
               backwards along the path, so invert the section axis. */
            b=mul(b,-1);
        }
        for(int j=0;j<cols;j++) {
            Vec v;
            if(model==BLOOM) {
                float t=PI*j/(cols-1),h=fcos(t),r=fsin(t);
                float petal=.77f+.25f*r*r*fcos(6*u+2.8f*h);
                v=(Vec){c*r*petal,s*r*petal,h*(.68f+.11f*r*r*fcos(6*u+2.8f*h))};
            } else if(model==RIBBON) {
                float t=.70f*j/(cols-1)-.35f;
                float r=.69f+t*fcos(.5f*u);
                v=(Vec){r*c,r*s,.27f*fsin(2*u)+t*fsin(.5f*u)};
            } else {
                float t=2*PI*j/cols;
                v=add(p,mul(add(mul(n,fcos(t)),mul(b,fsin(t))),radius));
            }
            mesh[i*cols+j]=v;
        }
    }
    built=model;
}

/* Backdrop is generated once at each size. A soft indigo pool of light
   fades out toward the corners, with a low, receding floor. */
static u32 sky[MAX_H][MAX_W];
static int skyw,skyh;
static u32 noise(u32 *state) {
    *state=*state*1664525u+1013904223u;
    return *state>>8;
}
static void sparkle(int x,int y,u32 color,int a) {
    if(inside(x,y,0,0,skyw,skyh))
        sky[y][x]=mix(sky[y][x],color,clamp(a,0,255));
}
static void background(int w,int h) {
    if(skyw==w&&skyh==h) return;
    skyw=w; skyh=h;
    u32 ramp[256];
    int xx[MAX_W];
    int size=max(32,min(h,w));
    for(int i=0;i<256;i++)
        ramp[i]=mix(0x080E21,0x323273,i*i/255);
    for(int x=0;x<w;x++) {
        int d=(x-w/2)*600/size;
        xx[x]=d*d;
    }
    for(int y=0;y<h;y++) {
        int d=(y-h*53/100)*670/size;
        for(int x=0;x<w;x++) {
            int lum=255-((xx[x]+d*d)>>10);
            sky[y][x]=ramp[max(lum,0)];
        }
    }
    int horizon=h*67/100;
    /* Trace each grid ray with fractional coverage, including the
       shallow rays along the sides of a wide viewport. */
    for(int i=-12;i<=12;i++) {
        int endx=i*(h-horizon)*5/9;
        int steps=max(abs(endx),h-horizon);
        for(int j=1;j<=steps;j++) {
            int x=w*128+endx*256*j/steps;
            int y=horizon*256+(h-horizon)*256*j/steps;
            int alpha=j*54/steps;
            if(abs(endx)>h-horizon) {
                int a=alpha*(y&255)/256;
                sparkle(x>>8,y>>8,0x8B94ED,alpha-a);
                sparkle(x>>8,(y>>8)+1,0x8B94ED,a);
            } else {
                int a=alpha*(x&255)/256;
                sparkle(x>>8,y>>8,0x8B94ED,alpha-a);
                sparkle((x>>8)+1,y>>8,0x8B94ED,a);
            }
        }
    }
    for(int i=1;i<10;i++) {
        int y=horizon+h*2/(6+2*i);
        if(y>=h) continue;
        int alpha=(y-horizon)*160/h;
        for(int x=0;x<w;x++) sparkle(x,y,0x8B94ED,alpha);
    }
    u32 rng=0xa52fc80u;
    for(int i=0;i<w*h/1500;i++) {
        int x=noise(&rng)%w,y=noise(&rng)%max(1,h*4/5);
        u32 ink=(i%5==0)?0xFFCCBA:0xBED8FF;
        int a=35+noise(&rng)%130;
        if(i%16==0) {
            for(int d=-2;d<=2;d++) {
                sparkle(x+d,y,ink,90-36*abs(d));
                sparkle(x,y+d,ink,90-36*abs(d));
            }
            a=230;
        }
        sparkle(x,y,ink,a);
    }
}

/* Inverse camera distance is affine in screen space. Interpolate it in
   fixed point. Only one scanline of depth and color is needed. */
typedef struct {
    int left,right,bottom;
    int e[3],dx[3],dy[3],scale[3];
    u32 depth,dzdx,dzdy;
    u32 colors[5];
    int next;
} Face;
static Face faces[FACES];
static int starts[MAX_H],face_count;
static u32 depth[MAX_W],color[MAX_W];

static u32 spectrum(float t) {
    static const u32 colors[]={
        0xFFD28B,0xFF926D,0xFF5E73,0xF046AC,
        0xA558FD,0x6366FF,0x3DADFF,0x50F4EE,0xBCFFED
    };
    int u=iround(sat(t)*8*255);
    int i=min(u/255,7);
    return mix(colors[i],colors[i+1],u-i*255);
}

static void light(Face *f,Vec a,Vec b,Vec c) {
    Vec normal=unit(cross(sub(b,a),sub(c,a)));
    Vec p=mul(add(a,add(b,c)),1.f/3);
    Vec eye=unit((Vec){-p.x,-p.y,4.f-p.z});
    float view=normal.x*eye.x+normal.y*eye.y+normal.z*eye.z;
    if(view<0) {normal=mul(normal,-1);view=-view;}
    float key=sat(-.51f*normal.x-.64f*normal.y+.57f*normal.z);
    float fill=sat(.8f*normal.x+.39f*normal.y+.42f*normal.z);
    float rim=1-sat(view);
    rim*=rim;
    float shine=sat(-.32f*normal.x-.39f*normal.y+.864f*normal.z);
    shine*=shine; shine*=shine; shine*=shine; shine*=shine;
    u32 pigment=spectrum(.49f+.4f*p.x+.34f*p.y-.08f*p.z);
    float value=sat(.38f+.51f*key+.36f*fill+.29f*rim+.19f*p.z);
    u32 lit=mix(0x210F51,pigment,iround(value*255));
    lit=mix(lit,0xFFF3E3,iround(shine*134));
    lit=mix(lit,0xABF8FF,iround(rim*110));
    u32 surface=wire?mix(0x090F22,pigment,24):lit;
    u32 edge=wire?mix(pigment,WHITE,48):mix(lit,0x1B103F,120);
    for(int i=0;i<5;i++) f->colors[i]=mix(edge,surface,i*255/4);
}

static void face(int ia,int ib,int ic) {
    const Vertex *a=&screen[ia],*b=&screen[ib],*c=&screen[ic];
    int area=(b->x-a->x)*(c->y-a->y)-(b->y-a->y)*(c->x-a->x);
    if(area<0&&model==RIBBON) {
        const Vertex *tmp=b; b=c; c=tmp;
        area=-area;
    }
    if(area<4) return;
    int x=max(0,(min(a->x,min(b->x,c->x))+15)>>4);
    int y=max(0,(min(a->y,min(b->y,c->y))+15)>>4);
    int right=min(skyw-1,max(a->x,max(b->x,c->x))>>4);
    int bottom=min(skyh-1,max(a->y,max(b->y,c->y))>>4);
    if(right<x||bottom<y) return;

    Face *f=&faces[face_count];
    f->left=x; f->right=right; f->bottom=bottom;
    f->next=starts[y]; starts[y]=face_count++;
    const Vertex *v[4]={b,c,a,b};
    for(int i=0;i<3;i++) {
        int nx=v[i]->y-v[i+1]->y,ny=v[i+1]->x-v[i]->x;
        f->e[i]=nx*(16*x-v[i]->x)+ny*(16*y-v[i]->y);
        f->dx[i]=16*nx; f->dy[i]=16*ny;
        /* Convert this edge function to quarter-pixel distances for
           coverage, so even an oblique wire stays a constant width. */
        f->scale[i]=iround(16384.f/fsqrt((float)nx*nx+(float)ny*ny));
    }
    float zb=(float)(b->z-a->z)/area,zc=(float)(c->z-a->z)/area;
    float gx=zb*f->dx[1]+zc*f->dx[2],gy=zb*f->dy[1]+zc*f->dy[2];
    int dx=iround(limit(gx,-1e8f,1e8f)),dy=iround(limit(gy,-1e8f,1e8f));
    int z=a->z-iround(((float)dx*(a->x%16)+(float)dy*(a->y%16))*(1.f/16));
    f->dzdx=(u32)dx; f->dzdy=(u32)dy;
    f->depth=z+f->dzdx*(x-a->x/16)+f->dzdy*(y-a->y/16);
    light(f,a->p,b->p,c->p);
}

static void project(int w,int h) {
    if(built!=model) build();
    /* The automatic motion orbits the face-on view. Manual drags can
       still take the camera around the back or through a full turn. */
    float ax=pitch+(model==RIBBON?.44f:model==LINKS?.24f:.12f)+.26f*fsin(1.7f*spin);
    float ay=yaw+.30f*fcos(1.3f*spin+.85f);
    float az=spin+(model==LINKS?-.45f:.12f);
    if(model==BLOOM) ay+=spin;
    float cx=fcos(ax),sx=fsin(ax),cy=fcos(ay),sy=fsin(ay),cz=fcos(az),sz=fsin(az);
    float scale=min(w,h)*(model==RIBBON||model==LINKS?.0044f:.00466f)*zoom;
    for(int i=0;i<rows*cols;i++) {
        Vec v=mesh[i];
        float x=cz*v.x-sz*v.y,y=sz*v.x+cz*v.y;
        float z=cy*v.z-sy*x;
        Vec p={cy*x+sy*v.z,cx*y-sx*z,sx*y+cx*z};
        float inv=4.f/(4.f-p.z);
        screen[i]=(Vertex){
            w*8+iround(16*scale*p.x*inv),
            h*8+iround(16*scale*p.y*inv),
            iround(1048576.f*inv),p
        };
    }
    face_count=0;
    memset(starts,0xff,h*sizeof(int));
    for(int i=0;i<rows;i++) {
        int k=(i+1)%rows;
        if(model==LINKS) {
            if(i==rows/2-1) k=0;
            if(i==rows-1) k=rows/2;
        }
        bool flip=model==RIBBON&&k==0;
        for(int j=0;j<cols-(model==RIBBON||model==BLOOM);j++) {
            int t=(j+1)%cols;
            int a=i*cols+j,b=i*cols+t;
            int c=k*cols+(flip?cols-1-j:j),d=k*cols+(flip?cols-1-t:t);
            /* Alternate diagonals to avoid a single long seam. */
            if((i+j)&1) {
                face(a,b,d); face(a,d,c);
            } else {
                face(a,b,c); face(b,d,c);
            }
        }
    }
}

static void scan(Face *f) {
    int a=f->e[0],b=f->e[1],c=f->e[2];
    int da=f->dx[0],db=f->dx[1],dc=f->dx[2];
    u32 z=f->depth,dz=f->dzdx;
    int end=f->right;
    for(int x=f->left;x<=end;x++,a+=da,b+=db,c+=dc,z+=dz) {
        if((a|b|c)<0||z<=depth[x]) continue;
        depth[x]=z;
        int edge=min(a*f->scale[0],min(b*f->scale[1],c*f->scale[2]));
        int level=clamp((edge>>16)-(int)wire,0,4);
        color[x]=f->colors[level];
    }
    for(int i=0;i<3;i++) f->e[i]+=f->dy[i];
    f->depth+=f->dzdy;
}

static void scene(int w,int h) {
    background(w,h);
    project(w,h);
    int active=-1;
    for(int y=0;y<h;y++) {
        for(int i=starts[y];i>=0;) {
            int next=faces[i].next;
            faces[i].next=active;
            active=i; i=next;
        }
        if(active<0) {
            blit(0,y,w,1,sky[y],w);
            continue;
        }
        memcpy(color,sky[y],w*sizeof(u32));
        memset(depth,0,w*sizeof(u32));
        int *link=&active;
        while(*link>=0) {
            Face *f=&faces[*link];
            scan(f);
            if(y==f->bottom) *link=f->next;
            else link=&f->next;
        }
        blit(0,y,w,1,color,w);
    }
}

/* Toolbar geometry doubles as the input hit map. */
enum { PLAY,PREV,NEXT,WIRE,MINUS,PLUS,RESET,TOOLS };
typedef struct { int x,w; } Tool;
static void layout(Tool *t,int w) {
    int margin=clamp((w-468)/2,6,20),l=margin,r=w-margin;
    t[PLAY]=(Tool){l,32};
    t[PREV]=(Tool){l+44,32};
    t[NEXT]=(Tool){l+160,32};
    t[WIRE]=(Tool){r-252,84};
    t[MINUS]=(Tool){r-160,32};
    t[PLUS]=(Tool){r-72,32};
    t[RESET]=(Tool){r-32,32};
}
static void symbol(int tool,int x,int y,u32 ink) {
    int dir=tool==PREV?-1:1;
    switch(tool) {
    case PLAY:
        if(playing) {
            roundrect(x-5,y-7,3,14,1,ink);
            roundrect(x+2,y-7,3,14,1,ink);
        } else triangle(x-4,y-7,x-4,y+7,x+7,y,ink);
        break;
    case PREV: case NEXT:
        line(x-2*dir,y-5,x+3*dir,y,2,ink);
        line(x+3*dir,y,x-2*dir,y+5,2,ink);
        break;
    case WIRE:
        x-=19;
        line(x-8,y+6,x,y-7,2,ink);
        line(x,y-7,x+8,y+6,2,ink);
        line(x-8,y+6,x+8,y+6,2,ink);
        line(x,y-7,x,y+6,1,ink);
        line(x-4,y,x+4,y,1,ink);
        text(x+15,y-7,"Wire",14,BOLD,ink);
        break;
    case MINUS: case PLUS:
        rect(x-6,y-1,12,2,ink);
        if(tool==PLUS) rect(x-1,y-6,2,12,ink);
        break;
    case RESET: {
        const i8 path[][2]={{-7,-2},{-5,-5},{-2,-7},{2,-7},{5,-5},{7,-2},
            {7,2},{5,5},{2,7},{-2,7},{-5,5},{-6,4}};
        for(int i=1;i<ARRAY_LEN(path);i++)
            line(x+path[i-1][0],y+path[i-1][1],x+path[i][0],y+path[i][1],2,ink);
        line(x-7,y-7,x-7,y-1,2,ink);
        line(x-7,y-1,x-2,y-1,2,ink);
        break;
    }
    }
}
static void toolbar(int w,int h) {
    Tool t[TOOLS];
    layout(t,w);
    int y=h-BAR/2;
    rect(0,h-BAR,w,BAR,NAVY);
    rect(0,h-BAR,w,1,0x293959);
    roundrect(t[PREV].x,y-16,148,32,8,PANEL);
    roundrect(t[MINUS].x,y-16,120,32,8,PANEL);
    text_center(t[PREV].x+74,y-7,models[model],14,BOLD,0xF1F6FF);
    char amount[8];
    strfmt(amount,sizeof amount,"%d%%",zoom);
    text_center(t[MINUS].x+60,y-7,amount,14,BOLD,0xF1F6FF);
    int gap=t[WIRE].x-t[NEXT].x-32;
    if(gap>=160)
        text_center(t[WIRE].x-gap/2,y-7,"Drag to rotate",14,REG,MUTED);
    for(int i=0;i<TOOLS;i++) {
        bool off=(i==MINUS&&zoom==50)||(i==PLUS&&zoom==200);
        bool hot=!off&&hover(t[i].x,y-16,t[i].w,32);
        bool on=i==PLAY||(i==WIRE&&wire);
        u32 fill=on?(hot?0xABE7FF:SKY):(hot?0x2C4164:PANEL);
        roundrect(t[i].x,y-16,t[i].w,32,8,fill);
        symbol(i,t[i].x+t[i].w/2,y,on?NAVY:off?0x536887:0xD6E4FA);
    }
}
void orbit_draw(int w,int h) {
    int width=min(w,MAX_W),height=min(h-BAR,MAX_H);
    if(w>width||h-BAR>height) rect(0,0,w,h,NAVY);
    if(width>0&&height>0) scene(width,height);
    toolbar(w,h);
}

static void home(void) {
    yaw=pitch=spin=vx=vy=0;
    zoom=100;
    dragging=false;
}
static void tool_action(int tool) {
    switch(tool) {
    case PLAY: playing=!playing; vx=vy=0; break;
    case NEXT: model=(model+1)%NMODELS; home(); break;
    case PREV: model=(model+NMODELS-1)%NMODELS; home(); break;
    case WIRE: wire=!wire; break;
    case PLUS: zoom=min(zoom+10,200); break;
    case MINUS: zoom=max(zoom-10,50); break;
    case RESET: home(); break;
    }
}
void orbit_event(const Input *e,int w,int h) {
    if(e->type==APP_BLUR||e->type==APP_RESIZE||e->type==APP_OPEN) {
        dragging=false;
        vx=vy=0;
        clock_at=millis();
    } else if(e->type==APP_DOWN&&e->button==1) {
        if(e->y<h-BAR) {
            dragging=true;
            lastx=e->x; lasty=e->y;
            moved_at=millis();
            vx=vy=0;
            return;
        }
        Tool t[TOOLS];
        layout(t,w);
        for(int i=0;i<TOOLS;i++)
            if(inside(e->x,e->y,t[i].x,h-BAR/2-16,t[i].w,32))
                tool_action(i);
    } else if(e->type==APP_MOVE&&dragging) {
        int dx=e->x-lastx,dy=e->y-lasty;
        if(!dx&&!dy) return;
        float amount=4.4f/min(w,max(1,h-BAR));
        yaw+=dx*amount; pitch-=dy*amount;
        u32 now=millis();
        float speed=1000*amount/clamp((int)(now-moved_at),9,150);
        vx=.55f*vx+.45f*limit(speed*dx,-5,5);
        vy=.55f*vy+.45f*limit(speed*dy,-5,5);
        lastx=e->x; lasty=e->y; moved_at=now;
    } else if(e->type==APP_UP&&e->button==1) {
        dragging=false;
        if(!playing||millis()-moved_at>85) vx=vy=0;
    } else if(e->type==APP_SCROLL) {
        zoom=clamp(zoom+e->wheel*10,50,200);
    } else if(e->type==EV_KEY) {
        switch(e->key) {
        case KEY_SPACE: tool_action(PLAY); return;
        case KEY_TAB: tool_action((e->mods&MOD_SHIFT)?PREV:NEXT); return;
        case KEY_HOME: home(); return;
        case KEY_LEFT: yaw-=.15f; return;
        case KEY_RIGHT: yaw+=.15f; return;
        case KEY_UP: pitch+=.15f; return;
        case KEY_DOWN: pitch-=.15f; return;
        }
        switch(e->ch) {
        case '1': case '2': case '3': case '4':
            model=e->ch-'1'; home(); break;
        case 'w': case 'W': tool_action(WIRE); break;
        case 'r': case 'R': home(); break;
        case '+': case '=': tool_action(PLUS); break;
        case '-': case '_': tool_action(MINUS); break;
        }
    }
}

void orbit_tick(u32 now,bool active) {
    u32 elapsed=now-clock_at;
    if(elapsed<(active?28u:55u)) return;
    clock_at=now;
    if(dragging||!playing) return;
    float dt=(elapsed>100u?100u:elapsed)*.001f;
    spin+=.36f*dt;
    /* All three motion frequencies align after ten revolutions. */
    if(spin>20*PI) spin-=20*PI;
    yaw+=vx*dt; pitch-=vy*dt;
    float decay=1.f/(1.f+5.5f*dt);
    vx*=decay; vy*=decay;
    if(vx*vx+vy*vy<.0001f) vx=vy=0;
    redraw();
}
