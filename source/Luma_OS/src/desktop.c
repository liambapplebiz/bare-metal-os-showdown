#include "shell.h"

Shell shell;
const char *const months[12]={"January","February","March","April","May","June",
    "July","August","September","October","November","December"};
const char *const weekdays[7]={"Sunday","Monday","Tuesday","Wednesday","Thursday","Friday","Saturday"};
const char *const scenes[3]={"Daybreak","Moonrise","Glacier"};
static char clipboard[FS_MAX+1];
static u32 backdrop[1280*800];
static u32 thumbs[3][176*110];
static int left,top,right,bottom;
static int dock_hover=-1,shortcut_hover=-1,top_hover;
static int lift[APP_COUNT];
static u32 lift_time,hover_time;
static bool tip_visible,entering=true;
static bool motion;
static char notice[128];
static u32 notice_until,last_time;
static int cache_w,cache_h;
static bool clock_visible,icons_visible;
static u32 sky_age=450,sky_last;

void invalidate(int x,int y,int w,int h){
    left=min(left,max(0,x));right=max(right,min(sw,x+w));
    top=min(top,max(0,y));bottom=max(bottom,min(sh,y+h));
}
void invalidate_all(void){left=top=0;right=sw;bottom=sh;}
bool damaged(int x,int y,int w,int h){
    return left<x+w&&right>x&&top<y+h&&bottom>y;
}
void clipboard_set(const char *s,int n){
    n=clamp(n,0,FS_MAX);
    if(n)memmove(clipboard,s,n);
    clipboard[n]=0;
}
const char *clipboard_get(void){return clipboard;}
void toast(const char *s){
    copystr(notice,s,sizeof notice);
    notice_until=millis()+2350;
    invalidate(0,BAR_H,sw,86);
}
void app_icon(int id,int x,int y,int size){
    if((unsigned)id>=10)return;
    if(size<=34)image(x,y,size,size,art_small+28*28*id,28,28,true);
    else image(x,y,size,size,art_icons+112*112*id,112,112,true);
}
int find_part(const char *s,const char *q){
    if(!s||!q)return -1;
    if(!*q)return 0;
    for(int i=0;s[i];i++){
        int j=0;
        while(q[j]&&s[i+j]){
            int a=s[i+j],b=q[j];if(a>='A'&&a<='Z')a+=32;if(b>='A'&&b<='Z')b+=32;
            if(a!=b)break;
            ++j;
        }
        if(!q[j])return i;
    }
    return -1;
}
void open_file(int slot){
    if(!fs_name(slot))return;
    if(file_is_pixel(slot)){open_app(SKETCH);sketch_open(slot);}
    else{open_app(NOTES);notes_open(slot);}
    invalidate_all();
}
void show_page(int page){open_app(SETTINGS);settings_page(page);invalidate_all();}
void open_help(void){show_page(PAGE_GUIDE);}

void format_date(char *s,int cap,bool brief){
    DateTime d=shell.date;
    const char *m=months[d.month-1],*w=weekdays[d.weekday];
    if(brief)strfmt(s,cap,"%c%c%c %d %c%c%c",w[0],w[1],w[2],d.day,m[0],m[1],m[2]);
    else strfmt(s,cap,"%s, %s %d",w,m,d.day);
}
void format_time(char *s,int cap,bool seconds){
    DateTime d=shell.date;
    int hh=d.hour;
    const char *suffix=shell.clock24?"":hh<12?" AM":" PM";
    if(!shell.clock24)hh=(hh+11)%12+1;
    if(seconds)strfmt(s,cap,shell.clock24?"%02d:%02d:%02d%s":"%d:%02d:%02d%s",hh,d.minute,d.second,suffix);
    else strfmt(s,cap,shell.clock24?"%02d:%02d%s":"%d:%02d%s",hh,d.minute,suffix);
}

/* Two alternate grades of the same illustration. Retain its highlights and
   shadow detail instead of applying a uniform overlay. */
static u32 graded(u32 src,int grade){
    if(!grade)return src;
    int r=(src>>16)&255,g=(src>>8)&255,b=src&255;
    int v=(r*76+g*116+b*64)>>8;
    static const u32 palette[2][9]={
        {0x050a1b,0x0e1333,0x172153,0x243174,0x38459b,0x5863c4,0x8498e8,0xa8d4ff,0xf8faff},
        {0x010c1c,0x062033,0x073554,0x085b76,0x118998,0x38b3b0,0x7bdbc7,0xc5f3d6,0xffffeb}
    };
    const u32 *ramp=palette[grade-1];
    u32 col=mix(ramp[v>>5],ramp[(v>>5)+1],(v&31)*8);
    if(r>b&&grade==2)col=mix(col,0xffecbd,(r-b)/3);
    if(r>b&&grade==1)col=mix(col,0xbb7dff,(r-b)/2);
    return col;
}
static void wallpaper_prepare(void){
    int scene=clamp(shell.scene,0,2);
    for(int y=0;y<sh;y++){
        const u32 *p=art_day+(y*800/sh)*1280;
        if(sw==1280&&scene==0)memcpy(backdrop+y*sw,p,sw*4);
        else for(int x=0;x<sw;x++)backdrop[y*sw+x]=graded(p[x*1280/sw],scene);
    }
    invalidate_all();
}
int wallpaper(void){return shell.scene;}
void set_wallpaper(int index){
    if(index<0||index>2)return;
    shell.scene=index;wallpaper_prepare();preferences_save();
}
void wall_preview(int x,int y,int w,int h,int scene){
    if(w!=cache_w||h!=cache_h){
        if(w>176||h>110||w<=0||h<=0)return;
        cache_w=w;cache_h=h;
        for(int i=0;i<3;i++)
            for(int j=0;j<h;j++)for(int k=0;k<w;k++)
                thumbs[i][j*w+k]=graded(art_day[(j*800/h)*1280+k*1280/w],i);
    }
    blit(x,y,w,h,thumbs[scene],w);
}
void preferences_save(void){
    u8 pref[]={'L','U','M',1,shell.scene,shell.widget,shell.clock24,sound_enabled(),shell.shortcuts};
    if(!fs_write(".luma",pref,sizeof pref))toast(fs_error());
    invalidate_all();
}
static void preferences_load(void){
    shell.widget=true;shell.shortcuts=true;
    int id=fs_find(".luma");
    if(id<0||fs_size(id)!=9)return;
    const u8 *p=fs_data(id);
    if(memcmp(p,"LUM\1",4))return;
    shell.scene=clamp(p[4],0,2);shell.widget=p[5];shell.clock24=p[6];
    sound_enable(p[7]);shell.shortcuts=p[8];
}
/* When a window cuts across a group of desktop labels, hide the whole
   group. Track its visibility across partial redraws. */
static bool unobstructed(int x,int y,int w,int h){
    for(int i=0;i<shell.count;i++){
        Geometry g=windows[shell.order[i]].box;
        if(g.x<x+w&&g.y<y+h&&g.x+g.w>x&&g.y+TITLE_H+g.h>y)return false;
    }
    return true;
}
static void update_extras(void){
    bool c=shell.widget&&unobstructed(44,75,249,108);
    bool s=shell.shortcuts&&unobstructed(sw-120,54,112,193);
    if(c!=clock_visible)invalidate(30,58,366,148);
    if(s!=icons_visible)invalidate(sw-120,50,120,200);
    clock_visible=c;icons_visible=s;
}
static void draw_widget(void){
    if(!clock_visible||!damaged(30,58,366,148))return;
    char t[12],d[50];int hh=shell.date.hour;
    int x=49,y=80;
    format_date(d,50,false);
    if(shell.clock24)strfmt(t,12,"%02d:%02d",hh,shell.date.minute);
    else strfmt(t,12,"%d:%02d",(hh+11)%12+1,shell.date.minute);
    text(x-2,y+2,t,72,LIGHT,0x48528a);
    text(x-2,y,t,72,LIGHT,WHITE);
    if(!shell.clock24)text(x+measure(t,72,LIGHT)+4,y+38,hh>=12?"PM":"AM",20,BOLD,0xf7f5ff);
    text(x+3,y+79,d,18,BOLD,0x695c96);
    text(x+3,y+78,d,18,BOLD,WHITE);
}
static int shortcut_at(int x,int y){
    if(!icons_visible)return -1;
    if(inside(x,y,sw-119,55,108,91))return 0;
    if(inside(x,y,sw-119,153,108,91)&&fs_find("Welcome.txt")>=0)return 1;
    return -1;
}
static void draw_shortcuts(void){
    if(!icons_visible||!damaged(sw-120,52,120,198))return;
    for(int i=0;i<2;i++){
        if(i==1&&fs_find("Welcome.txt")<0)continue;
        int x=sw-65,y=59+i*98;
        const char *name=i?"Welcome.txt":"Home";
        if(shortcut_hover==i&&!shell.popup)roundblend(x-53,y-3,106,88,12,WHITE,40);
        shade(x-22,y+9,44,46,11,9,2,0x111837,86);
        app_icon(i?8:FILES,x-29,y,58);
        text_center(x,y+63,name,14,BOLD,0x33295a);
        text_center(x,y+62,name,14,BOLD,WHITE);
    }
}
void draw_search_icon(int x,int y,u32 c){
    ring(x-2,y-2,7,2,c);line(x+3,y+3,x+8,y+8,2,c);
}
void draw_chevron(int x,int y,int direction,u32 c){
    line(x-2*direction,y-5,x+3*direction,y,2,c);
    line(x+3*direction,y,x-2*direction,y+5,2,c);
}
void draw_speaker(int x,int y,u32 c){
    (void)c;
    image(x-12,y-12,24,24,art_status+(!sound_enabled())*576,24,24,true);
}
static int bar_item(int x,int y){
    if(y<0||y>=BAR_H)return 0;
    for(int i=1;i<=4;i++)if(x<shell.menu_x[i+1]&&x>=shell.menu_x[i])return i;
    if(x>=sw-186)return POP_CALENDAR;
    if(x>=sw-231)return POP_CONTROLS;
    if(x>=sw-270)return 99; // speaker
    if(x>=sw-308)return POP_SEARCH;
    return 0;
}
static void bar_button(int x,int w,int value){
    if(shell.popup==value||(!shell.popup&&top_hover==value))roundblend(x+1,3,w-2,30,7,WHITE,39);
}
static void draw_bar(void){
    if(!damaged(0,0,sw,BAR_H))return;
    blend(0,0,sw,BAR_H,0x0c1532,157);
    blend(0,BAR_H-1,sw,1,0xc9cbff,32);
    const char *labels[]={"","Luma","Apps","Window","Help"};
    for(int i=1;i<=4;i++){
        int x=shell.menu_x[i],w=shell.menu_x[i+1]-x;
        bar_button(x,w,i);
        if(i==1){
            image(x+6,2,33,33,art_small+10*28*28,33,33,true);
            text(x+45,10,"Luma",16,BOLD,WHITE);
        }else text_center(x+w/2,10,labels[i],15,REG,0xf8f9ff);
    }
    bar_button(sw-308,38,POP_SEARCH);
    image(sw-301,6,24,24,art_status+3*576,24,24,true);
    bar_button(sw-270,39,99);
    draw_speaker(sw-250,18,WHITE);
    bar_button(sw-231,39,POP_CONTROLS);
    image(sw-224,6,24,24,art_status+2*576,24,24,true);
    blend(sw-188,10,1,16,WHITE,68);
    bar_button(sw-185,178,POP_CALENDAR);
    char date[30],time[20];format_date(date,sizeof date,true);format_time(time,sizeof time,false);
    text(sw-173,11,date,14,BOLD,0xf1f3ff);
    text_right(sw-16,11,time,14,BOLD,WHITE);
}

static int dock_width(void){return APP_COUNT*DOCK_STEP+36;}
static int dock_left(void){return (sw-dock_width())/2;}
static int dock_center(int id){return dock_left()+12+DOCK_STEP*id+DOCK_STEP/2+(id==SETTINGS?12:0);}
static bool in_dock(int x,int y){return inside(x,y,dock_left(),sh-100,dock_width(),DOCK_H);}
static int dock_index(int x,int y){
    if(!in_dock(x,y))return -1;
    for(int i=0;i<APP_COUNT;i++)if(abs(dock_center(i)-x)<DOCK_STEP/2)return i;
    return -1;
}
static void dock_step(u32 now){
    u32 elapsed=now-lift_time;
    if(elapsed<12)return;
    int step=min(128,(int)min(elapsed,64)*3);
    lift_time=now;
    int hot=shell.popup?-1:dock_hover;
    bool tip=hot>=0&&now-hover_time>=220;
    bool change=tip!=tip_visible;
    tip_visible=tip;
    for(int i=0;i<APP_COUNT;i++){
        int p=clamp(lift[i]+(i==hot?step:-step),0,256);
        if(p!=lift[i]){lift[i]=p;change=true;}
    }
    if(change)invalidate(dock_left()-20,sh-155,dock_width()+40,155);
}
static void draw_dock(void){
    int x=dock_left(),w=dock_width(),y=sh-100;
    if(!damaged(x-24,y-55,w+48,155))return;
    shade(x,y,w,DOCK_H,24,20,5,0x030517,134);
    roundblend(x,y,w,DOCK_H,24,0x25304f,183);
    outline(x,y,w,DOCK_H,24,0x626c8b);
    blend(dock_center(SETTINGS)-41,y+16,1,52,0xffffff,63);
    for(int i=0;i<APP_COUNT;i++){
        int cx=dock_center(i);
        bool hot=dock_hover==i&&!shell.popup;
        int p=lift[i];
        int height=(p*(512-p)+4096)>>13;
        int size=60+height,iy=y+9-height;
        shade(cx-24,iy+4,48,52,12,8,3,0x080c22,138);
        app_icon(i,cx-size/2,iy,size);
        if(windows[i].running){
            if(i==active_app())roundrect(cx-7,y+73,14,4,2,0xa4e1ff);
            else disc(cx,y+75,2,0xe7eaff);
        }
        if(hot&&tip_visible){
            const char *s=app_name(i);
            int width=measure(s,14,BOLD)+26;
            shade(cx-width/2,y-43,width,30,9,8,2,0x05081e,78);
            roundblend(cx-width/2,y-43,width,30,9,0x101930,242);
            outline(cx-width/2,y-43,width,30,9,0x4a5470);
            text_center(cx,y-35,s,14,BOLD,WHITE);
        }
    }
}

/* Wind and light. Keep movement in small patches of wallpaper and let
   the animation sleep entirely while an app or menu is on screen. */
static void sky_step(u32 now){
    if(shell.count||shell.popup||entering){sky_last=now;return;}
    int dt=(int)(now-sky_last);
    if(dt<(sky_age<1300?32:88))return;
    sky_last=now;
    int previous=sky_age;
    sky_age=(sky_age+min(dt,100))%12900;
    if(sky_age<1300||previous<1300)
        invalidate(sw*408/1280,24,sw*598/1280,245);
    else invalidate(570*sw/1280,532*sh/800,196,132);
}
static void sky_detail(void){
    if(sky_age<1300){
        int frame=sky_age;
        int delta=(frame-450)*285/1000;
        int x=(672-delta)*sw/1280-12,y=(138+delta*72/140)*sh/800-82;
        int a=clamp(min(frame*2,(1299-frame)*255/470),0,255);
        if(damaged(x,y,164,96))sprite(x,y,164,96,art_meteor,a);
    }
    if(!damaged(570*sw/1280,532*sh/800,196,132))return;
    u32 tint=shell.scene==0?0xfff2b8:0xe6faff;
    int t=max(0,(int)sky_age-1300);
    for(int i=0;i<26;i++){
        int phase=(t*2+i*179)%2900;
        int y=540+(i*i*31+i*57)%102;
        int u=665+(i*31%11-5)*(y-495)/12;
        int x=u+(phase-1450)/90;
        int scale=1450-abs(phase-1450);
        int w=2+scale/130;
        int alpha=(105-y+540)*scale/1230;
        blend(x*sw/1280-w/2,y*sh/800,w,1,tint,alpha);
    }
}
static void compose(void){
    int l=left,t=top,w=right-l,h=bottom-t;
    clip_push(l,t,w,h);
    blit(0,0,sw,sh,backdrop,sw);
    sky_detail();
    draw_widget();
    draw_shortcuts();
    draw_windows();
    draw_bar();
    draw_dock();
    if(shell.popup!=POP_NONE)draw_popup();
    if(*notice&&damaged(0,BAR_H,sw,86)){
        int width=measure(notice,15,BOLD)+42;
        int x=(sw-width)/2,y=BAR_H+14;
        shade(x,y,width,40,14,14,3,0x0b0d2f,90);
        roundrect(x,y,width,40,14,0x14213b);
        outline(x,y,width,40,14,0x49628a);
        text_center(sw/2,y+12,notice,15,BOLD,WHITE);
    }
    clip_pop();
    if(entering){fade_end(160);entering=false;}
    else present(l,t,w,h);
    left=sw;top=sh;right=bottom=0;
    motion=true;
}
static void update_hover(void){
    int x=shell.x,y=shell.y;
    bool grabbed=pointer_grabbed();
    int dock=grabbed?-1:dock_index(x,y);
    int app=grabbed||in_dock(x,y)||y<BAR_H?-1:window_at(x,y);
    int sc=grabbed||app>=0?-1:shortcut_at(x,y);
    int bar=grabbed?0:bar_item(x,y);
    if(shell.hovered!=app)window_leave(shell.hovered);
    if(dock_hover!=dock){
        invalidate(dock_left()-20,sh-155,dock_width()+40,155);
        hover_time=millis();tip_visible=false;
    }
    if(shortcut_hover!=sc)invalidate(sw-120,50,120,200);
    if(top_hover!=bar)invalidate(0,0,sw,BAR_H);
    shell.hovered=app;dock_hover=dock;shortcut_hover=sc;top_hover=bar;
}
static void desktop_pointer(int type,int button,int wheel){
    Input e={.type=type,.x=shell.x,.y=shell.y,.button=button,.buttons=shell.buttons,.wheel=wheel,.mods=shell.mods};
    if(pointer_grabbed()){window_pointer(&e);return;}
    if(shell.popup){popup_event(&e);return;}
    if(e.y<BAR_H){
        if(type==APP_DOWN&&button==1){
            if(top_hover==99){sound_enable(!sound_enabled());preferences_save();sound_click();}
            else if(top_hover)set_popup(top_hover);
        }
        return;
    }
    if(in_dock(e.x,e.y)){
        int app=dock_index(e.x,e.y);
        if(type==APP_DOWN&&button==1&&app>=0){
            if(app==active_app())minimize(app);else open_app(app);
        }
        return;
    }
    if(window_at(e.x,e.y)>=0){window_pointer(&e);return;}
    if(type!=APP_DOWN)return;
    if(button==2){set_popup(POP_CONTEXT);return;}
    if(button==1){
        if(shortcut_hover==0)open_app(FILES);
        if(shortcut_hover==1)open_file(fs_find("Welcome.txt"));
    }
}
static void mouse_event(const Event *p){
    if(p->dx||p->dy){
        shell.x=clamp(shell.x+p->dx,0,sw-1);
        shell.y=clamp(shell.y+p->dy,0,sh-1);
        motion=true;
        update_hover();
        desktop_pointer(APP_MOVE,0,0);
    }
    int changes=shell.buttons^p->buttons;
    shell.buttons=p->buttons;
    for(int bit=1;bit<=4;bit*=2)if(changes&bit){
        bool down=p->buttons&bit;
        if(down)sound_click();
        update_hover();
        desktop_pointer(down?APP_DOWN:APP_UP,bit,0);
    }
    if(p->wheel)desktop_pointer(APP_SCROLL,0,p->wheel);
}
static void key_event(const Event *p){
    Input e={.type=p->type,.key=p->key,.ch=p->ch,.mods=p->mods};
    int key=e.key;
    if(key==0x9c)e.key=key=KEY_ENTER;
    if(key==0x1d||key==0x9d||key==0x2a||key==0x36||key==0x38||key==0xb8)return;
    if(e.type==EV_KEY){
        int ch=e.ch>='A'&&e.ch<='Z'?e.ch+32:e.ch;
        if(key==0xdb||key==0xdc||((e.mods&MOD_CTRL)&&key==KEY_SPACE)){
            set_popup(shell.popup==POP_SEARCH?POP_NONE:POP_SEARCH);return;
        }
        if(e.mods&MOD_ALT){
            set_popup(POP_NONE);
            if(key>=2&&key<APP_COUNT+2)open_app(key-2);
            else if(key==KEY_TAB)cycle((e.mods&MOD_SHIFT)?-1:1);
            else if(key==KEY_F4)close_app(active_app());
            else if(key==KEY_ENTER)zoom(active_app());
            else if(ch=='d')show_desktop();
            else if(ch=='t')open_app(TERMINAL);
            else if(ch=='m')minimize(active_app());
            return;
        }
        if(key==KEY_F1){open_help();return;}
        if(shell.popup){popup_event(&e);return;}
        if(active_app()<0){
            if(key==KEY_ENTER||ch=='t')open_app(TERMINAL);
            else if(key==KEY_TAB)cycle(1);
            else if(ch>=' '){set_popup(POP_SEARCH);popup_event(&e);}
            return;
        }
    }
    if(!shell.popup||e.type==EV_UP)window_key(&e);
}
void desktop_init(void){
    shell.x=sw/2+74;shell.y=sh/2+34;
    shell.hovered=-1;
    int m[]={0,7,109,171,256,316};
    memcpy(shell.menu_x,m,sizeof m);
    read_rtc(&shell.date);
    preferences_load();
    wallpaper_prepare();
    update_extras();
    update_hover();
    motion=true;
}
void desktop_step(void){
    Event ev;
    int processed=0;
    while(processed<128&&poll_event(&ev)){
        ++processed;
        shell.mods=ev.mods;
        if(ev.type==EV_MOUSE)mouse_event(&ev);
        else key_event(&ev);
    }
    u32 now=millis();
    if(processed){update_extras();update_hover();}
    dock_step(now);
    sky_step(now);
    if(now-last_time>=500){
        last_time=now;
        DateTime d;read_rtc(&d);
        if(d.minute!=shell.date.minute||d.hour!=shell.date.hour)invalidate_all();
        shell.date=d;
    }
    if(*notice&&(i32)(now-notice_until)>=0){
        notice[0]=0;invalidate(0,BAR_H,sw,86);
    }
    tick_windows(now);
    if(right>left&&bottom>top)compose();
    if(motion){cursor_update(shell.x,shell.y);motion=false;}
}
