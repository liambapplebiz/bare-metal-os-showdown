#include "hw.h"

static inline u8 port_read(u16 port) {
    u8 value;
    __asm__ volatile("inb %w1,%b0" : "=a"(value) : "Nd"(port));
    return value;
}

static inline void port_write(u16 port, u8 value) {
    __asm__ volatile("outb %b0,%w1" :: "a"(value), "Nd"(port));
}

static inline void port_word(u16 port, u16 value) {
    __asm__ volatile("outw %w0,%w1" :: "a"(value), "Nd"(port));
}

static inline u32 irq_save(void) {
    u32 flags;
    __asm__ volatile("pushfl; popl %0; cli" : "=r"(flags) :: "memory");
    return flags;
}

static inline void irq_restore(u32 flags) {
    __asm__ volatile("pushl %0; popfl" :: "r"(flags) : "memory", "cc");
}

/* Both PIT channels use the same oscillator. Channel 0 schedules sound
   transitions. Channel 2 oscillates independently until the next transition. */
enum { PIT_HZ = 1193182, TICK_DIV = (PIT_HZ + 500) / 1000 };
static volatile u32 ticks;
static volatile u32 key_irqs,mouse_irqs,discarded;
static bool audio_on = true;
static u32 note_time, melody_index;

u32 millis(void) { return ticks; }
void irq_stats(IrqStats *snapshot) {
    u32 flags=irq_save();
    *snapshot=(IrqStats){ticks,key_irqs,mouse_irqs,discarded};
    irq_restore(flags);
}

static void speaker(u32 hz) {
    if (!hz) {
        port_write(0x61, port_read(0x61) & 0xfc);
        return;
    }
    if (hz < 20) hz = 20;
    if (hz > 20000) hz = 20000;
    u16 divisor = (u16)((PIT_HZ + hz / 2) / hz);
    port_write(0x43, 0xb6);
    port_write(0x42, (u8)divisor);
    port_write(0x42, (u8)(divisor >> 8));
    port_write(0x61, port_read(0x61) | 3);
}

static void next_note(void) {
    /* Ascending A major add9, short gates for a light attack. Index 0
       means that the current sound is a single tone or a click. */
    static const struct { u16 hz, ms; } music[] = {
        {0,0}, {440,62}, {0,18}, {554,65}, {0,18}, {659,78},
        {0,24}, {988,95}, {0,18}, {880,135}, {0,0}
    };
    speaker(music[melody_index].hz);
    note_time = music[melody_index].ms;
    melody_index = note_time ? melody_index + 1 : 0;
}

void sound_boot(void) {
    u32 flags = irq_save();
    if (audio_on) {
        melody_index = 1;
        next_note();
    }
    irq_restore(flags);
}

void sound_click(void) {
    u32 flags = irq_save();
    if (audio_on && !note_time) {
        /* Span at least two 10 ms QEMU audio callbacks. */
        speaker(1397);
        note_time = 26;
    }
    irq_restore(flags);
}

void sound_tone(u32 hz, u32 duration_ms) {
    u32 flags = irq_save();
    melody_index = 0;
    note_time = (audio_on && hz) ? duration_ms : 0;
    speaker(note_time ? hz : 0);
    irq_restore(flags);
}

void sound_enable(bool enabled) {
    u32 flags = irq_save();
    audio_on = enabled;
    if (!enabled) {
        melody_index = note_time = 0;
        speaker(0);
    }
    irq_restore(flags);
}

bool sound_enabled(void) { return audio_on; }

/* Single CPU. Interrupt gates serialize producers. The consumer masks
   interrupts while copying one event, including any coalesced displacement. */
enum { QUEUE_SIZE = 256, QUEUE_MASK = QUEUE_SIZE - 1 };
static Event events[QUEUE_SIZE];
static unsigned head, tail;
static bool last_motion;
static volatile u8 pressed[256];
static bool caps_lock, num_lock = true;

static int modifiers(void) {
    return ((pressed[0x2a] || pressed[0x36]) ? MOD_SHIFT : 0)
         | ((pressed[0x1d] || pressed[0x9d]) ? MOD_CTRL : 0)
         | ((pressed[0x38] || pressed[0xb8]) ? MOD_ALT : 0)
         | ((pressed[0xdb] || pressed[0xdc]) ? MOD_SUPER : 0);
}

static void enqueue(Event event, bool motion, bool low_priority) {
    unsigned count = head - tail;
    if (motion && last_motion && count) {
        Event *prev = &events[(head - 1) & QUEUE_MASK];
        prev->dx += event.dx;
        prev->dy += event.dy;
        return;
    }
    /* Reserve the final slots for physical key and button transitions. */
    if (count >= QUEUE_SIZE - 32 && (motion || low_priority)) {++discarded;return;}
    if (count == QUEUE_SIZE) {++tail;++discarded;}
    events[head++ & QUEUE_MASK] = event;
    last_motion = motion;
}

bool poll_event(Event *ev) {
    u32 flags = irq_save();
    bool have_event = head != tail;
    if (have_event) *ev = events[tail++ & QUEUE_MASK];
    irq_restore(flags);
    return have_event;
}

bool key_down(int key) {
    return (unsigned)key < 256 && pressed[key];
}

static int ascii(int key, int mods) {
    static const char plain[] =
        "\0\0" "1234567890-=" "\0\0" "qwertyuiop[]" "\0\0"
        "asdfghjkl;'\x60" "\0" "\\zxcvbnm,./" "\0*\0 ";
    static const char shifted[] =
        "\0\0" "!@#$%^&*()_+" "\0\0" "QWERTYUIOP{}" "\0\0"
        "ASDFGHJKL:\"~" "\0" "|ZXCVBNM<>?" "\0*\0 ";
    if (key == 0xb5) return '/';
    if (key >= 0x47 && key <= 0x53) {
        if (num_lock || key == 0x4a || key == 0x4e)
            return "789-456+1230."[key - 0x47];
        return 0;
    }
    if ((unsigned)key >= sizeof(plain)) return 0;
    int c = plain[key];
    bool upper = (mods & MOD_SHIFT) != 0;
    if (caps_lock && c >= 'a' && c <= 'z') upper = !upper;
    return upper ? shifted[key] : c;
}

static void keyboard_byte(u8 data) {
    static int prefix, pause_bytes;
    if (pause_bytes) { --pause_bytes; return; }
    if (data == 0xe1) { pause_bytes = 5; prefix = 0; return; }
    if (data == 0xe0) { prefix = 0x80; return; }
    int key = (data & 0x7f) | prefix;
    prefix = 0;
    if (!key || key == 0xaa || key == 0xb6) return; /* Print Screen's fake shifts */
    bool down = !(data & 0x80);
    bool repeat = down && pressed[key];
    pressed[key] = down;
    if (down && !repeat) {
        if (key == 0x3a) caps_lock = !caps_lock;
        if (key == 0x45) num_lock = !num_lock;
    }
    int mods = modifiers();
    enqueue((Event){down ? EV_KEY : EV_UP, key, down ? ascii(key, mods) : 0,
                    mods, 0, 0, 0, 0}, false, repeat);
}

static bool mouse_present;
static u8 wheel_id;

bool mouse_ready(void) { return mouse_present; }

static void mouse_byte(u8 data) {
    static u8 packet[4];
    static unsigned used;
    static int buttons;
    if (!used && !(data & 8)) return;
    packet[used++] = data;
    if (used < (wheel_id ? 4u : 3u)) return;
    used = 0;
    int f = packet[0];
    int dx = packet[1] - ((f & 0x10) ? 256 : 0);
    int dy = packet[2] - ((f & 0x20) ? 256 : 0);
    if (f & 0x40) dx = (f & 0x10) ? -255 : 255;
    if (f & 0x80) dy = (f & 0x20) ? -255 : 255;
    /* ID 3 has a signed wheel byte. ID 4 shares that byte with buttons. */
    int wheel = 0;
    if (wheel_id == 3) wheel = (i8)packet[3];
    if (wheel_id == 4) {
        wheel = packet[3] & 15;
        if (wheel >= 8) wheel -= 16;
    }
    int now = f & 7;
    bool changed = now != buttons;
    buttons = now;
    if (dx || dy || wheel || changed) {
        enqueue((Event){EV_MOUSE, 0, 0, modifiers(), dx, -dy, now, -wheel},
                !changed && !wheel, !changed && wheel);
    }
}

/* The 8042 multiplexes both devices on port 0x60. Keep polling confined
   to startup and reset, with finite bounds even if a device is absent. */
enum { KBD_DATA = 0x60, KBD_STATUS = 0x64, KBD_CMD = 0x64 };

static bool controller_write(u16 port, u8 value) {
    for (unsigned i = 0; i < 20000; ++i) {
        if (!(port_read(KBD_STATUS) & 2)) {
            port_write(port, value);
            return true;
        }
    }
    return false;
}

static bool controller_reply(bool aux, u8 *byte) {
    for (unsigned i = 0; i < 20000; ++i) {
        u8 status = port_read(KBD_STATUS);
        if (!(status & 1)) continue;
        u8 data = port_read(KBD_DATA);
        if (status & 0xc0) continue;
        if (!!(status & 0x20) == aux) {
            *byte = data;
            return true;
        }
        if (aux) keyboard_byte(data);
    }
    return false;
}

static bool ps2_command(bool aux, u8 command) {
    for (int attempt = 0; attempt < 3; ++attempt) {
        if (aux && !controller_write(KBD_CMD, 0xd4)) return false;
        if (!controller_write(KBD_DATA, command)) return false;
        u8 reply;
        if (!controller_reply(aux, &reply)) return false;
        if (reply == 0xfa) return true;
        if (reply != 0xfe) return false;
    }
    return false;
}

static bool mouse_rate(u8 rate) {
    return ps2_command(true, 0xf3) && ps2_command(true, rate);
}

static void input_init(void) {
    controller_write(KBD_CMD, 0xad);
    controller_write(KBD_CMD, 0xa7);
    for (int i = 0; i < 64 && (port_read(KBD_STATUS) & 1); ++i)
        (void)port_read(KBD_DATA);

    /* Both clocks enabled, system flag and set 2 -> set 1 translation on.
       IRQs remain masked at the PIC until all device replies are consumed. */
    if (controller_write(KBD_CMD, 0x60)) controller_write(KBD_DATA, 0x47);
    controller_write(KBD_CMD, 0xae);
    controller_write(KBD_CMD, 0xa8);
    if (ps2_command(false, 0xf5) && ps2_command(false, 0xf0))
        ps2_command(false, 2);
    ps2_command(false, 0xf4);

    if (!ps2_command(true, 0xf6)) return;
    u8 id = 0;
    if (mouse_rate(200) && mouse_rate(100) && mouse_rate(80) &&
        ps2_command(true, 0xf2) && controller_reply(true, &id)) {
        if (id == 3 || id == 4) wheel_id = id;
    }
    mouse_rate(100);
    mouse_present = ps2_command(true, 0xf4);
}

static void input_drain(void) {
    for (int i = 0; i < 32; ++i) {
        u8 status = port_read(KBD_STATUS);
        if (!(status & 1)) break;
        u8 data = port_read(KBD_DATA);
        if (status & 0xc0) continue;
        if (status & 0x20) mouse_byte(data);
        else keyboard_byte(data);
    }
}

/* CMOS calendar. Reject samples spanning an update and tolerate both
   binary/BCD and 12/24-hour firmware settings. Times are in RTC time. */
static u8 cmos(u8 index) {
    port_write(0x70, index);
    return port_read(0x71);
}

static int rtc_number(u8 x, bool binary) {
    return binary ? x : (x >> 4) * 10 + (x & 15);
}

void read_rtc(DateTime *dt) {
    static const int offsets[] = {0,3,2,5,0,3,5,1,4,6,2,4};
    static DateTime last = {2000,1,1,6,0,0,0};
    for (int attempt = 0; attempt < 4; ++attempt) {
        unsigned limit = 2048;
        while (limit && (cmos(0x0a) & 0x80)) --limit;
        if (!limit) break;
        u8 status = cmos(0x0b);
        bool binary = (status & 4) != 0;
        u8 seconds = cmos(0), minutes = cmos(2), hours = cmos(4);
        int day = rtc_number(cmos(7), binary);
        int month = rtc_number(cmos(8), binary);
        int year = rtc_number(cmos(9), binary);
        int century = rtc_number(cmos(0x32), binary);
        if ((cmos(0x0a) & 0x80) || cmos(0) != seconds) continue;
        int h = rtc_number(hours & 0x7f, binary);
        if (!(status & 2)) h = (h % 12) + ((hours & 0x80) ? 12 : 0);
        int m = rtc_number(minutes, binary), s = rtc_number(seconds, binary);
        if (day < 1 || day > 31 || month < 1 || month > 12 ||
            h > 23 || m > 59 || s > 59) continue;
        year += (century >= 19 && century <= 99) ? century * 100 : 2000;
        /* Compute weekday from the Gregorian date. Some BIOSes leave the
           CMOS weekday stale when the user edits the calendar. */
        int y = year - (month < 3);
        int w = (y + y/4 - y/100 + y/400 + offsets[month-1] + day) % 7;
        last = (DateTime){year, month, day, w, h, m, s};
        break;
    }
    *dt = last;
}

typedef struct __attribute__((packed)) {
    u16 low, selector;
    u8 zero, flags;
    u16 high;
} Gate;

typedef struct __attribute__((packed)) {
    u16 limit;
    u32 address;
} TablePointer;

extern const u32 hw_vectors[256];
extern void panic(u32 vector, u32 error, u32 eip) __attribute__((noreturn));
static Gate idt[256] __attribute__((aligned(16)));

static void pic_setup(void) {
    port_write(0x20, 0x11);
    port_write(0xa0, 0x11);
    port_write(0x21, 32);
    port_write(0xa1, 40);
    port_write(0x21, 4);
    port_write(0xa1, 2);
    port_write(0x21, 1);
    port_write(0xa1, 1);
    port_write(0x21, 0xff);
    port_write(0xa1, 0xff);
}

void hw_dispatch(u32 vector, u32 error, u32 eip) {
    if (vector < 32 || vector > 47) panic(vector, error, eip);
    unsigned irq = vector - 32;
    if (irq == 7 || irq == 15) {
        u16 pic = (irq == 7) ? 0x20 : 0xa0;
        port_write(pic, 0x0b);
        if (!(port_read(pic) & 0x80)) {
            if (irq == 15) port_write(0x20, 0x20);
            return;
        }
    }
    if (irq == 0) {
        ++ticks;
        if (note_time && --note_time == 0) next_note();
    } else if (irq == 1 || irq == 12) {
        if (irq==1) ++key_irqs;
        else ++mouse_irqs;
        input_drain();
    }
    if (irq >= 8) port_write(0xa0, 0x20);
    port_write(0x20, 0x20);
}

void hw_init(void) {
    __asm__ volatile("cli" ::: "memory");
    for (int i = 0; i < 256; ++i) {
        u32 addr = hw_vectors[i];
        idt[i] = (Gate){(u16)addr, 0x08, 0, 0x8e, (u16)(addr >> 16)};
    }
    TablePointer reg = {sizeof(idt) - 1, (u32)idt};
    __asm__ volatile("lidt %0" :: "m"(reg) : "memory");
    pic_setup();
    speaker(0);
    input_init();
    port_write(0x43, 0x34); /* channel 0, low/high bytes, periodic mode 2 */
    port_write(0x40, (u8)TICK_DIV);
    port_write(0x40, (u8)(TICK_DIV >> 8));
    port_write(0xa1, mouse_present ? 0xef : 0xff);
    port_write(0x21, 0xf8);
    __asm__ volatile("sti" ::: "memory");
}

void hw_poweroff(void) {
    sound_tone(0, 0);
    port_word(0x604, 0x2000);  /* QEMU ACPI S5 */
    port_word(0xb004, 0x2000); /* legacy QEMU */
}

void hw_reboot(void) {
    __asm__ volatile("cli" ::: "memory");
    speaker(0);
    controller_write(KBD_CMD, 0xfe);
    /* Fall back to a triple fault if no keyboard controller handles reset. */
    TablePointer empty = {0,0};
    __asm__ volatile("lidt %0; int $3" :: "m"(empty) : "memory");
    __builtin_unreachable();
}
