#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""P0 FASE 2/5: la secuencia concreta de la traza v3.6.30, reproducida sobre el ELF archivado.

No es una prueba genérica: cruza las seis direcciones de la captura, el orden de llamadas de cv_begin y
el valor viejo de RETS. Fija lo que sí se puede demostrar:

  1. PC 0x0207330C = isr_timer5+2; el wrapper guarda {psr, rets, reti}, luego {r3-r0}, y llama a
     fm1_timer5_irq. No es isr_alnk0 (0x0207331A).
  2. RETS 0x02000388 = lcd_sync+0x16, retorno de call fm1_lcd_wait. lcd_sync guarda rets en su prólogo
     y restaura PC en el epílogo: no restaura rets. Por eso, después de volver de lcd_sync, cv_begin
     entra al bucle de llenado con RETS todavía en 0x02000388. La tarea interrumpida estaba en el
     bucle de cv_begin (TR2/TR3), no dentro de fm1_lcd_wait.
  3. cv_begin llama lcd_sync, acota h = CV_MAX / w y llena cv_buf con un bucle de palabras de 32 bits.
     Con w=240: h=124, n=29760, n>>1=14880 palabras, bytes=59520; cv_buf (0x01C2ADE8) + 59520 =
     0x01C39668, dentro de .pool (fin 0x01C6AC9C). Sin overflow.
  4. El contrato de render queda cerrado: ninguna función alcanzable desde ui_draw/ui_leds usa
     project_used()/project_recall_slot()/proj_import() ni project_name().
"""
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
ART = ROOT / "artifacts" / "forensics" / "v3.6.30"
SRC = ROOT / "firmware" / "src"

fails = []


def check(cond, msg):
    if not cond:
        fails.append(msg)
        print("FAIL  " + msg)


def block(dis, name):
    m = re.search(r"^" + re.escape(name) + r":\n", dis, re.M)
    if not m:
        return ""
    out = [name + ":"]
    for line in dis[m.end():].splitlines():
        if not line.strip() or not line[0].isspace():
            break
        out.append(line)
    return "\n".join(out) + "\n"


def main():
    dis = (ART / "felucca.dis").read_text(encoding="utf-8", errors="replace")
    norm = (ART / "transcript_normalized.txt").read_text(encoding="utf-8", errors="replace")

    # 1. PC y wrappers de interrupción.
    check("207330c:    60 04" in dis, "PC 0x0207330C is not the [--sp]={r3-r0} of isr_timer5+2")
    check("207330a:    e9 04" in dis, "isr_timer5 no longer saves {psr,rets,reti}")
    check("207330e:    bd ea 54 1a" in dis, "isr_timer5 no longer calls fm1_timer5_irq")
    check("207331a:    e9 04" in dis, "isr_alnk0 is not at 0x0207331A")
    check("PC 0207330C XIP*" in norm and "CAUSE PC OUT OF RANGE" in norm,
          "the normalized capture no longer carries the PC OUT OF RANGE record")

    # 2. RETS es un valor viejo: lcd_sync guarda rets pero su epílogo restaura PC, no rets.
    lcd = block(dis, "lcd_sync")
    check("[--sp] = {rets, r5, r4}" in lcd, "lcd_sync no longer saves rets in its prologue")
    check("2000384:    bf ea d4 ff" in lcd, "lcd_sync no longer calls fm1_lcd_wait at 0x02000384")
    check("2000388:    c0 ff 80 00 05 00" in lcd, "RETS 0x02000388 is not the return of fm1_lcd_wait")
    check("{pc, r5, r4} = [sp++]" in lcd and "{rets, r5, r4} = [sp++]" not in lcd,
          "lcd_sync epilogue changed: RETS would not remain stale after return")
    cv = block(dis, "cv_begin")
    check("2000704:    bf ea 35 fe" in cv and "<lcd_sync : 2000372 >" in cv,
          "cv_begin no longer calls lcd_sync at 0x02000704")
    cv_lines = cv.splitlines()
    lcd_i = next((i for i, l in enumerate(cv_lines) if "2000704:" in l), len(cv_lines))
    check(lcd_i < len(cv_lines) and "call " not in "\n".join(cv_lines[lcd_i + 1:]),
          "cv_begin now makes a call after lcd_sync: RETS 0x02000388 would no longer prove the fill loop")
    check("2000736:    d3 05" in cv and "2000738:    fa 3f" in cv and "200073a:    f2 5d" in cv,
          "TR2/TR3 are not the 32-bit cv_buf fill loop (goto -6 at 0x0200073A)")
    check("2000746:    57 04" in cv and "{pc, r7-r4} = [sp++]" in cv,
          "cv_begin epilogue is not the stack PC return")

    # 3. El llenado de cv_buf no desborda.
    gfx = (SRC / "gfx.c").read_text(encoding="utf-8", errors="replace")
    m = re.search(r"#define CV_MAX\s*\((\d+)u\s*\*\s*(\d+)u\)", gfx)
    check(bool(m), "CV_MAX definition missing in gfx.c")
    cv_max = int(m.group(1)) * int(m.group(2)) if m else 0
    check(240 * 124 == cv_max == 29760, "CV_MAX is not 240*124=29760")
    check("if (w * h > CV_MAX)" in gfx and "h = CV_MAX / w;" in gfx,
          "cv_begin no longer clamps h to CV_MAX / w")
    check("uint32_t words = n >> 1;" in gfx and "cv_buf.w32[i] = s32;" in gfx,
          "cv_begin no longer fills cv_buf as 32-bit words")
    m = re.search(r"2000728:.*r1 = (\d+) <cv_buf : ([0-9a-f]+) >", cv)
    check(bool(m), "cv_buf address not found in cv_begin disassembly")
    if m:
        addr = int(m.group(2), 16)
        check(int(m.group(1)) == addr, "cv_buf address immediate does not match the symbol")
        end = addr + cv_max * 2
        pool = 0x01C20000 + 0x4AC9C          # .pool from the v3.6.30 map
        check(addr == 0x01C2ADE8 and end == 0x01C39668 and end <= pool,
              "cv_buf end is outside .pool or moved (0x%X)" % end)
    check("29760" in cv and "29761" in cv, "the CV_MAX clamp constants are not in cv_begin code")

    # 4. El contrato de render corregido en Fase 2/5 sigue en pie.
    r = subprocess.run([sys.executable, str(ROOT / "tests" / "render_flash_test.py")],
                       cwd=str(ROOT), capture_output=True, text=True)
    check(r.returncode == 0 and "render flash: ok" in r.stdout,
          "render_flash_test.py failed: " + (r.stdout + r.stderr).strip()[-300:])
    dw = (SRC / "ui_draw.c").read_text(encoding="utf-8", errors="replace")
    ly = (SRC / "ui_layer.c").read_text(encoding="utf-8", errors="replace")
    pj = (SRC / "project.c").read_text(encoding="utf-8", errors="replace")
    check("graph_project_name(k & 3u)" in dw and "project_name(k & 3u, b)" not in dw,
          "confirm_text reads project_name()/proj_scratch again")
    check("project_recall_slot_cand" in pj and "edit_recallable_cached" in ly,
          "the cached render helpers are gone")
    check(not re.search(r"(?<![A-Za-z0-9_])project_used\(", ly),
          "ui_layer.c reaches project_used()/proj_import() again")
    idline = next((l.split("#", 1)[0].strip() for l in norm.splitlines() if l.startswith("ID ")), "")
    c1line = next((l.split("#", 1)[0].strip() for l in norm.splitlines() if l.startswith("C1 ")), "")
    check(idline == "ID 43B3B1CF WATCHDOG" and c1line == "C1 00 PK 4E",
          "the capture is not a FULL record without /XIP/ISR")

    if fails:
        print("p0 v3.6.30 sequence: FAIL (%d)" % len(fails))
        return 1
    print("p0 v3.6.30 sequence: ok (PC isr_timer5+2, RETS stale de lcd_sync, tarea en cv_begin, cv_buf acotado)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
