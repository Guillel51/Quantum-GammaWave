# Fase 1 del rescate — el diagnóstico deja de apagarse solo (v3.5.38)

Fecha: 2026-12-23. Clase de las mediciones: **HOST** (tests y capturas) y **build AC791N** (presupuestos del ELF).
No hay unidad FM-1 en esta sesión: nada de lo que sigue se declara probado en hardware.

## 1. El fallo concreto

`firmware/hal/fm1_irq.h` → `fm1_fault_tail()`:

```c
fm1_crash.early = fm1_crash.uptime_ms < 3000u ? early + 1u : 0u;
```

`firmware/src/main.c` filtraba el informe del arranque siguiente con `!fm1_crash.early`.

Dos consecuencias, las dos reportadas por el dueño como "reinicio sin pantalla":

1. **El contador vale 1 en el PRIMER fallo temprano.** No distingue "primer fallo" de "fallo repetido": cualquier
   fallo a menos de 3 s del arranque hacía que el arranque siguiente no mostrara nada.
2. **El contador lo escribe el tail, que es XIP.** Una captura cuyo tail no corrió (flash ocupado, segundo fallo)
   no deja 0 ni 1: deja el valor del incidente anterior, que no dice nada de este.

## 2. El diseño nuevo

### 2.1 La decisión de mostrar, como función pura

`firmware/src/crash_info.h`:

```c
static uint32_t cr_boot_show(const fm1_crash_t *c, uint32_t seen, uint32_t rounds)
{
    if (c->magic != FM1_CRASH_MAGIC) return 0u;      /* power-on limpio */
    if (c->vec == 0xFFFFFFFFu) return 0u;            /* el camino de hang tiene su registro */
    if (c->count == seen) return 0u;                 /* esta unidad ya mostró este incidente */
    return rounds < 2u;                              /* dos rondas y sube: el bucle se corta */
}
```

- `seen` es `main.c` `crash_seen` (el `count` consumido en el arranque anterior).
- `rounds` es `crash_rounds`, nuevo, 4 B en `.noinit`, vuelto a cero cuando `felucca_init()` termina.
- `early` ya no filtra: queda como dato del incidente.

La guarda de bucle ya no depende del tail: un registro viejo con `count` distinto sigue siendo "un incidente que esta
unidad no mostró", y la segunda ronda corta el bucle aunque la causa siga presente.

### 2.2 El registro dice si la captura terminó

`fm1_crash.nested` pasa a tener bits con nombre (`hal/fm1_crash.h`):

| bit | nombre | significado |
|---|---|---|
| 1 | `FM1_CR_NESTED` | un fallo llegó mientras se escribía el informe; el registro es del PRIMERO |
| 2 | `FM1_CR_FULL` | cada palabra fue escrita por ESTE incidente |
| 8 | `FM1_CR_SP` | el `sp` del frame quedó fuera del stack de supervisor |

El bloque de RAM limpia `nested` como **primer** store y el tail pone `FULL` como **último**. Una captura cortada por
un reset no puede leerse como completa: no hay ventana en la que un registro a medio escribir se declare entero, y el
registro del incidente anterior no se pisa. El camino anidado hace `nested |= FM1_CR_NESTED` (antes `= 1u`, que borraba
`FULL` y la marca de SP del primer registro).

### 2.3 El reset entra al conjunto mínimo

`fm1_crash.reset` se guarda ahora en el bloque de RAM, junto a `pc`, `rets`, `sp`, `emu` y `dbg`. Antes solo lo
escribía el tail, así que una captura sin tail mostraba el motivo de reset del incidente anterior.

### 2.4 La pantalla

El último renglón suma ` PART` cuando la captura no terminó (`FM1_CR_FULL` ausente). Con eso la página no presenta
como propios los campos que escribe el tail (`icfg`, `uptime`, `etm`, `stage`, `page`, `core`, `stk_used`).

Estado de la página (11 renglones, captura HOST, sin solape):

```
CRASH v3.5.38
CAUSE PC OUT OF RANGE      VEC 00000001 CPU EXCEPTION
CORE 0  PAGE 68            PC  02058E04 XIP*      RETS 0204108E
SP  01C7BFFC               ID B154CBB8 SOFT       STK 4108 ENG 3 AUD 5
GR  41 H 172 L 2           EMU 00000000 DBG 00001000
C1 02 PK 57 ISR [2ND|SP!|PART]
```

## 3. Mediciones (build AC791N del commit `47e1e4c3`, target build verde)

| Ventana / módulo | Valor | Piso / tope |
|---|---:|---:|
| RAM reach (`_rt_start + 0x400000 - _ecode`) | **9 176 B** | 8 192 |
| RAM code (`.ram_text` + `.c1_text`) | 3 980 B de 5 004 | headroom 1 024 |
| `RAMTEXT` origin / length | `0x01C75474` / `0x138C` | fin y guarda `0x01C76800` sin mover |
| `graph (the pages)` | 116 998 / 117 000 | +2 |
| `ui (the rest)` | 132 790 / 132 800 | +10 |
| `core + unattributed` | 60 244 / 60 400 | +156 |
| NOINIT | 15 628 / 15 696 | 68 libres (`crash_rounds` 4 B dentro) |

Ningún piso ni tope se movió. `tools/build.py` sigue exigiendo 1 024 B de headroom en la ventana de RAMTEXT; la
ventana está dimensionada en código + piso, que es lo que deja `reach` 984 B sobre su piso.

## 4. Tests

`tests/crash_record_test.c` (host, ejecutado): conduce las cinco decisiones de arranque más captura parcial y
captura completa — primer fallo temprano se muestra, segundo fallo conserva el primer registro, dos rondas cortan el
bucle, un arranque posterior no repite el incidente, un reset de watchdog va por el camino de hang.

`tests/crash_stability_test.py` (host, ejecutado): los invariantes en el fuente — sin `!early`, llamada a
`cr_boot_show`, guarda de rondas, "limpia antes del magic", `FULL` como último store, OR en el camino anidado, marca
` PART`, y el reset dentro del bloque de RAM.

`tests/memmap_test.py`: 38 checks, 0 fallos.

## 5. Lo que esta fase NO hizo

- **Segunda página** (PSR, ICFG crudo, ETM0–3, eventos, estado de XIP, watchdog, heartbeats): no entra. El módulo
  `graph (the pages)` quedó con **2 B** libres de su tope y `ui (the rest)` con 10. Antes de tocarlo hay que liberar
  bytes de verdad en esos módulos (deduplicar llamadas de las páginas grandes), no mover el tope.
- **Verificación en la unidad**: sin FM-1 física no se puede afirmar que los reinicios aleatorios terminen. Lo que
  cambia es que un fallo ya no puede reiniciar sin dejar registro ni mostrar su página en el arranque siguiente.

## 6. Pendientes que pasan a la Fase 2

1. Liberar ~64 B en `graph (the pages)` para que la segunda página del informe entre sin quedar al borde del tope.
2. Segunda página del informe con los campos que hoy solo existen en el registro.
3. Clasificar el reset de arranque de bootloader/OTA y el de brownout si `P3_RST` los expone (hoy solo se leen
   POWER/VDDIO/WDT/VCM/LONG/1V2/SOFT).
4. Un caso de test con el display no disponible: la página se saltea sin tocar el registro.
