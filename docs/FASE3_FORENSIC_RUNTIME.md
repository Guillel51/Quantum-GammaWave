# FASE 3/10 — Sistema forense de runtime: lo implementado, lo medido y por qué no viaja

Fecha: 2026-12-27. Línea: **v3.6.0** (sin cambio de versión: el firmware del árbol es el publicado).

Nueve capturas físicas de v3.5.100 devolvieron siempre lo mismo — WATCHDOG, `vec FFFFFFFF`, STAGE 5 DRAW, sin
marcas. Ese `5` nombra el frame entero: la página, su grafo, el framebuffer y el envío al panel. La fase 3 se hizo
completa, se midió en el build de destino, y **no entra**: cada pieza cuesta más bytes de los que las ventanas
tienen. Abajo están los números, no las intenciones.

## 0. El cuelgue del roll: arreglado en v3.6.2, con coste cero

`ui_draw.c` preguntaba `lock_held()` dos veces: en el `if` y otra vez para la palabra que recorre. `lock_held()` lee
las teclas y el estado de la página en cada llamada, así que una tecla soltada entre las dos devuelve cero y el
recorrido `while (!((held >> st) & 1u)) st++;` desplaza una palabra en cero para siempre: sin salida, sin otro
síntoma, `stage 5 DRAW`. Es el único cuelgue que este árbol pudo reproducir desde el código.

El arreglo toma el valor **una sola vez**, en la prueba (`&& (held = lock_held()) != 0u`), así que no puede llegar
cero al recorrido y el primer bit encendido de una palabra distinta de cero siempre está por debajo de 64. Es
**una llamada menos** que antes: no hizo falta el guard de 32 B que se había medido.

**Medido, build AC791N de `c0cdc95c`:** imagen XIP **580 844 B de 584 306 (3 462 libres)**, el mismo número que
v3.6.0: el arreglo no cuesta bytes. Host: `ui_test` completo, `ui: all passed`.

## 1. Lo que se implementó y se midió

### 1.1 Hitos de DRAW

Escala en `firmware/hal/fm1_crash.h` (`DRAW_FRAME_ENTRY..DONE`), un word de `.noinit` (`fm1_draw_step`) y un store
en cada punto: ENTRY (primera línea de `ui_draw`), PAGE (`ui_draw_page`), GRAPH (antes de `GR_TAB[k].fn`), WIRE
(`lcd_blit`), DONE (fin de `ui_draw`). El arranque lo copiaba a `etm[3]` por encima del bit `in_audio`, con lo que
un decodificador viejo seguía leyendo lo mismo y el registro seguía en 96 B.

**Medido, build AC791N de `4f2e909a`:** `ui (the rest)` **132 908 / 132 890 (−18 B)** → FAIL.

Se retiraron tres stores (ENTRY, PAGE, DONE) y quedaron GRAPH y WIRE.

**Medido, build AC791N de `2a2f3f98`:** `ui (the rest)` **132 898 / 132 890 (−8 B)** y `core + unattributed`
**60 774 / 60 700 (−74 B)** → FAIL los dos.

O sea: incluso dos hitos y una expresión de un word en el bloque del cuelgue no caben. `ui (the rest)` tenía 2 B
libres y `core + unattributed` 10 B; cualquier cosa que se agregue ahí tiene que pagarse con algo que salga.

### 1.2 Avance del cable (DMA/SPI)

`fm1_dma_n` (`.noinit`, incrementado en `lcd_sync()`, donde una transferencia **termina**, no donde un ISR late),
snapshot por frame en el loop (`felucca_dbg.loop_dma`) y la diferencia en el byte bajo de `icfg`.

**Medido, build de `4f2e909a`:** +16 B en `lcd_sync`, +16 en `lcd_blit`, **+342 B en `fm1_main`** — la función del
loop entera se realineó — y `core + unattributed` **−130 B**. Retirado completo.

### 1.3 Lo único que queda en el árbol

- **`tools/fm1_crash.py`**: `explain()` probaba `if rec["etm"][3]:` y respondía "HANG INSIDE THE AUDIO ISR". Con el
  hito en los bits altos, un frame a mitad de página habría respondido "dentro del ISR de audio". Ahora prueba el
  bit 0 (`& 1`) y hay `hang_draw(rec)`, que imprime el hito cuando un build lo escriba (hoy siempre 0 = NONE,
  porque el firmware no lo escribe: es la verdad, no un hueco).
- **`docs/FASE3_FORENSIC_RUNTIME.md`** (este archivo): los números y el orden para la próxima vez.

## 2. Coste

| ventana | antes | después | clase |
|---|---|---|---|
| registro 0x14 | 96 B | 96 B | fuente |
| `.noinit` | 15 648 / 15 696 | 15 648 / 15 696 | **build** (`2a2f3f98` con el cambio; el árbol vuelve al publicado) |
| `ui (the rest)` | 132 888 / 132 890 | igual | build |
| `core + unattributed` | 60 700 | igual | build |

## 3. Pruebas

- `tests/ui_test.c`: compila y corre entero con los hitos puestos (`ui: all passed`, corrida de este turno en host).
- `tests/hang_draw_test.c` (8 comprobaciones sobre el empaquetado de `etm[3]`): escrito y verde en host mientras el
  cambio existió; **se retiró con él**, porque probaba un campo que el firmware ya no escribe.
- `tools/fm1_crash.py`: parsea; la máscara nueva no se probó contra una unidad, porque no hay captura nueva.
- **No probado:** nada en la unidad física. Sigue en v3.5.100, no contesta 0x12 y no se toca (§3 de AGENTS.md).

## 4. Compatibilidad

El registro no cambió de ancho ni de campos, y SysEx 0x14 quedó intacto. El decoder acepta los registros viejos
(`etm[3]` ∈ {0,1} → hito NONE) y los nuevos cuando existan.

## 5. El orden para la próxima vez (lo que este turno dejó medido)

1. **Primero pagar la ventana, después instrumentar.** `core + unattributed` tiene 10 B y `ui (the rest)` 2 B: el
   hito no necesita más diseño, necesita bytes. Los candidatos ya están medidos en este árbol: el guard del roll
   (32 B en `ui`) sigue esperando, y la ventana de 64 B duplicada de constantes (`N_FM6_PATCH` ↔ `N_BYTE`) **no es
   pagable** porque `params.c:400` compara los punteros.
2. **Un solo store, no cinco.** El hito útil es uno: GRAPH o WIRE. Con ~8 B en `ui (the rest)` y ~16 en
   `core + unattributed`, el primero entra.
3. **El cable no vuelve por snapshot por frame**: `fm1_main` lo paga con 342 B. Si vuelve, tiene que ser sin tocar
   el loop.
4. **Preservación completa de la excepción anterior** (`usp`, `vec`, `core` del incidente previo): `fm1_cr_prev[3]`
   guarda count, pc y rets; los otros tres piden 12 B de `.noinit` (hay 48) y un store en el mismo bloque que ya
   lee el registro — el más barato de los pendientes, y no se intentó en este turno.
