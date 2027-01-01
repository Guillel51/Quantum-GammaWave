# P0 — PC repetido `0x0207330C` (v3.6.30 / v3.6.31)

Fecha: 2026-12-31.

Clase de evidencia de este informe: **[ELF/HOST] lectura de los ELF/MAP/DIS exactos archivados y de los
fuentes**; **[CI]** donde se cita un workflow; **no hay medición física**: la FM-1 no se flasheó ni se
probó. El comportamiento en hardware de cualquier hipótesis de este documento no está declarado.

## 1. Capturas literales

v3.6.31 — página 1:

```text
CRASH v3.6.31
CAUSE PC OUT OF RANGE
VEC 00000001 CPU EXCEPTION
CORE 0 PAGE 31
PC 0207330C XIP*
RETS 02013FE2
SP 01C799E4
ID 408B5A6F POWER-ON
STK 1312 ENG 0 AUD 135
GR 28 H 100 L0
EMU 00000000 DBG 00001000
C1 00 PK 7D ISR
```

v3.6.31 — página 2:

```text
TR 020591BE
TR 0201450E
TR 0205EF4E
TR 0207331B
PV -1281927496 C4135BBC
```

v3.6.30 — página 1:

```text
CAUSE PC OUT OF RANGE
VEC 00000001 CPU EXCEPTION
CORE 0 PAGE 3
PC 0207330C XIP*
RETS 02000388
SP 01C799F8
ID 43BB61CF WATCHDOG
STK 1240 ENG 0 AUD 0
GR 2 H 100 L0
EMU 00000000 DBG 00001000
C1 00 PK 4E
```

Página 2 de v3.6.30 (del informe de fase 1):

```text
TR 0201450E
TR 0205EF4E
TR 02000736
TR 02000738
```

No se corrigió ni se reinterpretó ningún campo de las transcripciones.

## 2. ELF/MAP exactos comparados

| Versión | Commit del firmware | Artefacto / ELF | SHA-256 del ELF |
|---|---|---|---|
| v3.6.30 | `8a0b4bfb` | `artifacts/forensics/v3.6.30/felucca.elf` (run 52987442898) | `60efe6bcb930bebb32ba1e64e082c4345772c30bc177c6b777beeb7d2e4012a9` |
| v3.6.31 | `d098a8cd` | `build/measure_3631/felucca.elf` (manifest `d098a8cd`, versión `v3.6.31`) | `69ff66fb19bb37e3218f656ea6ea9902b171f7827e9212090b5eb15ce56bd1c3` |

Las cinco direcciones de código de estas capturas tienen **la misma dirección y los mismos bytes** en los dos
ELF (el layout de `.text` no cambió en esas funciones):

| Símbolo | Dirección | Tamaño | v3.6.30 | v3.6.31 |
|---|---:|---:|---|---|
| `isr_timer5` | `0x0207330A` | `0x10` | igual | igual |
| `isr_alnk0` | `0x0207331A` | `0x10` | igual | igual |
| `_ecode` | `0x0207332C` | — | igual | igual |
| `_etext` | `0x0208CFB8` | — | igual | igual |
| `fm1_lcd_wait` | `0x02000330` | `0x42` | igual | igual |
| `lcd_sync` | `0x02000372` | `0x28` | igual | igual |
| `cv_begin` | `0x020006E2` | `0x66` | igual | igual |
| `fm1_ticks` | `0x02001B76` | `0x0A` | igual | igual |
| `fm1_alnk0_irq` | `0x02013FCA` | `0x226` | igual | igual |
| `draw_graph` | `0x02058FD8` | `0x1566` | igual | igual |

Ventana de `PC_LIMIT0` de la guarda: `[0x02000120, 0x0208CFB8)`; `PC_LIMIT1` (RAMTEXT):
`[_rt_start=0x01C75490, _hot_end=0x01C763D0)` en el ELF de v3.6.31.

## 3. PC `0x0207330C`: símbolo, instrucción y validez

`0x0207330C = isr_timer5 + 0x02`, dentro de `.text.isr_timer5`, en el wrapper de la ISR TIMER5
(`firmware/hal/fm1_isr.S`). Desensamblado exacto (idéntico en ambos ELF):

```text
207330a:  e9 04        [--sp] = {psr, rets, reti}
207330c:  60 04        [--sp] = {r3-r0}
207330e:  bd ea 54 1a  call -379736 <fm1_timer5_irq : 20167ba>
2073312:  40 04        {r3-r0} = [sp++]
2073314:  a9 04        {psr, rets, reti} = [sp++]
2073316:  20 00        csync
2073318:  81 00        rti
```

- Es una instrucción válida, alineada a 2 B, en el **interior** de `isr_timer5` (`+0x2`), no el inicio ni el
  final. La siguiente instrucción es el `call fm1_timer5_irq` (`0x020167BA`).
- `0x0207330C` está dentro de `.text` (`< _ecode 0x0207332C`) y dentro de `PC_LIMIT0`. El valor visible
  `XIP*` corresponde al crudo `0x0287330C` con `CR_PC_FLAG` (`0x00800000`); `cr_pc_norm()` lo quita para
  mostrar la dirección. La semántica física de ese bit 23 no está documentada aquí; no se usa como prueba.
- No es ALNK0: `isr_alnk0` empieza 14 B más arriba, en `0x0207331A`.
- No hay evidencia de retorno/puntero corrupto en el marco: `EMU=0`, `DBG=0x1000` (solo bit 12 de core 0,
  PC-limit), `SP` dentro de la pila de usuario, `GR` coherente. La captura no conserva `rete`/`retx` en FULL.

**Hecho demostrado por la captura v3.6.31:** el campo `ISR` se imprime desde
`cr_ic_in(c->icfg)` (bit 31 del paquete `fm1_dbg_pack()`), que es `felucca_dbg.in_audio`. Ese byte lo pone
`fm1_alnk0_irq` al entrar (`firmware/src/audio.c:307`) y lo baja al salir (línea 360). `ISR` en la foto
demuestra que la excepción llegó con `fm1_alnk0_irq` activo. El `RETS` de v3.6.31 lo confirma (abajo).

## 4. RETS: dos contextos distintos, misma entrada de TIMER5

### v3.6.31 — `RETS 0x02013FE2`

`0x02013FE2 = fm1_alnk0_irq + 0x18` (función `0x02013FCA..0x020141F0`). Instrucción anterior:

```text
2013fde:  bf ea ca 6d  call -74860 <fm1_ticks : 2001b76>
2013fe2:  07 16        r7 = r0
```

Es el retorno del `call fm1_ticks` dentro de `fm1_alnk0_irq`, después de escribir
`felucca_dbg.in_audio = 1` (`2013fd4: [r4+16] = 0x1`). El cuerpo de `fm1_alnk0_irq` llama después a
`mix_block`, `click_render`, `shed_check` y `audio_diag`. No hay llamadas indirectas en su cuerpo.

Lectura: la excepción interrumpió con ALNK0 activo y TIMER5 anidado (prioridad 4 sobre 3). `RETS` es el
retorno pendiente de `fm1_alnk0_irq`; el PC del marco es la entrada de `isr_timer5`.

### v3.6.30 — `RETS 0x02000388`

`0x02000388 = lcd_sync + 0x16` (función `0x02000372..0x0200039A`). Instrucción anterior:

```text
2000384:  bf ea d4 ff  call -88 <fm1_lcd_wait : 2000330>
2000388:  c0 ff 80 00 05 00  r0 = ...
```

Es el retorno del `call fm1_lcd_wait` en `lcd_sync`; `lcd_sync` no restaura `RETS` en su epílogo, así que el
valor viejo queda visible. La traza TR2/TR3 (`0x02000736/0x02000738`) son dos instrucciones del bucle de
llenado de `cv_buf` de `cv_begin`; la fase 1 de v3.6.30 ya demostró que esa ruta es benigna y acotada
(`cv_buf` termina dentro de `.pool`).

### Convergencia

Los dos caminos son distintos (tarea de dibujo/LCD en v3.6.30; interior de `fm1_alnk0_irq` en v3.6.31) y
convergen en el **mismo `PC = isr_timer5+2`**. Por tanto, la coincidencia no demuestra una causa idéntica de
los dos incidentes; sí demuestra que el fallo se reproduce en la **misma entrada de TIMER5** con contextos
interrumpidos diferentes, en dos compilaciones cuyo código de esas funciones es idéntico.

## 5. Direcciones TR (v3.6.31)

| TR | Dirección | Símbolo / offset | Instrucción / lectura |
|---|---:|---|---|
| TR0 | `0x020591BE` | `draw_graph+0x1E6` | retorno de `call cv_begin` (`20591ba`); `44 e0 00 01 r4 = 256` |
| TR1 | `0x0201450E` | `ui_say+0x2C` | retorno de `call str_cpy` (`201450a`); `48 28 r0 = 40` |
| TR2 | `0x0205EF4E` | `fm1_main+0x3E1C` (`.GJTIE1446_0_0_+0x1876`) | retorno de `call draw_graph` (`205ef4a`), precedido de `call draw_columns`; `d0 ec 60 07 r0 = [r6+112]` |
| TR3 | `0x0207331B` | `isr_alnk0+1` | **byte impar, no es frontera de instrucción**: `isr_alnk0` empieza en `0x0207331A` con `e9 04` (instrucción de 2 B); `0x0207331B` es el segundo byte de esa instrucción |

TR0..TR2 son direcciones de retorno de llamadas de la ruta de dibujo/UI (`fm1_main -> draw_graph ->
cv_begin`; `ui_say -> str_cpy`). TR3 no se puede tratar como una dirección ejecutable: está 1 B después de
`isr_alnk0`. Puede ser el bit 0 de un marcador de traza o una lectura/transcripción imprecisa; no hay
documentación que fije el formato del último `ETM_PC` ni el orden temporal exacto de `etm[0..3]`. No se
atribuye significado a TR3 ni se usa para culpar a `isr_alnk0`. Lo demostrado: TR no contiene ninguna
dirección fuera de XIP ni un puntero de datos; TR3 no coincide con el PC `0x0207330C` (está 15 B después y
pertenece al wrapper de ALNK0, no a TIMER5).

## 6. PV / segundo valor: formato y origen

Código que imprime la fila (`firmware/src/ui_dxb_crash.c`):

```c
if (fm1_cr_prev[0]) {
    d = af(b, "PV ", fm1_cr_prev[0], CR_DEC);
    af(d, " ", fm1_cr_prev[1], CR_HEX);
    crl(b);
}
```

- `fm1_cr_prev` es un array de tres `uint32_t` en `.noinit` (`firmware/hal/fm1_crash.h`:
  `[0]` count, `[1]` pc, `[2]` rets). No existe un campo `CA`: el segundo número de la fila es
  `fm1_cr_prev[1]` impreso en hexadecimal crudo.
- El primer número se imprime con `api()` -> `fmt_int(int32_t)`, **decimal con signo**. Por eso
  `-1281927496` es el mismo patrón que `0xB39756B8` sin signo. No es un puntero ni una dirección.
- `C4135BBC` es el valor crudo de `fm1_cr_prev[1]`; no está en XIP (`0x02000000..`) ni en RAM
  (`0x01C00000..`), no es checksum demostrado ni dirección de código.
- **Este boot no escribió `fm1_cr_prev`.** La captura tiene `ID ... POWER-ON`; la rama de `main.c` que
  copia el incidente anterior a `fm1_cr_prev` solo corre si
  `((p3_rst & CR_RST_AMBIENT) || (cr_marks & FM1_CR_STALL)) && boots > 1`. Al no correr, `PV` muestra el
  contenido viejo/aleatorio de `.noinit`, no el incidente actual ni necesariamente uno válido. La fase 1 de
  v3.6.30 llegó a la misma conclusión para el `RETS` distinto: no se puede usar `PV` como prueba de
  corrupción de memoria ni como incidente de este arranque.
- El formato de `PV` es el ya documentado y probado en `tests/crash_diag_matrix_test.py` (caso 11).

## 7. Auditoría de la captura

Lo que la captura conserva bien (bloque RAM, antes de usar flash): `pc=f[16]`, `rets=f[25]`,
`usp=f[22]`, `psr=f[20]`, `emu`, `dbg`, `core`, `page`, `gx`, `reset`, `marks` y `nested`. En PART conserva
además `icfg` crudo (`SFC_CON` en el fallo), `etm[1]=rete`, `etm[2]=retx` y el centinela `STKT`.

Defecto de diagnóstico encontrado y corregido en esta fase: en **FULL**, el tail XIP reemplaza
`fm1_crash.icfg` por `fm1_dbg_pack()` y los cuatro `etm` por `FM1_ETM_PC(0..3)`. Así se perdían justo el
`SFC_CON` crudo del fallo y `rete/retx` de las capturas completas (las dos que nos ocupan). `fm1_cr_prev`
tampoco se actualiza en un fallo normal, por lo que `PV` puede ser basura de `.noinit`.

## 8. Causas investigadas y estado

- **Ventana flash sin máscara (H1 histórica, caso v3.5.5):** se revisaron todos los puntos de entrada al
  SFC (`fl_*_ram`, `FL_FAR`) y sus envoltorios. `fl_enter`/`fl_exit` son los únicos que escriben `SFC_CON`;
  `ota_jedec`, `st_read`, `st_erase`, `fl_read`, `fl_write` y `persist_boot` enmascaran con
  `irq_save`/`irq_restore`; `xip_off_test.py` y `flash_marks_test.py` verifican la regla. No se encontró una
  llamada sin máscara en el árbol actual. **No demostrado** que no exista una ventana hardware/SFC no
  cubierta por el software.
- **SFC ocupado (bit 31) en el instante del fallo / refill de caché XIP:** compatible con la forma
  `isr_timer5+2` y con el histórico, pero en v3.6.31 FULL el valor crudo se había perdido. **No demostrado**;
  es lo primero que capturará la instrumentación nueva (`SF`).
- **Corrupción de `PC_LIMIT0/1` o del debug unit:** no hay escritura de runtime fuera de
  `fm1_guard_enable`/`fm1_guard_pc_open`; no se observa en el ELF ni en las capturas una causa para ello.
  **No demostrado**; la instrumentación nueva guarda los dos límites de `PC_LIMIT0` (la ventana XIP), en
  pantalla y en `.noinit`. `PC_LIMIT1` no se copia: sus dos stores dejaron `core + unattributed` 6 B sobre
  el cap de 47 360 B (run 53057566875); no se movió el cap.
- **Retorno/pila/puntero corrupto en ALNK0/mix_block:** `EMU=0`, `SP` dentro de `_ustack`, `FETCH` no
  apunta a un retorno; `fm1_alnk0_irq` no tiene llamadas indirectas en su cuerpo. No hay evidencia de
  corrupción de pila en las dos capturas. **No demostrado**.
- **DRUM-X / multipista / motores / FX:** el PC está en el wrapper XIP de TIMER5, no en un render de voz, y
  no hay llamadas a flash dentro de `mix_block` ni de `fm1_alnk0_irq`; las lecturas de banco FM6
  (`fm6_vbank.c`) ocurren en `fm6_poll`/UI, no en el ISR. No hay evidencia que conecte DRUM-X o el número de
  partes con este fallo. **No demostrado** y no se atribuye.
- **Página (`PAGE 31` vs `PAGE 3`):** es la página UI que dibuja `felucca_dbg.page`; no es página flash y
  no identifica la causa. No se usa para culpar a una pantalla.

**Conclusión de causa raíz: no demostrada con las capturas disponibles.** Lo demostrado es la localización
(`isr_timer5+2`, entrada del wrapper TIMER5, con contextos distintos y mismo ELF en esas funciones) y que la
captura FULL no conservaba los campos necesarios para decidir entre SFC ocupado/apagado y PC fuera de
límite. No se declara resuelto ni se oculta el crash; no se tocaron vector, prioridades, masks, guardas ni
presupuestos.

## 9. Cambio realizado (instrumentación persistente mínima)

1. **Estructura compacta `fm1_fc_t` (28 B) en `.noinit`** (`firmware/hal/fm1_crash.h`):
   `sfc` (SFC_CON crudo del fallo, tomado de `icfg` antes de que el tail lo pise), `rete`, `retx`,
   `lim0l/lim0h` (límites de `PC_LIMIT0`, la ventana XIP), `count` y `magic` (`FFC1` escrito al final).
   No amplía `fm1_crash_t` (sigue afirmado en 96 B) ni toca el protocolo `0x14`. El primer intento con
   `PC_LIMIT1` (36 B) falló el gate AC791N: `core + unattributed` 47 366 de 47 360 B (run 53057566875).
2. **El tail XIP copia esos campos antes de reemplazar `icfg`/`etm`**
   (`firmware/hal/fm1_irq.h`, `fm1_fault_tail`). No se añadió código al bloque RAM del fallo, así que
   `RAMTEXT`/reach no cambian. Si el tail no corre (PART), el registro conserva el comportamiento anterior
   (`icfg` crudo, `etm[1..2]`, `STKT`).
3. **Página 2 del crash** (`firmware/src/ui_dxb_crash.c`) muestra 5 filas nuevas solo si
   `fm1_fc.magic == FM1_FC_MAGIC && fm1_fc.count == c->count`:
   `SF` (SFC_CON), `RX` (retx), `RE` (rete), `L0` (PC_LIMIT0_L), `L1` (PC_LIMIT0_H). La página 2 no entra
   en el barrido de píxeles (`ui_pixels.txt`), y las filas caben dentro de 240×240.
4. **Presupuesto declarado** (`.github/workflows/target.yml`): `--allow-growth NOINIT=28` por la estructura
   nueva; no se mueve ningún cap, piso, reserva ni límite.

Recursos medidos antes del cambio (ELF v3.6.31, `build/measure_3631/felucca.map`): NOINIT ventana
15 696 B, usado 11 812 B, libre 3 884 B; RAMTEXT libre 1 072 B (piso 1 024 B, no se toca); XIP libre
~4 2xx B; RAM libre 11 5xx B; POOL libre 12 480 B; LOWBUF libre 6 436 B. Medido en el build AC791N del
run 53057566875 (código con `fm1_fc_t` de 36 B, con `PC_LIMIT1`): NOINIT 11 848 de 15 696 L (3 848
libres), XIP imagen 580 312 B (3 994 libres), RAM 11 552 libres, POOL 12 492 libres, LOWBUF 6 436
libres, RAMTEXT reach 8 328 (piso 8 192); solo falló `core + unattributed` 47 366 / 47 360 B.

**Medido en el build AC791N del run 53058480606 (commit `19f70aa8`, código final de 28 B):

| Ventana / módulo | Usado | Límite | Libre |
|---|---:|---:|---:|
| NOINIT | 11 840 | 15 696 | 3 856 (−28 contra baseline, autorizado 28) |
| XIP (app) | 580 296 | 584 306 | 4 010 |
| RAMTEXT (+ reach 8 336) | 3 904 | 10 416 | 6 512 |
| `.data+.bss` | 86 752 | 98 304 | 11 552 |
| POOL | 308 020 | 320 512 | 12 492 |
| LOWBUF | 26 332 | 32 768 | 6 436 |
| `core + unattributed` | 47 356 | 47 360 | 4 |
| `graph (the pages)` | 120 040 | 120 064 | 24 |
| `ui (the rest)` | 133 326 | 133 376 | 50 |

`margin_gate`: 0 fallos, 0 ventanas justas, 0 trasvases; `resource_map`: todas las ventanas sobre su piso.
Desensamblado exacto de la copia en `fm1_fault_tail` (`build/measure_new/felucca.dis`, `2001c1e..2001c4a`):
`r7 = &fm1_fc (0x01C7C0D4)`; `[r7+] = {r2, r1}` (sfc, rete); `[r7+8] = r3` (retx); `r1 = PC_LIMIT0_H`
(`0x1EEE380`) -> `[r7+12]`; `r1 = PC_LIMIT0_L` (`0x1EEE384`) -> `[r7+16]`; `[r7+20] = count`;
`r0 = 0x31434646` -> `[r7+24] = magic`; despues `call fm1_dbg_pack` y `[r6+36] = r0` (pisado de `icfg`
despues de la copia). `fm1_fc` queda en `.noinit` en `0x01C7C0D4`, 28 B.

`tests/xip_snapshot.json` se rebaso con ese ELF (run 53059482017): `.text` 577 396 B (+188),
`.noinit` 11 840 B (+28), `.data` 876 B, `.bss` 85 856 B, `.pool` 308 020 B, `.lowbuf` 26 332 B,
`.ram_text` 3 732 B, `.c1_stacks` 7 180 B. XIP libre 4 010 B: sobre el piso 2 304 B, 86 B bajo el
ideal 4 096 B; aceptado con motivo en el snapshot (`accepted_below_ideal`), sin bajar pisos ni caps.

## 10. Tests nuevos/actualizados

- `tests/crash_part_ctx_source_test.py`: verifica el tamaño 28 B en `.noinit`, que el tail copia
  `icfg`/`etm[1]`/`etm[2]` y límites **antes** de pisarlos, la magia escrita al final, y que la página 2
  solo imprime `SF/RX/RE/L0/L1` con magia y `count` coincidentes.
- Tests host ejecutados en este árbol `[HOST]`, todos verdes:
  `crash_part_ctx_source_test.py`, `crash_stability_test.py`, `irq_guard_test.py`, `xip_off_test.py`,
  `render_flash_test.py`, `p0_v3630_sequence_test.py`, `crash_part_ctx_test`, `crash_report_test`,
  `crash_part_test`.
- Pendiente de CI: build AC791N, emulador, WASM, host completo y coherencia; no se afirma verde hasta verlo.

## 11. Evidencia antes/después para el próximo incidente

- **Antes (v3.6.31, FULL):** `icfg` = paquete (`C1 00 PK 7D ISR`), `etm` = traza (`TR ...`); el `SFC_CON`
  crudo y `rete/retx` ya no estaban en el registro. `PV` podía ser basura de `.noinit`.
- **Después (próximo build):** si es FULL, la página 2 añade `SF <SFC_CON crudo>`, `RX <retx>`,
  `RE <rete>`, `L0 <PC_LIMIT0_L>`, `L1 <PC_LIMIT0_H>`. Lectura (estos dos límites son la ventana XIP):
  - `SF = 0` -> XIP apagado en el fallo (ventana flash abierta sin máscara o equivalente);
  - `SF` con bit 31 = 1 -> parte ocupada (refill/cache/busy) en el fallo, XIP encendido;
  - `SF` positivo con bit 31 = 0 -> XIP encendido e idle: el PC-limit no se explica por SFC ocupado;
    mirar `RX/RE/L0/L1` y la traza.
  Si es PART, el registro conserva el camino anterior (`icfg` crudo, `etm[1..2]`, `STKT`).
- No se declara que el crash esté resuelto: el próximo incidente debe capturarse con estas filas y
  compararse contra el ELF exacto de su build.

## 12. Riesgos restantes

1. **Sin validación física:** no se flasheó la FM-1; ninguna afirmación sobre el hardware está medida.
2. La causa física del rechazo de fetch en `isr_timer5+2` (SFC ocupado/refill, ventana no cubierta, u otra)
   sigue sin demostrar; la instrumentación solo la hará observable.
3. La página 2 no está en el barrido de píxeles; su layout nuevo se comprobó por cálculo de filas y el
   render de página 1 no cambia, pero no se vio en una foto de hardware.
4. El orden exacto y el posible bit 0 de `FM1_ETM_PC(3)` / `TR3=0x0207331B` siguen sin documentación
   oficial; no se usan como prueba.
5. `PV` puede seguir mostrando un valor viejo de `.noinit` en un arranque POWER-ON sin rama ambiental; no
   debe leerse como incidente actual.
6. Los límites `PC_LIMIT0` se leen en el tail (después de la espera acotada de SFC busy); si el tail no
   corre, no se capturan en `fm1_fc` (PART ya aporta `SFC_CON` crudo). Un cambio de límites entre el fallo
   y el tail no está observado, pero no está imposibilitado por diseño. `PC_LIMIT1` (RAMTEXT) no se copia
   por el cap de `core + unattributed`; si el próximo incidente lo necesita, se libera espacio antes.
