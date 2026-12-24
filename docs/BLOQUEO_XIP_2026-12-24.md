# Bloqueo del build AC791N: XIP pasado por 1 362 B (2026-12-24)

Clase de evidencia: `[CI]` (run 51529474843, job `AC791N build + memory budgets + manifest`) y `[HOST]`
(lectura de los PPM del barrido). **No hay unidad FM-1 y no hay paquete publicado.**

## 1. Lo que arreglé de la cadena

Dos corridas rojas de esta rama morían **antes de compilar**, en gitee. Las dos causas, y lo que cambió:

| síntoma | causa | arreglo |
|---|---|---|
| `could not clone the AC79 SDK branch ... from gitee` (job de paridad) | clonaba el SDK entero (1,1 GB) y usaba **un** archivo; el propio `tools/get_ac791n.py` dice que el build solo enlaza tres blobs del SPL | clon eliminado; el job usa los blobs que ya escribe la acción compartida y los verifica con `--check` |
| `could not fetch the pinned AC79 SDK blobs from gitee` | el script reintentaba **entero**: un solo corte mandaba el run otra vez a gitee por los dos archivos que ya estaban verificados | cada archivo reintenta 4 veces con espera (0/5/15/30 s); el pin no se relaja: cada byte se compara con `build.SDK_SHA256` antes de escribirse |

Resultado en el run 51529474843: el job `FELUCCA_FLASH=0 build (no storage, no OTA)` **pasa**, y el job de
build llega a compilar y enlazar. La red dejó de ser el bloqueo.

También se liberaron **7 GB** de disco (34 GB de `build/` en vez de 41): copias viejas de barridos
(`ui_v2`, `ui_fm4`, `ui_new2`, `ui_new3`, `uiA`, `uiB`), todas regenerables.

## 2. El bloqueo que queda, con su número

```
pi32v2/bin/ld: build/felucca.elf section `.ram_text' will not fit in region `XIP'
pi32v2/bin/ld: region `XIP' overflowed by 1362 bytes
```

No es un fallo intermitente ni de red: la imagen de esta rama **no entra** en la región XIP con el
toolchain fijado (`jieli-linux-toolchains-20260730.1`). Sin ELF no hay `budget.py`, ni `ram_holes.py`, ni
`bootpack`, ni paquete, ni release. La configuración `FELUCCA_FLASH=0` sí enlaza: el exceso vive en la
mitad de almacenamiento/OTA.

Lo que la fase 4 (seis pistas) y la fase visual agregaron a esa mitad no está medido por módulo, porque la
medición que lo dice (`build/budget.json`) sale del ELF que no se generó. Esa es la primera tarea de la
próxima sesión: **1 362 B de dieta medidos**, en este orden:

1. `tools/budget.py --json` sobre un ELF que enlace, para nombrar el módulo que creció (no adivinarlo).
2. Empezar por la mitad de almacenamiento/OTA, que es la que desborda: la fase 3 ya subió `"storage + ota"`
   de 8 a 16 y las pantallas FAILED de UPDATE.
3. La tabla `UX_GC` de la fase visual (135 B) y su código: si la dieta no llega, es lo primero que se
   devuelve, porque su efecto medido es 0,2–1,0 sobre 255 por píxel y el margen vale más.
4. Nada de mover topes ni de recortar voces o motores: el desborde se paga con bytes, no con funciones.

## 3. Estado de la entrega

- Seis pistas: **implementadas**, compiladas en la configuración sin almacenamiento, y su UI pasa el barrido
  completo (232 pantallas × 27 paletas, 0 hallazgos de lint, 4 503 910 medidas de alineación, 0 fuera).
- Release: **no publicada**. Un paquete sin build de destino no existe, y §10 no admite sustituto.
- Unidad física: nada medido, como siempre.
