/* Plataforma: Vita (platform_vita.c) o arnes de PC sin ventana (platform_pc.c). */
#pragma once
#define PLAT_W 960
#define PLAT_H 544
void plat_init(void);
void plat_poll(void);
int plat_button(int sdl_button);          /* SDL_GameControllerButton -> 0/1 */
int plat_axis(int sdl_axis);              /* -32768..32767 */
int plat_next_button_event(int *btn, int *down);
int plat_quit_requested(void);
void plat_sleep_ms(int ms);
