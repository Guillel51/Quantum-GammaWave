# FASE 4/4 — La familia del cuelgue de v3.6.0: qué separa la máscara del chip detenido

Fecha: 2026-12-28. Unidad física: v3.6.0 (captura del cuelgue, foto). Ninguna medida nueva de la unidad.

## 1. El registro de v3.6.0, campo por campo

```
CRASH v3.6.0   CAUSE WATCHDOG   VEC FFFFFFFF NO VECTOR   CORE 0 PAGE 0
LOOP 69916ms AUD+0 TOGETHER   PC 00000000 N/A   RETS 00000000   SP 00000000
ID 0C000C2E WATCHDOG   STK 0 ENG 0 AUD 20   GR 0 H0 L0   EMU 0000000E DBG 00000000   C1 00 PK 00
```

- `VEC FFFFFFFF`: es un cuelgue, no una excepción. No hay vector, no hay PC.
- `LOOP 69916`: uptime del último latido del bucle; no es un plazo.
- `EMU 0x0E` = 14 ticks a 10 kHz = **1,4 ms** entre el último latido y la parada. El tic no sobrevivió al bucle.
- `DBG 00000000` = `fm1_c1_beat`. Hasta v3.6.5 vivía en `.bss`, que crt0 borra antes de que el arranque lea el
  registro: **cero garantizado, no una lectura**. Este campo no dice nada de core 1 en v3.6.0.
- Sin marcas: `/IRQ` se entregó en v3.6.6.

## 2. Qué separa la máscara del chip detenido

Hay tres testigos y cada uno mide una cosa distinta:

| testigo | de dónde sale | qué prueba |
|---|---|---|
| `/IRQ` | `fm1_cr_marks`; el arranque lo sube del contador `fm1_irq_depth`, que sobrevive en `.noinit` | la máscara estaba puesta cuando el run murió. No depende de ningún reloj |
| `emu` | ticks de 10 kHz desde el último latido del bucle | si el tic sobrevivió al bucle. `>= 1000` (100 ms, `CR_HANG_CLOCK_ALIVE`) ⇒ las interrupciones se seguían tomando ⇒ lo que paró fue el bucle |
| `dbg` | contador de pasadas de core 1 (`fm1_c1_beat`, `.noinit` desde v3.6.5) | core 1 no toma la máscara de core 0 ni lee sus relojes: si su beat avanzó con el tic quieto, el silicio estaba vivo y core 0 no |

**Por qué el tic solo no alcanza.** Si la máscara quedó puesta, TIMER5 tampoco corre, así que `emu` se queda por
debajo de la línea de 100 ms igual que si el chip dejara de tomar todo. La máscara y el chip detenido son
indistinguibles por el tic. Lo que los separa es **`/IRQ`** (la marca directa) y, cuando no hay marca, **el beat de
core 1**: un beat que avanzó prueba que el silicio vivía; un beat quieto con el tic muerto prueba que no.

## 3. La regla, implementada

`cr_family()` en `firmware/src/crash_info.h`, probada en `tests/hang_family_test.c` (12 comprobaciones, verde en host):

| `/IRQ` | `emu` vs 100 ms | `dbg` | lectura |
|---|---|---|---|
| puesto | cualquiera | cualquiera | **MÁSCARA** (`CR_FAM_MASK`): no es un chip detenido; es una sección de máscara que no cerró |
| ausente | `< 1000` | 0 | **CHIP DETENIDO** (`CR_FAM_CHIP`): tic muerto y core 1 quieto |
| ausente | `< 1000` | ≠ 0 | core 0 paró, core 1 vivo (`CR_STOP_CORE1_ONLY`), no es chip detenido |
| ausente | `>= 1000` | cualquiera | paró el bucle o el audio (`CR_STOP_LOOP_SPIN` / `CR_STOP_AUDIO_DEAD`), no la máscara |
| vector ≠ FFFFFFFF | — | — | no es de esta familia: es una excepción |

## 4. Veredicto sobre el registro de v3.6.0

Con la regla aplicada al registro tal como v3.6.0 lo escribió (sin marca, `emu = 14`, `dbg = 0`), la respuesta es
**CHIP DETENIDO**. Y **no se puede afirmar**: el `dbg = 0` de v3.6.0 es un defecto conocido (`.bss`), no una lectura, y
sin marca no hay segunda fuente. La familia de ese cuelgue sigue **PARCIAL / NO DEMOSTRADA** hasta una captura de una
unidad con v3.6.6 o posterior, que es la primera que puede escribir `/IRQ` y un beat real. Esa es la respuesta honesta
y es exactamente lo que el test 8 de `hang_family_test.c` deja escrito.

## 5. Qué falta, y su coste

- La página roja todavía no imprime la familia: `cr_family()` está en el árbol y la usa el test, pero hoy el
  compilador la descarta (**0 B** de imagen). Llevarla a `ui_dxb_crash.c` cuesta bytes en `ui (la resto)`, que tiene
  54 B libres, y el módulo `core + unattributed` ya está +74 B sobre su cap. Entra cuando se pague ese cap.
- Separar la familia en la unidad exige una captura con v3.6.6 o posterior.

## 6. Los 334 B de XIP: estado

No están liberados. Medido, del ELF AC791N de `29097e1d` con `tools/xip_audit.py --diff` contra el snapshot:

| símbolo | antes | después |
|---|---:|---:|
| `gen_confirm_frame` | 5 936 | 5 886 (−50) |
| `fm1_cstart` | 578 | 602 (+24) |
| `graph_fx` | 2 022 | 2 024 (+2) |
| `graph_project_used` | 40 | 42 (+2) |
| `.text` | 578 100 | 578 148 (+48) |
| XIP libre | 3 762 | 3 362 |

Las vías baratas ya están medidas y dan cero: recompresión del blob LZ4 (0 B), fusión de funciones duplicadas
(0 B), ventanas de constantes duplicadas (0 B), cadenas duplicadas (0 B). Mover código a `.ram_text` no es una vía
para este fin: el build rechaza las llamadas de código RAM hacia XIP, así que solo sirven funciones autocontenidas.
Lo que queda es reescribir `ui_input_frame` (19 730 B) o `draw_columns` (10 762 B), y eso necesita el ELF de CI en
cada paso: no se hizo en este turno.
