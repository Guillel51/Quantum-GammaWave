# Fase 1 — XIP liberado y ANALOG/LOFI con profundidad (v3.3.33, 2026-12-07)

Commit `24f4ed09` (firmware), release `11451bcb` (paquete + sitio). Clase de cada número al lado.

## XIP: dónde estaba el byte

El barrido de la fase anterior dejó medido que no queda nada que plegar (26 B de funciones idénticas,
8 B de rodata repetida, 0 cuerpos estructurales, 76 B de relleno, ninguna bandera del compilador
disponible). Lo que quedaba era **código alcanzable sólo desde una tabla**: `graph_scale`.

- `SCALE` pasó a `graph_scl_scale` y la página nueva se dibuja con `GR_SCL_SCALE`, pero la entrada
  `{GR_SCALE, 1, graph_scale}` se quedó en `GR_TAB`. El enlazador ve la referencia de la tabla y no puede
  tirarla con `--gc-sections`, y ninguna página pide `GR_SCALE`: era código muerto de facto.
- Medido en el ELF AC791N: `graph_scale` = **0x45A = 1 114 B**.
- Se borró la función y su entrada. Coste del cambio en la cara: **cero píxeles** (la ruta no era alcanzable).

### Presupuesto final (CI AC791N, artefacto `ac791n-24f4ed09`)

| ventana | v3.3.32 | v3.3.33 | delta |
|---|---|---|---|
| imagen XIP | 582 244 | **581 876** | **−368 B** |
| XIP libres (piso 2 048) | 2 062 | **2 430** | +368 |
| XIP código | 469 152 | 468 820 | −332 |
| XIP constantes | 108 300 | 108 264 | −36 |
| RAM `.data+.bss` libres (piso 4 096) | 4 792 | 4 836 | +44 |
| POOL spare (piso 8 192) | 9 312 | 9 312 | 0 |
| LOWBUF libres (piso 1 024) | 1 172 | 1 172 | 0 |
| calls reach (piso 8 192) | 8 748 | 9 080 | +332 |

Los 1 114 B liberados pagaron 746 B de dibujo nuevo y dejaron **368 B netos** de imagen más chica.

Coste de cada dibujo nuevo en el mismo ELF (`llvm-nm -S`):

```
graph_analog      0x21E =  542 B
graph_analog_flt  0x20A =  522 B
graph_sync        0x27A =  634 B
graph_levels      0x234 =  564 B
graph_lofi        0x292 =  658 B
```

## Lo que cambió en pantalla (HOST x86-64, barrido `tests/ui_render`)

- **ANALOG > OSC (1/10)** — `graph_analog`: piso de ocho bandas (`ux_ground_ramp`) con horizonte, borde
  iluminado, canto en sombra de 6 px y osc 2 un paso atrás; granos de NOISE por hash estable. Las cuatro
  perillas mueven algo: WAVE la forma, DETUNE el desfase y la separación, MIX la amplitud, NOISE los granos.
- **ANALOG > FLT (2/10)** — `graph_analog_flt`: el área bajo la curva se rellena (un fill por columna) con la
  cresta iluminada encima, la brecha de RES en la esquina y el techo de DRIVE como rail corto. La regla de INT
  se conserva.
- **ANALOG > SYNC (8/10)** — `graph_sync`: rejilla de fase de ocho tramos, sombra de la traza esclava y cuerpo
  del SUB (el nivel como volumen, no sólo número).
- **LEVELS** — `graph_levels`: las barras paraban en la fila del título; ahora paran 18 px abajo, cada una con
  su valor en el piso y su cara iluminada.
- **LOFI > CHIP (1/8)** — `graph_lofi`: la barra de pulso y la escalera del conversor compartían fila y se
  cruzaban; cada una tiene su banda y su piso.

Barrido: **223 pantallas × 22 paletas, 6 389 frames, 0 hallazgos del lint, 0 desalineaciones** (4 199 797
medidas de alineación). Baseline `tests/ui_pixels.txt` rebasado a v3.3.33 en el mismo commit.

## 20 kHz: medido, no implementado

`CUTOFF_HZ` y `SVF_G` cubren 30 Hz..16 kHz. Subir el techo no es editar una tabla: la ley es logarítmica
sobre todo el rango (`30·(16000/30)^(v/127)`), así que a igual perilla **cambia el corte de todos los
presets**, y a 44,1 kHz el bilineal del SVF queda en `tan(π·20000/44100) = 6,92` (`SVF_G` es Q12: 28 344,
entra en un `uint16`, pero ahí el filtro ya no filtra). Se deja fuera con el número medido en vez de
degradar el motor y la compatibilidad.

## Pendiente que deja la fase

- ANALOG 3/10 (CHARACTER) y las páginas 2 y 3 de LOFI mantienen su dibujo actual; no se rediseñaron.
- RETRIG conserva su representación.
- El corte a 20 kHz queda documentado y no implementado (arriba).
