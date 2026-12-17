// Reynard OS - kernel heap. First-fit free list with boundary coalescing over
// the largest usable E820 region above 4 MiB.
#include "kernel.h"
typedef struct Blk { u64 size; u32 magic,used; struct Blk*prev,*next; } Blk;  // 32-byte header, address ordered
#define MAGIC 0xF0F0C0DEu
static Blk*head; static u64 heap_total,heap_used; static u32 nblocks; u64 ram_total;
void mem_init(void){
  E820*e=(E820*)(u64)boot.e820_addr; u64 best=0,blen=0;
  for(u32 i=0;i<boot.e820_count;i++){
    if(e[i].type!=1)continue; ram_total+=e[i].len;
    u64 a=MAX(e[i].base,0x400000ul),z=MIN(e[i].base+e[i].len,0x100000000ul);
    if(z>a&&z-a>blen){best=a;blen=z-a;}
  }
  if(blen<32ul<<20||(u64)__kernel_end>0x400000ul)panic("Not enough memory");
  head=(Blk*)best; *head=(Blk){(blen&~15ul)-sizeof(Blk),MAGIC,0,NULL,NULL}; heap_total=blen; nblocks=1;
}
void *kmalloc(size_t n){
  n=(n+15)&~15ul; if(!n)n=16; u64 f=irq_save();
  for(Blk*b=head;b;b=b->next){
    if(b->used||b->size<n)continue;
    if(b->size>=n+sizeof(Blk)+64){ Blk*r=(Blk*)((u8*)(b+1)+n); *r=(Blk){b->size-n-sizeof(Blk),MAGIC,0,b,b->next}; if(r->next)r->next->prev=r; b->next=r;b->size=n;nblocks++; }
    b->used=1; heap_used+=b->size; irq_restore(f); return b+1;
  }
  irq_restore(f); klog("heap: out of memory (%lu bytes)",n); return NULL;
}
void *kzalloc(size_t n){void*p=kmalloc(n);if(p)memset(p,0,n);return p;}
static void join(Blk*a){Blk*b=a->next;a->size+=b->size+sizeof(Blk);a->next=b->next;if(a->next)a->next->prev=a;b->magic=0;nblocks--;}
void kfree(void*p){
  if(!p)return; Blk*b=(Blk*)p-1; if(b->magic!=MAGIC||!b->used)panic("Heap corruption in kfree");
  u64 f=irq_save(); b->used=0; heap_used-=b->size;
  if(b->next&&!b->next->used)join(b); if(b->prev&&!b->prev->used)join(b->prev);
  irq_restore(f);
}
void mem_stats(u64*t,u64*u,u32*n){*t=heap_total;*u=heap_used;*n=nblocks;}
