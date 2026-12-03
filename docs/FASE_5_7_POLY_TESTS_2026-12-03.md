# Fase 5/7, paso 3 — Pruebas de polifonía y pendientes heredados (2026-12-03)

## Lo que corre

`tests/poly_fase5_test.c`, enganchado en `tests/run_tests.sh`. Host x86-64, asignador y bloque de audio reales
(`voice.c` y `audio.c` a través de `tests/hostsim.c` + `mix_block`). **20 comprobaciones, 0 fallos.**

| Escenario | Qué se verifica |
|---|---|
| 12 notas simultáneas | suenan doce voces, ninguna denegada |
| 13 pedidas | el pool sigue en doce; ninguna nota duplicada ni colgando |
| acorde largo (8 notas, 200 bloques) | las ocho siguen sonando; libera limpio |
| seis pistas a la vez | el pool nunca pasa de doce y cada pista conserva sus notas |
| 50 repeticiones de la misma tecla | una sola voz, no cincuenta |
| notas sostenidas + tirada de 20 | el tope de doce se respeta |
| pedal de sustain | las teclas suben y el pool no guarda fantasmas |
| legato en MONO | una voz, la nota más nueva, sin cuelgue tras el release |
| secuencia rápida de 400 eventos | el tope se respeta en todo el recorrido |

## Cómo se decide que no hay nota colgada

No se mira el contador del monitor: se recorre `vpool` directamente. Tras cada escenario, *all notes off* en las
seis pistas y la liberación se corre hasta 20 000 bloques (~15 s a 44,1 kHz con bloques de 32); si el pool sigue
sonando, la prueba falla. Las voces en `stage 4` (ya apagándose) no cuentan para el tope de doce, porque el
asignador tampoco las cuenta.

## Pendientes heredados, revisados

- **Sostenuto (CC66) separado de sustain (CC64)**: el pedal de sustain está cubierto; sostenuto como estado propio
  todavía no existe como tal en el asignador. No afecta al tope ni a las pruebas de arriba.
- **NOTE OFF fuera de orden desde MIDI externo**: el camino interno está cubierto (releases y all-notes-off); el
  caso de un off que llega antes que su on por el puerto MIDI necesita el arnés de `midi_control.c`, que estas
  pruebas no incluyen.
- **Comparación de estrategias con material real**: el arnés de host produce `env_out = 0` en notas sintéticas, así
  que `quietest` empata y cae al orden de barrido. Medirla de verdad pide el emulador WASM muestreando salida, no
  este banco.

Ninguno de los tres bloquea lo entregado; quedan anotados para la próxima pasada.
