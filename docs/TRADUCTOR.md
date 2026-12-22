# Traductor x86-64 → C (`tools/x64c.py`)

Convierte el código de `Environmental Station Alpha.exe` (PE x86-64 de MSVC, Chowdren) en C que se compila para la Vita.
Lo que genera deriva del juego: **solo en `~/esa` (WSL)**, nunca en el repositorio ni en un VPK público.

## Cadena (WSL, en `~/esa`)
1. `objdump -d -M intel --no-show-raw-insn esa.exe > dis.txt` (1 s, 1,48 M líneas).
2. `tools/x64funcs.py esa.exe dis.txt,dis_fix.txt funcs.tsv`: funciones = raíces de `.pdata` (con sus fragmentos encadenados), destinos de `call`, punteros a código de `.reloc`, `lea` a código y destinos de `jmp` fuera de `.pdata`. Los tramos que el barrido lineal desensambla mal se vuelven a desensamblar desde su entrada (`dis_fix.txt`).
3. `tools/sdlmap.py`: nombre de cada función de SDL a partir de `initialize_jumptable` y la lista dynapi de Windows (844 = SDL 2.30.9 para Windows; el juego lleva 2.31.0).
4. `tools/x64c.py esa.exe dis.txt,dis_fix.txt funcs.tsv out - repl.tsv`: `repl.tsv` = funciones sustituidas por nativas (`SDLN_*`) y ganchos de depuración (`hook:`).
5. `tools/build_vita.sh` (ARM, VPK), `tools/build_pc.sh` (arnés 32 bits), `tools/build_pc64.sh` (modo híbrido).

## Modelo
| Pieza | Decisión | Por qué |
|---|---|---|
| Punteros | Puntero del juego = dirección de la Vita (32 bits) extendida a 64 | Sin suma de base en cada acceso |
| Direcciones | Se calculan en 32 bits (`(uint32_t)(base+índice*escala+desp)`) | Truncar la suma = sumar truncado; mucho más barato en ARM |
| Imagen | `g_image[]` en `.bss`; secciones del `.exe` del usuario copiadas y reubicadas (DIR64) al arrancar | El VPK no lleva datos del juego |
| `rsp` | `uint32_t` | Siempre es un puntero |
| ABI Win64 | `rcx, rdx, r8, r9, rsp` como parámetros; vuelve `rax`. `rbx, rbp, rsi, rdi, r12-r15, xmm6-15` locales | El llamado los conserva |
| Volátiles | `xmm0-5` y `rax/r10/r11` de entrada en un estado **por hilo** (`cpu_t`): en la Vita, puntero en **r9** (`-ffixed-r9`); en el PC, `__thread` | Compartidos entre hilos corrompían floats (audio en otro hilo). El TLS de la Vita es emulado (llamada por acceso): demasiado lento |
| Flags | Locales; solo los que algún camino lee (análisis de vida por flag) | gcc borra el resto |
| Llamadas indirectas | `x64_dispatch()`: búsqueda binaria en la tabla de funciones; IAT y nativas con direcciones falsas | vtables y punteros sin reescribir |
| `switch` | `jmp reg` tras `mov reg,[base+idx*4+TABLA]`: `switch` en C sobre los destinos de la tabla (cota del `cmp`, o leer mientras caigan en la función) | — |
| `gs:` | TEB falso por hilo (TLS de la CRT, límite de pila de `__chkstk`, PEB) | — |
| AVX/FMA | Trampa; `cpuid` dice que no hay AVX/FMA ni SSE3+ | La CRT y SDL eligen las rutas SSE2 |
| Excepciones C++ | No soportadas (`RaiseException` termina) | No se lanzan en el arranque ni en la intro ⚠️ |

## Optimización entre funciones (`tools/x64opt.py`, H9, 22-12-2026)
Análisis de todo el programa a la vez, antes de generar el C. `X64_GENERICO=1` lo desactiva (firmas de antes).
| Qué | Cómo |
|---|---|
| Firma propia por función | `G_<rva>(…)` recibe solo los argumentos que la función lee, y en 32 bits si no usa la mitad alta. Antes, siempre 9 palabras; ahora 0–4 en ~13 000 de 16 900 funciones. `F_<rva>` queda como envoltorio genérico para llamadas indirectas, ganchos y capa nativa |
| Vida por trozos | Cada registro general se sigue en 3 trozos (bits 0–7, 8–31, 32–63) y `xmm0-5` en otros 3 |
| Guardados de entrada | Los `push`/`mov [rsp+..]` de registros conservados que aún tienen el valor de entrada no se escriben (39 647) |
| `xmm0-5` en locales | `V0..V5`; se copian al estado por hilo solo donde otra función los lee |
| Copias de 16 bytes | Miembro vectorial `vec_t` y `LV`/`SV`: NEON en la Vita |
| Comparaciones de coma flotante | `comisd`/`ucomisd` calculan solo los flags que se leen |
| Velocidad | Traducir tarda ~1 min (antes 7,5), en hasta 6 procesos |

Dos trampas encontradas:
- **`__guard_dispatch_icall`** (`jmp rax`) recibe el destino en `rax`, fuera del ABI. A veces se llama tras cargar su puntero en un registro: no basta con mirar los `call [rip+..]`. Lo resuelven `guardas()` y `pasa_rax()`.
- **`movaps xmm6, xmm0`**: los `xmm6-15` no se siguen en este análisis, así que todo lo que se copia a ellos cuenta como leído. Si no, se pierde el valor devuelto.

## Verificación
- **Comparación de dos traducciones en el PC** (`tools/comparar_pc.sh DIR_A DIR_B`): el arnés de 32 bits con reloj simulado (`ESA_DET=1`) es repetible, y la huella de todo lo que se dibuja (`ESA_HASH=N`) debe coincidir en cada muestra. Recorre las 254 salas en ~1 min; con `JUEGO=1` pulsa además el mando al azar. Encontró las dos trampas de arriba, que el banco de instrucciones no puede ver.
- **Banco de instrucciones** (`tools/fuzz_x64.py`): cada forma de instrucción del juego (918 formas, hasta 25 ejemplos) se ejecuta en la CPU x86-64 real y en su traducción, con estados aleatorios y casos límite; se comparan registros, flags definidos, xmm y memoria. Resultado 17-12: **10 826 pruebas, 0 diferencias**.
- **Modo híbrido** (`build_pc64.sh`, `ESA_NATIVE=all|rva,...`): el mismo proceso de 64 bits ejecuta cada función con el código original o con la traducción, sobre la misma memoria. Sirve de oráculo y para acotar fallos (así se encontró la carrera del estado volátil).
- Resultado: el código traducido hace **las mismas llamadas de dibujo por frame** que el original durante los 30 primeros segundos.
