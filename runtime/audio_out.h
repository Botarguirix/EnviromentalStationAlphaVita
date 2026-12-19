#pragma once
#include <stdint.h>
/* 44100 Hz: los sonidos del juego vienen a 44100 (Ogg -> PCM float); a esta frecuencia pasan sin remuestrear.
   Antes era 48000 con muestra más cercana, y se oía áspero. */
#define AUDIO_RATE 44100
#define AUDIO_GRAIN 512
void audio_out_start(void);
void xaudio_mix(int16_t *out, int n);
