#pragma once
#include <stdint.h>
#define AUDIO_RATE 48000
#define AUDIO_GRAIN 512
void audio_out_start(void);
void xaudio_mix(int16_t *out, int n);
