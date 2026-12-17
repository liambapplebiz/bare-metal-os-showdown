#include "types.h"
#include "io.h"
#include "memory.h"
#include "idt.h"
#include "timer.h"
#include "audio.h"
#include "ps2.h"
#include "vfs.h"
#include "gfx.h"
#include "splash.h"
#include "wm.h"
#include "apps.h"

void kmain(BootInfo* boot_info) {
    serial_init();
    serial_printf("\n=============================================\n");
    serial_printf("  NeonOS x86_64 v1.0 - Bare-Metal Booting!\n");
    serial_printf("  100%% Original OS by Gemini 4 Neon\n");
    serial_printf("=============================================\n");

    if (!boot_info || boot_info->magic != BOOT_INFO_MAGIC) {
        serial_printf("[FATAL] Invalid BootInfo magic!\n");
        for (;;) hlt();
    }

    serial_printf("[BOOT] VBE Mode 0x%x: %ux%ux%u LFB=0x%lx KernelSize=%lu B\n",
                  boot_info->vbe_mode,
                  boot_info->fb_width, boot_info->fb_height, boot_info->fb_bpp,
                  (unsigned long)boot_info->fb_addr,
                  (unsigned long)boot_info->kernel_size);

    /* 1. Core CPU tables, interrupts & dual PIC */
    gdt_idt_init();

    /* 2. Physical memory map & dynamic kernel heap */
    memory_init(boot_info);

    /* 3. Timer (100 Hz PIT), PC Speaker audio, PS/2 Keyboard & Mouse, VFS */
    timer_init();
    audio_init();
    ps2_init((int32_t)boot_info->fb_width, (int32_t)boot_info->fb_height);
    vfs_init();

    /* 4. Double-buffered 32-bit VESA graphics engine */
    gfx_init(boot_info);

    /* 5. Enable hardware interrupts */
    sti();

    /* 6. Custom Graphical Boot Splash + PC Speaker Chime */
    splash_run(boot_info);

    /* 7. Desktop Window Manager & Interactive Applications */
    wm_init(boot_info);
    app_terminal_register();
    app_3d_register();
    app_paint_register();
    app_game_register();
    app_calc_register();
    app_sysmon_register();

    /* Open signature showcase apps cleanly on initial desktop */
    wm_open_app(APP_3D);
    wm_open_app(APP_TERMINAL);

    /* Enter interactive 60-100 FPS bare-metal compositor loop */
    wm_run_loop();
}
