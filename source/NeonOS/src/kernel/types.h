#ifndef NEON_TYPES_H
#define NEON_TYPES_H

typedef unsigned char      uint8_t;
typedef unsigned short     uint16_t;
typedef unsigned int       uint32_t;
typedef unsigned long long uint64_t;

typedef signed char        int8_t;
typedef signed short       int16_t;
typedef signed int         int32_t;
typedef signed long long   int64_t;

typedef uint64_t           size_t;
typedef int64_t            ssize_t;
typedef uint64_t           uintptr_t;

typedef uint8_t            bool;
#define true  1
#define false 0
#define NULL  ((void*)0)

#define PACKED __attribute__((packed))
#define ALIGNED(x) __attribute__((aligned(x)))

#define BOOT_INFO_MAGIC 0x4E454F4EU  /* "NEON" */

typedef struct PACKED {
    uint64_t base;
    uint64_t length;
    uint32_t type;   /* 1=Usable, 2=Reserved, 3=ACPI Reclaim, 4=ACPI NVS */
    uint32_t acpi;
} E820Entry;

typedef struct PACKED {
    uint32_t magic;        /* 0x00 */
    uint32_t fb_width;     /* 0x04 */
    uint32_t fb_height;    /* 0x08 */
    uint32_t fb_pitch;     /* 0x0C */
    uint32_t fb_bpp;       /* 0x10 */
    uint32_t e820_count;   /* 0x14 */
    uint64_t fb_addr;      /* 0x18 */
    uint64_t kernel_size;  /* 0x20 */
    uint32_t vbe_mode;     /* 0x28 */
    uint32_t boot_drive;   /* 0x2C */
} BootInfo;

#define E820_ENTRIES_PTR ((const E820Entry*)(uintptr_t)0x5100)

typedef struct {
    uint64_t r15, r14, r13, r12, r11, r10, r9, r8;
    uint64_t rbp, rdi, rsi, rdx, rcx, rbx, rax;
    uint64_t int_no, err_code;
    uint64_t rip, cs, rflags, rsp, ss;
} InterruptFrame;

static inline uint32_t rgb(uint8_t r, uint8_t g, uint8_t b) {
    return 0xFF000000U | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}

static inline uint32_t argb(uint8_t a, uint8_t r, uint8_t g, uint8_t b) {
    return ((uint32_t)a << 24) | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}

static inline int32_t clamp_i32(int32_t v, int32_t lo, int32_t hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static inline int32_t abs_i32(int32_t v) {
    return v < 0 ? -v : v;
}

#endif
