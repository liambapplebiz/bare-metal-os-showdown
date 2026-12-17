// Reynard OS - Paint and Calculator.
#include "kernel.h"
enum { CWID=600,CHEI=400,SIDE=64,PTOP=46,UNDO=8 };
enum { P_BRUSH,P_SPRAY,P_LINE,P_RECT,P_OVAL,P_FILL,P_ERASE,P_N };
typedef struct { Surf c,pre; u32*undo[UNDO]; int nu,tool,size; u32 col; bool draw; float lx,ly; int sx,sy; char name[40]; } Paint;
static const u32 pcol[16]={C_INK,0xFF6B7477u,0xFFFFFFFFu,0xFF8C2F26u,0xFFD8452Eu,C_FOX,C_GOLD,0xFFF6DD93u,0xFF3F5F2Cu,C_MOSS,0xFF2C6468u,0xFF6FB3B8u,0xFF274A7Au,C_PLUM,0xFFC77FA0u,0xFF7B5232u};
static const char*const tname[P_N]={"Brush","Spray","Line","Box","Oval","Fill","Eraser"};
static void push(Paint*p){ if(p->nu==UNDO){u32*o=p->undo[0];for(int i=0;i<UNDO-1;i++)p->undo[i]=p->undo[i+1];p->undo[UNDO-1]=o;p->nu--;} if(!p->undo[p->nu])p->undo[p->nu]=kmalloc(CWID*CHEI*4); if(p->undo[p->nu]){memcpy(p->undo[p->nu],p->c.px,CWID*CHEI*4);p->nu++;} }
static void p_load(Paint*p,const char*n){ u32 l;u8*d=fs_read(n,&l); if(d&&l>8&&!memcmp(d,"PIC1",4)){int w=d[4]|d[5]<<8,h=d[6]|d[7]<<8,x=0,y=0;g_clear(&p->c,0xFFFFFFFFu);for(u32 i=8;i+3<l&&y<h;i+=4){u32 c=RGB(d[i+1],d[i+2],d[i+3]);for(int k=0;k<=d[i];k++){if(x<CWID&&y<CHEI)p->c.px[y*CWID+x]=c;if(++x==w){x=0;y++;}}}} kfree(d);strlcpy(p->name,n,40); }
static void p_save(Paint*p){ u8*o=kmalloc(CWID*CHEI*4+8);if(!o)return;memcpy(o,"PIC1",4);o[4]=(u8)CWID;o[5]=CWID>>8;o[6]=(u8)CHEI;o[7]=CHEI>>8;u32 n=8;int N=CWID*CHEI;for(int i=0;i<N;){u32 c=p->c.px[i];int r=1;while(r<256&&i+r<N&&p->c.px[i+r]==c)r++;o[n++]=(u8)(r-1);o[n++]=(u8)(c>>16);o[n++]=(u8)(c>>8);o[n++]=(u8)c;i+=r;} char b[64]; if(fs_write(p->name,o,n))snprintf_(b,64,"Saved %s",p->name);else{snprintf_(b,64,"Could not save, disk is full");snd_error();}wm_toast(b);kfree(o); }
static void p_open(Win*w,const char*a){ Paint*p=w->data; if(!p){p=w->data=kzalloc(sizeof*p);surf_new(&p->c,CWID,CHEI);surf_new(&p->pre,CWID,CHEI);g_clear(&p->c,0xFFFFFFFFu);p->size=6;p->col=C_FOX;strlcpy(p->name,"painting.pic",40);} if(a){push(p);p_load(p,a);char b[64];snprintf_(b,64,"Paint: %s",p->name);wm_title(w,b);} wm_dirty(w); }
static void p_close(Win*w){Paint*p=w->data;surf_free(&p->c);surf_free(&p->pre);for(int i=0;i<UNDO;i++)kfree(p->undo[i]);}
static Rect tr(int i){return (Rect){8,PTOP+8+i*42,48,36};} static Rect cr(int i){return (Rect){SIDE+8+i%16*25,12,22,22};} static Rect br(Win*w,int i){return (Rect){w->w-62-i*64,9,56,28};} static Rect sr(int i){return (Rect){8,PTOP+8+P_N*42+i*19,48,17};}
static const int sizes[5]={2,4,8,14,24};
static void flood(Surf*s,int x,int y,u32 c){ u32 o=s->px[y*s->w+x]; if(o==c)return; int cap=s->w*s->h,n=0;int*st=kmalloc((size_t)cap*4);if(!st)return; st[n++]=y*s->w+x;
  while(n){int p=st[--n];if(s->px[p]!=o)continue;int yy=p/s->w,a=p,b=p,r0=yy*s->w,r1=r0+s->w;while(a>r0&&s->px[a-1]==o)a--;while(b<r1-1&&s->px[b+1]==o)b++;for(int i=a;i<=b;i++)s->px[i]=c; for(int d=-1;d<=1;d+=2){int ny=yy+d;if(ny<0||ny>=s->h)continue;bool in=false;for(int i=a;i<=b;i++){int q=i+d*s->w;bool m=s->px[q]==o;if(m&&!in&&n<cap)st[n++]=q;in=m;}}} kfree(st); }
static void shape(Surf*s,Paint*p,int x,int y){ float z=(float)p->size;int x0=MIN(p->sx,x),y0=MIN(p->sy,y),x1=MAX(p->sx,x),y1=MAX(p->sy,y); if(p->tool==P_LINE)g_line(s,(float)p->sx,(float)p->sy,(float)x,(float)y,z,p->col);
  else if(p->tool==P_RECT){g_line(s,(float)x0,(float)y0,(float)x1,(float)y0,z,p->col);g_line(s,(float)x1,(float)y0,(float)x1,(float)y1,z,p->col);g_line(s,(float)x1,(float)y1,(float)x0,(float)y1,z,p->col);g_line(s,(float)x0,(float)y1,(float)x0,(float)y0,z,p->col);}
  else{float cx=(float)(x0+x1)/2,cy=(float)(y0+y1)/2,rx=(float)(x1-x0)/2,ry=(float)(y1-y0)/2,px=cx+rx,py=cy;for(int i=1;i<=48;i++){double a=i*2*PI/48;float qx=cx+rx*(float)k_cos(a),qy=cy+ry*(float)k_sin(a);g_line(s,px,py,qx,qy,z,p->col);px=qx;py=qy;}} }
static void dab(Win*w,Paint*p,int x,int y){ float z=(float)p->size,fx=(float)x+.5f,fy=(float)y+.5f;
  if(p->tool==P_SPRAY){int r=p->size*2+6;for(int i=0;i<p->size*3+10;i++){int a=rnd_range(-r,r),b=rnd_range(-r,r);if(a*a+b*b<=r*r)g_px(&p->c,x+a,y+b,p->col,200);}wm_dirty_rect(w,SIDE+x-r-2,PTOP+y-r-2,2*r+4,2*r+4);p->lx=fx;p->ly=fy;return;}
  g_line(&p->c,p->lx,p->ly,fx,fy,z,p->tool==P_ERASE?0xFFFFFFFFu:p->col); int x0=(int)MIN(p->lx,fx)-p->size,y0=(int)MIN(p->ly,fy)-p->size,x1=(int)MAX(p->lx,fx)+p->size,y1=(int)MAX(p->ly,fy)+p->size;wm_dirty_rect(w,SIDE+x0-2,PTOP+y0-2,x1-x0+4,y1-y0+4);p->lx=fx;p->ly=fy; }
static void p_undo(Win*w,Paint*p){if(p->nu){p->nu--;memcpy(p->c.px,p->undo[p->nu],CWID*CHEI*4);wm_dirty(w);}}
static void p_event(Win*w,Ev*e){ Paint*p=w->data; int x=e->x-SIDE,y=e->y-PTOP; bool in=x>=0&&y>=0&&x<CWID&&y<CHEI;
  if(e->type==EV_DOWN){ if(in){push(p);p->draw=true;p->sx=x;p->sy=y;p->lx=(float)x+.5f;p->ly=(float)y+.5f; if(p->tool==P_FILL){flood(&p->c,x,y,p->col);p->draw=false;wm_dirty(w);} else if(p->tool>=P_LINE&&p->tool<=P_OVAL)memcpy(p->pre.px,p->c.px,CWID*CHEI*4); else dab(w,p,x,y);return;}
    for(int i=0;i<P_N;i++)if(rect_hit(tr(i),e->x,e->y))p->tool=i; for(int i=0;i<16;i++)if(rect_hit(cr(i),e->x,e->y))p->col=pcol[i]; for(int i=0;i<5;i++)if(rect_hit(sr(i),e->x,e->y))p->size=sizes[i];
    if(rect_hit(br(w,0),e->x,e->y))p_save(p);else if(rect_hit(br(w,1),e->x,e->y)){push(p);g_clear(&p->c,0xFFFFFFFFu);}else if(rect_hit(br(w,2),e->x,e->y))p_undo(w,p); wm_dirty(w); }
  else if(e->type==EV_MOVE&&p->draw){ if(p->tool>=P_LINE&&p->tool<=P_OVAL){memcpy(p->c.px,p->pre.px,CWID*CHEI*4);shape(&p->c,p,x,y);wm_dirty(w);}else dab(w,p,x,y); }
  else if(e->type==EV_UP){p->draw=false;wm_dirty(w);} else if(e->type==EV_MOVE||e->type==EV_LEAVE){static bool was;bool bar=e->y<PTOP&&e->y>=0;if(bar||was)wm_dirty_rect(w,0,0,w->w,PTOP);was=bar;}
  else if(e->type==EV_KEY){if((e->mods&MOD_CTRL)&&(e->key|32)=='z')p_undo(w,p);else if((e->mods&MOD_CTRL)&&(e->key|32)=='s')p_save(p);else if(e->key>='1'&&e->key<='7'){p->tool=e->key-'1';wm_dirty(w);}else if(e->key=='['||e->key==']'){p->size=CLAMP(p->size+(e->key==']'?2:-2),2,40);wm_dirty(w);}}
}
static void p_draw(Win*w,Surf*s){ Paint*p=w->data; g_fill(s,0,0,s->w,PTOP,C_PAPER2);g_fill(s,0,PTOP,SIDE,s->h,C_PAPER2); g_blit(s,SIDE,PTOP,&p->c); g_fill(s,SIDE-1,PTOP-1,CWID+1,1,C_PAPER3);g_fill(s,SIDE-1,PTOP-1,1,CHEI+1,C_PAPER3);
  if(s->cx0<SIDE){ for(int i=0;i<P_N;i++){Rect r=tr(i);bool on=p->tool==i;g_rrect(s,r.x,r.y,r.w,r.h,7,on?C_FOX:C_CARD);if(!on)g_rframe(s,r.x,r.y,r.w,r.h,7,C_PAPER3);u32 c=on?C_CARD:C_INK;float cx=(float)r.x+24,cy=(float)r.y+12;
      switch(i){case P_BRUSH:g_line(s,cx+7,cy-6,cx-2,cy+2,2.4f,c);g_circle(s,cx-4,cy+4,3.2f,c);break;case P_SPRAY:for(int q=0;q<9;q++)g_circle(s,cx-8+(float)(q*7%17),cy-6+(float)(q*5%12),1.1f,c);break;case P_LINE:g_line(s,cx-8,cy+5,cx+8,cy-5,2,c);break;case P_RECT:g_frame(s,(int)cx-8,(int)cy-5,17,11,c);break;case P_OVAL:for(int q=0;q<16;q++){double a=q*PI/8,b=a+PI/8;g_line(s,cx+8*(float)k_cos(a),cy+5.5f*(float)k_sin(a),cx+8*(float)k_cos(b),cy+5.5f*(float)k_sin(b),1.4f,c);}break;case P_FILL:g_poly(s,(float[]){cx-6,cy,cx,cy-6,cx+6,cy,cx,cy+6},4,c);g_circle(s,cx+8,cy+4,1.8f,c);break;default:g_poly(s,(float[]){cx-8,cy+3,cx,cy-6,cx+8,cy-2,cx,cy+6},4,c);break;}
      g_textc(s,&f_small,(Rect){r.x,r.y+22,r.w,12},c,tname[i]);}
    for(int i=0;i<5;i++){Rect r=sr(i);if(p->size==sizes[i])g_rrect(s,r.x,r.y,r.w,r.h,5,C_PAPER3);g_line(s,(float)r.x+8,(float)r.y+8.5f,(float)r.x+40,(float)r.y+8.5f,MIN((float)sizes[i]*.55f+.6f,12.f),C_INK);} }
  if(s->cy0<PTOP){ g_rrect(s,10,9,44,28,7,p->col);g_rframe(s,10,9,44,28,7,C_INK2); for(int i=0;i<16;i++){Rect r=cr(i);g_rrect(s,r.x,r.y,r.w,r.h,6,pcol[i]);g_rframe(s,r.x,r.y,r.w,r.h,6,C_PAPER3);if(pcol[i]==p->col)g_rframe(s,r.x-2,r.y-2,r.w+4,r.h+4,8,C_INK);} ui_button(s,w,br(w,0),"Save",1);ui_button(s,w,br(w,1),"Clear",0);ui_button(s,w,br(w,2),"Undo",0); }
}
static void p_icon(Surf*s){g_vgrad(s,0,0,48,48,0xFFF8F1E2u,0xFFE4D6BAu);g_ellipse(s,23,25,15,12.5f,0xFFB98A55u);g_circle(s,30,30,3.6f,0xFFEBDFC8u);g_circle(s,15,23,3,C_FOX);g_circle(s,21,17,3,C_GOLD);g_circle(s,29,18,3,C_TEAL);g_circle(s,17,30,3,C_PLUM);g_line(s,24,27,39,9,3,C_INK);}
const App app_paint={"paint","Paint",SIDE+CWID,PTOP+CHEI,0,0,0,p_open,p_close,p_event,p_draw,NULL,p_icon};

// ---- Calculator ----------------------------------------------------------
typedef struct { char in[80]; char res[48]; char tape[4][100]; double ans; bool done,err; int flash; float ft; } Calc;
static const char*const key[6][5]={{"sin","cos","tan","ln","sqrt"},{"(",")","^","!","C"},{"7","8","9","/","<"},{"4","5","6","*","pi"},{"1","2","3","-","ans"},{"0",".","%","+","="}};
static Rect kr(int r,int c){return (Rect){14+c*62,156+r*44,56,38};}
static void c_open(Win*w,const char*a){(void)a;if(!w->data)w->data=kzalloc(sizeof(Calc));}
static void preview(Calc*c){double v;const char*e;char t[200];int n=0;for(const char*p=c->in;*p&&n<170;){if(!strncmp(p,"ans",3)){t[n++]='(';fmt_num(t+n,30,c->ans);n=n+strlen(t+n);t[n++]=')';p+=3;}else t[n++]=*p++;}t[n]=0;c->err=!eval_expr(t,&v,&e);if(!*c->in){c->res[0]=0;c->err=false;}else if(c->err)strlcpy(c->res,c->done?e:"",48);else fmt_num(c->res,48,v);}
static void c_press(Win*w,const char*k){ Calc*c=w->data; int l=strlen(c->in);
  if(!strcmp(k,"C")){c->in[0]=0;c->done=false;} else if(!strcmp(k,"<")){if(c->done){c->in[0]=0;c->done=false;}else if(l){l--;while(l&&c->in[l]>='a'&&c->in[l-1]>='a')l--;c->in[l]=0;}}
  else if(!strcmp(k,"=")){ if(!l)return; c->done=true;preview(c); if(!c->err){double v;const char*e;eval_expr(c->res,&v,&e);for(int i=0;i<3;i++)strlcpy(c->tape[i],c->tape[i+1],100);snprintf_(c->tape[3],100,"%.40s = %s",c->in,c->res);c->ans=v;}else snd_error();wm_dirty(w);return; }
  else{ if(c->done){c->done=false;char f=k[0];if(!c->err&&(f=='+'||f=='-'||f=='*'||f=='/'||f=='^'||f=='%'||f=='!'))strlcpy(c->in,"ans",80);else c->in[0]=0;} if(strlen(c->in)<70){strlcat(c->in,k,80);if(k[0]>='a'&&strcmp(k,"pi")&&strcmp(k,"ans"))strlcat(c->in,"(",80);} }
  preview(c);wm_dirty(w); }
static void c_event(Win*w,Ev*e){ Calc*c=w->data; if(e->type==EV_DOWN){for(int r=0;r<6;r++)for(int k=0;k<5;k++)if(rect_hit(kr(r,k),e->x,e->y))c_press(w,key[r][k]);wm_dirty(w);}
  else if(e->type==EV_KEY){char b[2]={(char)e->key,0};if(e->key=='\n')c_press(w,"=");else if(e->key=='\b')c_press(w,"<");else if(e->key==27)c_press(w,"C");else if(e->key<128&&strchr("0123456789+-*/^%!().=",e->key))c_press(w,b);else if(e->key>='a'&&e->key<='z'){if(c->done){c->in[0]=0;c->done=false;}if(strlen(c->in)<70)strlcat(c->in,b,80);preview(c);wm_dirty(w);}else return;for(int r=0;r<6;r++)for(int k=0;k<5;k++)if(!strcmp(key[r][k],e->key=='\n'?"=":e->key=='\b'?"<":b)){c->flash=r*5+k+1;c->ft=.12f;}}
  else if(e->type==EV_MOVE||e->type==EV_UP||e->type==EV_LEAVE)wm_dirty(w); }
static void c_tick(Win*w,float dt){Calc*c=w->data;if(c->flash){c->ft-=dt;if(c->ft<0)c->flash=0;wm_dirty(w);}}
static void c_draw(Win*w,Surf*s){ Calc*c=w->data; g_clear(s,C_PAPER); g_rrect(s,14,12,s->w-28,130,10,C_TEALD); for(int i=0;i<4;i++)g_text(s,&f_small,s->w-28-text_w(&f_small,c->tape[i]),22+i*15,with_alpha(0xFFA9C4BFu,90+i*45),c->tape[i]);
  int iw=text_w(&f_ui,c->in),x=MIN(28,s->w-30-iw); g_clip(s,20,12,s->w-40,130); g_text(s,&f_ui,x,90,0xFFCFE0D8u,*c->in?c->in:"Type or tap a sum"); const Font*f=text_w(&f_head,c->res)>s->w-60?&f_bold:&f_head; g_text(s,f,s->w-28-text_w(f,c->res),114,c->err?0xFFF2A07Cu:C_PAPER,c->res); g_noclip(s);
  for(int r=0;r<6;r++)for(int k=0;k<5;k++){Rect q=kr(r,k);bool num=r>=2&&k<3;int st=r==5&&k==4?1:num?0:(r>=2&&k==3)?2:3;if(c->flash==r*5+k+1)st=4;ui_button(s,w,q,key[r][k][0]=='<'?"Del":key[r][k],st);} }
static void c_icon(Surf*s){g_vgrad(s,0,0,48,48,0xFF3D8287u,0xFF245459u);g_rrect(s,11,8,26,32,4,C_PAPER);g_rrect(s,14,11,20,8,2,C_TEALD);for(int r=0;r<3;r++)for(int c=0;c<3;c++)g_rrect(s,14+c*7,22+r*6,6,4,1,c==2?C_FOX:0xFFB9AE97u);}
const App app_calc={"calc","Calculator",332,432,0,0,0,c_open,NULL,c_event,c_draw,c_tick,c_icon};
