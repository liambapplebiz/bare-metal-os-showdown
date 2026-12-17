#include "shell.h"

/* The shell stores output as lines, with tiny style annotations for the
   prompt and information display. Commands read the live drivers and file
   catalog. There is no host I/O or second command interpreter. */
enum { MAX_LINES=512, HISTORY=48, CAP=256, FONT=15, CELL=9, LEADING=21, PAD=18 };
enum { NORMAL, PROMPT, INFO, SWATCHES, HINT };
typedef struct { u32 color; u8 kind,part; char s[156]; } Row;
static Row lines[MAX_LINES];
static int first,count,scroll,cols=56,rows=17;
static int history_count,history_at;
static char history[HISTORY][CAP],draft[CAP],command[CAP];
static int caret,length;
static bool cursor_on=true,focused;
static u32 blink;
static u8 append_data[FS_MAX];
static const char *const commands[]={
    "help","fetch","clear","date","time","uptime","mem","cpu","uname","whoami","pwd",
    "echo","history","calc","ls","cat","touch","write","rm","mv","cp","edit","open",
    "apps","wall","beep","sound","reboot","poweroff","memmap","irq","exit"
};
#define FG 0xDCE8FA
#define SOFT 0x9EAFCC
#define ERROR 0xFF8A87
#define LOG(col,...) do{char info_line[250];strfmt(info_line,sizeof info_line,__VA_ARGS__);output(info_line,col);}while(0)

static Row *get(int i){return &lines[(first+i)%MAX_LINES];}
static Row *new_row(int kind,u32 color){
    if(count==MAX_LINES){--count;first=(first+1)%MAX_LINES;}
    Row *r=get(count++);
    r->color=color;r->kind=kind;r->s[0]=0;r->part=0;
    return r;
}
static void row(int kind,const char *s,u32 color){
    Row *r=new_row(kind,color);copystr(r->s,s,sizeof r->s);
}
static void output(const char *s,u32 color){
    int n=0;
    Row *r=new_row(NORMAL,color);
    for(;*s;s++){
        if(*s=='\r')continue;
        if(*s=='\n'||n>=cols){
            r->s[n]=0;
            r=new_row(NORMAL,color);n=0;
            if(*s=='\n')continue;
        }
        r->s[n++]=*s=='\t'?' ':*s;
    }
    r->s[n]=0;
}
static int file_count(void){
    int n=0;
    for(int i=0;i<FS_COUNT;i++)if(fs_name(i))n++;
    return n;
}
static void fetch(void){
    char b[80];
    u32 seconds=millis()/1000;
    for(int j=0;j<7;j++){
        Row *r=new_row(j==6?SWATCHES:INFO,FG);r->part=j;
        switch(j){
        case 0: strcpy(b,"Luma OS 1.0");break;
        case 1: strcpy(b,"Kernel    x86 / protected mode");break;
        case 2: strfmt(b,sizeof b,"Display   %d x %d / 32-bit",sw,sh);break;
        case 3: strfmt(b,sizeof b,"Memory    %u MiB usable",memory_mb());break;
        case 4: strfmt(b,sizeof b,"Storage   %s",fs_persistent()?"LumaFS / IDE":"LumaFS / RAM");break;
        case 5: strfmt(b,sizeof b,"Uptime    %uh %um %us",seconds/3600,(seconds/60)%60,seconds%60);break;
        default:b[0]=0;
        }
        copystr(r->s,b,sizeof r->s);
    }
    output("",FG);
}

static void help(void){
    row(NORMAL,"Luma Shell  /  Commands",SKY);
    row(NORMAL,"  fetch     System overview",FG);
    row(NORMAL,"  ls, cat, touch, write, cp, mv, rm, pwd",FG);
    row(NORMAL,"  edit [file]      Open Notes",FG);
    row(NORMAL,"  open name        Launch an app or file",FG);
    row(NORMAL,"  apps             List applications",FG);
    row(NORMAL,"  echo text        Use > file or >> file to save",FG);
    row(NORMAL,"  calc (8+4)*3     Evaluate an expression",FG);
    row(NORMAL,"  wall 1|2|3       Change the wallpaper",FG);
    row(NORMAL,"  beep [Hz]        sound on|off",FG);
    row(NORMAL,"  mem, memmap, irq, cpu, uptime, uname, whoami",FG);
    row(NORMAL,"  date, time, clear, history, exit, reboot, poweroff",FG);
    row(NORMAL,"Quote names with spaces. Scroll with PgUp/PgDn.",SOFT);
}
static char *skip(char *s){while(*s==' '||*s=='\t')s++;return s;}
static void trim(char *s){
    int n=strlen(s);while(n&&s[n-1]==' ')s[--n]=0;
}
static char *take(char **next){
    char *s=skip(*next),*p=s;
    if(*s=='"'||*s=='\''){
        char quote=*s++;p=s;
        while(*p&&*p!=quote)++p;
    }else while(*p&&*p!=' '&&*p!='\t')p++;
    if(*p)*p++=0;
    *next=skip(p);return s;
}
static char *unquote(char *s){
    trim(s);
    int n=strlen(s);
    if(n>=2&&(*s=='"'||*s=='\'')&&s[n-1]==s[0]){s[n-1]=0;return s+1;}
    return s;
}
static int number(const char *s){
    int k=0;
    for(;*s;s++){
        if(*s<'0'||*s>'9'||k>1000000)return -1;
        k=10*k+*s-'0';
    }
    return k;
}
static void status(bool ok,const char *name){
    if(ok){
        LOG(MINT,"%s  %s",fs_persistent()?"Saved":"In RAM",name);
        invalidate_all();
    }else output(fs_error(),ERROR);
}
static bool can_write(const char *name){
    if(!name||!*name||*name=='.'||*name==' '||name[strlen(name)-1]==' '){
        output("Use a filename that does not start with a dot.",ERROR);
        return false;
    }
    return true;
}
static void write_text(const char *file,const char *body,bool add){
    if(!can_write(file))return;
    int slot=fs_find(file);
    if(file_is_pixel(slot)){output("Use Sketch to change this drawing.",ERROR);return;}
    int n=add?(int)fs_size(slot):0;
    int len=strlen(body);
    if((u32)(n+len+2)>FS_MAX){output("File is too large.",ERROR);return;}
    if(n){
        memcpy(append_data,fs_data(slot),n);
        if(append_data[n-1]!='\n')append_data[n++]='\n';
    }
    memcpy(append_data+n,body,len);n+=len;
    append_data[n++]='\n';
    status(fs_write(file,append_data,n),file);
}
static bool open_named(const char *s){
    for(int i=0;i<APP_COUNT;i++)if(!stricmp(app_name(i),s)){
        open_app(i);return true;
    }
    int slot=fs_find(s);
    if(slot>=0&&*s!='.'){open_file(slot);return true;}
    return false;
}
static void edit(const char *name){
    if(!*name){open_app(NOTES);notes_open(-1);return;}
    if(!can_write(name))return;
    int slot=fs_find(name);
    if(slot<0){
        if(!fs_write(name,"",0)){output(fs_error(),ERROR);return;}
        slot=fs_find(name);
    }
    open_file(slot);
}
static void show_memory_map(void){
    static const char *const names[]={"Unknown","Usable","Reserved","ACPI","ACPI NVS","Bad RAM"};
    u32 n;
    const BiosRegion *map=memory_map(&n);
    output("BIOS E820   /   Physical address ranges",SKY);
    output("Start              End (exclusive)    Type",SOFT);
    for(u32 i=0;i<n;i++){
        u32 type=map[i].kind;
        u64 a=map[i].base,b=a+map[i].length;
        LOG(type==1?MINT:FG,"%08X%08X   %08X%08X   %s",
            (u32)(a>>32),(u32)a,(u32)(b>>32),(u32)b,names[type<6?type:0]);
    }
}
static void show_irqs(void){
    IrqStats s;irq_stats(&s);
    output("8259A   /   Interrupts since boot",SKY);
    LOG(FG,"IRQ 0    PIT timer         %u",s.timer);
    LOG(FG,"IRQ 1    PS/2 keyboard     %u",s.keyboard);
    LOG(FG,"IRQ 12   PS/2 mouse        %u",s.mouse);
    LOG(s.discarded?GOLD:SOFT,"Input events discarded     %u",s.discarded);
    char line[88];
    strfmt(line,sizeof line,"IRQ timer %u keyboard %u mouse %u discarded %u\n",
           s.timer,s.keyboard,s.mouse,s.discarded);debug(line);
}
static void execute(char *line){
    char *args=line,*cmd=take(&args);
    trim(args);
    if(!*cmd)return;
    debug("SHELL ");debug(cmd);debug("\n");
#define IS(s) (!stricmp(cmd,s))
    if(IS("help")||IS("?"))help();
    else if(IS("clear")||IS("cls"))first=count=scroll=0;
    else if(IS("fetch")||IS("about")||IS("neofetch"))fetch();
    else if(IS("date")||IS("time")){
        DateTime d;read_rtc(&d);
        LOG(FG,"%s, %s %d %d   %02d:%02d:%02d",weekdays[d.weekday],months[d.month-1],d.day,d.year,d.hour,d.minute,d.second);
    }else if(IS("uptime")){
        u32 s=millis()/1000;
        LOG(FG,"%u hours, %u minutes, %u seconds",s/3600,s/60%60,s%60);
    }else if(IS("mem")||IS("free")){
        extern const u8 __end[];
        LOG(FG,"E820 usable RAM  %u MiB",memory_mb());
        LOG(FG,"Kernel, data and buffers  %u KiB",((u32)__end-0x100000)/1024);
    }else if(IS("memmap"))show_memory_map();
    else if(IS("irq"))show_irqs();
    else if(IS("cpu"))output(cpu_name(),FG);
    else if(IS("uname")||IS("version"))output("Luma 1.0  i686  32-bit protected mode",FG);
    else if(IS("pwd"))output("/home/astra",FG);
    else if(IS("whoami"))output("astra",FG);
    else if(IS("history")){
        for(int j=0;j<history_count;j++)LOG(SOFT,"%d  %s",j+1,history[j]);
    }else if(IS("echo")){
        char *p=args,quoted=0;
        while(*p){
            if(*p=='"'||*p=='\'')quoted=quoted==*p?0:quoted?quoted:*p;
            if(!quoted&&*p=='>')break;
            ++p;
        }
        if(*p){
            *p++=0;
            bool append=*p=='>';
            if(append)p++;
            write_text(unquote(skip(p)),unquote(args),append);
        }else output(unquote(args),FG);
    }else if(IS("calc")){
        if(!*args){open_app(CALC);return;}
        char answer[96];bool ok=calculate(args,answer,sizeof answer);
        LOG(ok?MINT:ERROR,"%s%s",ok?"= ":"",answer);
        debug(ok?"CALC ":"CALC ERROR ");debug(answer);debug("\n");
    }else if(IS("ls")||IS("dir")){
        for(int i=0;i<FS_COUNT;i++){
            const char *name=fs_name(i);
            if(name&&(*name!='.'||!strcmp(args,"-a")))LOG(file_is_pixel(i)?GOLD:SKY,"%6u B   %s",fs_size(i),name);
        }
        LOG(SOFT,"%d of %d slots free  /  %s",FS_COUNT-file_count(),FS_COUNT,fs_persistent()?"IDE disk":"RAM only");
    }else if(IS("cat")||IS("type")){
        char *name=unquote(args);int s=fs_find(name);
        if(s<0||*name=='.')output("File not found.",ERROR);
        else if(file_is_pixel(s))output("Drawing. Use open to view it in Sketch.",GOLD);
        else output((const char*)fs_data(s),FG);
    }else if(IS("edit"))edit(unquote(args));
    else if(IS("write")){
        char *name=take(&args);write_text(name,unquote(args),false);
    }else if(IS("touch")){
        char *file=unquote(args);if(!can_write(file))return;
        if(fs_find(file)<0)status(fs_write(file,"",0),file);
    }else if(IS("rm")){
        char *name=unquote(args);
        if(!can_write(name))return;
        if(!fs_remove(name))output(fs_error(),ERROR);
        else {output("Removed.",MINT);invalidate_all();}
    }else if(IS("mv")||IS("cp")){
        char *old=take(&args),*name=unquote(args);
        if(!can_write(old)||!can_write(name))return;
        int id=fs_find(old);
        if(id<0)output("File not found.",ERROR);
        else if(IS("mv"))status(fs_rename(old,name),name);
        else if(fs_find(name)>=0)output("Destination exists.",ERROR);
        else status(fs_write(name,fs_data(id),fs_size(id)),name);
    }else if(IS("apps")){
        for(int i=0;i<APP_COUNT;i++)LOG(SKY,"Alt+%d    %s%s",i+1,app_name(i),windows[i].running?"  *":"");
    }else if(IS("open")){
        if(!open_named(unquote(args)))output("App or file not found. Try apps or ls.",ERROR);
    }else if(IS("wall")){
        int i=number(args);
        if(i<1||i>3)output("wall 1 Daybreak   2 Moonrise   3 Glacier",GOLD);
        else{set_wallpaper(i-1);output(scenes[i-1],MINT);}
    }else if(IS("beep")){
        int n=*args?number(args):659;
        if(n<40||n>4000)output("Use a frequency from 40 to 4000 Hz.",ERROR);
        else if(!sound_enabled())output("Muted. Use sound on.",SOFT);
        else sound_tone(n,185);
    }else if(IS("sound")){
        if(*args&&(!stricmp(args,"on")||!stricmp(args,"off"))){
            sound_enable(!stricmp(args,"on"));preferences_save();sound_click();
        }
        output(sound_enabled()?"PC speaker on":"PC speaker off",FG);
    }else if(IS("reboot"))set_popup(POP_RESTART);
    else if(IS("poweroff")||IS("shutdown"))set_popup(POP_OFF);
    else if(IS("exit"))close_app(TERMINAL);
    else if(!open_named(cmd))LOG(ERROR,"%s: unknown command. Try help.",cmd);
#undef IS
}

static void prompt(int y){
    text(PAD,y,"astra",FONT,MONO,MINT);
    text(PAD+CELL*5,y,"@",FONT,MONO,SOFT);
    text(PAD+CELL*6,y,"luma",FONT,MONO,SKY);
    text(PAD+CELL*11,y,"~",FONT,MONO,0xc4a4ff);
    text(PAD+CELL*13,y,"$",FONT,MONO,GOLD);
}
static void draw_row(int y,const Row *r){
    if(r->kind==PROMPT){
        prompt(y);text(PAD+CELL*15,y,r->s,FONT,MONO,FG);
    }else if(r->kind==INFO||r->kind==SWATCHES){
        int x=PAD+166;
        if(r->part==0){
            image(PAD+4,y-4,134,134,art_mark,132,132,true);
            text(x,y-2,r->s,18,BOLD,WHITE);
        }else if(r->kind==INFO){
            char title[11];memcpy(title,r->s,10);title[10]=0;
            text(x,y,title,FONT,MONO,SKY);text(x+10*CELL,y,r->s+10,FONT,MONO,FG);
        }else {
            static const u32 palette[]={0xff846f,0xffcd78,0x75e7b5,0x63d2ed,0x729eff,
                                         0xb596ff,0xfa91bc,0xe6edff};
            for(int i=0;i<8;i++)roundrect(x+i*28,y+4,23,13,3,palette[i]);
        }
    }else if(r->kind==HINT){
        text(PAD,y,"Type",FONT,MONO,SOFT);
        text(PAD+CELL*5,y,"help",FONT,MONO,GOLD);
        text(PAD+CELL*10,y,"for commands or use Tab to complete.",FONT,MONO,SOFT);
    }else text(PAD,y,r->s,FONT,MONO,r->color);
}
static void layout(int w,int h){
    cols=clamp((w-2*PAD)/CELL,42,138);
    rows=max(4,(h-26)/LEADING);
    scroll=clamp(scroll,0,max(0,count+1-rows));
}
void terminal_draw(int w,int h){
    layout(w,h);
    rect(0,0,w,h,0x0d172b);
    clip_push(12,10,w-24,h-20);
    int start=max(0,count+1-rows-scroll);
    for(int i=max(0,start-6);i<min(start+rows,count);i++){
        int y=16+(i-start)*LEADING;
        const Row *r=get(i);
        if(i>=start||r->kind==INFO)draw_row(y,r);
    }
    if(!scroll){
        int y=16+(count-start)*LEADING;
        prompt(y);
        int off=max(0,caret+1-(cols-15));
        int x=PAD+CELL*15;
        text(x,y,command+off,FONT,MONO,WHITE);
        if(focused&&cursor_on)rect(x+(caret-off)*CELL,y-1,2,17,MINT);
    }
    clip_pop();
    if(rows<count+1){
        int track=h-28;
        int th=max(24,track*rows/(count+1));
        int ty=14+(track-th)*(count+1-rows-scroll)/(count+1-rows);
        roundrect(w-8,ty,4,th,2,0x42516b);
    }
}
static void set_line(const char *s){
    copystr(command,s,CAP);length=caret=strlen(command);
}
static void enter(void){
    int take_count=min(length,cols-15);
    char buf[CAP];
    memcpy(buf,command,take_count);buf[take_count]=0;
    row(PROMPT,buf,FG);
    if(length>take_count)output(command+take_count,FG);
    if(length){
        if(!history_count||strcmp(command,history[history_count-1])){
            if(history_count==HISTORY){
                memmove(history[0],history[1],(HISTORY-1)*CAP);--history_count;
            }
            copystr(history[history_count++],command,CAP);
        }
        copystr(buf,command,CAP);
        execute(buf);
    }
    history_at=history_count;draft[0]=0;
    set_line("");
}
static void insert_char(int c){
    if(length>=CAP-1||c<32||c>126)return;
    memmove(command+caret+1,command+caret,length-caret+1);
    command[caret++]=c;++length;
}
static void complete(void){
    int start=0;
    while(start<caret&&command[start]!=' ')++start;
    bool first_word=start==caret;
    if(first_word)start=0;else ++start;
    if(start>caret)return;
    char part[CAP];memcpy(part,command+start,caret-start);part[caret-start]=0;
    const char *best=NULL;
    int common=0,matches=0;
    int n=first_word?ARRAY_LEN(commands):APP_COUNT+FS_COUNT;
    for(int i=0;i<n;i++){
        const char *s=first_word?commands[i]:i<APP_COUNT?app_name(i):fs_name(i-APP_COUNT);
        if(!s||*s=='.'||find_part(s,part)!=0)continue;
        matches++;
        if(!best){best=s;common=strlen(s);}
        else {
            int j=0;
            while(j<common&&s[j]&&s[j]==best[j])j++;
            common=j;
        }
    }
    if(!best)return;
    if(!first_word&&matches==1&&find_part(best," ")>=0&&
       ((start==3&&(find_part(command,"cp ")==0||find_part(command,"mv ")==0))||
        (start==6&&find_part(command,"write ")==0))){
        if(strlen(best)+start+2>=CAP)return;
        memmove(command+start,command+caret,length-caret+1);
        length-=caret-start;caret=start;
        insert_char('"');
        for(const char *p=best;*p;p++)insert_char(*p);
        insert_char('"');
        return;
    }
    for(int j=caret-start;j<common;j++)insert_char(best[j]);
    if(first_word&&best[common]==0&&length==caret)insert_char(' ');
}
static void wake_cursor(void){cursor_on=true;blink=millis();}
void terminal_event(const Input *e,int w,int h){
    layout(w,h);
    if(e->type==APP_OPEN){
        fetch();row(HINT,"",SOFT);output("",FG);
    }
    if(e->type==APP_FOCUS||e->type==APP_BLUR){
        focused=e->type==APP_FOCUS;wake_cursor();
    }
    if(e->type==APP_SCROLL|| (e->type==EV_KEY&&(e->key==KEY_PGUP||e->key==KEY_PGDN))){
        int delta=e->type==APP_SCROLL?e->wheel*3:(e->key==KEY_PGUP?1:-1)*(rows-2);
        scroll=clamp(scroll+delta,0,max(0,count+1-rows));
        return;
    }
    if(e->type!=EV_KEY)return;
    wake_cursor();scroll=0;
    if(e->mods&MOD_CTRL){
        switch(e->key){
        case 0x26: first=count=0;break; // Ctrl+L
        case 0x2e: set_line("");history_at=history_count;output("^C",SOFT);break;
        case 0x1e: caret=0;break;
        case 0x12: caret=length;break;
        case 0x16: set_line("");break;
        case 0x2f: {
            const char *p=clipboard_get();
            while(*p&&*p!='\r'&&*p!='\n'&&length<CAP-1)insert_char(*p++);
            break;
        }
        }
        return;
    }
    switch(e->key){
    case KEY_ENTER:enter();break;
    case KEY_TAB:complete();break;
    case KEY_BACKSPACE:
        if(caret>0){memmove(command+caret-1,command+caret,length-caret+1);--length;--caret;}
        break;
    case KEY_DELETE:
        if(caret<length){memmove(command+caret,command+caret+1,length-caret);--length;}
        break;
    case KEY_LEFT:caret=max(0,caret-1);break;
    case KEY_RIGHT:caret=min(length,caret+1);break;
    case KEY_HOME:caret=0;break;
    case KEY_END:caret=length;break;
    case KEY_UP:case KEY_DOWN:
        if(history_at==history_count)copystr(draft,command,CAP);
        history_at=clamp(history_at+(e->key==KEY_UP?-1:1),0,history_count);
        set_line(history_at==history_count?draft:history[history_at]);break;
    case KEY_ESC:set_line("");history_at=history_count;break;
    default:insert_char(e->ch);
    }
}
void terminal_tick(u32 now,bool active){
    if(active&&now-blink>=525){cursor_on=!cursor_on;blink=now;redraw();}
}
