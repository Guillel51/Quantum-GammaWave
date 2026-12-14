# Fase 4 (2026-12-14): el pop de arranque, estado real y lo que sigue

## 1. El pop del FM-1 al encender: lo que el firmware ya hace

Se revisó la cadena completa, en este orden:

| Paso | Archivo | Qué hace |
|---|---|---|
| 1 | `main.c` `audio_boot_hold()` | El master queda a ganancia 0 y el DAC emite ceros exactos desde antes de arrancar el motor |
| 2 | `fm1_audio.h` `fm1_audio_init` | Alimenta ALNK0 con el buffer ya a cero, arranca el motor (`CON0 |= 0x800`) y **espera 25 ms sobre ceros**; sólo entonces abre la etapa de salida (`fm1__pc_out(6, 1)`) |
| 3 | `main.c` `audio_fade_in_settled()` | Tras el arranque del segundo núcleo (con interrupciones apagadas), mantiene 2 048 muestras (~46 ms) de cero exacto con la etapa **ya abierta**, y sólo después rampa de 0 a unidad en 1 200 muestras (~27 ms) |
| 4 | `audio.c` `audio_block` | La rampa va plegada en la ganancia de master de `fx.c` (`fx_boot_gain`), sin un paso extra por muestra |
| 5 | `tests/boot_silence_test.c` | Comprueba silencio mientras está retenido, la rampa, y que la rampa no introduce un escalón propio. Dice expresamente que **no** puede medir el golpe analógico |

Esta secuencia cierra las tres causas digitales que un pop de arranque suele tener: etapa abierta sobre un DAC sin
asentar, rampa gastada detrás de una etapa muda, y escalón de DC del propio motor.

**Lo que no se puede demostrar aquí.** Si el golpe que queda viene del transitorio del amplificador al habilitarse
(PC6), del sesgo del códec o de la secuencia de alimentación, sale por el altavoz sin pasar por ninguna muestra: no
hay señal digital que lo tape y el host no tiene micrófono ni osciloscopio. No lo doy por resuelto. Medirlo pide la
unidad física y una grabación del encendido; queda pendiente de validación física, como exige `AGENTS.md` §4.

**Lo que se descartó técnicamente:** alargar el mismo fade de 27 ms. No cambia nada si el escalón está en el
hardware, y retrasa la primera nota. También se descartó mover la apertura de PC6 después de la rampa: la etapa
abriría sobre señal, que es justo el caso que produce el pop.

## 2. Pendientes de las fases anteriores: estado real

| Pendiente | Estado real al empezar esta fase | Qué se hizo |
|---|---|---|
| `pages` rojo en cada push de versión | Causa raíz encontrada: faltaba el manifiesto de la versión nueva | **Corregido** y verificado en CI: `pages` **success** en `9a2b9012` |
| v3.4.28 nunca publicada | `release_due --strict` en rojo | `ship.py` publicó v3.4.29 en el árbol (`5eee72d4`), pero su cadena se canceló con los pushes siguientes |
| v3.4.29 sin etiqueta | Última release publicada: v3.4.27 | **Abierto**: la cadena de `9a2b9012` seguía con `host tests` en curso al cerrar |
| Ahorro de RAM | `track_t` denso y ordenado a mano, con una nota medida de +1 584 B de XIP si se mueve un campo | **No hecho**: sin recorte seguro identificado |
| Ahorro de XIP | Tres búsquedas distintas dieron 0 B recuperables | **Nada nuevo**: no se repite la búsqueda sin hipótesis nueva |
| FX: iconos y gráficos | Chorus ya bajado (v3.3.21, 2026-12-11, v3.4.25); Slicer con contraste corregido | **No rediseñado**: cada cambio de dibujo pide su ciclo de baseline en CI |
| `TODO`/`FIXME` en `firmware/src` | Búsqueda: **0** | Nada que resolver |

## 3. Recursos: lo medido, con su clase

Del ELF de CI de v3.4.28 (run `49243694284`, artefacto `ac791n-47ec29bb`):

- `.text` 574 428 B; funciones 468 698 B en 1 519 símbolos; constantes 84 190 B en 702.
- `.bss` 92 680 B; imagen 549 412 B de 584 306 B (34 894 B libres en el hueco de la aplicación).
- `.data+.bss` 87 632 B de 98 304 B (10 672 B libres).
- `POOL` 311 200 B, `LOWBUF` 29 144 B, `.ram_text` 3 792 B.

No hay número nuevo de v3.4.29 en este documento porque su `target build` no había terminado al cerrarlo, y no se
inventa un número que no se leyó.

## 4. Lo que queda abierto, con su paso concreto

1. **Publicar v3.4.29** cuando `host tests` de `9a2b9012` esté verde: `git tag -a v3.4.29 -m "..."` y empujar la
   etiqueta. `release.yml` compila el paquete y `tag and publish` crea la Release. No hace falta toolchain local.
2. **El pop físico**: grabar el encendido de la unidad y comparar con y sin PC6 retrasado. Sin esa grabación no hay
   conclusión posible.
3. **FX**: una pantalla por commit, con su baseline tomada del runner (`tools/ui_baseline.py fetch`).
4. **RAM**: sólo con una medición que lo justifique; `track_t` no se toca sin medir el coste en XIP.
