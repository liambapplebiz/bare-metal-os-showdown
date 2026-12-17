#ifndef NEON_AUDIO_H
#define NEON_AUDIO_H

#include "types.h"

void audio_init(void);
void audio_tick(void);
void audio_stop(void);
void audio_play_tone(uint32_t freq_hz, uint32_t duration_ticks);
void audio_play_boot_chime(void);
void audio_play_click(void);
void audio_play_open(void);
void audio_play_hit(void);
void audio_play_brick(void);
void audio_play_win(void);
void audio_play_beep_melody(void);

bool audio_is_muted(void);
void audio_set_muted(bool muted);
bool audio_is_playing(void);

#endif
