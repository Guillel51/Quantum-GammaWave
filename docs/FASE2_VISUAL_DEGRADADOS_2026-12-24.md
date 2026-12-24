# FASE 2 visual — identidad de degradado por tema

Clase de cada cifra: **host x86-64** (render del firmware real, no un mockup). No hay unidad física en esta
comparación: ningún número de aquí dice nada de los FPS de la FM-1.

## 1. Qué había

El suelo de página (`ux_ground_rows`, `firmware/src/gfx.c`) recorre dos rampas: el tono del panel (`T_BG` ->
`T_SURF`) y el acento (`T_BG` -> `T_ACCENT`). Todos los temas recorrían **las mismas cuatro cifras** hasta el
mismo punto. Lo único que cambiaba entre temas eran los tokens del tema, nunca la forma del degradado. El suelo
del gráfico (`ground_col`) ya mezclaba `T_THEME`, así que HOME, FX > BUSES, la capa y los paneles del secuenciador
enseñaban menos tema que el gráfico.

## 2. Qué cambió

- `UX_GC[NPALETTES]` en `gfx.c`: una ficha por paleta con cuatro multiplicadores (dos del tono, dos del acento,
  en por ciento de lo que pide cada sección) y en qué color acaba el pie — 0 el acento, 1 el acento con medio
  tema, 2 el tema. Fríos estiran y acaban en cian-sobre-tema; violetas empujan el acento; cálidos lo contienen
  para que Solar Heat no se vuelva el estilo de la consola; PAPER deja los extremos oscuros para que se lea;
  los negros verdaderos acortan las dos rampas.
- `ux_ground_rows` aplica la ficha (cuatro multiplicaciones y, para el pie 1, una mezcla) y pinta el pie en el
  color del tema. `ux_ground_at` aplica **la misma** ficha: el lint de tinta se calcula sobre el color que de
  verdad hay debajo.
- La rampa de tono se inclina hacia el tema una sexta parte de su recorrido en el pie (una mezcla por banda).

Coste: **cero rellenos nuevos**. Todo son multiplicaciones y mezclas sobre las mismas bandas de antes.

## 3. Lo que se midió

| tema | diferencia media por píxel (0-255) | máximo |
|---|---|---|
| QUANTUM | 0,64 | 20 |
| SOLARIS | 0,48 | 14 |
| PAPER | 0,96 | 27 |
| NEBULA | 0,29 | 11 |
| ORGANIC | 0,27 | 10 |
| GRAPHITE | 0,17 | 7 |

Cinco pantallas por tema (HOME, MIXER, FX, SLICER, ARP), antes contra después, con el mismo binario y los mismos
datos. Capturas: `C:\tmp\vis\sheet_<TEMA>.png` (arriba antes, abajo después).

**La conclusión honesta: el cambio es correcto pero pequeño.** Un 0,2–1,0 sobre 255 no es "se ve mejor" en el
sentido que pide la fase. La causa es la cuantización: RGB565 tiene pasos gruesos en los tonos oscuros, y el
suelo es oscuro a propósito, así que una inclinación de 3–10 % cae dentro del mismo escalón y desaparece. Para un
salto visible hay que subir el acento a porcentajes que hoy la fase anterior frenó a propósito (el `bb` va
dividido por dos), y eso se decide con una comparación de contraste y de lint, no con más tabla.

## 4. Estado del lint

Barrido completo en host: **7 569 fotogramas, 0 hallazgos** además de las cinco líneas del auto-test del propio
comprobador (`self-test`), que existen para probar que detecta.

## 5. Lo que falta de la fase

1. Subir el acento del suelo con una comparación medida de contraste (y su lint), que es lo que hace visible la
   identidad de cada tema.
2. Profundidad de los módulos: la placa (`cv_rrect` + `cv_plate_ground`) ya tiene rampa; lo que le falta es canto
   (una fila encendida arriba y una sombra al pie) y eso toca todas las pantallas a la vez.
3. Iconos, medidores y knobs con volumen; indicadores de actividad.
4. Capturas antes/después de todas las pantallas principales y del sitio (`tools/fw_shots.py`).
5. Nada de esto se probó en la FM-1: FPS y latencia siguen sin medir.
