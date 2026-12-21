# Estabilidad del FM-1 — estado al 2026-12-21

Este documento fija lo que está **demostrado**, lo que está **medido**, y lo que falta, para que la próxima
sesión continúe sin repetir ninguna investigación. Todas las afirmaciones llevan su clase de evidencia:
`[HOST]` (x86-64, este equipo), `[CI]` (runner de GitHub), `[ELF]` (desensamblado del build AC791N),
`[UNIDAD]` (FM-1 física). No hay ninguna `[UNIDAD]` en este documento: no hubo acceso a hardware.

## 1. Las dos capturas reales, decodificadas `[ELF]`

Ambas traían un PC que el informe no podía nombrar (`?`). Las dos son **una dirección XIP válida con el
bit 23 encendido**, y ninguna instrucción de la imagen ni carga del árbol escribe ese bit.

| | Caso A (v3.4.64) | Caso B (v3.5.5) |
|---|---|---|
| PC crudo | `0x02858E04` | `0x02872F24` |
| PC sin el bit 23 | `0x02058E04` = `draw_graph+0xd8` | `0x02072F24` = `isr_timer5+2` |
| RETS | `0x0204108E` (función local del compilador) | `0x020015E0` = `cv_blit+0xec` |
| SP | `0x01C7BFFC` | `0x01C7BFF0` |
| STK | 1 312 B | 1 068 B |
| VEC / CORE | 1 / 0 | 1 / 0 |

- Las dos están en la **ruta de pantalla**; una dentro de la **ISR de scan TIMER5** (10 kHz, prioridad 4,
  `main.c:90`).
- **La pila no es la causa**: 1 068 y 1 312 B de 14 080 usados.
- `crash_info.h` decodifica el bit (`cr_pc_norm`), la pantalla roja imprime la dirección de ejecución y la
  región sale como `XIP*`. El registro crudo no cambia (`cr_incident` sigue leyendo `c->pc`).
  Regresión: `tests/crash_report_test.c` con las dos direcciones reales `[HOST]`.

## 2. Defecto corregido: la ventana XIP-off `[ELF]`

`fl_enter()` limpia `SFC_CON`: dentro de una operación de flash **no hay XIP**. El tick de TIMER5 (10 kHz)
busca su primera instrucción en la imagen, así que una interrupción que caiga en esa ventana falla en el
*fetch* de entrada del handler. Eso produce exactamente la forma del caso B: `pc = isr_timer5+2`.

Encontrado por código y corregido:

- `ota_hw.c` `ota_jedec()` llamaba a `fl_jedec_ram()` **sin** `irq_save` (único punto sin máscara de los
  siete). Ahora enmascara como `st_read`, `st_erase` y `ota_rawread`.
- Nuevo `tests/xip_off_test.py`: falla si alguna llamada a `fl_*_ram` queda sin máscara en su función o en
  todos sus llamadores; se autocomprueba con la forma exacta del defecto encontrado. En `run_tests.sh` `[HOST]`.
- Ya estaban protegidos: `storage_hw.c` (`st_read`, `st_erase`), `project.c` (`persist_boot`), `ota_hw.c`
  (`ota_rawread`).

Esto **no cierra la causa raíz**: es un punto real, y su forma coincide con la captura, pero no hay
reproducción ni unidad física. No se declara resuelto.

## 3. Diagnóstico ampliado `[HOST]`

Cuando el escaneo de pila del informe no encuentra ni una dirección de código, `fm1_fault_c` guarda las
cuatro palabras crudas junto al `sp` interrumpido en los mismos cuatro slots (`etm`), sin almacenamiento
nuevo. El informe ya las imprime: el próximo incidente dirá si el retorno ya estaba corrupto antes del
fallo o si lo rechazó el filtro.

## 4. Release v3.5.6: por qué no está publicado `[CI]`

El `target build` falla en un solo presupuesto (medido en el run de `fe2a0bbd`):

```
RAMTEXT (+ reach)   3940   10416   6476   8192   FAIL  reach 8024
```

El código de RAM debe alcanzar **8 192 B** más allá del final del código XIP y alcanzaba 8 024: **168 B
cortos**. `RAMTEXT` no se puede mover sola: su ventana tiene exactamente 2 048 B libres, que es el piso de
`build.py`. Hay que liberar RAM real primero.

Ahorros aplicados (todos con suite host o fotogramas):

| Cambio | Evidencia |
|---|---|
| `tech_wtphase`: una pasada en vez de dos (sombra + trazo) | 4 fotogramas PHASE + DIST idénticos `cmp` `[HOST]` |
| `motion_has` / `motion_has_id`: un cuerpo | `motion_test` ASan+UBSan `[HOST]` |
| `fm4_level` / `fm4_outlevel`: un cuerpo | `fm4_test` 18/18 `[HOST]` |
| `fl_enter`/`fl_exit` fuera de inline: una copia en `.ram_text` | compila `[CI FELUCCA_FLASH=0]` |
| `RAMTEXT` sube 200 B (`0x01C75164`, `LEN 0x169C`) | **sin verificar en `[CI]`** |

**Lo que falta exactamente**: confirmar en el ELF de CI que `.ram_text` bajó ≥ 200 B, que `RAMTEXT` conserva
2 048 B libres y que `reach` ≥ 8 192. Si el ahorro fuese menor de 200 B, el *floor* falla: bajar el
desplazamiento de `RAMTEXT` a la mitad del ahorro medido.

## 5. CI

- El paso de toolchain del action compartido descargaba **una sola vez**: una conexión caída ponía el run
  en rojo y se leía como defecto de firmware. Ahora reintenta en cuatro esperas, como la mitad del SDK.
  Con eso, el job `FELUCCA_FLASH=0 build` pasó de rojo a **verde** `[CI]`.
- `host tests` sigue en rojo y **no se pudo leer el log** (la API dejó de responder al token de este
  equipo). No se sabe si es un fallo real o previo.

## 6. Verificación local

`NO_PACKAGE=1 ./tests/run_tests.sh` `[HOST]`: **688 comprobaciones `ok`, ninguna `FAIL`**, y se corta por un
`clang-23: error: linker command failed due to signal` al enlazar una prueba grande (límite de este equipo,
no del código). La batería completa no terminó aquí.

## 7. Pendientes concretos, en orden

1. `git push` del commit local pendiente (la credencial de este equipo expiró: `git credential fill` se
   cuelga; hay que volver a iniciar sesión con Git Credential Manager).
2. Leer el log de `host tests` de CI y arreglar lo que sea (es rojo desde `fe2a0bbd`).
3. Confirmar `reach`/`.ram_text` con el ELF del run; ajustar el desplazamiento de `RAMTEXT`.
4. Con `target build` verde: `tools/coherence_check.py`, tag `v3.5.6`, push del tag; `tag-and-publish.yml`
   construye, atesta y publica.
5. Causa raíz: la siguiente captura trae las cuatro palabras crudas de pila. Con eso se distingue retorno
   corrupto de dirección transformada. Sigue sin haber reproducción en host ni en emulador.
