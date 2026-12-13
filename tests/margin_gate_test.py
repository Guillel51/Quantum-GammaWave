#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""EL GATE DE MARGEN, CONTRA DOS IMÁGENES REALES (FASE 4 2026-12-11).

`tools/margin_gate.py` se juzga acá con dos ELF AC791N reales que el repositorio lleva comprimidos en
`tests/data/`: el de v3.3.45 y el de v3.4.0. No hay JSON inventado en las comparaciones principales: cada caso
corre `tools/resource_map.py` y `tools/budget.py` sobre la imagen de verdad, que es lo que el gate lee en el CI.

Lo que se pide:

  1. el gate **ve** el crecimiento real: con el baseline de 3.3.45, la imagen de 3.4.0 pierde margen de XIP y
     FALLA si el cambio no lo declara;
  2. con `--allow-growth XIP=<lo medido>` el mismo par PASA: es como se autoriza un cambio que gasta margen;
  3. una ventana por debajo de su `floor` FALLA aunque el baseline no diga nada;
  4. una ventana por encima del `floor` pero por debajo del `reserve` de budget.py FALLA (la reserva no es el piso);
  5. un módulo por encima de su `cap` FALLA;
  6. un módulo que crece contra el baseline sin declararlo FALLA.

Los casos 3 a 6 parten de la medición real y le cambian un número a mano: el ELF es real, la trampa es el número.

Clase de evidencia: HOST (llvm-readelf / llvm-objdump sobre ELF del build AC791N). No es una unidad.

    python3 tests/margin_gate_test.py
"""
import gzip
import json
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DATA = ROOT / "tests" / "data"
OLD = DATA / "ac791n-3.3.45.elf.gz"
NEW = DATA / "ac791n-3.4.0.elf.gz"

bad = 0


def say(what, ok, detail=""):
    global bad
    print("margin: %-62s %s%s" % (what, "ok" if ok else "FAIL", (" -- " + detail) if detail else ""))
    bad += not ok


def tool(*names):
    for n in names:
        exe = shutil.which(n)
        if exe:
            return exe
    return None


OBJDUMP = tool("llvm-objdump", "objdump")
READELF = tool("llvm-readelf", "readelf")


def unpack(gz, into):
    out = Path(into) / gz.name.replace(".gz", "")
    with gzip.open(gz, "rb") as f, open(out, "wb") as g:
        shutil.copyfileobj(f, g)
    # budget.py reads `<elf>.syms` next to the image, and refuses a stale one: write it from this very ELF
    syms = out.with_suffix(".syms")
    syms.write_text(subprocess.run([OBJDUMP, "-t", str(out)], capture_output=True, text=True, check=True).stdout)
    os.utime(syms, None)
    return out


def measure(elf, tmp):
    res = Path(tmp) / (elf.stem + ".resources.json")
    bud = Path(tmp) / (elf.stem + ".budget.json")
    r = subprocess.run([sys.executable, str(ROOT / "tools" / "resource_map.py"), "--elf", str(elf),
                        "--json", str(res)], capture_output=True, text=True)
    if r.returncode:
        raise SystemExit("margin test: resource_map failed:\n" + r.stderr[-800:])
    b = subprocess.run([sys.executable, str(ROOT / "tools" / "budget.py"), "--elf", str(elf), "--json"],
                       capture_output=True, text=True)
    if b.returncode:
        raise SystemExit("margin test: budget failed:\n" + b.stderr[-800:])
    bud.write_text(b.stdout)
    return res, bud


def gate(res, bud, baseline, allow=()):
    cmd = [sys.executable, str(ROOT / "tools" / "margin_gate.py"), "--resources", str(res), "--budget", str(bud),
           "--baseline", str(baseline)]
    for a in allow:
        cmd += ["--allow-growth", a]
    r = subprocess.run(cmd, capture_output=True, text=True)
    return r.returncode, r.stdout


def doctor(path, fn):
    d = json.loads(Path(path).read_text())
    fn(d)
    p = Path(str(path) + ".doctored")
    p.write_text(json.dumps(d))
    return p


def no_old_cap(j):
    """The absolute cap of today, neutralised on an image from an older release: the bucket moves with the
    tree's file names, not with the ELF. Says the number instead of hiding it."""
    for name, m in (j.get("modules") or {}).items():
        if m.get("cap") is not None and m["xip"] > m["cap"]:
            print("margin: nota -- %s mide %d B en la imagen 3.3.45, %d B sobre el cap de hoy: el balde se "
                  "mueve con el arbol, no con la imagen" % (name, m["xip"], m["xip"] - m["cap"]))
            m["cap"] = m["xip"]


def main():
    if not OBJDUMP or not READELF:
        print("margin: blocked -- no readelf/objdump on PATH (the AC791N toolchain has them)")
        return 0
    for f in (OLD, NEW):
        if not f.exists():
            print("margin: blocked -- %s is missing" % f.name)
            return 0
    tmp = tempfile.mkdtemp(prefix="qgt_margin_")
    try:
        old = unpack(OLD, tmp)
        new = unpack(NEW, tmp)
        res_old, bud_old = measure(old, tmp)
        res_new, bud_new = measure(new, tmp)
        base = Path(tmp) / "baseline.json"

        rc, out = gate(res_old, bud_old, base, ())
        # (v3.4.24) LA MISMA DERIVA QUE EL CASO 2, UN RELEASE MAS ATRAS. budget.py atribuye cada funcion al archivo
        # que la define HOY, asi que una definicion mudada desde v3.3.45 cae en "core + unattributed": esa imagen
        # mide 60 524 B contra el cap de hoy de 60 400, con el ELF intacto y sin que este commit moviera un byte.
        # El cap absoluto de hoy no puede juzgar la imagen de otro release, igual que en el caso 2: se neutraliza,
        # se dice en la nota, y el gate sigue probando lo suyo (una medicion real que pasa).
        bud_old_pass = doctor(bud_old, no_old_cap)
        # --write is the only way to make a baseline, and it refuses one that does not pass: the first is empty
        w = subprocess.run([sys.executable, str(ROOT / "tools" / "margin_gate.py"), "--resources", str(res_old),
                            "--budget", str(bud_old_pass), "--baseline", str(base), "--write", "--commit", "3.3.45"],
                           capture_output=True, text=True)
        say("the baseline is written from the 3.3.45 image (a build that passed every gate)",
            w.returncode == 0 and base.exists(),
            (w.stderr or w.stdout).strip().splitlines()[-1] if (w.stderr or w.stdout).strip() else "")
        if not base.exists():
            return 1

        b = json.loads(base.read_text())
        xip_new = b["windows"]["XIP"]["free"]

        # 1. the real pair: the 3.3.45 image spends (or frees) XIP against 3.4.0, and the gate sees the number
        rc, out = gate(res_new, bud_new, base, ())
        bo = json.loads(Path(bud_new).read_text())
        new_free = [r for r in bo["rows"] if r["window"].startswith("XIP")][0]["free"]
        spent = xip_new - new_free          # >0: 3.4.0 leaves less XIP free than 3.3.45 did
        say("3.4.0 spends XIP margin against 3.3.45 and the gate refuses it silently",
            (rc == 1 and "consume margen" in out) if spent > 0 else (rc == 0),
            "spent %d B" % spent)

        # 2. declared, the same pair passes: the window AND every module that grew, each with its own measurement
        bm = json.loads(Path(bud_new).read_text()).get("modules", {})
        allow = ["XIP=%d" % max(spent, 1)]
        allow += ["%s=%d" % (n, bo["modules"][n]["xip"] - b["modules"][n]["xip"])
                  for n in bo.get("modules", {}) if n in b.get("modules", {})
                  and bo["modules"][n]["xip"] > b["modules"][n]["xip"]]
        # (2026-12-13) LA IMAGEN DEL FIXTURE ES MAS VIEJA QUE EL ARBOL QUE NOMBRA SUS SIMBOLOS. budget.py atribuye
        # cada funcion al archivo que la define HOY: una definicion renombrada o borrada desde v3.4.0 cae en
        # "core + unattributed", que se mueve con el arbol y no con la imagen. Medido: 60 B por encima del cap en
        # esta imagen, con la imagen intacta. Este caso prueba la regla 3 (el gasto declarado se autoriza), no la
        # regla 4 (los caps), que tiene su propio caso abajo con los numeros reales de esta misma imagen. Un cap
        # absoluto de hoy no puede juzgar una imagen ajena: se neutraliza aca, se dice, y se sigue.
        def no_cap(j):
            for name, m in (j.get("modules") or {}).items():
                if m.get("cap") is not None and m["xip"] > m["cap"]:
                    print("margin: nota -- %s mide %d B en la imagen 3.4.0, %d B sobre el cap de hoy: el balde "
                          "se mueve con el arbol, no con la imagen" % (name, m["xip"], m["xip"] - m["cap"]))
                    m["cap"] = m["xip"]
        bud_pass = doctor(bud_new, no_cap)
        rc2, out2 = gate(res_new, bud_pass, base, tuple(allow))
        say("the same pair passes when the spend is declared (--allow-growth)",
            rc2 == 0 and "FAIL" not in out2, ", ".join(allow))

        # 3. a region below its floor fails, whatever the baseline says
        d = doctor(res_new, lambda j: j["regions"]["RAM"].update(free=1024))
        rc3, out3 = gate(d, bud_new, base, ())
        say("a window below its floor fails", rc3 == 1 and "suelo" in out3)

        # 4. above the floor but below budget.py's reserve also fails: the reserve is not the floor
        d = doctor(bud_new, lambda j: [r.update(free=1200) for r in j["rows"] if r["window"].startswith("POOL")])
        rc4, out4 = gate(res_new, d, base, ("POOL=999999",))
        say("a window under its reserve fails, above the floor or not", rc4 == 1 and "reserva" in out4)

        # 5. a module over its cap fails
        d = doctor(bud_new, lambda j: j["modules"]["engines"].update(xip=j["modules"]["engines"]["cap"] + 1))
        rc5, out5 = gate(res_new, d, base, ("XIP=999999",))
        say("a module over its cap fails", rc5 == 1 and "por encima de su tope" in out5)

        # 6. a module that grows against the baseline without declaring it fails
        d = doctor(bud_new, lambda j: j["modules"]["graph (the pages)"].update(
            xip=j["modules"]["graph (the pages)"]["xip"] + 64))
        rc6, out6 = gate(res_new, d, base, ("XIP=999999", "graph (the pages)=0"))
        say("a module that grows without declaring it fails", rc6 == 1 and "crece sin decirlo" in out6)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)

    print("margin: %s" % ("all passed" if not bad else "%d FAILED" % bad))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
