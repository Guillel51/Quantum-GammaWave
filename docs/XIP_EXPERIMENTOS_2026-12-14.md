# XIP y REACH (2026-12-14): dos experimentos nuevos, los dos medidos y descartados

Cada experimento fue una rama desechable, un `target.yml` despachado y el ELF del AC791N leído. Ninguno entró en
`main`: los dos empeoraron o los rechazó la herramienta.

## 1. Qué mide REACH (para no confundir regiones)

`tools/budget.py` lo calcula así:

```
reach = _rt_start + 0x400000 - code_end
```

Es decir: **REACH sólo crece si `code_end` retrocede**, o sea si encoge el **código** de `.text`. Las constantes
viven después del código: quitar una constante libera XIP del hueco de la aplicación, pero **no** amplía un solo
byte de REACH. Cualquier cambio futuro que sólo toque constantes no puede presentarse como mejora de REACH.

## 2. Experimento A — `-mllvm -enable-merge-functions`

**Hipótesis.** `--icf=all` no existe en el `ld` de Jieli (`ETAPA 1`, 2026-12-07), pero LLVM puede fusionar
funciones con el mismo código máquina en el backend. Si el árbol tiene gemelas, aquí saldría el ahorro.

**Resultado:** el compilador **no conoce la opción**. El build murió en el primer objeto:

```
clang (LLVM option parsing): Unknown command line argument '-enable-merge-functions'.
```

Run `49255327098`, rama `measure/mergefunc`, borrada. No hay ahorro que medir: esta versión de clang no trae el
paso de fusión. Se descarta sin más.

## 3. Experimento B — quitar `--sort-section=alignment` del enlazador

**Hipótesis.** El linker ordena las secciones por alineación, y cada cambio de alineación mete relleno entre
funciones pequeñas; quitar la ordenación podría recuperar ese relleno.

**Resultado:** el build enlaza, pero **el gate de márgenes se pone rojo** en el paso
«el margen de cada ventana, antes de llegar al límite» (run `49256104506`, rama `measure/sortalign`, borrada). La
ordenación por alineación no es relleno desperdiciado: es lo que mantiene el reparto que el gate vigila. Se
descarta; no se tocó el umbral para hacerlo pasar.

## 4. Lo que ya estaba medido y no se repite

| Técnica | Resultado anterior | Estado |
|---|---|---|
| `-flto` | 7 144 B por encima del hueco | fuera |
| `-O2` | 116 068 B por encima | fuera |
| `-inline-threshold` 0 | imagen idéntica byte a byte | sin efecto, se queda en 1 |
| `-fmerge-all-constants`, `-fomit-frame-pointer`, `-fno-stack-protector` | **0 B** en el ELF de v3.4.18 | fuera desde v3.4.24 |
| `--icf=all` | el linker no lo conoce | imposible |
| Duplicación de funciones y de bloques | 0 B (tres búsquedas con `tools/xip_audit.py` y `tools/xip_blocks.py`) | nada que recuperar |
| Iconos sin dibujar, fuentes, `aag_t` | ya al mínimo | nada que recuperar |

## 5. Estado de esta fase

- **XIP liberado: 0 B.** Dos experimentos, dos rechazos con su causa medida.
- **REACH: sin cambio**, por lo mismo: no hubo código menos.
- **Pendiente que sigue abierto** (de la fase anterior): v3.4.29 sin etiqueta. El árbol está en `66f4618c` y la
  única acción pendiente es dejar terminar su cadena y empujar `git tag -a v3.4.29`.
- Las ramas `measure/mergefunc` y `measure/sortalign` se borraron, en local y en el remoto.

## 6. Qué queda por probar, con hipótesis concreta

1. **Ordenar `.text` por frecuencia de llamada desde `.ram_text`** en `firmware/app.ld`: no cambia el tamaño, pero
   acerca los destinos lejanos. Pide la lista de llamadas RAM→XIP del `.dis` y un script que la produzca; es la
   única vía que conozco para subir REACH sin código menos.
2. **`-mllvm -align-all-functions=1`** en una rama: alinea todas las funciones, lo que normalmente cuesta, pero en
   pi32v2 el salto corto puede pagarlo. Se mide o no se usa.
3. **Cadena de llamadas pequeñas**: el audit ya dice que no hay bloques repetidos; lo que no está medido es cuántas
   funciones de 12–24 B podrían fundirse a mano en una tabla de punteros. Es trabajo de fuente, no de flags.
