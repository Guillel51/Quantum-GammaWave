# REVISIÓN CRÍTICA DE LA CAMPAÑA DEL WATCHDOG (2026-12-27)

Pregunta: ¿la investigación va por el camino correcto, o hay una alternativa más simple y de mayor impacto?
¿Conviene seguir con el registro de cuelgue o atacar primero el estado de reposo del loop?

## 1. Lo que los registros ya dicen, leídos otra vez

Tres capturas de `artifacts/forensics/v3.5.100-watchdog/` (0x14, v3.5.100, unidad física):

| Campo | Valor en las tres | Qué implica |
|---|---|---|
| `vec` | `0xFFFFFFFF` | el watchdog, no una excepción: no hay vector tomado |
| `stage` | **5** (DRAW) | el último pan escrito antes de pararse: `ui_draw()` ya empezó |
| `page`, `gx` | **0 y 0** | el registro **no** llegó a nombrar página ni grafo: esos dos campos se escriben en otros caminos, no al entrar al dibujo |
| `etm[1]`, `etm[2]` | mitades iguales (AUD+0/+1) | **el audio se paró con el loop**: no hubo vueltas de audio después |
| `etm[3]` | 0 | el reset no llegó dentro de la ISR de audio |
| `early` | `1`, `1`, `0xFFFFFFFF` | el registro anterior fue una falta (2 de 3) o el cuelgue anterior (1 de 3) |
| `etm[0]` (uptime del último latido) | 176 984 / 176 565 / 169 165 ms | el loop vivió **~170 s** antes de pararse |
| `uptime_ms` (frames del run) | 8 276 / 8 256 / 7 898 | ~48 fps, y **~8 200 frames**: la parada no es aleatoria, cae siempre en la misma ventana |

La consecuencia que la campaña no había puesto en primer plano: **el audio parado con el loop descarta la familia
"spin del loop con interrupciones abiertas"**. Si el loop girara en un bucle con IRQ abiertas, la ISR de TIMER5
seguiría entregando bloques y `etm[2]` crecería en cientos de mitades. Creció en 0 o 1. Es decir: el CPU dejó de
atender interrupciones, o se quedó en una sección con las interrupciones cerradas, o se detuvo del todo.

## 2. Alternativas que no se consideraron y su costo

**A. La unidad nunca se midió sin el observador.** Todas las series (Fase 3: 6 cuelgues en 12 min; Fase 6: 36 en
70 min) se tomaron con el PC conectado y sondeando por SysEx. Nadie dejó el FM-1 encendido y aislado. Si el cuelgue
necesita del host —un mensaje cada 30 s que entra por la ISR de USB/MIDI—, la causa está en el camino de recepción,
no en el dibujo, y toda la instrumentación del registro apunta al lado equivocado. **Costo: cero firmware, 2 h de
reloj de pared y leer el `count` al final.** Es la prueba de mayor poder discriminatorio que existe hoy.

**B. El tiempo hasta el cuelgue es casi constante (~170 s, ~8 200 frames).** Eso describe una acumulación lenta, no
un temporizador: los timers del firmware ya se descartaron (ninguno tiene periodo de 84–177 s). Una acumulación
típica es un contador que crece y se usa como índice o como fase, o una estructura que se llena. **Costo: cero**,
es una búsqueda en el código de contadores por frame; y se contrasta con B sin el observador: si con el host
conectado el cuelgue llega a los 170 s y sin host no llega, la acumulación es del camino de entrada.

**C. Subdividir el pan 5 no cuesta bytes si se usan los campos que ya viajan.** `page` y `gx` están en el registro
y valen 0: no porque no haya página, sino porque se escriben en otros caminos. Escribirlos al **entrar** a
`ui_draw()` cuesta uno o dos stores en `main.c` (`core` tiene 26 B libres) y responde "¿qué página y qué grafo
estaban dibujándose?" sin tocar la ventana `ui`, que no tiene lugar.

## 3. Veredicto

**AJUSTAR el rumbo. No descartarlo, y no seguir como estaba.**

- **Mantener**: el registro de cuelgue (entra y cuesta 0 B), los dos testigos `emu`/`dbg`, `fm1_crash_t` en 96 B,
  las correcciones de esperas acotadas y de regiones con IRQ cerrada, y `tools/fm1_soak.py`. Todo eso ya está y
  sirve.
- **Ajustar**: dejar de pagar bytes por el clasificador. Con estos registros el clasificador va a responder
  `CPU GONE` o `CORE 1 ONLY` —una etiqueta para un hecho que los datos ya muestran— y no agrega información nueva.
  El esfuerzo escaso (26 B en `core`, 2 B en `ui`, 48 B en NOINIT) rinde más en **A**, **B** y **C**.
- **Descartar**: la hipótesis "spin del loop con IRQ abiertas" como familia principal (los datos la contradicen), y
  cualquier plan que consista en mover topes para hacer entrar más diagnóstico.

## 4. Orden propuesto para la próxima sesión

1. **Sin observador** (A): FM-1 encendido y aislado 2 h; después, una lectura de 0x14. Comparar `count` con la serie
   con host. Es una acción del propietario: no se escribe ni se instala nada.
2. **Con host pero sin sondeo** (A2): cable conectado, ningún programa hablando MIDI, 2 h. Separa "host presente" de
   "host hablando".
3. **C** (dos stores en `main.c`): `page` y `gx` al entrar al dibujo, y una pasada nueva de reposo de 20 min para
   tener la página con nombre en el registro.
4. Sólo si 1 y 2 siguen colgando: volver al registro y a la subdivisión del pan 5, ya con la atribución resuelta por
   la vía de `docs/FASE1_UI_BYTES.md` §3 (mover una función definida en `gfx.c`/`icons.c`/`lcd.c` a un módulo con
   margen).

Nada de esto se presentó como medido: A, A2 y el paso 4 son pruebas pendientes, y los números de §1 son lecturas
de la unidad física.
