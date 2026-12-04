# FASE 6/7 — La página NOISE, el techo de código medido y lo que no entra

Versión `v3.0.7`. Clase de toda cifra de esta página: **build AC791N** (`pi32v2 clang 4.0.1 + ld` sobre
`build/felucca.elf`) y **host x86-64** (barrido de UI y goldens). Ninguna medida es de una unidad FM-1: no hay
FM-1 en este entorno y nada de lo que sigue se afirma sobre ella.

---

## 0. La foto de partida, medida antes de tocar nada

`v3.0.0`, árbol limpio, `./build.sh`:

| recurso | valor | límite / suelo | estado |
|---|---:|---:|---|
| Imagen en el slot (`build/felucca.bin`) | 580 460 B | 584 306 | 3 846 B libres |
| Código XIP (`_ecode - 0x02000120`) | 466 780 B | — | — |
| Constantes | 108 888 B | — | — |
| Llamada RAM→XIP (`reach`) | **8 192 B** | **≥ 8 192** | **exactamente en el suelo, 0 B de holgura** |
| RAM `.data + .bss` | 92 188 B | 98 304 (suelo 4 096 libres) | 6 116 B libres |
| RAMTEXT | 3 940 B de código + 6 144 B de cola fría | 10 116 B | 32 B de holgura |

La conclusión que ordena la fase es la misma que la matriz `FASE_3_3` ya había escrito: **el muro es el código,
no la imagen**. Cualquier gráfico nuevo baja `reach` por debajo de 8 192 y el build se niega. No se baja el suelo.

---

## 1. Lo que se entregó: la página NOISE tiene su propio dibujo

`SRC`, `MOVE` y `CHAR` de NOISE caían en `graph_being()` — el ser genérico que comparten los motores sin dibujo
propio. Era el único motor cuya señal **es** su fuente y que no tenía una imagen de ella.

`graph_noise()` (`ui_graph.c`) dibuja, con los números que `eng_noise.c` ejecuta:

- **la fuente**: catorce barras cuyo alto sale de una hash de `MODE` y `DENSE` (no de un reloj): una página
  quieta dibuja los mismos píxeles y mover el mando los cambia;
- **la respuesta del SVF**: un estante cuyo codo está en `FREQ` (`k = FREQ·14/128`) y la barra del codo se pinta
  con el acento;
- **una regla de suelo** entre las dos lecturas.

Se dibuja en las tres páginas del motor (todas son `SC_ENGINE` con `ENGINES[...] == &ENG_NOISE`). No se añadió
texto dentro del panel: el encabezado de la página ya nombra el motor y la página, y 20 B de código eran todo el
margen disponible.

![NOISE > MOVE](img/fase6_noise_move.png)

*(La imagen es el PPM del barrido del host `QG_DUMP_NAME=edit_noise`, ampliado ×3 con vecino más cercano.)*

### Lo que la imagen NO muestra, y por qué

`COLR` y `PEAK` siguen visibles como tarjetas y como valores, pero no tienen forma propia en el panel: una
segunda fila de barras para `COLR` y el bulto de `PEAK` costaban 396 B de código, y el presupuesto disponible era
272 B. Se dejó fuera la parte que no cabía en vez de dibujar una mentira o de bajar una puerta. Queda anotado
abajo como pendiente con su precio.

---

## 2. De dónde salieron los bytes: la cola fría de RAMTEXT

`gfx.c` `cv_rowv[240]` (el indicador de fila válida del compositor) vivía en `.bss.ramdata`, dentro de la ventana
RAMTEXT. Es una caché **escrita antes de leerse** (`cv_rowv[r] = 0/1` en cada camino que luego la consulta), así
que no necesita sobrevivir a nada y puede vivir en `.bss`.

| movimiento | antes | después | delta |
|---|---:|---:|---:|
| `cv_rowv` | `.bss.ramdata` (RAMTEXT) | `.bss` | RAMTEXT −240 B |
| RAMTEXT `ORIGIN` | `0x01C7416C` … | `0x01C7418C` | **+272 B** (240 + 32 de alineación) |
| RAMTEXT `LENGTH` | `0x2694` | `0x2674` | −272 B (banda de guarda `0x01C76800` sin mover) |
| `reach` | 8 192 B | **8 212 B** | **+20 B** |

El suelo de 8 192 B y la banda de guarda no se tocaron; se movió el origen, que es exactamente lo que el mensaje
de la puerta indica. La ventana sigue por encima de sus 2 048 B de holgura y `.bss` conserva 5 876 B libres
(suelo 4 096).

---

## 3. Presupuesto final, medido en el paquete `v3.0.7`

La tabla siguiente es el delta de esta entrega aislada sobre `v3.0.0`. Al integrar `origin/main` (`v3.0.6`, que ya
traía `v3.0.1`..`v3.0.6`) el árbol publicado mide, en el build de esta entrega: **XIP código 467 000 B, imagen
580 684 B (3 622 B libres), `reach` 8 244 B, RAM 92 428 B (5 876 B libres)**. Es la referencia que el paquete
sirve; las diferencias con la tabla son del código que ya estaba en `main`, no de esta fase.

| recurso | `v3.0.0` | `v3.0.7` | delta | puerta |
|---|---:|---:|---:|---|
| Código XIP | 466 780 | 467 032 | **+252 B** | `xip_gate` re-basado a esta entrega, +0 B después |
| Constantes | 108 888 | 108 892 | +4 B | — |
| Imagen | 580 460 | 580 716 | +256 B | **3 590 B libres** (suelo 2 560; reserva 3 072) |
| `reach` | 8 192 | **8 212** | +20 B | ≥ 8 192 |
| RAM `.data+.bss` | 92 188 | 92 428 | +240 B | **5 876 B libres** (suelo 4 096) |
| POOL libre | 10 016 | 10 016 | 0 | suelo 8 192 |
| LOWBUF libre | 1 356 | 1 356 | 0 | suelo 1 024 |
| NOINIT | 15 696 (0 libre) | 15 696 (0 libre) | 0 | suelo 0 |

Coste del dibujo: **252 B de código y 256 B de imagen**, incluido el despacho. Se pagó con los 272 B de
RAMTEXT. La holgura de llamada queda en **20 B**: la próxima función de UI que se añada tiene que liberar espacio
primero.

---

## 4. Síntesis nueva: lo que se midió y lo que no entra

Se volvió a evaluar el prototipo **QUANTUM FORMULA** con el compilador real del objetivo:

```
sh tools/formula_size.sh
formula_size: formula_render_pi32 246 B + f32 18 B = 264 B of XIP (pi32v2, -Oz)
```

264 B es **sólo el cuerpo del render**, sin estado por voz, sin `note_on`, sin motor registrado, sin página,
sin parámetros, sin almacenamiento de presets, sin despacho y sin pruebas. Con 20 B de holgura de llamada y
4 000 B de imagen gastables, no hay forma de integrarlo sin quitar otra cosa, y el encargo prohíbe meter varios
motores a la vez. **No se incorpora**; el número queda para la fase que libere kilobytes.

Los demás candidatos, contra lo que el árbol ya tiene:

| tecnología pedida | estado en este árbol | decisión |
|---|---|---|
| Waveshaping compacto / **WAVEFOLD** | `ANALOG` ya tiene `WAVE = FOLD` y `TUBE` (`an_dirt`, `AW_FOLD`, `AW_TUBE`) | ya existe como forma del motor; no se duplica |
| Osciladores con **modulación de fase** | `ANALOG` `AW_PM` (oscilador 2 curva la fase del 1) y `PHASE` `WAVE = PM` | ya existen; no se duplican |
| **VOSIM** | no existe; un motor nuevo son ≥ 1,7 KB de código (medido por `tools/engine_size.py` en los motores actuales: NOISE 2 522 B, WTABLE 2 178 B) | no cabe |
| **RESONATOR LITE** / resonadores multimodo | `FILTER` ya tiene 8 tipos (LP/HP/BP/COMB/SHELF/NOTCH/VOWEL/SCREAM) y NOISE usa un SVF trapezoidal | un resonador nuevo no cabe |
| **Modulación cruzada liviana** | `X-MOD` de DRUM-X y el `RING` de ANALOG/NOISE/PHASE | ya existe |
| **Síntesis espectral** | no hay FFT ni buffer de espectro; un analizador por bloque no cabe en POOL ni en CPU | no cabe |
| **QUANTUM FORMULA** | prototipo de 264 B de render, sin integración | medido y no incorporado |

Regla aplicada: **no se añade un motor sólo para contar**. Ninguno de los que faltan justifica hoy su coste
completo, y los que aportarían identidad (FOLD, PM, SYNC, RING) ya están dentro de motores existentes.

---

## 5. Funciones musicales: inventario, no duplicación

El encargo pedía explorar humanización, microtiming, probabilidad, variaciones, acentos, ratchets y arpegio
expresivo. Todo eso **ya está** y no se ha reimplementado:

| función | dónde | prueba |
|---|---|---|
| Humanización de timing y velocity | `P_HTIM`, `P_HVEL`, `P_HGAT`, `P_HRQ` (`core.h`), `gen.c` | `gen`/`target_budget` |
| Microtiming por pista | `ST_MICRO` (`core.h`, `gen.c`) | suite de secuenciador |
| Probabilidad de notas | `step_chance`, `probability`, página `CHANCE` | `ratchet_test`, `ui_test` |
| Variación de patrones | `song_dice.c`, `ui_tools.c` (MUTATE/ORBIT/DRIFT) | barrido de UI |
| Acentos y grooves | `SF_ACCENT`, `SWING`, `tech_global` | `ui_render` |
| Ratchets controlados | `step_ratchet`, `SF_RATCH`, `seq_ratchet` | `ratchet_test` |
| Arpegio expresivo | `GR_ARP`, `arp_*` | `ui_render` |

No se añadió una función musical nueva porque las del encargo ya son reproducibles, controlables y están
probadas; añadir una segunda forma de hacer lo mismo habría gastado el margen que necesitaba la fase.

---

## 6. FX y UI: lo que se comprobó y no se rehizo

- **Mini iconos obligatorios**: CHORUS, M-WIDE, MASTER y REVERB 2/2 ya tienen entrada propia en `ICON_MAP`
  (`STEREO`/`WIDE`, `CLIP`/`PUNCH`/`DUCK`, `PRE`/`FILT`). No se rehizo ninguno: `ui_render --fxicons` verde,
  «the FX mini icons hold their place and answer their effects».
- **Animación ligada al DSP**: `ui_render --fxanim` verde, incluidas las columnas del ataque y las curvas sin
  huecos.
- **Gráfica ENV con ataque bajo**: el arreglo ya estaba en el árbol (el tramo casi vertical de `qz_curve` usa
  `cv_line_t` en vez de la línea de longitud cero). Esta fase **añade la medida que faltaba**: `ui_render --env`
  incluye ahora `ATK 0` y mide **25 colocaciones** (2 pistas × 4 ADSR × 3 etapas + HOME y vuelta); peor desvío
  **2 px**, ninguna fuera de la curva.
- **Barrido completo**: 218 pantallas × 22 paletas, **0 hallazgos de lint**, **0 tintas sobre su propio color**,
  **0 píxeles GREY/MONO fuera de gris/neutro**, **4 148 362 medidas de alineación, 0 fuera por 1 px**.
- **Goldens**: 3 264 fotogramas idénticos tras re-basar; cambian a propósito los 48 de ABOUT/splash (el bump de
  versión) y los 12 de `edit_noise` (el dibujo nuevo).

No se modificó ninguna pantalla que ya era correcta sólo para cambiar su apariencia.

---

## 7. Lo que se construyó, se midió y NO se entregó

| intento | coste medido | resultado |
|---|---:|---|
| `graph_sync()` (ANALOG > SYNC: maestro/esclavo, resets, SUB) | **+704 B de XIP** | build en rojo por `reach`; se retiró y queda como pendiente con su precio |
| `graph_noise()` con `COLR` y `PEAK` | **+664 B** con perfil, +396 B sin perfil | no cabe; la versión entregada es la de 252 B |
| Gráfico ANALOG completo (dos osciladores, mezcla, barras) | **882 B** (medido en una fase anterior) | sigue fuera |
| QUANTUM FORMULA | 264 B de render, integración no medida | no se incorpora |

---

## 8. El release

`FELUCCA_VERSION` pasa a `v3.0.7`. El paquete, su manifiesto, el registro de build, el emulador, el portal,
`site/emulator` y `site/firmware/versions.json` se sincronizan con `tools/make_release.py --sync` y `--check`, y
`tools/coherence_check.py` debe quedar verde. El árbol se construye desde un commit limpio: el manifiesto no
puede decir «no sé qué código son estos bytes».

**Lo que no se puede afirmar aquí:** nada sobre la FM-1 física (pantalla, códec, POP, latencia, JEDEC, flash,
audio USB). La UI se midió en el render del host; el firmware se compiló con el toolchain real del objetivo. El
tag se empuja con `cloud_git`, que empuja ramas; si el remoto no acepta tags desde este host, la GitHub Release
se informa como bloqueada, nunca como publicada.

---

## 9. Pendientes que pasan a la fase siguiente, con su precio

1. **`COLR` y `PEAK` en la página NOISE**: +~140 B de XIP (medido por diferencia entre la versión de 396 B y la
   de 252 B); requiere liberar código antes.
2. **ANALOG > SYNC**: +704 B; idem.
3. **Gráfico ANALOG completo**: 882 B; idem.
4. **Cualquier motor nuevo** (VOSIM, RESONATOR, espectral, QUANTUM FORMULA): ≥ 1,7 KB de código y su RAM; hoy
   hay 20 B de holgura de llamada.
5. **La holgura de 20 B**: liberar código es el primer trabajo de la próxima fase; los candidatos medidos
   (`upf` 3 728 B y `gen_keep` 2 176 B en `.bss.ramdata`) no caben en `.bss` sin bajar su suelo de 4 096 B
   libres, y `.pool` no tiene sitio sin bajar el suyo de 8 192 B.

---

## 10. Fase 6/7 bis (v3.0.9): SYNC entra, y el precio de lo que queda fuera

La §9 pedía liberar bytes antes de añadir. Se hizo en dos frentes y con la medida delante:

| movimiento | bytes | efecto |
|---|---:|---|
| `cv_rowh` de `.bss` a `.pool` (lectura siempre tras `cv_rowv`) | 960 | `.bss` libre para `gen_keep` |
| `gen_keep` de `.bss.ramdata` a `.bss` (`main.c` ya la ponía a cero) | 2 176 | ventana RAM +2 144 B |
| `RAMTEXT` a `0x01C749EC / 0x1E14`, guarda `0x01C76800` inmóvil | — | `reach` 8 244 → **9 868 B** |

Con esa holgura entraron dos dibujos y se midió un tercero:

- **ANALOG > SYNC** (`graph_sync()`): osc 1 tenue, osc 2 reiniciado con cada ciclo del maestro (regla encendida)
  al ratio `(16 + DETUNE)·(16 + SYNC) >> 4`. Primer intento 704 B; reescrito con dos fases incrementales, ancho
  constante, sin SUB ni rótulo de ratio: **~268 B**. El SUB (120 B) y el ratio (52 B) se midieron y no entraron; la
  perilla SUB sigue moviendo el sonido y la página no finge dibujarla.
- **NOISE `COLR` + `PEAK`**: seis barras de color desde `P_E1` y el bulto de resonancia sobre el codo del SVF desde
  `P_E3`: **244 B**.
- **Gráfico ANALOG propio**: **588 B** medidos por diferencia de build. Con SYNC y NOISE dentro, la imagen quedaría
  en 2 522 B, bajo el suelo de publicación de 2 560: no entra. Queda como el primer pendiente con su precio.

Presupuesto final del paquete `v3.0.9`: XIP código **467 520 B**, constantes 108 884 B, imagen **581 196 B (3 110 B libres)**, `reach` **9 868 B**, RAM `.data+.bss` 93 644 B (4 660 libres),
POOL 9 056 B, LOWBUF 31 412 B, NOINIT en su suelo. `resources_test` 14/14 y `xip_gate` verde con la reserva; la
banda ideal de 4 096 B sigue fuera y el snapshot lleva la razón escrita.

Verificación de esta entrega: `ui_render` 219 pantallas × 22 paletas, 0 lint, 0 tintas sobre sí mismas, 0 píxeles
GREY/MONO fuera de su gris, **4 149 316 medidas de alineación, 0 desvíos**; `--env` 25 medidas (ATK 0, peor 2 px);
`--fxicons` y `--fxanim` verdes; nueva escena `edit_sync`; goldens de `edit_sync` y `edit_noise` re-basados, el
resto idéntico. La imagen `docs/img/fase6_7bis_pages.png` es el render del host de las dos páginas.

**Lo que no se afirma**: nada sobre la FM-1 física. Todo lo anterior es build AC791N y render x86.

---

## 11. Fase 8 (v3.0.10): las dos últimas páginas de motor y el ser fuera del binario

**Auditoría de páginas de motor** (estado real, no documentación): tenían dibujo propio ADDITIVE, ANALOG > SYNC,
LOFI, NOISE, PHASE, WHEEL, FM6, WAVETABLE y DRUM (colonia + SOUND). Caían en `graph_being` las páginas
`ANALOG > EDIT 1 / EDIT 2` y todas las de `VOICE (FORMANT)`; `CHARACTER` de ambos también.

**Lo entregado**

| página | dibujo | de dónde sale |
|---|---|---|
| ANALOG EDIT 1/2 | un ciclo de la onda de `WAVE` (SAW/SQR/TRI/SIN) + osc 2 a `DETUNE` | parámetros que la página muestra |
| VOICE EDIT 1/2 | tres formantes (342–3000 Hz) con ancho de `Q` y altura de `BREATH` | tabla de vocales de `eng_formant.c` vía `formant_show()` |
| CHARACTER (ambos) | osciloscopio del motor | el dibujo anterior era falso para esas perillas |

**Bytes**: `graph_being` 428 B + `bg_knob` 126 B dejan de enlazarse; las páginas cuestan ~590 B → neto +36 B.
Final: XIP 467 568 B, imagen 581 232 B (**3 074 B libres**: suelo 2 560, reserva 3 072), `reach` 9 820 B,
RAM 4 660 B, POOL 9 056 B, LOWBUF 31 412 B. `xip_gate`, `resources_test` 14/14.

**Pruebas ejecutadas (host x86, render + build AC791N)**: `ui_render` 219 pantallas × 22 paletas, 0 lint,
0 tintas sobre sí mismas, 0 GREY/MONO fuera de gris, **4 149 316 medidas de alineación, 0 desvíos**; `--env`
25 medidas (ATK 0, peor 2 px); `--fxicons`, `--fxanim`; `install_test`; los tres tests web; `target_budget`.
Goldens: `edit_analog`, `edit_char`, `edit_voice`, `edit_voice_char`, versión de ABOUT/splash.

**Pendiente, con su razón**: la pasada visual global (lenguaje HOME/FX-BUS en todas las secciones, sombras y
relieve), el popup de presets, el secuenciador y el suavizado de parámetros no entran en esta entrega. No es una
decisión estética: con 3 074 B de reserva y la banda ideal en 4 096 B, cualquier página nueva exige liberar
código muerto primero, y las tablas grandes (`AF_S_DATA` 8 920 B, `GENRE` 2 548 B) no caben comprimidas en POOL
sin bajar su suelo de 8 192 B. Queda como el trabajo siguiente, con los números delante.
