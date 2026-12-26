# Fase 6/6 — el audio detenido cuando ALNK0 dice que está apagado

2026-12-26. Cierra el pedido abierto de la fase 6: «que una fuente independiente de ALNK0 detecte que las mitades
del DMA no avanzan, y que quede registrado en el registro que lee 0x14, con su prueba de mutación y su costo medido».

## El hueco

El supervisor de la fase 2 (`hal/fm1_audio_sup.h`, llamado desde `t5_audio_sup` en el tick de TIMER5) ya miraba dos
cosas que la ISR de audio no puede falsear: el bit de enable de ALNK0 y `felucca_dbg.halves`, el contador de mitades
que la ISR escribe. Pero el guardián era:

```c
if (!armed || !running) { s->seen = s->still = 0; return 0; }
```

`!running` saltaba la decisión entera. Un DMA congelado, un reloj de ALNK0 muerto o un registro que lee 0 tras un
glitch dejan el bit en 0, y ahí el detector no miraba nada: justo la familia que el reporte del dueño describe. El
bit de enable no puede distinguir «lo paré a propósito» de «se paró solo»; el contador de mitades sí, porque lo
escribe otra interrupción y lo lee TIMER5.

## La regla nueva

La única puerta es `armed` (el bucle principal ya corre). Después:

| periférico | mitades | qué significa | respuesta |
|---|---|---|---|
| parado por el arranque | — | no es del detector | `armed` = 0, nada |
| se mueven | avanzan | vivo | 0, la ventana empieza de nuevo |
| prendido | congeladas > 500 ticks (0,5 s) | cuelgue clásico | 1 |
| apagado | congeladas > 40 000 ticks (4 s) | muerto, el bit no dice por qué | 2 |

El llamador resetea con 1 o con 2, siempre marcando `FM1_CR_STALL` en `fm1_cr_marks`; el arranque siguiente escribe
el registro de cuelgue (`nested = FULL | STALL`) que 0x14 envía. Un contador y un incremento: las dos ventanas nunca
corren a la vez, así que «cuánto lleva congelado» es un solo dato y el plazo lo elige el bit.

**Por qué 4 s y no 0,2 s.** La página de crash apaga ALNK0 a propósito (`fm1_audio_stop()` en `fm1_fault()`) y vive
unos 3,5 s antes de reiniciar. Una ventana más corta que eso resetearía la unidad desde su propia página y enterraría
el registro del fault — un defecto, no un detector más rápido. Con 4 s, el UBOOT (30 ms) y la página (3,5 s) quedan
por debajo, y un DMA muerto de verdad reporta a los 4 s, antes de los 8 s del perro.

## Prueba

- `tests/audio_sup_test.c` — **55 628 comprobaciones, 0 fallidas**. Casos nuevos: flujo apagado que no dispara dentro
  de la ventana y devuelve 2 al tick siguiente; un contador movido con el periférico apagado (vivo); una ventana
  apagada antes de un cuelgue con el bit prendido (no acorta la ventana prendida); secuencia real: vivo → apagado →
  congelado → 2 en el tick exacto.
- `tests/audio_sup_mutation_test.py` — **4 mutantes, 4 matados** (control verde primero): sin la puerta `armed`
  (1 fallo), la ventana apagada con off-by-one (2), el flujo apagado nunca reportado (2), un contador movido
  ignorado (5 012).
- `tests/audio_supervisor_test.py` — chequeo estático movido con la regla: exige la puerta `armed`, el incremento del
  contador, la respuesta 2 y que `FM1_AUDIO_SUP_OFF_TICKS` sea 40000u (más larga que la página). Rechaza sus cinco
  muestras defectuosas, incluidas dos nuevas para esta fase.

Clase de evidencia: **HOST**. No dice nada de la unidad: cuántas veces corre TIMER5 de verdad, si el bit de ALNK0
cae con el DMA congelado y cómo se lee 0x14 en el silencio siguen sin medirse, porque el FM-1 no se presenta al bus
USB en esta máquina.

## Costo medido (CI, `target build`, commit `a27398ef`)

| | antes (`b05589b5`) | después | delta |
|---|---|---|---|
| imagen | 581 028 B | 581 028 B | **0 B** |
| `core + unattributed` | 60 690 / 60 700 | **60 688 / 60 700** (+12 libres) | **−2 B** |
| RAM `.data+.bss` | 88 668 B | 88 664 B | −4 B (el contador único) |
| NOINIT | 15 644 / 15 696 | 15 644 / 15 696 | 0 |

Ningún cap, floor ni flag se movió. El detector entró pagando con código de la misma función: el registro de cuelgue
del arranque se llena en `fm1_crash` en vez de armar un local de 96 B y copiarlo entero (`fm1_crash_log_add` ya salta
la copia cuando el registro es el suyo), con `FULL` como último store igual que el bloque de RAM, y eso devolvió los
bytes que la ventana nueva necesitaba — más 96 B de pila del usuario que ya no se toman en el arranque.
