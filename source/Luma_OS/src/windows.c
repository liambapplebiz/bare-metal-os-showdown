#include "shell.h"

#define REGISTER(id,label,w,h,d) {label,w,h,d,id##_draw,id##_event,id##_tick}
const App apps[APP_COUNT]={
    REGISTER(files,   "Files",      622,432,false),
    REGISTER(terminal,"Terminal",   550,408,true),
    REGISTER(notes,   "Notes",      570,446,false),
    REGISTER(sketch,  "Sketch",     682,480,false),
    REGISTER(calc,    "Calculator", 336,430,false),
    REGISTER(orbit,   "Orbit",      508,440,true),
    REGISTER(breaker, "Breaker",    538,474,true),
    REGISTER(settings,"Settings",   602,426,false)
};
Window windows[APP_COUNT];
static int drag=-1,capture=-1,drag_x,drag_y,hovered_app=-1;
static int last_title=-1,last_tx,last_ty;
static u32 last_press;
static int rendering=-1,invoking=-1;
static bool desk;
static int parked[APP_COUNT],parked_count;

const char *app_name(int app){return (unsigned)app<APP_COUNT?apps[app].name:"Desktop";}
int active_app(void){return shell.count?shell.order[shell.count-1]:-1;}

static void repaint(int id){
    if(id<0)return;
    Geometry g=windows[id].box;
    invalidate(g.x-25,g.y-18,g.w+50,g.h+TITLE_H+56);
}
void redraw(void){
    if(invoking<0)invalidate_all();
    else{
        Geometry g=windows[invoking].box;
        invalidate(g.x,g.y,g.w,g.h+TITLE_H);
    }
}
bool hover(int x,int y,int w,int h){
    if(rendering<0||rendering!=hovered_app||shell.popup||drag>=0)return false;
    Geometry g=windows[rendering].box;
    return inside(shell.x,shell.y,g.x+x,g.y+TITLE_H+y,w,h);
}
void button(int x,int y,int w,int h,const char *label,bool primary,bool dark){
    bool hot=hover(x,y,w,h),down=hot&&(shell.buttons&1);
    u32 bg=primary?(down?0x2456c1:hot?0x447ef9:BLUE):
        dark?(down?0x1e3151:hot?0x344667:0x273756):
        down?0xd5dff1:hot?0xe3ebf9:0xeff3fa;
    roundrect(x,y,w,h,8,bg);
    if(!primary)outline(x,y,w,h,8,dark?0x374969:0xdce4f1);
    text_center(x+w/2,y+(h-14)/2+(down?1:0),label,14,BOLD,primary||dark?WHITE:INK);
}

static void send(int id,Input e){
    if(id<0||id>=APP_COUNT)return;
    int prev=invoking;
    invoking=id;
    Geometry g=windows[id].box;
    e.x-=g.x;
    e.y-=g.y+TITLE_H;
    apps[id].event(&e,g.w,g.h);
    invoking=prev;
}
static void notify(int id,int type){
    send(id,(Input){.type=type,.x=shell.x,.y=shell.y});
}
static void detach(int id){
    for(int j=0;j<shell.count;j++)if(shell.order[j]==id){
        shell.count--;
        for(;j<shell.count;j++)shell.order[j]=shell.order[j+1];
        return;
    }
}
static void focus(int id){
    int prev=active_app();
    if(id==prev)return;
    if(prev>=0)notify(prev,APP_BLUR);
    detach(id);
    shell.order[shell.count++]=id;
    windows[id].hidden=false;
    notify(id,APP_FOCUS);
    repaint(prev);repaint(id);
    invalidate(0,sh-112,sw,112);
}
static int centered_y(int h){
    return BAR_H+((sh-BAR_H-100)-h-TITLE_H)/2;
}
static Geometry initial_position(int id){
    int w=apps[id].width,h=apps[id].height;
    int x=(sw-w)/2,y=centered_y(h);
    int prev=active_app();
    if(shell.count==1){
        Window *other=&windows[prev];
        int total=other->box.w+w+26;
        if(!other->moved&&!other->zoom&&total<=sw-52){
            int left=(sw-total)/2;
            other->box.x=left;
            x=left+other->box.w+26;
            invalidate_all();
        }else{
            x=clamp(x+92,10,sw-w-10);y+=30;
        }
    }else if(shell.count>1){
        x=clamp(x+((shell.count%4)-1)*62,10,sw-w-10);
        y+=((shell.count%3)-1)*37;
    }
    return (Geometry){x,y,w,h};
}
void open_app(int id){
    if((unsigned)id>=APP_COUNT)return;
    set_popup(POP_NONE);
    desk=false;
    Window *w=&windows[id];
    if(!w->running){
        w->box=initial_position(id);w->running=true;
        w->zoom=w->moved=false;
        if(!w->made){
            w->made=true;
            notify(id,APP_OPEN);
        }else notify(id,APP_RESIZE);
    }
    focus(id);
    repaint(id);
    debug("OPEN ");debug(app_name(id));debug("\n");
}
void minimize(int id){
    if(id<0||windows[id].hidden||!windows[id].running)return;
    bool front=active_app()==id;
    if(front)notify(id,APP_BLUR);
    detach(id);
    windows[id].hidden=true;
    if(capture==id)capture=-1;
    if(drag==id)drag=-1;
    if(front)notify(active_app(),APP_FOCUS);
    invalidate_all();
}
void close_app(int id){
    if(id<0)return;
    minimize(id);
    windows[id].running=false;
    desk=false;
    if(id==NOTES&&notes_dirty())toast("Unsaved note kept in memory");
    if(id==SKETCH&&sketch_dirty())toast("Unsaved drawing kept in memory");
    debug("CLOSE ");debug(app_name(id));debug("\n");
    invalidate_all();
}
void show_desktop(void){
    set_popup(POP_NONE);
    if(desk){
        for(int j=0;j<parked_count;j++){
            int id=parked[j];
            if(windows[id].running){
                shell.order[shell.count++]=id;
                windows[id].hidden=false;
            }
        }
        notify(active_app(),APP_FOCUS);
        desk=false;
    }else if(shell.count){
        parked_count=shell.count;
        notify(active_app(),APP_BLUR);
        for(int j=0;j<shell.count;j++){
            int id=shell.order[j];
            parked[j]=id;
            windows[id].hidden=true;
        }
        shell.count=0;desk=true;
    }
    capture=drag=-1;
    invalidate_all();
}
void zoom(int id){
    if(id<0)return;
    Window *w=&windows[id];
    if(w->zoom)w->box=w->saved;
    else {
        w->saved=w->box;
        w->box=(Geometry){12,BAR_H+10,sw-24,sh-BAR_H-10-110-TITLE_H};
    }
    w->zoom=!w->zoom;
    notify(id,APP_RESIZE);
    invalidate_all();
}
void cycle(int direction){
    int id=active_app();
    for(int j=1;j<=APP_COUNT;j++){
        int n=(id+j*direction+APP_COUNT*2)%APP_COUNT;
        if(windows[n].running){open_app(n);return;}
    }
}

int window_at(int x,int y){
    for(int i=shell.count-1;i>=0;--i){
        int id=shell.order[i];
        Geometry g=windows[id].box;
        if(inside(x,y,g.x,g.y,g.w,g.h+TITLE_H))return id;
    }
    return -1;
}
static int control_at(Geometry g,int x,int y){
    int start=g.x+g.w-111;
    if(!inside(x,y,start,g.y+5,102,32))return -1;
    return (x-start)/34;
}
static void titlebar(int id,Geometry g,bool active){
    bool dark=apps[id].dark;
    u32 color=dark?(active?WHITE:0xb1bfd6):(active?INK:SUB);
    u32 top=dark?(active?0x223552:0x1c2b44):0xffffff;
    u32 bottom=dark?0x18253e:0xf3f6fb;
    gradient(g.x,g.y,g.w,TITLE_H,top,bottom);
    rect(g.x,g.y+TITLE_H-1,g.w,1,dark?0x324360:RULE);
    app_icon(id,g.x+13,g.y+9,24);
    text(g.x+46,g.y+13,app_name(id),16,BOLD,color);
    if((id==NOTES&&notes_dirty())||(id==SKETCH&&sketch_dirty()))
        disc(g.x+54+measure(app_name(id),16,BOLD),g.y+21,3,BLUE);
    int hot=(id==hovered_app&&!shell.popup)?control_at(g,shell.x,shell.y):-1;
    for(int k=0;k<3;k++){
        int x=g.x+g.w-94+34*k,y=g.y+21;
        u32 ink=dark?0xcdd9ec:0x556580;
        if(hot==k){
            roundrect(x-15,y-14,30,28,8,k==2?0xed5563:dark?0x354967:0xe3e9f4);
            ink=k==2?WHITE:color;
        }
        if(k==0)roundrect(x-6,y+3,12,2,1,ink);
        if(k==1){
            if(windows[id].zoom){
                outline(x-3,y-6,10,10,2,ink);
                roundrect(x-6,y-3,10,10,2,hot==k?(dark?0x354967:0xe3e9f4):bottom);
                outline(x-6,y-3,10,10,2,ink);
            }else outline(x-6,y-6,12,12,2,ink);
        }
        if(k==2){
            line(x-5,y-5,x+5,y+5,2,ink);
            line(x-5,y+5,x+5,y-5,2,ink);
        }
    }
}
static bool covered(int i,bool include_shadow){
    Geometry g=windows[shell.order[i]].box;
    int p=include_shadow?35:0;
    for(int j=i+1;j<shell.count;j++){
        Geometry b=windows[shell.order[j]].box;
        if(b.x<=g.x-p&&b.y<=g.y-p&&b.x+b.w>=g.x+g.w+p&&b.y+b.h>=g.y+g.h+p)
            return true;
    }
    return false;
}
void draw_windows(void){
    hovered_app=window_at(shell.x,shell.y);
    for(int i=0;i<shell.count;i++){
        int id=shell.order[i];
        bool active=i==shell.count-1;
        Geometry g=windows[id].box;
        int height=g.h+TITLE_H;
        if(!damaged(g.x-25,g.y-22,g.w+50,height+56)||covered(i,true))continue;
        shade(g.x,g.y,g.w,height,15,active?25:19,8,0x040920,active?108:86);
        shade(g.x,g.y,g.w,height,15,7,2,0x04071b,90);
        if(!damaged(g.x,g.y,g.w,height)||covered(i,false))continue;
        frame_mask(g.x,g.y,g.w,height,15,true);
        if(damaged(g.x,g.y,g.w,TITLE_H))titlebar(id,g,active);
        if(damaged(g.x,g.y+TITLE_H,g.w,g.h)){
            origin(g.x,g.y+TITLE_H);
            clip_push(0,0,g.w,g.h);
            rendering=id;
            apps[id].draw(g.w,g.h);
            rendering=-1;
            clip_pop();
            origin(0,0);
        }
        frame_mask(g.x,g.y,g.w,height,15,false);
        outline(g.x,g.y,g.w,height,15,apps[id].dark?(active?0x445574:0x35435b):0xd9e1ee);
    }
}
void tick_windows(u32 t){
    for(int i=0;i<shell.count;i++){
        if(covered(i,false))continue;
        int id=shell.order[i];
        invoking=id;
        apps[id].tick(t,i==shell.count-1&&!shell.popup);
        invoking=-1;
    }
}
void window_key(const Input *e){
    int id=active_app();
    if(id<0)return;
    send(id,*e);
    if(e->type==EV_KEY)repaint(id);
}
bool pointer_grabbed(void){return drag>=0||capture>=0;}
void window_leave(int id){repaint(id);}
void window_pointer(const Input *e){
    if(drag>=0){
        int id=drag;
        if(e->type==APP_MOVE){
            Geometry *g=&windows[id].box;
            repaint(id);
            g->x=clamp(e->x-drag_x,0,sw-g->w);
            g->y=clamp(e->y-drag_y,BAR_H+4,sh-g->h-TITLE_H-108);
            windows[id].moved=true;
            repaint(id);
        }else if(e->type==APP_UP&&e->button==1)drag=-1;
        return;
    }
    int id=capture>=0?capture:window_at(e->x,e->y);
    if(id<0)return;
    if(e->type==APP_DOWN)focus(id);
    Geometry g=windows[id].box;
    if(e->y<g.y+TITLE_H&&capture<0){
        if(e->type==APP_DOWN&&e->button==1){
            int k=control_at(g,e->x,e->y);
            if(k==0)minimize(id);
            else if(k==1)zoom(id);
            else if(k==2)close_app(id);
            else {
                u32 t=millis();
                if(id==last_title&&t-last_press<340&&abs(e->x-last_tx)+abs(e->y-last_ty)<7){
                    zoom(id);last_title=-1;
                }else{
                    last_title=id;last_press=t;last_tx=e->x;last_ty=e->y;
                    if(!windows[id].zoom){drag=id;drag_x=e->x-g.x;drag_y=e->y-g.y;}
                }
            }
        }
        invalidate(g.x,g.y,g.w,TITLE_H);
        return;
    }
    if(e->type==APP_DOWN)capture=id;
    send(id,*e);
    if(e->type==APP_UP&&!e->buttons)capture=-1;
    if(e->type!=APP_MOVE||e->buttons||id==BREAKER||id==SKETCH||id==FILES||id==CALC||id==SETTINGS)
        repaint(id);
    else if(id!=TERMINAL)
        invalidate(g.x,g.y,g.w,TITLE_H+g.h);
    else invalidate(g.x,g.y,g.w,TITLE_H);
}
