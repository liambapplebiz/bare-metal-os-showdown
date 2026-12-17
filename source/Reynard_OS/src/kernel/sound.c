// Reynard OS - Sound Blaster 16 driver (ISA DMA 5, IRQ 5), polyphonic software
// synthesiser, and a PC speaker fallback that follows the same note queue.
#include "kernel.h"
#define RATE 44100
#define HALF 1024                       // frames per half buffer (23 ms)
bool sb16_ok,sound_on=true; s16 snd_scope[1024]; volatile u32 snd_scope_pos;
const char*const instr_name[I_COUNT]={"Music box","Plucked lute","Reed organ","Chiptune","Bass","Noise"};
static s16 dma[HALF*4] __attribute__((aligned(16384))); // 8 KiB, never crosses a 128 KiB page
static Sem audio_sem; static volatile u32 half_no; static s16 sine[2048];
typedef struct { bool on; u8 instr; int pan; u32 ph,inc,ph2,inc2,ph3,inc3,lfsr; s32 delay,hold; float env,amp,atk,dec,rel,env2,dec2; u64 spk_on,spk_off; u16 spk_div; s16*ks; int ks_n,ks_i; } Voice;
#define NV 24
static Voice v[NV]; static s16 ksbuf[NV][1100]; static int nextv;

static bool dsp_w(u8 b){for(int i=0;i<100000;i++)if(!(inb(0x22C)&0x80)){outb(0x22C,b);return true;}return false;}
static int dsp_r(void){for(int i=0;i<100000;i++)if(inb(0x22E)&0x80)return inb(0x22A);return -1;}
static void sb_irq(void){ inb(0x22F); half_no++; sem_post(&audio_sem); }

static void mix_block(s16*out,int n){ // n stereo frames, rendered in 64-frame control blocks
  static s32 acc[128];
  for(int base=0;base<n;base+=64){
    memset(acc,0,sizeof acc);
    for(int k=0;k<NV;k++){ Voice*o=&v[k]; if(!o->on)continue;
      if(o->delay>=64){o->delay-=64;continue;} int st=o->delay>0?o->delay:0; o->delay=0;
      float target=o->env; if(o->atk>0){target+=o->atk;if(target>=1){target=1;o->atk=0;}} else target*=o->hold>0?o->dec:o->rel;
      o->hold-=64; s32 g=(s32)(o->env*o->amp*32768),g1=(s32)(target*o->amp*32768),dg=(g1-g)/64; o->env=target; if(st)g=g1,dg=0;
      s32 m2=(s32)(o->env2*32768); o->env2*=o->dec2; int pl=256-MAX(o->pan,0),pr=256+MIN(o->pan,0);
      for(int i=st;i<64;i++){ s32 s=0;
        switch(o->instr){
          case I_BELL: s=sine[o->ph>>21]+((sine[o->ph2>>21]*m2)>>16)+((sine[o->ph3>>21]*(m2>>1))>>17); o->ph2+=o->inc2;o->ph3+=o->inc3; break;
          case I_PLUCK:{ int j=o->ks_i+1;if(j>=o->ks_n)j=0; s=o->ks[o->ks_i]; o->ks[o->ks_i]=(s16)(((s32)o->ks[o->ks_i]+o->ks[j])*510>>10); o->ks_i=j; s=s*3/2; break; }
          case I_ORGAN: s=(sine[o->ph>>21]>>1)+(sine[(o->ph*2)>>21]>>2)+(sine[(o->ph*3)>>21]>>3)+(sine[o->ph2>>21]>>2); o->ph2+=o->inc2; break;
          case I_CHIP: s=(o->ph>>30)?-7000:15000; break;
          case I_BASS:{ s32 t=(s32)(o->ph>>15)-65536; t=(t<0?-t:t)-32768; s=(t*3>>2)+(sine[o->ph>>21]>>2); break; }
          default: if((o->ph+o->inc)<o->ph){o->lfsr=(o->lfsr>>1)^((o->lfsr&1)?0xB400u:0);} s=(s32)(o->lfsr&0x7FFF)-16384; break;
        }
        o->ph+=o->inc; s=(s>>1)*(g>>4)>>10; g+=dg; acc[i*2]+=s*pl>>8; acc[i*2+1]+=s*pr>>8;
      }
      if(o->atk<=0&&o->env<0.0008f)o->on=false;
    }
    for(int i=0;i<64;i++){ for(int c=0;c<2;c++){s32 s=acc[i*2+c]; if(s>24000)s=24000+(s-24000)/4; if(s<-24000)s=-24000+(s+24000)/4; *out++=(s16)CLAMP(s,-32767,32767);} 
      snd_scope[(snd_scope_pos+(u32)i)&1023]=out[-2]; }
    snd_scope_pos+=64;
  }
}
static void audio_thread(void*a){(void)a; for(;;){ sem_wait(&audio_sem); while(audio_sem.count>0)sem_wait(&audio_sem); mix_block(dma+((half_no&1)?0:HALF*2),HALF); } }

void sound_init(void){
  for(int i=0;i<2048;i++)sine[i]=(s16)(k_sin(i*2*PI/2048)*28000);
  outb(0x226,1);for(int i=0;i<20;i++)inb(0x80);outb(0x226,0);
  if(dsp_r()!=0xAA){klog("sound: no SB16, using PC speaker");return;}
  dsp_w(0xE1);int maj=dsp_r(),min=dsp_r(); if(maj<4){klog("sound: DSP %d.%d too old",maj,min);return;}
  outb(0x224,0x80);outb(0x225,2); outb(0x224,0x81);outb(0x225,0x22); outb(0x224,0x22);outb(0x225,0xFF);
  sb16_ok=true; klog("sound: Sound Blaster 16, DSP %d.%d, IRQ 5, DMA 5",maj,min);
}
void sound_start(void){
  if(!sb16_ok)return; thread_create("audio",audio_thread,NULL,PRI_HIGH,32768); irq_install(5,sb_irq,"Sound Blaster");
  u64 p=(u64)dma; u32 words=HALF*4-1;
  outb(0xD4,5);outb(0xD8,0);outb(0xD6,0x59);outb(0xC4,(u8)(p>>1));outb(0xC4,(u8)(p>>9));outb(0xC6,(u8)words);outb(0xC6,(u8)(words>>8));outb(0x8B,(u8)(p>>16));outb(0xD4,1);
  dsp_w(0xD1);dsp_w(0x41);dsp_w(RATE>>8);dsp_w(RATE&0xFF);dsp_w(0xB6);dsp_w(0x30);u32 c=HALF*2-1;dsp_w((u8)c);dsp_w((u8)(c>>8));
}
void snd_note(int ins,float midi,int vol,int ms,int delay,int pan){
  if(!sound_on)return; double hz=440*k_pow(2,(midi-69)/12); u64 f=irq_save();
  int k=-1; for(int i=0;i<NV;i++){int j=(nextv+i)%NV;if(!v[j].on){k=j;break;}} if(k<0)k=nextv; nextv=(k+1)%NV;
  Voice*o=&v[k]; memset(o,0,sizeof*o); o->instr=(u8)ins;o->pan=CLAMP(pan,-200,200);o->inc=(u32)(hz*4294967296.0/RATE);o->delay=delay*RATE/1000;o->hold=ms*RATE/1000;
  float amp=(float)vol/255; 
  #define DEC(t) (float)k_exp(-64.0/(RATE*(t)))
  switch(ins){
    case I_BELL: o->amp=amp*.42f;o->atk=.34f;o->dec=DEC(.55);o->rel=DEC(.30);o->inc2=(u32)(o->inc*4.02);o->inc3=(u32)(o->inc*9.1);o->env2=1;o->dec2=DEC(.09);break;
    case I_PLUCK: o->amp=amp*.6f;o->atk=1;o->dec=DEC(.9);o->rel=DEC(.10);o->ks=ksbuf[k];o->ks_n=CLAMP((int)(RATE/hz),2,1100);
      {s32 lp=0,l2=0;for(int i=0;i<o->ks_n;i++){lp=(lp*3+((s32)(rnd()&0xFFFF)-32768))/4;l2=(l2+lp)/2;o->ks[i]=(s16)CLAMP(l2*7/4,-32000,32000);}} // softened noise burst: a finger, not a plectrum
      break;
    case I_ORGAN: o->amp=amp*.34f;o->atk=.06f;o->dec=1;o->rel=DEC(.06);o->inc2=(u32)(o->inc*1.006);break;
    case I_CHIP: o->amp=amp*.22f;o->atk=1;o->dec=DEC(.5);o->rel=DEC(.03);break;
    case I_BASS: o->amp=amp*.6f;o->atk=.25f;o->dec=DEC(.5);o->rel=DEC(.05);break;
    default: o->amp=amp*.3f;o->atk=1;o->dec=DEC(.05);o->rel=DEC(.02);o->lfsr=0xACE1;break;
  }
  u64 t=now_us(); o->spk_on=t+(u64)delay*1000; o->spk_off=o->spk_on+(u64)MIN(ms,260)*1000; o->spk_div=(u16)CLAMP(1193182/MAX(hz,20.0),20,65535); o->on=true;
  irq_restore(f);
}
void snd_stop_all(void){u64 f=irq_save();for(int i=0;i<NV;i++)v[i].on=false;irq_restore(f);}
// Speaker arbitration: the most recently started note wins the single voice.
void spk_tick(void){
  static u16 cur; if(sb16_ok)return; u64 t=now_us(),bt=0; u16 d=0;
  for(int i=0;i<NV;i++)if(v[i].on){ if(t>=v[i].spk_off)v[i].on=false; else if(t>=v[i].spk_on&&v[i].spk_on>=bt){bt=v[i].spk_on;d=v[i].spk_div;} }
  if(d==cur)return; cur=d;
  if(d){outb(0x43,0xB6);outb(0x42,(u8)d);outb(0x42,(u8)(d>>8));outb(0x61,inb(0x61)|3);}else outb(0x61,inb(0x61)&0xFC);
}
void snd_click(void){ if(sb16_ok){snd_note(I_BELL,96,46,12,0,0);snd_note(I_NOISE,96,40,4,0,0);} else snd_note(I_CHIP,96,60,8,0,0); }
void snd_error(void){ snd_note(I_PLUCK,50,170,150,0,0);snd_note(I_PLUCK,49,150,150,90,0); }
void snd_chime(void){ // a lantern being lit: open fifth, then a rising D add9 arpeggio
  static const struct{float n;s16 at,vol,pan;}c[]={{50,0,150,0},{57,0,110,-60},{62,120,130,60},{66,240,130,-90},{69,360,140,90},{76,480,150,-40},{78,620,120,60},{81,760,150,0},{86,920,110,0}};
  for(int i=0;i<LEN(c);i++)snd_note(i<2?I_PLUCK:I_BELL,c[i].n,c[i].vol,1500,c[i].at,c[i].pan);
}
