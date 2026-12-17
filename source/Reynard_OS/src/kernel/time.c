// Reynard OS - TSC clock calibrated against the PIT, 1 kHz tick, CMOS RTC.
#include "kernel.h"
u64 tsc_khz;
const char *const mon_name[12]={"January","February","March","April","May","June","July","August","September","October","November","December"};
const char *const day_name[7]={"Sunday","Monday","Tuesday","Wednesday","Thursday","Friday","Saturday"};
u64 now_us(void){ return tsc_khz?rdtsc()*1000/tsc_khz:0; }
u64 now_ms(void){ return now_us()/1000; }
static void calibrate(void){
  u32 cnt=1193182/50; // 20 ms one-shot on channel 2
  outb(0x61,(inb(0x61)&0xFC)); outb(0x43,0xB0); outb(0x42,(u8)cnt); outb(0x42,(u8)(cnt>>8));
  outb(0x61,(inb(0x61)&0xFC)|1); u64 a=rdtsc();
  while(!(inb(0x61)&0x20)); u64 b=rdtsc();
  outb(0x61,inb(0x61)&0xFC); tsc_khz=(b-a)/20; if(!tsc_khz)tsc_khz=1000000;
}
void time_init(void){
  calibrate(); u32 d=1193182/1000; outb(0x43,0x34);outb(0x40,(u8)d);outb(0x40,(u8)(d>>8));
  irq_install(0,sched_tick,"PIT timer");
}
static u8 cmos(u8 r){outb(0x70,r|0x80);return inb(0x71);}
static int bcd(int v,bool b){return b?(v&15)+(v>>4)*10:v;}
void rtc_read(DateTime*t){
  u64 f=irq_save(); u8 a[7],c[7];
  static const u8 reg[7]={0,2,4,7,8,9,0x0B};
  for(int tries=0;tries<10;tries++){ for(int i=0;i<100000&&(cmos(10)&0x80);i++); for(int i=0;i<7;i++)a[i]=cmos(reg[i]); for(int i=0;i<7;i++)c[i]=cmos(reg[i]); if(!memcmp(a,c,7))break; }
  irq_restore(f);
  bool b=!(a[6]&4); bool pm=a[2]&0x80; int h=bcd(a[2]&0x7F,b); if(!(a[6]&2)){h%=12;if(pm)h+=12;}
  t->sec=bcd(a[0],b);t->min=bcd(a[1],b);t->hour=h;t->day=bcd(a[3],b);t->mon=CLAMP(bcd(a[4],b),1,12);t->year=2000+bcd(a[5],b);
  static const u8 k[12]={0,3,2,5,0,3,5,1,4,6,2,4}; int y=t->year-(t->mon<3); t->wday=(y+y/4-y/100+y/400+k[t->mon-1]+t->day)%7;
}
