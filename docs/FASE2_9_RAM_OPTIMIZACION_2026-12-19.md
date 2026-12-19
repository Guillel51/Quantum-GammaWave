# FASE 2/9 — Liberación de RAM y optimización de memoria (2026-12-19)

Clase de evidencia: **AC791N build** del ELF enlazado por `target.yml` en CI, run **50469104028**, commit
`a9ff1940`; más **HOST x86-64** para las pruebas ejecutadas en Windows con `llvm-mingw`. No hay FM-1 física
en esta fase: no se flasheó ni se midió la unidad.

## Resultado medido en el ELF AC791N

Baseline: v3.4.59, ELF de `45b72e91` (run 50460242389). Después: ELF de `a9ff1940` (run 50469104028).

| recurso | antes | después | delta |
|---|---:|---:|---:|
| `.text` (código + constantes) | 577 880 B | **577 704 B** | **−176 B** |
| `.data` | 876 B | 876 B | — |
| `.bss` | 88 480 B | **87 776 B** | **−704 B** |
| POOL usado | 310 604 B | 310 604 B | — |
| `.lowbuf` | 26 840 B | 26 840 B | — |
| RAMTEXT (`.ram_text` + `.ramdata`) | 3 940 B | 3 940 B | — |
| NOINIT | 15 696 B | 15 696 B | — |
| `.c1_stacks` | 7 188 B | 7 188 B | — |
| imagen (`felucca.bin`) | 580 580 B | **580 404 B** | **−176 B** |

| ventana | antes libre | después libre | piso | reserva |
|---|---:|---:|---:|---:|
| XIP (slot 584 306) | 3 726 B | **3 902 B** | 2 304 B | ideal 4 096 B |
| RAM (98 304) | 8 928 B | **9 632 B** | 4 096 B | — |
| POOL (327 680) | 9 888 B | 9 888 B | — | 8 192 B spare |
| LOWBUF (32 768) | 5 928 B | 5 928 B | 1 024 B | — |
| NOINIT (15 696) | 0 B | 0 B | — | — |
| RAMTEXT (5 988) | 2 048 B | 2 048 B | — | — |

Huecos de padding (`tools/ram_holes.py`): **269 B**, por debajo de la baseline 315 B. Ningún techo, piso,
reserva o cap se movió. No hubo traslado de buffers entre POOL, LOWBUF ni RAM: los 704 B salen de `.bss`.

## Mapa de consumidores auditados (ELF actual)

| objeto / grupo | región | bytes | vida y decisión |
|---|---|---:|---|
| `dly_buf`, `rv_buf`, `sl_buf`, `rpre_buf`, `cho_buf`, `comb_buf` | POOL | 131 072 + 32 768 + 32 768 + 4 096 + 4 096 + 5 120 | FX activos a la vez; no se tocan. |
| `cv_buf` | POOL | 59 520 | canvas completo 240×124 RGB565; sin buffer persistente extra. |
| `proj_slot[4]` | NOINIT | 15 360 | las cuatro secciones se cargan durante la reproducción; no se puede leer flash en el ISR. |
| `trk[5]` | `.bss` | 10 040 | estado vivo de las cinco pistas (2008 B cada una). |
| `qg_scratch` (`proj_scratch`) | LOWBUF | 7 820 | proyecto decodificado del lazo principal; alias probado con `proj_wire_u`, `proj_slot`, `up_bank`, `song_idx`. |
| `sec_stage` | LOWBUF | 7 946 | doble buffer de la sección siguiente; convive con `qg_scratch` durante `song_stage`. |
| `undo_st`, `mut_anchor`, `song_keep`, `proj_wire_u` | POOL | 3 840 cada uno | co-viven: `undo_do` usa `proj_wire` mientras `undo_st` existe; MUTATE conserva su ancla; `song_keep` guarda la música al entrar en SONG. No se unieron sin prueba de vidas disjuntas. |
| `upf` | `.bss` | 3 728 | parches FM6 de 32 presets de usuario; quitarlo obligaría a leer flash durante la reproducción. |
| `up_bank[4]` | POOL | 6 160 | bancos de presets de usuario en RAM para el navegador; mismo motivo. |
| `main_scratch` | POOL | 1 368 | parseo de T6 legacy, copia de SEQ TOOLS y backup de sección GEN; ya es el mínimo de `proj_trk_t`. |
| `ed_bk_settings` | POOL | 612 | snapshot de ajustes que vive entre frames de backup; no se puede reutilizar como chunk. |
| `ed_bk_buf` | `.bss` | **0 (era 256)** | ver corte 3: el chunk se consume dentro de `ed_bk_write`. |
| `cv_rowv` | `.bss` | **30 (era 240)** | ver corte 1. |
| `cv_rowh` | POOL | 960 | hashes por fila del compositor; se conserva para no perder actualización parcial. |
| `lcd_fillbuf` | `.bss` | **256 (era 480)** | ver corte 2. |
| `scope_buf`, `scope_r` | `.bss` | 512 + 512 | anillo del osciloscopio y medidor estéreo, escrito por el ISR; no se toca. |
| `abuf` | `.bss` | 2 048 | buffers DMA de audio; no se toca. |
| `rc` | `.bss` | 1 688 | caché de tramos de texto; reducirlo cambia CPU de UI, no se toca. |
| `hc_tab` | `.bss` | 1 032 | LUTs Huffman de las dos caras; se conserva. |
| `fm6_note` / `eng_arena` | `.bss` | 5 × 1 216 | arena por pista ya compartida por FM6/DRUM; sin duplicación nueva. |
| `drw_v`, `ad_v`, `noise` | `.bss` | arena de ranuras | ya unión por motor desde fases anteriores; sin cambio. |

## Cortes aplicados

1. **`gfx.c` — `cv_rowv` de 240 B a 30 B (−210 B).** La tabla sólo decía «esta fila está acreditada». Ahora
   es un bitset de 240 bits con `cv_rowv_get()` / `cv_rowv_set()`; los lectores siguen comprobando el bit
   antes de confiar en `cv_rowh`. La escribe y lee sólo el compositor del lazo principal, nunca un ISR. El
   helper `cv_rowv_set` ocupa 36 B de XIP y `cv_blit` baja 24 B.

2. **`lcd.c` — `lcd_fillbuf` de 480 B a 256 B (−224 B).** El buffer de relleno pasa de 240 a 128 píxeles
   (16 bits). Un relleno de fila completa se manda en dos DMA en vez de uno, y el borrado de las 240×320
   filas en bloques de 128; el rectángulo, el color y el orden de píxeles no cambian. No se añade estado
   persistente: es el mismo buffer, más corto. `tests/lcd_st7789_test.c` usa `LCD_FILLBUF_N` y sigue
   pasando.

3. **`editor_backup.c` — el chunk de un PUT reutiliza `main_scratch` (−256 B).** `ed_unpack7()` escribe el
   chunk, `ed_bk_write()` lo copia a `ED_BK_RAW` (`proj_wire_u`) y lo descarta en la misma llamada; no queda
   nada que leer entre frames. `main_scratch` no está vivo dentro de `ed_bk_write()` (ningún GEN, SEQ TOOL
   ni parseo legacy corre en medio), y un test que enlaza `editor.c` sin `ui.c` conserva su buffer privado
   de 256 B. La prueba `backup_test` cubre PUT, CRC, objetos viejos y restauración.

La diferencia de `.bss` medida es **−704 B**: 210 + 224 + 256 = 690 B de objetos, más el redondeo y el
alineado que el linker deja al mover el final de la sección. El `.text` también baja **176 B** por el
cambio de `fm1_main` y de los helpers del compositor; el XIP libre sube a 3 902 B.

## Intentos medidos y descartados

- **`step_t` de 17 a 16 B con bitfields `n:3`/`time:2`.** En HOST el tipo baja a 16 B, pero el ELF AC791N
  del run 50465600603 desbordó XIP en **1 622 B**: mover el tamaño de una estructura que después usan
  `trk`, `sec_stage` y `qg_scratch` desplaza los globales siguientes y la toolchain vuelve a generar
  direccionamiento. Revertido sin dejar cambios.
- **Quitar `proj_drop_fm6[128]` del parseo de T6.** Era un buffer sólo de escritura y se podía saltar,
  pero el ELF del run 50468494115 desbordó XIP en **166 B** al mover los globales posteriores. Revertido
  en `a9ff1940`; la lección queda escrita: un ahorro de `.bss` no es gratis si mueve el layout.
- **Unir las cuatro imágenes de proyecto** (`undo_st`, `mut_anchor`, `song_keep`, `proj_wire_u`): sus
  vidas se cruzan en UNDO, MUTATE y SONG; no hay prueba de exclusión y no se hizo.
- **Tocar `rc`, `cv_rowh`, `hc_tab`, `scope_r`, `upf`/`up_bank` o los buffers de audio/FX:** cada uno
  cambia CPU de UI, obliga a leer flash durante la reproducción o degrada el audio. No se tocan en esta
  fase.

## Memoria preparada para la UI

- La actualización parcial queda intacta: `cv_rowh` conserva los hashes por fila y `cv_rowv` sólo cambia
  de byte a bit; una fila que no cambió sigue sin enviarse.
- Los rellenos de la UI disponen de un buffer fijo de 128 píxeles; gradientes, bandas y transiciones se
  siguen componiendo con `cv_rect`, `cv_rrect`, `ux_ground_rows`, `gw_dither` y las primitivas de
  `deco.c`, sin añadir un buffer por página ni por animación.
- No se reservó memoria persistente nueva para animaciones, iconos, gradientes ni visualizaciones: la
  fase devuelve RAM y deja las estructuras existentes como base.

## Pilas, heap y límites

- Core 0: pila de usuario `0x01C76900..0x01C7A000` = **14 080 B**; pila de excepción
  `0x01C7A100..0x01C7C000` = **7 936 B**; guardas en `0x01C76800` y `0x01C7A000`.
- Core 1: `.c1_stacks` = **7 168 B** (6 KiB de render + 1 KiB de excepción).
- Heap: **no hay `malloc`/`sbrk` en el firmware**; no se reserva ni se mide un heap.
- Límites vigentes: XIP libre **3 902 B** (piso 2 304, 194 B bajo el ideal 4 096, aceptado en el snapshot),
  RAM libre **9 632 B** (piso 4 096), POOL spare **9 888 B** (piso 8 192), LOWBUF libre **5 928 B**
  (piso 1 024), reach sin cambio.

## Pruebas y cierre

- **AC791N:** `target.yml` run 50469104028, job AC791N **success** (build, presupuestos, manifiesto,
  reproducibilidad y `FELUCCA_FLASH=0`); WASM se informa en el cierre de la publicación.
- **HOST:** `ui_render --sectionaudit` OK; `backup_test` OK y con ASan/UBSan estricto; `project_test` OK;
  `lcd_st7789_test` OK y con ASan/UBSan estricto. La suite host completa, el emulador y el gate de píxeles
  los ejecuta el CI de `tools/ship.py` para v3.4.60.
- `tests/xip_snapshot.json` actualizado con el ELF de `a9ff1940`; `ram_holes` 269 B ≤ baseline 315 B.
- Sin FM-1 física: no se flasheó ni se declaró una medición en la unidad.

## Pendientes

- La suite completa y el emulador quedan a cargo del CI de publicación de v3.4.60.
- Cualquier próxima compactación de estructuras debe medir primero el XIP: en este linker, cambiar el
  tamaño de un objeto de `.bss` puede mover todos los globales siguientes y costar kilobytes de código.
