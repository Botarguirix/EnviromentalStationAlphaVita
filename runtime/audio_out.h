#pragma once
#include <stdint.h>
/* 44100 Hz: los sonidos del juego vienen a 44100 (Ogg -> PCM float); a esta frecuencia pasan sin remuestrear.
   Antes era 48000 con muestra más cercana, y se oía áspero. */
#define AUDIO_RATE 44100
/* 1024 muestras (23,2 ms): la mezcla del juego (OnBufferEnd, codigo traducido) tiene picos de ~23 ms; con dos bloques hay 46 ms de margen */
#define AUDIO_GRAIN 1024
void audio_out_start(void);
void xaudio_mix(int16_t *out, int n);
