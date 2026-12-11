# Fase 5 — Nuevas posibilidades sonoras: investigación y decisión (2026-12-11)

La fase pedía un motor o una mejora de síntesis nueva. **No se implementó ninguna**: los tres candidatos no caben
en el presupuesto actual y el árbol lo demuestra con números, no con una opinión. Este documento registra la
investigación, las medidas y la condición que hace falta para abrir la puerta.

## 1. Estado real de los diez motores

ANALOG, FM6, PHASE, WHEEL, VOICE, LOFI, DRUM-X, NOISE, WTABLE y ADDTV existen, cada uno con su página EDIT y su
gráfico propio. No hay motor duplicado y no se agregó ninguno.

ANALOG ya tiene filtro de tipo seleccionable (`P_FTYPE`, 8 valores: LP, HP, BP, COMB, VOWEL, SCREAM, NOTCH, SHELF),
implementado como SVF trapezoidal de 12 dB con saturación suave en el lazo.

## 2. Presupuesto medido: por qué un motor nuevo no entra hoy

| Recurso | Medida | Consecuencia |
|---|---|---|
| `P_COUNT` | **127 de 127** ids de 7 bits (el registro de movimiento recorta a 7 bits) | un parámetro 128 no se puede automatizar ni guardar |
| Enforcement | `_Static_assert(P_COUNT < 128)` en `upreset.c`; `P_COUNT > 127u` en dos cargas de `project.c` | el límite no es un comentario: se impone |
| Estado por voz | `voice_t.s[8]`: ANALOG usa 0,1 (filtro), 2 (ruido), 3 (fase de SUB), 4 (TONE) | **5 de 8 ocupados**: 3 libres, y un ladder de 4 polos pide 4 |
| RAM libre | 4 212 B, piso 4 096 → holgura **116 B** | agregar 4 B por voz (18 ranuras) = 72 B come el 62 % de la holgura |
| XIP libre | 6 184 B; 3.4.1 ya gastó 64 B declarados | un EDIT nuevo + kernel + presets no entra sin liberar antes |
| POOL | 9 312 B sobre piso 8 192 | sin holgura para buffers nuevos de modelo físico |

Las dos listas de nombres también están cerradas: `MS_N` = 17 fuentes y `MD_N` = 35 destinos, con
`QG_SRC_N`/`QG_DST_N` en core.h fijados por aserción estática en `mod.c`.

## 3. Candidatos evaluados

### A. Filtro ladder LP24
- **Qué aporta**: 24 dB/octava con resonancia musical y saturación en el lazo; es el carácter que ANALOG no tiene.
- **Qué cuesta**: 4 estados por voz. ANALOG tiene 3 libres (`s[5..7]`) y `s[3]` es la fase del SUB, `s[4]` el TONE.
- **Sin parámetro nuevo**: el TIPO de filtro es una lista de valores, no de ids, así que un `FT_LP4` no gasta
  `P_COUNT`. Es la única puerta abierta de las tres.
- **Bloqueo**: falta un estado por voz. Con `s[5..7]` entra un ladder de **3 polos** (18 dB), no de 4.

### B. Modelo modal / físico compacto
- **Qué aporta**: cuerpos metálicos, cuerdas y materiales con excitación y decaimiento.
- **Qué cuesta**: una banca de resonadores por voz (4–8 estados por voz), más rampa de excitación. No hay estados
  libres ni holgura de RAM para las 18 ranuras.
- **Duplicación**: PHASE, WTABLE y DRUM-X ya cubren metal percusivo y transitorios; sin estados propios, el modelo
  nuevo sonaría a algo que el árbol ya tiene.

### C. Alternativa elegida para una fase futura: ladder de 3 polos en `s[5..7]`
No se implementó en esta fase. Sería el candidato correcto **después** de liberar XIP y un estado por voz, porque
no gasta parámetros, reutiliza el `tsvf_t` y el EDIT de FILTER existente, y su verificación es determinista
(respuesta en frecuencia, estabilidad a RES máximo, DC y clipping).

## 4. Lo que sí se entregó en esta fase

`tests/param_budget_test.py`, en la suite obligatoria:

1. Verifica que el límite de 7 bits sobre `P_COUNT` **sigue impuesto** al compilar (`upreset.c`) y al cargar un
   proyecto (`project.c`, dos caminos).
2. Cuenta y fija las dos listas que la UI y la matriz nombran: 17 fuentes y 35 destinos.
3. Cuenta y fija la lista del TIPO de filtro (`N_FTYPE` = 8 = los `FT_*` de `eng_analog.c`), que es la única vía
   por la que un filtro nuevo puede entrar sin gastar un id.

Un id inventado, una lista que se mueva sola o un límite que se relaje fallan en el acto, antes de que un preset
viejo se rompa.

## 5. Condición para abrir la Fase 5 de verdad

1. **XIP primero**: liberar el `TP`+`GP` (2 113 B) pide 3 232 B de `.bss`; eso abre 2 KB de XIP para el EDIT del
   filtro nuevo.
2. **Un estado por voz**: o se recupera uno de los cinco que ANALOG usa, o se acepta un ladder de 3 polos.
3. **Sin ids nuevos**: el tipo de filtro es la vía; un parámetro 128 exige ensanchar el registro de movimiento a
   8 bits, que es una migración de formato versionada, no un cambio de constante.

## 6. Estado

Sin cambios de firmware. Sin presets nuevos. Sin ahorro de XIP en esta fase. Los márgenes son los del ELF de
`a182b6d5`: RAM 4 212 B libres, POOL 9 312, LOWBUF 3 624, XIP 6 184.
