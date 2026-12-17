#include "shell.h"

enum {
    DO_ABOUT,DO_SETTINGS,DO_GUIDE,DO_SHORTCUTS,DO_DESKTOP,DO_REBOOT,DO_OFF,
    DO_HIDE,DO_ZOOM,DO_CLOSE,DO_CYCLE,DO_SEARCH,DO_NOTE,DO_DRAW,DO_SOUND,DO_CLOCK,
    DO_24,DO_OPEN=100,DO_FILE=200
};
typedef struct {
    const char *label;
    char key[20];
    int action,icon;
    bool separator,disabled;
} Item;
static Item items[APP_COUNT+FS_COUNT+12];
static int n,focus,first,x,y,w,h;
static int year,month;
static char query[38];

static void add(const char *label,const char *key,int action,int icon,bool rule,bool off){
    Item *p=items+n++;
    p->label=label;copystr(p->key,key,sizeof p->key);
    p->action=action;p->icon=icon;p->separator=rule;p->disabled=off;
}
static void list_apps(void){
    for(int i=0;i<APP_COUNT;i++){
        char key[12];strfmt(key,sizeof key,"Alt+%d",i+1);
        add(app_name(i),key,DO_OPEN+i,i,false,false);
    }
}
static void menu(int type){
    int id=active_app();
    n=0;focus=-1;first=0;
    x=type>=POP_LUMA&&type<=POP_HELP?shell.menu_x[type]:sw-276;
    y=BAR_H+5;w=256;
    switch(type){
    case POP_LUMA:
        add("About Luma","",DO_ABOUT,-1,false,false);
        add("Settings","",DO_SETTINGS,-1,false,false);
        add("Show desktop","Alt+D",DO_DESKTOP,-1,true,false);
        add("Restart...","",DO_REBOOT,-1,true,false);
        add("Shut down...","",DO_OFF,-1,false,false);
        break;
    case POP_APPS:
        list_apps();add("Search","Ctrl+Space",DO_SEARCH,-1,true,false);break;
    case POP_WINDOW:
        w=267;
        add("Minimize","Alt+M",DO_HIDE,-1,false,id<0);
        add(id>=0&&windows[id].zoom?"Restore size":"Zoom","Alt+Enter",DO_ZOOM,-1,false,id<0);
        add("Close","Alt+F4",DO_CLOSE,-1,false,id<0);
        add("Switch window","Alt+Tab",DO_CYCLE,-1,true,false);
        add("Show desktop","Alt+D",DO_DESKTOP,-1,false,false);
        for(int i=0,k=0;i<APP_COUNT;i++)if(windows[i].running){
            add(app_name(i),i==id?"Active":windows[i].hidden?"Hidden":"",DO_OPEN+i,i,k++==0,false);
        }
        break;
    case POP_HELP:
        add("Desktop guide","F1",DO_GUIDE,-1,false,false);
        add("Keyboard shortcuts","",DO_SHORTCUTS,-1,false,false);
        add("About Luma","",DO_ABOUT,-1,true,false);
        break;
    case POP_CONTROLS:
        add("PC speaker",sound_enabled()?"On":"Off",DO_SOUND,-1,false,false);
        add("Desktop clock",shell.widget?"On":"Off",DO_CLOCK,-1,false,false);
        add("24-hour time",shell.clock24?"On":"Off",DO_24,-1,false,false);
        add("Settings","",DO_SETTINGS,SETTINGS,true,false);break;
    case POP_CONTEXT:
        add("New note","",DO_NOTE,NOTES,false,false);
        add("New drawing","",DO_DRAW,SKETCH,false,false);
        add("Change wallpaper","",DO_SETTINGS,-1,true,false);
        add(shell.widget?"Hide clock":"Show clock","",DO_CLOCK,-1,false,false);
        add("About Luma","",DO_ABOUT,-1,true,false);
        break;
    }
    h=n*36+16;
    for(int i=0;i<n;i++)if(items[i].separator)h+=9;
    if(type==POP_CONTEXT){x=min(shell.x,sw-w-10);y=min(shell.y,sh-h-12);}
}
static int item_y(int i){
    int cy=y+8+i*36;
    for(int k=0;k<=i;k++)if(items[k].separator)cy+=9;
    return cy;
}
static int row_at(int px,int py){
    if(px<x+7||px>=x+w-7)return -1;
    for(int i=0;i<n;i++)if(!items[i].disabled&&py>=item_y(i)&&py<item_y(i)+36)return i;
    return -1;
}
static void activate(int action){
    int id=active_app();
    set_popup(POP_NONE);
    if(action>=DO_FILE){open_file(action-DO_FILE);return;}
    if(action>=DO_OPEN){open_app(action-DO_OPEN);return;}
    switch(action){
    case DO_ABOUT:show_page(PAGE_ABOUT);break;
    case DO_SETTINGS:show_page(PAGE_APPEARANCE);break;
    case DO_GUIDE:open_help();break;
    case DO_SHORTCUTS:{
        int s=fs_find("Shortcuts.txt");if(s>=0)open_file(s);else open_help();
        break;
    }
    case DO_DESKTOP:show_desktop();break;
    case DO_REBOOT:set_popup(POP_RESTART);break;
    case DO_OFF:set_popup(POP_OFF);break;
    case DO_HIDE:minimize(id);break;
    case DO_ZOOM:zoom(id);break;
    case DO_CLOSE:close_app(id);break;
    case DO_CYCLE:cycle(1);break;
    case DO_SEARCH:set_popup(POP_SEARCH);break;
    case DO_NOTE:open_app(NOTES);notes_open(-1);break;
    case DO_DRAW:open_app(SKETCH);sketch_open(-1);break;
    case DO_SOUND:sound_enable(!sound_enabled());sound_click();preferences_save();break;
    case DO_CLOCK:shell.widget=!shell.widget;preferences_save();break;
    case DO_24:shell.clock24=!shell.clock24;preferences_save();break;
    }
}
static void search(void){
    n=0;
    for(int i=0;i<APP_COUNT;i++){
        const char *s=app_name(i);
        if(find_part(s,query)>=0)add(s,"Application",DO_OPEN+i,i,false,false);
    }
    for(int i=0;i<FS_COUNT;i++){
        const char *s=fs_name(i);
        if(!s||*s=='.'||find_part(s,query)<0)continue;
        bool pix=file_is_pixel(i);
        add(s,pix?"Drawing":"Text file",DO_FILE+i,pix?SKETCH:8,false,false);
    }
    focus=n?0:-1;first=0;
    w=510;h=83+45*clamp(n,1,8);x=(sw-w)/2;y=sh/6;
}
void set_popup(int type){
    if(type==POP_NONE&&!shell.popup)return;
    shell.popup=type;
    focus=-1;n=first=0;
    if(type==POP_SEARCH){query[0]=0;search();}
    else if(type==POP_CALENDAR){
        year=shell.date.year;month=shell.date.month;
        w=306;h=344;x=sw-w-10;y=BAR_H+6;
    }else if(type==POP_OFF||type==POP_RESTART){
        w=410;h=180;x=(sw-w)/2;y=(sh-h)/2;
    }else if(type!=POP_NONE)menu(type);
    invalidate_all();
}
static void popup_surface(void){
    shade(x,y,w,h,15,24,7,0x010920,129);
    roundblend(x,y,w,h,15,0x141e37,249);
    outline(x,y,w,h,15,0x465878);
}
static void draw_menu(void){
    popup_surface();
    for(int i=0;i<n;i++){
        Item *p=items+i;
        int t=item_y(i);bool on=i==focus;
        if(p->separator)rect(x+15,t-5,w-30,1,0x34425c);
        if(on)roundrect(x+7,t+1,w-14,34,8,BLUE);
        if(p->icon>=0)app_icon(p->icon,x+14,t+5,26);
        text(x+(p->icon>=0?50:19),t+10,p->label,15,REG,p->disabled?0x69778e:WHITE);
        text_right(x+w-20,t+11,p->key,13,REG,p->disabled?0x5f708f:on?WHITE:MUTED);
    }
}
static void draw_search(void){
    blend(0,0,sw,sh,0x060e24,56);
    popup_surface();
    draw_search_icon(x+31,y+31,SKY);
    clip_push(x+53,y+12,w-121,39);
    int tw=measure(query,20,REG),start=x+54;
    if(tw>w-134)start-=tw-(w-134);
    if(!*query)text(x+54,y+21,"Search apps and files",20,REG,MUTED);
    else text(start,y+21,query,20,REG,WHITE);
    rect(start+tw,y+21,2,21,SKY);
    clip_pop();
    outline(x+w-55,y+20,38,23,6,0x53617a);
    text_center(x+w-36,y+25,"Esc",13,REG,MUTED);
    rect(x+1,y+60,w-2,1,0x3a475f);
    if(!n)text_center(x+w/2,y+84,"No matching apps or files",16,REG,MUTED);
    for(int i=first;i<n&&i<first+8;i++){
        int t=y+70+(i-first)*45;
        if(focus==i)roundrect(x+10,t,w-20,44,9,BLUE);
        app_icon(items[i].icon,x+19,t+5,34);
        clip_push(x+65,t,w-196,44);
        text(x+65,t+14,items[i].label,16,BOLD,WHITE);clip_pop();
        text_right(x+w-28,t+15,items[i].key,14,REG,focus==i?WHITE:MUTED);
    }
    if(n>8)roundrect(x+w-7,y+70+first*360/n,3,8*360/n,1,0x7486a9);
}
static void nav_month(int d){
    month+=d;
    if(month<1){month=12;--year;}if(month>12){month=1;year++;}
    year=clamp(year,1,9999);
}
static void draw_calendar(void){
    static const int shift[]={0,3,2,5,0,3,5,1,4,6,2,4};
    static const int days[]={31,28,31,30,31,30,31,31,30,31,30,31};
    int z=year-(month<3);
    int day0=(z+z/4-z/100+z/400+shift[month-1]+1)%7;
    int days_in_month=days[month-1]+(month==2&&year%4==0&&(year%100!=0||year%400==0));
    popup_surface();
    char label[44];strfmt(label,44,"%s %d",months[month-1],year);
    text(x+21,y+19,label,18,BOLD,WHITE);
    for(int i=0;i<2;i++){
        int a=x+w-70+i*36;
        if(inside(shell.x,shell.y,a-15,y+13,30,30))roundrect(a-15,y+13,30,30,8,0x304361);
        draw_chevron(a,y+28,i?1:-1,WHITE);
    }
    for(int i=0;i<7;i++){
        strfmt(label,44,"%c%c",weekdays[i][0],weekdays[i][1]);
        text_center(x+39+38*i,y+63,label,13,BOLD,MUTED);
    }
    for(int day=1;day<=days_in_month;day++){
        int f=day+day0-1,cx=x+39+38*(f%7),cy=y+104+33*(f/7);
        if(month==shell.date.month&&year==shell.date.year&&day==shell.date.day)disc(cx,cy,15,BLUE);
        strfmt(label,44,"%d",day);
        text_center(cx,cy-7,label,14,REG,WHITE);
    }
    rect(x+18,y+h-53,w-36,1,0x334463);
    text(x+22,y+h-34,"Today",15,BOLD,SKY);
    format_date(label,sizeof label,true);
    text_right(x+w-22,y+h-34,label,15,REG,WHITE);
}
static void draw_power(void){
    bool off=shell.popup==POP_OFF;
    blend(0,0,sw,sh,0x030b22,102);
    popup_surface();
    text(x+22,y+23,off?"Shut down Luma?":"Restart Luma?",22,BOLD,WHITE);
    text(x+22,y+67,"Unsaved changes will be lost.",16,REG,MUTED);
    bool cancel=inside(shell.x,shell.y,x+w-244,y+122,95,36);
    roundrect(x+w-244,y+122,95,36,9,cancel?0x455975:0x293953);
    text_center(x+w-197,y+132,"Cancel",15,BOLD,WHITE);
    bool hot=inside(shell.x,shell.y,x+w-137,y+122,115,36);
    roundrect(x+w-137,y+122,115,36,9,hot?0xf75360:0xe33e53);
    text_center(x+w-80,y+132,off?"Shut down":"Restart",15,BOLD,WHITE);
}
void draw_popup(void){
    switch(shell.popup){
    case POP_SEARCH:draw_search();break;
    case POP_CALENDAR:draw_calendar();break;
    case POP_RESTART:case POP_OFF:draw_power();break;
    default:draw_menu();
    }
}

static void search_input(const Input *e){
    if(e->type==EV_KEY){
        int l=strlen(query);
        if(e->key==KEY_ENTER&&focus>=0){activate(items[focus].action);return;}
        if(e->key==KEY_BACKSPACE&&l){query[l-1]=0;search();}
        else if(e->ch>=32&&e->ch<=126&&l<36){
            query[l]=e->ch;query[l+1]=0;search();
        }else if(n&&(e->key==KEY_DOWN||e->key==KEY_TAB))focus=(focus+1)%n;
        else if(n&&e->key==KEY_UP)focus=(focus+n-1)%n;
        invalidate_all();
    }else if(e->type==APP_SCROLL&&n){
        focus=clamp(focus-e->wheel,0,n-1);
    }else if(e->type==APP_MOVE||e->type==APP_DOWN){
        if(inside(e->x,e->y,x+10,y+70,w-20,45*min(8,n))){
            focus=first+(e->y-y-70)/45;
            if(e->type==APP_DOWN)activate(items[focus].action);
        }else if(e->type==APP_DOWN&&inside(e->x,e->y,x+w-55,y+20,38,23))set_popup(POP_NONE);
    }
    if(focus>=0)first=clamp(first,max(0,focus-7),focus);
}
void popup_event(const Input *e){
    if(e->type==APP_UP||e->type==EV_UP)return;
    if(e->type==APP_DOWN&&e->button!=1){set_popup(POP_NONE);return;}
    if(e->type==EV_KEY&&e->key==KEY_ESC){set_popup(POP_NONE);return;}
    int mode=shell.popup;
    bool key=e->type==EV_KEY,down=e->type==APP_DOWN;
    if(down&&!inside(e->x,e->y,x,y,w,h)){
        int next=POP_NONE;
        if(e->y<BAR_H)for(int i=1;i<=4;i++)
            if(e->x>=shell.menu_x[i]&&e->x<shell.menu_x[i+1]&&mode!=i)next=i;
        set_popup(next);
        return;
    }
    if(mode==POP_SEARCH)search_input(e);
    else if(mode==POP_CALENDAR){
        if(e->type==APP_SCROLL)nav_month(e->wheel>0?-1:1);
        if((down&&inside(e->x,e->y,x+w-85,y+13,30,30))||(key&&e->key==KEY_LEFT))nav_month(-1);
        if((down&&inside(e->x,e->y,x+w-49,y+13,30,30))||(key&&e->key==KEY_RIGHT))nav_month(1);
        if((down&&e->y>=y+h-53)||(key&&e->key==KEY_HOME)){
            year=shell.date.year;month=shell.date.month;
        }
    }else if(mode==POP_RESTART||mode==POP_OFF){
        if(down&&inside(e->x,e->y,x+w-244,y+122,95,36))set_popup(POP_NONE);
        if((down&&inside(e->x,e->y,x+w-137,y+122,115,36))||(key&&e->key==KEY_ENTER)){
            if(mode==POP_RESTART)hw_reboot();else hw_poweroff();
            set_popup(POP_NONE);
            toast("Power off is unavailable");
        }
    }else{
        if(key&&e->key==KEY_ENTER&&focus>=0){activate(items[focus].action);return;}
        if(key&&(e->key==KEY_UP||e->key==KEY_DOWN||e->key==KEY_TAB)){
            int d=e->key==KEY_UP?-1:1;
            if(focus<0&&d<0)focus=0;
            for(int i=0;i<n;i++){
                focus=(focus+d+n)%n;
                if(!items[focus].disabled)break;
            }
        }else if(key&&mode<=POP_HELP&&(e->key==KEY_LEFT||e->key==KEY_RIGHT)){
            set_popup(1+(mode+(e->key==KEY_LEFT?2:0))%4);
        }else if(!key){
            if(mode<=POP_HELP&&e->y<BAR_H){
                for(int i=1;i<=4;i++)if(e->x>=shell.menu_x[i]&&e->x<shell.menu_x[i+1]&&mode!=i){
                    set_popup(i);return;
                }
            }
            focus=row_at(e->x,e->y);
            if(down&&focus>=0){activate(items[focus].action);return;}
        }
    }
    if(mode==shell.popup)invalidate(x,y,w,h);
}
