#include "../apps.h"
#include "../wm.h"
#include "../gfx.h"
#include "../memory.h"
#include "../timer.h"
#include "../idt.h"
#include "../audio.h"
#include "../vfs.h"
#include "../string.h"
#include "../io.h"

#define TERM_MAX_LINES 14
#define TERM_LINE_LEN  64
#define TERM_INPUT_MAX 56

typedef struct {
    char     lines[TERM_MAX_LINES][TERM_LINE_LEN];
    uint32_t colors[TERM_MAX_LINES];
    int32_t  line_count;
    char     input[TERM_INPUT_MAX];
    int32_t  input_len;
    char     last_cmd[TERM_INPUT_MAX];
} TermState;

static TermState g_term;

static void term_push(const char* text, uint32_t col) {
    if (g_term.line_count >= TERM_MAX_LINES) {
        for (int i = 0; i < TERM_MAX_LINES - 1; i++) {
            strcpy(g_term.lines[i], g_term.lines[i + 1]);
            g_term.colors[i] = g_term.colors[i + 1];
        }
        g_term.line_count = TERM_MAX_LINES - 1;
    }
    strncpy(g_term.lines[g_term.line_count], text, TERM_LINE_LEN - 1);
    g_term.lines[g_term.line_count][TERM_LINE_LEN - 1] = '\0';
    g_term.colors[g_term.line_count] = col;
    g_term.line_count++;
}

static void term_push_multiline(const char* text, uint32_t col) {
    char buf[TERM_LINE_LEN];
    int bi = 0;
    while (*text) {
        if (*text == '\n' || bi >= TERM_LINE_LEN - 1) {
            buf[bi] = '\0';
            term_push(buf, col);
            bi = 0;
            if (*text == '\n') text++;
        } else {
            buf[bi++] = *text++;
        }
    }
    if (bi > 0) {
        buf[bi] = '\0';
        term_push(buf, col);
    }
}

static void term_exec(const char* cmd) {
    while (*cmd == ' ') cmd++;
    if (*cmd == '\0') return;

    char echo_buf[TERM_LINE_LEN];
    ksnprintf(echo_buf, sizeof(echo_buf), "neon@x86_64:~$ %s", cmd);
    term_push(echo_buf, rgb(0, 240, 255));
    strncpy(g_term.last_cmd, cmd, TERM_INPUT_MAX - 1);

    if (strcmp(cmd, "help") == 0) {
        term_push("Commands: help, sysinfo, mem, ls, cat <f>, echo <t>,", rgb(180, 225, 255));
        term_push("  calc <a> <op> <b>, beep, date, uptime, uname, clear,", rgb(180, 225, 255));
        term_push("  open <3d|paint|game|calc|sysmon>, about, reboot", rgb(180, 225, 255));
    } else if (strcmp(cmd, "clear") == 0) {
        g_term.line_count = 0;
    } else if (strcmp(cmd, "uname") == 0) {
        term_push("NeonOS 1.0.0 x86_64 Bare-Metal (Gemini 4 Neon)", rgb(120, 255, 190));
    } else if (strcmp(cmd, "about") == 0) {
        term_push("NeonOS x86_64 - 100% original OS built from scratch", rgb(255, 130, 215));
        term_push("Crafted by Gemini 4 Neon (Zero Linux / Zero libs)", rgb(195, 215, 255));
    } else if (strcmp(cmd, "sysinfo") == 0) {
        char cpu[64], line[64];
        wm_get_cpu_brand(cpu, sizeof(cpu));
        MemoryStats ms;
        memory_get_stats(&ms);
        const BootInfo* bi = wm_get_boot_info();
        ksnprintf(line, sizeof(line), "OS:   NeonOS x86_64 v1.0 (Long Mode 4-level)");
        term_push(line, rgb(0, 255, 185));
        ksnprintf(line, sizeof(line), "CPU:  %.48s", cpu);
        term_push(line, rgb(195, 225, 255));
        ksnprintf(line, sizeof(line), "RAM:  %lu MB usable | Heap %lu KB used",
                  (unsigned long)(ms.usable_ram_bytes / (1024 * 1024)),
                  (unsigned long)(ms.heap_used / 1024));
        term_push(line, rgb(195, 225, 255));
        ksnprintf(line, sizeof(line), "VBE:  %ux%ux%u LFB @ 0x%08X",
                  bi->fb_width, bi->fb_height, bi->fb_bpp, (uint32_t)bi->fb_addr);
        term_push(line, rgb(195, 225, 255));
        ksnprintf(line, sizeof(line), "IRQs: Total=%lu PIT=%lu KB=%lu Mouse=%lu",
                  (unsigned long)irq_get_total(),
                  (unsigned long)irq_get_count(0),
                  (unsigned long)irq_get_count(1),
                  (unsigned long)irq_get_count(12));
        term_push(line, rgb(255, 210, 130));
    } else if (strcmp(cmd, "mem") == 0) {
        MemoryStats ms;
        memory_get_stats(&ms);
        char line[64];
        ksnprintf(line, sizeof(line), "E820 Map: %u regions | Total usable: %lu MB",
                  ms.e820_count, (unsigned long)(ms.usable_ram_bytes / (1024 * 1024)));
        term_push(line, rgb(0, 240, 255));
        ksnprintf(line, sizeof(line), "Heap @ 0x%lx: %lu KB used / %lu MB free (%u blks)",
                  (unsigned long)ms.heap_base,
                  (unsigned long)(ms.heap_used / 1024),
                  (unsigned long)(ms.heap_free / (1024 * 1024)),
                  ms.alloc_count);
        term_push(line, rgb(180, 245, 200));
    } else if (strcmp(cmd, "ls") == 0) {
        uint32_t cnt = vfs_count();
        char line[64];
        ksnprintf(line, sizeof(line), "VFS / (%u files):", cnt);
        term_push(line, rgb(0, 240, 255));
        for (uint32_t i = 0; i < cnt; i++) {
            const VfsFile* f = vfs_get(i);
            ksnprintf(line, sizeof(line), "  -rw-r--r--  %4u B  %s", f->size, f->name);
            term_push(line, rgb(200, 230, 255));
        }
    } else if (strncmp(cmd, "cat ", 4) == 0) {
        const char* fname = cmd + 4;
        while (*fname == ' ') fname++;
        const VfsFile* f = vfs_find(fname);
        if (!f) {
            term_push("cat: file not found (try: ls)", rgb(255, 110, 130));
        } else {
            term_push_multiline(f->data, rgb(210, 235, 250));
        }
    } else if (strncmp(cmd, "echo ", 5) == 0) {
        term_push(cmd + 5, rgb(235, 245, 255));
    } else if (strcmp(cmd, "beep") == 0) {
        audio_play_beep_melody();
        term_push("Playing PC Speaker melody (PIT Ch2 0x42)!", rgb(255, 195, 95));
    } else if (strcmp(cmd, "uptime") == 0) {
        uint64_t ms = timer_ms();
        char line[64];
        ksnprintf(line, sizeof(line), "Uptime: %lu.%02lu sec (%lu PIT ticks @ 100Hz)",
                  (unsigned long)(ms / 1000), (unsigned long)((ms % 1000) / 10),
                  (unsigned long)timer_ticks());
        term_push(line, rgb(150, 245, 200));
    } else if (strcmp(cmd, "date") == 0) {
        RtcTime t;
        rtc_read(&t);
        char line[64];
        ksnprintf(line, sizeof(line), "CMOS RTC: %04u-%02u-%02u %02u:%02u:%02u UTC",
                  t.year, t.month, t.day, t.hour, t.minute, t.second);
        term_push(line, rgb(180, 235, 255));
    } else if (strncmp(cmd, "calc ", 5) == 0) {
        const char* p = cmd + 5;
        int64_t a = katoi(p);
        while (*p == ' ' || *p == '-' || *p == '+' || (*p >= '0' && *p <= '9')) p++;
        while (*p == ' ') p++;
        char op = *p++;
        int64_t b = katoi(p);
        char line[64];
        if (op == '+') ksnprintf(line, sizeof(line), "= %ld", (long)(a + b));
        else if (op == '-') ksnprintf(line, sizeof(line), "= %ld", (long)(a - b));
        else if (op == '*' || op == 'x') ksnprintf(line, sizeof(line), "= %ld", (long)(a * b));
        else if (op == '/' && b != 0) ksnprintf(line, sizeof(line), "= %ld", (long)(a / b));
        else ksnprintf(line, sizeof(line), "Usage: calc 12 * 34");
        term_push(line, rgb(120, 255, 185));
    } else if (strncmp(cmd, "open ", 5) == 0) {
        const char* app = cmd + 5;
        if (strcmp(app, "3d") == 0) { wm_open_app(APP_3D); term_push("Opened Neon3D Studio", rgb(0, 245, 200)); }
        else if (strcmp(app, "paint") == 0) { wm_open_app(APP_PAINT); term_push("Opened NeonPaint", rgb(0, 245, 200)); }
        else if (strcmp(app, "game") == 0 || strcmp(app, "arcade") == 0) { wm_open_app(APP_GAME); term_push("Opened Neon Breaker", rgb(0, 245, 200)); }
        else if (strcmp(app, "calc") == 0) { wm_open_app(APP_CALC); term_push("Opened NeonCalc", rgb(0, 245, 200)); }
        else if (strcmp(app, "sysmon") == 0) { wm_open_app(APP_SYSMON); term_push("Opened SysMon", rgb(0, 245, 200)); }
        else term_push("Unknown app. Try: 3d, paint, game, calc, sysmon", rgb(255, 120, 140));
    } else if (strcmp(cmd, "reboot") == 0) {
        /* 8042 keyboard controller CPU reset pulse */
        outb(0x64, 0xFE);
    } else {
        char err[64];
        ksnprintf(err, sizeof(err), "Unknown command '%s'. Type 'help'.", cmd);
        term_push(err, rgb(255, 115, 140));
    }
}

static void term_render(Window* win, int32_t cx, int32_t cy, int32_t cw, int32_t ch) {
    (void)win;
    gfx_fill_rect(cx, cy, cw, ch, rgb(7, 11, 22));

    int32_t y = cy + 8;
    for (int i = 0; i < g_term.line_count; i++) {
        gfx_draw_text(cx + 10, y, g_term.lines[i], g_term.colors[i]);
        y += 17;
    }

    /* Active prompt line */
    int32_t py = cy + ch - 24;
    gfx_fill_rect(cx, py - 5, cw, 28, rgb(12, 18, 36));
    gfx_fill_rect(cx, py - 5, cw, 1, rgb(32, 62, 108));

    const char* prompt = "neon@x86_64:~$ ";
    gfx_draw_text(cx + 10, py, prompt, rgb(0, 255, 180));
    int32_t ix = cx + 10 + gfx_text_width(prompt);
    gfx_draw_text(ix, py, g_term.input, rgb(240, 248, 255));

    /* Blinking cursor block */
    if (((timer_ms() / 450) & 1) == 0) {
        int32_t cur_x = ix + g_term.input_len * 8;
        gfx_fill_rect(cur_x, py + 1, 8, 14, rgb(0, 240, 255));
    }
}

static void term_key(Window* win, const KeyEvent* ev) {
    (void)win;
    if (!ev->pressed) return;

    if (ev->key == '\n') {
        g_term.input[g_term.input_len] = '\0';
        term_exec(g_term.input);
        g_term.input_len = 0;
        g_term.input[0] = '\0';
        audio_play_click();
    } else if (ev->key == '\b') {
        if (g_term.input_len > 0) {
            g_term.input[--g_term.input_len] = '\0';
        }
    } else if (ev->key == KEY_UP) {
        if (g_term.last_cmd[0]) {
            strncpy(g_term.input, g_term.last_cmd, TERM_INPUT_MAX - 1);
            g_term.input_len = (int32_t)strlen(g_term.input);
        }
    } else if (ev->key >= 0x20 && ev->key <= 0x7E) {
        if (g_term.input_len < TERM_INPUT_MAX - 1) {
            g_term.input[g_term.input_len++] = (char)ev->key;
            g_term.input[g_term.input_len] = '\0';
        }
    }
}

void app_terminal_register(void) {
    memset(&g_term, 0, sizeof(g_term));
    term_push("================================================", rgb(0, 225, 255));
    term_push("  NeonOS x86_64 Bare-Metal Shell  |  v1.0", rgb(245, 252, 255));
    term_push("  Built from scratch by Gemini 4 Neon", rgb(255, 110, 200));
    term_push("================================================", rgb(0, 225, 255));
    term_push("Type 'help', 'sysinfo', 'ls', 'cat README.txt',", rgb(165, 215, 245));
    term_push("'mem', 'beep', or 'open game' to explore!", rgb(165, 215, 245));

    wm_register_app(APP_TERMINAL, "NeonTerm - x86_64 Shell",
                    20, 42, 480, 314, rgb(0, 238, 255),
                    term_render, NULL, term_key, NULL, &g_term);
}
