# Qué eran las tres pantallas de error, y qué se corrigió (2026-12-12)

El dueño reportó tres pantallas de error seguidas, ninguna con información útil. Esto es lo que el código dice y lo
que se cambió. Clase de cada afirmación: lectura de fuente y compilación host; **nada aquí se verificó en la unidad**.

## 1. Por qué las pantallas salían vacías

`firmware/src/main.c`, `crl()`, desde `098a3ee1` (v3.4.5):

```c
static void crl(char *b, uint32_t y) { crl(b, y); }
```

Es la función que dibuja cada línea de las dos páginas del reporte, y se llamaba a sí misma sin caso base. La
primera línea entraba en recursión hasta agotar la pila. Las versiones publicadas v3.4.5 a v3.4.11 llevan ese
cuerpo, así que en la unidad la pantalla de crash nunca se dibujó: lo que se ve es el título y el fondo, una o dos
veces, y el reinicio. Corregido en `d1ddb3b2` (v3.4.12), con `tests/no_self_call_test.py` como guarda.

## 2. Por qué eran TRES pantallas

`fm1_fault()` dibuja dos páginas (la causa y la traza de saltos), 3,5 s cada una, y reinicia:

```c
crash_page(c, 0u); crash_hold(3500u); crash_page(c, 1u); crash_hold(3500u); fm1_reboot();
```

Con `crl()` recursiva, cada página se quedaba en el título. Un fallo que se repite al volver a arrancar —o un
watchdog que reinicia mientras la página está en pantalla— produce la tercera. No son tres errores distintos: son
la misma excepción y un reinicio encadenado.

## 3. Lo que se añadió para que el reporte sirva

1. **Se vuelve a dibujar** (v3.4.12). Y si el reinicio fue por watchdog, el arranque siguiente muestra el registro
   del cuelgue: dos páginas, cinco y cuatro segundos, antes de que el splash toque el panel. Sólo después de un
   watchdog: un reinicio por fallo o por actualización es `SOFT` y no distingue nada, así que no se repite un
   reporte viejo en cada encendido.
2. **Id del incidente**: `ID 12345678`, sacado del número de arranque, del PC y del tiempo en marcha. Dos fotos con
   el mismo id son el mismo incidente.
3. **Región del PC**: `XIP` (0x02000000-0x020FFFFF), `RAM` (0x01C00000-0x01C7FFFF), `OTHER`, y `N/A` cuando el
   registro no trae PC. No se inventa una función: sin el ELF que corresponde, la región es lo que se puede probar.
4. **Un cuelgue no es un fallo sin causa**: `CAUSE HANG (WATCHDOG)` en vez de `NO CAUSE BITS`.
5. **Lo que falta se dice**: `SP N/A` cuando el registro no tiene pila.

Lo que el reporte sigue mostrando, y ya existía: causa (`STACK LIMIT`, `BAD WRITE`, `PC OUT OF RANGE`, `INVALID BUS
ACCESS`, `MMU`, `INTERRUPT`), vector por nombre, núcleo, etapa del bucle principal, página, `PC`, `RETS`, `EMU`,
`DBG`, `SP`, uso de pila, número de arranque, tiempo en marcha, `EARLY`, causa del reset, y en la segunda página la
traza `ETM0..3`, `PC/RETS`, `PAGE/HOME`, `PSR`, `ICFG` y los últimos cuatro eventos (`BOT`, `PST`, `ENG`, `FX`,
`SCR`, `VOI`, `MID`, `PAT`, `TRA`, `SAV`, `DRM`, `MEN`).

## 4. Persistencia

El registro vive en `.noinit` (`hal/fm1_crash.h`): sobrevive a un reset y no se toca en el arranque salvo el bloque
que lo escribe para un watchdog. Mostrarlo no lo modifica, así que una segunda vuelta por el reporte lee lo mismo.
`NOINIT` y los datos de recuperación no cambian de tamaño.

## 5. Pruebas ejecutadas y no ejecutadas

Ejecutadas (host x86, análisis de fuente):

- `tests/no_self_call_test.py`: falla sobre el `main.c` de `b13fe5de` (encuentra `crl`), pasa en este árbol.
- `tests/crash_report_test.c`: decodificación, prioridad de causas, nombres, anillo del registro, barrido de pila, y
  lo nuevo: región del PC, `N/A` sin PC, id estable y distinto por PC y por tiempo. Pasa.
- Compilación de `firmware/src/felucca.c` con clang host: sin errores.

No ejecutadas:

- **unidad física**: nunca se prueba ni se escribe en el FM-1 del dueño.
- **fallo provocado en el equipo**: no hay forma segura de provocarlo aquí; el diagnóstico se valida leyendo el
  código y las funciones puras.
- **build AC791N**: no hay toolchain pi32v2 en este host; el tamaño lo da `target build`.
