// Reynard OS - bring-up sequence.
#include "kernel.h"
extern const App app_terminal,app_files,app_notes,app_paint,app_calc,app_music,app_monitor,app_fractal,app_poly,app_maze,app_foxrun;
const App *const apps[]={&app_terminal,&app_files,&app_notes,&app_paint,&app_calc,&app_music,&app_monitor,&app_fractal,&app_poly,&app_maze,&app_foxrun,&app_about};
const int app_count=LEN(apps);
void wm_init(void);
static void boot_thread(void*a){
  (void)a; splash_step("Mapping devices",12); pci_init(); acpi_init();
  splash_step("Opening the den",28); fs_init();
  splash_step("Listening for paws",40); input_init();
  splash_step("Tuning the lute",52); sound_init(); sound_start();
  splash_step("Painting the evening",64); wm_init();
  splash_step("Unrolling the desktop",92); snd_chime(); splash_finish();
  wm_main(NULL);
}
void kmain(BootInfo*bi){
  memcpy(&boot,bi,sizeof boot);
  outb(0x3F9,0);outb(0x3FB,0x80);outb(0x3F8,1);outb(0x3F9,0);outb(0x3FB,3);outb(0x3FA,0xC7);outb(0x3FC,3); // COM1 115200 8N1
  cpu_init(); sched_init(); time_init(); mem_init(); font_init();
  DateTime d; rtc_read(&d); rnd_seed((u32)rdtsc()^(u32)(d.sec*1000003+d.min*7919));
  klog("%s %s on %s",OS_NAME,OS_VERSION,OS_MODEL); klog("video: %ux%ux%u at %x",boot.w,boot.h,boot.bpp,boot.fb); klog("cpu: tsc %lu kHz, ram %lu MiB, kernel %lu KiB",tsc_khz,ram_total>>20,((u64)__kernel_end-0x100000)>>10);
  splash_init(); klog("splash: visible");
  thread_create("desktop",boot_thread,NULL,PRI_NORMAL,262144);
  sti(); for(;;)__asm__ volatile("hlt");
}
