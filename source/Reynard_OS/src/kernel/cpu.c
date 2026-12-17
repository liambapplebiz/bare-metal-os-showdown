// Reynard OS - descriptor tables, paging, PIC, trap dispatch, ACPI power, panic.
#include "kernel.h"
BootInfo boot;
extern u64 isr_table[64]; void load_tables(void*gdtr,void*idtr);

// ---- descriptor tables ---------------------------------------------------
static u64 gdt[5]; static struct __attribute__((packed)) { u32 r0; u64 rsp[3]; u64 r1; u64 ist[7]; u64 r2; u16 r3,iomap; } tss;
typedef struct __attribute__((packed)) { u16 lo,sel; u8 ist,type; u16 mid; u32 hi,zero; } Gate;
static Gate idt[256]; static u8 df_stack[8192] __attribute__((aligned(16)));
struct __attribute__((packed)) Dtr { u16 lim; u64 base; };

// ---- paging: identity map, 4 KiB granularity for the first 4 MiB ---------
static u64 pml4[512] __attribute__((aligned(4096))),pdpt[512] __attribute__((aligned(4096))),pd[4][512] __attribute__((aligned(4096))),pt[2][512] __attribute__((aligned(4096)));
#define NX (1ul<<63)
static void paging_init(void){
  for(u64 i=0;i<1024;i++){
    u64 a=i<<12,f=3|NX;
    if(i==0)f=0;                                                      // null guard page
    else if(a>=(u64)__text_start&&a<(u64)__text_end)f=1;              // code: read + execute
    else if(a>=(u64)__text_end&&a<(u64)__rodata_end)f=1|NX;           // constants: read only
    pt[i>>9][i&511]=f?a|f:0;
  }
  for(u64 i=0;i<2048;i++)pd[i>>9][i&511]=(i<<21)|0x83|NX;
  pd[0][0]=(u64)pt[0]|3; pd[0][1]=(u64)pt[1]|3;
  for(int i=0;i<4;i++)pdpt[i]=(u64)pd[i]|3;
  pml4[0]=(u64)pdpt|3;
  __asm__ volatile("mov %0,%%cr3"::"r"((u64)pml4):"memory");
}

// ---- PIC -----------------------------------------------------------------
u64 irq_count[16]; const char*irq_name[16]; static IrqFn irq_fn[16];
void irq_install(int n,IrqFn fn,const char*name){
  u64 f=irq_save(); irq_fn[n]=fn; irq_name[n]=name;
  if(n<8)outb(0x21,inb(0x21)&(u8)~(1<<n)); else{outb(0xA1,inb(0xA1)&(u8)~(1<<(n-8)));outb(0x21,inb(0x21)&(u8)~4);}
  irq_restore(f);
}
void cpu_init(void){
  gdt[1]=0x00AF9A000000FFFFul; gdt[2]=0x00CF92000000FFFFul;
  u64 b=(u64)&tss,l=sizeof tss-1; tss.ist[0]=(u64)df_stack+sizeof df_stack; tss.iomap=sizeof tss;
  gdt[3]=(l&0xFFFF)|((b&0xFFFFFF)<<16)|(0x89ul<<40)|(((l>>16)&15)<<48)|(((b>>24)&0xFF)<<56); gdt[4]=b>>32;
  for(int i=0;i<64;i++){u64 a=isr_table[i];idt[i]=(Gate){(u16)a,0x08,i==8?1:0,0x8E,(u16)(a>>16),(u32)(a>>32),0};}
  struct Dtr g={sizeof gdt-1,(u64)gdt},d={sizeof idt-1,(u64)idt};
  load_tables(&g,&d); paging_init();
  outb(0x20,0x11);outb(0xA0,0x11);outb(0x21,0x20);outb(0xA1,0x28);outb(0x21,4);outb(0xA1,2);outb(0x21,1);outb(0xA1,1);outb(0x21,0xFF);outb(0xA1,0xFF);
}
void cpuid(u32 l,u32*a,u32*b,u32*c,u32*d){__asm__ volatile("cpuid":"=a"(*a),"=b"(*b),"=c"(*c),"=d"(*d):"a"(l),"c"(0));}
void cpu_brand(char*o){
  u32 a,b,c,d;cpuid(0x80000000,&a,&b,&c,&d);
  if(a>=0x80000004){u32*p=(u32*)o;for(u32 i=0;i<3;i++)cpuid(0x80000002+i,&p[i*4],&p[i*4+1],&p[i*4+2],&p[i*4+3]);o[47]=0;while(*o==' ')memmove(o,o+1,47);}
  else{cpuid(0,&a,&b,&c,&d);memcpy(o,&b,4);memcpy(o+4,&d,4);memcpy(o+8,&c,4);o[12]=0;}
}

// ---- traps ---------------------------------------------------------------
static const char*const exc[32]={"Divide error","Debug","NMI","Breakpoint","Overflow","Bound range","Invalid opcode","No FPU","Double fault","","Invalid TSS","Segment not present","Stack fault","General protection","Page fault","","FPU error","Alignment check","Machine check","SIMD error"};
static void panic_screen(const char*title,Frame*f);
Frame *trap_dispatch(Frame*f){
  u64 v=f->vec;
  if(v<32) panic_screen(exc[v]?exc[v]:"Reserved exception",f);
  if(v<48){
    int n=(int)v-32;
    if(n==7||n==15){ outb(n==7?0x20:0xA0,0x0B); if(!(inb(n==7?0x20:0xA0)&0x80)){ if(n==15)outb(0x20,0x20); return f; } } // spurious
    irq_count[n]++; if(irq_fn[n])irq_fn[n]();
    if(n>=8)outb(0xA0,0x20); outb(0x20,0x20);
    if(need_resched)return sched_switch(f);
    return f;
  }
  if(v==48)return sched_switch(f);
  return f;
}

// ---- panic ---------------------------------------------------------------
static void spk_off(void){outb(0x61,inb(0x61)&0xFC);}
static void panic_screen(const char*title,Frame*f){
  cli(); spk_off(); klog("PANIC: %s rip=%lx err=%lx",title,f?f->rip:0,f?f->err:0);
  Surf s={(u32*)(u64)boot.fb,(int)boot.w,(int)boot.h,(int)boot.pitch/4,0,0,(int)boot.w,(int)boot.h};
  if(f_ui.line){
    int x=s.w/2-330,y=s.h/2-230; char b[160]; u64 cr2;__asm__ volatile("mov %%cr2,%0":"=r"(cr2));
    g_clear(&s,0xFF3A1720u); art_fox_head(&s,(float)x,(float)y,96,99);
    g_text(&s,&f_big,x+124,y+8,C_PAPER,"The tale stops here."); g_text(&s,&f_head,x+126,y+66,C_GOLD,title);
    y+=130;
    if(f){ u64*r=&f->r15; static const char*const nm[]={"r15","r14","r13","r12","r11","r10","r9 ","r8 ","rbp","rdi","rsi","rdx","rcx","rbx","rax","vec","err","rip","cs ","rfl","rsp","ss "};
      for(int i=0;i<22;i++){snprintf_(b,160,"%s %016lx",nm[i],r[i]);g_text(&s,&f_mono,x+(i%3)*220,y+i/3*22,0xFFE8C9B5u,b);} 
      snprintf_(b,160,"cr2 %016lx",cr2);g_text(&s,&f_mono,x+220,y+7*22,0xFFE8C9B5u,b);
      snprintf_(b,160,"thread %d (%s), up %lu ms",cur_thread,threads[cur_thread].name,now_ms());g_text(&s,&f_mono,x,y+8*22+10,C_GOLD,b); }
    g_text(&s,&f_ui,x,y+250,C_PAPER,"The kernel caught a fault it could not recover from. Files already saved to disk are safe.");
    g_text(&s,&f_bold,x,y+278,C_PAPER,"Press R to restart.");
  }
  for(;;){ if((inb(0x64)&1)&&inb(0x60)==0x13)reboot(); }
}
void panic(const char*m){panic_screen(m,NULL);for(;;);}

// ---- ACPI: just enough to find the S5 (soft-off) sleep type --------------
static u16 pm1a,pm1b; static u16 slp_a,slp_b; static bool s5_ok;
static bool ck(const u8*p,int n){u8 s=0;while(n--)s+=*p++;return s==0;}
void acpi_init(void){
  const u8*r=NULL; for(u64 a=0xE0000;a<0x100000;a+=16)if(!memcmp((void*)a,"RSD PTR ",8)&&ck((void*)a,20)){r=(u8*)a;break;}
  if(!r)return;
  u32*rsdt=(u32*)(u64)*(u32*)(r+16); if(memcmp(rsdt,"RSDT",4))return;
  int n=(int)(rsdt[1]-36)/4;
  for(int i=0;i<n;i++){ u8*t=(u8*)(u64)rsdt[9+i]; if(memcmp(t,"FACP",4))continue;
    pm1a=(u16)*(u32*)(t+64);pm1b=(u16)*(u32*)(t+68); u8*d=(u8*)(u64)*(u32*)(t+40); u32 len=*(u32*)(d+4);
    for(u32 k=36;k+12<len;k++)if(!memcmp(d+k,"_S5_",4)&&d[k+4]==0x12){ u8*q=d+k+5; q+=((*q&0xC0)>>6)+2; if(*q==0x0A)q++; slp_a=(u16)((*q++&7)<<10); if(*q==0x0A)q++; slp_b=(u16)((*q&7)<<10); s5_ok=true; break; }
  }
  klog("acpi: pm1a=%x s5=%s",pm1a,s5_ok?"found":"missing");
}
void poweroff(void){ cli(); spk_off(); if(s5_ok){outw(pm1a,slp_a|0x2000);if(pm1b)outw(pm1b,slp_b|0x2000);} outw(0x604,0x2000); for(;;)__asm__ volatile("hlt"); }
void reboot(void){ cli(); spk_off(); for(int i=0;i<100000&&(inb(0x64)&2);i++); outb(0x64,0xFE); for(volatile int i=0;i<10000000;i++); struct Dtr z={0,0};__asm__ volatile("lidt %0;int3"::"m"(z)); for(;;); }
