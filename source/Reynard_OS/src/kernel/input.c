// Reynard OS - i8042 controller, PS/2 keyboard (set 1), PS/2 IntelliMouse, and
// the VMware absolute-pointer backdoor so QEMU users need no mouse grab.
#include "kernel.h"
volatile bool key_state[256]; bool mouse_wheel_ok,vmmouse_ok;
static KeyEv kq[128]; static volatile u32 kh,kt; static MouseEv mq[512]; static volatile u32 mh,mt;
static u8 mods; static bool ext;
static const char lo[]="\0\x1b" "1234567890-=\b\tqwertyuiop[]\n\0asdfghjkl;'`\0\\zxcvbnm,./\0*\0 ";
static const char hi[]="\0\x1b" "!@#$%^&*()_+\b\tQWERTYUIOP{}\n\0ASDFGHJKL:\"~\0|ZXCVBNM<>?\0*\0 ";
static void kbd_push(u16 key,u8 sc,bool down){u32 n=(kh+1)%128;if(n==kt)return;kq[kh]=(KeyEv){key,sc,mods,down};kh=n;}
static void kbd_byte(u8 b){
  if(b==0xE0){ext=true;return;} if(b==0xE1||b==0xFA||b==0xFE||b==0)return; // 0xAA is left Shift going up, so it must pass
  bool down=!(b&0x80); u8 c=b&0x7F; u8 sc=c|(ext?0x80:0); bool e=ext; ext=false; u16 key=0;
  if(e&&(c==0x2A||c==0x36))return; // fake shifts
  key_state[sc]=down;
  if(c==0x2A||c==0x36){mods=down?mods|MOD_SHIFT:mods&~MOD_SHIFT;key=K_SHIFT;}
  else if(c==0x1D){mods=down?mods|MOD_CTRL:mods&~MOD_CTRL;key=K_CTRL;}
  else if(c==0x38){mods=down?mods|MOD_ALT:mods&~MOD_ALT;key=K_ALT;}
  else if(c==0x3A){if(down)mods^=MOD_CAPS;key=K_CAPS;}
  else if(c>=0x3B&&c<=0x44)key=(u16)(K_F1+c-0x3B);
  else if(c==0x57||c==0x58)key=(u16)(K_F11+c-0x57);
  else if(e||(c>=0x47&&c<=0x53)){
    static const u16 pad[]={K_HOME,K_UP,K_PGUP,'-',K_LEFT,'5',K_RIGHT,'+',K_END,K_DOWN,K_PGDN,K_INS,K_DEL};
    if(c>=0x47&&c<=0x53)key=pad[c-0x47]; else if(c==0x1C)key='\n'; else if(c==0x35)key='/'; else if(c==0x5B||c==0x5C)key=K_WIN;
  } else if(c<sizeof lo-1){
    key=(u8)((mods&MOD_SHIFT)?hi[c]:lo[c]);
    if(mods&MOD_CAPS){if(key>='a'&&key<='z')key-=32;else if(key>='A'&&key<='Z')key+=32;}
  }
  if(key)kbd_push(key,sc,down);
}
static void mq_push(MouseEv e){u32 n=(mh+1)%512;if(n==mt)return;mq[mh]=e;mh=n;}

// ---- VMware backdoor -----------------------------------------------------
static void vmcall(u32 cmd,u32*a,u32*b,u32*c,u32*d){__asm__ volatile("inl %%dx,%%eax":"=a"(*a),"=b"(*b),"=c"(*c),"=d"(*d):"a"(0x564D5868),"b"(*b),"c"(cmd),"d"(0x5658));}
static void vm_init(void){
  u32 a,b=0,c,d; vmcall(10,&a,&b,&c,&d); if(b!=0x564D5868||a==0xFFFFFFFF)return;
  b=0x45414552;vmcall(41,&a,&b,&c,&d); b=0;vmcall(40,&a,&b,&c,&d); if((a&0xFFFF)==0||(a>>16)==0xFFFF)return;
  b=1;vmcall(39,&a,&b,&c,&d); b=0x53424152;vmcall(41,&a,&b,&c,&d); vmmouse_ok=true;
}
static u32 vm_lx,vm_ly; static u8 ps_btn,vm_btn;
static void vm_drain(void){
  for(int i=0;i<64;i++){ u32 a,b=0,c,d; vmcall(40,&a,&b,&c,&d); if((a>>16)==0xFFFF||(a&0xFFFF)<4)return;
    b=4;vmcall(39,&a,&b,&c,&d); // a=status b=x c=y d=z
    vm_btn=(u8)((a&0x20?1:0)|(a&0x10?2:0)|(a&0x08?4:0));
    MouseEv e={0,0,(s8)(s32)d,(u8)(ps_btn|vm_btn),false,0,0};
    b&=0xFFFF;c&=0xFFFF;
    if(b!=vm_lx||c!=vm_ly){e.abs=true;e.ax=(int)b;e.ay=(int)c;vm_lx=b;vm_ly=c;}
    mq_push(e); }
}
static u8 pk[4]; static int pn;
static void mouse_byte(u8 b){
  if(pn==0&&!(b&8))return; // resync
  pk[pn++]=b; if(pn<(mouse_wheel_ok?4:3))return; pn=0;
  if(vmmouse_ok)vm_drain();
  if(pk[0]&0xC0)return;
  int dx=pk[1]-((pk[0]&0x10)?256:0),dy=pk[2]-((pk[0]&0x20)?256:0); u8 nb=pk[0]&7; int dz=0;
  if(mouse_wheel_ok&&!vmmouse_ok){dz=pk[3]&15;if(dz&8)dz-=16;}
  if(dx||dy||dz||nb!=ps_btn){ps_btn=nb;mq_push((MouseEv){(s16)dx,(s16)-dy,(s8)dz,(u8)(ps_btn|vm_btn),false,0,0});}
}
static void ps2_irq(void){ for(int i=0;i<32;i++){u8 s=inb(0x64);if(!(s&1))return;u8 b=inb(0x60);if(s&0x20)mouse_byte(b);else kbd_byte(b);} }

static void wr(u16 p,u8 v){for(int i=0;i<100000&&(inb(0x64)&2);i++);outb(p,v);}
static int rd(void){for(int i=0;i<100000;i++)if(inb(0x64)&1)return inb(0x60);return -1;}
static int mcmd(u8 v){wr(0x64,0xD4);wr(0x60,v);return rd();}
void input_init(void){
  wr(0x64,0xAD);wr(0x64,0xA7);for(int i=0;i<16&&(inb(0x64)&1);i++)inb(0x60);
  wr(0x64,0x20);int c=rd();if(c<0)c=0x40; c=(c|0x43)&~0x30; wr(0x64,0x60);wr(0x60,(u8)c);
  wr(0x64,0xAE);wr(0x64,0xA8); for(int i=0;i<16&&(inb(0x64)&1);i++)inb(0x60);
  mcmd(0xF6); static const u8 knock[]={200,100,80}; for(int i=0;i<3;i++){mcmd(0xF3);mcmd(knock[i]);}
  mcmd(0xF2);mouse_wheel_ok=rd()==3; mcmd(0xF3);mcmd(100); mcmd(0xE8);mcmd(2); mcmd(0xF4);
  vm_init();
  irq_install(1,ps2_irq,"PS/2 keyboard"); irq_install(12,ps2_irq,"PS/2 mouse");
  klog("input: ps/2 keyboard, mouse%s%s",mouse_wheel_ok?" + wheel":"",vmmouse_ok?", absolute pointer":"");
}
bool key_poll(KeyEv*e){if(kt==kh)return false;*e=kq[kt];kt=(kt+1)%128;return true;}
bool mouse_poll(MouseEv*e){if(mt==mh)return false;*e=mq[mt];mt=(mt+1)%512;return true;}
