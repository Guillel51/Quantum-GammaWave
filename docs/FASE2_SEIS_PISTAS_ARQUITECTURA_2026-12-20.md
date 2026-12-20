# FASE 2 — arquitectura para seis pistas: lo que hay, lo que falta (2026-12-20)

Clases: `[STATIC]` lectura de fuente en este clon; `[ELF]` ventanas y recuentos del ELF AC791N de CI (run
50607685807, commit `39949707`). **No hay `[UNIT]`**: no se midió la FM-1 física y no se flasheó.

## 1. Las cantidades, tal como están hoy

| Constante | Valor | Dónde | Consecuencia para una sexta pista |
|---|---:|---|---|
| `NPART` | 5 | `core.h` | el bucle de pistas, el reparto de voces y la mezcla iteran 5 |
| `NTRK` | `NPART` (5) | `core.h` | todos los arrays por pista se dimensionan con esto |
| `NVOICE` | 12 | `core.h` | **no se toca**: es un presupuesto compartido, no 6 × voces |
| `XP_N` | `NVOICE` | `core.h` | notas que una pista guarda al cambiar de sonido |
| `trk_live` | 4 por defecto, tope 5 | `voice.c`, `ui.c` | el render, el reparto y el mezclador ya excluyen pistas dormidas |

Los arrays por pista —`trk[NTRK]`, `eng_arena[NTRK]`, `comb_buf[NTRK][COMB_LEN]`, `fm6_patch[NTRK][…]`,
`dx_pcur[NTRK][…]`, `tf_*[NTRK]`, `pfx_keep[NTRK][4]`, `scl_selm[NTRK]`— ya están escritos sobre `NTRK`: no
hay ningún `6` fijo dimensionando memoria. Lo que queda es un lazo de dibujo, corregido en `e0355864`.

## 2. Lo que de verdad bloquea la sexta pista

1. **El registro de proyecto no crece.** `proj_slot` ocupa 15 360 B y el linker script deja `.noinit` en
   15 696 B **exactos** (0 libres). El formato ya se escribió una vez para seis pistas
   (`PROJ_MAGIC 0x46554E43`, «six tracks, the steps packed»), pero el registro se serializa por `NTRK`: subir
   `NTRK` a 6 pide unos 1,5 KiB más de `.noinit` que hoy no existen. Sin recortar `proj_slot` o los
   diagnósticos, no cabe.
2. **La UI dibuja cinco columnas.** `TRACKS_N[2] = {"4 ECO", "5 BAL"}` en `menu_items.c` y el tope de
   `trks_put()` en `ui.c` son el límite visible; HOME, MIX y LAYER recorren `NTRK`.
3. **El reparto entre núcleos es por índice de parte.** `mc_split()` (fx.c) decide qué partes van al núcleo 1
   en cada bloque (`c1m = mc_split(mc_fx_tk + 4 * MC_VW)`); con seis pistas el reparto tiene que volver a
   medirse, no suponerse.
4. **Memoria por pista.** Con `[ELF]`: POOL 317 792 / 327 680 (9 888 libres, piso 8 192) y `.data+.bss`
   88 656 / 98 304. Una pista más necesita su arena de motor (`ENG_ARENA_BYTES`) y su comb en POOL; el margen
   de POOL es el que decide si entra.

## 3. Qué se comprobó esta pasada

- **Ningún array por pista usa un 6 fijo.** Búsqueda sobre `firmware/src`: los tamaños vienen de `NTRK`.
- **El render ya salta pistas inactivas** (`trk_live` en `fx.c` y en `vshare()`), así que una sexta pista
  dormida no cuesta CPU.
- **Las 12 voces siguen siendo compartidas**: `NVOICE` es el presupuesto global y `vshare()` lo reparte por
  partes vivas. Seis pistas con 12 voces siguen siendo dos voces por pista en el peor caso, no seis fijas.
- **Diagnóstico de núcleo 1**: `fm1_mc_job_us()` y `mc_mask_last` (GLO > MONITOR) ya publican el reparto y
  la duración del último trabajo del núcleo 1; es la medida que hay que tomar con seis pistas.

## 4. Lo que NO se hizo, y por qué

No se subió `NTRK`, no se agrandó `proj_slot`, no se cambió el reparto de núcleos y no se activaron las seis
pistas. Cada uno de esos pasos cambia el tamaño de un registro que hoy está exacto, o mueve trabajo entre
núcleos sin una medición de carga real —y esa medición es de la unidad, no de este host—. La fase deja el
mapa y los números; la habilitación pide primero liberar `.noinit` y volver a medir `mc_split`.

## 5. Pendiente heredado que sigue abierto

La release `v3.5.4` no está publicada: su cadena de CI estaba corriendo al cerrar esta sesión y cualquier
push la reinicia. Los commits locales de documentación tienen que empujarse cuando el tag exista.
