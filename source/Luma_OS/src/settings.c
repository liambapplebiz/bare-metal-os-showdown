#include "shell.h"

enum { PANE_W=566, PANE_H=414 };
static int page,topic;
static const char *const categories[]={"Desktop","System","Guide"};
static const char *const options[]={"Desktop clock","Desktop shortcuts","24-hour time","PC speaker"};
static const char *const topics[]={"Workspace","Files & Notes","Sketch","Terminal","Orbit","Breaker"};
typedef struct {const char *title,*body[9];int app;} Lesson;
static const Lesson lessons[]={
    {"Your workspace",{
        "Click a dock icon to open or hide its window.",
        "Drag a title bar to move a window. Double-click",
        "it to zoom or restore the window.",
        "",
        "Ctrl+Space    Search apps and files",
        "Alt+Tab          Switch apps",
        "Alt+D               Show or restore the desktop",
        "Alt+F4            Close the active window",
        "Alt+1 to 8        Launch by dock position"},-1},
    {"Files and notes",{
        "Double-click a file to open it. Press F2 to",
        "rename it, or Delete to remove it.",
        "",
        "In Notes, type to edit and drag to select.",
        "Ctrl+N          New note",
        "Ctrl+S           Save changes",
        "Ctrl+Shift+S    Save as a new file",
        "Ctrl+Z / Y     Undo / redo",
        "Ctrl+C / V     Copy / paste"},FILES},
    {"Make a drawing",{
        "Pick a color and stroke size below the canvas.",
        "Drag with the left button to draw. Right-click",
        "to sample the color under your pointer.",
        "",
        "P / E / F        Pencil / eraser / fill",
        "L / B / I         Line / box / color picker",
        "Ctrl+Z / Y     Undo / redo",
        "Ctrl+S           Save your drawing",
        "Ctrl+O          Open a drawing"},SKETCH},
    {"Luma Shell",{
        "Run a command with Enter. Use Tab to complete",
        "a name, Up to recall a line and Ctrl+L to clear.",
        "",
        "help                     List commands",
        "fetch                   Show hardware details",
        "ls                          List your files",
        "cat Welcome.txt    Read a note",
        "calc (6+2)*9         Evaluate a formula",
        "open Orbit            Launch an app"},TERMINAL},
    {"Explore in 3D",{
        "Orbit draws each model from triangles in real",
        "time. Drag to rotate it. Scroll to zoom.",
        "",
        "Space             Pause or resume",
        "W                    Toggle the wireframe",
        "1 to 4               Choose a model",
        "Arrow keys     Rotate by a small step",
        "+ / -                Zoom in or out",
        "R                      Reset the camera"},ORBIT},
    {"Break the bricks",{
        "Launch the ball and keep it in play. Clear four",
        "levels before you lose all three lives.",
        "",
        "Mouse or arrow keys move your paddle.",
        "Click or press Space to launch.",
        "P pauses play and R starts a fresh game.",
        "",
        "Catch a teal pickup to extend your paddle.",
        "A gold pickup lets the ball pass through bricks."},BREAKER}
};
void settings_page(int n){page=clamp(n,0,2);if(n==PAGE_GUIDE)topic=0;redraw();}
static bool check(int i){
    switch(i){
    case 0:return shell.widget;
    case 1:return shell.shortcuts;
    case 2:return shell.clock24;
    default:return sound_enabled();
    }
}
static void toggle(int i){
    switch(i){
    case 0:shell.widget=!shell.widget;break;
    case 1:shell.shortcuts=!shell.shortcuts;break;
    case 2:shell.clock24=!shell.clock24;break;
    case 3:sound_enable(!sound_enabled());if(sound_enabled())sound_boot();break;
    }
    preferences_save();
}
static void draw_switch(int x,int y,bool active,bool hot){
    roundrect(x,y,38,22,11,active?(hot?0x4080ff:BLUE):hot?0xa6b7cf:0xb7c5d9);
    disc(x+(active?27:11),y+11,8,WHITE);
}
static void appearance(int l,int t){
    text(l+5,t+58,"Wallpaper",18,BOLD,INK);
    for(int i=0;i<3;i++){
        int x=l+5+i*190,y=t+89;
        bool on=i==shell.scene;
        if(on||hover(x,y,176,136))
            roundrect(x-4,y-4,184,118,13,on?BLUE:0xccd9ef);
        roundrect(x-2,y-2,180,114,11,PAPER);
        frame_mask(x,y,176,110,9,true);
        wall_preview(x,y,176,110,i);
        frame_mask(x,y,176,110,9,false);
        if(on){
            disc(x+159,y+93,11,WHITE);disc(x+159,y+93,9,BLUE);
            line(x+155,y+93,x+158,y+96,2,WHITE);line(x+158,y+96,x+163,y+90,2,WHITE);
        }
        text_center(x+88,y+120,scenes[i],14,on?BOLD:REG,on?BLUE:SUB);
    }
    int y=t+235;
    roundrect(l+4,y,558,172,13,WHITE);outline(l+4,y,558,172,13,RULE);
    for(int i=0;i<4;i++){
        int z=y+43*i;
        if(i)rect(l+20,z,526,1,0xe7ecf4);
        text(l+20,z+14,options[i],15,REG,INK);
        draw_switch(l+506,z+11,check(i),hover(l+4,z,558,43));
    }
}
static void about(int l,int t){
    image(l+14,t+59,94,94,art_mark,132,132,true);
    text(l+124,t+72,"Luma OS",32,BOLD,INK);
    text(l+124,t+115,"Version 1.0   /   GPT-6.3 Astra",16,REG,SUB);
    char memory[48],display[55];
    strfmt(memory,sizeof memory,"%u MiB usable RAM",memory_mb());
    strfmt(display,sizeof display,"%d x %d   /   32-bit VESA framebuffer",sw,sh);
    const char *labels[]={"Processor","Architecture","Memory","Display","Storage","Input"};
    const char *values[]={cpu_name(),"x86   /   32-bit protected mode",memory,display,
        fs_persistent()?"IDE   /   8 MiB LumaFS volume":"Memory only",
        mouse_ready()?"PS/2 keyboard and mouse":"PS/2 keyboard"};
    roundrect(l+4,t+161,558,246,13,WHITE);
    outline(l+4,t+161,558,246,13,RULE);
    for(int i=0;i<6;i++){
        int y=t+161+41*i;
        if(i)rect(l+20,y,526,1,0xe7ecf4);
        text(l+22,y+13,labels[i],15,BOLD,SUB);
        text(l+165,y+13,values[i],15,REG,INK);
    }
}
static void guide(int l,int t){
    roundrect(l+4,t+66,149,341,13,0xeaf0fa);
    for(int i=0;i<ARRAY_LEN(topics);i++){
        int y=t+76+i*42;
        if(topic==i||hover(l+12,y,133,38))
            roundrect(l+12,y,133,38,9,topic==i?0xd8e6ff:0xe0e8f7);
        text(l+22,y+11,topics[i],15,i==topic?BOLD:REG,topic==i?0x265bc5:INK);
    }
    const Lesson *lesson=&lessons[topic];
    int x=l+176;
    text(x,t+78,lesson->title,22,BOLD,INK);
    for(int i=0;i<9;i++)text(x,t+123+25*i,lesson->body[i],15,REG,INK);
    if(lesson->app>=0){
        char caption[34];strfmt(caption,sizeof caption,"Open %s",app_name(lesson->app));
        button(x,t+365,158,34,caption,true,false);
    }else button(x,t+365,148,34,"Search apps",true,false);
}
void settings_draw(int w,int h){
    rect(0,0,w,h,PAPER);
    int l=(w-PANE_W)/2,t=(h-PANE_H)/2;
    roundrect(l+72,t+5,422,40,12,0xe5ebf5);
    for(int i=0;i<3;i++){
        int x=l+76+i*138;
        if(i==page||hover(x,t+9,138,32))
            roundrect(x,t+9,138,32,9,i==page?WHITE:0xeff3fa);
        text_center(x+69,t+17,categories[i],15,BOLD,i==page?BLUE:SUB);
    }
    if(page==PAGE_APPEARANCE)appearance(l,t);
    if(page==PAGE_ABOUT)about(l,t);
    if(page==PAGE_GUIDE)guide(l,t);
}
void settings_event(const Input *e,int w,int h){
    int x=e->x-(w-PANE_W)/2,y=e->y-(h-PANE_H)/2;
    if(e->type==EV_KEY){
        if(e->key==KEY_LEFT)page=(page+2)%3;
        if(e->key==KEY_RIGHT||e->key==KEY_TAB)page=(page+1)%3;
        if(page==PAGE_APPEARANCE&&e->ch>='1'&&e->ch<='3')set_wallpaper(e->ch-'1');
        if(page==PAGE_GUIDE){
            if(e->key==KEY_UP)topic=max(0,topic-1);
            if(e->key==KEY_DOWN)topic=min(ARRAY_LEN(topics)-1,topic+1);
            if(e->key==KEY_ENTER){
                if(lessons[topic].app>=0)open_app(lessons[topic].app);
                else set_popup(POP_SEARCH);
            }
        }
        return;
    }
    if(e->type!=APP_DOWN||e->button!=1)return;
    if(inside(x,y,76,9,414,32)){page=(x-76)/138;return;}
    if(page==PAGE_APPEARANCE){
        for(int i=0;i<3;i++)if(inside(x,y,5+190*i,89,176,136))set_wallpaper(i);
        if(inside(x,y,4,235,558,172))toggle((y-235)/43);
    }
    if(page==PAGE_GUIDE){
        if(inside(x,y,12,76,133,42*ARRAY_LEN(topics)))topic=(y-76)/42;
        if(inside(x,y,176,365,lessons[topic].app<0?148:158,34)){
            if(lessons[topic].app>=0)open_app(lessons[topic].app);
            else set_popup(POP_SEARCH);
        }
    }
}
void settings_tick(u32 now,bool active){(void)now;(void)active;}
