#include "../apps.h"
#include "../wm.h"
#include "../gfx.h"
#include "../memory.h"
#include "../timer.h"
#include "../idt.h"
#include "../audio.h"
#include "../string.h"

#define HIST_LEN 64

typedef struct {
    uint32_t irq_hist[HIST_LEN];
    int32_t  hist_idx;
    uint64_t last_irq_total;
    uint32_t sample_accum;
} SysMonState;

static SysMonState g_sysmon;

static void sysmon_tick(Window* win, uint32_t dt_ms) {
    (void)win;
    g_sysmon.sample_accum += dt_ms;
    if (g_sysmon.sample_accum >= 80) {
        g_sysmon.sample_accum = 0;
        uint64_t cur = irq_get_total();
        uint32_t delta = (uint32_t)(cur - g_sysmon.last_irq_total);
        g_sysmon.last_irq_total = cur;
        g_sysmon.irq_hist[g_sysmon.hist_idx] = delta;
        g_sysmon.hist_idx = (g_sysmon.hist_idx + 1) % HIST_LEN;
    }
}

static void sysmon_render(Window* win, int32_t cx, int32_t cy, int32_t cw, int32_t ch) {
    (void)win;
    gfx_fill_rect(cx, cy, cw, ch, rgb(10, 15, 32));

    /* Live IRQ Waveform Oscilloscope */
    int32_t gx = cx + 12, gy = cy + 12, gw = cw - 24, gh = 86;
    gfx_fill_rounded_rect(gx, gy, gw, gh, 6, rgb(6, 10, 22));
    gfx_draw_rounded_rect(gx, gy, gw, gh, 6, rgb(36, 78, 130));
    gfx_draw_text(gx + 8, gy + 6, "LIVE HARDWARE IRQ PULSE (PIT/KB/MOUSE)", rgb(0, 238, 255));

    for (int i = 1; i < HIST_LEN; i++) {
        int i0 = (g_sysmon.hist_idx + i - 1) % HIST_LEN;
        int i1 = (g_sysmon.hist_idx + i) % HIST_LEN;
        uint32_t v0 = g_sysmon.irq_hist[i0];
        uint32_t v1 = g_sysmon.irq_hist[i1];
        if (v0 > 40) v0 = 40;
        if (v1 > 40) v1 = 40;
        int32_t x0 = gx + 6 + (i - 1) * (gw - 12) / (HIST_LEN - 1);
        int32_t x1 = gx + 6 + i * (gw - 12) / (HIST_LEN - 1);
        int32_t y0 = gy + gh - 8 - (int32_t)(v0 * (gh - 34) / 40);
        int32_t y1 = gy + gh - 8 - (int32_t)(v1 * (gh - 34) / 40);
        gfx_draw_thick_line(x0, y0, x1, y1, 2, rgb(40, 255, 175));
    }

    /* Hardware Telemetry Table */
    MemoryStats ms;
    memory_get_stats(&ms);
    char cpu[64], line[64];
    wm_get_cpu_brand(cpu, sizeof(cpu));

    int32_t ty = gy + gh + 14;
    ksnprintf(line, sizeof(line), "CPU:  %.38s", cpu);
    gfx_draw_text(cx + 12, ty, line, rgb(210, 232, 255));
    ty += 20;

    ksnprintf(line, sizeof(line), "RAM:  %lu MB Usable  (%u E820 Regions)",
              (unsigned long)(ms.usable_ram_bytes / (1024 * 1024)), ms.e820_count);
    gfx_draw_text(cx + 12, ty, line, rgb(140, 248, 200));
    ty += 20;

    ksnprintf(line, sizeof(line), "HEAP: %lu KB Used / %lu MB Pool (%u allocs)",
              (unsigned long)(ms.heap_used / 1024),
              (unsigned long)(ms.heap_total / (1024 * 1024)), ms.alloc_count);
    gfx_draw_text(cx + 12, ty, line, rgb(195, 195, 255));
    ty += 22;

    /* Heap usage progress bar */
    gfx_fill_rounded_rect(cx + 12, ty, cw - 24, 12, 5, rgb(18, 28, 56));
    uint32_t pct = (ms.heap_total > 0) ? (uint32_t)((ms.heap_used * 100ULL) / ms.heap_total) : 0;
    if (pct < 4) pct = 4;
    if (pct > 100) pct = 100;
    gfx_fill_gradient_h(cx + 14, ty + 2, (int32_t)((cw - 28) * pct / 100), 8,
                        rgb(0, 235, 255), rgb(175, 70, 255));
    ty += 22;

    ksnprintf(line, sizeof(line), "IRQ0(PIT): %-6lu IRQ1(KB): %-4lu IRQ12(MS): %lu",
              (unsigned long)irq_get_count(0),
              (unsigned long)irq_get_count(1),
              (unsigned long)irq_get_count(12));
    gfx_draw_text(cx + 12, ty, line, rgb(255, 205, 130));
    ty += 24;

    /* Interactive PC Speaker Chime test button */
    gfx_fill_rounded_rect(cx + 12, ty, 196, 26, 6, rgb(28, 56, 108));
    gfx_draw_rounded_rect(cx + 12, ty, 196, 26, 6, rgb(0, 240, 255));
    gfx_draw_text(cx + 24, ty + 5, "Play PC Speaker Chime", rgb(235, 250, 255));
}

static void sysmon_mouse(Window* win, int32_t lx, int32_t ly, const MouseState* m) {
    (void)win;
    if (m->left_pressed && lx >= 12 && lx < 208 && ly >= 218 && ly < 246) {
        audio_play_boot_chime();
    }
}

void app_sysmon_register(void) {
    memset(&g_sysmon, 0, sizeof(g_sysmon));
    for (int i = 0; i < HIST_LEN; i++) g_sysmon.irq_hist[i] = 8 + (i % 5);
    wm_register_app(APP_SYSMON, "SysMon - Kernel & IRQ Monitor",
                    240, 120, 420, 290, rgb(0, 255, 190),
                    sysmon_render, sysmon_mouse, NULL, sysmon_tick, &g_sysmon);
}
