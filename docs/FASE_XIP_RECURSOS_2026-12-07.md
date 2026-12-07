# Fase XIP / recursos — 2026-12-07 (v3.3.32, sin cambio de firmware)

Pregunta de la fase: ¿queda ahorro **neto y medible** de XIP (y de RAM / POOL / LOWBUF) en el ELF AC791N
real, sin tocar audio, sincronización entre cores ni pisos? Respuesta medida: **no queda ahorro mecánico**.
Esta nota deja los números para que la próxima persona no repita el barrido.

## Clase de cada número

- **CI AC791N**: `felucca.elf` del build pi32v2 real (artefacto `ac791n-c5371fa6`, run 47858577406, commit
  `c5371fa6` = v3.3.32). Cuenta de imagen y de ventanas del linker: es el objetivo.
- **Estático**: símbolos y bytes del mismo ELF, leídos con `llvm-nm -S` y `llvm-objdump` en este host. Es una
  propiedad del binario, no del silicio.
- **HOST x86-64**: `tests/audio_stress`, `poly_stress_test`, `stress_live_test`, `tests/ui_render` con
  `clang -O1/-O2`. No es el AC791N ni el FM-1.

## Punto de partida (v3.3.32)

```
XIP      582244 of 584306 B  (2062 free, floor 2048)
RAM       93512 of  98304 B  (4792 free, floor 4096)
POOL     311200 of 327680 B  (9312 spare, floor 8192)
LOWBUF    31596 of  32768 B  (1172 free, floor 1024)
RAM code   3940 of   7188 B  (calls reach 8748 B, floor 8192)
XIP code 469152 B, constants 108300 B
```

## Lo que se buscó, y lo que hay

| Búsqueda | Herramienta | Resultado |
|---|---|---|
| funciones de **cuerpo byte-idéntico** | hash de rango `[addr, size)` con el mapeo vaddr→offset de la sección `.text` | 26 B en total: `drw_slot` (eng_wheel.c) y `ad_slot` (eng_additive.c). Fundirlas cruza dos motores por 26 B: no se hizo. |
| **`.rodata` duplicada** | mismo método sobre los símbolos entre `_ecode` y `_etext` | 8 B: `N_ONOFF` y `N_RT` son la misma cadena. |
| **cuerpos estructurales** (misma secuencia de mnemónicos con operandos normalizados, ≥20 instrucciones) | `llvm-objdump -d` normalizado | **0** pares. No hay copias que un outliner pudiera plegar. |
| **relleno entre funciones** | huecos entre símbolos de `.text` | 76 B en 3 huecos (2, 28, 46 B); 1 491 funciones quedan pegadas. |
| tablas grandes | símbolos de `.rodata` por tamaño | `LZ4_TAB_BLOB` 28 658, `PRESET_BLOB` 7 245, `GENRE` 2 548, `PN_PACK` 2 461, `AF_S_G` 1 708, `TP` 1 524, `RECIPE` 1 276 |

## Banderas probadas en el ELF de CI (cada una, una corrida entera)

| Cambio | Resultado |
|---|---|
| `-mllvm -inline-threshold=0` | **0 B**: imagen 582 244 B, idéntica a la de `=1` |
| `-mllvm -enable-merge-functions` | el clang de pi32v2 **no tiene** la opción (`Unknown command line argument`) |
| `-mllvm -enable-machine-outliner` y `=always` | igual: la opción no existe en este clang |
| `--sort-section=none` | el `ld` 2.26 del toolchain falla el enlace |

Ya estaban medidos y siguen descartados (`docs/BUILD_AC791N.md`): `-fmerge-all-constants` 0 B, `-fshort-enums`
+648 B, `--icf=all` inexistente en GNU ld, `-falign-functions=2` +352 B, `minsize` por función 0 B, `-Oz` ya
es el óptimo.

## RAM / POOL / LOWBUF

- Los buffers grandes están todos en uso y ninguno se puede encoger: `dly_buf` 131 072 (no se toca),
  `cv_buf` 59 520, `rv_buf` 32 768, `sl_buf` 32 768, `proj_slot` 15 360, `trk` 10 040.
- `qg_scratch` y `sec_stage` viven en **LOWBUF** (storage.c, song_chain.c); `undo_st` en **POOL**
  (project.c). Sus tiempos de vida no son disjuntos por construcción: `undo_st` cubre toda la sesión de
  edición, `sec_stage` cruza un commit a flash y `qg_scratch` sirve al dibujo cuadrático. Compartirlos sería
  una apuesta, no una prueba.
- Mover una tabla de XIP a `.bss` (la vía que usó FM6 para `FM6_EXP2`) está **tapada por el piso de RAM**:
  quedan 696 B sobre el piso, así que no entra `GENRE` (2 548) ni `TP` (1 524) ni `RECIPE` (1 276).

## Pruebas de esta fase (árbol sin cambios)

```
ui_pixels        6389 frames identical to the baseline
audio_stress     all checks passed (dc 0, no jump, no nonfinite)
poly_stress      all checks ok (12 / 12 voices, steals counted, peak within budget)
stress_live      all passed (release decays, no gate left down)
```

## Estado

Ningún cambio de firmware, ninguna subida de versión: el firmware sigue en **v3.3.32** y el paquete
publicado es el de `abdc1d2c`. Los pendientes heredados siguen bloqueados por el mismo motivo de siempre:
`ui-msg` (mensaje largo de cabecera, verificado) costaba **352 B** de XIP y con 2 062 B libres contra un piso
de 2 048 no entra sin un ahorro que esta fase no encontró.
