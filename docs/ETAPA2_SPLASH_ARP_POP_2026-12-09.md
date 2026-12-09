# ETAPA 2 — splash 3D, teclado ARP recuperado, pop de arranque (2026-12-09)

## 1. ARP: por qué faltaba el teclado
`graph_arp` (ui_graph.c) conservaba las tablas del keybed (`WN`, `BK`, `BW`, `base`) como **variables sin usar**: el
render se reescribió sin la llamada que las consumía y nada volvió a dibujar el teclado. El compilador lo venía
avisando (-Wunused-variable) y el render base lo confirmó: la página no tenía teclas en ningún estado.

## 2. ARP: el teclado es el de SCL
`graph_arp` llama ahora a `scl_keys(t, 12, 98, 216, 17, mask, root, sel, 1)`:
- `mask` = clases de altura de las notas que el arp construyó (`list[]`), marcadas en la franja de la escala;
- `root` = fundamental del acorde;
- `sel` = clase de la nota que suena ahora (`t->arp_note`), que toma el acento;
- el encendido en vivo sigue saliendo de `scl_live_mask` (las voces que el motor suena), así que una tecla se
  ilumina por la nota real, no por un temporizador.
Cero código nuevo de teclado: una llamada. SCL no se tocó.

## 3. Layout ARP (240×240)
IN/OUT sube 6 px (filas 18/28/40/50), ORDER + contador en 61, valores de GATE/SWING/PROB en 71, chips de ruta
81..94 con su reloj en 94, pie del banco en 96 y teclado 98..115. Sin solapes nuevos; el render HOST lo confirma.
Queda una línea fina de la decoración de la página que cruza la fila ORDER/GATE: ya estaba en el render base.

## 4. Splash: letras con volumen
`gw_logo_3d()` envuelve `gw_logo_letter()`: extrusión de dos pasos (sombra lejana + cara cercana), bisel con la
misma letra una fila arriba en tono claro y la cara una fila abajo, y un brillo (`hv`) que la propia animación del
boot pasea por la palabra. Cuatro pasadas por letra, sin tablas ni texturas, solo mientras el splash está arriba.
QUANTUM y GAMMAWAVE se corrieron 2 px a la izquierda para que el volumen quepa centrado.

## 5. Pop de arranque: la causa era una línea
`audio_init()` hacía `boot_armed = 1` **después** de que `main.c` llamara `audio_boot_hold()` (que va antes, a
propósito): la retención quedaba anulada, los ~25 ms de bloques de `fm1_audio_init` gastaban el fade detrás del
amplificador todavía muteado y el unmute (pc6) encontraba el DAC a ~93 % — exactamente el escalón que el fade
existe para ocultar. `audio_init()` ya no arma la rampa; el default estático sigue armado, así que los tests host
y el emulador (que nunca retienen) renderizan igual, y el arranque arma con `audio_fade_in()` cuando terminan sus
etapas con interrupciones off.

**Verificado:** orden de llamadas (main.c: hold → init → fade_in), un solo mute/fade, sin demoras nuevas, sin
bloqueo de IRQ. **No verificado:** el pop analógico en hardware; requiere medir la salida con osciloscopio/captura.

## 6. Pendiente
Medición física del pop; dispatch de `target.yml` para XIP/RAM/POOL/LOWBUF/REACH del binario real.

## 7. Recursos medidos (target.yml, run 48303946064, success)
- XIP: code 470 396 → **470 852 B** (+456, teclado ARP + gw_logo_3d), constants 105 212 → 105 220 (+8).
- Imagen 578 756 B de 584 306: **5 550 B libres** (antes 5 328).
- RAM .data+.bss 93 512 B: **4 792 B libres**, sin cambio.
Suite host completa en verde (incluye audio_test, scl_test y el render de las pantallas).
