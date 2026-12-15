# Recursos para EDIT y UI: medición y decisión (2026-12-15)

Todo número de firmware es del **ELF AC791N** del run `49450238610` (commit `a96b82db`, job
`target build` verde). Herramientas: `tools/xip_audit.py`, `tools/ptr_tables.py`, `tools/dupdata.py`,
`tools/xip_blocks.py`, sobre `felucca.elf` + `felucca.dis` de ese artefacto. Clase: build AC791N.

## 1. Estado medido de las ventanas (`resources-<sha>/resources.json`)

| Ventana | usado | tope | libre | piso / reserva |
|---|---:|---:|---:|---:|
| XIP (app area) | 577 748 | 585 728 | **7 980** | piso 2 304, reserva 3 072, ideal 4 096 |
| REACH (RAMTEXT) | 3 940 | 10 416 | 6 476 (reach 10 968) | reserva 8 192 |
| `.data+.bss` (RAM) | 91 596 | 98 304 | **6 708** | piso 4 096 |
| LOWBUF | 31 128 | 32 768 | 1 640 | piso 1 024 |
| POOL | 311 200 | 320 512 | 9 312 | piso 8 192 |
| NOINIT | 15 696 | 15 696 | 0 | — |

Módulos con tope (código XIP): `graph (the pages)` 116 984 / 117 000 (**16 B**),
`ui (the rest)` 130 516 / 132 800 (**2 284 B**), `usb + midi` 4 180 / 4 204 (**24 B**),
`fx + slicer` 26 422 / 26 500 (**78 B**), `storage + ota` 19 498 / 19 600 (**102 B**),
`voice + mod` 15 230 / 15 400 (**170 B**), `core + unattributed` 59 884 / 60 400 (516),
`graph + sequencer` 66 672 / 67 200 (528), `engines` 27 408 / 28 300 (892), `libc` 330 / 334 (4).

Conclusión: la imagen tiene margen holgado (7 980 B, por encima de la banda ideal de 4 096 B), pero
**un dibujo nuevo de EDIT choca con el tope de 16 B de `graph (the pages)`**, y las funciones de UI
con el de 2 284 B de `ui (the rest)`. Esos dos módulos son los que hay que agrandar.

## 2. Candidatos medidos hoy

| Candidato | Medida | Decisión |
|---|---|---|
| Funciones duplicadas (`xip_audit`) | 0 B (mismo flujo de instrucciones) | nada que fusionar |
| Bloques repetidos (`xip_blocks`, ventana 15 y 8) | 0 B con ventana 15; los de 8 son prólogos y llamadas a `ux_mix`, no código copiable | nada que recuperar |
| Datos duplicados (`dupdata --min 32`) | 256 B de ventanas de 32 B en `.text`, la mayor `N_FM6_PATCH` ↔ `N_BYTE` 64 B (punteros a las mismas cadenas "B1".."B16"; las tablas no son iguales) | no se toca: 64 B y toca `engines` |
| **Tablas de punteros a cadenas (`ptr_tables`)** | **6 384 B de punteros** en 40 tablas ≥ 70 % punteros; con índice de 16 bits darían **≈ 3 192 B** de constantes | **se elige como próxima fase** (ver §3) |
| Constantes grandes | `LZ4_TAB_BLOB` 27 014, `PRESET_BLOB` 7 245 (ya empaquetados), `GENRE` 2 548, `RECIPE` 1 276, `BASS_ARCH` 768, `PATTERNS` 612, `UI_PALETTES` 432 | no se tocan sin medir el decodificador y sin poder probar el DSP |
| LUTs del DSP (`TANH_Q15`, `TIME_MS_X10`, `LFO_INC`, `ENV_LIN`, `CH_INC`, `SINE_D2`, `PITCH_OCT`) | 384–768 B cada una | fuera: cambiar su ancho cambia el audio |
| Flags del compilador/enlazador | ya medidos y descartados en `docs/XIP_EXPERIMENTOS_2026-12-14.md`: `-flto`, `-O2`, `-fmerge-all-constants`, `-fomit-frame-pointer`, `-fno-stack-protector`, `--icf=all`, `--sort-section=alignment`, `-enable-merge-functions`, `-inline-threshold` 0 y 10 | no se repiten |
| `FELUCCA_SIZE=1` (minsize por función) | medido antes: cuesta +1 180 B frente a `-Oz` directo | fuera |

## 3. Lo que se implementó en este turno

Nada de código de tamaño: el único cambio de recurso aplicado es el rebase del snapshot que dejó
verde el gate `XIP audit` (`tests/xip_snapshot.json`, commit `a2ebf048`), pendiente heredado de la
Fase 1/3 (`.lowbuf` 29 144 → 31 128 por `KC_DATA_B`; `target.yml` ya lo autorizaba con LOWBUF=1984).

No se movió ningún tope de módulo ni ningún piso: el margen global existe, pero los topes por módulo
se respetan.

## 4. La próxima fase (medida antes de tocar código)

**Tablas `static const char *const N_X[]` a índice de 16 bits.** `param_desc_t.names` se lee sólo en
11 sitios (`params.c` 5, `editor.c` 1, `icons.c` 1, `ui_graph.c` 2, `ui_homeviews.c` 1,
`ui_layer.c` 1) y se compara por dirección en 4 (`params.c` 400/406/433/434, `icons.c` 360). El plan:

1. Añadir a `core.h` un tipo `namelist_t { const char *pool; const uint16_t *off; }` y una función
   `nlist_get(nl, i)`.
2. Convertir primero las tablas más grandes de `params.c` y de los motores (`N_DTIME` 232 B,
   `N_MDST` 140, `N_FLOAT` 132, `N_FM6_ALG` 132, `N_DCY` 128, `N_BYTE` 128, `N_FLOAT`/`N_MDST`/...):
   cada una pasa a un blob de texto (= concatenación de sus cadenas, que el linker ya fusiona) más un
   `uint16_t off[]`, con un generador que compruebe el viaje de ida y vuelta contra la tabla vieja.
3. Medir en ELF: se esperan ≈ 380 B por las seis primeras; el techo del esquema completo es
   **≈ 3 192 B**. Los punteros que quedan en tablas usadas fuera de `param_desc_t` (`N_DIV` en `fx.c`,
   `N_SLDIV` en `slicer.c`, `TP[P_SCALE].names[i]` en `ui_layer.c`) se convierten con el mismo
   `nlist_get`.
4. Condición de aceptación: `host tests` (nombres de parámetros idénticos en todos los menús),
   `target build` verde y píxeles HOST idénticos a los de `a96b82db` (el cambio es invisible).

## 5. Lo que queda bloqueado o pendiente

- Bytes liberados en este turno: **0 B de XIP/RAM**; gate `XIP audit` arreglado (pendiente heredado).
- Baseline de píxeles: pendiente de adoptar el artefacto `ui-pixels` del `host tests` despachado
  (run `49454859402`, commit `a2ebf048`).
- Release: `tools/ship.py` después del baseline.
