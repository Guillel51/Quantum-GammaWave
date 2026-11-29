# FASE 4/10 — SRAM, LOWBUF, NOINIT y las tablas que se pagaban en RAM (2026-11-29)

Clases de medición: **build AC791N** (`./build.sh` limpio, `build/felucca.elf` + `build/felucca.map`, leído por
`tools/mem_map.py` y `tools/mem_budget.py`), **host x86-64** (`NO_PACKAGE=1 tests/run_tests.sh`, los binarios de
`tests/`), y el **volcado del propio firmware** (`tests/descdump.c` → `desc.json`). **WASM** no se ejecutó (§7).

## 1. El mapa medido, antes de tocar nada

| ventana | usada | tamaño | libre | suelo | margen sobre el suelo |
|---|---|---|---|---|---|
| `.data+.bss` | 90 648 B | 98 304 B | **7 656 B** | 4 096 | 3 560 B |
| POOL | 303 836 B | 327 680 B | 16 676 B (más 7 168 B de pila del core 1 dentro) | 8 192 | 8 484 B |
| LOWBUF | 28 408 B | 32 768 B | **4 360 B** | 1 024 | 3 336 B |
| NOINIT | 15 620 B | 15 696 B | **76 B** | 64 | **12 B** |
| RAMTEXT | 12 916 B | 17 408 B | 4 492 B | — | — |
| pila de usuario | — | 14 080 B | — | — | (la más profunda medida: 4 799 B) |
| pila de excepción | — | 7 936 B | — | — | — |
| pila del core 1 | — | 7 168 B | — | — | (dentro de POOL) |

**Las dos cifras del enunciado se confirman**: NOINIT con 76 B libres y LOWBUF con 4 360 B. La región más cerca de
su suelo no es LOWBUF sino **NOINIT: 12 B por encima de su suelo**.

## 2. Qué hay dentro (medido, objeto por objeto)

**NOINIT (15 620 B)**: `proj_slot` **15 360 B** (las cuatro ranuras, 3 840 B cada una) + `felucca_dbg` 76 +
`fm1_crash` 64 + `cv_win` 48 + `panel` 32 + `settings` 16 + `bootguard` 12 + `fm1_mc_bar` 8 + 4 de alineación.

**LOWBUF (28 408 B)**: `proj_scratch` 9 644 · `sec_stage` 9 446 · `st_buf` 3 840 · `midi_sel_on` 1 024 ·
`ota_stage.hdr` 944 · `fm6_patch` 936 · `ed_out` 600 · `scope_snap` 512 · 11 objetos menores.

**`.data+.bss` (90 648 B)**: `trk` 10 608 (6 pistas) · `eng_arena` 7 296 · `WT_GEN` 6 192 · `fm6_exp2_tab` 4 100 ·
`PRESET_NAMES_BUF` **3 142** · `ANALOG_PRESETS` 2 482 · `SINE` 2 050 · `WT_COEF` 2 048 · `ua_ring` 2 048 · …
`.data` son 1 619 B, todos mutables.

## 3. §3 del enunciado: ¿puede `proj_slot` ir de NOINIT a POOL? — **No, por dos razones independientes**

1. **El POOL se pone a cero en cada arranque.** `main.c:452` escribe ceros de `_pool_start` a `_pool_end` (y
   `main.c:454` hace lo mismo con LOWBUF). NOINIT es la única ventana que no se toca (`app.ld:87`), y ésa es
   exactamente la garantía que `proj_slot` usa: las cuatro ranuras sobreviven a un reset. En POOL se perderían en
   cada arranque, y `project_used()` leería ceros: el editor vería los cuatro proyectos vacíos.
2. **Aunque el ciclo de vida lo permitiera, rompe el suelo.** 327 680 − 303 836 − 15 360 = **8 484 B de libre
   total, de los que 7 168 son la pila del core 1: **1 316 B utilizables**, contra los 8 192 B que exige AGENTS §8.

Es un **traslado**, no una recuperación, y además rompe una garantía de persistencia. Rechazado con las dos
cuentas.

Tampoco se puede crecer NOINIT hacia arriba: `app.ld` documenta que **0x01C7FD50.. es del SDK** (`boot_info`,
mailbox de boot, tabla de vectores), y el ASSERT de NOINIT ocupa justo hasta 0x01C7FD50. Los 76 B son todo el
margen que existe y proj_slot es irreducible sin cambiar el formato guardado.

## 4. Los buffers de LOWBUF: por qué no se pueden compartir

Los cuatro grandes tienen vidas que **se solapan**, que es justo lo que impide una `union`:

- `proj_scratch` (9 644) y `st_buf` (3 840): al guardar, `project_capture()` escribe en el scratch y `proj_pack()`
  lee el scratch y escribe el registro; al cargar, el registro llega a `st_buf` y `proj_import()` lo decodifica en el
  scratch. Los dos están vivos a la vez en las dos direcciones.
- `proj_scratch` y `sec_stage` (9 446): el enunciado exige **guardar mientras se reproduce**; `sec_stage` es la
  sección viva de la canción (la intercambia el camino de audio) y el guardado usa el scratch. Solapan.
- `midi_sel_on` (1 024): ya está al mínimo — 4 bits por nota = 16 canales × 128 notas × 4 bits, con el track en 3
  bits y el flag de pedal en el cuarto.
- `scope_snap` (512): su razón de ser es no dejar que el ISR rasgue lo que se está dibujando; quitarlo cambia lo
  que se ve.
- `ota_stage.hdr` (944) + `b`/`mine` (512+512): sólo se tocan durante una actualización, pero una actualización se
  puede lanzar con una canción sonando; unirlos con las secciones sería una apuesta, no una prueba.

Y el resto de LOWBUF ya está compartido donde se pudo: `ED_BK_RAW` **reutiliza** `proj_wire_u.raw` ("reuse the
existing serialized main-loop scratch") y el backup lee cuerpos por `st_buf`. Otro pase por ahí ya se hizo.

## 5. Lo que sí se recuperó: 4 556 B de SRAM, comprados con 972 B de XIP

`PRESET_NAMES` (3 142 B) y `FM6_ROMBANK` (1 408 B) estaban **LZ4-comprimidos en XIP y reconstruidos en `.bss` en el
arranque** (FASE 5c): 1 149 B menos de flash a cambio de 4 550 B de RAM. Esa decisión se tomó cuando **XIP estaba
1 644 B por debajo de su suelo**. Las fases 1, 2 y 3 devolvieron 2 450 B de XIP y no tocaron la RAM, así que el
intercambio se dio la vuelta: hoy XIP tiene 9 048 B libres (7 000 sobre su suelo) y la SRAM sigue siendo la ventana
dura de 96 KiB.

Esta fase **deshace ese empaquetado**: las dos tablas vuelven a ser literales en XIP (`.rodata`), el decodificador
LZ4 y sus dos buffers de `.bss` desaparecen, `lz4_tables_init()` ya no se llama en el arranque y el paso
`gen_lz4_tables.py` sale de `build.py`. Ninguna de las dos tablas la lee el camino de audio: `PR_NAME()` se usa en el
navegador de presets, el pie y el generador, y `fvb_rom_read()` copia un banco en el bucle principal.

| | antes | después | Δ |
|---|---|---|---|
| `PRESET_NAMES_BUF` + `FM6_ROMBANK_B` en `.bss` | 4 550 B | **0 B** | **−4 550** |
| **`.data+.bss`** | 90 648 / 98 304 (**7 656** libres) | **86 092 / 98 304 (12 212 libres)** | **−4 556 / +4 556** |
| constantes XIP | 116 692 B | 117 840 B | +1 148 |
| código XIP | 453 092 B | **452 916 B** | −176 (el decodificador) |
| **XIP total** | 569 784 B | **570 756 B** | +972 |
| **imagen / libre** | 574 564 / 9 048 B | **575 536 / 8 076 B** | +972 / −972 |
| POOL · LOWBUF · NOINIT · RAMTEXT | — | **sin cambio** | 0 |

Se llama **recuperación neta de SRAM** (4 556 B menos de RAM usada, 4 556 B más de margen en `.data+.bss`, que pasa
de 92.2 % a 87.6 %), y **no es gratis**: cuesta 972 B de XIP, que sigue con 8 076 B libres (5 972 sobre su suelo de
2 048). El intercambio se juzga por lo escaso de cada ventana: SRAM 96 KiB fija contra 1 MiB de flash.

## 6. Pruebas

La garantía que había que no romper: **los nombres de preset y los bancos FM6 de fábrica son los mismos bytes**.

| comprobación | resultado |
|---|---|
| `desc.json` (el volcado del firmware: 127 TP, 75 GP, motores, presets, patrones) antes vs después | **0 entradas distintas** — el texto de los 291 nombres de preset sale idéntico |
| `fm6bank_test` (B1..B32, **GW-1 KEYS**, escritura/lectura, CRC, corte de luz) | **all ok** — el banco de fábrica leído desde XIP es el mismo |
| `project_test` (formatos FUN1..FUN6, grid, song chain, DIGITAL→FM6) | **passed** |
| `backup_test` (backup/restore del editor) | **passed** |
| `settings_test` (PER1/2/3, calibración, HOLD, LEDS) | **passed** |
| `editor_test` (protocolo SysEx del editor) | **passed** |
| `preset_audit_test` (estructura y señal de la biblioteca) | **passed** |
| `preset_swap_test` (cada preset desde un estado sucio) | **ok (0 failed)** |
| `tests/regress` (316 renders dorados, salud, voces, routing) | **316, 0 cambiados, 0 crashes**; único rojo: el baseline de CPU de este host |
| `tests/ui_pixels.py` (3 353 frames) | **idénticos** |
| `tools/mem_budget.py` · `tools/resource_map.py --check` | ok: cada ventana conserva su suelo |
| `./build.sh` en limpio, dos veces | mismas cifras, reproducible |
| avisos del compilador | el mismo conjunto que antes (12) |

La suite completa (`NO_PACKAGE=1 tests/run_tests.sh`) recorre todas las anteriores antes de `regress`; §6.1 explica
hasta dónde llega en este entorno.

### 6.1 Lo que este entorno no puede terminar

- La suite se corta dentro del grupo `regress` a los ~13 min (el proceso muere dos veces en el mismo punto), así que
  ese grupo y los posteriores se ejecutan como binarios sueltos — es lo que hay en la tabla.
- **WASM, emulador, Web Studio empaquetado, instalador, sitio y Firmware Hub**: no hay `emcc` en este entorno y
  `build/emu/` no existe; `tools/make_release.py --check` sí pasa (el árbol publicado v2.27.0 sigue coherente), pero
  no hay artefacto WASM que regenerar y por eso **no se publica nada**.

## 7. Entrega sincronizada

| artefacto | estado |
|---|---|
| firmware AC791N | **hecho** (575 536 B, `.data+.bss` 86 092 B) |
| paquete `.fwsc` | **hecho** (mismo contenedor de tamaño fijo, identidad `FM-1_965`) |
| manifiesto y checksums | **hecho** (`tests/manifest_test.py`) |
| Web Studio (maqueta del editor) | **verificado** por `descdump` + `editor_test` (sin cambio de protocolo) |
| WASM / emulador / instalador / sitio / Firmware Hub | **bloqueado**: falta `emcc`; se reporta, no se marca como hecho |
| publicación | **no ejecutada**: sin artefacto WASM y sin cambio de versión |

## 8. Lo que queda medido para otra fase

1. **`.data+.bss` ya no tiene una tabla grande que mover**: los 86 092 B restantes son estado vivo (`trk` 10 608,
   `eng_arena` 7 296), tablas que están en RAM **por velocidad declarada** (`SINE`, `WT_COEF`, `WT_GEN`,
   `fm6_exp2_tab` — el FM6_PATH está justo en su presupuesto, 404/404: moverlas a XIP lo rompería) y destinos de
   decodificación (`ANALOG_PRESETS`).
2. **NOINIT: 76 B y no hay más.** La ventana no puede crecer (SDK arriba) y `proj_slot` es el formato guardado.
   Cualquier fase que necesite un byte no-init tiene que sacar otro antes.
3. **Relleno interno de structs**: `gcc -Wpadded` marca relleno en `track_t` (×6) y `voice_t` (×12). No se tocó:
   reordenar miembros de estructuras de estado vivo sin una prueba de que nadie las copia en bloque es un riesgo
   mayor que los ~200 B que daría.
