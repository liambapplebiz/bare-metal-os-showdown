// Reynard OS - PCI enumeration, ATA PIO disk driver and the DenFS filesystem.
#include "kernel.h"
PciDev pci_devs[32]; int pci_count;
static u32 pci_rd(int b,int d,int f,int r){outl(0xCF8,0x80000000u|(u32)b<<16|(u32)d<<11|(u32)f<<8|(u32)(r&0xFC));return inl(0xCFC);}
void pci_init(void){
  for(int d=0;d<32;d++)for(int f=0;f<8;f++){ u32 id=pci_rd(0,d,f,0); if((id&0xFFFF)==0xFFFF){if(!f)break;continue;}
    u32 c=pci_rd(0,d,f,8); if(pci_count<32)pci_devs[pci_count++]=(PciDev){0,(u8)d,(u8)f,(u8)(c>>24),(u8)(c>>16),(u16)id,(u16)(id>>16)};
    if(!f&&!(pci_rd(0,d,0,12)&0x800000))break; }
  klog("pci: %d devices",pci_count);
}
const char*pci_class_name(int c,int s){ switch(c){case 1:return s==1?"IDE controller":"Storage controller";case 2:return "Network controller";case 3:return "Display controller";case 4:return "Multimedia device";case 6:return s==0?"Host bridge":s==1?"ISA bridge":"Bridge";case 12:return "Serial bus";default:return "Device";} }

// ---- ATA PIO -------------------------------------------------------------
char ata_model[41]; u32 ata_sectors; bool ata_present; static u16 io=0x1F0,ctl=0x3F6; static u8 drv=0; static Mutex ata_mx;
static bool wait_rdy(bool drq){ for(int i=0;i<4;i++)inb(ctl); u64 t=now_ms()+2000; for(;;){u8 s=inb(io+7);if(!(s&0x80)){if(s&0x21)return false;if(!drq||(s&8))return true;}if(now_ms()>t)return false;} }
static bool identify(u16 i,u16 c,u8 d){
  io=i;ctl=c;drv=d; outb(ctl,2); outb(io+6,0xA0|(u8)(d<<4)); for(int k=0;k<15;k++)inb(ctl);
  outb(io+2,0);outb(io+3,0);outb(io+4,0);outb(io+5,0);outb(io+7,0xEC); u8 s=inb(io+7); if(s==0||s==0xFF)return false;
  if(!wait_rdy(true))return false; u16 b[256];for(int k=0;k<256;k++)b[k]=inw(io);
  for(int k=0;k<20;k++){ata_model[k*2]=(char)(b[27+k]>>8);ata_model[k*2+1]=(char)b[27+k];} int l=40;while(l&&ata_model[l-1]<=' ')ata_model[--l]=0;
  ata_sectors=b[60]|(u32)b[61]<<16; return true;
}
static void setup(u32 lba,int n,u8 cmd){ wait_rdy(false); outb(io+6,0xE0|(u8)(drv<<4)|(u8)(lba>>24&15));outb(io+2,(u8)n);outb(io+3,(u8)lba);outb(io+4,(u8)(lba>>8));outb(io+5,(u8)(lba>>16));outb(io+7,cmd); }
bool ata_read(u32 lba,int n,void*p){ if(!ata_present)return false; mutex_lock(&ata_mx); bool ok=true; u8*d=p;
  while(n>0&&ok){int k=MIN(n,128);setup(lba,k,0x20);for(int i=0;i<k&&ok;i++){if(!wait_rdy(true)){ok=false;break;}u64 c=256;__asm__ volatile("rep insw":"+D"(d),"+c"(c):"d"(io):"memory");}lba+=(u32)k;n-=k;}
  mutex_unlock(&ata_mx);return ok; }
bool ata_write(u32 lba,int n,const void*p){ if(!ata_present)return false; mutex_lock(&ata_mx); bool ok=true; const u8*s=p;
  while(n>0&&ok){int k=MIN(n,128);setup(lba,k,0x30);for(int i=0;i<k&&ok;i++){if(!wait_rdy(true)){ok=false;break;}u64 c=256;__asm__ volatile("rep outsw":"+S"(s),"+c"(c):"d"(io):"memory");}lba+=(u32)k;n-=k;}
  if(ok){outb(io+7,0xE7);ok=wait_rdy(false);} mutex_unlock(&ata_mx);return ok; }

// ---- DenFS: superblock, 16-bit chain table, flat directory ---------------
#define FS_LBA 2048
#define CLUSTER 1024
#define NCLUST 8192
typedef struct { char magic[8]; u32 clusters,fat_lba,fat_secs,dir_lba,dir_secs,data_lba; } Super;
static u16 fat[NCLUST]; FsEntry fs_dir[FS_MAXFILES]; static Super sb; bool fs_persistent; u32 fs_generation; static u8*ramdisk; static Mutex fs_mx;
static bool dev(bool wr,u32 lba,int n,void*p){
  if(fs_persistent)return wr?ata_write(lba,n,p):ata_read(lba,n,p);
  u8*a=ramdisk+(u64)(lba-FS_LBA)*512; if(wr)memcpy(a,p,(size_t)n*512);else memcpy(p,a,(size_t)n*512); return true; }
void fs_init(void){
  static const struct{u16 i,c;u8 d;}tryit[]={{0x1F0,0x3F6,0},{0x1F0,0x3F6,1},{0x170,0x376,0},{0x170,0x376,1}}; u8 b[512];
  for(int i=0;i<4&&!fs_persistent;i++){ ata_present=identify(tryit[i].i,tryit[i].c,tryit[i].d); if(!ata_present||!ata_read(FS_LBA,1,b)||memcmp(b,"DENFS1\0\0",8)){ata_present=false;continue;} memcpy(&sb,b,sizeof sb); fs_persistent=sb.clusters==NCLUST; }
  if(fs_persistent&&ata_read(sb.fat_lba,(int)sb.fat_secs,fat)&&ata_read(sb.dir_lba,(int)sb.dir_secs,fs_dir)) klog("denfs: mounted from %s",ata_model);
  else{ fs_persistent=false; sb=(Super){"DENFS1\0",NCLUST,FS_LBA+1,32,FS_LBA+33,16,FS_LBA+64}; ramdisk=kzalloc((size_t)(64+NCLUST*2)*512); memset(fat,0,sizeof fat);memset(fs_dir,0,sizeof fs_dir);fat[0]=0xFFFF;
    klog("denfs: no disk found, using a RAM disk"); static const char m[]="No Reynard OS data disk was found, so files live in memory until you power off.\n"; fs_write("readme.txt",m,sizeof m-1); }
}
FsEntry*fs_find(const char*n){for(int i=0;i<FS_MAXFILES;i++)if((fs_dir[i].flags&1)&&!strcmp(fs_dir[i].name,n))return &fs_dir[i];return NULL;}
void *fs_read(const char*n,u32*len){
  mutex_lock(&fs_mx); FsEntry*e=fs_find(n); u8*buf=NULL; if(len)*len=0;
  if(e&&(buf=kmalloc((size_t)e->size+CLUSTER+1))){ u32 c=e->first,off=0; bool ok=true;
    while(ok&&off<e->size&&c&&c<NCLUST){ u32 run=1; while(run<64&&fat[c+run-1]==c+run)run++; // coalesce contiguous clusters
      u32 need=(e->size-off+CLUSTER-1)/CLUSTER; if(run>need)run=need;
      ok=dev(false,sb.data_lba+c*2,(int)run*2,buf+off); off+=run*CLUSTER; c=fat[c+run-1]; }
    if(ok&&off>=e->size){buf[e->size]=0;if(len)*len=e->size;}else{kfree(buf);buf=NULL;} }
  mutex_unlock(&fs_mx); return buf;
}
static void chain_free(u32 c){while(c&&c<NCLUST){u32 n=fat[c];fat[c]=0;c=n;}}
static bool sync_meta(void){fs_generation++;return dev(true,sb.fat_lba,(int)sb.fat_secs,fat)&&dev(true,sb.dir_lba,(int)sb.dir_secs,fs_dir);}
bool fs_write(const char*n,const void*data,u32 len){
  if(!*n||strlen(n)>39)return false; mutex_lock(&fs_mx); bool ok=false; u32 need=(len+CLUSTER-1)/CLUSTER,freec=0,first=0,prev=0,hint=1; FsEntry*e=fs_find(n);
  for(u32 i=1;i<NCLUST;i++)freec+=!fat[i];
  if(!e)for(int i=0;i<FS_MAXFILES&&!e;i++)if(!(fs_dir[i].flags&1))e=&fs_dir[i];
  if(!e||freec<need)goto out;
  ok=true; const u8*s=data; u8 tmp[CLUSTER];   // new chain first, then switch the directory entry over
  for(u32 k=0;k<need&&ok;k++){ while(fat[hint])hint++; u32 c=hint; fat[c]=0xFFFF; if(prev)fat[prev]=(u16)c;else first=c; prev=c;
    u32 left=len-k*CLUSTER; if(left<CLUSTER){memset(tmp,0,CLUSTER);memcpy(tmp,s+k*CLUSTER,left);ok=dev(true,sb.data_lba+c*2,2,tmp);} else ok=dev(true,sb.data_lba+c*2,2,(void*)(s+k*CLUSTER)); }
  if(ok){ if(e->flags&1)chain_free(e->first); memset(e,0,sizeof*e); strlcpy(e->name,n,40); e->size=len;e->first=first;e->flags=1; DateTime d;rtc_read(&d); e->mtime=(u32)((d.year-2000)<<20|d.mon<<16|d.day<<11|d.hour<<6|d.min); ok=sync_meta(); }
  else chain_free(first);
out: mutex_unlock(&fs_mx); return ok;
}
bool fs_delete(const char*n){mutex_lock(&fs_mx);FsEntry*e=fs_find(n);bool ok=false;if(e){chain_free(e->first);memset(e,0,sizeof*e);ok=sync_meta();}mutex_unlock(&fs_mx);return ok;}
void fs_usage(u32*u,u32*t){u32 n=0;for(int i=1;i<NCLUST;i++)n+=fat[i]!=0;*u=n;*t=NCLUST-1;}
