# Eventos ligados a cada sala (ESA)

Sacado del código traducido con `eventos.py` (scratchpad; patrón: el evento compara `global[0]==X` y `global[1]==Y`). Solo nombres de sección de `Dialogue.lar`, de sonidos y de valores; ningún texto del juego.

- **Diálogo**: sección de `Dialogue.lar` que el evento pone en el cuadro de diálogo.
- **Contador**: valores de `[frame+0x1620]+0x2e8` (fase/tiempo de la sala) que disparan eventos. Al teletransportarse el contador sigue corriendo: los diálogos de escena (p. ej. `howdareyou` en 6-23 con contador 80) **saltan solos**, aunque en una partida normal hay condiciones previas.
- **Teletransporte**: el evento escribe `global[0]`, `global[1]` (y `global[8]`) y activa el grupo `0x105be`.
- **Guardar/cargar**: eventos que leen o escriben la partida en esa sala (cabinas rojas de guardado, inicio, final).

Total: 350 eventos en 111 salas.

| Sala | Eventos | Diálogos | Teletransporte | Contador | Guardar/cargar | Sonidos de escena |
|---|---|---|---|---|---|---|
| 1-16 | 1 |  |  |  |  |  |
| 1-17 | 1 |  |  |  |  |  |
| 1-24 | 1 |  |  |  |  |  |
| 2-8 | 7 |  |  |  |  |  |
| 2-14 | 1 | switch |  |  |  |  |
| 2-18 | 1 |  |  |  |  |  |
| 2-19 | 3 |  |  |  |  |  |
| 2-24 | 12 | end, epilogue |  |  | sí |  |
| 4-8 | 1 |  |  |  |  |  |
| 4-18 | 1 | megas |  |  |  |  |
| 4-23 | 5 |  |  |  |  | THING_GHOST |
| 5-3 | 1 |  |  |  |  |  |
| 5-11 | 1 |  |  |  |  |  |
| 5-21 | 7 | anger, anger2, fascinating, go us |  |  | sí |  |
| 5-22 | 1 |  |  |  |  |  |
| 6-1 | 2 |  |  |  |  |  |
| 6-22 | 3 |  |  |  |  |  |
| 6-23 | 12 | howdareyou |  | 10, 80, 85 |  | Player_jump |
| 6-24 | 17 |  |  | 100, 300 |  | Enemy_lazer_explode, General_appearing_wall |
| 7-2 | 3 |  |  |  |  | Boss6_start |
| 7-4 | 11 | ghjulp, leaving |  |  | sí | Boss3_move13, Player_spaceship_landing1 |
| 7-10 | 3 | wreck1 |  |  |  |  |
| 7-13 | 5 |  |  |  |  |  |
| 7-19 | 2 |  |  |  |  |  |
| 8-6 | 2 |  |  |  |  |  |
| 8-15 | 5 |  |  |  |  |  |
| 9-3 | 1 |  |  |  |  |  |
| 9-4 | 2 | iwonder |  |  |  |  |
| 9-19 | 1 |  |  |  |  |  |
| 9-21 | 4 |  | → 18,9 | 2, 50, 300 |  | Boss13_psychedelic_circles |
| 10-6 | 2 |  |  |  |  |  |
| 10-9 | 1 | noaccess2 |  |  |  |  |
| 11-9 | 2 | deeper |  |  |  |  |
| 11-10 | 2 | access |  |  |  |  |
| 11-14 | 6 |  |  |  |  | UI_dialogue_start_box, UI_hover |
| 11-15 | 1 |  |  |  |  |  |
| 11-16 | 5 | Power, PowerB |  |  |  | General_push_button |
| 11-19 | 4 | gateA, gateo, offline |  |  |  |  |
| 11-20 | 4 | gateC, gateo, offline |  |  |  |  |
| 12-5 | 5 | disks |  |  |  | General_explosion_mega1 |
| 12-17 | 1 |  |  |  |  |  |
| 13-4 | 1 | whooops |  |  |  |  |
| 13-5 | 3 |  |  |  |  |  |
| 13-10 | 1 |  |  |  |  |  |
| 13-11 | 3 | accessget, accesslvl2 |  |  |  |  |
| 14-3 | 2 |  |  |  |  |  |
| 14-9 | 16 | access |  | 1 |  |  |
| 14-12 | 2 |  |  |  |  |  |
| 14-18 | 1 |  |  |  |  |  |
| 15-3 | 1 | level3 |  |  |  |  |
| 15-5 | 1 |  |  |  |  |  |
| 15-20 | 2 |  |  |  |  |  |
| 15-21 | 3 |  |  |  |  |  |
| 16-18 | 4 |  |  |  |  |  |
| 17-9 | 1 |  |  |  |  |  |
| 17-18 | 3 | gateB, gateo, offline |  |  |  |  |
| 17-20 | 3 | gateD, gateo, offline |  |  |  |  |
| 17-24 | 1 |  |  |  |  |  |
| 18-1 | 2 |  |  |  |  |  |
| 18-5 | 3 |  |  |  |  |  |
| 18-8 | 3 | secproblem |  |  |  |  |
| 18-9 | 3 | banter |  |  |  |  |
| 18-22 | 6 |  |  |  |  | General_Push_button |
| 19-8 | 1 |  |  |  |  |  |
| 19-17 | 3 |  |  |  |  |  |
| 21-3 | 2 | error |  |  |  |  |
| 21-14 | 1 |  |  |  |  |  |
| 21-18 | 2 |  |  |  |  | Boss6_start |
| 21-20 | 2 |  |  |  |  |  |
| 22-8 | 3 |  |  |  |  |  |
| 22-15 | 2 |  |  |  |  |  |
| 22-16 | 15 |  |  |  |  | Player_heal |
| 23-5 | 1 |  |  |  |  |  |
| 23-9 | 7 |  |  |  |  | General_rock_hit2 |
| 23-12 | 2 |  |  |  |  |  |
| 24-19 | 4 | bzz |  |  |  |  |
| 25-4 | 2 |  |  |  |  |  |
| 25-6 | 1 |  |  |  |  |  |
| 25-16 | 2 |  |  |  |  |  |
| 26-3 | 6 | wreckdoor |  |  |  | General_explosion_mega2 |
| 26-4 | 2 |  |  |  |  |  |
| 26-7 | 2 |  |  |  |  |  |
| 26-17 | 1 |  |  |  |  |  |
| 26-19 | 3 |  |  |  |  |  |
| 27-8 | 1 |  |  |  |  |  |
| 27-10 | 5 |  |  |  |  | Boss3_activate |
| 28-1 | 1 |  |  |  |  |  |
| 28-4 | 2 |  |  |  |  |  |
| 28-14 | 2 | teles |  |  |  |  |
| 28-23 | 3 | wreckaccess, wrecknoaccess |  |  |  |  |
| 28-24 | 2 |  |  |  |  |  |
| 29-7 | 1 |  |  |  |  | General_push_button |
| 29-8 | 1 |  |  |  |  |  |
| 29-9 | 1 | inforrr |  |  |  |  |
| 29-12 | 1 | noaccess2 |  |  |  |  |
| 29-15 | 6 |  |  |  |  | Boss3_activate |
| 29-16 | 4 |  |  |  |  |  |
| 29-19 | 1 |  |  |  |  |  |
| 29-24 | 2 |  |  |  |  |  |
| 30-8 | 1 |  |  |  |  |  |
| 30-9 | 2 |  |  |  |  |  |
| 30-10 | 1 |  |  |  |  |  |
| 30-11 | 1 |  |  |  |  |  |
| 30-12 | 1 |  |  |  |  |  |
| 30-13 | 4 |  |  |  |  |  |
| 31-1 | 1 |  |  |  |  |  |
| 31-4 | 2 |  |  |  |  |  |
| 31-6 | 1 |  |  |  |  |  |
| 31-8 | 16 |  |  | 150, 230 |  | Boss11_small_blue_lazer_balls_charge, Enemy_lazer_big, General_explosion_mega1 |
| 31-19 | 6 |  |  |  |  |  |
| 31-24 | 2 |  |  |  |  | Boss8_face_come_out, Boss9_blue_fire_cross |
