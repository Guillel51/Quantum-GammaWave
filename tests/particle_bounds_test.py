#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""Bounds guard for the note-reactive particle pool (src/ui_being.c).

Why this exists: sparks born on HOME used to be painted by whichever screen next drew the
pool, which is how they appeared over the EDIT ribbon's bands -- CHR among them -- and over the
six cells under them. The fix is structural: the pool is owned (a screen draws and advances only
its own sparks) and every draw is bounded to the bay that screen hands in. A future edit that
re-introduces a draw over a control area, or drops the owner filter, fails here.

    python3 tests/particle_bounds_test.py
"""
import os
import re
import sys

SRC = os.path.join(os.path.dirname(__file__), "..", "firmware", "src")


def read(name):
    with open(os.path.join(SRC, name), encoding="utf-8") as f:
        text = f.read()
    # (v1.10.0) the painters carry __attribute__((noinline)) now (draw_graph no longer inlines them): it is not
    # part of what this test measures, and the signatures it looks for are the ones underneath it.
    return text.replace("__attribute__((noinline)) ", "")


def uncomment(text):
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def body(text, name):
    """The code of a C function, comments stripped: from its signature to the brace in column 0."""
    text = uncomment(text)
    m = re.search(r"\n(?:static )?[A-Za-z_][A-Za-z0-9_ *]*\b" + name + r"\s*\([^;{]*\)\s*\{", text)
    if not m:
        return ""
    i, depth = m.end(), 1
    while i < len(text) and depth:
        depth += {"{": 1, "}": -1}.get(text[i], 0)
        i += 1
    return text[m.end():i]


fails = []


def check(ok, what):
    print(("particles: %-74s %s" % (what, "ok" if ok else "FAIL")))
    if not ok:
        fails.append(what)


def calls_in(code):
    out = []
    for m in re.finditer(r"gw_note_particles\s*\(([^)]*)\)", code):
        args = [a.strip() for a in m.group(1).split(",")]
        if len(args) == 4 and all(re.fullmatch(r"-?\d+", a) for a in args):
            out.append(tuple(int(a) for a in args))
    return out


being = read("ui_being.c")
graph = read("ui_graph.c")

# ---- the pool itself -------------------------------------------------------
check("VZ_OWN_HOME" in being and "VZ_OWN_VIZ" in being,
      "the pool names its owners (VZ_OWN_HOME / VZ_OWN_VIZ)")
check("p->own = vz_np_owner" in body(being, "vz_np_add"),
      "a spark is tagged with the screen that spawned it")
draw = body(being, "gw_note_particles")
check("p->own != own" in draw, "the draw loop skips another screen's sparks")
check("p->life = 0" in draw, "a spark leaving its own bay is dropped, not carried elsewhere")
check("p->x < x0 || p->x > rgt || p->y < top || p->y > bot" in draw,
      "the draw is clipped to the exact rect the caller hands in (no 2 px overshoot)")
check("ex = p->x + p->size > rgt + 1 ? rgt + 1 : p->x + p->size" in draw and
      "ey = p->y + p->size > bot + 1 ? bot + 1 : p->y + p->size" in draw,
      "a 2 px spark is truncated at the bay's edge, not drawn past it")
check("ox >= x0 && ox <= rgt && oy >= top && oy <= bot" in draw,
      "the trail is only drawn when both of its ends are inside the bay")
check("VZ_NP_MAX" in being and "malloc" not in being and "calloc" not in being,
      "the pool is a fixed array: no allocation on the UI or audio path")

# ---- the EDIT screen: no sparks on its ribbon -----------------------------
# The first EDIT screen's lower bay is the WRAITH ribbon (FLU WHI VOX CHR BEL SCR) and the cells
# under it: a control with names, glyphs and a playhead. It must draw no sparks at all.
check(body(being, "graph_being") and not calls_in(body(being, "graph_being")),
      "EDIT (graph_being) draws no sparks over its ribbon")

# ---- where the sparks DO belong, each inside its own screen's free area ----
home = calls_in(body(being, "graph_ecosys"))
check(home == [(9, 66, 88, 52)], "HOME draws the pool inside its bay (9,66,88,52): %s" % (home,))
viz = calls_in(body(graph, "graph_home_viz"))
# (3.9) THE VISUALIZER EMITS NOTHING. Its note sparks were born at the scope field's floor -- the middle of
# the screen -- and the pool's gravity dropped them over the spectrum floor: the page rained particles from
# its centre. The emitter is gone; HOME's bay keeps its own (the check above), the deep field keeps its dust.
check(viz == [], "the visualizer emits no note sparks any more (they rained from the screen's middle): %s" % (viz,))

for scr, bay in (("HOME", home[0] if home else None),):
    if not bay:
        continue
    x, y, w, h = bay
    check(x >= 0 and y >= 0 and x + w <= 240 and y + h <= 240,
          "%s: its bay is inside the 240x240 screen" % scr)
# HOME: the four mini-knobs and the six track cells start at x 100 (the right bay), and the ribbon
# does not exist on HOME at all. The bay must stay clear of the knobs.
check(home and home[0][0] + home[0][2] <= 100, "HOME: its bay stays left of the mini-knobs (x < 100)")
# VISUALIZER: the header band ends at y 57, the phase plot starts at x 164, the spectrum floor at
# y 180. The scope field is between them.
check("gw_note_particles" not in body(graph, "graph_home_viz") and "vz_np_layer" not in body(graph, "graph_home_viz"),
      "VISUALIZER: the pool is neither advanced nor drawn there (the emitter and its bay check went together)")

# ---- the HOME solar system: every orbit and planet inside its bay ----------
# The bay is the clip (sys_box); the geometry must not lean on the clip for its size, or a
# planet would be cut at the edge rather than drawn whole. The check is arithmetic, on the
# tables the draw uses: orbit radius + planet radius + a 2 px margin fits in the half bay.
def nums(name, text):
    m = re.search(r"\b" + name + r"\s*\[[^\]]*\]\s*=\s*\{([^}]*)\}", text)
    return [int(v) for v in re.findall(r"-?\d+", m.group(1))] if m else []

def call_ints(name, text):
    m = re.search(r"\b" + name + r"\s*\(\s*(-?\d+[^)]*)\)", text)   # (a call, not the prototype)
    return [int(v) for v in re.findall(r"-?\d+", m.group(1))] if m else []

orx, orys, orr = nums("ORX", being), nums("ORYS", being), nums("SYS_ORR", being)   # (3.5) radii table is SYS_ORR
box = call_ints("sys_box", being)
sysc = call_ints("gw_draw_system", being)
# (3.2) the number of planets comes from the source (NPL: HOME drew three, it draws four), so a fifth
# orbit would be checked too instead of quietly leaving the tables a size behind the draw. The check is
# the same arithmetic on every orbit: no table is exempt.
m = re.search(r"#define\s+NPL\s+(\d+)", being)
npl = int(m.group(1)) if m else 3
check(len(orx) == npl and len(orys) == npl and len(orr) == npl and len(box) == 4 and len(sysc) >= 2,
      "HOME: the solar system's %d orbit tables, its clip and its call are all found" % npl)
if len(orx) == npl and len(orr) == npl and len(orys) == npl and len(box) == 4 and len(sysc) >= 2:
    bx, by, bw, bh = box
    cx, cy = sysc[0], sysc[1]
    hw, hh = min(cx - bx, bx + bw - cx), min(cy - by, by + bh - cy)
    worst = 0
    for i in range(npl):
        ex = orx[i] + orr[i] + 2
        ey = orx[i] * orys[i] // 100 + orr[i] + 2
        worst = max(worst, ex - hw, ey - hh)
    check(bx >= 0 and by >= 0 and bx + bw <= 240 and by + bh <= 240,
          "HOME: the solar system's clip is inside the 240x240 screen")
    check(worst <= 0, "HOME: every orbit and planet fits its bay with 2 px to spare (worst %d)" % worst)
    check(cx - bx >= 8 and bx + bw - cx >= 8 and cy - by >= 8 and by + bh - cy >= 8,
          "HOME: the system is centred in its bay (no orbit pushed to an edge)")


# ---- (3.5) HOME's bay answers a touch, one mechanism per world -------------------
inp = read("ui_input.c")
tap = body(inp, "ui_tap")
check(bool(tap) and "gw_planet_at" in tap and "gw_planet_poke" in tap,
      "ui_tap hit-tests the bay and pokes the body it finds")
# (FASE 2) the guard moved: HOME's bay and its deep field are two worlds, and a menu, a
# confirmation, a layer or a name entry owns the screen outright. Assert the shape, not the
# exact text of an expression that legitimately grew.
check(re.search(r"if\s*\(\s*!ui\.home", tap) is not None,
      "ui_tap does nothing off HOME's own screen (it returns unless HOME is up)")
check("gw_viz_hit" in tap and "gw_viz_poke" in tap,
      "ui_tap: the deep field has its own hit test and its own poke")
poke = body(being, "gw_planet_poke")
check("pl_poke_t[i] = ui.frame" in poke and "pl_poke_on[i] = 1u" in poke,
      "a touch stores the frame it happened on: a re-touch restarts, nothing accumulates")
check("vz_np_add" in poke, "the frozen world's fan comes from the bounded pool")
check("malloc" not in being and "calloc" not in being, "the reaction path allocates nothing")
sysdraw = body(being, "gw_draw_system") + body(being, "gw_body_react") + body(being, "gw_planet_poke")
pk = set(re.findall(r"PK_(SPIN|SWELL|RIPPLE|SLING|FROST)", sysdraw))
check(len(pk) == 5, "HOME's five worlds answer five mechanisms: %s" % sorted(pk))
check("static const uint8_t PL_POKE[NPL] = {PK_SPIN, PK_SWELL, PK_RIPPLE, PK_SLING, PK_FROST}" in being,
      "each body is bound to its own reaction (PL_POKE)")
check("ui.frame - pl_poke_t[i]" in body(being, "pl_age"),
      "a reaction is a function of the frame it was touched, not an accumulator")
# (v3.3.41) THE SHAPE MOVED, THE PROPERTY DID NOT. gw_ring_clip was a function with its own copy of the 24-segment
# ring; the two copies became one gw_ring whose only difference is the line primitive, and gw_ring_clip is now the
# macro that passes the bay's clipped one. The old probe asked for a body named gw_ring_clip and could only fail.
# What must hold is that the ring goes through the clip: the macro names sys_line, gw_ring calls the primitive it is
# given, and that primitive drops any point outside the bay instead of painting it over the panel's border.
ring_macro = re.search(r"#define\s+gw_ring_clip\([^)]*\)\s*gw_ring\([^)]*sys_line\)", being)
ring_body = body(being, "gw_ring")
sysline = body(being, "sys_line")
check(ring_macro is not None and "line(px, py" in ring_body and "line(mx, my" in ring_body,
      "the touch's rings are clipped by the bay, not painted over the panel")
check(all(s in sysline for s in ("x0 < sys_x0", "x0 > sys_x1", "y0 < sys_y0", "y0 > sys_y1",
                                 "x1 < sys_x0", "y1 > sys_y1")),
      "the bay's line drops a point outside the square on either end (a clamped line would join the wrong place)")
pset = body(being, "sys_pset")
srect = body(being, "sys_rect")
check(all(s in pset for s in ("x >= sys_x0", "x <= sys_x1", "y >= sys_y0", "y <= sys_y1")) and
      all(s in srect for s in ("sys_x0", "sys_y0", "sys_x1 + 1", "sys_y1 + 1")),
      "the bay's point and box take the same clip, so no particle writes outside the 91 x 55 px square")
check("sys_x0 = (int16_t)(x0 + 1)" in being and "sys_y1 = " in being,
      "the clip's square is the bay the frame was drawn in, not a constant of the body")
deep = body(being, "gw_viz_deep")
vizbody = body(graph, "graph_home_viz")
check("gw_viz_deep(ui_viz_q, top_y)" in vizbody, "the visualizer draws the deep field, clipped to its band")
check("gw_viz_deep" in vizbody and "gw_note_particles" not in vizbody,
      "the deep field is the visualizer's own drawing, with no spark pool over it")
check("cv_text" not in deep and "cv_rrect" not in deep,
      "the deep field draws no text and no cell (nothing for the layout lint to collide with)")
# (FASE 2 2026-12-22) LOW NO LONGER ERASES THE SKY. The early `if (q >= 2u) return` dropped the band, the dust and the
# giant at VISUALIZER QUALITY LOW, and the owner's report was exactly that: some layers never come back. The band and the
# giant are drawn at every quality now (only the second world stays a setting), so the check asks for the opposite: no
# early return before the band's call.
check("gw_viz_milky(" in deep and "if (q >= 2u)" not in deep,
      "the deep field is drawn at every quality (LOW keeps the band, the dust and the giant)")
check("if (n > GW_EMBER_MAX)" in body(being, "gw_embers"),
      "the dust field is capped whatever a caller asks for")
check("bg_darken" in body(being, "bg_darken") or "ux_gray" in body(being, "bg_darken"),
      "the deeper page stays on the gray axis (GREY / MONO keep every pixel neutral)")

print("\nparticles: %d failed checks" % len(fails))
sys.exit(1 if fails else 0)
