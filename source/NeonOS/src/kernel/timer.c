#include "timer.h"
#include "idt.h"
#include "io.h"
#include "audio.h"

static volatile uint64_t g_ticks = 0;

static void pit_irq_handler(InterruptFrame* frame) {
    (void)frame;
    g_ticks++;
    audio_tick();
}

void timer_init(void) {
    uint32_t divisor = 1193182U / TIMER_HZ;
    outb(0x43, 0x36); /* Channel 0, lobyte/hibyte, rate generator */
    outb(0x40, (uint8_t)(divisor & 0xFF));
    outb(0x40, (uint8_t)((divisor >> 8) & 0xFF));

    irq_register(0, pit_irq_handler);
    serial_printf("[PIT] 8254 PIT configured at %u Hz (divisor=%u)\n", TIMER_HZ, divisor);
}

uint64_t timer_ticks(void) {
    return g_ticks;
}

uint64_t timer_ms(void) {
    return g_ticks * (1000ULL / TIMER_HZ);
}

void timer_sleep_ms(uint64_t ms) {
    uint64_t target = timer_ms() + ms;
    while (timer_ms() < target) {
        hlt();
    }
}

static uint8_t cmos_read(uint8_t reg) {
    outb(0x70, reg);
    return inb(0x71);
}

static uint8_t bcd_to_bin(uint8_t v) {
    return (uint8_t)((v & 0x0F) + ((v >> 4) * 10));
}

void rtc_read(RtcTime* out) {
    /* Wait briefly if RTC update-in-progress bit is set */
    int guard = 10000;
    while ((cmos_read(0x0A) & 0x80) && --guard > 0) {}

    uint8_t sec   = cmos_read(0x00);
    uint8_t min   = cmos_read(0x02);
    uint8_t hr    = cmos_read(0x04);
    uint8_t day   = cmos_read(0x07);
    uint8_t month = cmos_read(0x08);
    uint8_t year  = cmos_read(0x09);
    uint8_t reg_b = cmos_read(0x0B);

    if (!(reg_b & 0x04)) {
        sec   = bcd_to_bin(sec);
        min   = bcd_to_bin(min);
        hr    = bcd_to_bin(hr & 0x7F) | (hr & 0x80);
        day   = bcd_to_bin(day);
        month = bcd_to_bin(month);
        year  = bcd_to_bin(year);
    }

    if (!(reg_b & 0x02) && (hr & 0x80)) {
        hr = (uint8_t)(((hr & 0x7F) + 12) % 24);
    }

    out->second = sec;
    out->minute = min;
    out->hour   = hr & 0x7F;
    out->day    = day;
    out->month  = month;
    out->year   = (uint16_t)(2000 + year);
}
