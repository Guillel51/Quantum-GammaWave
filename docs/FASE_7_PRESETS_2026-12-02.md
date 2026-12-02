# FASE 7 — Nueve sonidos nuevos para ADDTV, DRUM y WHEEL (v2.42.12, 2026-12-02)

El pendiente que cerró la fase 5/8: los tres motores que el banco no estaba enseñando. Se añaden **tres sonidos por
motor** —nueve en total—, cada uno en una esquina que las tablas no usaban, y se regeneran las tres bases que dependen
del banco: la tabla de niveles, los contadores y las categorías.

## 1. Los nueve

| motor | sonido | lo que enseña | parámetros que lo definen |
|---|---|---|---|
| ADDTV | `ODD COLUMN` | el espectro abierto del todo sin saturación que lo recorte | SPECTR 118, DRIVE 0 |
| ADDTV | `FURNACE REED` | la saturación dentro del motor aditivo | DRIVE 84, SUB 40, RES 52 |
| ADDTV | `DEEP LATTICE` | el estiramiento de parciales en su extremo | STRETCH 122, SUB 102 |
| DRUM | `RUST KIT` | el plegado de la pastilla, que el banco sólo rozaba | FOLD 62, DRIVE 52 |
| DRUM | `DEEP HOUSE` | la cola larga y grave que ningún kit tenía | DECAY 116, TUNE 38 |
| DRUM | `SWARM KIT` | los tres motores del kit a la vez | MORPH 112, FM 40, NOISE 92 |
| WHEEL | `SUB TONE` | la barra de pedal sola, con swell lento | REG 0, SUB 8 |
| WHEEL | `PERC 3RD` | la percusión delante de la barra | PERC 4, CLICK 70 |
| WHEEL | `BROKEN ROTOR` | el rotor con drive, en mono | ROTOR 2, DRIVE 92, mono |

Los nombres van **al final del blob `PRESET_NAMES`** (`firmware/src/params.c`, offsets 3 182..3 267, blob 3 280 B):
los ids de preset son offsets de byte, así que añadir al final es la única forma de no mover ningún id existente.

## 2. Las puertas

`tests/preset_levels --scan` (C2/C4/C6, velocidad 1/100/127, pool y FX limpios), sobre **311 entradas**:

```
scan: 0 clip at v127, 0 silent at C4/v100, 0 with velocity ignored (v1 and v127 within 0.5 dB) -- ok
```

`tests/preset_audit_test` (estructura y señal de los 311) paró un fallo real antes de la release: `SUB TONE` tenía
**SUB = 14**, fuera del rango **-8..8** del motor WHEEL. Se corrigió a **8** (el máximo del rango); sigue siendo la
barra de pedal sola. Con eso: `0 silent, 0 repeated names, 0 exact duplicates, 0 out of range, 0 with DC above 2 %`.

El empaquetado del banco (`gen_preset_pack.py`, que compara su salida byte a byte con la del compilador) se regeneró
desde cero. Con el pack correcto la puerta de velocidad listó **cuatro** pads de FM6 con KVS 0, no uno: `VIBES`,
`WARM PAD`, `GLASS PAD` y `PAPER ORGAN` (0,3..0,5 dB entre velocidad 1 y 127). Se añaden a la lista declarada de
`tests/preset_levels.c` con su nombre, como estaba `PAD`. El umbral de 0,5 dB no se tocó: otro sonido que lo cruce
sigue siendo rojo.

## 3. El slot, que no daba para más

Con los nueve sonidos el slot de aplicación quedaba en **1 814 B libres** contra el suelo de **2 048 B** de
`tests/resources_test.py`: el banco de 302 ya vivía con 2 062 B, así que no había margen. Se liberó espacio en vez de
mover el suelo.

`tools/gen_aa_icons.py` ya tenía la herramienta: `NOT_DRAWN` (hoy sólo `tape`) son nombres que siguen en el enum pero
no se rasterizan. Catorce celdas no las dibuja ninguna pantalla, página ni test:

- las cinco baterías (`x_bat0/1/3/4/chg`), sustituidas en v1.12.2 por la batería dibujada en `ui_draw.c`;
- `x_usb`, `x_hpf`, `x_tstop`, `x_freeze`, retiradas con la capa PERFORM;
- `x_oct_up` / `x_oct_dn`, `x_matrix`, `x_gauge`, `x_dyn`.

Resultado: 16 px **37 → 32 celdas**, 24 px **8 → 3**, iconos **7 977 → 7 275 B** (**702 B** devueltos). Imagen
**581 800 B de 584 306**, **2 506 B libres**, suelo intacto en 2 048.

## 4. La tabla de niveles y su causa

`build/preset_levels --csv` → `tools/gen_preset_levels.py`. El generador corrige cada sonido contra la mediana del
banco, y la mediana se movió al entrar nueve sonidos: **38 entradas se mueven un paso** (±1, ~0,1 dB). Las mayores:

| entrada | antes | ahora | causa |
|---|---|---|---|
| ANALOG 62 | 125 | 127 | la mediana subió con los nueve sonidos |
| ANALOG 63 | 108 | 112 | idem |
| FM6 31 | 116 | 113 | idem |
| ADDTV 10 | 121 | 127 | idem, y el banco aditivo tiene tres sonidos más |
| NOISE 0 | 104 | 100 | idem |

Las nueve nuevas entran con su medida: WHEEL **93 / 93 / 95**, DRUM **93 / 82 / 106**, ADDTV **115 / 111 / 87**.
Ningún sonido queda fuera del alcance del fader (el generador lista los que lo estarían y no hay ninguno nuevo).

## 5. Categorías y contadores

`tools/gen_preset_categories.py build/gen/preset_cats.h` reescribe `docs/PRESET_CATEGORIES.md`,
`web/preset_categories.json` y `build/gen/preset_cats.h`: **309/309** con una categoría primaria (12 categorías,
156 B de nibbles). `PRESET_N_*`: ANALOG 73, PHASE 34, LOFI 29, FORMANT 25, **WHEEL 25**, **DRUM 21**, NOISE 24,
FM6 37, WTABLE 26, **ADDTV 17** — 311 entradas, 309 navegables.

`tests/preset_library_test.py`: WHEEL 25, DRUM 19 navegables (+2 legacy), ADDTV 17, `TOTAL = 309`, los tres kits
nuevos en `DRUM_KEEP`. `tests/preset_categories_test.py`: 309/309. `tests/preset_slots_test.py`: 319 presets leídos,
todos dentro de sus seis slots.

## 6. Comprobaciones de esta fase

- `./build.sh` (dos veces: pack y niveles) y `./build.sh --release 2.42.12`: verdes, **581 800 B**, 2 506 B libres.
- `tests/preset_levels --scan`: 0 recortes, 0 mudos, 0 velocidades ignoradas.
- `tests/preset_audit_test` + `tools/preset_audit.py --fingerprint`: 0 fallos, 5 808 pares medidos, ninguno por
  debajo de 0,05 (ningún sonido nuevo es una copia de otro).
- `tests/preset_library_test.py`, `preset_categories_test.py`, `preset_slots_test.py`, `resources_test.py` (13/13).
- `tests/ui_render` + `tests/ui_pixels.py --update`: 3 465 fotogramas, base regrabada porque el navegador de presets
  lista nueve sonidos más y la cabecera lleva la versión nueva; después, base idéntica.
- `make_release.py --sync/--check` y `coherence_check.py`: verdes.

Lo que **no** se ha comprobado: no hay unidad FM-1 en este host; todo lo anterior es x86-64 y el build AC791N. Nadie
ha escuchado los nueve sonidos: las puertas miden recorte, silencio, velocidad, estructura y nivel, no timbre.
