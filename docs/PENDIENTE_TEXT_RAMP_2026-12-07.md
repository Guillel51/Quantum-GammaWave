# Open: `text_ref_test` differs by 215 pixels in GREY (2026-12-07)

**Class of every number below: host x86 (clang 23, `-O1`), running `tests/text_ref_test.c` against
`build/gen/ui_fonts.h` regenerated from this tree.** No AC791N image and no unit were involved.

## What the test reports

```
text: 6732 strings x fonts x palettes against the mock renderer: 0 end pens and 215 pixels differ FAIL
GREY       215 diff  S   215 M     0 L     0 | green +-1 LSB 0, green other 0, R/B only 0, other 215
```

Only the GREY palette, only the 12 px face (AF_S), and no advance (end pen) differs: the pen is right and
215 pixels of ink are wrong. It was already red at `e11ba8a8` (the v3.3.26 release commit): the *host
tests* run for that commit failed on this test plus the two fixed below. Fase 1's "green CI" was read from
the `tag and publish` run, not from `host tests`.

## The first three differing pixels

Probe added to a copy of the test (not committed):

```
PROBE pal 0 font 0 str CUTOFF i 1204 (4,5) fw 2945 ref 18c3 fg ef5d bg 18c3
PROBE pal 0 font 0 str CUTOFF i 1205 (5,5) fw 8410 ref 18c3 fg ef5d bg 18c3
PROBE pal 0 font 0 str CUTOFF i 1206 (6,5) fw 8410 ref 18c3 fg ef5d bg 18c3
```

`ref 18c3` is the plain background: the mock says *no ink*, the firmware paints ~25 % coverage
(`0x2945` is a step between `bg 18c3` and `fg ef5d` on the neutral axis). The mock's own mono path is
`ux_gray(bg >> 11 + ...)`, the same one the firmware uses, so this is a *coverage level* chosen one step
higher, not a blend formula that disagrees.

## What is ruled out

- **Not the packed font.** `tests/text_ref_test.c` includes `firmware/src/lz4_tab.c` and rebuilds the two
  faces from the same LZ4 pack the firmware links, so both sides read one bitmap.
- **Not the advance, the kerning or the ellipsis.** `bad_pen` is 0: every glyph lands on the same pen.
- **Not the palette's token values.** A second pass over the same palettes, in the same process, reports
  no further differences (total stays at 215), so the pair `(fg, bg)` is not the variable.
- **Not the per-channel vs neutral blend.** Both sides take the `ux.mono || ux.bw` path for GREY.

## Where to look next

`ramp()` (`firmware/src/gfx.c`) picks its curve with `cv_bold ? CURVE_BOLD : ux.light ? CURVE_LIGHT :
CURVE_DARK`, caches by `(fg, bg, hot, bold)` and rebuilds when `rc.gen != ux.gen`; the mock only ever uses
`ux.light ? CURVE_LIGHT : CURVE_DARK` — it has no bold branch. A pixel that lands one curve step higher
than the mock is the shape of a `cv_bold` that is set when the first pass draws and clear later, which is
also why the second pass agrees. The next session should print `cv_bold`, `ux.light` and `ux.gen` around
the first `cv_text()` call of the GREY pass before touching the curve tables.

## Two reds found on the way and fixed in this tree

- `tests/font_charset_test.py` scanned comments as if they were literals; the M-WIDE note in
  `ui_tech.c` quotes the owner in prose ("El triángulo actual se ve extraño") and the scan demanded glyphs
  for 'á' and 'ñ'. Comments are blanked before the scan now.
- `tests/asset_budget.py` summed `LZ4_TAB_BLOB` under `preset-data`, and since v3.3.25 that blob also
  carries the packed AF_S payload (8 488 B that belong to the font family): 36 079 B against a stale
  28 672 B ceiling. The ceiling is 40 KiB with the measurement written next to it in the file.
