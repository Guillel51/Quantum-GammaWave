# Fase 2 — preparación arquitectónica para seis pistas

Clase de las mediciones de este documento: **AC791N, estático** (ELF del corredor de `30ea6365`, `tools/part_cost.py`,
`tests/target_budget.py`). No hay cifras de la unidad física.

## Lo que ya está preparado

`NPART` **fue 6 y la Fase 1 lo bajó a 5** (`core.h`): cuatro y cinco son las que suenan y cinco es el techo. Todo el
código que cuenta pistas lo hace por `NTRK` (= `NPART`), no por literales: hay **68** referencias a `[NTRK]`/`[NPART]`
en los `.c` y las estructuras (`trk[]`, `eng_arena`, `comb_buf`, `tf_ic1/tf_ic2/tf_side`, `mp_seen`, `comb_p16`) se
dimensionan por esa constante. `VPOOLN` es `NVOICE + NPART`, o sea que el pool crece con la sexta pista sin tocar el
reparto de las 12 voces compartidas.

Cuando se quitó la sexta pista, las teclas de los efectos del layer FX no se movieron: `FX_KEY0 6u` existe para que
`G#4 VIBRATO` y las que siguen conserven su lugar. Ese es el tipo de límite oculto que la fase pedía buscar, y ya está
resuelto y documentado en el código.

## Lo que falta, y es memoria, no arquitectura

Una pista más cuesta **4 448 B**: 4 248 B de estructuras en RAM (2 008 `trk` + 1 216 `eng_arena` + 1 024 de estados
sueltos) y 200 B de pool (un slot más de `VPOOLN`).

Con **seis** partes (`tools/part_cost.py --parts 6`):

```
RAM .data+.bss 92076 de 98304 (piso 4096)   ->  2132 B por encima del piso
pool           318816 de 327680 (piso 8192) ->   672 B por encima del piso
lowbuf         26840 de 32768 (piso 1024)   ->  4904 B por encima del piso
```

**Entra, con el pool como límite.** 672 B no es margen para trabajo real: un buffer más en el pool y la sexta pista
deja de entrar. Por eso esta fase **no enciende** la sexta pista en producción.

## El buffer que decide: `comb_buf`

`voice.c`: `static int16_t comb_buf[NTRK][COMB_LEN]` con `COMB_LEN 512`, en `.pool` — **1 024 B por pista**, 5 120 hoy
y 6 144 con seis. Es el COMB del filtro auxiliar de cada pista (`COMB` es uno de los tipos de `tf_*`, junto a LP/HP/BP).

Tres caminos, con su coste y su riesgo:

1. **Rings compartidos con política** (p. ej. tres rings y el que se queda sin uno cae a LP hasta que se libere uno):
   devuelve ~3 KB al pool. **Riesgo**: cambia el sonido de las pistas que usan COMB a la vez, y eso hay que medirlo con
   la unidad o con los golden de audio.
2. **Rings perezosos**: tomar el ring de un pool propio la primera vez que la pista elige COMB. Devuelve lo mismo sin
   tocar la política, pero el pool de rings tiene que alcanzar para el peor caso o hay que decidir qué pasa cuando no.
3. **`COMB_LEN` más corto**: no se toca. Baja el retardo máximo del COMB: es audio, no memoria.

Ninguna es un cambio de cinco minutos y ninguna se puede validar sin medir el audio, así que quedan para la fase
siguiente, que es exactamente lo que esta fase pide: preparar y abaratar, no encender.


## La auditoría de seis pistas, ejecutada: dos límites ocultos que el compilador ya declaraba

`core.h` acepta ahora `-DNPART=6`, así que la preparación se mide compilando, no leyendo. Con cinco pistas todo compila
(`FIVE_OK`); con seis, **dos aserciones estáticas del árbol fallan y nombran el problema exacto**:

```
firmware/src/fx.c:2767       static assertion failed: 6 <= 5   ->  MC_PM holds one bit per part
firmware/src/ui_graph.c:5464 static assertion failed: (3 + 47 * (6 - 1)) + 46 <= 240
                                                                 ->  the mixer's columns fit the panel
```

1. **`MC_PM` tiene un bit por pista.** La máscara con la que core 0 le dice a core 1 qué pistas renderizar no puede
   direccionar una sexta: se quedaría fuera del reparto entre núcleos sin que nada lo dijera. Ensanchar la máscara es
   el cambio de concurrencia que pide la fase, y hay que hacerlo con el handshake (`fm1_mc_job_busy`) a la vista.
2. **El MIXER no entra con seis columnas.** Con cinco son 3 + 47 x 5 + 46 = 284 px... sobre 240: el layout de cinco ya
   está al límite y la sexta columna no cabe. Necesita un rediseño de la página (columnas más angostas o dos filas),
   que es trabajo de UI con píxeles que revisar.

Ninguno de los dos es memoria: son los riesgos arquitectónicos que la fase dice no esconder. Con ellos abiertos, la
sexta pista no se enciende, y la aserción está ahí para que nadie la encienda por accidente.
## Núcleos: lo que se movió y lo que no

La frontera sigue como está (core 0: pistas 1–3, buses, efectos y pantalla; core 1: pistas 4–5). **No la moví por
intuición**: sin poder leer los contadores de carga de cada núcleo en la unidad, una frontera nueva es una suposición
distinta, no una mejora. Lo que sí se midió: `mix_part()` ya salta una pista sin voces, sin cola y sin fundido, así que
una sexta pista en reposo cuesta el reloj del LFO y la matriz, no el buffer ni el filtro.
