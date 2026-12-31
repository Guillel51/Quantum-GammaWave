#!/usr/bin/env python3
"""FASE 4/16 POOL/LOWBUF: static contract of the two shared regions.

Host test (reads the sources and the layout constants). It covers the eight
points the phase asks for without an ELF or the unit:

  1. assignment/release: OTA staging and the scope snapshot own no extra array;
  2. overlap: the OTA header and its block share only while hdr is dead, and the
     scope snapshot only lives for one graph draw;
  3. limits: every slice stays inside QG_SCRATCH_BYTES and main_scratch;
  4. alignment: the shared owners are aligned(4) and hold int16/byte slices;
  5. concurrent access: OTA runs in the main loop, never in the audio ISR;
  6. reuse: qg_scratch.b is already the storage/project main-loop scratch;
  7. capacity saturation: the build asserts refuse a short scratch;
  8. error recovery: every entry re-fills the scope snapshot; OTA's buffers are
     rewritten at the start of each session and have no state across it.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "firmware" / "src"


def read(name):
    return (SRC / name).read_text(encoding="utf-8", errors="replace")


def check(ok, msg):
    if not ok:
        print("FAIL: " + msg)
        sys.exit(1)


def function_body(src, signature):
    start = src.index(signature)
    brace = src.index("{", start)
    depth = 0
    for i in range(brace, len(src)):
        if src[i] == "{":
            depth += 1
        elif src[i] == "}":
            depth -= 1
            if depth == 0:
                return src[brace + 1:i]
    raise AssertionError("unclosed function " + signature)


def main():
    ota = read("ota.c")
    graph = read("ui_graph.c")
    storage = read("storage.c")
    project = read("project.c")
    ui = read("ui.c")
    audio = read("audio.c")
    main_c = read("main.c")

    # ---- 1/2/3/7: OTA staging inside qg_scratch.b ----------------------------
    body = function_body(ota, "static int ota_stage(void)")
    check("#ifdef QG_MAIN_SCRATCH_BYTES" in body, "ota_stage uses main_scratch only in the firmware build")
    check("#define OTA_HDR main_scratch" in body and "#define OTA_B main_scratch" in body, "OTA hdr/b take main_scratch")
    check("#define OTA_MINE (main_scratch + 512)" in body, "OTA mine starts at +512 in main_scratch")
    check("_Static_assert(QG_MAIN_SCRATCH_BYTES >= OTA_UFW_HDR && QG_MAIN_SCRATCH_BYTES >= 1024u" in body,
          "build assert: the staging (944 B header, 1024 B blocks) fits main_scratch")
    check('QG_MAIN_SCRATCH_BYTES 1368u' in ui, "ui.c declares the main_scratch size for ota.c")
    # No live pool array definition inside the body (the old hdr/b/mine were in .pool).
    for m in re.finditer(r"static\s+uint8_t\s+\w+\s*\[", body):
        tail = body[m.start():m.start() + 160]
        check("#else" in body[:m.start()] and "[1024]" in tail,
              "private OTA staging exists only in the #else host fallback, as one 1024 B array")
    check("qg_scratch" not in body, "ota_stage does not borrow storage's qg_scratch")
    # The header is read once (ota_ufw) before b/mine start; no later use of hdr.
    hdr_uses = [m.start() for m in re.finditer(r"\bhdr\b", body)]
    ufw = body.index("ota_ufw(OTA_HDR")
    check(all(p <= ufw + len("ota_ufw(OTA_HDR") for p in hdr_uses),
          "OTA hdr is used only by ota_ufw before the shared region is reused")
    # Constants from the source.
    m = re.search(r"#define\s+OTA_UFW_HDR\s+(\d+)", ota)
    check(m is not None, "OTA_UFW_HDR is defined")
    hdr_len = int(m.group(1))
    check(hdr_len == 944, "OTA_UFW_HDR is 944 B")
    check("#define QG_SCRATCH_BYTES 9680u" in storage and "#define QG_SCRATCH_BYTES 8144u" in storage,
          "storage.c defines QG_SCRATCH_BYTES 8144 (NPART <= 5) / 9680 (six parts)")
    scratch = 8144
    check(max(hdr_len, 512 + 512) <= scratch, "OTA slices fit qg_scratch.b")
    check("qg_scratch" in storage and "union" in storage, "qg_scratch is the storage union")
    check(re.search(r"#define\s+st_buf\s+.*qg_scratch", storage) is not None,
          "st_buf reuses qg_scratch.b in the main loop")
    check(re.search(r"#define\s+proj_scratch\s+.*qg_scratch", project) is not None,
          "proj_scratch reuses qg_scratch.b when storage.c is present")
    check(re.search(r"qg_scratch[^\n]*aligned\(4\)", storage) is not None,
          "qg_scratch is aligned(4) for byte/int16/word users")

    # ---- 5: concurrency ------------------------------------------------------
    check("ota_session();" in main_c, "ota_session is called from main.c")
    for rel in ("audio.c", "audio_irq.c", "seq.c"):
        try:
            other = read(rel)
        except FileNotFoundError:
            continue
        check("ota_session" not in other and "ota_stage(" not in other,
              "OTA runs only in the main loop, not in %s" % rel)
    check("ota_session" not in audio, "audio.c never calls the OTA session")
    # qg_scratch.b is touched only by storage/project/ota, all main-loop files.
    for rel in ("audio.c", "audio_irq.c", "engines.c"):
        try:
            other = read(rel)
        except FileNotFoundError:
            continue
        check("qg_scratch" not in other, "%s never touches qg_scratch" % rel)

    # ---- scope snapshot in main_scratch -------------------------------------
    check("#define scope_snap ((int16_t *)(void *)main_scratch)" in graph,
          "scope_snap aliases main_scratch")
    check("scope_snap" not in ota, "OTA and the scope snapshot never run in the same draw")
    check(re.search(r"static\s+int16_t\s+scope_snap\b", graph) is None,
          "scope_snap owns no .lowbuf array any more")
    check('_Static_assert(sizeof main_scratch >= SCOPE_N * sizeof(int16_t)' in graph,
          "build assert: the scope snapshot fits main_scratch")
    m = re.search(r"#define\s+SCOPE_N\s+(\d+)", audio)
    check(m is not None, "SCOPE_N is defined in audio.c")
    scope_n = int(m.group(1))
    check(scope_n == 256, "SCOPE_N stays 256")
    m = re.search(r"main_scratch\[(\d+)\][^\n]*section\(\"\.pool\"\)[^\n]*aligned\(4\)", ui)
    check(m is not None, "main_scratch is in .pool and aligned(4)")
    main_size = int(m.group(1))
    check(main_size == 1368, "main_scratch stays 1368 B")
    check(scope_n * 2 <= main_size, "scope_snap (512 B) fits main_scratch")
    check("qg_scratch" not in graph, "ui_graph does not borrow storage's scratch")

    # Every scope draw copies the whole ring before reading it (reuse/error recovery).
    for sig in ("static __attribute__((noinline)) void graph_home_viz(",
                "static __attribute__((noinline)) void graph_scope("):
        fn = function_body(graph, sig)
        first = fn.find("scope_snap")
        fill = fn.find("for (i = 0; i < SCOPE_N; i++)")
        check(fill >= 0, "%s re-fills the whole snapshot" % sig)
        check(first >= fill or "scope_snap[i] = scope_buf" in fn[fill:fill + 300],
              "%s writes scope_snap before any read" % sig)
        check("scope_snap[i] = scope_buf[(w + i) & (SCOPE_N - 1u)];" in fn,
              "%s copies scope_buf in full" % sig)
        check("main_scratch" not in fn, "%s does not call another main_scratch user" % sig)

    # ---- FX RACK lamp: enabled-but-silent state from existing val ------------
    fn = function_body(graph, "static __attribute__((noinline)) void graph_fx(")
    lamp = "cv_rect(cx + 47, 6, 3, 3, lvl >= 32700 ? T_ACCENT : (lvl > 64 || val) ? T_THEME : T_LINE);"
    check(lamp in fn, "FX RACK lamp reads val (enabled) and lvl (activity) with one rect")
    check(fn.count("cx + 47, 6, 3, 3") == 1, "FX RACK lamp is a single draw call")

    print("POOL/LOWBUF OK: OTA staging in main_scratch (1024 <= 1368 B), scope_snap in main_scratch "
          "(512 <= 1368 B), main-loop ownership, aligned(4), no .lowbuf/.pool duplicates")


if __name__ == "__main__":
    main()
