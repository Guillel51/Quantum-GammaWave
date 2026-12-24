# Reinicio sin pantalla de crasheo: la causa que faltaba (2026-12-24)

Clase de evidencia: `[HOST]` (compilado y pasado en este equipo con clang 23: `crash_report_test`,
`crash_stability_test`, `crash_page2_test`, `crash_title_test`) y `[CI]` (enlace AC791N, cuyo número se lee en el
run de este commit). **No hay unidad FM-1**: la causa se dedujo del código y de los bits de reset que el HAL ya lee,
no de una captura de la unidad.

## 1. Qué se encontró

El registro de fallo y la pantalla roja existen desde hace fases, pero **el arranque solo escribía un registro
para un tipo de reinicio**:

```c
if ((fm1_boot.p3_rst & CR_RST_WDT) && felucca_dbg.boots > 1u) { ... }
```

Es decir: solo el **watchdog**. `P3_RST` trae además `CR_RST_VDDIO`, `CR_RST_VCM` y `CR_RST_1V2`: los tres bits
que deja una **caída de alimentación** (una rail que se hunde). Para esos reinicios no se escribía registro, no se
marcaba la pantalla y el arranque seguía como si nada. El resultado es exactamente el síntoma del propietario:
**se reinicia de la nada, sin pantalla de crasheo, sin datos**. No es que la pantalla falle: es que nadie la pedía.

## 2. Qué cambió

- `crash_info.h`: `CR_RST_STOP` agrupa los cuatro bits (WDT, VDDIO, VCM, 1V2) y `cr_stopped()` los reconoce.
  `POWER-ON`, `SOFT` (un reinicio pedido por el firmware o una actualización) y `LONG PRESS` quedan fuera: esos los
  pidió el propietario y no son una avería.
- `main.c`: el registro del arranque y la pantalla usan `cr_stopped()` en vez del bit del watchdog. Un reinicio por
  alimentación ahora deja registro con etapa, página, home, frames dibujados, pila usada y el latido del bucle —y
  **el arranque siguiente muestra la pantalla roja**, dos páginas, como con un cuelgue.
- `ui_dxb_crash.c`: la fila `CAUSE` de un reinicio sin vector dice **cuál** fue (`WATCHDOG`, `VDDIO LOW`, `VCM`,
  `1V2`) en vez de decir `HANG (WDT)` para todos.

Con la fila `ID` (que ya lleva el nombre del reset), `PC`+región, `RETS`, `SP`, `STK`/`ENG`/`AUD`, `GR/H/L`, las dos
palabras crudas del registro y la página 2 con `TR`, `EV` y `UP/PSR`, una foto de la pantalla basta para saber si la
unidad se cayó por software o porque la alimentación se hundió.

## 3. Lo que esto no arregla, y se dice

Un registro y una pantalla **informan**, no evitan el reinicio. Si la causa es una rail que se hunde (batería
agotada, consumo de pico, soldadura), el arreglo es eléctrico y no está en este repositorio. Lo que cambia es que a
partir de este commit la unidad **lo dice en pantalla** en vez de reiniciarse en silencio.

## 4. El otro bloqueo, con su número

El build de destino sigue sin entrar: `region 'XIP' overflowed by 1362 bytes` (run 51529474843). Este arreglo suma
unas decenas de bytes, así que el número sube. Se probó el único ahorro grande que no quita funciones —la cara S de
la tipografía a dos fases en vez de cuatro: 6 096 B menos— y **no sirve**: el texto sale ilegible (las tablas de
fases y las máscaras de `cv_text` están hechas para cuatro). Se revirtió con la captura. El ahorro tiene que venir
de código, no de una constante, y esa es la tarea siguiente.
