// Reynard OS - preemptive priority round-robin scheduler for kernel threads.
#include "kernel.h"
Thread threads[MAX_THREADS]; int cur_thread; u64 ctx_switches; volatile bool need_resched; static u8 fx_default[512] __attribute__((aligned(16)));
#define CANARY 0xFEEDF0C5FEEDF0C5ul
void yield(void){__asm__ volatile("int $48":::"memory");}
void sched_init(void){
  __asm__ volatile("fxsave64 %0":"=m"(fx_default)); *(u16*)fx_default=0x37F; *(u32*)(fx_default+24)=0x1F80;
  Thread*t=&threads[0]; t->state=T_READY;t->pri=PRI_IDLE;strlcpy(t->name,"idle",20);t->last_in=rdtsc();
}
static void start(void(*fn)(void*),void*arg){fn(arg);thread_exit();}
int thread_create(const char*name,void(*fn)(void*),void*arg,int pri,u32 stack){
  u8*stk=kmalloc(stack); if(!stk)return -1; u64 f=irq_save();
  for(int i=1;i<MAX_THREADS;i++){ Thread*t=&threads[i]; if(t->state!=T_FREE)continue;
    memset(t,0,sizeof*t); t->id=i;t->pri=pri;t->stack=stk;t->stack_size=stack;strlcpy(t->name,name,20);t->killable=pri==PRI_LOW; *(u64*)stk=CANARY;
    u64 top=((u64)stk+stack)&~15ul; Frame*fr=(Frame*)(top-16-sizeof(Frame)); memset(fr,0,sizeof*fr); memcpy(fr->fx,fx_default,512);
    fr->rip=(u64)start;fr->cs=8;fr->ss=0x10;fr->rflags=0x202;fr->rsp=top-8;fr->rdi=(u64)fn;fr->rsi=(u64)arg;
    t->sp=fr;t->state=T_READY; need_resched=true; irq_restore(f); return i; }
  irq_restore(f); kfree(stk); return -1;
}
// Called with interrupts off, on the outgoing thread's stack.
Frame *sched_switch(Frame*f){
  need_resched=false; u64 t=rdtsc(),us=now_us(); Thread*c=&threads[cur_thread]; c->sp=f; c->cpu_tsc+=t-c->last_in;
  if(c->stack&&*(u64*)c->stack!=CANARY)panic("Kernel stack overflow");
  int best=0,bp=-1;
  for(int k=1;k<=MAX_THREADS;k++){ int i=(cur_thread+k)%MAX_THREADS; Thread*n=&threads[i];
    if(n->state==T_SLEEP&&us>=n->wake)n->state=T_READY;
    if(n->state==T_READY&&n->pri>bp){bp=n->pri;best=i;} }
  for(int i=1;i<MAX_THREADS;i++)if(threads[i].state==T_DEAD&&i!=cur_thread){threads[i].state=T_FREE;kfree(threads[i].stack);threads[i].stack=NULL;}
  Thread*n=&threads[best]; if(best!=cur_thread){ctx_switches++;n->switches++;} cur_thread=best; n->last_in=t; return n->sp;
}
void sched_tick(void){
  extern void spk_tick(void); spk_tick();
  static int slice; u64 us=now_us(); int cp=threads[cur_thread].pri;
  for(int i=1;i<MAX_THREADS;i++)if(threads[i].state==T_SLEEP&&us>=threads[i].wake){threads[i].state=T_READY;if(threads[i].pri>cp)need_resched=true;}
  if(++slice>=5){slice=0;need_resched=true;}
}
void sleep_us(u64 us){u64 f=irq_save();Thread*t=&threads[cur_thread];t->wake=now_us()+us;t->state=T_SLEEP;yield();irq_restore(f);}
void thread_exit(void){cli();threads[cur_thread].state=T_DEAD;yield();for(;;);}
bool thread_kill(int id){ if(id<=0||id>=MAX_THREADS)return false; u64 f=irq_save(); Thread*t=&threads[id]; bool ok=t->killable&&t->state!=T_FREE&&t->state!=T_DEAD&&id!=cur_thread; if(ok)t->state=T_DEAD; irq_restore(f); return ok; }
void sem_post(Sem*s){ u64 f=irq_save(); s->count++;
  for(int i=1;i<MAX_THREADS;i++)if(threads[i].state==T_BLOCKED&&threads[i].wait==s){threads[i].state=T_READY;threads[i].wait=NULL;if(threads[i].pri>threads[cur_thread].pri)need_resched=true;break;}
  irq_restore(f); }
void sem_wait(Sem*s){ u64 f=irq_save(); while(s->count<=0){threads[cur_thread].wait=s;threads[cur_thread].state=T_BLOCKED;yield();} s->count--; irq_restore(f); }
void mutex_lock(Mutex*m){ u64 f=irq_save(); while(m->owner){threads[cur_thread].wait=m;threads[cur_thread].state=T_BLOCKED;yield();} m->owner=cur_thread+1; irq_restore(f); }
void mutex_unlock(Mutex*m){ u64 f=irq_save(); m->owner=0; for(int i=1;i<MAX_THREADS;i++)if(threads[i].state==T_BLOCKED&&threads[i].wait==m){threads[i].state=T_READY;threads[i].wait=NULL;} irq_restore(f); }
