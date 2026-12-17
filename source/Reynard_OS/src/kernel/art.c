// Reynard OS - procedural artwork: fox mark, paper-cut wallpaper, sprites.
#include "kernel.h"
// Faceted fox head on a 100 x 100 grid. `parts` limits how many facets are drawn (splash animation).
void art_fox_head(Surf*s,float x,float y,float sz,int parts){
  static const struct{u32 c;s8 n;s8 p[12];}f[]={
    {C_FOXD,3,{9,4,40,30,11,50}},{C_FOXD,3,{91,4,60,30,89,50}},{0xFF3B1E1Au,3,{15,15,33,31,16,42}},{0xFF3B1E1Au,3,{85,15,67,31,84,42}},
    {C_FOX,4,{11,50,40,30,51,30,51,94}},{C_FOX,4,{89,50,60,30,49,30,49,94}},{0xFFF08A45u,4,{40,30,60,30,66,58,50,94}},{0xFFF08A45u,3,{40,30,34,58,50,94}},
    {0xFFF9A868u,3,{40,30,60,30,50,52}},{C_PAPER,4,{6,50,20,52,36,62,50,94}},{0xFFE3D6BFu,4,{94,50,80,52,64,62,50,94}},
    {C_INK,3,{25,55,39,60,33,63}},{C_INK,3,{75,55,61,60,67,63}},{C_INK,4,{42,82,58,82,51,95,49,95}},
  };
  float k=sz/100; for(int i=0;i<LEN(f)&&i<parts;i++)g_polyt(s,f[i].p,f[i].n,x,y,k,k,f[i].c);
}
void art_grapes(Surf*s,float x,float y,float k){
  static const s8 g[]={0,0,8,0,16,0,4,7,12,7,8,14}; g_line(s,x+8*k,y-3*k,x+9*k,y-10*k,2*k,0xFF6B4A2Bu); g_ellipse(s,x+14*k,y-7*k,5*k,3*k,C_MOSS);
  for(int i=0;i<6;i++){g_circle(s,x+(float)g[i*2]*k,y+(float)g[i*2+1]*k,4.6f*k,i&1?0xFF6A2F60u:0xFF85407Au);g_circle(s,x+((float)g[i*2]-1.4f)*k,y+((float)g[i*2+1]-1.4f)*k,1.2f*k,0xFFC993BEu);}
}
void art_pine(Surf*s,float x,float y,float h,u32 c){
  g_line(s,x,y,x,y-h*.3f,h*.05f+1,shade(c,-25));
  for(int i=0;i<4;i++){float b=y-h*(.12f+.2f*(float)i),w=h*(.25f-.048f*(float)i),t=b-h*.34f;float p[]={x,t,x+w,b,x+w*.45f,b-h*.035f,x,b+h*.01f,x-w*.45f,b-h*.035f,x-w,b};g_poly(s,p,6,c);}
}
// Running fox, facing right. pose 0 = run cycle, 1 = leap, 2 = tumble.
void art_fox_run(Surf*s,float x,float y,float k,float ph,int pose){
  float sn=(float)k_sin(ph),cs=(float)k_cos(ph),bob=pose?0:sn*1.5f*k; y+=bob; u32 leg=0xFF4A2418u; float a=pose==1?9:sn*9,b=pose==1?-9:-sn*9,c=pose==1?10:cs*9,d=pose==1?-7:-cs*9; float ft=26*k-bob,lift=pose==1?-6*k:0;
  g_line(s,x+12*k,y+14*k,x+(12+c)*k,y+ft+lift,3.4f*k,shade(leg,-15)); g_line(s,x+40*k,y+14*k,x+(42+d)*k+(pose==1?9*k:0),y+ft+lift,3.4f*k,shade(leg,-15));
  float tw=(pose==1?-5:cs*3)*k; float tail[]={x+8*k,y+6*k,x-8*k,y-4*k+tw,x-26*k,y-3*k+tw,x-34*k,y+3*k+tw,x-22*k,y+9*k+tw,x-6*k,y+12*k}; g_poly(s,tail,6,C_FOX); float tip[]={x-26*k,y-3*k+tw,x-36*k,y+3*k+tw,x-22*k,y+9*k+tw,x-23*k,y+3*k+tw};g_poly(s,tip,4,C_PAPER);
  float body[]={x+4*k,y+4*k,x+20*k,y,x+38*k,y-1*k,x+48*k,y+4*k,x+46*k,y+14*k,x+30*k,y+17*k,x+12*k,y+17*k,x+4*k,y+12*k};g_poly(s,body,8,C_FOX); float bel[]={x+46*k,y+9*k,x+46*k,y+15*k,x+30*k,y+18*k,x+16*k,y+17*k,x+32*k,y+13*k};g_poly(s,bel,5,C_PAPER);
  g_line(s,x+10*k,y+14*k,x+(10+a)*k,y+ft+lift,3.8f*k,leg); g_line(s,x+42*k,y+13*k,x+(43+b)*k+(pose==1?12*k:0),y+ft+lift,3.8f*k,leg);
  float hx=x+44*k,hy=y-9*k; float ear2[]={hx+4*k,hy+2*k,hx+3*k,hy-10*k,hx+11*k,hy};g_poly(s,ear2,3,C_FOXD);
  float head[]={hx-2*k,hy+4*k,hx+6*k,hy-2*k,hx+15*k,hy,hx+29*k,hy+10*k,hx+14*k,hy+16*k,hx+2*k,hy+16*k};g_poly(s,head,6,C_FOX); float ch[]={hx+29*k,hy+10*k,hx+14*k,hy+16*k,hx+3*k,hy+16*k,hx+12*k,hy+9*k};g_poly(s,ch,4,C_PAPER);
  float ear[]={hx+7*k,hy+1*k,hx+9*k,hy-11*k,hx+15*k,hy+1*k};g_poly(s,ear,3,C_FOX); g_circle(s,hx+28.5f*k,hy+9.6f*k,1.8f*k,C_INK); if(pose==2){g_line(s,hx+11*k,hy+4*k,hx+15*k,hy+8*k,1.2f*k,C_INK);g_line(s,hx+15*k,hy+4*k,hx+11*k,hy+8*k,1.2f*k,C_INK);}else g_circle(s,hx+14*k,hy+6*k,1.5f*k,C_INK);
}
// ---- wallpaper -----------------------------------------------------------
const char*const theme_name[3]={"Dusk","Moonlight","Morning"};
typedef struct { u32 sky[4],disc,halo,star; float dx,dy,dr; u32 layer[6]; u32 pine; } Pal;
static const Pal pals[3]={
 {{0xFF18333Du,0xFF3C6E73u,0xFFE4A97Au,0xFFF3C792u},0xFFFBE6C0u,0xFFF6C48Au,0xFFF4E6CCu,.695f,.43f,74,{0xFFC98B6Cu,0xFF9C6F66u,0xFF5E6463u,0xFF3A5557u,0xFF264247u,0xFF172E35u},0xFF12272Eu},
 {{0xFF0B1822u,0xFF15303Eu,0xFF2B5160u,0xFF47707Au},0xFFF1EFDFu,0xFF7FA3A6u,0xFFE6EDE6u,.66f,.30f,52,{0xFF3C616Bu,0xFF2F505Au,0xFF244049u,0xFF1A323Bu,0xFF12262Eu,0xFF0B1A21u},0xFF081419u},
 {{0xFF86B5B5u,0xFFB9D2C6u,0xFFF2E3C4u,0xFFF8D9B0u},0xFFFFF7E2u,0xFFFCE4B4u,0x00FFFFFFu,.62f,.46f,66,{0xFFD9BFA0u,0xFFAFB99Du,0xFF84A08Au,0xFF5D8577u,0xFF3F695Fu,0xFF294C48u},0xFF1F3D3Bu}};
static float vnoise(u32 sd,float x){ int i=(int)k_floor(x);float f=x-(float)i;f=f*f*(3-2*f); u32 a=((u32)i+sd)*2654435761u,b=((u32)i+1+sd)*2654435761u;a^=a>>15;a*=2246822519u;a^=a>>13;b^=b>>15;b*=2246822519u;b^=b>>13; return ((float)(a&0xFFFF)*(1-f)+(float)(b&0xFFFF)*f)/65535; }
static void seated_fox(Surf*s,float x,float y,float k){ // looking left, toward the light
  static const s8 tail[]={20,0,34,-6,44,-20,42,-34,34,-40,32,-28,24,-16,12,-8}; static const s8 tip[]={42,-34,34,-40,33,-31,38,-27}; static const s8 body[]={-12,0,-11,-22,-9,-40,-2,-50,8,-48,17,-34,23,-16,22,0}; static const s8 chest[]={-12,0,-11,-22,-10,-40,-4,-38,-3,-20,-6,0};
  static const s8 head[]={-30,-52,-14,-62,-4,-66,9,-62,10,-50,0,-42,-14,-45}; static const s8 cheek[]={-30,-52,-14,-45,0,-42,-6,-51}; static const s8 e1[]={-8,-63,-7,-80,3,-64}; static const s8 e2[]={1,-64,7,-79,11,-60};
  g_polyt(s,tail,8,x,y,k,k,C_FOXD);g_polyt(s,tip,4,x,y,k,k,C_PAPER);g_polyt(s,e2,3,x,y,k,k,C_FOXD);g_polyt(s,body,8,x,y,k,k,C_FOX);g_polyt(s,chest,6,x,y,k,k,C_PAPER);g_polyt(s,e1,3,x,y,k,k,C_FOX);g_polyt(s,head,7,x,y,k,k,C_FOX);g_polyt(s,cheek,4,x,y,k,k,C_PAPER);
  g_circle(s,x-29.5f*k,y-52*k,2*k,C_INK);g_line(s,x-13*k,y-56*k,x-9*k,y-55*k,1.6f*k,C_INK); g_line(s,x-9*k,y-1*k,x-9*k,y-16*k,1.2f*k,C_FOXD);
}
void art_wallpaper(Surf*s,int th){
  const Pal*p=&pals[th%3]; int W=s->w,H=s->h; float S=(float)H/800; int hz=H*62/100; u32 r=0x1234567;
  for(int y=0;y<H;y++){ // three-stop gradient, dithered so it never bands
    int t=MIN(y*768/hz,767),k=t>>8,f=t&255; u32 a=p->sky[k],b=p->sky[k+1]; int ch[3],dl[3]; for(int c=0;c<3;c++){int sh=16-8*c;int u=(int)(a>>sh&255),v=(int)(b>>sh&255);ch[c]=(u<<8)+(v-u)*f;dl[c]=0;} (void)dl;
    u32*o=s->px+y*s->stride; for(int x=0;x<W;x+=2){r^=r<<13;r^=r>>17;r^=r<<5;int d=(int)(r&255);u32 c=0xFF000000u|(u32)((ch[0]+d)>>8)<<16|(u32)((ch[1]+d)>>8)<<8|(u32)((ch[2]+d)>>8);d=(int)(r>>8&255);o[x]=c;if(x+1<W)o[x+1]=0xFF000000u|(u32)((ch[0]+d)>>8)<<16|(u32)((ch[1]+d)>>8)<<8|(u32)((ch[2]+d)>>8);}
  }
  u32 sv=77; for(int i=0;i<150&&(p->star>>24);i++){sv=sv*1664525+1013904223;float x=(float)(sv>>8&0xFFFF)/65536*(float)W;sv=sv*1664525+1013904223;float q=(float)(sv>>8&0xFFFF)/65536;float y=q*q*(float)H*.42f;sv=sv*1664525+1013904223;g_circle(s,x,y,.5f+(float)(sv>>12&255)/256*1.0f,with_alpha(p->star,(int)(210*(1-y/((float)H*.45f)))));}
  float cx=(float)W*p->dx,cy=(float)H*p->dy,R=p->dr*S;
  for(int i=5;i>=1;i--)g_circle(s,cx,cy,R+(float)i*(float)(i+3)*7.5f*S,with_alpha(p->halo,26+(5-i)*9)); // paper-cut halo
  g_circle(s,cx,cy,R,p->disc); if(th%3==1){g_circle(s,cx-16*S,cy-10*S,9*S,0x22405860);g_circle(s,cx+14*S,cy+14*S,13*S,0x1E405860);g_circle(s,cx+12*S,cy-20*S,5*S,0x22405860);}
  static const struct{float base,amp,freq;u32 seed;bool peak;}L[6]={{.585f,.17f,3.1f,11,1},{.665f,.15f,4.2f,57,1},{.715f,.085f,3.4f,131,0},{.785f,.075f,4.6f,211,0},{.855f,.06f,3.0f,307,0},{.955f,.085f,1.7f,411,0}};
  static float rg[4096]; W=MIN(W,4096);
  for(int l=0;l<6;l++){
    for(int x=0;x<W;x++){ float u=(float)x/(float)W*L[l].freq,n; if(L[l].peak){float a=vnoise(L[l].seed,u*2),b=vnoise(L[l].seed+9,u*5);float m=1-fabs_(2*a-1);n=m*.72f+b*.28f;n+=vnoise(L[l].seed+31,u*22)*.07f;}else n=vnoise(L[l].seed,u*1.6f)*.8f+vnoise(L[l].seed+5,u*5)*.2f+(l>=2&&l<5?vnoise(L[l].seed+77,u*70)*.05f:0);
      rg[x]=(float)H*(L[l].base-L[l].amp*(n-.35f)); }
    u32 c0=shade(p->layer[l],5),c1=l<5?mix(p->layer[l],p->layer[MAX(l-1,0)],70):shade(p->layer[l],-30);
    for(int y=MAX(0,(int)((float)H*(L[l].base-L[l].amp))-14);y<H;y++){ u32 c=mix(c0,c1,(u32)CLAMP((int)(((float)y-(float)H*(L[l].base-L[l].amp*.6f))*255/((float)H*.22f)),0,255)); u32*o=s->px+y*s->stride; float fy=(float)y;
      for(int x=0;x<W;x++){float d=fy-rg[x]; if(d>=4){o[x]=c;continue;} if(d<=-12)continue; float sl=fabs_(rg[MIN(x+1,W-1)]-rg[MAX(x-1,0)])*.5f,w=sl<1?1:MIN(sl,6.f); u32 cov=(u32)CLAMP((int)((d/w+.5f)*256),0,256); // slope-aware edge coverage
          u32 bg=d<0?mix(o[x],0xFF0A1418u,(u32)((12+d)*4.6f)):mix(o[x],0xFF0A1418u,55),fg=shade(c,(int)((4-MAX(d,0.f))*2)); o[x]=cov>=256?fg:mix(bg,fg,cov); } }
    if(l==3||l==4)for(int i=0;i<(l==3?46:30);i++){sv=sv*1664525+1013904223;int x=(int)((sv>>8)%(u32)W);sv=sv*1664525+1013904223;float h=(l==3?26.f:48.f)*S*(.7f+(float)(sv>>10&255)/400);art_pine(s,(float)x,rg[x]+4,h,shade(p->layer[l],-9));}
    if(l==5){ int fx=W*79/100; seated_fox(s,(float)fx,rg[fx]+5,1.12f*S);
      static const s16 tr[][2]={{15,235},{62,165},{112,205},{188,120},{958,245},{905,180},{992,150},{860,118}}; for(int i=0;i<LEN(tr);i++){int x=tr[i][0]*W/1000;art_pine(s,(float)x,rg[MIN(x,W-1)]+9,(float)tr[i][1]*S,i&1?p->pine:shade(p->pine,4));}
      for(int i=0;i<120;i++){sv=sv*1664525+1013904223;int x=(int)((sv>>8)%(u32)W);float h=(5+(float)(sv>>4&7))*S,le=(float)((int)(sv>>20&7)-3);g_line(s,(float)x,rg[x]+1,(float)x+le,rg[x]-h,1.2f,p->layer[5]);} }
  }
}
