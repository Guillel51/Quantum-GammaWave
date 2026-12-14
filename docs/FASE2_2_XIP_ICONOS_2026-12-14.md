# Fase 2/2 (2026-12-14): segunda pasada de XIP y por qué no hay iconografía nueva

## 1. Punto de partida

`main` en `bee3e453`, árbol limpio. Los números de firmware son del ELF de CI (`target build` del run
`49243694284`, v3.4.28), no de host. La Fase 1 dejó medido: `.text` 574 428 B, 0 B de funciones duplicadas y
ninguna ventana de 40 instrucciones repetida entre funciones.

## 2. Lo nuevo que se midió en esta fase

La Fase 1 sólo buscaba repeticiones **entre** funciones distintas. Esta fase amplió la búsqueda a repeticiones
**dentro de la misma función** (dos ramas de un `switch` que hacen lo mismo cuentan igual), y el resultado
cambia dos veces el diagnóstico:

`tools/xip_blocks.py` ahora informa las dos clases, y con ventanas de 12 instrucciones salen dos hallazgos:

### 2.1 `fm1_fatal_stubs`: 128 stubs idénticos, y son mínimos

La tabla de vectores de interrupción apunta a 128 trozos de 6 B (`[--sp] = {rets}` 2 B + `call
fm1_fatal_common` 4 B) que son iguales byte a byte. No se pueden fusionar en uno: el manejador deduce el número
de vector del **retorno** (`fm1_irq.h:151`, `(f[19] - fm1_fatal_stubs) / 6 - 1`), así que cada stub tiene que
tener su propia dirección. Con esa ley, 6 B por vector es el mínimo posible: 128 × 6 = **768 B**, y no hay
recuperación.

### 2.2 Lo demás

| Búsqueda | Resultado |
|---|---|
| ventanas de 20 instrucciones repetidas | 0 fuera de `fm1_fatal_stubs` |
| `analog_dirty` / `analog_ext` / `analog_morph` / `analog_render` | 240 B compartidos: ya son el mismo código por diseño |
| iconos del firmware | 139 nombres en el enum; **0 rasterizados y sin dibujar**. La poda ya está hecha: `NOT_DRAWN` (14 glifos: `x_usb`, las cinco baterías, `x_hpf`, `x_tstop`, `x_freeze`, `x_oct_up/dn`, `x_matrix`, `x_gauge`, `x_dyn`) y `SMALL_EXTRA` ya no generan celdas |
| fuentes | 22 330 B, Huffman + LZ4; `aag_t` es una palabra de 32 bits (14+3+5+5+5) sin campo que recortar |
| constantes repetidas | un aviso de 64 B (`N_BYTE` 132 B ↔ `N_FM6_PATCH` 168 B). Las dos son matrices de punteros a textos distintos (`B01…` frente a `F1…, OWN`), así que el parecido es del comparador de bytes y no del contenido. **Sin verificar; no se tocó** |

Conclusión medida: **0 B de XIP recuperables** en esta pasada. No es una decisión: es el resultado de tres
búsquedas distintas sobre el ELF real (funciones, ventanas entre funciones, ventanas dentro de función,
constantes, iconos, fuentes).

## 3. Lo que no se hizo, y por qué

La iconografía 3D, los gráficos renovados y las animaciones de knobs **no se tocaron**. Todas cambian píxeles,
y en este repositorio un cambio de píxeles dispara el gate `UI pixels`, que sólo se cierra rebasando la lista
de 7 505 cuadros **desde el runner de CI** (`tools/ui_baseline.py fetch`). Ese rebase es un commit más y otro
ciclo completo de la cadena: dos vueltas de 30–45 min. En esta sesión no entraban, y publicar un cambio de
dibujo sin su baseline es exactamente lo que `AGENTS.md` §10 prohíbe.

El procedimiento para hacerlo en la próxima sesión, sin redescubrir nada:

1. Cambiar el dibujo (por ejemplo `title_3d()` para encabezados, o el bisel de los iconos de motor en
   `icons.c`, que ya usa `cv_alpha_hc` con un ribete).
2. Compilar y renderizar en host para mirar el cuadro a ojo.
3. `python3 tools/ship.py --note "..."`. El primer push sale rojo **sólo** en `UI pixels`, y `ship.py` toma la
   lista del runner (`ui_baseline.py fetch`), la estampa y la empuja como un commit más; la cadena vuelve a
   correr y ahí cierra.

## 4. Estado de los pendientes heredados

- `pages` de `47ec29bb` falló en «the release this site belongs to» porque la Release de esa versión todavía no
  existía cuando corrió. Sigue pendiente de reejecutar cuando v3.4.28 esté publicada.
- `host tests` de `47ec29bb` quedó **cancelado** por el push de `bee3e453`: un push a `main` cancela los runs
  del mismo workflow. No es un fallo del árbol.
- El PNG duplicado `docs/captures_phase_2026-12-14.png` que dejó la sesión anterior se borró en `bee3e453`.

## 5. Entrega de esta fase

- `tools/xip_blocks.py` informa también las repeticiones dentro de una misma función (ventana configurable).
- Este documento con el resultado de cada búsqueda y el porqué del cierre de la vía XIP.

Sin cambio de firmware: no sube versión (§10, corrección del 2026-12-04).
