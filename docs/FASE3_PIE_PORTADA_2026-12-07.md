# FASE 3 — la tira de pasos del pie y la portada (v3.3.35 / v3.3.36)

## 1. La tira de pasos: el defecto

El pie dibujaba dieciséis barras desde `ui.bank * 16`. `ui.bank` es la página del cursor de SEQ y sólo cambia
cuando el cursor cambia de página, así que con `P_SLEN` en 32 o 64 la tira del pie se quedaba en los pasos 0..15
mientras la canción pasaba a los siguientes: los pasos nuevos no se veían nunca.

Arreglo: `foot_bank(t)` (ui_draw.c) devuelve `seq_src(t, t->seq_idx) / 16` mientras `song.playing` y el paso
esté dentro de LEN, y `ui.bank` cuando la canción no corre. La firma del pie lleva esa página (`fb * 7u`), así
que el pie se redibuja al cambiar de página aunque el cursor no se mueva.

Comprobado con el estado `roll_len32_p2` del banco de render (LEN 32, `seq_idx` 22, cursor 20): el pie dibuja
los pasos 16..31, con las barras que corresponden a las notas de esa página del roll.

## 2. Lo que se agregó de diseño

- **Pips de página** en los 12 px libres a la izquierda de las barras: uno por página (hasta 4 con LEN 64), el
  de la página mostrada en acento con su filo iluminado. Es la cuenta que el pie no tenía dónde poner.
- **Tres bandas por barra**: cresta iluminada (1 px), primer descenso (2 px) y pie en su propia sombra (3 px),
  en todas las paletas; antes eso sólo existía con el bisel de GAMMAWAVE.
- **Portada**: la versión en `AF_M` (la fuente media) y en blanco; una regla de 60 px con degradado de `T_LINE`
  a `T_ACCENT`; la firma en `AF_S` y `T_MID` debajo. El nombre: GAMMAWAVE con degradado continuo
  `T_THEME -> T_ACCENT` letra a letra (antes cambiaba de color a mitad de palabra).

## 3. Verificación

- Barrido HOST completo: 223 pantallas × 22 paletas + el barrido de páginas y valores. Resultado en
  `build/ui_new/report.txt` (lint y alineación).
- Baseline de píxeles regenerada: `tests/ui_pixels.txt`.
- Capturas revisadas a ojo: `splash` (AMBER) y `roll_len32_p2` (AMBER), el pie ampliado.
- XIP/RAM: medido en el ELF AC791N del CI (`target.yml`), no en host.

## 4. XIP: dos mediciones y por qué hay una 3.3.36

| commit | imagen | XIP libres | piso 2 048 |
|---|---|---|---|
| 16a844c5 (lo que se publicó como 3.3.35) | 582 348 B | 1 958 | **FAIL por 90 B** |
| b25502cb (los dos anillos fuera) | 582 060 B | 2 246 | ok |

El paquete de 3.3.35 salió del primer build, así que el árbol quedó con código que el mapa no aprobaba.
Como un paquete no se puede reescribir bajo el mismo número, este cambio va como **3.3.36** desde b25502cb: mismo
comportamiento, mapa en verde. Los dos anillos que se quitaron se dibujaban antes del cuerpo y quedaban debajo de
él; la portada se ve igual (comparado en la captura del frame `splash` AMBER).
