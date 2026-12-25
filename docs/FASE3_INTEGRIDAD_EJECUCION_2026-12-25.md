# Fase 3/10 — Integridad de ejecución y memoria (2026-12-25)

Clase de cada cifra: **build dirigido al AC791N** cuando se habla de bytes; **host x86-64** cuando se habla de
pruebas; **estático** cuando lo que se ejecuta es el chequeo sobre el fuente. Ninguna afirmación de este documento
sale de la unidad física.

## 1. El defecto corregido: `cli` no es una sección crítica

El árbol tiene **un** contador de máscara (`fm1_irq_depth`, `firmware/hal/fm1_irq.h`) y tres formas de manejarlo,
todas sobre él: `fm1_irq_off`/`fm1_irq_on`, `fm1_irq_save`/`fm1_irq_restore` y el par `irq_save`/`irq_restore` de
`hal/fm1_flash.h`, que es el mismo. La decisión de volver a habilitar interrupciones la toma **el contador**, no el
registro de la CPU: `fm1_irq_restore(0)` ejecuta `csync` + `sti`.

El manejador de excepción hacía `cli` y escribía el registro, pero **no tocaba el contador**. Una falla tomada desde
código normal lo encuentra en 0, así que cualquier `irq_save()`…`irq_restore(0)` dentro de la captura —una lectura de
flash, por ejemplo— volvía a habilitar interrupciones **con el registro a medio escribir**: el ISR de audio y TIMER5
podían correr dentro del manejador de falla, y una segunda falla ahí es justo el caso anidado que la guarda existe
para atrapar, pero con la página todavía sin dibujar.

**La corrección.** `fm1_fault_c` fija el contador en su tope, después del `cli` y antes de la primera llamada fuera del
bloque de RAM:

```c
__asm__ volatile("cli" ::: "memory");
fm1_irq_depth = 255u;      /* el par satura aquí: save devuelve 255, restore(255) lo deja, on baja a 254 y no llega a sti */
```

Es **un store** en `.ram_text` (ventana con suelo de 1 024 B y 1 024 B libres medidos): no agrega ninguna llamada fuera
del bloque de RAM y no busca ninguna instrucción en XIP. El manejador termina en reset, así que no hay nada que
devolver.

**Por qué el tope y no otra cosa.** El contador ya satura en 255 tanto en `fm1_irq_off` como en `fm1_irq_save`, y
`fm1_irq_restore` ya limita el valor a 255. Fijarlo en el tope usa esas tres propiedades tal como están: no hace falta
un segundo contador ni un flag nuevo, y ninguna otra parte del árbol tiene que saber que el manejador lo tomó.

## 2. La prueba

`tests/irq_guard_test.py` suma `fault_pins_the_mask()`: exige el store **entre** el `cli` y la primera llamada fuera
del bloque, y falla si `fm1_irq_restore` deja de limitar o si `fm1_irq_save` deja de saturar (sin esas dos, el tope no
sobrevive). Es una comprobación **estática**: se ejecuta sobre el fuente, no sobre el código compilado. Lo que sí se
ejecuta en host es `tests/fm1_crash.h`… `tests/crash_record_test.c` (la política del primer fallo) y
`tests/flash_window_test.c` (el par de máscara con stubs).

## 3. Lo que se revisó y no necesitó cambios

- **Un solo contador**: ninguna sección toma el registro `icfg` por su cuenta (el chequeo falla si aparece
  `fm1_icfg_set(` en `firmware/src`).
- **Salidas tempranas**: ninguna sección `fm1_irq_off()` tiene un `return` o un `goto` adentro.
- **XIP apagado**: cada lector que corre desde `.ram_text` con XIP off está entre `irq_save`/`irq_restore`
  (`tests/xip_off_test.py`), salvo `flash_identify()`, que corre antes de `timer5_start()` y no tiene ISR que anidar.
- **Ventana de flash**: `fl_enter` se niega a abrirla con core 1 ocupado (error distinto, no un bloqueo).
- **Mitad de audio**: se confirma antes de renderizar, y el DMA que avanzó durante el render se cuenta.
- **Mailbox**: dos líneas de caché separadas y `csync` en cada publicación y consumo.
- **Registro de falla en RAM**: `fm1_fault_tail` es la única llamada fuera del bloque, y el bloque pregunta por
  `SFC_CON` antes de hacerla.

## 4. Recursos

Sin cambios en `core + unattributed` (que sigue en 60 400 / 60 400) ni en `graph (the pages)` (116 998 / 117 000). El
store vive en `.ram_text`, con 1 024 B de margen sobre su suelo. La medición antes/después de esta fase es la del run
del build dirigido que publica la release; si el margen de `.ram_text` cambia, queda en el log del gate.

## 5. Pendientes que esta fase no cierra

1. **La página de cuelgue sin `magic` ni número de incidente** (defecto de la fase anterior): sigue faltando espacio,
   ver `docs/MARGEN_Y_CUELGUES_2026-12-25.md`.
2. **Una prueba que ejecute el par de máscara real** en host: pide compilar `fm1_irq.h` con `cli`/`sti` mapeados, y hoy
   el árbol no tiene ese arnés. Es estático, no ejecutado, y así se declara.
3. **Stack del núcleo 0 con el audio anidado**: hay alta marca (`stk_used`) y suelo, pero no hay prueba de peor caso de
   anidamiento (ALNK0 → TIMER5 → `uac_service`). Falta el modelo de cuánto consume cada nivel.
