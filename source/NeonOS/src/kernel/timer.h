#ifndef NEON_TIMER_H
#define NEON_TIMER_H

#include "types.h"

#define TIMER_HZ 100

typedef struct {
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
    uint8_t day;
    uint8_t month;
    uint16_t year;
} RtcTime;

void     timer_init(void);
uint64_t timer_ticks(void);
uint64_t timer_ms(void);
void     timer_sleep_ms(uint64_t ms);
void     rtc_read(RtcTime* out);

#endif
