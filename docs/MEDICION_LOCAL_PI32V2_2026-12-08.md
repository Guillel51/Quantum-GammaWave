# Medir pi32v2 sin gastar una corrida de CI (2026-12-08)

Lo que se buscaba: correr la toolchain pi32v2 en esta máquina para obtener `reach`, el tamaño de la
imagen y las ventanas de memoria en segundos, en vez de esperar ~10 minutos de `target.yml` por cada
intento de recorte de XIP.

## Por qué WSL2 no se puede instalar en esta máquina (medido, no supuesto)

| comprobación | resultado |
| --- | --- |
| `wsl.exe` | no existe (`C:\Windows\System32\wsl.exe` → False) |
| servicio `LxssManager` | no existe |
| `dism /online /enable-feature /featurename:Microsoft-Windows-Subsystem-Linux` | **Error 0x800f080c: el nombre de característica es desconocido** |
| `dism ... /featurename:VirtualMachinePlatform` | el mismo error |
| `Get-WindowsOptionalFeature -Online` (elevado) | **121 características**, ninguna cuyo nombre contenga `Linux`, `Virtual`, `Hyper`, `Lxss` o `Container` |
| `C:\Windows\servicing\Packages` | 3 170 paquetes, **ninguno** `Microsoft-Windows-Subsystem-Linux-*` ni `VirtualMachinePlatform-*` |

La imagen es **Windows 10 Enterprise LTSC, build 19044**, y viene sin los paquetes de WSL: no es que la
característica esté apagada, es que no está en la imagen. Encenderla pide reponer esos paquetes desde un
origen de instalación que coincida con esta edición, cosa que no se hace sin unidad de recuperación y sin
riesgo de dejar el arranque peor de lo que estaba.

El hardware sí puede: Intel Celeron N4020C con `VirtualizationFirmwareEnabled=True`,
`VMMonitorModeExtensions=True` y SLAT. El límite es la imagen de Windows, no la máquina.

## Lo que sí quedó armado: `measure.yml`, una corrida de ~2-3 minutos

`.github/workflows/measure.yml` (`measure (AC791N budgets only)`, `workflow_dispatch`) hace exactamente
lo que se mira en cada intento:

1. checkout, Python, `pip install -r tools/requirements.txt`;
2. la toolchain, de la caché que ya usa `target.yml` (misma clave, mismo lugar);
3. el SDK AC79, cacheado por rama (antes se clonaba en cada corrida: era la mayor parte del tiempo);
4. `python3 tools/build.py`, cuyas líneas de presupuesto van al resumen de la corrida.

No sube artefactos, no commitea, no publica, y no reemplaza a `target.yml`: un cambio que se va a
publicar sigue teniendo que pasar el job completo (segunda build reproducible, emulador, paridad,
manifiestos).

### Corre y da los mismos números (medido)

Run `48179308317` sobre `bae21caf`, **1 min 44 s** de punta a punta (cachés frías: la segunda corrida
las encuentra). Imprimió:

```
ok    image 579472 B; RAM .data+.bss 93512 B of 98304; pool 311200 B, spare 9312 B; LOWBUF 29144 B of 32768
ok    XIP code 471124 B, constants 105664 B
ok    RAM code 3940 B of 6036; calls reach 7928 B past the code's end
FAIL  RAM code reaches only 7928 B past the XIP code's end (< 8 KiB): move RAMTEXT up (app.ld)
```

El run completo de `target.yml` sobre el mismo código (`48172152577`) dio **579 472 / 471 124 / 7 928**,
los mismos tres números. Los dos son builds AC791N en `ubuntu-24.04` con la toolchain del mismo pin: la
clase de medición es la misma, sólo cambia cuánto se espera. Queda en rojo a propósito — el presupuesto
está rojo, y un rojo no se cierra bajando el umbral.

## Las dos maneras de tener un build local de verdad

1. **Una VM con Linux (VirtualBox + Ubuntu)**: no necesita ninguna característica de Windows, usa VT-x
   directamente, y `tools/setup_env.sh` deja la toolchain y el SDK en su sitio dentro de la VM. Cuesta
   una instalación con permisos de administrador y una ISO de ~2.5 GB, y una vez hecha la medición es
   local y sin costo por intento.
2. **Una imagen de Windows con WSL**: reponer los paquetes de la característica, o reinstalar con una
   edición que los traiga (LTSC 2021 con WSL, o Windows 11). Es la única forma de que `sh tools/setup_env.sh`
   corra en el mismo sistema de archivos que este checkout.
