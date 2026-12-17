// Reynard OS - Terminal: scrollback console and the "den" shell.
#include "kernel.h"
enum { COLS=150,ROWS=500,CW=9,LH=18,PADX=10,PADY=8 };
typedef struct Term { u16 cell[ROWS][COLS]; int cy,cx,top,scroll,cols,rows,col; char in[200]; int len,pos; char hist[24][200]; int nh,hi; float blink; bool on; char*cap; int capn,capmax; Win*w; int depth; } Term;
static const u32 pal[8]={0xFFE9E1CFu,0xFFF0854Au,0xFFA9C46Bu,0xFFECC064u,0xFF7FBFBFu,0xFF7F9496u,0xFFE8604Cu,0xFFFFFFFFu};
static void newline(Term*t){t->cx=0;t->cy++;int l=t->cy%ROWS;for(int i=0;i<COLS;i++)t->cell[l][i]=0;}
static void tputs(Term*t,const char*s){
  for(;*s;s++){ if(*s==0x1b){if(s[1]){t->col=(s[1]-'0')&7;s++;}continue;}
    if(t->cap){if(t->capn<t->capmax-1)t->cap[t->capn++]=*s;continue;}
    if(*s=='\n'){newline(t);continue;} if(*s=='\t'){do{t->cell[t->cy%ROWS][t->cx++]=' ';}while(t->cx%4&&t->cx<t->cols);continue;} if(*s=='\r')continue;
    if(t->cx>=t->cols)newline(t); t->cell[t->cy%ROWS][t->cx++]=(u16)((u8)*s|t->col<<8); }
}
static void __attribute__((format(printf,2,3))) tp(Term*t,const char*f,...){char b[1024];va_list a;va_start(a,f);vsnprintf_(b,sizeof b,f,a);va_end(a);tputs(t,b);}
static void exec(Term*t,char*line);

static void c_fetch(Term*t){ char br[49]={0};cpu_brand(br);u64 tot,us;u32 nb;mem_stats(&tot,&us,&nb);u64 up=now_ms()/1000; DateTime d;rtc_read(&d);
  int y0=t->cy; tp(t,"\n"); const char*pad="                "; if(!t->cap)t->cell[y0%ROWS][1]=5;
  tp(t,"%s\x1b" "1%s %s\x1b" "5  built by %s\n",pad,OS_NAME,OS_VERSION,OS_MODEL); tp(t,"%s\x1b" "3kernel  \x1b" "0x86_64 long mode, preemptive threads\n",pad); tp(t,"%s\x1b" "3cpu     \x1b" "0%.44s @ %lu MHz\n",pad,br,tsc_khz/1000);
  tp(t,"%s\x1b" "3memory  \x1b" "0%lu MiB used of %lu MiB\n",pad,us>>20,ram_total>>20); tp(t,"%s\x1b" "3display \x1b" "0%ux%u, 32-bit linear framebuffer\n",pad,boot.w,boot.h); tp(t,"%s\x1b" "3sound   \x1b" "0%s\n",pad,sb16_ok?"Sound Blaster 16, 24-voice synth":"PC speaker"); tp(t,"%s\x1b" "3uptime  \x1b" "0%lu min %lu s\n",pad,up/60,up%60); }
static void burner(void*a){(void)a;volatile u64 n=3;for(;;){u64 k=n;bool p=true;for(u64 i=3;i*i<=k;i+=2)if(k%i==0){p=false;break;}(void)p;n+=2;}}
static const char*const fables[]={
 "A fox leapt all afternoon at grapes hung too high, then told the crows\nthey were surely sour. The crows, who had eaten some, said nothing.\n\x1b" "3It is easy to despise what you cannot reach.",
 "A tortoise entered a race with a hare because nobody had told her not to.\nThe hare stopped to explain to everyone how fast he was.\n\x1b" "3Steady feet pass loud ones.",
 "A thirsty crow dropped pebbles in a jar until the water came to her.\nThe jar had been there for years. So had the pebbles.\n\x1b" "3Patience is a tool; pick it up.",
 "A mouse promised a lion a favour and the lion laughed himself to sleep.\nThen came the net, and then came the small sharp teeth.\n\x1b" "3No kindness is too small to matter.",
 "A fox found a mask in an actor's house and turned it over in her paws.\n'Such a handsome face,' she said, 'and nobody home.'\n\x1b" "3Look behind the front end.",
};
typedef struct { const char*n,*u,*d; } Cmd;
static const Cmd cmds[]={{"help","","this list"},{"fetch","","system summary"},{"ls","","list files"},{"cat","FILE","print a file"},{"echo","TEXT [> FILE]","print or save text"},{"cp","FROM TO","copy a file"},{"mv","FROM TO","rename a file"},{"rm","FILE","delete a file"},{"edit","FILE","open a file in its app"},{"run","FILE","run a script of commands"},
 {"calc","EXPR","evaluate, e.g. calc sqrt(2)*10^3"},{"date","","date and time"},{"uptime","","time since power-on"},{"free","","heap and disk usage"},{"ps","","threads"},{"spawn","","start a CPU-bound thread"},{"kill","ID","stop a background thread"},{"irq","","interrupt counters"},{"lspci","","PCI devices"},{"dmesg","","kernel log"},
 {"peek","ADDR [LEN]","hex dump of memory"},{"hexdump","FILE","hex dump of a file"},{"open","APP","start an app"},{"theme","[0-2]","change the wallpaper"},{"play","NOTES","e.g. play c4 e4 g4 c5"},{"fable","","a short story"},{"history","","previous commands"},{"clear","","clear the screen"},{"crash","","test the kernel fault screen"},{"reboot","","restart"},{"shutdown","","power off"}};
static void hexd(Term*t,const u8*p,u64 base,int n){for(int i=0;i<n;i+=16){tp(t,"\x1b" "5%08lx \x1b" "0",base+(u64)i);char a[17]={0};for(int k=0;k<16;k++){if(i+k<n){tp(t,"%02x ",p[i+k]);u8 c=p[i+k];a[k]=c>=32&&c<127?(char)c:'.';}else tp(t,"   ");}tp(t,"\x1b" "4%s\n",a);}}
static void run_cmd(Term*t,char*s){
  while(*s==' ')s++; if(!*s||*s=='#')return; char*arg=s; while(*arg&&*arg!=' ')arg++; if(*arg)*arg++=0; while(*arg==' ')arg++; int al=strlen(arg);while(al&&arg[al-1]==' ')arg[--al]=0;
  #define IS(x) (!strcmp(s,x))
  #define NEED(x) if(!*arg){tp(t,"\x1b" "6usage: %s\n",x);return;}
  if(IS("help")){for(int i=0;i<LEN(cmds);i++)tp(t,"  \x1b" "1%-9s\x1b" "5%-15s\x1b" "0%s\n",cmds[i].n,cmds[i].u,cmds[i].d);tp(t,"\x1b" "5Tab completes, Up recalls, the wheel or PgUp scrolls, F1-F11 open apps.\n");}
  else if(IS("fetch")||IS("uname")||IS("about"))c_fetch(t);
  else if(IS("ls")||IS("dir")){int n=0;for(int i=0;i<FS_MAXFILES;i++){FsEntry*e=&fs_dir[i];if(!(e->flags&1))continue;n++;tp(t,"%8u  \x1b" "5%04d-%02d-%02d %02d:%02d  \x1b" "%c%s\x1b" "0\n",e->size,2000+(int)(e->mtime>>20),(int)(e->mtime>>16&15),(int)(e->mtime>>11&31),(int)(e->mtime>>6&31),(int)(e->mtime&63),str_ends(e->name,".song")?'4':str_ends(e->name,".pic")?'2':'3',e->name);}tp(t,"%d files\n",n);}
  else if(IS("cat")){NEED("cat FILE");u32 n;char*b=fs_read(arg,&n);if(!b){tp(t,"\x1b" "6no such file: %s\n",arg);return;}if(n>12000)b[12000]=0;tputs(t,b);if(n&&b[MIN(n,12000)-1]!='\n')tputs(t,"\n");kfree(b);}
  else if(IS("echo"))tp(t,"%s\n",arg);
  else if(IS("cp")||IS("mv")){char*b=arg;while(*b&&*b!=' ')b++;if(*b)*b++=0;if(!*arg||!*b){tp(t,"\x1b" "6usage: %s FROM TO\n",s);return;}u32 n;void*d=fs_read(arg,&n);if(!d){tp(t,"\x1b" "6no such file: %s\n",arg);return;}if(!strcmp(arg,b)){}else if(!fs_write(b,d,n))tp(t,"\x1b" "6could not write %s\n",b);else if(IS("mv"))fs_delete(arg);kfree(d);}
  else if(IS("rm")){NEED("rm FILE");if(!fs_delete(arg))tp(t,"\x1b" "6no such file: %s\n",arg);}
  else if(IS("edit")){NEED("edit FILE");wm_open_file(arg);}
  else if(IS("run")){NEED("run FILE");if(t->depth>3){tp(t,"\x1b" "6scripts nested too deeply\n");return;}u32 n;char*b=fs_read(arg,&n);if(!b){tp(t,"\x1b" "6no such file: %s\n",arg);return;}t->depth++;char*p=b;while(*p){char ln[200];int k=0;while(*p&&*p!='\n'){if(k<199)ln[k++]=*p;p++;}if(*p)p++;ln[k]=0;exec(t,ln);}t->depth--;kfree(b);}
  else if(IS("calc")){NEED("calc EXPR");double v;const char*e;char b[48];if(eval_expr(arg,&v,&e)){fmt_num(b,48,v);tp(t,"\x1b" "3%s\n",b);}else tp(t,"\x1b" "6%s\n",e);}
  else if(IS("date")){DateTime d;rtc_read(&d);tp(t,"%s, %d %s %d  %02d:%02d:%02d\n",day_name[d.wday],d.day,mon_name[d.mon-1],d.year,d.hour,d.min,d.sec);}
  else if(IS("uptime")){u64 m=now_ms();tp(t,"up %lu:%02lu:%02lu.%03lu, CPU %d%%, %u redraws/s\n",m/3600000,m/60000%60,m/1000%60,m%1000,(int)(cpu_load*100),wm_fps);}
  else if(IS("free")){u64 a,u;u32 n,du,dt;mem_stats(&a,&u,&n);fs_usage(&du,&dt);tp(t,"heap  %6lu KiB used of %lu KiB in %u blocks\ndisk  %6u KiB used of %u KiB%s\n",u>>10,a>>10,n,du,dt,fs_persistent?"":" (RAM disk)");}
  else if(IS("ps")){static const char*const st[]={"","ready","sleep","block","dead"};tp(t,"\x1b" "5 id  pri  state  cpu ms    switches  name\n\x1b" "0");for(int i=0;i<MAX_THREADS;i++){Thread*h=&threads[i];if(h->state==T_FREE)continue;tp(t,"%3d  %3d  %-5s %7lu  %10lu  \x1b" "1%s\x1b" "0\n",i,h->pri,i==cur_thread?"run":st[h->state],h->cpu_tsc/tsc_khz,h->switches,h->name);}}
  else if(IS("spawn")){int id=thread_create("primes",burner,NULL,PRI_LOW,16384);if(id>0)tp(t,"thread %d is hunting primes; stop it with \x1b" "3kill %d\n",id,id);else tp(t,"\x1b" "6thread table is full\n");}
  else if(IS("kill")){NEED("kill ID");if(thread_kill(atoi_(arg)))tp(t,"stopped thread %d\n",atoi_(arg));else tp(t,"\x1b" "6that thread does not exist or is protected\n");}
  else if(IS("irq")){for(int i=0;i<16;i++)if(irq_name[i])tp(t,"IRQ %2d %10lu  %s\n",i,irq_count[i],irq_name[i]);}
  else if(IS("lspci")){for(int i=0;i<pci_count;i++){PciDev*d=&pci_devs[i];tp(t,"00:%02x.%d  \x1b" "3%04x:%04x\x1b" "0  %s\n",d->dev,d->fn,d->vid,d->did,pci_class_name(d->cls,d->sub));}}
  else if(IS("dmesg"))tputs(t,klog_buf);
  else if(IS("peek")){NEED("peek ADDR [LEN]");const char*e;u64 a=parse_num(arg,&e);int n=atoi_(e);if(n<=0)n=64;n=MIN(n,512);if(a<0x1000||a+(u64)n>0xF0000000ul){tp(t,"\x1b" "6address is outside mapped memory\n");return;}hexd(t,(u8*)a,a,n);}
  else if(IS("hexdump")){NEED("hexdump FILE");u32 n;u8*b=fs_read(arg,&n);if(!b){tp(t,"\x1b" "6no such file: %s\n",arg);return;}hexd(t,b,0,(int)MIN(n,512));kfree(b);}
  else if(IS("open")){if(!*arg||!wm_open_name(arg,NULL)){tp(t,"apps:");for(int i=0;i<app_count;i++)tp(t," \x1b" "1%s",apps[i]->name);tp(t,"\n");}}
  else if(IS("theme"))wm_set_theme(*arg?atoi_(arg):wm_theme()+1);
  else if(IS("play")){NEED("play NOTES");static const s8 sm[]={9,11,0,2,4,5,7};int at=0;for(char*p=arg;*p;){while(*p==' ')p++;if(!*p)break;char c=*p|32;if(c<'a'||c>'g'){tp(t,"\x1b" "6notes look like c4 f#3 a5\n");return;}int n=sm[c-'a'];p++;if(*p=='#'){n++;p++;}int o=4;if(*p>='0'&&*p<='9')o=*p++-'0';while(*p&&*p!=' ')p++;snd_note(I_BELL,(float)(n+12*(o+1)),170,300,at,0);at+=220;}}
  else if(IS("fable"))tp(t,"%s\n",fables[rnd()%LEN(fables)]);
  else if(IS("history"))for(int i=MAX(0,t->nh-24);i<t->nh;i++)tp(t,"%4d  %s\n",i+1,t->hist[i%24]);
  else if(IS("clear")){for(int i=0;i<ROWS;i++)for(int k=0;k<COLS;k++)t->cell[i][k]=0;t->cy=t->cx=0;t->scroll=0;}
  else if(IS("crash")){*(volatile int*)8=1;}
  else if(IS("reboot"))wm_shutdown(true); else if(IS("shutdown")||IS("exit"))wm_shutdown(false);
  else tp(t,"\x1b" "6unknown command: %s\x1b" "5  (try help)\n",s);
}
static void exec(Term*t,char*line){ // handles output redirection
  char*g=NULL;bool app=false;for(char*p=line;*p;p++)if(*p=='>'){g=p;break;} if(!g){run_cmd(t,line);t->col=0;return;}
  *g++=0;if(*g=='>'){app=true;g++;}while(*g==' ')g++;int l=strlen(g);while(l&&g[l-1]==' ')g[--l]=0; if(!*g){tp(t,"\x1b" "6missing file name after >\n");t->col=0;return;}
  t->cap=kmalloc(65536);if(!t->cap)return;t->capn=0;t->capmax=65536; if(app){u32 n;char*o=fs_read(g,&n);if(o){t->capn=(int)MIN(n,60000u);memcpy(t->cap,o,(size_t)t->capn);kfree(o);}}
  run_cmd(t,line);char*c=t->cap;t->cap=NULL;t->col=0;if(!fs_write(g,c,(u32)t->capn)){tp(t,"\x1b" "6could not write %s\n",g);t->col=0;}kfree(c);
}
static void layout(Win*w){Term*t=w->data;t->cols=CLAMP((w->w-2*PADX)/CW,20,COLS);t->rows=MAX((w->h-2*PADY)/LH,3);}
static void t_open(Win*w,const char*arg){ if(w->data)return; Term*t=w->data=kzalloc(sizeof(Term));t->w=w;layout(w);
  if(arg&&!strcmp(arg,"welcome")){c_fetch(t);tp(t,"\n\x1b" "0Type \x1b" "3help\x1b" "0 for commands, or open an app from the shelf below.\n\n");t->col=0;} else {tp(t,"\x1b" "5%s shell. Type \x1b" "3help\x1b" "5 for commands.\n\n",OS_NAME);t->col=0;} }
static void recall(Term*t,int d){int h=CLAMP(t->hi+d,MAX(0,t->nh-24),t->nh);t->hi=h;if(h==t->nh)t->in[0]=0;else strlcpy(t->in,t->hist[h%24],200);t->len=t->pos=strlen(t->in);}
static void complete(Term*t){
  int st=t->pos;while(st&&t->in[st-1]!=' ')st--; int pl=t->pos-st;if(!pl)return; const char*hit[64];int n=0; bool first=st==0;
  if(first){for(int i=0;i<LEN(cmds);i++)if(!strncmp(cmds[i].n,t->in+st,pl))hit[n++]=cmds[i].n;}
  else{ if(!strncmp(t->in,"open ",5))for(int i=0;i<app_count;i++)if(!strncmp(apps[i]->name,t->in+st,pl)&&n<64)hit[n++]=apps[i]->name; if(!n)for(int i=0;i<FS_MAXFILES&&n<64;i++)if((fs_dir[i].flags&1)&&!strncmp(fs_dir[i].name,t->in+st,pl))hit[n++]=fs_dir[i].name; }
  if(!n)return; int c=strlen(hit[0]);for(int i=1;i<n;i++){int k=0;while(k<c&&hit[i][k]==hit[0][k])k++;c=k;}
  for(int i=pl;i<c&&t->len<198;i++){memmove(t->in+t->pos+1,t->in+t->pos,(size_t)(t->len-t->pos+1));t->in[t->pos++]=hit[0][i];t->len++;}
  if(n==1&&t->pos==t->len&&t->len<198){t->in[t->len++]=' ';t->in[t->len]=0;t->pos=t->len;} else if(n>1&&c==pl){tp(t,"\x1b" "3den> \x1b" "0%s\n\x1b" "5",t->in);for(int i=0;i<n;i++)tp(t,"%s  ",hit[i]);tp(t,"\n");t->col=0;}
}
static void t_event(Win*w,Ev*e){
  Term*t=w->data; if(e->type==EV_RESIZE){layout(w);return;} if(e->type==EV_WHEEL){t->scroll=CLAMP(t->scroll-e->dz*3,0,MAX(0,MIN(t->cy,ROWS-1)-t->rows+2));wm_dirty(w);return;} if(e->type!=EV_KEY)return; int k=e->key;
  t->on=true;t->blink=0; if(k==K_PGUP||k==K_PGDN){t->scroll=CLAMP(t->scroll+(k==K_PGUP?t->rows/2:-t->rows/2),0,MAX(0,MIN(t->cy,ROWS-1)-t->rows+2));wm_dirty(w);return;}
  if(k<K_SHIFT||k>K_CAPS)t->scroll=0;
  if((e->mods&MOD_CTRL)&&(k=='l'||k=='L')){char c[]="clear";run_cmd(t,c);} else if((e->mods&MOD_CTRL)&&(k=='c'||k=='C')){tp(t,"\x1b" "1den>\x1b" "0 %s^C\n",t->in);t->len=t->pos=0;t->in[0]=0;}
  else if(k=='\n'){ tp(t,"\x1b" "1den>\x1b" "0 %s\n",t->in); if(t->len&&(t->nh==0||strcmp(t->hist[(t->nh-1)%24],t->in))){strlcpy(t->hist[t->nh%24],t->in,200);t->nh++;} t->hi=t->nh; char b[200];strlcpy(b,t->in,200);t->len=t->pos=0;t->in[0]=0;exec(t,b); }
  else if(k=='\b'){if(t->pos){memmove(t->in+t->pos-1,t->in+t->pos,(size_t)(t->len-t->pos+1));t->pos--;t->len--;}} else if(k==K_DEL){if(t->pos<t->len){memmove(t->in+t->pos,t->in+t->pos+1,(size_t)(t->len-t->pos));t->len--;}}
  else if(k==K_LEFT)t->pos=MAX(0,t->pos-1); else if(k==K_RIGHT)t->pos=MIN(t->len,t->pos+1); else if(k==K_HOME)t->pos=0; else if(k==K_END)t->pos=t->len; else if(k==K_UP)recall(t,-1); else if(k==K_DOWN)recall(t,1); else if(k=='\t')complete(t);
  else if(k>=32&&k<127&&!(e->mods&(MOD_CTRL|MOD_ALT))&&t->len<198){memmove(t->in+t->pos+1,t->in+t->pos,(size_t)(t->len-t->pos+1));t->in[t->pos++]=(char)k;t->len++;}
  wm_dirty(w);
}
static void t_tick(Win*w,float dt){Term*t=w->data;t->blink+=dt;if(t->blink>.55f){t->blink=0;t->on=!t->on;if(!w->dirty)wm_dirty(w);}}
static void t_draw(Win*w,Surf*s){
  Term*t=w->data; g_clear(s,0xFF15262Cu); int il=(5+t->len)/t->cols+1; int last=t->cy+il-1,first=MAX(0,last-t->rows+1)-t->scroll; first=MAX(first,MAX(0,t->cy-ROWS+1));
  for(int r=-6;r<t->rows;r++){int l=first+r;if(l<0||l<t->cy-ROWS+1||l>t->cy)continue;u16*c=t->cell[l%ROWS];int y=PADY+r*LH; if(c[1]==5){art_fox_head(s,PADX+10,(float)y+18,118,99);} if(r<0)continue; for(int i=0;i<t->cols;i++)if((c[i]&255)>32)g_char(s,&f_mono,PADX+i*CW,y+3,pal[c[i]>>8&7],c[i]&127);}
  int y=PADY+(t->cy-first)*LH; if(y<s->h){ g_text(s,&f_mono,PADX,y+3,pal[1],"den>"); for(int i=0;i<=t->len;i++){int p=5+i,x=PADX+p%t->cols*CW,yy=y+p/t->cols*LH; if(i==t->pos&&t->on&&wm_focused(w))g_fill(s,x,yy-1,2,LH-3,pal[3]); if(i<t->len)g_char(s,&f_mono,x,yy+3,pal[0],t->in[i]);} }
  if(t->scroll){g_rrect(s,s->w-134,8,124,22,8,C_FOX);g_textc(s,&f_small,(Rect){s->w-134,8,124,22},C_CARD,"scrolled back");}
}
static void t_icon(Surf*s){g_vgrad(s,0,0,48,48,0xFF24424Au,0xFF13252Cu);g_line(s,12,16,20,23,3.4f,C_FOX);g_line(s,20,23,12,30,3.4f,C_FOX);g_line(s,24,32,36,32,3.2f,C_PAPER);}
const App app_terminal={"terminal","Terminal",720,430,320,160,A_RESIZE|A_MULTI,t_open,NULL,t_event,t_draw,t_tick,t_icon};
