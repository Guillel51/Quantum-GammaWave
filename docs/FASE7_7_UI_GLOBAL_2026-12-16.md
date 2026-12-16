# Fase 7/7 — correcciones globales de UI, FX, HOME, SAVE/PRESETS y pantalla (2026-12-16)

## Defectos encontrados y causas

1. **FX — mini icono DIST.** El glifo de 12 px era una línea quebrada heredada de `cv_dist_mini`; en la tarjeta se leía
   como un trazo suelto y no como distorsión. En `tools/gen_aa_icons.py` se reemplazó por una onda cuadrada
   recortada de dos pulsos con techos planos y flancos empinados, la forma de una señal que satura. No se tocaron
   los otros iconos FX.
2. **HOME 3/5 (OVERVIEW).** El guion de track vacío se dibujaba encima de las celdas de pasos y la barra VU
   (`x=32`, filas `y-1`), y las filas con `T1..T5` se solapaban con el primer paso. Ahora el guion va en la
   etiqueta (`T3 -`) y la rejilla/VU empieza en `x=36`, con las 64 celdas intactas.
3. **HOME 4/5 (MIXER).** La tira indicadora de pantallas (`hv_strip`) terminaba en las filas 41..42 y pisaba el
   borde superior de la placa de T1, que empieza en la fila 42. La tira sube una fila (`y=28`) en las tres
   pantallas.
4. **HOME 5/5 (PERFORMANCE).** Las etiquetas y valores de las cuatro tarjetas de parámetros compartían la fila
   `y=188`; una etiqueta larga (`LEVEL`, `CUTOFF`) y un valor de tres cifras con unidad se superponían. Ahora la
   etiqueta va en `y=175` y el valor en `y=187`, en la misma columna de 54 px.
5. **SAVE/PRESETS — indicador numérico.** La tarjeta `No.` usaba la animación de dígitos rodantes de
   `draw_column`; al cambiar de preset, el número viejo salía y el nuevo entraba, dejando la tira vacía durante
   los frames intermedios. Se leyó como desaparición y reaparición. La posición en la lista es una etiqueta, no
   un contador que gira: `draw_column` fuerza `snap` para `No.`, sin retardos ni redibujos completos de pantalla.

## Pantalla: brillo físico en la FM-1

Estado: **no validado / bloqueado por falta de unidad física**.

- El backlight del panel es el GPIO **PA2**, activo bajo (`firmware/hal/fm1_lcd_hw.h`, `FM1_LCD_BL`); los registros
  ST7789 de brillo (`0x53`/`0x51`) y CABC (`0xC7`) ya se midieron sin efecto en esta unidad y están prohibidos
  por `tests/panel_table_test.py`.
- `fm1_lcd_hw_init()` deja PA2 apagado hasta el primer frame y `lcd_init()` lo enciende después de escribir la
  memoria del panel; no se cambió la secuencia de inicialización ni se agregaron valores de gamma.
- En el árbol no hay una ruta PWM demostrada sobre PA2: el pin no aparece como salida PWM en el HAL, y la matriz
  de teclado y los LEDs comparten puerto/tiempos con el escaneo. Agregar PWM o un duty arbitrario sería una
  suposición sin medición en la unidad, con riesgo de oscurecer el panel o de interferir con el teclado.
- Queda pendiente la medición física: revisar la placa, la resistencia/línea de backlight, la polaridad y si el
  hardware permite PWM en PA2. Hasta entonces no se publica ningún cambio de brillo.

## Pruebas ejecutadas (HOST x86)

- `ui_f7b --home`: verde; las cinco pantallas conservan cabecera y tarjetas, sin filas viejas.
- `ui_f7b --fxicons`: verde; los iconos FX mantienen su posición y no se mueven solos.
- `ui_f7b --regions`: verde; pop-up y MIXER sin píxeles fuera de su caja.
- Capturas antes/después: `docs/FASE7_7_CAPTURAS/` (HOME 2..5, FX y PRESETS en QUANTUM y GREY).
- Presupuesto LOWBUF: el glifo DIST nuevo agrega 25 B a `AI12_DATA_B` y llevaba LOWBUF 20 B sobre la suba firmada. `ed_out` (600 B, `editor.c`) vuelve a `.bss`: RAM queda en 7 748 B libres sobre su piso de 4 096 B y LOWBUF recupera 600 B. No se movió ningún piso, reserva ni cap.
- No se ejecutó en este host el sweep completo, WASM ni el emulador local: CI los corre en la release.

## Medición AC791N (run target build 49846713103, commit 2d27a339)

- `image 578364 B`; `.data+.bss` 90 556 B de 98 304 (7 748 libres; piso 4 096).
- Pool 307 360 B, 13 152 libres. LOWBUF 30 548 B de 32 768 (2 220 libres; piso 1 024; +576 contra la
  referencia v3.4.44 y dentro de la suba firmada de 1 984 B).
- XIP code 470 824 B, constants 104 856 B. Módulos dentro de sus caps: `graph (the pages)` 116 282 / 117 000
  (718 libres), `ui (the rest)` 132 794 / 132 800 (6 libres), `core + unattributed` 60 274 / 60 400 (126 libres).
- El audit XIP pasa sin bajar ningún piso, reserva ni cap; `.text` no crece contra la foto.

## Estado de la release

La release se publica con el flujo normal del repositorio (`v3.4.45`, desde `v3.4.44`). No se tocó la FM-1
física. Pendientes: validación del brillo físico, y la verificación de hardware del panel y del teclado si se
implementa PWM.
