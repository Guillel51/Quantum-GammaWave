# FASE 8 — validación cerrada, flags medidos y margen por recuperar (2026-12-10)

Continúa `docs/FASE7_ESTABILIDAD_2026-12-10.md`. Todos los números salen del ELF de CI del HEAD, no de mediciones
viejas.

## 0. Estado

- HEAD al empezar y al terminar esta fase: `34f472ea`.
- `v3.3.40` sigue publicado y su tag apunta al commit `dad19b7e`; no se tocó. `v3.3.41` (publicada en la fase
  anterior, commit `34f472ea`) tampoco cambia en esta fase: no hay cambio de firmware.
- Runs del HEAD: `target build`, `coherence`, `host tests` y `release package` en **success**.

## 1. La validación pendiente del barrido: cerrada

- Run `48630665654` (commit `6c2888d8`): **completed / success**.
- El log del job dice `ui_render: the splash shows the version v9.9.99 (FELUCCA_VERSION)`, así que el barrido de CI
  compiló con `SWEEP_VERSION`, no con la versión del árbol.
- Dice además `ui pixels: 7505 frames identical to the baseline`.
- `tests/ui_pixels.txt` lleva la cabecera `# v9.9.99` y 7 505 frames (7 506 líneas con la cabecera).
- El re-base de `6c2888d8` cambió 97 líneas: la cabecera y **96 frames**, y los 96 son pantallas `_about` o
  `_splash` (hay 160 frames de esas familias). Ningún otro frame se movió. Las 97 de la documentación anterior eran
  esas 97 líneas.

## 2. Margen real del HEAD (`ac791n-4a82f6d4`, idéntico binario que `34f472ea`)

| Ventana | Uso | Capacidad | Libre |
|---|---|---|---|
| RAM `.data+.bss` | 94 092 B | 98 304 B | 4 212 B |
| XIP | 577 380 B | 584 306 B | 6 926 B |
| POOL | 318 368 B | 327 680 B | 9 312 B |
| LOWBUF | 29 144 B | 32 768 B | 3 624 B |
| RAMTEXT | 3 940 B | 5 988 B | 2 048 B |
| NOINIT | 15 696 B | 15 696 B | 0 B (exacto por diseño) |

Módulos XIP: `core + unattributed` **+18 B**, `storage + ota` **+0 B**, `libc` **+4 B**, `usb + midi` **+24 B**,
`fx + slicer` **+132 B**. El resto por encima de +500 B.

Composición de los dos módulos sin margen (funciones atribuidas a su archivo):

- `storage + ota` (19 600 B): `project.c` 13 180 B en 51 funciones (`proj_import` 3 746, `proj_pack` 1 610,
  `proj_unpack` 1 526, `project_restore_runtime` 1 292), `upreset.c` 2 668, `ota.c` 876, `storage.c` 770,
  `fm6_vbank.c` 740, `up_fm6.c` 716, `ota_hw.c` 392, `storage_hw.c` 258.
- `core + unattributed` (60 382 B): `main.c` 24 254 B (`fm1_main` 18 196), y **17 226 B en 118 funciones que
  `tools/budget.py` no atribuye a ningún archivo**. Es 28 % del módulo más ajustado y hoy no se sabe de quién es.

**Lo que esta fase no consiguió, y por qué.** No se recuperaron los ~150 B de cada módulo. Los candidatos que se
revisaron y se descartaron, con su razón:

- `proj_pack`/`proj_unpack`/`proj_import`: una tabla que comparta la serialización ahorraría bytes en teoría, pero
  `project.c` mantiene **doce formatos históricos** (`FUN1`…`FUNC`, cada uno con su tamaño y su orden). Reordenar
  esa ruta sin una ronda de compatibilidad completa puede romper proyectos viejos, que es justo lo que no se puede
  aceptar por ~150 B.
- Las 68 funciones de ≤60 B del módulo suman 2 088 B y casi todas son envoltorios de una llamada (`st_save` 6 B,
  `up_ui` 6 B): plegarlas no ahorra, porque cada punto de llamada paga el argumento.
- `N_CLEN` (264 B) y `N_FM6_ALG` (136 B): `tools/xip_audit.py` marca 192 B de ventanas de constantes duplicadas.
  Son dos arreglos de punteros a literales; el compilador ya comparte los literales, y solaparlos pide una capa de
  indirección que cuesta código en cada uso.

Ninguna de las tres es una mejora neta demostrada, así que no se aplicó ninguna. El margen sigue en +18 y +0.

## 3. Los flags: qué hizo el compilador (medido, no supuesto)

Se compararon los dos ELF reales: el del snapshot (`build/felucca.dis`, `.text` 577 180 B) y el del HEAD
(`build/t5e/felucca.dis`, `.text` 574 696 B, **−2 484 B**). `tools/build.py` usa `-Oz -inline-threshold=1
-mllvm -tail-dup-size=0`; antes de `v3.3.39` era `-inline-threshold=0` sin `-tail-dup-size`.

`dx_run` (o DRUM):

| | ELF del snapshot | ELF del HEAD |
|---|---|---|
| instrucciones | 1 089 | 1 090 |
| `call` | 6 | 6 |
| coste del medidor | 427 | 1 425 |

La diferencia no está en el cuerpo. Con la propia detección de bucles de `tests/target_budget.py`, los dos
conjuntos de lazos son **idénticos uno a uno** (tramos de 37, 42, 24, 23, 8, 44, 43, 52, 30, 8, 15 y 20
instrucciones), salvo **un tramo nuevo**: una rama hacia atrás a `0x02066144` que cierra un tramo de **460
instrucciones**, es decir casi toda la función.

Eso es lo que hace `-tail-dup-size=0`: en vez de duplicar la cola común al final de cada camino, la deja en un solo
lugar y salta **hacia atrás** a ella. Para el medidor, una rama hacia atrás es un lazo; su "cuerpo" pasa a ser el
resto de la función, y cada instrucción de adentro pesa ×4. DRUM_PATH 1 001 → 1 999 no es más trabajo: es el
detector leyendo una cola compartida como un lazo.

**Decisión: los flags se quedan.** Ahorran 2 484 B de `.text` en el conjunto, ningún módulo empeoró y el cuerpo de
`dx_run` es el mismo. La corrección que corresponde es del medidor, no del compilador: una rama hacia atrás que
cae en una cola compartida no es un lazo. Esa corrección no entra en esta fase porque cambia el número de todos los
módulos y pide su propia ronda; queda anotada como el trabajo de la próxima.

## 4. `build/gen/`: qué hay y qué se puede versionar

- `python3 -c "import sys; sys.path.insert(0,'tools'); import build; build.generate()"` corre con exit 0 y **una
  segunda generación no cambia un byte** en esta máquina (`diff -rq` vacío), y ningún archivo generado contiene
  rutas locales ni fechas.
- Archivos que produce esa herramienta desde bytes del repo: `felucca_tables.h`, `felucca_fm6.h`,
  `preset_cats.h`, `preset_names.h`, `preset_counts.h` y los `ui_*.h` de fuentes, iconos y paletas.
- Archivos que **no** puede producirla: `lz4_tables.h` (177 KB), `boot_blob.h` y `app_boot.ld` salen del compilador
  y del SDK de JieLi dentro de `./build.sh`; `_t.h` es intermedio.
- No se versionó nada en esta fase: versionar los primeros cambia lo que ven los workflows (hoy los regeneran y
  avisan si faltan) y esa decisión pide su propia medición de reproducibilidad entre máquinas, que este host no
  puede dar porque no tiene el toolchain. Queda como el trabajo siguiente de portabilidad, con la lista exacta
  arriba.

## 5. Qué falta para que P1 pueda empezar

1. Host del HEAD en verde: **cumplido**.
2. Barrido de píxeles reproducible: **cumplido** (§1).
3. `core + unattributed` con ~150 B: **no cumplido** (+18 B).
4. `storage + ota` con ~150 B: **no cumplido** (+0 B).
5. Flags medidos y documentados: **cumplido** (§3), con la corrección del medidor pendiente.
6. Sin bloqueos de coherencia ni de workflows: **cumplido**.
7. Todas las ventanas dentro de sus reservas: **cumplido** (§2).

**P1 está bloqueado** por los puntos 3 y 4. El siguiente paso concreto es el de más rendimiento por byte: atribuir
las 118 funciones sin dueño de `core + unattributed` (17 226 B) para saber dónde gastar, y corregir la detección de
lazos del medidor para que DRUM_PATH vuelva a medir trabajo y no disposición de bloques.
## 3 bis. La corrección del medidor (2026-12-10, después de la fase)

La §3 dejó el diagnóstico y el trabajo pendiente. Esto es el trabajo: `tests/target_budget.py` ya no cuenta una rama
hacia atrás incondicional como un lazo.

**La regla.** Un lazo se cierra con `if (cc) goto ...` (los 17 085 saltos condicionales del imagen llevan esa forma).
Un `goto` a secas hacia atrás es una unión de control: con `-tail-dup-size=0` el compilador deja la cola común en un
solo lugar y cada camino termina saltando **de vuelta** a ella. El detector tomaba ese salto como cabeza de lazo y su
tramo abarcaba el resto de la función, con lo que todo lo de adentro pesaba ×4 por nivel de anidamiento.

**La excepción, para no esconder un caso real.** Un `for (;;)` cuyo único escape es un `break` compila a un `goto`
incondicional hacia atrás con un salto condicional **fuera** del cuerpo. Esos siguen contando: un `goto` hacia atrás
es lazo cuando su tramo contiene una rama condicional que sale de él, y solo entonces.

**Medido en el ELF `ac791n-d94f2840`:**

| línea | antes | después |
|---|---:|---:|
| `dx_run` | 1 425 | **427** |
| `DRUM_PATH` | 1 999 | **1 001** |
| `t5_key_scan` | 1 021 | **226** |
| `events_block` | 21 404 | **7 981** |
| `BLOCK_PATH` | 21 451 | **8 305** |

`dx_run` vuelve exactamente al valor de antes de los flags (427). El cuerpo no cambió: 1 090 instrucciones y 6
llamadas, las mismas.

**Ningún otro módulo cambió, y está comprobado.** Se calcularon las dos versiones del detector sobre las dos
imágenes (`build/felucca.dis` de antes de los flags y `build/t5e/felucca.dis` del HEAD) y solo cambiaron esas tres
funciones: las demás tienen exactamente el mismo coste con la regla vieja y la nueva. Las tres que cambian tienen la
misma forma: un `goto` incondicional hacia atrás con un tramo de 364, 460 y más de mil instrucciones dentro de una
función que retorna normalmente (si fuera un lazo, no retornaría).

**La línea base se volvió a tomar, no se dejó floja.** Con la métrica corregida los números bajan, y un presupuesto
viejo habría dejado pasar un crecimiento de hasta 4× sin avisar. `tests/target_budget.txt` lleva los cinco valores
nuevos (`dx_run`, `DRUM_PATH`, `t5_key_scan`, `events_block`, `BLOCK_PATH`), y nada más: el resto del archivo no se
tocó.

**Prueba nueva.** `tests/target_budget_test.py` (wireado como `TARGET COST` en `tests/run_tests.sh`) corre cuatro
listados sintéticos: cola compartida (no cuenta), lazo real (cuenta), `for (;;)` con `break` (cuenta) y un lazo al
que se le agrega una instrucción (el coste sube). Ese último es el que demuestra que la puerta sigue mordiendo.

## §4 bis — 2026-12-10, el primer candidato de `core + unattributed` medido

Mapa: `docs/ATTR_CORE_2026-12-10.md`. Primer candidato, `params.c` (2 866 B); su función mayor,
`page_desc` (1 218 B).

**Qué se cambió, y por qué es invisible.** Dos casos del mismo tipo: trabajo repetido que no depende de nada
que el usuario haya tocado.

1. `page_desc` respondía "esta ranura no tiene parámetro" con el mismo par —`*valp = 0; return 0;`— en seis
   ramas. Cada copia paga su almacenamiento y su propia salida. Ahora las seis saltan a una etiqueta `none:`
   al final de la función, que hace exactamente lo mismo una vez.
2. `track_desc` pedía `ENGINES[eng_idx(t->eng_req)]` diez veces seguidas. Es la misma tabla, el mismo índice
   y el mismo motor las diez veces. Ahora se lee una vez, en una local, al entrar. `t->eng_req` no se
   modifica en la función, así que el valor es el mismo en cada rama.

Ningún texto, rango, valor por defecto, id de página, id de parámetro ni byte guardado cambia. No se tocó el
diagnóstico de crash (`crash_page`, `fm1_main`), ni el medidor de `tests/target_budget.py`, ni una reserva.

**Medición (ELF AC791N de CI, run `48676662457`, rama `opt/params-core`):**

| ventana | antes | después | margen |
|---|---:|---:|---:|
| `core + unattributed` | 60 382 | **60 294** | +18 → **+106** |
| `params.c` | 2 866 | **2 778** | −88 |
| `page_desc` | 1 218 | **1 156** | −62 |
| `track_desc` | 272 | **246** | −26 |
| `storage + ota` | 19 498 | 19 498 | +102 |
| `usb + midi` | 4 180 | 4 180 | +24 |
| `libc` | 330 | 330 | +4 |

El resto de los módulos no se movió. `tools/budget.py --gate` pasa con 0 módulos sobre su tope.

**Clase de la medición:** build AC791N estático (CI), no hardware.

## §4 ter — 2026-12-10, por qué `.text.ota_wire_send` (196 B) no se puede tirar

Una lectura anterior dijo que esa sección no tenía quien la llamara y que `--gc-sections` la dejaba pasar. Es
falso, y la causa es una sola palabra: **cola de llamada**. El compilador convierte `return f(...)` en un salto,
no en una llamada, y un salto no dice `call`.

En el ELF de CI (`build/x9/felucca.elf`), `ota_wire_send` (0x201e6be, 0xc4 B) recibe **tres** referencias:

- `ota_send_msg` termina en `goto -17764 <ota_wire_send>` (0x2022c1e), después de restaurar la pila;
- `ota_send_big` termina igual (0x2022d2c);
- un salto interno de su propio cuerpo.

Es el cuerpo compartido de las dos colas: 196 B una vez, en lugar de 196 B en cada llamador. Por eso
`--gc-sections` hace bien en conservarla, y por eso forzar el inline midió **+390 B** en `storage + ota`: el
cuerpo se copió en los dos sitios y el salto compartido desapareció.

**Comprobación de que no hay código muerto en la imagen:** un barrido de todas las funciones del ELF busca
referencias entrantes de `call` y de `goto`; **ninguna** función queda sin referencia. `--gc-sections` no tiene
nada que tirar. Los 4 180 B de `usb + midi` son código vivo.
