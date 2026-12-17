#include "shell.h"

/* A directory view of the flat volume. A selection refers to a slot,
   never to its current position in the sorted table. */
enum { SIDE=150, HEAD=94, ROW=49, FOOT=62, DIALOG_W=372,DIALOG_H=178 };
enum { BROWSE, RENAME, DELETE_FILE };
static int filter,chosen=-1,first,slots[FS_COUNT],count,visible,sort_by;
static int modal,caret,last_slot=-1;
static int original_slot;
static u32 original_generation;
static u32 last_time;
static char filename[FS_NAME+1],before[FS_NAME+1],error[94];
static bool select_all,descending;
static int all_files;
static const char *const filters[]={"All files","Text files","Drawings"};

static int compare(int i,int j){
    int diff=0;
    if(sort_by==1)diff=(int)file_is_pixel(i)-(int)file_is_pixel(j);
    if(sort_by==2)diff=(int)fs_size(i)-(int)fs_size(j);
    if(!diff)diff=stricmp(fs_name(i),fs_name(j));
    return descending?-diff:diff;
}
static int index_of(int slot){
    for(int i=0;i<count;i++)if(slots[i]==slot)return i;
    return -1;
}
static void scan(int h){
    count=all_files=0;
    visible=(h-HEAD-FOOT)/ROW;
    for(int i=0;i<FS_COUNT;i++){
        if(!fs_name(i)||fs_name(i)[0]=='.')continue;
        ++all_files;
        if(filter&&(filter==2)!=file_is_pixel(i))continue;
        int j=count++;
        while(j&&compare(i,slots[j-1])<0){slots[j]=slots[j-1];--j;}
        slots[j]=i;
    }
    if(index_of(chosen)<0)chosen=count?slots[0]:-1;
    first=clamp(first,0,max(0,count-visible));
}
static void select_row(int i){
    if(!count)return;
    i=clamp(i,0,count-1);chosen=slots[i];
    first=clamp(first,max(0,i-visible+1),i);
}
static void choose_filter(int n,int h){
    filter=n;first=0;scan(h);select_row(0);last_slot=-1;
}
static void new_file(bool drawing){
    if(drawing){open_app(SKETCH);sketch_open(-1);}
    else{open_app(NOTES);notes_open(-1);}
}
static void confirm(void){
    if(chosen!=original_slot||!fs_name(chosen)||fs_generation(chosen)!=original_generation||
       strcmp(fs_name(chosen),before)){
        toast("File changed in another window");modal=BROWSE;return;
    }
    if(modal==RENAME){
        if(!*filename||*filename=='.'||*filename==' '||filename[strlen(filename)-1]==' '){
            strcpy(error,"Choose a name without leading spaces or dots.");return;
        }
        if(!fs_rename(before,filename)){copystr(error,fs_error(),sizeof error);return;}
        toast("File renamed");
    }else{
        if(!fs_remove(before)){copystr(error,fs_error(),sizeof error);return;}
        toast("File deleted");
    }
    modal=BROWSE;invalidate_all();
}
static void begin(int task){
    if(chosen<0)return;
    modal=task;error[0]=0;select_all=true;
    original_slot=chosen;original_generation=fs_generation(chosen);
    strcpy(filename,fs_name(chosen));strcpy(before,filename);
    caret=strlen(filename);
}
static void modal_input(const Input *e,int w,int h){
    int x=(w-DIALOG_W)/2,y=(h-DIALOG_H)/2;
    if(e->type==APP_DOWN&&e->button==1){
        if(inside(e->x,e->y,x+DIALOG_W-108,y+126,88,32))confirm();
        else if(inside(e->x,e->y,x+DIALOG_W-204,y+126,84,32))modal=BROWSE;
        else if(modal==RENAME&&inside(e->x,e->y,x+20,y+56,DIALOG_W-40,36)){
            caret=clamp((e->x-x-27+4)/9,0,strlen(filename));select_all=false;
        }
    }
    if(e->type!=EV_KEY)return;
    if(e->key==KEY_ESC){modal=BROWSE;return;}
    if(e->key==KEY_ENTER){confirm();return;}
    if(modal!=RENAME)return;
    error[0]=0;
    int n=strlen(filename);
    if(e->mods&MOD_CTRL){if(e->key==0x1e)select_all=true;return;}
    if(e->key==KEY_LEFT)caret=select_all?0:max(0,caret-1);
    else if(e->key==KEY_RIGHT)caret=select_all?n:min(n,caret+1);
    else if(e->key==KEY_HOME)caret=0;
    else if(e->key==KEY_END)caret=n;
    else if(e->ch||e->key==KEY_DELETE||e->key==KEY_BACKSPACE){
        if(select_all){filename[0]=0;n=caret=0;}
        if(e->key==KEY_BACKSPACE&&caret>0){
            memmove(filename+caret-1,filename+caret,n-caret+1);--caret;
        }else if(e->key==KEY_DELETE&&caret<n)memmove(filename+caret,filename+caret+1,n-caret);
        else if(e->ch>=32&&e->ch<=126&&n<FS_NAME){
            memmove(filename+caret+1,filename+caret,n-caret+1);
            filename[caret++]=e->ch;
        }
    }
    select_all=false;
}
void files_event(const Input *e,int w,int h){
    scan(h);
    if(modal){modal_input(e,w,h);return;}
    if(e->type==APP_SCROLL){first=clamp(first-e->wheel*2,0,max(0,count-visible));return;}
    if(e->type==EV_KEY){
        int j=index_of(chosen);
        if(e->key==KEY_ENTER)open_file(chosen);
        else if(e->key==KEY_UP)select_row(j-1);
        else if(e->key==KEY_DOWN)select_row(j+1);
        else if(e->key==KEY_HOME)select_row(0);
        else if(e->key==KEY_END)select_row(count-1);
        else if(e->key==KEY_PGUP)select_row(j-visible);
        else if(e->key==KEY_PGDN)select_row(j+visible);
        else if(e->key==KEY_DELETE)begin(DELETE_FILE);
        else if(e->key==KEY_F2)begin(RENAME);
        else if(e->key==KEY_TAB)choose_filter((filter+1)%3,h);
        else if((e->mods&MOD_CTRL)&&e->key==0x31)new_file(e->mods&MOD_SHIFT);
        return;
    }
    if(e->type!=APP_DOWN||e->button!=1)return;
    int x=e->x,y=e->y;
    if(x<SIDE){
        if(inside(x,y,10,66,SIDE-20,123))choose_filter((y-66)/41,h);
        return;
    }
    if(inside(x,y,SIDE+16,13,104,32)){new_file(false);return;}
    if(inside(x,y,SIDE+128,13,127,32)){new_file(true);return;}
    if(y>=62&&y<HEAD){
        int k=x>=w-106?2:x>=w-189?1:0;
        descending=(sort_by==k)?!descending:false;sort_by=k;return;
    }
    if(inside(x,y,SIDE,HEAD,w-SIDE,visible*ROW)){
        int j=(y-HEAD)/ROW+first;
        if(j>=count)return;
        chosen=slots[j];
        u32 now=millis();
        if(last_slot==chosen&&now-last_time<390){last_slot=-1;open_file(chosen);}
        else {last_slot=chosen;last_time=now;}
    }else if(y>=h-47&&y<h-15&&chosen>=0){
        if(inside(x,y,w-286,h-47,82,32))begin(DELETE_FILE);
        if(inside(x,y,w-196,h-47,88,32))begin(RENAME);
        if(inside(x,y,w-100,h-47,84,32))open_file(chosen);
    }
}
static void sidebar(int h){
    rect(0,0,SIDE,h,0xedf2fa);
    rect(SIDE-1,0,1,h,RULE);
    text(19,18,"Browse",22,BOLD,INK);
    for(int i=0;i<3;i++){
        int y=66+41*i;bool on=filter==i;
        if(on||hover(10,y,SIDE-20,37))roundrect(10,y,SIDE-20,37,9,on?0xd8e6ff:0xe3ebf8);
        app_icon(i==0?FILES:i==1?NOTES:SKETCH,19,y+7,23);
        text(50,y+11,filters[i],14,on?BOLD:REG,on?0x2157be:INK);
    }
    int y=h-94;
    rect(18,y-12,SIDE-36,1,0xd1dbec);
    roundrect(19,y+4,22,16,4,0x7185a2);
    roundrect(21,y+13,18,5,2,0xc5d3e9);
    disc(35,y+15,1,0x3865c0);
    text(48,y+4,fs_persistent()?"LumaFS":"RAM",15,BOLD,INK);
    int n=all_files+(fs_find(".luma")>=0);
    roundrect(19,y+37,SIDE-38,6,3,0xd0dbed);
    if(n)roundrect(19,y+37,max(5,(SIDE-38)*n/FS_COUNT),6,3,BLUE);
    char info[26];strfmt(info,26,"%d slots free",FS_COUNT-n);
    text(19,y+54,info,13,REG,SUB);
}
static void dialog(int w,int h){
    int x=(w-DIALOG_W)/2,y=(h-DIALOG_H)/2;
    blend(0,0,w,h,NAVY,102);
    shade(x,y,DIALOG_W,DIALOG_H,14,20,5,NAVY,96);
    roundrect(x,y,DIALOG_W,DIALOG_H,14,WHITE);
    text(x+20,y+18,modal==RENAME?"Rename file":"Delete this file?",20,BOLD,INK);
    if(modal==RENAME){
        roundrect(x+20,y+56,DIALOG_W-40,36,8,PAPER);
        outline(x+20,y+56,DIALOG_W-40,36,8,BLUE);
        if(select_all)rect(x+27,y+64,9*strlen(filename),20,0xcde0ff);
        else rect(x+27+caret*9,y+64,1,20,BLUE);
        text(x+27,y+66,filename,15,MONO,INK);
    }else{
        text(x+20,y+53,filename,15,MONO,INK);
        text(x+20,y+77,"Deleting a file is permanent.",14,REG,SUB);
    }
    text(x+20,y+98,error,13,REG,0xbf3546);
    button(x+DIALOG_W-204,y+126,84,32,"Cancel",false,false);
    if(modal==RENAME)button(x+DIALOG_W-108,y+126,88,32,"Rename",true,false);
    else{
        roundrect(x+DIALOG_W-108,y+126,88,32,8,hover(x+DIALOG_W-108,y+126,88,32)?0xcf3348:0xe13d50);
        text_center(x+DIALOG_W-64,y+135,"Delete",14,BOLD,WHITE);
    }
}
void files_draw(int w,int h){
    scan(h);
    rect(0,0,w,h,WHITE);
    sidebar(h);
    button(SIDE+16,13,104,32,"+ New note",true,false);
    button(SIDE+128,13,127,32,"+ New drawing",false,false);
    rect(SIDE,60,w-SIDE,1,RULE);
    rect(SIDE,61,w-SIDE,HEAD-61,PAPER);
    rect(SIDE,HEAD-1,w-SIDE,1,RULE);
    const int header[]={SIDE+22,w-186,w-89};
    const char *const label[]={"Name","Kind","Size"};
    for(int i=0;i<3;i++){
        text(header[i],71,label[i],13,BOLD,SUB);
        if(sort_by==i){
            int x=header[i]+measure(label[i],13,BOLD)+12;
            int d=descending?-1:1;
            line(x-3,78+d*2,x,78-d*2,1,SUB);line(x,78-d*2,x+3,78+d*2,1,SUB);
        }
    }
    for(int i=0;i<visible&&i+first<count;i++){
        int id=slots[i+first],y=HEAD+i*ROW;
        bool pix=file_is_pixel(id),on=id==chosen;
        if(on||hover(SIDE+9,y,w-SIDE-18,ROW))
            roundrect(SIDE+9,y+3,w-SIDE-18,ROW-6,8,on?0xe6efff:0xf2f6fc);
        app_icon(pix?SKETCH:8,SIDE+18,y+7,34);
        clip_push(SIDE+60,y,w-SIDE-256,ROW);
        text(SIDE+60,y+16,fs_name(id),15,on?BOLD:REG,INK);clip_pop();
        text(w-186,y+17,pix?"Drawing":"Text",14,REG,SUB);
        char size[22];u32 n=fs_size(id);
        if(n>=1024)strfmt(size,22,"%u KB",(n+512)/1024);
        else strfmt(size,22,"%u B",n);
        text(w-89,y+17,size,14,REG,SUB);
    }
    if(!count){
        int cx=(w+SIDE)/2;
        app_icon(filter==2?SKETCH:FILES,cx-29,h/2-50,58);
        text_center(cx,h/2+25,filter==2?"No saved drawings":"No files here",16,BOLD,SUB);
    }
    if(count>visible){
        int th=visible*ROW;
        roundrect(w-6,HEAD+th*first/count,4,th*visible/count,2,0x99afca);
    }
    rect(SIDE,h-FOOT,w-SIDE,1,RULE);
    char info[26];strfmt(info,26,"%d item%s",count,count==1?"":"s");
    text(SIDE+19,h-38,info,14,REG,SUB);
    if(chosen>=0){
        button(w-286,h-47,82,32,"Delete",false,false);
        button(w-196,h-47,88,32,"Rename",false,false);
        button(w-100,h-47,84,32,"Open",true,false);
    }
    if(modal)dialog(w,h);
}
void files_tick(u32 now,bool active){(void)now;(void)active;}
