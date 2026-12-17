#include "ui.h"
#include "fs.h"

extern void desktop_init(void);
extern void desktop_step(void);
extern const u8 __end[];
static u32 physical_mib;
static char cpu[49];
static bool can_draw;
static u32 video_base;

u32 memory_mb(void){return physical_mib;}
const char *cpu_name(void){return cpu;}

const BiosRegion *memory_map(u32 *count){
    u32 n=*(const u32*)0x4ffc;
    *count=n>128?128:n;
    return (const BiosRegion*)0x5400;
}
static void machine_info(void) {
    u32 total=0,n;
    const BiosRegion *map=memory_map(&n);
    for(u32 i=0;i<n;i++)if(map[i].kind==1&&map[i].base<0x100000000ull)
        total+=(u32)map[i].length;
    physical_mib=(total+0x80000)>>20;
    if(!physical_mib)physical_mib=1;
    u32 a,b,c,d;
    __asm__ volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(0x80000000u));
    if(a>=0x80000004u){
        for(u32 i=0;i<3;i++){
            u32 *out=(u32*)&cpu[16*i];
            __asm__ volatile("cpuid":"=a"(out[0]),"=b"(out[1]),"=c"(out[2]),"=d"(out[3]):"a"(0x80000002u+i));
        }
        int trim=0;
        while(cpu[trim]==' ')trim++;
        if(trim)memmove(cpu,cpu+trim,49-trim);
        for(int i=(int)strlen(cpu)-1;i>=0&&cpu[i]==' ';i--)cpu[i]=0;
    }
    if(!*cpu)strcpy(cpu,"x86 processor");
}

__attribute__((noreturn)) void panic(u32 vector,u32 error,u32 eip){
    __asm__ volatile("cli; fninit");
    char reason[128];
    strfmt(reason,sizeof reason,"CPU exception %u   EIP %08X   Error %08X",vector,eip,error);
    debug("PANIC ");debug(reason);debug("\n");
    if(can_draw){
        gfx_init(video_base,*(u16*)0x5210,*(u16*)0x5212,*(u16*)0x5214);
        rect(0,0,sw,sh,NAVY);
        text_center(sw/2,sh/2-64,"Luma stopped",36,BOLD,CORAL);
        text_center(sw/2,sh/2-4,reason,16,MONO,WHITE);
        text_center(sw/2,sh/2+44,"Please restart the machine.",16,REG,MUTED);
        present(0,0,sw,sh);
    }
    for(;;)__asm__ volatile("hlt");
}

static void seed(const char *name,const char *body){
    if(!fs_write(name,body,strlen(body)))debug(fs_error());
}
static void mount(void) {
    fs_init();
    if(fs_fresh()){
        seed("Welcome.txt",
            "Welcome to Luma\n\n"
            "Your desktop is ready. Click an icon in the dock, or press Ctrl+Space and type an app name.\n\n"
            "Try Orbit for a rotating 3D sculpture. Drag to spin it, scroll to zoom, or press W to see the wireframe.\n\n"
            "For a game, open Breaker. Press Space to serve, then move the paddle with your mouse or the arrow keys.\n\n"
            "This is a real note. Make an edit and press Ctrl+S to save it. Open Files to find it again.\n");
        seed("Shortcuts.txt",
            "Desktop shortcuts\n\n"
            "Ctrl+Space     Search apps and files\n"
            "Alt+Tab          Cycle open windows\n"
            "Alt+F4            Close the active window\n"
            "Alt+Enter        Toggle window size\n"
            "Alt+D               Show or restore the desktop\n"
            "Alt+1 to 8        Open an app by dock position\n"
            "F1                    Read the desktop guide\n\n"
            "Double-click a title bar to zoom a window. Click its dock icon to hide it and click again to bring it back.\n\n"
            "In Terminal, try help, fetch, ls, or calc (2+3)*7. Use Up and Down to recall commands.");
        seed("Field notes.txt",
            "Daybreak  /  Lookout 04\n\n"
            "05:12   The first light reaches the eastern ridge.\n"
            "05:24   A pair of swifts crosses the pass.\n"
            "05:38   Mist lifts off the lake. From the tower the islands look like ships at anchor.\n\n"
            "Bring a sketchbook tomorrow.");
    }
    debug(fs_persistent()?"VOLUME persistent\n":"VOLUME RAM\n");
}

static void splash(void){
    int cx=sw/2, cy=sh/2;
    image(0,0,sw,sh,art_day,1280,800,false);
    for(int y=0;y<sh;y++){
        u32 tint=mix(0x0b132c,0x141535,255*y/sh);
        int shade_alpha=225-(abs(sh/2-y)*47/(sh/2));
        blend(0,y,sw,1,tint,shade_alpha);
    }
    glow(cx,cy-77,380,254,0x25274b,305);
    glow(cx,cy-108,223,154,0x4a416f,46);
    image(cx-76,cy-187,152,152,art_mark,132,132,true);
    text_center(cx,cy-18,"Luma",64,BOLD,WHITE);
    int y=sh-91;
    roundblend(cx-88,y,176,36,18,0x435074,93);
    outline(cx-88,y,176,36,18,0x485172);
    image(cx-73,y+6,24,24,art_status+4*576,24,24,true);
    text_center(cx+11,y+10,"GPT-6.3 Astra",16,BOLD,0xf0f3ff);
    roundrect(cx-97,cy+103,194,5,2,0x444762);
    present(0,0,sw,sh);
    debug("SPLASH\n");
}

void kmain(void){
    machine_info();
    char info[192];
    video_base=*(u32*)0x5228;
    int pitch=*(u16*)0x5210;
    gfx_init(video_base,pitch,*(u16*)0x5212,*(u16*)0x5214);
    can_draw=true;
    strfmt(info,sizeof info,"\nLuma OS 1.0    %s   %u MiB\nVBE %dx%dx32 pitch %d address %08X end %08X\n",
           cpu,physical_mib,sw,sh,pitch,video_base,(u32)__end);
    debug(info);
    u32 entries;
    const BiosRegion *map=memory_map(&entries);
    for(u32 i=0;i<entries;i++){
        u64 a=map[i].base,b=a+map[i].length;
        strfmt(info,sizeof info,"E820  %08X%08X..%08X%08X  type %u\n",
               (u32)(a>>32),(u32)a,(u32)(b>>32),(u32)b,map[i].kind);
        debug(info);
    }
    hw_init();
    debug(mouse_ready()?"PS2 mouse OK\n":"PS2 mouse unavailable\n");
    splash();
    u32 start=millis();
    mount();
    desktop_init();
    sound_boot();
    int prev=-1;
    u32 track[194*5];
    save_rect(sw/2-97,sh/2+103,194,5,track);
    for(;;){
        u32 t=millis()-start;
        int p=min(716,(int)t);
        int remaining=(716-p)*(716-p);
        int n=194-(189*remaining)/(716*716);
        if(n!=prev){
            int x=sw/2-97,y=sh/2+103;
            blit(x,y,194,5,track,194);
            for(int i=2;i<n-2;i++)
                rect(x+i,y,1,5,mix(0xff9d79,0xffda9b,i*255/194));
            disc(x+2,y+2,2,0xff9d79);
            disc(x+n-3,y+2,2,mix(0xff9d79,0xffda9b,n*255/194));
            present(x,y,194,5);
            prev=n;
        }
        if(t>=785)break;
        __asm__ volatile("hlt");
    }
    fade_begin();
    desktop_step();
    debug("DESKTOP\n");
    for(;;){
        desktop_step();
        __asm__ volatile("hlt");
    }
}
