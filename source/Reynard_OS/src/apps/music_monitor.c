// Reynard OS - Music Box (keyboard instrument + song player), System Monitor, About.
#include "kernel.h"
typedef struct { int at,len; s8 note,ins,vol,pan; } Nt;
typedef struct { int ins,oct,mouse_key; float glow[40]; Nt*song; int n,next; u64 t0; bool play; char title[40],file[40]; int total; s16 scope[256]; u16 held; } Music;
static const char wk[]="zxcvbnm,./"; static const char pckey[]="zsxdcvgbhnjmq2w3er5t6y7ui9o0p";
static bool black(int n){n%=12;return n==1||n==3||n==6||n==8||n==10;}
static void m_note(Music*m,int k,int ms){if(k<0||k>=37)return;snd_note(m->ins,(float)(48+12*(m->oct-3)+k),185,ms,0,(k-18)*5);m->glow[k]=1;}
// .song format: 'tempo N', 'title TEXT', then '<instrument> NOTE:LEN ...' lines (LEN in quarter beats, r = rest).
static void m_load(Win*w,Music*m,const char*f){
  u32 l;char*d=fs_read(f,&l);if(!d){wm_toast("Could not open that song");return;} if(!m->song)m->song=kmalloc(sizeof(Nt)*1200); m->n=0;m->total=0;int tempo=100;strlcpy(m->title,f,40);strlcpy(m->file,f,40);int pos[I_COUNT*2]={0}; static const char*const in[I_COUNT]={"bell","lute","organ","chip","bass","noise"};static const s8 sm[]={9,11,0,2,4,5,7};
  for(char*p=d;*p;){ char*e=p;while(*e&&*e!='\n')e++;bool last=!*e;*e=0; if(!strncmp(p,"tempo ",6))tempo=CLAMP(atoi_(p+6),30,300);else if(!strncmp(p,"title ",6))strlcpy(m->title,p+6,40);
    else for(int i=0;i<I_COUNT;i++){int L=strlen(in[i]);if(strncmp(p,in[i],L)||(p[L]!=' '&&p[L]!='2'))continue;int tr=i*2+(p[L]=='2');char*q=p+L+(p[L]=='2'); while(*q){while(*q==' '||*q=='|')q++;if(!*q)break;char c=*q|32;int nt=-1;q++;if(c>='a'&&c<='g'){nt=sm[c-'a'];if(*q=='#'){nt++;q++;}else if(*q=='b'){nt--;q++;}int o=4;if(*q>='0'&&*q<='9')o=*q++-'0';nt+=12*(o+1);}int ln=1;if(*q==':'){q++;ln=0;while(*q>='0'&&*q<='9')ln=ln*10+*q++-'0';}while(*q&&*q!=' ')q++; int ms=ln*15000/tempo; if(nt>=0&&m->n<1200)m->song[m->n++]=(Nt){pos[tr],ms,(s8)nt,(s8)i,(s8)(i==I_BASS||i==I_PLUCK?100:120),(s8)(tr&1?50:-20)};pos[tr]+=ms;m->total=MAX(m->total,pos[tr]);}}
    if(last)break;p=e+1; }
  kfree(d); for(int i=1;i<m->n;i++){Nt v=m->song[i];int k=i;while(k&&m->song[k-1].at>v.at){m->song[k]=m->song[k-1];k--;}m->song[k]=v;} m->play=m->n>0;m->next=0;m->t0=now_ms()+150;wm_dirty(w); }
static void m_open(Win*w,const char*a){Music*m=w->data;if(!m){m=w->data=kzalloc(sizeof*m);m->oct=3;m->mouse_key=-1;strlcpy(m->title,"Pick a song or play the keys",40);}if(a)m_load(w,m,a);}
static void m_close(Win*w){Music*m=w->data;kfree(m->song);snd_stop_all();}
enum { KX=16,KY=196,KWW=26,KWH=128,KBW=16,KBH=80 };
static int key_at(int x,int y){ if(y<KY||y>=KY+KWH||x<KX)return -1; int wi=0;for(int k=0;k<37;k++)if(!black(k))wi++;else{int bx=KX+wi*KWW-KBW/2;if(y<KY+KBH&&x>=bx&&x<bx+KBW)return k;} wi=(x-KX)/KWW;for(int k=0;k<37;k++)if(!black(k)&&wi--==0)return k;return -1; }
static Rect ib(int i){return (Rect){16+i*116,156,108,28};} static Rect pb(void){return (Rect){16,14,74,30};}
static int songs(int idx,char*o){int n=0;for(int i=0;i<FS_MAXFILES;i++)if((fs_dir[i].flags&1)&&str_ends(fs_dir[i].name,".song")){if(n==idx&&o)strlcpy(o,fs_dir[i].name,40);n++;}return n;}
static Rect nxt(void){return (Rect){98,14,74,30};}
static void m_event(Win*w,Ev*e){ Music*m=w->data;
  if(e->type==EV_DOWN){ for(int i=0;i<5;i++)if(rect_hit(ib(i),e->x,e->y)){m->ins=i;m_note(m,12,300);} if(rect_hit(pb(),e->x,e->y)){if(m->play){m->play=false;snd_stop_all();}else{char f[40];if(m->file[0])m_load(w,m,m->file);else if(songs(0,f))m_load(w,m,f);}}
    if(rect_hit(nxt(),e->x,e->y)){int n=songs(-1,NULL),c=-1;char f[40];for(int i=0;i<n;i++){songs(i,f);if(!strcmp(f,m->file))c=i;}if(n){songs((c+1)%n,f);snd_stop_all();m_load(w,m,f);}} m->mouse_key=key_at(e->x,e->y);m_note(m,m->mouse_key,500);wm_dirty(w); }
  else if(e->type==EV_MOVE){if(e->btn&1){int k=key_at(e->x,e->y);if(k!=m->mouse_key){m->mouse_key=k;m_note(m,k,500);}}wm_dirty(w);} else if(e->type==EV_UP){m->mouse_key=-1;}
  else if(e->type==EV_KEY){ if(e->key==K_LEFT)m->oct=MAX(1,m->oct-1);else if(e->key==K_RIGHT)m->oct=MIN(5,m->oct+1);else if(e->key==' '){Ev c={.type=EV_DOWN,.x=20,.y=20,.btn=1};m_event(w,&c);}else if(e->key<128){int k=e->key|32;if(e->key==','||(e->key>='0'&&e->key<='9'))k=e->key;const char*p=strchr(pckey,k);if(p)m_note(m,(int)(p-pckey),450);}wm_dirty(w);} }
static void m_tick(Win*w,float dt){ Music*m=w->data; if(m->play){ s64 t=(s64)now_ms()-(s64)m->t0; while(m->next<m->n&&m->song[m->next].at<t+60){Nt*n=&m->song[m->next++];snd_note(n->ins,n->note,n->vol,n->len*9/10,(int)MAX(0,n->at-t),n->pan);int k=n->note-48-12*(m->oct-3);if(k>=0&&k<37)m->glow[k]=1;} if(t>m->total+900){m->play=false;} } for(int i=0;i<37;i++)if(m->glow[i]>0)m->glow[i]=MAX(0.f,m->glow[i]-dt*2.6f); if(!w->minimized)wm_dirty(w); }
static void m_draw(Win*w,Surf*s){ Music*m=w->data; g_clear(s,C_PAPER); g_rrect(s,16,54,s->w-32,92,9,C_NIGHT); int W=s->w-48; u32 p=snd_scope_pos; float py=0; int st=0;for(int i=0;i<300;i++){int a=snd_scope[(p+512+(u32)i)&1023],b=snd_scope[(p+513+(u32)i)&1023];if(a<0&&b>=0){st=i;break;}}
  g_fill(s,24,100,W,1,0xFF2B474Fu); for(int i=0;i<W;i+=2){float y=100-(float)snd_scope[(p+512+(u32)st+(u32)i/2)&1023]*40/26000;y=CLAMP(y,58.f,142.f);if(i)g_thin(s,24+i-2,(int)py,24+i,(int)y,C_FOX);py=y;}
  ui_button(s,w,pb(),m->play?"Stop":"Play",1);ui_button(s,w,nxt(),"Next",0); g_text(s,&f_head,190,15,C_INK,m->title); if(m->play&&m->total){float f=(float)((s64)now_ms()-(s64)m->t0)/(float)m->total;f=CLAMP(f,0.f,1.f);g_rrect(s,190,38,s->w-206,5,2,C_PAPER3);g_rrect(s,190,38,MAX(5,(int)((float)(s->w-206)*f)),5,2,C_FOX);}else g_text(s,&f_small,190,37,C_INK2,sb16_ok?"Sound Blaster 16, 44.1 kHz stereo":"No sound card found, using the PC speaker");
  for(int i=0;i<5;i++)ui_button(s,w,ib(i),instr_name[i],m->ins==i?2:0); g_rrect(s,KX-4,KY-5,22*KWW+8,KWH+12,6,0xFF4A2A1Cu); int wi=0; for(int k=0;k<37;k++)if(!black(k)){int x=KX+wi*KWW;g_rrect(s,x+1,KY,KWW-2,KWH,4,mix(0xFFFBF6EAu,C_GOLD,(u32)(m->glow[k]*230)));const char*pk=k<29?&pckey[k]:NULL;if(pk){char b[2]={*pk>='a'&&*pk<='z'?(char)(*pk-32):*pk,0};g_textc(s,&f_small,(Rect){x,KY+KWH-20,KWW,14},0xFFB3A78Fu,b);}wi++;}
  wi=0;for(int k=0;k<37;k++)if(!black(k))wi++;else{int x=KX+wi*KWW-KBW/2;g_rrect(s,x,KY-2,KBW,KBH,3,mix(C_INK,C_FOX,(u32)(m->glow[k]*240)));g_fill(s,x+3,KY,KBW-6,KBH-12,mix(0xFF34454Bu,C_FOX,(u32)(m->glow[k]*240)));} 
  char b[80];snprintf_(b,80,"Octave %d  (left and right arrows)     Space plays or stops",m->oct);g_text(s,&f_small,16,KY+KWH+18,C_INK2,b);(void)wk; }
static void m_icon(Surf*s){g_vgrad(s,0,0,48,48,0xFF955070u,0xFF66304Au);g_circle(s,17,33,5,C_PAPER);g_circle(s,32,29,5,C_PAPER);g_line(s,20.6f,33,20.6f,14,2.6f,C_PAPER);g_line(s,35.6f,29,35.6f,10,2.6f,C_PAPER);g_line(s,20.6f,14,35.6f,10,4,C_PAPER);}
const App app_music={"music","Music Box",604,362,0,0,0,m_open,m_close,m_event,m_draw,m_tick,m_icon};

// ---- System Monitor ------------------------------------------------------
typedef struct { float cpu[120]; float acc; u64 last[MAX_THREADS],lt; float pct[MAX_THREADS]; int n; } Mon;
static void s_open(Win*w,const char*a){(void)a;if(!w->data)w->data=kzalloc(sizeof(Mon));}
static void s_tick(Win*w,float dt){ Mon*m=w->data;m->acc+=dt;if(m->acc<.5f)return;m->acc=0; for(int i=0;i<119;i++)m->cpu[i]=m->cpu[i+1];m->cpu[119]=cpu_load;m->n=MIN(m->n+1,120); u64 t=rdtsc();for(int i=0;i<MAX_THREADS;i++){u64 c=threads[i].cpu_tsc;m->pct[i]=m->lt&&c>=m->last[i]?(float)(c-m->last[i])*100/(float)(t-m->lt):0;m->last[i]=c;}m->lt=t;wm_dirty(w); }
static void card(Surf*s,int x,int y,int w,int h,const char*t){g_rrect(s,x,y,w,h,9,C_CARD);g_rframe(s,x,y,w,h,9,C_PAPER2);g_text(s,&f_bold,x+14,y+12,C_INK,t);}
static void s_draw(Win*w,Surf*s){ Mon*m=w->data; char b[96]; g_clear(s,C_PAPER); int L=s->w-236;
  card(s,12,12,L,150,"Processor"); snprintf_(b,96,"%d%%",(int)(cpu_load*100+.5f));g_text(s,&f_head,12+L-16-text_w(&f_head,b),22,C_FOX,b); int gx=26,gy=48,gw=L-28,gh=100;g_rrect(s,gx,gy,gw,gh,5,C_TEALD);for(int i=1;i<4;i++)g_fill(s,gx,gy+i*gh/4,gw,1,0xFF2F5B62u);
  float prev=0;for(int x=0;x<gw;x++){float f=(float)x*119/(float)gw;int i=(int)f;float v=m->cpu[i]+(m->cpu[MIN(i+1,119)]-m->cpu[i])*(f-(float)i);int h=(int)(v*(float)(gh-6));g_fill(s,gx+x,gy+gh-h-1,1,h,0x70E2692Bu);if(x)g_thin(s,gx+x-1,gy+gh-(int)prev-2,gx+x,gy+gh-h-2,0xFFF6A06Au);prev=(float)h;}
  int rx=s->w-212; card(s,rx,12,200,150,"Memory and disk"); u64 t,u;u32 nb,du,dt;mem_stats(&t,&u,&nb);fs_usage(&du,&dt); struct{const char*n;float f;}bar[2]={{"Heap",(float)u/(float)t},{"Disk",(float)du/(float)dt}};
  for(int i=0;i<2;i++){int y=44+i*54;g_text(s,&f_ui,rx+14,y,C_INK2,bar[i].n);if(i==0)snprintf_(b,96,"%lu / %lu MB",u>>20,t>>20);else snprintf_(b,96,"%u / %u KB",du,dt);g_text(s,&f_bold,rx+186-text_w(&f_bold,b),y,C_INK,b);g_rrect(s,rx+14,y+18,172,10,5,C_PAPER2);g_rrect(s,rx+14,y+18,MAX(10,(int)(172*bar[i].f)),10,5,i?C_MOSS:C_FOX);}
  int ty=174,th=s->h-ty-12; card(s,12,ty,L,th,"Threads"); g_text(s,&f_small,L-150,ty+13,C_INK2,"CPU");g_text(s,&f_small,L-96,ty+13,C_INK2,"Switches"); int y=ty+36; for(int i=0;i<MAX_THREADS&&y<s->h-28;i++){Thread*h=&threads[i];if(h->state==T_FREE)continue;snprintf_(b,96,"%d",i);g_text(s,&f_ui,26,y,C_INK2,b);g_text(s,&f_ui,52,y,C_INK,h->name);snprintf_(b,96,"%.1f%%",(double)m->pct[i]);g_text(s,&f_bold,L-150,y,m->pct[i]>20&&i?C_FOXD:C_INK,b);snprintf_(b,96,"%lu",h->switches);g_text(s,&f_ui,L-96,y,C_INK2,b);y+=21;}
  card(s,rx,ty,200,th,"Interrupts"); y=ty+36;for(int i=0;i<16&&y<s->h-70;i++)if(irq_name[i]){g_text(s,&f_ui,rx+14,y,C_INK,irq_name[i]);snprintf_(b,96,"%lu",irq_count[i]);g_text(s,&f_ui,rx+186-text_w(&f_ui,b),y,C_INK2,b);y+=21;} u64 up=now_ms()/1000;snprintf_(b,96,"Up %lu:%02lu:%02lu",up/3600,up/60%60,up%60);g_text(s,&f_bold,rx+14,s->h-36,C_TEAL,b); }
static void s_icon(Surf*s){g_vgrad(s,0,0,48,48,0xFF8FA95Au,0xFF5C7733u);g_rrect(s,8,11,32,26,4,C_NIGHT);static const float p[]={11,28,17,28,20,18,24,33,28,22,31,28,37,28};for(int i=0;i<6;i++)g_line(s,p[i*2],p[i*2+1],p[i*2+2],p[i*2+3],2.2f,C_GOLD);}
static void s_event(Win*w,Ev*e){if(e->type==EV_RESIZE)wm_dirty(w);}
const App app_monitor={"monitor","System Monitor",600,400,520,330,A_RESIZE,s_open,NULL,s_event,s_draw,s_tick,s_icon};

// ---- About ---------------------------------------------------------------
static void a_draw(Win*w,Surf*s){ (void)w; g_clear(s,C_PAPER); g_fill(s,0,0,s->w,170,C_NIGHT); g_circle(s,(float)s->w/2,92,68,0xFF1C3841u); art_fox_head(s,(float)s->w/2-50,44,100,99); g_textc(s,&f_big,(Rect){0,184,s->w,40},C_INK,OS_NAME); g_textc(s,&f_ui,(Rect){0,228,s->w,18},C_INK2,"Version " OS_VERSION ", written from scratch by " OS_MODEL);
  char b[96],br[49]={0};cpu_brand(br); int y=264; const char*k[]={"Processor","Memory","Display","Storage","Sound"}; for(int i=0;i<5;i++,y+=23){ if(i==0)strlcpy(b,br,40);else if(i==1)snprintf_(b,96,"%lu MB",ram_total>>20);else if(i==2)snprintf_(b,96,"%u x %u, 32-bit",boot.w,boot.h);else if(i==3)strlcpy(b,fs_persistent?ata_model:"RAM disk",40);else strlcpy(b,sb16_ok?"Sound Blaster 16":"PC speaker",40); g_text(s,&f_bold,150-text_w(&f_bold,k[i]),y,C_TEAL,k[i]);g_text(s,&f_ui,166,y,C_INK,b);} }
const App app_about={"about","About Reynard OS",420,390,0,0,0,NULL,NULL,NULL,a_draw,NULL,s_icon};
