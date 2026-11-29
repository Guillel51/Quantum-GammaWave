# Informe final — cinco fases (2026-11-29, v2.28.1)

Versión final: **v2.28.1**, cortada desde `HEAD` de `main`. Cada cifra dice su clase: **build AC791N** (toolchain
pi32v2, el `.map` del enlace real), **host x86-64** (la suite de pruebas y sus contadores) o **estático** (el `.dis`
del build). Nada se midió en una FM-1 física y este informe no lo pretende.

## 1. Cifras del build de cierre (clase: build AC791N)

| Ventana | Medido | Límite | Libre |
|---|---|---|---|
| XIP | **574 760 B** (código 455 816 + constantes 118 944) | 583 612 (ranura) | — |
| Imagen | **579 540 B** | 583 612 | **4 072 B** |
| `.data+.bss` | **90 616 B** | 98 304 | **7 688 B** |
| POOL | 303 836 B | 320 508 | spare **16 672 B** |
| LOWBUF | 28 408 B | 32 768 | 4 360 B |
| Paquete `.fwsc` | **610 946 B**, identidad `FM-1_965` | — | — |
| WASM del emulador | **1 342 056 B** | — | — |

**Coste de DSP** (clase: estático, desensamblado pi32v2): `BLOCK_PATH` 34 326 (techo 34 380), `FM6_PATH` 404
(404), `mod_voice` 18 (18), `mod_begin` 31 (31), `DRUM_PATH` 1 016 (1 153). Ningún umbral se cambió para obtener
estos números: son los mismos límites de `tests/target_budget.txt` que había antes de la FASE 1.

## 2. Lo que cambió en las cinco fases, con su evidencia

| Fase | Cambio | Medición / prueba |
|---|---|---|
| 1 | Gráficas ENV/LFO/MOD/TILT: piso degradado de tres filas y el tramo casi vertical sólo en la capa frontal (fin del peine) | 90 frames revisados a ojo y rebasados; 3 353 frames idénticos después |
| 1 | La división por capa se **revirtió**: truncaba las columnas y rompía la pila | el gate de píxeles la encontró en 42 frames; documentado en el código para no repetirlo |
| 2 | NOISE **RING**: el siseo multiplicado por una senoide afinada (aire con altura, campanas) | `noise_test`: cinco fuentes, espectros distintos (correlación 0,75/0,86/0,58/0,21), sin DC, CRUSH mueve el modulador |
| 3 | **ECRV**: la curva del ataque como destino 34 de la matriz | `env_test`: mitad del pico en 9 bloques (ECRV +) / 12 (recta) / 17 (swell) / 12 (AMT 0) |
| 4 | FX > BUSES: pestillo con histéresis, el bloque ya no parpadea al tocar | `ui_render --fxanim`: 0 cambios dentro de la banda 20..64; 70 enciende, 19 apaga |

**Lo que se intentó y no se entregó**, con el número que lo impidió: unificar el `union` de `proj_scratch`/`proj_slot`
(se solapan: fallo silencioso), mover el arranque a `RAMTEXT` (gasta RAM para ganar flash), hold/delay/curva por etapa
del ENV (el formato FUNB llena los 3 840 B de un objeto de flash), y los mini iconos de FX > DLY (no reproducibles
desde el código: `param_icon` es estable para TIME/FDBK/COLOR/MIX; hace falta saber la pantalla exacta).

## 3. Pruebas

- **Host x86-64**: `tests/run_tests.sh` completo, **ALL HOST TESTS PASSED**, 0 skips: regresiones doradas (316 renders,
  0 cambiados), `noise_test`, `env_test`, `mod_test`, `ui_test`, `persistence_test`, `fuzz_proj` (20 000 iteraciones),
  ASan/UBSan estricto (incluye `ui_test` con todos los motores y pantallas), emulador, instalador y web.
- **AC791N**: build limpio, `mem_budget` y `target_budget` verdes sin tocar umbrales.
- **Coherencia**: `coherence_check` (paquete, manifiesto y sitio de acuerdo), `web/test_site.py` 0 fallos,
  `make_release --check`.
- **Píxeles**: 3 353 frames; los únicos rebasados en cada corte son SPLASH/ABOUT por el texto de versión.

## 4. Lo que sigue necesitando hardware físico

- Latencia real de teclas, respuesta táctil y brillo del panel ST7789 en la unidad.
- Confirmación de los JEDEC `0x856014` / `0xB36014` y de la geometría del NOR en la unidad del dueño.
- El parpadeo de FX > BUSES está corregido en el modelo (estado latcheado) y probado en el render; **verlo en el
  panel** es la comprobación que falta.
- Coste de CPU medido con PMU/contador en el AC791N: en este host no existe `proc_pid_rusage`, así que el coste por
  muestra se mide por desensamblado (estático), no en ciclo real.
