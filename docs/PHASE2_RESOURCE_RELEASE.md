# FASE 2/6 — liberar XIP, RAM y márgenes reales sin perder funciones

Estado: **medido sobre el ELF del build de v3.6.9** (imagen 580 964 B, XIP 584 306 B).
Clase de la evidencia: `AC791N` (ELF y map del build de destino) y `HOST` (herramientas de medición).
Ninguna cifra de este documento es una medición de la unidad física.

---

## 1. El baseline de la fase estaba mal, y el motivo era el medidor

El punto de partida que abrió esta fase decía `core + unattributed 60 778 / 60 700 B (+78 B)`,
`graph 117 020 / 117 020 B`, `engines 28 026 / 28 300 B`. Esas cifras ya no existen. No las
liberó un cambio de firmware: las corrigió `tools/budget.py`.

El medidor asignaba cada función a su archivo con una expresión regular que una macro se tragaba: desde un
`#define` cuyo nombre no está en la tabla de símbolos, la búsqueda corría hasta la llave del cuerpo de la
función siguiente y la consumía, y `finditer` seguía después de ella. Resultado medido en el ELF de
`9c6f08ed`: **121 de 1 586 funciones y 13 268 B** de `seq.c`, `drumx_voice.c`, `eng_lofi.c`, `ui_graph.c`,
`ui_being.c` y otros se cobraban a `core + unattributed`. Solo ese módulo podía fallar, y ningún recorte de
código cerraba su cuenta porque los bytes no eran suyos.

El arreglo (`DEF_LINE`, `DEF_LINE_NL` y una búsqueda anclada por nombre) se publicó en v3.6.9 junto con el
re-basado de los diez topes sobre una sola medida. Consecuencia para esta fase: **el +78 B no había que
liberarlo, había que dejar de contarlo.** El gate queda en 0 fallos, y los topes de hoy son la medida real
redondeada a los 256 B siguientes.

## 2. Medida real de hoy (ELF de v3.6.9)

### 2.1 Ventanas

| ventana | usado | tamaño | libre | piso |
|---|---:|---:|---:|---:|
| XIP | 580 964 | 584 306 | **3 342** | 2 304 (ideal 4 096) |
| POOL | 311 648 | 327 680 | 16 032 | 8 192 |
| RAM (`.data`+`.bss`) | 88 648 | 98 304 | 9 656 | 4 096 |
| LOWBUF | 26 840 | 32 768 | 5 928 | 1 024 |
| NOINIT | 15 652 | 15 696 | **44** | 0 |
| RAMTEXT | 3 848 | 5 008 | 1 160 | — |

### 2.2 Módulos (XIP, funciones atribuidas al archivo que las define)

| módulo | medido | tope | margen |
|---|---:|---:|---:|
| ui (the rest) | 133 236 | 133 376 | +140 |
| graph (the pages) | 120 058 | 120 064 | **+6** |
| graph + sequencer | 71 564 | 71 680 | +116 |
| core + unattributed | 47 334 | 47 360 | **+26** |
| engines | 30 580 | 30 720 | +140 |
| fx + slicer | 26 744 | 26 880 | +136 |
| storage + ota | 19 802 | 19 968 | +166 |
| voice + mod | 17 462 | 17 664 | +202 |
| usb + midi | 4 160 | 4 352 | +192 |
| libc | 330 | 512 | +182 |

`margin gate: 0 fallo(s)` con los `--allow-growth` de `target.yml`; `parts 5` por imagen.

### 2.3 Dónde están los bytes de la imagen

`.text` = 578 124 B, y se descompone así:

| concepto | bytes |
|---|---:|
| funciones en `.text` (1 586) | 471 270 |
| objetos constantes en `.text` (718) | 88 698 |
| sin símbolo dentro de `.text` (pools de literales del compilador) | 18 156 |

Relleno por alineación entre funciones: **44 B en todo el `.text`** (un solo hueco). El linker ya lleva
`--sort-section=alignment`, y el compilador `-Oz -inline-threshold=1 -tail-dup-size=0`.

## 3. Intentos de esta fase, con su medición

Cada uno se ejecutó sobre el ELF real y se descartó o se aceptó con el número delante.

| intento | herramienta | resultado | decisión |
|---|---|---|---|
| código muerto | `--gc-sections` + `-ffunction-sections -fdata-sections` ya activos | 0 B | no hay nada que sacar: el linker ya lo saca |
| relleno de alineación | huecos entre funciones en `.text` | 44 B en 1 586 funciones | no hay nada que ganar |
| duplicados exactos de código | `tools/dup_code.py` | **cerrado (2026-12-28)**: 0 B repetidos con `--min 24` y con `--min 32` sobre el ELF de v3.6.9; la pasada no terminaba porque `budget._owner_map` lanzaba un regex por nombre contra 60 archivos, arreglado en §3.2 | nada que deduplicar |
| bloques repetidos de 24 B | `tools/dup_blocks.py` | 394 secuencias, hasta 2 784 B en los 12 grupos mayores | **rechazado**: están dentro de los lazos por muestra (`an_dirt`, `gw_drum_wave`, `analog_*`, `lofi_float`, `wt_render`, `add_render`, `fm6_ch_samp`, `tf_run`); una llamada por muestra paga latencia en el camino de audio y el gate dorado (`tests/regress.c`) no corre en este host, así que no se puede demostrar que no se degrada |
| datos constantes duplicados | `tools/dupdata.py` | 6 ventanas de 32 B = 192 B | **descartado**: las seis viven dentro de pools de literales sin símbolo, o sea que el compilador emitió los mismos ocho flotantes dos veces; no hay una tabla del fuente que compartir |
| factura de relocaciones TP/GP | `tools/xip_audit.py --relocs` | ninguna en la imagen enlazada (los slots son `.data` que el loader copia) | no hay nada que convertir a índices sin tocar el formato de arranque |
| `.noinit` | símbolos por sección | `proj_slot` 15 360 de 15 652 B; el resto son 292 B de registro de cuelgue, debug y testigos | **nada que recortar sin sacrificar la persistencia de los cuatro proyectos**, que el propietario prohibió |
| código frío fuera de XIP | `resource_map` | RAMTEXT libre 1 160 B | no cabe mover código frío sin comer el margen de RAM del camino de flash |
| tablas grandes | `xip_audit` | `LZ4_TAB_BLOB` 29 479 B (glifos y presets ya comprimidos), fuentes LZ4 27 481 B, `PRESET_BLOB` 7 245 B (ya comprimido) | ya están comprimidas por trabajo de fases anteriores; descomprimir en RAM no cabe (POOL 16 KB libres con piso 8 KB) y comería el margen de audio |

### 3.1 Duplicados exactos de código

`tools/dup_code.py` compara función por función el flujo de instrucciones normalizado de las 1 586
funciones del `.text`. El último caso que encontró (dos cuerpos de 28 B, `fm1_irq_restore` y
`fm1_irq_on`) se cerró en v3.6.9 con el alias `#define fm1_irq_restore(d) fm1_irq_on()`.

### 3.2 Estado de esta pasada

Cerrada el 2026-12-28. `dup_code.py` tarda 35 s y responde **0 B pagados dos veces** con `--min 24` y con
`--min 32` sobre el ELF de v3.6.9. No terminaba porque `budget._owner_map` compilaba un regex por cada nombre
sin dueño y lo corría contra los 60 archivos: con la tabla de símbolos entera eso es miles de nombres por 60
archivos. Ahora filtra por subcadena antes de correr el regex: 2,9 s y la atribución no cambió (±0 B en los diez
módulos, `margin_gate_test` verde). El intento de hacerlo por tandas con alternancia se descartó porque movió
148 B de `fx + slicer` a `core`: con varias alternativas el match más a la izquierda se lo queda la primera.

Lo que sí hay repetido son **secuencias parciales** de 24 B dentro de funciones (`dup_blocks`: hasta 2 784 B),
y todas están en lazos por muestra; ver §3.

### 3.3 TIMER5 y RAM: lo medido y lo que queda abierto

**TIMER5.** No se perfiló en esta sesión. La cifra de ~15,6 M instrucciones/s es un análisis estático
heredado y no se re-midió, así que aquí no se repite como si fuera nueva. Lo que sí se sabe, y es un límite
duro: `pi32v2` no tiene contador de ciclos accesible desde este host, `tests/regress.c` (el A/B de CPU) no
compila en Windows, y por lo tanto un perfil de TIMER5 solo puede salir del build de destino en CI o de la
unidad. La sesión siguiente empieza por ahí: árbol de llamadas del handler desde `build/felucca.dis`
(estático, medible aquí) y después `measure.yml` en CI.

**RAM.** Está medida arriba: `.data` 876 B, `.bss` 87 752 B, NOINIT 15 652 B, POOL 311 648 B. Los buffers
grandes son `dly_buf` 131 072, `cv_buf` 59 520, `sl_buf`/`rv_buf` 32 768 cada uno, `proj_slot` 15 360,
`trk` 10 040, `qg_scratch` 8 140, `sec_stage` 7 946, `WT_GEN` 6 192, `up_bank` 6 160, `eng_arena` 6 080.
Cada uno de esos tiene un dueño de una sola función o de una sola etapa de audio, y moverlo exige demostrar
que su ventana de uso no se cruza con la de otro: eso es un análisis de vida útil por buffer, no un cambio
de una línea, y no se hizo en esta sesión. Queda como el trabajo de RAM de la fase 2, con la lista de arriba
como punto de partida.

## 4. Lo que de verdad queda (y no cabe en un parche)

Ordenado por bytes, con el motivo por el que no se toca hoy:

1. **`proj_slot[4]` = 15 360 B de `.noinit`.** Es la persistencia de los cuatro proyectos. Cambiar su formato
   es un cambio de formato de datos del usuario: necesita migración y pruebas de ida y vuelta, no un parche.
2. **`LZ4_TAB_BLOB` = 29 479 B.** Glifos y presets comprimidos. Reducirlo significa dibujar menos glifos:
   se pierde cobertura de texto.
3. **Fuentes = 27 481 B** (`AF_S_DATA_B`, `AF_M_DATA_B`, `AF_L_DATA_B`, `AI12`, `AI16`, `KC`). Ya están
   empaquetadas en LZ4; quitar una fuente quita tipografías.
4. **Pools de literales = 18 156 B.** Los emite el compilador; reducirlos exige cambiar flags, y esta fase
   tiene prohibido tocar flags.
5. **Bloques de 24 B en DSP = hasta 2 784 B.** Latencia por muestra, sin gate dorado en este host.

Ninguna de las cinco es una optimización: las cuatro primeras son recortes de capacidad y la quinta no se
puede demostrar inocua aquí. Por eso esta fase **no libera bytes y sí elimina el rojo real**: el gate estaba
mal medido, no mal gastado.

## 5. Tests que se corrieron

- `tools/budget.py --gate`: 0 módulos sobre tope.
- `tools/margin_gate.py --resources … --budget … --allow-growth …` (los de `target.yml`): 0 fallos.
- `tests/margin_gate_test.py`: verde contra las dos imágenes AC791N reales.
- `tests/xip_gate.py` contra el snapshot reescrito desde este build: 0 secciones crecidas.
- `tests/irq_priority_test.py`, `tests/ui_baseline_test.py`, `tests/six_parts_quarantine_test.py`.
- CI de v3.6.9: `target build` verde (tabla por módulo impresa), `host tests` verde, `release package`,
  `tag and publish`, `pages`, `coherence` verdes.

No se corrieron: la unidad física (no hay una conectada), `tests/regress.c` (necesita `sys/resource.h` y
este host es Windows) y el build de destino local (el toolchain pi32v2 es un ELF de Linux).

## 6. Pendientes que pasan a la fase siguiente

1. Margen preventivo del ideal de XIP: 3 342 B libres contra 4 096 ideales, 754 B cortos. Sin cambios de
   capacidad, la única vía es alguna de las cinco de §4 y cada una necesita su propio documento y su gate.
2. `graph` con +6 B y `core` con +26 B: son los dos que rompen primero. Cualquier trabajo nuevo de UI o de
   núcleo tiene que venir con su byte o con el re-basado medido.
3. NOINIT con 44 B libres: cualquier testigo nuevo tiene que entrar sacando otro, o no entra.
4. Watchdog #113: sigue sin causa raíz y necesita unidad física.
