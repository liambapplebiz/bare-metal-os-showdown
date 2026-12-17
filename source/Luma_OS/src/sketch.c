#include "ui.h"
#include "fs.h"

/* A PIX file is a versioned header followed by one palette index per pixel.
   The two dimensions are little-endian u16s. Version 1 fixes the palette. */
enum { W = 288, H = 168, N = W*H, HISTORY = 17 };
static const u8 magic[] = {'L','P','I','X',1,32,W & 255,W >> 8,H,0};
_Static_assert(N <= 65536, "Flood queue entries must fit in u16");
_Static_assert(sizeof(magic)+N <= FS_MAX, "Drawings must fit in one file");
static const u32 colors[] = {
    0xffffff, 0xe2f4ff, 0xb0d5fa, 0x7e9cde, 0x9a8af8, 0xd1a5ff, 0xff98ca, 0xffc4a5,
    0xffefaa, 0xffc553, 0xff9144, 0xff6566, 0xbcf16a, 0x49e5aa, 0x62f4ff, 0x42b4ff,
    0x060b1b, 0x111736, 0x1e2751, 0x353e76, 0x5855a7, 0x804cc5, 0xbd448b, 0xff478c,
    0x9c5f47, 0xb07728, 0xe35a28, 0xba304e, 0x4e963c, 0x138467, 0x1687ac, 0x315ede
};
enum {
    Snow, Frost, Ice, Steel, Lilac, Orchid, Blush, Peach,
    Cream, Honey, Mango, Coral, Lime, Mint, Aqua, Sky,
    Black, Space, Night, Slate, Purple, Violet, Plum, Rose,
    Cocoa, Ochre, Rust, Ruby, Moss, Pine, Teal, Ocean
};

static u8 pixels[N], original[N], history[HISTORY][N], starter[N];
static u16 queue[N];
static u8 encoded[sizeof(magic)+N];
static int current, past, future;
static bool dirty;
static int slot = -1;
static char name[FS_NAME+1];

enum { Pencil, Eraser, Fill, Line, Box, Picker, Tools };
static const char *const labels[] = {"Pencil","Eraser","Fill","Line","Box","Picker"};
static const int sizes[] = {1,2,4,8};
static int tool, ink = Honey, size;
static bool dragging;
static int start_x, start_y, last_x, last_y;

static void block(int x1,int y1,int x2,int y2,int color) {
    x1=max(x1,0); x2=min(x2,W-1);
    if(x1>x2)return;
    for(int y=max(0,y1);y<=min(H-1,y2);++y)
        memset(pixels+y*W+x1,color,x2-x1+1);
}
static void stroke(int x,int y,int endx,int endy,int width,int color) {
    int dx=abs(endx-x), dy=-abs(endy-y), sx=x<endx?1:-1, sy=y<endy?1:-1;
    int err=dx+dy, left=(width-1)/2, right=width/2;
    for(;;) {
        block(x-left,y-left,x+right,y+right,color);
        if(x==endx && y==endy)break;
        int twice=2*err;
        if(twice>=dy){err+=dy; x+=sx;}
        if(twice<=dx){err+=dx; y+=sy;}
    }
}
static void flood(int first,int replacement) {
    int target=pixels[first], tail=0;
    if(target==replacement)return;
    /* Mark on enqueue, so every cell occupies at most one slot. */
    pixels[first]=replacement;
    queue[tail++]=(u16)first;
    for(int head=0;head<tail;++head) {
        int p=queue[head];
        int neighbor[]={p%W?p-1:p, p%W<W-1?p+1:p, p-W, p+W};
        for(int k=0;k<4;++k) {
            int i=neighbor[k];
            if((u32)i<N && pixels[i]==target) {
                pixels[i]=replacement;
                queue[tail++]=(u16)i;
            }
        }
    }
}

/* Starwatch. The same pixel primitives used by the editor paint the sample. */
static void oval(int x,int y,int rx,int ry,int color) {
    int r=rx;
    for(int j=0;j<=ry;++j) {
        while(r>0 && r*r*ry*ry > rx*rx*(ry*ry-j*j))--r;
        block(x-r,y-j,x+r,y-j,color);
        block(x-r,y+j,x+r,y+j,color);
    }
}
static void bevel(int x,int y,int w,int h,int cut,int color) {
    for(int j=0;j<h;++j) {
        int inset=max(0,cut-min(j,h-1-j));
        block(x+inset,y+j,x+w-1-inset,y+j,color);
    }
}
static void star(int x,int y,int r,int color) {
    block(x-r+1,y,x+r-1,y,color);
    block(x,y-r,x,y+r,color);
    if(r>=3)block(x-1,y-1,x+1,y+1,color);
    block(x,y,x,y,Snow);
}
static void planet(void) {
    /* Tilted elliptical rings, with the rear arc occluded by the planet. */
    for(int front=0;front<=1;++front) {
        if(front) {
            for(int y=-24;y<=24;++y)for(int x=-24;x<=24;++x) {
                int rr=x*x+y*y;
                if(rr>594)continue;
                int v=y+(x*3)/8+(x*x)/136;
                int c=v<-17?Cream:v<-10?Peach:v<-8?Cream:v<-3?Peach:
                      v<4?Blush:v<6?Peach:v<12?Coral:v<17?Rose:Plum;
                if((x+9)*(x+9)+(y+7)*(y+7)>790)
                    c=v<4?Rose:v<11?Plum:Violet;
                pixels[(42+y)*W+228+x]=c;
            }
        }
        for(int y=-27;y<=27;++y)for(int x=-47;x<=47;++x) {
            int v=8*y+3*x;
            if((v>=0)!=front)continue;
            int q=4*x*x+v*v;
            if(q<4700 || q>8050 || (q>6690 && q<7340))continue;
            int c=front?(q>7340?Blush:q>5420?Cream:Honey):(q>7340?Lilac:Orchid);
            pixels[(42+y)*W+228+x]=c;
        }
    }
    oval(42,49,11,11,Teal);
    oval(40,47,9,9,Sky);
    oval(38,45,7,6,Aqua);
    oval(37,44,3,2,Sky);
    oval(43,50,2,2,Teal);
    block(45,44,46,45,Sky);
    block(36,40,40,40,Frost);
}
static void crater(int x,int y,int r) {
    oval(x,y+2,r+2,r/4+1,Lilac);
    oval(x,y,r+1,r/4+1,Slate);
    oval(x,y+1,r-2,r/4,Purple);
    block(x-r-1,y,x-r+1,y,Steel);
}
static void ground(void) {
    for(int x=0;x<W;++x) {
        int d=x-144;
        int rim=119+(d*d)/835;
        int ridge=100+abs(x%95-47)/2+abs(x%17-8)/2+abs(x%43-21)/3;
        block(x,ridge,x,rim,Slate);
        block(x,ridge,x,ridge+1,Lilac);
        block(x,110+abs((x+32)%72-36)/2,x,rim,Night);
        block(x,rim,x,H-1,Purple);
        block(x,rim,x,rim+1,Orchid);
        block(x,rim+2,x,rim+3,Lilac);
        if(rim+7<H)block(x,rim+7+(x/8)%3,x,H-1,Slate);
    }
    crater(44,147,18); crater(211,137,12); crater(268,158,23);
    crater(107,163,11); crater(77,133,6); crater(163,147,7);
    for(int i=0;i<48;++i) {
        int x=(i*73+i*i*7)%W, y=128+(i*19)%41;
        if(y<126+(x-144)*(x-144)/835)continue;
        block(x,y,x+i%4,y,i%3?Purple:Lilac);
    }
    oval(144,132,48,5,Night);
    oval(136,130,34,3,Space);
}
static void robot(void) {
    /* Scarf tails curl behind the backpack. */
    for(int x=46;x<=115;++x) {
        int wave=x<75?abs(x-64)/3-3:6-abs(x-91)/2;
        int y=86+wave;
        if(x>=60) {
            block(x,y+8,x,y+14,Space);
            block(x,y+9,x,y+12,Rust);
        }
        if(x<46+abs(y-86))continue;
        block(x,y,x,y+9,Space);
        block(x,y+1,x,y+7,Mango);
        block(x,y+1,x,y+3,Honey);
        if(x==56 || x==57 || x==61)block(x,y+1,x,y+7,Cream);
    }
    bevel(102,89,18,22,4,Black);
    bevel(104,91,14,17,3,Steel);
    /* Legs, cuffs and shoes. */
    for(int side=0;side<2;++side) {
        int x=side?142:116, toe=side?x:x-5;
        bevel(x,110,14,17,2,Black);
        block(x+3,114,x+10,121,Slate);
        block(x+3,116,x+10,117,Steel);
        bevel(toe,120,19,12,3,Black);
        bevel(toe+2,122,15,7,2,Steel);
        bevel(toe+2,122,13,5,2,Frost);
        block(toe+5,122,toe+11,123,Snow);
    }
    /* Articulated arms, right mitten raised in a wave. */
    stroke(114,97,100,109,12,Black);
    stroke(114,97,100,109,7,Steel);
    bevel(92,103,16,14,4,Black);
    bevel(94,105,12,10,3,Ice);
    bevel(94,105,9,7,2,Frost);
    block(99,113,102,114,Steel);
    stroke(154,99,171,92,12,Black);
    stroke(154,99,171,92,7,Steel);
    stroke(154,98,171,91,3,Frost);
    oval(171,91,7,7,Black);
    oval(171,91,4,4,Slate);
    stroke(172,88,177,78,10,Black);
    stroke(172,88,177,78,5,Steel);
    bevel(170,66,18,18,4,Black);
    bevel(166,71,11,10,3,Black);
    bevel(172,68,14,14,3,Ice);
    bevel(168,73,9,6,2,Frost);
    bevel(172,68,12,11,3,Frost);
    block(176,68,176,73,Steel);
    block(181,68,181,73,Steel);
    stroke(188,61,191,57,2,Honey);
    stroke(193,67,198,65,2,Honey);
    stroke(180,60,180,55,2,Honey);
    /* Ceramic shell and inset chest panel. */
    bevel(111,87,47,30,6,Black);
    bevel(113,89,43,26,5,Steel);
    bevel(113,89,40,23,4,Ice);
    bevel(115,90,35,20,4,Frost);
    bevel(126,98,19,10,2,Slate);
    block(129,101,136,104,Aqua);
    block(139,101,141,104,Honey);
    bevel(106,81,53,14,4,Black);
    bevel(108,83,49,10,3,Rust);
    bevel(108,83,46,8,3,Mango);
    block(111,88,149,89,Honey);
    /* Antenna, headphones and face. */
    stroke(128,44,123,29,6,Black);
    stroke(128,44,123,29,2,Steel);
    oval(123,27,7,7,Black);
    oval(123,27,5,5,Ruby);
    oval(122,26,4,4,Coral);
    block(120,24,122,25,Cream);
    bevel(92,54,81,21,5,Black);
    bevel(94,56,77,17,4,Steel);
    bevel(95,56,75,11,3,Ice);
    block(95,61,97,68,Mango);
    block(168,61,170,68,Mango);
    bevel(98,39,69,48,10,Black);
    bevel(100,41,65,44,9,Steel);
    bevel(100,41,64,41,9,Ice);
    bevel(101,41,61,38,8,Frost);
    block(110,42,152,44,Snow);
    block(105,47,110,48,Snow);
    bevel(106,48,56,31,7,Steel);
    bevel(106,49,56,30,7,Black);
    bevel(109,52,50,23,5,Space);
    stroke(111,61,118,54,2,Night);
    stroke(111,66,122,55,1,Night);
    for(int x=116;x<=143;x+=27) {
        bevel(x,59,10,10,3,Teal);
        bevel(x,59,10,8,3,Aqua);
        block(x+3,59,x+6,60,Frost);
        block(x+3,64,x+6,69,Space);
    }
    block(130,68,131,70,Aqua); block(137,68,138,70,Aqua);
    block(132,70,136,71,Aqua);
    block(114,70,119,71,Coral); block(149,70,154,71,Coral);
}
static void compose(void) {
    memset(pixels,Space,N);
    for(int y=0;y<H;++y)for(int x=0;x<W;++x) {
        int d=(x-144)*(x-144)/1080, t=y-d;
        if(t<31)continue;
        if(t<35 && (x+y)%2)continue;
        pixels[y*W+x]=t<62?Night:t<85?Slate:t<101?Purple:Lilac;
    }
    u32 seed=228;
    for(int i=0;i<122;++i) {
        seed=seed*1664525u+1013904223u;
        int x=(seed>>16)%W, y=(seed>>8)%100;
        block(x,y,x+(i%6==0),y,i%5==0?Ice:Steel);
    }
    star(17,72,4,Cream); star(80,25,4,Aqua); star(153,18,3,Blush);
    star(272,14,3,Cream); star(73,60,2,Frost); star(203,87,3,Aqua);
    star(22,20,2,Frost); star(261,78,4,Peach);
    stroke(12,31,29,24,1,Steel); stroke(13,31,18,29,1,Frost);
    star(12,31,2,Frost);
    planet();
    ground();
    robot();
    memcpy(starter,pixels,N);
}

enum { Sample = -2, Blank = -1, Editor = 0, Browser, Confirm };
enum { Rows = 5, BW = 418, BH = 362, CW = 406, CH = 158 };
static int modal, pending, selection, first_row, confirm_choice;
static u32 pending_generation;

static void commit(void) {
    dragging=false;
    if(!memcmp(pixels,history[current],N))return;
    past=min(HISTORY-1,past+1); future=0;
    current=(current+1)%HISTORY;
    memcpy(history[current],pixels,N);
    dirty=memcmp(pixels,original,N)!=0;
}
static void travel(int step) {
    if((step<0 && !past) || (step>0 && !future))return;
    current=(current+step+HISTORY)%HISTORY;
    past+=step; future-=step;
    memcpy(pixels,history[current],N);
    dirty=memcmp(pixels,original,N)!=0;
}
static void fresh_name(char *dst,bool sample) {
    if(sample && fs_find("Starwatch.pix")<0){strcpy(dst,"Starwatch.pix");return;}
    for(int i=1;i<=FS_COUNT+1;++i) {
        strfmt(dst,FS_NAME+1,"Sketch %d.pix",i);
        if(fs_find(dst)<0)return;
    }
}
bool sketch_dirty(void) {return dirty;}
bool file_is_pixel(int index) {
    return fs_size(index)==sizeof(encoded) && !memcmp(magic,fs_data(index),sizeof(magic));
}
static bool save(bool copy) {
    char dst[FS_NAME+1];
    /* If another app changed the data, never overwrite that file. A plain
       rename, however, should follow the original slot. */
    if(!copy && slot>=0 && file_is_pixel(slot) &&
       !memcmp(fs_data(slot)+sizeof(magic),original,N))
        strcpy(dst,fs_name(slot));
    else if(!copy && fs_find(name)<0)strcpy(dst,name);
    else fresh_name(dst,false);
    memcpy(encoded,magic,sizeof(magic));
    memcpy(encoded+sizeof(magic),pixels,N);
    if(!fs_write(dst,encoded,sizeof(encoded))){toast(fs_error());return false;}
    strcpy(name,dst);
    slot=fs_find(name);
    memcpy(original,pixels,N); dirty=false;
    char message[64];
    strfmt(message,sizeof(message),fs_persistent()?"Saved %s":"Saved %s in RAM",name);
    toast(message);
    return true;
}
static void load(int index) {
    modal=Editor;
    if(index>=0) {
        if(!file_is_pixel(index)){toast("This file is not a Sketch drawing.");return;}
        const u8 *data=fs_data(index)+sizeof(magic);
        for(int i=0;i<N;++i)
            if(data[i]>=ARRAY_LEN(colors)){toast("Invalid color in drawing.");return;}
        memcpy(pixels,data,N);
        strcpy(name,fs_name(index));
    } else {
        if(index==Sample)memcpy(pixels,starter,N);
        else memset(pixels,Snow,N);
        fresh_name(name,index==Sample);
    }
    slot=index;
    memcpy(original,pixels,N); memcpy(history[0],pixels,N);
    current=past=future=0;
    dirty=dragging=false;
    if(tool==Picker || tool==Eraser)tool=Pencil;
    if(index==Blank && (ink==Snow || ink==Honey))ink=Night;
}
void sketch_open(int index) {
    if(dragging)commit();
    modal=Editor;
    if(index>=0 && index==slot && file_is_pixel(index) &&
       !memcmp(fs_data(index)+sizeof(magic),original,N)) {
        strcpy(name,fs_name(index));
    } else if(dirty) {
        pending=index;
        pending_generation=fs_generation(index);
        confirm_choice=2;
        modal=Confirm;
    } else load(index);
    redraw();
}
static int catalog(int *files) {
    int n=0;
    files[n++]=Sample;
    for(int i=0;i<FS_COUNT;++i)if(file_is_pixel(i))files[n++]=i;
    return n;
}
static void begin_browser(void) {
    modal=Browser;
    first_row=selection=0;
}
static void browser_input(const Input *e,int w,int h) {
    int files[FS_COUNT+1], count=catalog(files);
    int x=(w-BW)/2, y=(h-BH)/2;
    if(e->type==EV_KEY) {
        switch(e->key) {
            case KEY_ESC: modal=Editor; return;
            case KEY_UP: --selection; break;
            case KEY_DOWN: ++selection; break;
            case KEY_PGUP: selection-=Rows; break;
            case KEY_PGDN: selection+=Rows; break;
            case KEY_HOME: selection=0; break;
            case KEY_END: selection=count-1; break;
            case KEY_ENTER: sketch_open(files[min(count-1,selection)]); return;
        }
    } else if(e->type==APP_SCROLL)selection-=e->wheel;
    else if(e->type==APP_DOWN && e->button==1) {
        if(!inside(e->x,e->y,x,y,BW,BH) || inside(e->x,e->y,x+BW-100,y+BH-48,80,32)) {
            modal=Editor;
            return;
        }
        if(inside(e->x,e->y,x+16,y+48,BW-32,Rows*50)) {
            int row=first_row+(e->y-y-48)/50;
            if(row<count)sketch_open(files[row]);
            return;
        }
        if(count>Rows) {
            if(inside(e->x,e->y,x+20,y+BH-48,72,32))selection-=Rows;
            if(inside(e->x,e->y,x+100,y+BH-48,72,32))selection+=Rows;
        }
    }
    selection=clamp(selection,0,count-1);
    first_row=selection/Rows*Rows;
}
static void confirm_input(const Input *e,int w,int h) {
    int x=(w-CW)/2, y=(h-CH)/2+CH-52;
    bool click=e->type==APP_DOWN && e->button==1;
    bool key=e->type==EV_KEY;
    if(key && (e->key==KEY_TAB||e->key==KEY_LEFT||e->key==KEY_RIGHT)) {
        int step=(e->key==KEY_LEFT||(e->key==KEY_TAB&&(e->mods&MOD_SHIFT)))?2:1;
        confirm_choice=(confirm_choice+step)%3;
        return;
    }
    bool choose=key&&(e->key==KEY_ENTER||e->key==KEY_SPACE);
    if((click&&inside(e->x,e->y,x+20,y,86,32))||(key&&e->key==KEY_ESC)||(choose&&confirm_choice==0)){
        modal=Editor;return;
    }
    bool discard=(click&&inside(e->x,e->y,x+CW-202,y,104,32))||(choose&&confirm_choice==1);
    bool keep=(click&&inside(e->x,e->y,x+CW-90,y,70,32))||(choose&&confirm_choice==2);
    if(!discard&&!keep)return;
    if(pending>=0&&(!file_is_pixel(pending)||pending_generation!=fs_generation(pending))){
        modal=Editor;toast("The drawing changed. Please reopen it.");return;
    }
    if(discard||save(false))load(pending);
}

enum { Top=48, Bottom=64, Rail=72, Chip=24, Step=56 };
typedef struct { int x,y,zoom,tools,palette,brush; } Layout;
static Layout layout(int w,int h) {
    int body=h-Top-Bottom;
    int z=max(1,min((w-Rail-12)/W,(body-12)/H));
    int pad=(w-636)/2;
    return (Layout){Rail+(w-Rail-z*W)/2, Top+(body-z*H)/2, z,
                    Top+(body-Step*Tools)/2, pad+64, w-pad-148};
}
static void draw_to(int x,int y) {
    int width=sizes[size];
    if(tool==Line || tool==Box) {
        memcpy(pixels,history[current],N);
        if(tool==Line)stroke(start_x,start_y,x,y,width,ink);
        else {
            stroke(start_x,start_y,x,start_y,width,ink);
            stroke(x,start_y,x,y,width,ink);
            stroke(x,y,start_x,y,width,ink);
            stroke(start_x,y,start_x,start_y,width,ink);
        }
    } else stroke(last_x,last_y,x,y,width,tool==Eraser?Snow:ink);
    last_x=x; last_y=y;
}
static void key_input(const Input *e) {
    if(e->mods&MOD_CTRL) {
        switch(e->key) {
            case 0x2c: travel((e->mods&MOD_SHIFT)?1:-1); break; /* Z */
            case 0x15: travel(1); break;   /* Y */
            case 0x1f: save((e->mods&MOD_SHIFT)!=0); break;
            case 0x18: begin_browser(); break;
            case 0x31: sketch_open(Blank); break;
        }
        return;
    }
    switch(e->key) {
        case 0x19: tool=Pencil; break;
        case 0x12: tool=Eraser; break;
        case 0x21: tool=Fill; break;
        case 0x26: tool=Line; break;
        case 0x30: tool=Box; break;
        case 0x17: tool=Picker; break;
        case 0x1a: size=max(size-1,0); break;
        case 0x1b: size=min(size+1,ARRAY_LEN(sizes)-1); break;
        case KEY_DELETE: memset(pixels,Snow,N); commit(); break;
    }
}
void sketch_event(const Input *e,int w,int h) {
    if(e->type==APP_OPEN){compose();load(Sample);return;}
    if(e->type==APP_BLUR || e->type==APP_RESIZE) {
        if(dragging)commit();
        return;
    }
    if(modal==Browser){browser_input(e,w,h);return;}
    if(modal==Confirm){confirm_input(e,w,h);return;}
    Layout a=layout(w,h);
    int cx=clamp(e->x-a.x,0,W*a.zoom-1)/a.zoom;
    int cy=clamp(e->y-a.y,0,H*a.zoom-1)/a.zoom;
    if(dragging) {
        if(e->type==EV_KEY && e->key==KEY_ESC) {
            memcpy(pixels,history[current],N); dragging=false;
        }
        if(e->type==APP_MOVE || (e->type==APP_UP && e->button==1)) {
            draw_to(cx,cy);
            if(e->type==APP_UP || !(e->buttons&1))commit();
        }
        return;
    }
    if(e->type==EV_KEY){key_input(e);return;}
    if(e->type==APP_SCROLL) {
        size=clamp(size+e->wheel,0,ARRAY_LEN(sizes)-1);
        return;
    }
    if(e->type!=APP_DOWN)return;
    if(inside(e->x,e->y,a.x,a.y,W*a.zoom,H*a.zoom)) {
        if(e->button==2 || (e->button==1 && tool==Picker)) {
            ink=pixels[cy*W+cx];
            if(tool==Picker || tool==Eraser)tool=Pencil;
        } else if(e->button==1) {
            if(tool==Fill){flood(cy*W+cx,ink);commit();}
            else {
                dragging=true;
                start_x=last_x=cx; start_y=last_y=cy;
                draw_to(cx,cy);
            }
        }
        return;
    }
    if(e->button!=1)return;
    int x=e->x, y=e->y;
    if(inside(x,y,w-326,8,32,32))travel(-1);
    else if(inside(x,y,w-290,8,32,32))travel(1);
    else if(inside(x,y,w-236,8,62,32))sketch_open(Blank);
    else if(inside(x,y,w-166,8,66,32))begin_browser();
    else if(inside(x,y,w-92,8,72,32))save(false);
    else if(inside(x,y,6,a.tools,Rail-12,Step*Tools))tool=(y-a.tools)/Step;
    else if(inside(x,y,a.palette,h-56,16*Chip,2*Chip)) {
        ink=(y-h+56)/Chip*16+(x-a.palette)/Chip;
        if(tool==Picker || tool==Eraser)tool=Pencil;
    } else if(inside(x,y,a.brush,h-36,148,28))size=(x-a.brush)/37;
}
void sketch_tick(u32 now,bool active) {(void)now; (void)active;}

static void glyph(int kind,int x,int y,u32 c) {
    switch(kind) {
        case Pencil:
            line(x-6,y+5,x+6,y-7,6,c);
            line(x+2,y-7,x+6,y-3,1,WHITE);
            triangle(x-9,y+9,x-8,y+4,x-4,y+8,c);
            break;
        case Eraser:
            line(x-7,y+3,x+3,y-7,2,c); line(x+3,y-7,x+9,y-1,2,c);
            line(x+9,y-1,x+1,y+7,2,c); line(x-7,y+3,x-3,y+7,2,c);
            line(x-3,y+7,x+9,y+7,2,c); line(x-3,y-1,x+3,y+5,2,c);
            break;
        case Fill:
            line(x-9,y,x-2,y-7,2,c); line(x-2,y-7,x+6,y+1,2,c);
            line(x-9,y,x-2,y+7,2,c); line(x-2,y+7,x+5,y,2,c);
            line(x-7,y-9,x-1,y-3,2,c); triangle(x-8,y,x+5,y,x-2,y+7,c);
            triangle(x+5,y+7,x+7,y+2,x+9,y+7,c); disc(x+7,y+7,2,c);
            break;
        case Line:
            line(x-6,y+6,x+6,y-6,2,c); disc(x-6,y+6,3,c); disc(x+6,y-6,3,c);
            break;
        case Box:
            rect(x-9,y-7,18,2,c); rect(x-9,y+5,18,2,c);
            rect(x-9,y-6,2,12,c); rect(x+7,y-6,2,12,c);
            break;
        case Picker:
            line(x+2,y-2,x+6,y-6,6,c); line(x-1,y-6,x+6,y+1,2,c);
            line(x,y-4,x-7,y+3,2,c); line(x+4,y,x-3,y+7,2,c);
            line(x-7,y+3,x-7,y+7,2,c); line(x-7,y+7,x-3,y+7,2,c);
            break;
    }
}
static void arrow(int x,int flip,bool enabled) {
    if(enabled && hover(x-16,8,32,32))roundrect(x-16,8,32,32,8,0xe8effb);
    u32 c=enabled?INK:0xb4c1d5;
    line(x-8*flip,22,x-3*flip,17,2,c);
    line(x-8*flip,22,x-3*flip,27,2,c);
    line(x-8*flip,22,x+3*flip,22,2,c);
    line(x+3*flip,22,x+7*flip,25,2,c);
    line(x+7*flip,25,x+7*flip,30,2,c);
}
static void chrome(int w,int h,Layout a) {
    rect(0,0,w,Top,WHITE);
    rect(0,Top,Rail,h-Top-Bottom,WHITE);
    rect(0,h-Bottom,w,Bottom,WHITE);
    rect(0,Top-1,w,1,RULE);
    rect(0,h-Bottom,w,1,RULE);
    rect(Rail-1,Top,1,h-Top-Bottom,RULE);
    bool changed=dirty || dragging;
    int tx=changed?34:20;
    if(changed)disc(24,24,4,BLUE);
    clip_push(tx,0,w-340-tx,Top);
    text(tx,16,name,16,BOLD,INK);
    int end=tx+measure(name,16,BOLD);
    if(end+120<w-340)text(end+16,17,"288 x 168 px",14,REG,SUB);
    clip_pop();
    arrow(w-310,1,past!=0); arrow(w-274,-1,future!=0);
    rect(w-248,13,1,22,RULE);
    button(w-236,8,62,32,"New",false,false);
    button(w-166,8,66,32,"Open",false,false);
    button(w-92,8,72,32,"Save",true,false);
    for(int i=0;i<Tools;++i) {
        int y=a.tools+i*Step;
        if(tool==i || hover(6,y,60,Step))roundrect(6,y+2,60,Step-4,9,tool==i?0xe7efff:PAPER);
        glyph(i,Rail/2,y+18,tool==i?BLUE:INK);
        text_center(Rail/2,y+33,labels[i],12,BOLD,tool==i?BLUE:SUB);
    }
    roundrect(a.palette-63,h-54,44,44,10,colors[ink]);
    outline(a.palette-63,h-54,44,44,10,mix(colors[ink],INK,55));
    for(int i=0;i<ARRAY_LEN(colors);++i) {
        int x=a.palette+(i%16)*Chip,y=h-56+(i/16)*Chip;
        if(ink==i || hover(x,y,Chip,Chip))
            roundrect(x,y,Chip,Chip,7,ink==i?BLUE:MUTED);
        if(ink==i)roundrect(x+2,y+2,Chip-4,Chip-4,5,WHITE);
        int d=ink==i?4:2;
        roundrect(x+d,y+d,Chip-2*d,Chip-2*d,4,colors[i]);
        if(i<=1)outline(x+d,y+d,Chip-2*d,Chip-2*d,4,0xc0cfe4);
    }
    rect(a.brush-20,h-52,1,40,RULE);
    text(a.brush,h-54,"Stroke",13,BOLD,INK);
    char s[12];
    strfmt(s,sizeof(s),"%d px",sizes[size]);
    text_right(a.brush+146,h-54,s,13,REG,SUB);
    for(int i=0;i<ARRAY_LEN(sizes);++i) {
        int x=a.brush+i*37;
        roundrect(x,h-36,34,28,7,i==size?BLUE:hover(x,h-36,37,28)?0xe0e7f5:PAPER);
        disc(x+17,h-22,i==0?2:i==1?3:i==2?5:8,i==size?WHITE:INK);
    }
}
static void preview(int x,int y,int index) {
    int start=index==Sample;
    if(!start && !file_is_pixel(index)) {
        roundrect(x,y,60,36,4,RULE);
        text_center(x+30,y+10,"?",16,BOLD,SUB);
        return;
    }
    const u8 *data=start?starter:fs_data(index)+sizeof(magic);
    rect(x-1,y-1,62,38,0xb5c3dc);
    for(int j=0;j<36;++j)for(int i=0;i<60;++i) {
        int c=data[(j*H/36)*W+i*W/60];
        pixel(x+i,y+j,colors[c%ARRAY_LEN(colors)]);
    }
}
static void browser(int x,int y) {
    int files[FS_COUNT+1], count=catalog(files);
    roundrect(x,y,BW,BH,14,WHITE);
    text(x+20,y+14,"Open drawing",20,BOLD,INK);
    if(count>Rows) {
        button(x+20,y+BH-48,72,32,"Back",false,false);
        button(x+100,y+BH-48,72,32,"Next",false,false);
        char range[24];
        strfmt(range,sizeof(range),"%d-%d of %d",first_row+1,min(count,first_row+Rows),count);
        text_right(x+BW-20,y+18,range,14,REG,SUB);
    }
    for(int i=0;i<Rows && first_row+i<count;++i) {
        int row=first_row+i, index=files[row], top=y+48+i*50;
        if(row==selection || hover(x+16,top,BW-32,50))
            roundrect(x+16,top+1,BW-32,48,8,row==selection?0xe8f0ff:PAPER);
        preview(x+24,top+7,index);
        clip_push(x+98,top,BW-126,50);
        text(x+98,top+17,index==Sample?"Starwatch":fs_name(index),15,BOLD,INK);
        if(index==Sample)text_right(x+BW-28,top+18,"Sample",14,REG,SUB);
        clip_pop();
    }
    button(x+BW-100,y+BH-48,80,32,"Cancel",false,false);
}
static void confirm(int x,int y) {
    roundrect(x,y,CW,CH,14,WHITE);
    text(x+20,y+20,"Save changes?",20,BOLD,INK);
    text(x+20,y+51,"This drawing has unsaved changes.",15,REG,SUB);
    clip_push(x+20,y+72,CW-40,22);
    text(x+20,y+72,name,14,BOLD,INK);
    clip_pop();
    y+=CH-52;
    button(x+20,y,86,32,"Cancel",false,false);
    button(x+CW-202,y,104,32,"Discard",false,false);
    button(x+CW-90,y,70,32,"Save",true,false);
    int lefts[]={20,CW-202,CW-90},widths[]={86,104,70};
    outline(x+lefts[confirm_choice]-3,y-3,widths[confirm_choice]+6,38,11,BLUE);
}
void sketch_draw(int w,int h) {
    Layout a=layout(w,h);
    rect(0,0,w,h,0xe7ecf5);
    int z=a.zoom;
    rect(a.x-2,a.y-1,z*W+4,z*H+5,0xd7deed);
    rect(a.x-1,a.y-1,z*W+2,z*H+2,0xb2c1d9);
    /* Batch identical horizontal runs, including long spans of empty paper. */
    for(int j=0;j<H;++j) {
        const u8 *row=pixels+W*j;
        for(int x=0;x<W;) {
            int end=x+1;
            while(end<W && row[end]==row[x])++end;
            rect(a.x+z*x,a.y+z*j,z*(end-x),z,colors[row[x]]);
            x=end;
        }
    }
    chrome(w,h,a);
    if(modal!=Editor) {
        blend(0,0,w,h,NAVY,115);
        if(modal==Browser)browser((w-BW)/2,(h-BH)/2);
        else confirm((w-CW)/2,(h-CH)/2);
    }
}
