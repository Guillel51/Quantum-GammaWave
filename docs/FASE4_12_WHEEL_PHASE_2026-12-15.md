# FASE 3/3 — WHEEL 1–3 y PHASE 1–3 renovados (v3.4.36, 2026-12-15)

Alcance de este patch: WHEEL BARS/TONE/CHAR y PHASE PHS/LINE/CHAR, más el snapshot XIP y la versión.
No se completó la auditoría integral de los diez motores EDIT, el signal flow, la consistencia
transversal completa, el sweep local completo ni la auditoría de wave/formas: quedan pendientes.

## Qué dibuja cada pantalla

WHEEL BARS (P_E0): `wh_page_bars` + `wh_wave` + `ag_col`. Nueve drawbars en pozos redondeados, cuerpo con
gradiente y cara superior iluminada, dígito 0..8 encima (fila 18), footage debajo, golpe de percusión (diamante
y pico) sobre la barra que `drw_perc` elige, etiquetas de grupo SUB/BODY/TOP con su desplazamiento y onda del
registro (armónicos 16'..1') abajo. Responde a REG/SUB/BODY/TOP/PERC. Sin solapes: dígitos, barras, etiquetas y
onda en filas separadas.

WHEEL TONE (P_E4): `wh_page_tone` + `wh_rotor` + `wh_live`. Curva de decaimiento de PERC sobre eje fijo de
0.6 s (dos bandas y cresta), P.DCY con su valor en ms, curva de transferencia de DRIVE (la ley del motor:
6/(2+g)·tanh(g·x/2)), rotor girando a la velocidad de ROTOR (OFF/SLOW/FAST; 4 u 8 radios) con fase
`fm1_ms*spd*90` sólo si la página es P_E4, nombres SLOW/FAST con subrayado activo y estado en la cabecera.
CLICK y DRIVE conservan su tarjeta de arriba; se quitó su texto duplicado en el panel.

WHEEL CHAR (P_X0): `wh_page_char`. LEAK dibuja lóbulos laterales en cada barra (lo que los vecinos dejan
entrar), P.DCY en ms, ROTOR+ con valor y cuatro pips en 3D. Responde a xamt 0 (LEAK), xamt 1 (ROTOR+) y
P.DCY/`drw_perc` (tercer slot, P_XCH).

PHASE PHS (P_E0..E3): `graph_phase` rama 0. Superficie plegada en 3D del rango de fase (cuerpo relleno,
cresta, rodilla DCW con marca), y debajo la onda resultante de dos ciclos con cuerpo y cresta; W2 tiñe el
segundo ciclo. Responde a WAVE/WAVE2/DCW/ENV en cabecera, a DCW/ENV en el dibujo (rodilla y marca de ENV) y
a W2 en el segundo ciclo.

PHASE LINE (P_E4..E7): rama 1. Onda resultante de L1 con L2 (`RING`, `MIX`, `PM`), DETUNE desplaza la
frecuencia de L2, FB realimenta la fase de L1, SUB suma la octava; cuerpo y cresta. Cabecera con modo y
valores reales.

PHASE CHAR (P_X0/X1): rama 2. Onda con saturación de HARM (contenido armónico) y jitter determinista de
NOISE (semilla fija por píxel, sin estado). Cabecera con HARM/NOISE.

## Medición

Target build CI run 49545773625, commit 974d543e, rama `wheel-phase-renov` (PR 111, borrada):

- `graph (the pages)` 116 792 / 117 000 B (+208 libres), ok. Antes de la fase: 116 994 / 117 000 (+6).
- `engines` 27 568 / 28 300; `ui (the rest)` 130 516 / 132 800; `core + unattributed` 59 856 / 60 400.
- XIP 575 540 / 584 306 (app), RAM .data+.bss 91 552 / 98 304, POOL 311 200 / 327 680,
  LOWBUF 31 128 / 32 768, RAMTEXT 3 940 / 5 988, NOINIT 15 696 / 15 696. Ningún cap movido.
- `tests/xip_gate.py` con el ELF de CI: .text 572 856 -> 572 856 (+0 B), ok.
- HOST x86: renders QUANTUM/GREY/MONO de las seis pantallas sin avisos de `lint`; imágenes revisadas.
- WASM/emulador: la CI del PR construyó y comparó; el detalle por pantalla no se revisó aquí.

## Pendientes

- Auditoría de los diez motores EDIT (FM6, VOICE, DRUM-X, WTABLE, ADDTV, ANALOG, LOFI, NOISE, WHEEL, PHASE)
  con páginas no rediseñadas: no hecha en esta fase.
- Signal flow contextual (rutas, fuentes, destinos, profundidad/estado, navegación, desactivados/sin señal):
  no verificado en esta fase.
- Consistencia transversal MOD/MIXER/SYSTEM/PRESETS/PERFORMANCE/FX/ARP/SCL, HOME, GREY/MONO: sin cambios
  nuevos; no re-auditada aquí.
- Sweep local completo y paridad WASM/emulador pantalla por pantalla: no ejecutados localmente (el render
  local de las escenas usó el harness HOST; el sweep completo lo corre la CI).
- Para entrar en el cap se simplificaron detalles visuales de la primera iteración: PHASE perdió las
  barras inferiores (los valores siguen en tarjetas y cabecera), los chips de modo y la curva fantasma de
  ENV; WHEEL TONE perdió el texto duplicado de CLICK/DRIVE y los puntos de pista del rotor; WHEEL CHAR
  perdió la barra de P.DCY (conserva etiqueta y valor); WHEEL BARS perdió la línea bajo los grupos y el
  labio de las barras.
- Cualquier relajación de estos recortes requiere liberar antes bytes reales en `graph (the pages)`.
