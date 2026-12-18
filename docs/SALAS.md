# Salas de Environmental Station Alpha

Listado sacado de `Data/*.arr` de la copia de Steam (solo nombres; nada del juego entra al repositorio).
Cada sala es `Data/X-Y.arr`; el juego la carga con `global[0]=X`, `global[1]=Y` y el grupo `[frame+0x105be]` (ver `runtime/trucos.c`).

Desde el 18-12 las salas se revisan con **recorridos manuales**; el recorrido automático solo deja estas cifras de carga y fps.

Leyenda: ✅ visto en la Vita (carga y 60 fps) · ⚠️ carga pero baja de 60 fps · ❌ falla o no se pudo medir · ⬜ sin probar

Medido el 18-12-2026 en la .67 a 333 MHz, 300 frames por sala, sin el agente leyendo durante la medida (`SOLO_MEDIR=1 tools/recorrido.sh 300 0 todas`,
resumen en `capturas/vita/recorrido_1417.txt`). "Sala lenta" = menos de 58 fps o más de un 2 % de frames de más de 25 ms.

## Mapa (254 salas normales en una cuadrícula de 32×25)

```
    0  1  2  3  4  5  6  7  8  9  10 11 12 13 14 15 16 17 18 19 20 21 22 23 24 25 26 27 28 29 30 31 
  0  ·  ·  ·  ·  ·  ·  ·  ·  ·  #  #  #  ·  ·  #  ·  ·  #  ·  ·  ·  ·  #  ·  ·  #  ·  ·  ·  ·  ·  · 
  1  #  ·  #  ·  ·  ·  #  #  ·  ·  #  ·  ·  ·  ·  ·  ·  ·  #  ·  ·  #  ·  ·  ·  ·  ·  ·  #  ·  ·  # 
  2  ·  ·  ·  ·  #  ·  ·  #  ·  ·  #  #  ·  #  ·  ·  ·  #  ·  ·  ·  #  ·  ·  #  #  #  ·  ·  ·  ·  · 
  3  #  #  ·  #  #  #  ·  ·  ·  #  ·  ·  ·  ·  #  #  ·  ·  #  ·  #  #  ·  #  ·  ·  #  ·  #  #  ·  · 
  4  ·  ·  ·  ·  #  ·  ·  #  ·  #  ·  ·  #  #  ·  #  #  ·  #  ·  ·  #  #  ·  ·  ·  #  ·  #  ·  ·  # 
  5  #  ·  #  ·  ·  ·  ·  ·  ·  ·  ·  ·  #  #  ·  #  ·  ·  #  ·  ·  ·  ·  #  ·  ·  #  ·  ·  ·  ·  · 
  6  #  ·  ·  ·  ·  ·  ·  ·  #  ·  #  ·  #  #  ·  ·  ·  ·  ·  ·  ·  ·  ·  ·  ·  #  ·  ·  ·  ·  ·  # 
  7  #  ·  ·  ·  ·  ·  ·  ·  ·  ·  ·  ·  ·  ·  ·  #  ·  #  ·  ·  #  ·  ·  ·  ·  ·  #  #  ·  #  ·  · 
  8  #  ·  #  ·  #  ·  ·  ·  ·  ·  #  ·  ·  #  ·  ·  ·  ·  #  #  ·  #  #  ·  #  #  #  #  ·  #  #  # 
  9  ·  ·  ·  ·  #  ·  ·  ·  ·  ·  #  #  ·  ·  #  ·  #  #  #  ·  #  ·  ·  #  #  #  ·  ·  ·  #  #  · 
 10  #  #  ·  #  ·  ·  ·  #  ·  ·  ·  #  ·  #  ·  ·  ·  #  #  #  ·  ·  ·  ·  ·  ·  ·  #  ·  #  #  · 
 11  ·  ·  ·  ·  #  #  ·  ·  ·  #  ·  ·  ·  #  #  ·  ·  #  ·  ·  #  ·  #  #  ·  ·  #  ·  #  ·  #  · 
 12  ·  ·  ·  #  ·  ·  ·  ·  ·  ·  #  ·  #  #  #  ·  #  ·  #  ·  #  ·  ·  #  #  ·  ·  ·  ·  #  #  · 
 13  #  ·  ·  ·  ·  ·  ·  #  ·  ·  #  ·  ·  ·  #  ·  #  ·  ·  #  #  ·  ·  ·  ·  ·  #  ·  #  ·  #  · 
 14  #  ·  #  ·  #  ·  ·  ·  ·  #  ·  #  #  ·  #  #  ·  ·  ·  #  #  #  #  #  #  ·  #  ·  #  ·  ·  · 
 15  ·  ·  #  #  ·  ·  #  ·  #  ·  ·  #  ·  ·  ·  #  #  ·  ·  ·  #  ·  #  ·  ·  ·  #  ·  ·  #  ·  · 
 16  ·  #  ·  ·  ·  ·  ·  ·  ·  ·  ·  #  ·  #  ·  #  ·  ·  #  ·  #  #  #  ·  #  #  ·  ·  ·  #  ·  · 
 17  ·  #  ·  #  #  ·  ·  ·  ·  ·  ·  #  #  ·  ·  #  #  ·  ·  #  ·  ·  ·  ·  ·  ·  #  ·  ·  ·  ·  · 
 18  ·  ·  #  ·  #  ·  #  #  ·  ·  ·  ·  ·  ·  #  ·  #  #  ·  ·  #  #  ·  #  ·  ·  ·  ·  ·  ·  ·  · 
 19  #  ·  #  ·  ·  ·  ·  #  ·  #  #  #  ·  ·  ·  ·  ·  ·  ·  ·  ·  ·  ·  ·  #  ·  #  ·  ·  #  ·  # 
 20  ·  ·  ·  ·  ·  ·  ·  #  ·  ·  ·  #  ·  ·  ·  #  ·  #  ·  ·  ·  #  #  ·  ·  ·  ·  ·  ·  #  ·  · 
 21  ·  ·  #  ·  ·  #  ·  ·  ·  #  ·  ·  ·  ·  #  #  ·  ·  ·  ·  ·  #  ·  ·  ·  ·  ·  ·  ·  ·  ·  # 
 22  #  ·  ·  ·  ·  #  #  ·  ·  ·  ·  ·  ·  ·  ·  ·  ·  #  #  ·  ·  ·  #  ·  #  ·  ·  ·  #  ·  ·  · 
 23  #  ·  ·  ·  #  ·  #  ·  ·  ·  ·  ·  ·  ·  ·  ·  ·  ·  ·  ·  ·  ·  #  ·  ·  ·  ·  ·  #  ·  ·  · 
 24  #  #  #  ·  ·  ·  #  ·  #  #  ·  ·  ·  ·  ·  ·  ·  #  ·  ·  ·  ·  ·  ·  ·  ·  ·  ·  #  #  ·  · 
```

## Estado por sala

| # | Sala | Estado | Carga | fps | Peor frame | Notas |
|---|---|---|---|---|---|---|
| 1 | 0-1 | ✅ | 73 ms | 59.9 | 32.27 ms |  |
| 2 | 0-3 | ❌ | 77 ms | — | — | sala especial (laberinto de paredes de ruido, sin jugador visible): el gancho de eventos deja de llamarse; la vida no baja. Revisar a mano |
| 3 | 0-5 | ✅ | 74 ms | 59.9 | 35.55 ms |  |
| 4 | 0-6 | ❌ | 78 ms | — | — | game over al entrar (el personaje muere): fps no válidos; repetir con modo dios |
| 5 | 0-7 | ✅ | 85 ms | 59.9 | 49.43 ms |  |
| 6 | 0-8 | ⚠️ | 100 ms | 54.4 | 39.16 ms | CPU-bound (lógica traducida en el hilo principal) |
| 7 | 0-10 | ⚠️ | 104 ms | 58.0 | 31.71 ms | CPU-bound (lógica traducida en el hilo principal) |
| 8 | 0-13 | ⚠️ | 79 ms | 49.7 | 35.33 ms | CPU-bound (lógica traducida en el hilo principal) |
| 9 | 0-14 | ⚠️ | 80 ms | 55.9 | 32.82 ms | CPU-bound (lógica traducida en el hilo principal) |
| 10 | 0-19 | ⚠️ | 81 ms | 57.7 | 29.94 ms | CPU-bound (lógica traducida en el hilo principal) |
| 11 | 0-22 | ⚠️ | 77 ms | 57.6 | 29.19 ms | CPU-bound (lógica traducida en el hilo principal) |
| 12 | 0-23 | ❌ | 78 ms | — | — | game over al entrar (el personaje muere): fps no válidos; repetir con modo dios |
| 13 | 0-24 | ✅ | 73 ms | 58.1 | 30.13 ms |  |
| 14 | 1-3 | ⚠️ | 76 ms | 57.4 | 26.56 ms | CPU-bound (lógica traducida en el hilo principal) |
| 15 | 1-10 | ❌ | 77 ms | — | — | game over al entrar (el personaje muere): fps no válidos; repetir con modo dios |
| 16 | 1-16 | ✅ | 98 ms | 58.1 | 29.83 ms |  |
| 17 | 1-17 | ✅ | 102 ms | 58.2 | 28.48 ms |  |
| 18 | 1-24 | ⚠️ | 76 ms | 57.9 | 27.61 ms | CPU-bound (lógica traducida en el hilo principal) |
| 19 | 2-1 | ⚠️ | 108 ms | 57.9 | 27.32 ms | CPU-bound (lógica traducida en el hilo principal) |
| 20 | 2-5 | ❌ | 76 ms | — | — | game over al entrar (el personaje muere): fps no válidos; repetir con modo dios |
| 21 | 2-8 | ✅ | 96 ms | 58.2 | 27.66 ms |  |
| 22 | 2-14 | ⚠️ | 98 ms | 58.0 | 32.64 ms | CPU-bound (lógica traducida en el hilo principal) |
| 23 | 2-15 | ⚠️ | 105 ms | 57.9 | 31.87 ms | CPU-bound (lógica traducida en el hilo principal) |
| 24 | 2-18 | ⚠️ | 78 ms | 57.9 | 29.02 ms | CPU-bound (lógica traducida en el hilo principal) |
| 25 | 2-19 | ⚠️ | 98 ms | 57.1 | 30.52 ms | CPU-bound (lógica traducida en el hilo principal) |
| 26 | 2-21 | ⚠️ | 79 ms | 49.9 | 34.31 ms | CPU-bound (lógica traducida en el hilo principal) |
| 27 | 2-24 | ⚠️ | 79 ms | 57.8 | 28.18 ms | CPU-bound (lógica traducida en el hilo principal) |
| 28 | 3-3 | ⚠️ | 77 ms | 57.9 | 27.06 ms | CPU-bound (lógica traducida en el hilo principal) |
| 29 | 3-10 | ❌ | 102 ms | — | — | game over al entrar (el personaje muere): fps no válidos; repetir con modo dios |
| 30 | 3-12 | ⚠️ | 134 ms | 54.7 | 32.71 ms | CPU-bound (lógica traducida en el hilo principal) |
| 31 | 3-15 | ⚠️ | 80 ms | 57.2 | 29.80 ms | CPU-bound (lógica traducida en el hilo principal) |
| 32 | 3-17 | ⚠️ | 100 ms | 57.7 | 28.71 ms | CPU-bound (lógica traducida en el hilo principal) |
| 33 | 4-2 | ✅ | 76 ms | 58.3 | 25.94 ms |  |
| 34 | 4-3 | ❌ | 75 ms | — | — | game over al entrar (el personaje muere): fps no válidos; repetir con modo dios |
| 35 | 4-4 | ⚠️ | 71 ms | 57.9 | 26.33 ms | CPU-bound (lógica traducida en el hilo principal) |
| 36 | 4-8 | ❌ | 76 ms | — | — | game over al entrar (el personaje muere): fps no válidos; repetir con modo dios |
| 37 | 4-9 | ✅ | 94 ms | 58.3 | 31.76 ms |  |
| 38 | 4-11 | ✅ | 104 ms | 58.5 | 27.44 ms |  |
| 39 | 4-14 | ⚠️ | 77 ms | 56.9 | 33.35 ms | CPU-bound (lógica traducida en el hilo principal) |
| 40 | 4-17 | ✅ | 106 ms | 58.1 | 28.07 ms |  |
| 41 | 4-18 | ⚠️ | 115 ms | 57.2 | 32.16 ms | CPU-bound (lógica traducida en el hilo principal) |
| 42 | 4-23 | ⚠️ | 86 ms | 58.0 | 27.81 ms | CPU-bound (lógica traducida en el hilo principal) |
| 43 | 5-3 | ❌ | 67 ms | — | — | game over al entrar (el personaje muere): fps no válidos; repetir con modo dios |
| 44 | 5-11 | ✅ | 71 ms | 58.2 | 27.47 ms |  |
| 45 | 5-21 | ⚠️ | 75 ms | 57.8 | 26.47 ms | CPU-bound (lógica traducida en el hilo principal) |
| 46 | 5-22 | ❌ | 76 ms | — | — | game over al entrar (el personaje muere): fps no válidos; repetir con modo dios |
| 47 | 6-1 | ⚠️ | 71 ms | 52.1 | 35.38 ms | CPU-bound (lógica traducida en el hilo principal) |
| 48 | 6-15 | ⚠️ | 108 ms | 51.0 | 34.10 ms | CPU-bound (lógica traducida en el hilo principal) |
| 49 | 6-18 | ✅ | 81 ms | 58.2 | 28.10 ms |  |
| 50 | 6-22 | ✅ | 75 ms | 58.4 | 27.34 ms |  |
| 51 | 6-23 | ⚠️ | 77 ms | 57.8 | 29.18 ms | CPU-bound (lógica traducida en el hilo principal) |
| 52 | 6-24 | ⚠️ | 102 ms | 57.9 | 27.94 ms | CPU-bound (lógica traducida en el hilo principal) |
| 53 | 7-1 | ⚠️ | 76 ms | 52.2 | 34.29 ms | CPU-bound (lógica traducida en el hilo principal) |
| 54 | 7-2 | ⚠️ | 81 ms | 56.0 | 33.50 ms | CPU-bound (lógica traducida en el hilo principal) |
| 55 | 7-4 | ✅ | 105 ms | 58.2 | 27.15 ms |  |
| 56 | 7-10 | ⚠️ | 75 ms | 57.7 | 29.09 ms | CPU-bound (lógica traducida en el hilo principal) |
| 57 | 7-13 | ⚠️ | 92 ms | 39.7 | 36.09 ms | CPU-bound (lógica traducida en el hilo principal) |
| 58 | 7-18 | ⚠️ | 78 ms | 47.4 | 36.91 ms | CPU-bound (lógica traducida en el hilo principal) |
| 59 | 7-19 | ✅ | 84 ms | 58.2 | 32.82 ms |  |
| 60 | 7-20 | ✅ | 76 ms | 58.2 | 28.58 ms |  |
| 61 | 8-6 | ⚠️ | 76 ms | 57.5 | 28.53 ms | CPU-bound (lógica traducida en el hilo principal) |
| 62 | 8-15 | ⚠️ | 75 ms | 55.8 | 32.94 ms | CPU-bound (lógica traducida en el hilo principal) |
| 63 | 8-24 | ⚠️ | 80 ms | 57.8 | 29.94 ms | CPU-bound (lógica traducida en el hilo principal) |
| 64 | 9-0 | ⚠️ | 80 ms | 56.2 | 34.77 ms | CPU-bound (lógica traducida en el hilo principal) |
| 65 | 9-3 | ⚠️ | 79 ms | 57.5 | 32.37 ms | CPU-bound (lógica traducida en el hilo principal) |
| 66 | 9-4 | ⚠️ | 79 ms | 58.0 | 30.80 ms | CPU-bound (lógica traducida en el hilo principal) |
| 67 | 9-11 | ⚠️ | 103 ms | 57.8 | 29.69 ms | CPU-bound (lógica traducida en el hilo principal) |
| 68 | 9-14 | ⚠️ | 79 ms | 36.0 | 40.25 ms | CPU-bound (lógica traducida en el hilo principal) |
| 69 | 9-19 | ✅ | 84 ms | 58.1 | 27.59 ms |  |
| 70 | 9-21 | ⚠️ | 74 ms | 56.1 | 176.15 ms | CPU-bound (lógica traducida en el hilo principal) |
| 71 | 9-24 | ✅ | 76 ms | 58.4 | 26.34 ms |  |
| 72 | 10-0 | ⚠️ | 74 ms | 57.4 | 33.31 ms | CPU-bound (lógica traducida en el hilo principal) |
| 73 | 10-1 | ⚠️ | 80 ms | 57.6 | 29.96 ms | CPU-bound (lógica traducida en el hilo principal) |
| 74 | 10-2 | ⚠️ | 77 ms | 55.5 | 33.48 ms | CPU-bound (lógica traducida en el hilo principal) |
| 75 | 10-6 | ⚠️ | 80 ms | 56.0 | 35.35 ms | CPU-bound (lógica traducida en el hilo principal) |
| 76 | 10-8 | ⚠️ | 104 ms | 56.1 | 32.78 ms | CPU-bound (lógica traducida en el hilo principal) |
| 77 | 10-9 | ⚠️ | 78 ms | 56.0 | 32.87 ms | CPU-bound (lógica traducida en el hilo principal) |
| 78 | 10-12 | ⚠️ | 104 ms | 58.0 | 28.12 ms | CPU-bound (lógica traducida en el hilo principal) |
| 79 | 10-13 | ✅ | 102 ms | 58.2 | 26.24 ms |  |
| 80 | 10-19 | ✅ | 79 ms | 58.2 | 28.57 ms |  |
| 81 | 11-0 | ⚠️ | 102 ms | 53.5 | 35.40 ms | CPU-bound (lógica traducida en el hilo principal) |
| 82 | 11-2 | ⚠️ | 81 ms | 45.8 | 36.79 ms | CPU-bound (lógica traducida en el hilo principal) |
| 83 | 11-9 | ⚠️ | 82 ms | 55.7 | 32.67 ms | CPU-bound (lógica traducida en el hilo principal) |
| 84 | 11-10 | ⚠️ | 106 ms | 57.7 | 31.43 ms | CPU-bound (lógica traducida en el hilo principal) |
| 85 | 11-14 | ⚠️ | 77 ms | 57.7 | 27.58 ms | CPU-bound (lógica traducida en el hilo principal) |
| 86 | 11-15 | ⚠️ | 75 ms | 57.1 | 33.27 ms | CPU-bound (lógica traducida en el hilo principal) |
| 87 | 11-16 | ⚠️ | 80 ms | 54.5 | 33.66 ms | CPU-bound (lógica traducida en el hilo principal) |
| 88 | 11-17 | ✅ | 82 ms | 58.4 | 31.25 ms |  |
| 89 | 11-19 | ⚠️ | 79 ms | 48.5 | 32.41 ms | CPU-bound (lógica traducida en el hilo principal) |
| 90 | 11-20 | ⚠️ | 82 ms | 49.2 | 36.24 ms | CPU-bound (lógica traducida en el hilo principal) |
| 91 | 12-4 | ⚠️ | 78 ms | 47.4 | 36.60 ms | CPU-bound (lógica traducida en el hilo principal) |
| 92 | 12-5 | ✅ | 105 ms | 58.4 | 31.91 ms |  |
| 93 | 12-6 | ⚠️ | 101 ms | 57.6 | 32.09 ms | CPU-bound (lógica traducida en el hilo principal) |
| 94 | 12-12 | ✅ | 79 ms | 58.4 | 33.13 ms |  |
| 95 | 12-14 | ⚠️ | 79 ms | 57.5 | 30.93 ms | CPU-bound (lógica traducida en el hilo principal) |
| 96 | 12-17 | ⚠️ | 77 ms | 55.7 | 34.51 ms | CPU-bound (lógica traducida en el hilo principal) |
| 97 | 13-2 | ⚠️ | 94 ms | 55.0 | 33.50 ms | CPU-bound (lógica traducida en el hilo principal) |
| 98 | 13-4 | ⚠️ | 81 ms | 57.7 | 27.91 ms | CPU-bound (lógica traducida en el hilo principal) |
| 99 | 13-5 | ⚠️ | 92 ms | 57.7 | 30.14 ms | CPU-bound (lógica traducida en el hilo principal) |
| 100 | 13-6 | ⚠️ | 76 ms | 46.6 | 35.87 ms | CPU-bound (lógica traducida en el hilo principal) |
| 101 | 13-8 | ⚠️ | 81 ms | 57.9 | 29.19 ms | CPU-bound (lógica traducida en el hilo principal) |
| 102 | 13-10 | ✅ | 99 ms | 58.1 | 30.17 ms |  |
| 103 | 13-11 | ⚠️ | 99 ms | 57.6 | 29.31 ms | CPU-bound (lógica traducida en el hilo principal) |
| 104 | 13-12 | ⚠️ | 98 ms | 58.0 | 29.90 ms | CPU-bound (lógica traducida en el hilo principal) |
| 105 | 13-16 | ✅ | 76 ms | 58.2 | 31.25 ms |  |
| 106 | 14-0 | ⚠️ | 78 ms | 45.8 | 39.25 ms | CPU-bound (lógica traducida en el hilo principal) |
| 107 | 14-3 | ⚠️ | 81 ms | 57.1 | 31.58 ms | CPU-bound (lógica traducida en el hilo principal) |
| 108 | 14-9 | ⚠️ | 79 ms | 57.0 | 31.89 ms | CPU-bound (lógica traducida en el hilo principal) |
| 109 | 14-11 | ⚠️ | 103 ms | 57.8 | 32.21 ms | CPU-bound (lógica traducida en el hilo principal) |
| 110 | 14-12 | ⚠️ | 103 ms | 57.4 | 26.50 ms | CPU-bound (lógica traducida en el hilo principal) |
| 111 | 14-13 | ✅ | 100 ms | 58.5 | 28.58 ms |  |
| 112 | 14-14 | ⚠️ | 76 ms | 57.9 | 31.66 ms | CPU-bound (lógica traducida en el hilo principal) |
| 113 | 14-18 | ⚠️ | 78 ms | 57.8 | 31.20 ms | CPU-bound (lógica traducida en el hilo principal) |
| 114 | 14-21 | ✅ | 79 ms | 58.4 | 28.34 ms |  |
| 115 | 15-3 | ⚠️ | 75 ms | 56.0 | 33.81 ms | CPU-bound (lógica traducida en el hilo principal) |
| 116 | 15-4 | ✅ | 80 ms | 58.1 | 32.70 ms |  |
| 117 | 15-5 | ⚠️ | 81 ms | 54.7 | 33.57 ms | CPU-bound (lógica traducida en el hilo principal) |
| 118 | 15-7 | ⚠️ | 81 ms | 44.2 | 41.07 ms | CPU-bound (lógica traducida en el hilo principal) |
| 119 | 15-14 | ✅ | 104 ms | 58.1 | 29.42 ms |  |
| 120 | 15-15 | ⚠️ | 77 ms | 57.3 | 30.42 ms | CPU-bound (lógica traducida en el hilo principal) |
| 121 | 15-16 | ⚠️ | 78 ms | 57.6 | 29.18 ms | CPU-bound (lógica traducida en el hilo principal) |
| 122 | 15-17 | ✅ | 76 ms | 58.3 | 32.86 ms |  |
| 123 | 15-20 | ✅ | 78 ms | 58.4 | 31.38 ms |  |
| 124 | 15-21 | ⚠️ | 79 ms | 57.9 | 33.01 ms | CPU-bound (lógica traducida en el hilo principal) |
| 125 | 16-4 | ⚠️ | 104 ms | 53.7 | 34.24 ms | CPU-bound (lógica traducida en el hilo principal) |
| 126 | 16-9 | ⚠️ | 82 ms | 54.1 | 34.08 ms | CPU-bound (lógica traducida en el hilo principal) |
| 127 | 16-12 | ⚠️ | 77 ms | 57.0 | 30.82 ms | CPU-bound (lógica traducida en el hilo principal) |
| 128 | 16-13 | ⚠️ | 103 ms | 57.7 | 29.75 ms | CPU-bound (lógica traducida en el hilo principal) |
| 129 | 16-15 | ⚠️ | 100 ms | 56.5 | 36.22 ms | CPU-bound (lógica traducida en el hilo principal) |
| 130 | 16-17 | ⚠️ | 80 ms | 49.6 | 34.91 ms | CPU-bound (lógica traducida en el hilo principal) |
| 131 | 16-18 | ⚠️ | 83 ms | 55.0 | 29.30 ms | CPU-bound (lógica traducida en el hilo principal) |
| 132 | 17-0 | ⚠️ | 80 ms | 50.5 | 35.40 ms | CPU-bound (lógica traducida en el hilo principal) |
| 133 | 17-2 | ⚠️ | 106 ms | 47.9 | 37.08 ms | CPU-bound (lógica traducida en el hilo principal) |
| 134 | 17-7 | ✅ | 83 ms | 58.2 | 31.89 ms |  |
| 135 | 17-9 | ⚠️ | 79 ms | 57.8 | 32.51 ms | CPU-bound (lógica traducida en el hilo principal) |
| 136 | 17-10 | ✅ | 103 ms | 58.2 | 30.34 ms |  |
| 137 | 17-11 | ✅ | 103 ms | 58.0 | 31.93 ms |  |
| 138 | 17-18 | ⚠️ | 77 ms | 41.4 | 37.30 ms | CPU-bound (lógica traducida en el hilo principal) |
| 139 | 17-20 | ⚠️ | 83 ms | 57.3 | 31.19 ms | CPU-bound (lógica traducida en el hilo principal) |
| 140 | 17-22 | ⚠️ | 74 ms | 56.5 | 32.24 ms | CPU-bound (lógica traducida en el hilo principal) |
| 141 | 17-24 | ⚠️ | 79 ms | 55.9 | 30.00 ms | CPU-bound (lógica traducida en el hilo principal) |
| 142 | 18-1 | ✅ | 77 ms | 58.0 | 30.34 ms |  |
| 143 | 18-3 | ⚠️ | 100 ms | 56.9 | 33.21 ms | CPU-bound (lógica traducida en el hilo principal) |
| 144 | 18-4 | ⚠️ | 103 ms | 48.7 | 36.21 ms | CPU-bound (lógica traducida en el hilo principal) |
| 145 | 18-5 | ⚠️ | 82 ms | 46.4 | 38.68 ms | CPU-bound (lógica traducida en el hilo principal) |
| 146 | 18-8 | ⚠️ | 103 ms | 57.4 | 31.52 ms | CPU-bound (lógica traducida en el hilo principal) |
| 147 | 18-9 | ⚠️ | 76 ms | 57.6 | 27.44 ms | CPU-bound (lógica traducida en el hilo principal) |
| 148 | 18-10 | ⚠️ | 73 ms | 57.2 | 31.68 ms | CPU-bound (lógica traducida en el hilo principal) |
| 149 | 18-12 | ⚠️ | 105 ms | 53.4 | 33.89 ms | CPU-bound (lógica traducida en el hilo principal) |
| 150 | 18-16 | ⚠️ | 77 ms | 44.6 | 37.24 ms | CPU-bound (lógica traducida en el hilo principal) |
| 151 | 18-22 | ✅ | 84 ms | 58.1 | 28.41 ms |  |
| 152 | 19-8 | ✅ | 103 ms | 58.4 | 27.52 ms |  |
| 153 | 19-10 | ✅ | 75 ms | 58.3 | 29.54 ms |  |
| 154 | 19-13 | ⚠️ | 75 ms | 57.6 | 30.47 ms | CPU-bound (lógica traducida en el hilo principal) |
| 155 | 19-14 | ✅ | 102 ms | 58.3 | 31.80 ms |  |
| 156 | 19-17 | ✅ | 77 ms | 58.3 | 30.20 ms |  |
| 157 | 20-3 | ✅ | 100 ms | 58.1 | 32.20 ms |  |
| 158 | 20-7 | ✅ | 106 ms | 58.2 | 29.30 ms |  |
| 159 | 20-9 | ⚠️ | 114 ms | 57.8 | 30.64 ms | CPU-bound (lógica traducida en el hilo principal) |
| 160 | 20-11 | ✅ | 102 ms | 58.4 | 31.43 ms |  |
| 161 | 20-12 | ⚠️ | 78 ms | 47.9 | 36.05 ms | CPU-bound (lógica traducida en el hilo principal) |
| 162 | 20-13 | ⚠️ | 84 ms | 51.4 | 29.33 ms | CPU-bound (lógica traducida en el hilo principal) |
| 163 | 20-14 | ✅ | 102 ms | 58.2 | 31.29 ms |  |
| 164 | 20-15 | ⚠️ | 77 ms | 52.8 | 34.85 ms | CPU-bound (lógica traducida en el hilo principal) |
| 165 | 20-16 | ⚠️ | 82 ms | 57.2 | 30.38 ms | CPU-bound (lógica traducida en el hilo principal) |
| 166 | 20-18 | ⚠️ | 79 ms | 57.5 | 29.95 ms | CPU-bound (lógica traducida en el hilo principal) |
| 167 | 21-1 | ⚠️ | 87 ms | 57.0 | 32.10 ms | CPU-bound (lógica traducida en el hilo principal) |
| 168 | 21-2 | ✅ | 207 ms | 58.3 | 31.64 ms |  |
| 169 | 21-3 | ✅ | 79 ms | 58.3 | 30.71 ms |  |
| 170 | 21-4 | ✅ | 78 ms | 58.2 | 32.49 ms |  |
| 171 | 21-8 | ⚠️ | 82 ms | 57.5 | 33.42 ms | CPU-bound (lógica traducida en el hilo principal) |
| 172 | 21-14 | ✅ | 79 ms | 58.5 | 32.62 ms |  |
| 173 | 21-16 | ⚠️ | 140 ms | 53.4 | 34.64 ms | CPU-bound (lógica traducida en el hilo principal) |
| 174 | 21-18 | ✅ | 82 ms | 58.1 | 31.11 ms |  |
| 175 | 21-20 | ✅ | 80 ms | 58.3 | 28.41 ms |  |
| 176 | 21-21 | ⚠️ | 76 ms | 50.3 | 38.53 ms | CPU-bound (lógica traducida en el hilo principal) |
| 177 | 22-0 | ⚠️ | 80 ms | 57.1 | 32.88 ms | CPU-bound (lógica traducida en el hilo principal) |
| 178 | 22-4 | ⚠️ | 79 ms | 57.4 | 31.82 ms | CPU-bound (lógica traducida en el hilo principal) |
| 179 | 22-8 | ⚠️ | 104 ms | 24.4 | 55.41 ms | CPU-bound (lógica traducida en el hilo principal) |
| 180 | 22-11 | ✅ | 106 ms | 58.0 | 30.79 ms |  |
| 181 | 22-14 | ✅ | 74 ms | 58.3 | 23.90 ms |  |
| 182 | 22-15 | ⚠️ | 78 ms | 57.5 | 23.30 ms | CPU-bound (lógica traducida en el hilo principal) |
| 183 | 22-16 | ⚠️ | 74 ms | 57.3 | 30.30 ms | CPU-bound (lógica traducida en el hilo principal) |
| 184 | 22-20 | ⚠️ | 78 ms | 43.6 | 37.85 ms | CPU-bound (lógica traducida en el hilo principal) |
| 185 | 22-22 | ⚠️ | 83 ms | 57.1 | 30.78 ms | CPU-bound (lógica traducida en el hilo principal) |
| 186 | 22-23 | ⚠️ | 78 ms | 52.5 | 32.54 ms | CPU-bound (lógica traducida en el hilo principal) |
| 187 | 23-3 | ⚠️ | 78 ms | 55.9 | 75.93 ms | CPU-bound (lógica traducida en el hilo principal) |
| 188 | 23-5 | ✅ | 80 ms | 58.4 | 32.47 ms |  |
| 189 | 23-9 | ⚠️ | 78 ms | 50.1 | 34.74 ms | CPU-bound (lógica traducida en el hilo principal) |
| 190 | 23-11 | ⚠️ | 106 ms | 53.7 | 33.90 ms | CPU-bound (lógica traducida en el hilo principal) |
| 191 | 23-12 | ⚠️ | 81 ms | 57.8 | 29.16 ms | CPU-bound (lógica traducida en el hilo principal) |
| 192 | 23-14 | ⚠️ | 77 ms | 48.7 | 36.11 ms | CPU-bound (lógica traducida en el hilo principal) |
| 193 | 23-18 | ⚠️ | 85 ms | 49.3 | 36.92 ms | CPU-bound (lógica traducida en el hilo principal) |
| 194 | 24-2 | ⚠️ | 80 ms | 57.8 | 28.99 ms | CPU-bound (lógica traducida en el hilo principal) |
| 195 | 24-8 | ⚠️ | 76 ms | 57.3 | 30.09 ms | CPU-bound (lógica traducida en el hilo principal) |
| 196 | 24-9 | ✅ | 78 ms | 58.2 | 30.14 ms |  |
| 197 | 24-12 | ⚠️ | 101 ms | 55.6 | 34.10 ms | CPU-bound (lógica traducida en el hilo principal) |
| 198 | 24-14 | ⚠️ | 81 ms | 57.1 | 31.98 ms | CPU-bound (lógica traducida en el hilo principal) |
| 199 | 24-16 | ✅ | 76 ms | 58.1 | 30.13 ms |  |
| 200 | 24-19 | ⚠️ | 77 ms | 57.9 | 28.61 ms | CPU-bound (lógica traducida en el hilo principal) |
| 201 | 24-22 | ✅ | 76 ms | 58.2 | 29.00 ms |  |
| 202 | 25-0 | ⚠️ | 76 ms | 49.5 | 36.19 ms | CPU-bound (lógica traducida en el hilo principal) |
| 203 | 25-2 | ⚠️ | 81 ms | 57.8 | 31.28 ms | CPU-bound (lógica traducida en el hilo principal) |
| 204 | 25-6 | ✅ | 78 ms | 58.4 | 32.62 ms |  |
| 205 | 25-8 | ⚠️ | 80 ms | 57.8 | 30.69 ms | CPU-bound (lógica traducida en el hilo principal) |
| 206 | 25-9 | ⚠️ | 77 ms | 46.8 | 37.34 ms | CPU-bound (lógica traducida en el hilo principal) |
| 207 | 25-16 | ⚠️ | 84 ms | 57.3 | 52.07 ms | CPU-bound (lógica traducida en el hilo principal) |
| 208 | 26-2 | ✅ | 78 ms | 58.0 | 30.29 ms |  |
| 209 | 26-3 | ✅ | 76 ms | 58.3 | 30.74 ms |  |
| 210 | 26-4 | ⚠️ | 79 ms | 57.4 | 27.99 ms | CPU-bound (lógica traducida en el hilo principal) |
| 211 | 26-5 | ✅ | 75 ms | 58.1 | 32.47 ms |  |
| 212 | 26-7 | ⚠️ | 80 ms | 57.6 | 29.02 ms | CPU-bound (lógica traducida en el hilo principal) |
| 213 | 26-8 | ✅ | 99 ms | 58.2 | 30.04 ms |  |
| 214 | 26-11 | ⚠️ | 78 ms | 36.2 | 69.39 ms | CPU-bound (lógica traducida en el hilo principal) |
| 215 | 26-13 | ⚠️ | 109 ms | 52.2 | 35.13 ms | CPU-bound (lógica traducida en el hilo principal) |
| 216 | 26-14 | ⚠️ | 105 ms | 57.4 | 31.64 ms | CPU-bound (lógica traducida en el hilo principal) |
| 217 | 26-15 | ⚠️ | 78 ms | 40.2 | 48.06 ms | CPU-bound (lógica traducida en el hilo principal) |
| 218 | 26-17 | ✅ | 80 ms | 58.1 | 32.27 ms |  |
| 219 | 26-19 | ⚠️ | 79 ms | 44.9 | 39.96 ms | CPU-bound (lógica traducida en el hilo principal) |
| 220 | 27-7 | ⚠️ | 85 ms | 57.8 | 29.84 ms | CPU-bound (lógica traducida en el hilo principal) |
| 221 | 27-8 | ✅ | 77 ms | 58.0 | 31.73 ms |  |
| 222 | 27-10 | ✅ | 102 ms | 58.2 | 30.09 ms |  |
| 223 | 28-1 | ⚠️ | 66 ms | 57.9 | 28.43 ms | CPU-bound (lógica traducida en el hilo principal) |
| 224 | 28-3 | ⚠️ | 79 ms | 57.2 | 32.25 ms | CPU-bound (lógica traducida en el hilo principal) |
| 225 | 28-4 | ✅ | 79 ms | 58.1 | 30.32 ms |  |
| 226 | 28-11 | ⚠️ | 98 ms | 49.3 | 39.01 ms | CPU-bound (lógica traducida en el hilo principal) |
| 227 | 28-13 | ⚠️ | 101 ms | 57.2 | 29.98 ms | CPU-bound (lógica traducida en el hilo principal) |
| 228 | 28-14 | ✅ | 99 ms | 58.3 | 29.73 ms |  |
| 229 | 28-22 | ⚠️ | 77 ms | 48.0 | 34.64 ms | CPU-bound (lógica traducida en el hilo principal) |
| 230 | 28-23 | ✅ | 78 ms | 58.2 | 31.80 ms |  |
| 231 | 28-24 | ✅ | 77 ms | 58.1 | 29.71 ms |  |
| 232 | 29-3 | ✅ | 77 ms | 58.1 | 30.02 ms |  |
| 233 | 29-7 | ⚠️ | 76 ms | 53.5 | 34.74 ms | CPU-bound (lógica traducida en el hilo principal) |
| 234 | 29-8 | ⚠️ | 80 ms | 57.4 | 36.48 ms | CPU-bound (lógica traducida en el hilo principal) |
| 235 | 29-9 | ⚠️ | 100 ms | 57.8 | 26.91 ms | CPU-bound (lógica traducida en el hilo principal) |
| 236 | 29-10 | ⚠️ | 97 ms | 57.1 | 31.55 ms | CPU-bound (lógica traducida en el hilo principal) |
| 237 | 29-12 | ✅ | 103 ms | 58.2 | 31.39 ms |  |
| 238 | 29-15 | ✅ | 101 ms | 58.1 | 28.79 ms |  |
| 239 | 29-16 | ⚠️ | 98 ms | 57.5 | 27.77 ms | CPU-bound (lógica traducida en el hilo principal) |
| 240 | 29-19 | ✅ | 75 ms | 58.4 | 32.93 ms |  |
| 241 | 29-20 | ⚠️ | 79 ms | 43.7 | 35.87 ms | CPU-bound (lógica traducida en el hilo principal) |
| 242 | 29-24 | ⚠️ | 79 ms | 56.8 | 32.23 ms | CPU-bound (lógica traducida en el hilo principal) |
| 243 | 30-8 | ⚠️ | 95 ms | 57.9 | 31.65 ms | CPU-bound (lógica traducida en el hilo principal) |
| 244 | 30-9 | ⚠️ | 100 ms | 57.3 | 32.31 ms | CPU-bound (lógica traducida en el hilo principal) |
| 245 | 30-10 | ✅ | 100 ms | 58.0 | 32.70 ms |  |
| 246 | 30-11 | ✅ | 77 ms | 58.0 | 26.39 ms |  |
| 247 | 30-12 | ⚠️ | 77 ms | 57.3 | 30.91 ms | CPU-bound (lógica traducida en el hilo principal) |
| 248 | 30-13 | ⚠️ | 83 ms | 46.7 | 36.31 ms | CPU-bound (lógica traducida en el hilo principal) |
| 249 | 31-1 | ⚠️ | 83 ms | 56.9 | 33.14 ms | CPU-bound (lógica traducida en el hilo principal) |
| 250 | 31-4 | ⚠️ | 152 ms | 57.4 | 31.61 ms | CPU-bound (lógica traducida en el hilo principal) |
| 251 | 31-6 | ✅ | 78 ms | 58.2 | 31.69 ms |  |
| 252 | 31-8 | ✅ | 79 ms | 58.0 | 29.25 ms |  |
| 253 | 31-19 | ⚠️ | 77 ms | 47.1 | 37.01 ms | CPU-bound (lógica traducida en el hilo principal) |
| 254 | 31-21 | ⚠️ | 84 ms | 48.2 | 34.26 ms | CPU-bound (lógica traducida en el hilo principal) |

## Salas `x` (23): sin cargador en el código

El único cargador de salas arma el nombre con dos números (`X-Y.arr`); ningún código del juego forma `xNN-N.arr`. Parecen restos del desarrollo (versiones anteriores de salas `NN-N`). No se recorren.

x21-2, x22-0, x22-6, x23-5, x23-7, x24-0, x24-2, x24-3, x24-4, x25-1, x25-4, x25-7, x26-1, x26-2, x26-3, x26-4, x27-3, x27-4, x27-5, x27-6, x28-3, x28-4, x28-5
