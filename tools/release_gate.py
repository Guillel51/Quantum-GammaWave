#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""Barrera de publicación para Quantum GammaWave 3.x.

La regla del plan 3.0 es que la versión no se asigna, etiqueta ni publica hasta completar las
fases y las pruebas físicas. El repositorio tenía dos caminos que podían saltarse esa regla:
`tag-and-publish.yml` creaba el tag y el release en cada push a `main`, y un tag manual llegaba
a `release.yml`. Esta barrera es el único punto que ambos consultan.

    python3 tools/release_gate.py v2.9.7                 # permitido (línea 2.x)
    python3 tools/release_gate.py v3.0.0                 # bloqueado: línea nueva
    python3 tools/release_gate.py v9.9.9                 # bloqueado: línea nueva
    python3 tools/release_gate.py v3.3.1                 # permitido: parche de una línea publicada
    QG_RELEASE_APPROVED=true python3 tools/release_gate.py v3.4.0

(2026-12-05, FASE 1) POR QUÉ UN PARCHE DE UNA LÍNEA PUBLICADA PASA SIN APROBACIÓN. La barrera pedía
`QG_RELEASE_APPROVED` para *cualquier* 3.x o posterior, parche incluido, y la política permanente del
propietario (§15 de AGENTS.md) dice lo contrario: cada fase publica su patch release cuando los gates
se cumplen, y las versiones se quedan en la línea publicada (3.3.x) sin abrir una nueva. Con la regla
anterior, corregir un defecto en la línea 3.3 exigía una variable de repositorio que nadie iba a
recordar, y el trabajo se quedaba sin publicar, que es justo el fallo que la regla de release existe
para impedir.

La regla de hoy: una **línea** (major.minor) está publicada si el repositorio tiene al menos un tag de
esa línea (`v3.3.0` publica la línea 3.3). Un parche de una línea publicada se autoriza solo, porque
no inventa una versión ni una línea nueva. Una **línea nueva** (v3.4.0, v4.0.0, v9.9.9) sigue
necesitando `QG_RELEASE_APPROVED`, que es la autorización explícita del propietario para abrirla.
Todo esto es la autorización de *versión*: los demás gates de la cadena de release (build, manifiestos,
coherencia) no se relajan aquí.

`QG_PUBLISHED_LINES` (p. ej. `3.2,3.3`) sustituye la lectura de tags cuando no hay `.git` — un
tarball del código, o un checkout demasiado superficial para ver el tag de la línea.
"""
import argparse
import os
import re
import subprocess
import sys

APPROVED = ("true", "1", "yes")


def version_parts(version):
    """(major, minor, patch[, build]) de `v3.0.0`, `3.0.0`, `v1.3.9.1` o `v3.0.0-rc.1`; None si no lo es.

    El cuarto componente es una versión de corrección (1.3.9.1) y tiene que pasar por aquí: la compuerta
    aceptaba sólo tres números, así que v1.3.9.1 se leía como "no es una versión" y `tag-and-publish`
    terminaba antes del tag sin publicar nada (run 44184963995, 2026-11-17)."""
    m = re.match(r"^v?(\d+)\.(\d+)\.(\d+)(?:\.(\d+))?(?:[-+].*)?$", version or "")
    if not m:
        return None
    return tuple(int(x) for x in m.groups() if x is not None)


def published_lines():
    """Las líneas (major, minor) que el repositorio ya publicó, de sus tags: `v3.3.0` publica la 3.3.

    Sin git (un tarball) o sin tags, `QG_PUBLISHED_LINES=3.2,3.3` es la fuente; sin ninguna de las dos,
    el conjunto queda vacío y todo lo que no sea 2.x necesita aprobación, que es el lado seguro."""
    env = os.environ.get("QG_PUBLISHED_LINES", "").strip()
    if env:
        out = set()
        for item in env.split(","):
            m = re.match(r"^\s*v?(\d+)\.(\d+)\s*$", item)
            if m:
                out.add((int(m.group(1)), int(m.group(2))))
        return out
    try:
        p = subprocess.run(["git", "tag", "--list", "v*"], capture_output=True, text=True, timeout=30)
    except (OSError, subprocess.SubprocessError):
        return set()
    if p.returncode != 0:
        return set()
    out = set()
    for tag in p.stdout.split():
        v = version_parts(tag)
        if v:
            out.add((v[0], v[1]))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("version", help="la versión que el árbol lleva, p. ej. v3.0.0 o v1.3.9.1")
    ap.add_argument("approved", nargs="?", default=os.environ.get("QG_RELEASE_APPROVED", "false"),
                    help="QG_RELEASE_APPROVED: true/1/yes para autorizar una línea nueva")
    a = ap.parse_args()

    parts = version_parts(a.version)
    if parts is None:
        print(f"release gate: '{a.version}' no es una versión vX.Y.Z; no se publica", file=sys.stderr)
        return 1

    major, minor = parts[0], parts[1]
    if major < 3:
        print(f"release gate: {a.version} es anterior a 3.0; se mantiene el camino existente")
        return 0

    if str(a.approved).strip().lower() in APPROVED:
        print(f"release gate: {a.version} autorizada por QG_RELEASE_APPROVED")
        return 0

    # un parche de una línea ya publicada no abre nada nuevo: publica la corrección de esa línea
    is_patch = parts[2] >= 1
    lines = published_lines()
    if is_patch and (major, minor) in lines:
        print(f"release gate: {a.version} es un parche de la línea {major}.{minor}, que ya está publicada")
        return 0

    if is_patch:
        why = f"la línea {major}.{minor} no tiene ningún tag publicado"
    else:
        why = f"{a.version} abre la línea {major}.{minor}"
    print(
        f"release gate: {a.version} necesita QG_RELEASE_APPROVED en {'/'.join(APPROVED)} ({why}). "
        f"No se crea tag ni release: completa las fases, las pruebas de target/WASM/navegador y las "
        f"pruebas físicas, y autoriza la publicación de forma explícita.",
        file=sys.stderr,
    )
    return 1


if __name__ == "__main__":
    sys.exit(main())
