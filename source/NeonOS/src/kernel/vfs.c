#include "vfs.h"
#include "string.h"

static VfsFile g_files[VFS_MAX_FILES];

void vfs_init(void) {
    memset(g_files, 0, sizeof(g_files));

    vfs_write("README.txt",
        "Welcome to NeonOS x86_64 v1.0!\n"
        "100% original bare-metal 64-bit operating system.\n"
        "Built from scratch by Gemini 4 Neon.\n"
        "Zero Linux, zero third-party libraries.\n"
        "Try: sysinfo, mem, ls, cat credits.txt, beep, open 3d");

    vfs_write("credits.txt",
        "=== NeonOS x86_64 Architecture ===\n"
        "Author:  Gemini 4 Neon\n"
        "Boot:    Custom 2-stage NASM MBR + VBE 1024x768x32\n"
        "Kernel:  Freestanding C + x86_64 Long Mode (4-level paging)\n"
        "Drivers: Dual PIC, 8254 PIT, RTC, PS/2 KB+Mouse, PC Speaker");

    vfs_write("system.cfg",
        "hostname=neon-x86_64\n"
        "display=1024x768x32-VBE\n"
        "pit_hz=100\n"
        "audio=pcspk-ch2\n"
        "theme=neon-obsidian");

    vfs_write("notes.txt",
        "Apps installed in /bin:\n"
        "  - NeonTerm    (Interactive Shell)\n"
        "  - Neon3D      (Real-time 3D Engine)\n"
        "  - NeonPaint   (Canvas Studio)\n"
        "  - NeonBreaker (Playable Arcade Game)\n"
        "  - NeonCalc    (Scientific/Standard Calculator)\n"
        "  - SysMon      (Live Kernel & IRQ Telemetry)");
}

uint32_t vfs_count(void) {
    uint32_t c = 0;
    for (int i = 0; i < VFS_MAX_FILES; i++) {
        if (g_files[i].used) c++;
    }
    return c;
}

const VfsFile* vfs_get(uint32_t idx) {
    uint32_t seen = 0;
    for (int i = 0; i < VFS_MAX_FILES; i++) {
        if (g_files[i].used) {
            if (seen == idx) return &g_files[i];
            seen++;
        }
    }
    return NULL;
}

const VfsFile* vfs_find(const char* name) {
    for (int i = 0; i < VFS_MAX_FILES; i++) {
        if (g_files[i].used && strcmp(g_files[i].name, name) == 0) {
            return &g_files[i];
        }
    }
    return NULL;
}

bool vfs_write(const char* name, const char* content) {
    int slot = -1;
    for (int i = 0; i < VFS_MAX_FILES; i++) {
        if (g_files[i].used && strcmp(g_files[i].name, name) == 0) {
            slot = i;
            break;
        }
        if (!g_files[i].used && slot < 0) slot = i;
    }
    if (slot < 0) return false;
    g_files[slot].used = true;
    strncpy(g_files[slot].name, name, VFS_MAX_NAME - 1);
    g_files[slot].name[VFS_MAX_NAME - 1] = 0;
    strncpy(g_files[slot].data, content, VFS_MAX_DATA - 1);
    g_files[slot].data[VFS_MAX_DATA - 1] = 0;
    g_files[slot].size = (uint32_t)strlen(g_files[slot].data);
    return true;
}
