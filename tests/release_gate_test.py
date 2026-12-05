#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""Pruebas de la barrera de publicación 3.x (tools/release_gate.py).

(2026-12-05, FASE 1) La regla cambió: un parche de una línea ya publicada se autoriza solo, porque la
política permanente pide que cada fase publique su patch release y que las versiones se queden en la
línea publicada. Abrir una línea nueva sigue exigiendo QG_RELEASE_APPROVED. Las líneas publicadas se
fijan con QG_PUBLISHED_LINES para que la prueba diga lo mismo con tags o sin ellos (un tarball).
"""
import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
GATE = ROOT / "tools" / "release_gate.py"
fail = 0

# el estado que esta prueba mide: 3.2 y 3.3 ya salieron; 3.4 y las siguientes, no
LINES = "2.9,3.0,3.1,3.2,3.3"


def run(version, approved=None, env_approved=None, published=LINES):
    cmd = [sys.executable, str(GATE), version]
    if approved is not None:
        cmd.append(approved)
    env = dict(os.environ)
    env.pop("QG_RELEASE_APPROVED", None)
    if env_approved is not None:
        env["QG_RELEASE_APPROVED"] = env_approved
    if published is not None:
        env["QG_PUBLISHED_LINES"] = published
    else:
        env.pop("QG_PUBLISHED_LINES", None)
    p = subprocess.run(cmd, capture_output=True, text=True, env=env)
    return p.returncode, p.stdout + p.stderr


def check(name, cond, detail=""):
    global fail
    print(f"{name:62s} {'ok' if cond else 'FAIL'} {detail}")
    if not cond:
        fail += 1


rc, out = run("v2.9.7")
check("2.9.7 no necesita aprobación", rc == 0, out.strip())
rc, out = run("v3.0.0")
check("3.0.0 sin aprobación se bloquea", rc == 1 and "QG_RELEASE_APPROVED" in out, out.strip())
rc, out = run("v3.0.0", "true")
check("3.0.0 con true se autoriza", rc == 0, out.strip())
rc, out = run("v3.0.0-rc.1", "1")
check("3.0.0-rc.1 con 1 se autoriza", rc == 0, out.strip())
rc, out = run("v3.0.0", "false")
check("3.0.0 con false se bloquea", rc == 1, out.strip())
rc, out = run("v3.0.0", env_approved="true")
check("3.0.0 con la variable de entorno true se autoriza", rc == 0, out.strip())
rc, out = run("v10.2.0")
check("v10.2.0 abre una línea nueva y exige aprobación", rc == 1, out.strip())
rc, out = run("banana")
check("una versión malformada no se publica", rc == 1, out.strip())
# 1.3.9.1: la compuerta leía sólo tres números, y una versión de corrección se tomaba por malformada.
# `tag-and-publish` terminó antes del tag con SUCCESS aparente (run 44184963995) por esto.
rc, out = run("v1.3.9.1")
check("v1.3.9.1 es una versión y no necesita aprobación", rc == 0, out.strip())
rc, out = run("v1.3.9.1.2")
check("un quinto componente no es una versión", rc == 1, out.strip())

# (2026-12-05) la regla nueva: parche de una línea publicada, sí; línea nueva, no
rc, out = run("v3.3.1")
check("v3.3.1 es parche de la 3.3 publicada y pasa sin aprobación", rc == 0, out.strip())
rc, out = run("v3.2.9")
check("v3.2.9 es parche de la 3.2 publicada y pasa sin aprobación", rc == 0, out.strip())
rc, out = run("v3.0.1")
check("v3.0.1 es parche de la 3.0 publicada y pasa sin aprobación", rc == 0, out.strip())
rc, out = run("v3.4.0")
check("v3.4.0 abre la línea 3.4 y se bloquea", rc == 1 and "línea 3.4" in out, out.strip())
rc, out = run("v3.4.1")
check("v3.4.1 sin una 3.4 publicada se bloquea", rc == 1 and "no tiene ningún tag" in out, out.strip())
rc, out = run("v4.0.0")
check("v4.0.0 abre la línea 4.0 y se bloquea", rc == 1, out.strip())
rc, out = run("v3.4.0", "yes")
check("v3.4.0 con yes se autoriza", rc == 0, out.strip())
# sin líneas publicadas no se autoriza nada nuevo: el lado seguro
rc, out = run("v3.3.1", published="none")
check("sin líneas publicadas, un parche también exige aprobación", rc == 1, out.strip())

print()
if fail:
    print(f"release gate: {fail} check(s) failed")
    sys.exit(1)
print("release gate: passed")
