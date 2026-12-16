# FASE 2/7 — Recuperación de RAM y POOL (2026-12-16)

Clase de evidencia: **[AC791N]** ELF del job `target build` de CI. No hubo lectura ni escritura en la FM-1
física. Las pruebas de host se nombran como **[HOST]**.

## 1. Estado de partida (commit `9363129d`, run `49704778125`)

| Ventana / dato | Antes |
|---|---:|
| Imagen XIP (código + constantes) | 577 908 B |
| XIP usado (`budget.py`, + `.data` y código de RAM) | 580 016 / 585 728 B |
| XIP libre | **5 712 B** |
| `.data+.bss` | 89 644 / 98 304 B (`data` 852, `bss` 88 748) |
| POOL usado / libre sobre el piso | 318 368 / **9 312 B** (piso 8 192) |
| LOWBUF | 31 124 / 32 768 B (libre 1 644, piso 1 024) |
| RAMTEXT | 3 940 / 5 988 B (libre 2 048) |
| REACH | **8 796 B** (reserva 8 192) |
| NOINIT | 15 696 / 15 696 B |

El POOL era la ventana más apretada: 1 120 B por encima de su piso, y su mayor gasto son buffers de audio
que no se pueden tocar (`dly_buf` 131 072 B, `cv_buf` 59 520 B, `sl_buf` 32 768 B, `rv_buf` 32 768 B).

## 2. Lo implementado: UNDO con una sola imagen

`project.c` guardaba dos copias completas del proyecto serializado: `undo_st[2]`, 7 680 B de POOL.
Al deshacer hacía falta la imagen anterior y la actual para que un segundo UNDO fuera adelante. La actual no
necesita almacenamiento propio: se empaqueta en `proj_wire`, el mismo staging del lazo principal que usan
un guardado de sección y una captura de backup, y que no está siendo leído durante el UNDO.

Flujo nuevo, idéntico desde fuera:

1. `undo_do` captura la música actual en `proj_scratch` y la empaqueta en `proj_wire`.
2. La imagen anterior (`undo_st`) se importa y se restaura, como antes.
3. La imagen de `proj_wire` se copia a `undo_st`: el segundo UNDO sigue yendo adelante.
4. `proj_wire_gen++` invalida un `GET` de backup que tuviera `proj_wire` en vuelo, igual que un guardado.

`undo_mark`, `undo_sound`, `undo_ok`, el transporte y el comportamiento del UNDO no cambian. No hay
asignación dinámica, ni un buffer compartido entre vidas simultáneas: `proj_wire` y `undo_st` nunca se leen
a la vez en este camino.

**Ahorro: 3 840 B de POOL.**

## 3. Intento medido y descartado: SINE en un cuarto de ciclo

La tabla `SINE` es exactamente simétrica (se verificó punto por punto: `sin(π−x)=sin x` y las dos mitades
inferiores son su negación). Se implementó `SINE_Q[257]` + un espejo, que debía devolver 1 536 B de `.bss`.
El build AC791N del commit de medida `67b98993` **desbordó XIP en 1 262 B** (`region XIP overflowed`): el
espejo inline en cada punto de audio cuesta más código del que el app slot tiene libre. Se revirtió. La
tabla completa vuelve a estar en el árbol; la medición queda registrada en este documento y en la rama
desechable, y no se repite en esta fase.

## 4. Resultado medido (commit `57768ab0`, run `49713508625`)

| Ventana / dato | Antes | Después | Diferencia |
|---|---:|---:|---:|
| Imagen XIP | 577 908 B | 577 924 B | +16 B |
| Código XIP | 470 304 B | 470 316 B | +12 B |
| Constantes XIP | 104 920 B | 104 924 B | +4 B |
| XIP usado (`budget.py`) | 580 016 B | 580 032 B | +16 B |
| XIP libre | 5 712 B | **5 696 B** | −16 B |
| `.data+.bss` | 89 644 B | **89 644 B** | 0 B |
| `.bss` | 88 748 B | 88 748 B | 0 B |
| POOL usado | 318 368 B | **314 528 B** | **−3 840 B** |
| POOL libre sobre el piso | 9 312 B | **13 152 B** | **+3 840 B** |
| LOWBUF | 31 124 B | 31 124 B | 0 B |
| RAMTEXT | 3 940 B | 3 940 B | 0 B |
| REACH | 8 796 B | **8 784 B** | −12 B |
| NOINIT | 15 696 B | 15 696 B | 0 B |

El intercambio es explícito: el POOL gana 3 840 B y XIP paga 16 B por el staging del UNDO. No se movió
ningún piso, reserva ni cap. El módulo `storage + ota` pasa de 19 498 a 19 520 B (+22); el workflow declara
ese crecimiento medido con `--allow-growth "storage + ota=22"`, sin cambiar su cap de 19 600 B.

## 5. Pruebas

- `project formats` **[HOST]**: verde con el cambio; 0 fallos.
- `ui_test` **[HOST]**: el caso `UNDO after NEW PROJECT: the music back` pasa, y la suite no muestra fallos
  en el tramo ejecutado.
- `sine_table_test`, `analog_sync_test`, `wt_equiv_test`, `fm6_test` **[HOST]**: verdes; confirman que la
  tabla SINE volvió exactamente a la del commit de partida tras descartar el cuarto de ciclo.
- `target build` del commit final: verde, presupuestos y margen incluidos.
- No se ejecutó hardware físico; no hay toolchain AC791N local.

## 6. Pendientes

- Publicar la release de la Fase 1 (`v3.4.41`) antes de integrar esta fase, según la regla de una entrega
  por cambio de firmware.
- Al integrar esta fase, subir la versión y publicar su propia release.
- El siguiente candidato de RAM (`AF_S_DATA_B` 8 920 B, `WT_GEN` 6 192 B, `fm6_exp2_tab` 4 100 B) no se
  tocó: cada uno cambia el camino de audio o necesita una tabla en XIP que hoy no tiene sitio medido.
