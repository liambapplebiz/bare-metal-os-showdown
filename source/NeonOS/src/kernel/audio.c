#include "audio.h"
#include "io.h"

typedef struct {
    uint16_t freq;
    uint16_t ticks; /* 10ms per tick at 100 Hz */
} Note;

#define AUDIO_QUEUE_CAP 32

static volatile Note g_queue[AUDIO_QUEUE_CAP];
static volatile uint32_t g_q_head = 0;
static volatile uint32_t g_q_tail = 0;
static volatile uint32_t g_rem_ticks = 0;
static volatile bool g_muted = false;
static volatile bool g_playing = false;

static void speaker_hw_on(uint32_t freq_hz) {
    if (freq_hz < 20 || freq_hz > 20000 || g_muted) {
        uint8_t tmp = inb(0x61);
        outb(0x61, tmp & 0xFC);
        return;
    }
    uint32_t div = 1193182U / freq_hz;
    outb(0x43, 0xB6); /* PIT Channel 2, lobyte/hibyte, square wave */
    outb(0x42, (uint8_t)(div & 0xFF));
    outb(0x42, (uint8_t)((div >> 8) & 0xFF));
    uint8_t tmp = inb(0x61);
    if ((tmp & 3) != 3) {
        outb(0x61, tmp | 3);
    }
}

static void speaker_hw_off(void) {
    uint8_t tmp = inb(0x61);
    outb(0x61, tmp & 0xFC);
}

static void queue_clear(void) {
    g_q_head = 0;
    g_q_tail = 0;
    g_rem_ticks = 0;
    g_playing = false;
    speaker_hw_off();
}

static void queue_push(uint16_t freq, uint16_t ticks) {
    uint32_t next = (g_q_tail + 1) % AUDIO_QUEUE_CAP;
    if (next == g_q_head) return;
    g_queue[g_q_tail].freq = freq;
    g_queue[g_q_tail].ticks = ticks;
    g_q_tail = next;
}

void audio_init(void) {
    queue_clear();
    g_muted = false;
    serial_printf("[AUDIO] PC Speaker (PIT Ch2 0x42 / Gate 0x61) ready\n");
}

void audio_stop(void) {
    queue_clear();
}

void audio_tick(void) {
    if (g_rem_ticks > 0) {
        g_rem_ticks--;
        if (g_rem_ticks > 0) return;
    }

    if (g_q_head != g_q_tail) {
        Note n = g_queue[g_q_head];
        g_q_head = (g_q_head + 1) % AUDIO_QUEUE_CAP;
        g_rem_ticks = n.ticks;
        if (n.freq > 0 && !g_muted) {
            speaker_hw_on(n.freq);
            g_playing = true;
        } else {
            speaker_hw_off();
            g_playing = false;
        }
    } else {
        if (g_playing) {
            speaker_hw_off();
            g_playing = false;
        }
    }
}

void audio_play_tone(uint32_t freq_hz, uint32_t duration_ticks) {
    if (g_muted) return;
    queue_clear();
    queue_push((uint16_t)freq_hz, (uint16_t)duration_ticks);
}

void audio_play_boot_chime(void) {
    if (g_muted) return;
    queue_clear();
    /* Crisp futuristic NeonOS arpeggio: C5 -> E5 -> G5 -> B5 -> C6 */
    queue_push(523, 7);
    queue_push(0, 1);
    queue_push(659, 7);
    queue_push(0, 1);
    queue_push(784, 7);
    queue_push(0, 1);
    queue_push(988, 7);
    queue_push(0, 1);
    queue_push(1047, 16);
}

void audio_play_click(void) {
    if (g_muted) return;
    queue_clear();
    queue_push(1480, 2);
}

void audio_play_open(void) {
    if (g_muted) return;
    queue_clear();
    queue_push(660, 3);
    queue_push(880, 5);
}

void audio_play_hit(void) {
    if (g_muted) return;
    queue_clear();
    queue_push(440, 3);
}

void audio_play_brick(void) {
    if (g_muted) return;
    queue_clear();
    queue_push(880, 2);
    queue_push(1175, 3);
}

void audio_play_win(void) {
    if (g_muted) return;
    queue_clear();
    queue_push(523, 6);
    queue_push(659, 6);
    queue_push(784, 6);
    queue_push(1047, 14);
}

void audio_play_beep_melody(void) {
    if (g_muted) return;
    queue_clear();
    queue_push(440, 6);
    queue_push(554, 6);
    queue_push(659, 6);
    queue_push(880, 10);
}

bool audio_is_muted(void) {
    return g_muted;
}

void audio_set_muted(bool muted) {
    g_muted = muted;
    if (muted) {
        queue_clear();
    }
}

bool audio_is_playing(void) {
    return g_playing;
}
