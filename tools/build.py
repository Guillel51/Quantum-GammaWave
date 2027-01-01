#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""Build Felucca: the app, the update loader and an installable .fwsc package.

  tools/build.py [--release X.Y[-suffix]]

Outputs in build/: felucca.bin (app), loader/ota.bin (update loader),
felucca.fwsc (package). A release build (--release X.Y) writes felucca-X.Y.fwsc and a folder
release-X.Y/ with the package, the app, SHA256SUMS, the sample attribution and the licence files.
See BUILDING.md for the toolchain and the SDK.

The JieLi toolchain is Linux x86-64 only. JIELI_TOOLCHAIN points at it; on
macOS (or with JIELI_DOCKER=1) each tool runs in a linux/amd64 container.
"""
import argparse
import hashlib
import os
import platform
import re
import shutil
import struct
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

SRC = Path(__file__).resolve().parents[1]
FW = SRC / "firmware"
OUT = SRC / "build"
GEN = OUT / "gen"
LDR = OUT / "loader"
sys.path.insert(0, str(SRC / "tools"))
import fm1pkg_make  # noqa: E402
import lz4blk  # noqa: E402
import build_manifest  # noqa: E402  (v1.9.0: artefact -> commit/version/config/toolchain, checked)

APP_XIP = 0x02000120                # app.bin offset 0 in the XIP map; the SPL jumps here
APP_SLOT = fm1pkg_make.APP_SLOT
LOADER_LOAD = 0x01C0A800
POOL_END = 0x01C70000            # (JIANT 0.6.78) app.ld: POOL's end
RAMTEXT_END = 0x01C76800         # .. RAMTEXT's end (0x01C70800 + 0x6000, the user stack's guard band)
LOADER_NAME = b"usb_hid_ota.bin"    # the file name the SPL looks for
DOCKER_IMAGE = os.environ.get("JIELI_DOCKER_IMAGE", "debian:bookworm-slim")
# (opt baseline, measured) -Oz here is not "size before speed": on pi32v2 it is the level at which this
# clang turns the constant divisions into shifts and multiplies. Built at -Os the same sources put 20
# hardware divides into analog_render's block loop (target_budget cost 148 -> 674, +355 %), and -O2 does
# not fit XIP at all (116 068 B over). A per-function -O2 would need an attribute this clang does not
# have (it only has minsize, tools/size_fns.py, which -Oz already applies): keep -Oz unless a
# measurement on the unit says otherwise.
# (FASE 6) -flto was tried here and MEASURED worse: with LLVMgold.so under ld the same tree linked 7 144 B over
# the XIP region instead of 6 804 B (+340 B), and the loader grew 80 B. The bitcode path stays out.
# (3.3.41, cuarta etapa de XIP) -fno-builtin STAYS, AND THIS IS THE MEASUREMENT IT NEVER HAD. Removing it (-fbuiltin,
# so the front end and SimplifyLibCalls know libc.c's own memset/memcpy/memcmp) made the AC791N link overflow the XIP
# region by 742 B where the tree fits with 4 818 B free: the constant-size copies and zeroings that -Oz leaves as calls
# were inlined back, and one overlapping copy became a memmove the tree did not even have (the undefined reference was
# the first symptom, run 48163382456). Reverted with the number; the flag is a size lever, not a leftover.
# (3.3.40, cierre de XIP) THE INLINE THRESHOLD, MEASURED AT LAST. It sat at 1 with no measurement behind it.
# Both ends are now known on the AC791N build: at 10 the same tree overflows the XIP region by 3 130 B
# (run 48211994338), and at 0 the build is byte-for-byte the same as at 1 -- image 579 360 B, XIP code
# 471 024 B, reach 8 028 B (run 48212473946). So nothing was being inlined at 1, the inliner is the price
# and not the saving, and 1 is the measured optimum of that curve: keep it, and do not raise it.
# Tail duplication is the one codegen lever not measured yet: it copies the tail of a block into each
# predecessor, which costs XIP and buys a branch. -Oz keeps it at its default, so it is off here; the
# AC791N job prints the code size so the effect shows in the reach gate, not in a guess.
# (v3.4.24) -fmerge-all-constants, -fomit-frame-pointer AND -fno-stack-protector ARE OUT. v3.4.18 put the
# three here for the case they might save something, and the ELF of that commit measured all three at **0 B**:
# the image stayed at 577 532 B with 6 774 B free and no module moved (no aggregate in this tree has a
# twin of equal bytes, and pi32v2 already defaults to no frame pointer and no canary). They came out of
# CFLAGS in v3.4.24, so the list holds only levers with a number behind them. Do not put them back without
# one: the bytes are already spent elsewhere.
# (FASE 3/4, 2027-01-01) GLOBAL MERGE: MERGE SINGLE-USE GLOBALS TOO, MEASURED ON BOTH PROFILES.
# LLVM's GlobalMerge pass packs static globals into .L_MergedGlobals and reaches them as base + offset. The default
# skips globals used only once; with NPART the 6-part image then re-grouped `ann` with `song`, pushing song.sel past
# 255 (the offset a load can carry) and adding +2 884 B of .text (950 B over the XIP region, no link). Turning the
# pass off fixed XIP (6 parts 578 496 B / 5 810 free) but grew `fx + slicer` to 27 088 B, 208 B over its cap. With
# `-global-merge-ignore-single-use=false` the grouping changes again and BOTH profiles improve without touching a
# cap, floor, reserve or threshold: 6 parts image 577 784 B (6 522 B free, over the 4 096 ideal) with fx + slicer
# 26 652 / 26 880 (+228); 5 parts image 577 572 B (6 734 B free) with fx + slicer 26 650 / 26 880 (+230). RAM
# .data+.bss 86 916 (5 parts) / 91 740 (6 parts), still far above the reserve. The output bytes do not change;
# this is a code-layout flag with a measurement behind it, like the three above. Evidence: run 53184719790.
CFLAGS = ["-Oz", "-mllvm", "-inline-threshold=1", "-mllvm", "-tail-dup-size=0",
          *os.environ.get("FELUCCA_GM_FLAGS", "-mllvm -global-merge-ignore-single-use=false").split(),
          "-ffunction-sections", "-fdata-sections", "-fno-builtin", "-fno-unwind-tables",
          "-fno-asynchronous-unwind-tables", "-Wall", "-Wno-unused-function",
          *os.environ.get("FELUCCA_EXTRA_CFLAGS", "").split()]
LINE = re.compile(r"^\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*\t(.*)$")

# SDK files of AC79NN_SDK_V1.2.1_2023-12-13 (the tested version)
SDK_SHA256 = {
    "uboot.boot": "4e3b4c220dc96641cb5a723f41e68ce41d5261ae9434bb33fbd7f2c59976ded4",
    "cfg_tool.bin": "276579954f076886a6a7694f65dc71c034a63a2c204b76749065c0ac7b010d1b",
    "cfg/eq_cfg_hw.bin": "41167491bffed4651750719c973d2758adeb9021a5670d02d6a53c85ed80ea7d",
}

PRODUCT = "FM-1_965"                # Quantum GammaWave's own identity, checked free in the hub's catalogue and
#                                   recorded in docs/IDENTITY.md (was FM-1_982, shared with GuitChordi). FM-1_9NN
#                                   is the range the hub and this installer resume (981: Pocket GammaWave).
VERSION = None                      # FELUCCA_VERSION for release builds (default: firmware/src/felucca.c)


def toolchain():
    tc = os.environ.get("JIELI_TOOLCHAIN")
    if not tc or not (Path(tc) / "pi32v2" / "bin" / "clang").exists():
        raise SystemExit("JIELI_TOOLCHAIN must point at the JieLi Linux toolchain "
                         "(the directory with pi32v2/ and common/; see tools/get_toolchain.sh)")
    return Path(tc).resolve()


def use_docker():
    native = platform.system() == "Linux" and platform.machine() in ("x86_64", "AMD64")
    return os.environ.get("JIELI_DOCKER", "0" if native else "1") == "1"


def tc(tool, *args):
    """run a toolchain binary (pi32v2/bin/..., common/bin/...) with cwd SRC; paths relative to SRC"""
    rel = [str(Path(a).resolve().relative_to(SRC)) if isinstance(a, Path) else a for a in args]
    if tool == "cc":                # the toolchain's cc wrapper needs python3; call clang directly
        tool, rel = "pi32v2/bin/clang", ["-target", "pi32v2", *rel]
    if use_docker():
        cmd = ["docker", "run", "--rm", "--platform", "linux/amd64", "-v", f"{SRC}:/work",
               "-v", f"{toolchain()}:/opt/jieli:ro", "-w", "/work", DOCKER_IMAGE, f"/opt/jieli/{tool}", *rel]
    else:
        cmd = [str(toolchain() / tool), *rel]
    r = subprocess.run(cmd, cwd=SRC, capture_output=True, text=True)
    if r.returncode:
        sys.stderr.write(r.stdout + r.stderr)
        raise SystemExit(f"build: {tool} failed")
    if r.stderr.strip():
        sys.stderr.write(r.stderr)
    return r.stdout


def tc_all(*cmds):
    with ThreadPoolExecutor(len(cmds)) as ex:
        return list(ex.map(lambda c: tc(*c), cmds))


def generate():
    """generated headers (UI fonts, icons, keycaps, palettes, tables, samples)"""
    GEN.mkdir(parents=True, exist_ok=True)
    for old in ("felucca_font.h", "felucca_icons.h"):     # headers of the bitmap font and icon atlas
        (GEN / old).unlink(missing_ok=True)
    tools = SRC / "tools"
    # (2026-11-13) --kern-min 4: the S face's kerning costs 3 B a pair (key + its 1/16 px delta) and 1122 pairs
    # were 3 366 B of it for corrections the 12 px grid rarely shows. Keeping the pairs that move a glyph by a
    # quarter pixel or more leaves 592 of them and pays for the AC791N image's last kilobyte: the glyph bitmaps
    # are untouched (only the two tables and the face's pair count change) and tests/text_spacing_test.py stays
    # inside its 0.25 px rule at 0.239 px worst (--kern-min 5 fails it at 'xe' +0.38 px).
    cmds = [[tools / "gen_aa_font.py", GEN / "ui_fonts.h", "--preset", "space-grotesk", "--kern-min", "4"],   # (gen_aa_font.UI_PRESET),
            [tools / "gen_aa_icons.py", GEN / "ui_icons.h"],
            [tools / "gen_aa_keycaps.py", GEN / "ui_keycaps.h"],
            [tools / "gen_ui_palettes.py", GEN / "ui_palettes.h"],
            [tools / "gen_tables.py", GEN / "felucca_tables.h"],
            [tools / "gen_fm6_patches.py", GEN / "felucca_fm6.h"],
            [tools / "gen_param_desc.py", GEN],                                      # (FASE 4/16) PL_*/PN_* ids and tables
            [tools / "gen_preset_categories.py", GEN / "preset_cats.h"]]   # (FASE 2) the browser's categories,
                                                                    # from the engines themselves
    procs = [subprocess.Popen([sys.executable, *map(str, c)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                              text=True) for c in cmds]
    failed = []
    for c, p in zip(cmds, procs):
        sys.stdout.write(p.communicate()[0])
        if p.returncode:
            failed.append(c[0].name)
    if failed:
        raise SystemExit(f"build: {', '.join(failed)} failed")
    # (2.16) WHAT THE BUILD WAS GENERATED WITH, AND WHAT CAME OUT. The AC791N build was 1 420 B over XIP on
    # the CI runner while it linked here with 4 B to spare, and the only visible difference was the S face's
    # kerning table (1 437 B on the runner, 0 B here): the same pinned requirements produced different
    # headers. An XIP overflow is a terrible way to learn that, so every run prints the versions and a
    # sha256 per header -- two logs are enough to see whether the drift is fontTools/Pillow or this tree.
    try:
        import PIL, fontTools  # noqa: F401  (reported, not required by every code path)
        ver = f"Pillow {PIL.__version__}, fontTools {fontTools.version}"
    except Exception as e:                                   # noqa: BLE001 (a report must never fail the build)
        ver = f"(versions unavailable: {e})"
    import hashlib
    print(f"generate: python {sys.version.split()[0]}, {ver}")
    for h in sorted(GEN.glob("*.h")):
        print(f"generate: {h.name} {hashlib.sha256(h.read_bytes()).hexdigest()[:16]} {h.stat().st_size} B")


# ---- update loader

def crc16(d, c=0):
    for b in d:
        c ^= b << 8
        for _ in range(8):
            c = ((c << 1) ^ 0x1021) if c & 0x8000 else c << 1
        c &= 0xFFFF
    return c


def ldr_head(dcrc, a, b, attr, name):
    body = struct.pack("<HIIBBH16s", dcrc, a, b, attr, 0, 0, name)
    return struct.pack("<H", crc16(body)) + body


def ldr_wrap(image):
    """ota.bin = outer JLFS head (32 B) + inner head (32 B, load address) +
    blocks [clen u32][dlen u32][LZ4 block], dlen 4096 except the last"""
    blocks = bytearray()
    for i in range(0, len(image), 4096):
        raw = image[i:i + 4096]
        c = lz4blk.compress(raw)
        if len(c) > 4096 or lz4blk.decompress(c) != raw:
            raise SystemExit(f"loader: block {i // 4096} does not compress below 4096 B")
        blocks += struct.pack("<II", len(c), len(raw)) + c
    inner = ldr_head(crc16(image), len(image), LOADER_LOAD, 0, LOADER_NAME)
    body = inner + bytes(blocks)
    return ldr_head(crc16(body), 0x20, len(body), 0x41, LOADER_NAME) + body


def build_loader():
    LDR.mkdir(parents=True, exist_ok=True)
    src = FW / "loader"
    flags = [*CFLAGS, "-Ifirmware/hal", "-Ifirmware/src"]
    tc_all(("cc", "-c", src / "crt0_ldr.S", "-o", LDR / "crt0_ldr.o"),
           ("cc", *flags, "-c", src / "loader.c", "-o", LDR / "loader.o"))
    elf = LDR / "loader.elf"
    tc("pi32v2/bin/ld", "--gc-sections", "-e", "_start", "-T", src / "loader.ld",
       LDR / "crt0_ldr.o", LDR / "loader.o", "-o", elf)
    _, dis, hdr, syms = tc_all(("common/bin/objcopy", "-O", "binary", "-j", ".text", elf, LDR / "loader.bin"),
                               ("common/bin/objdump", "-d", elf),
                               ("common/bin/objdump", "-h", elf),
                               ("common/bin/objdump", "-t", elf))
    (LDR / "loader.dis").write_text(dis, newline="\n")
    for ln in hdr.splitlines():     # the loader rewrites the flash: nothing may run from XIP
        p = ln.split()
        if len(p) > 4 and p[1].startswith(".") and int(p[3], 16) >= 0x02000000 and int(p[2], 16):
            raise SystemExit(f"loader: section {p[1]} at {p[3]} is outside RAM")
    image = (LDR / "loader.bin").read_bytes()
    if not image or len(image) > 0x14000:
        raise SystemExit("loader: image empty or too big")
    ota = ldr_wrap(image)
    (LDR / "ota.bin").write_bytes(ota)
    bss = [int(ln.split()[0], 16) for ln in syms.splitlines() if ln.rstrip().endswith("_bss_end")]
    print(f"loader: image {len(image)} B at {LOADER_LOAD:#x}" + (f", bss end {bss[0]:#x}" if bss else ""))
    print(f"loader: ota.bin {len(ota)} B")
    return ota


# ---- app

# (JIANT 0.6.78) core 0's hottest audio code, run from RAM (app.ld .hot_text, src/core.h FELUCCA_HOTRAM): the mix, the
# master, the FX layer, the SLICER, and core 0's own copies of a part's mix and the buses (core 1 runs the flash ones)
# (3.1) perf_begin left the set: the .ram_text no-call check proves nothing in RAM reaches it, and it
# costs 700 B of the 2 KiB reserve. Its only caller is the XIP block orchestrator, so flash-off audio
# never depended on its placement -- the 316 B the reserve was short by came from the FX echo train
# (2cfe514) landing inside always-inlined fx_run0, and this is the least invasive way back under it.
HOT_FNS = ("mix_block", "mix_part_m0", "fx_run0", "perf_pre", "perf_block", "perf_master", "slicer_bus")


def hot_sections(ir):
    """HOT_FNS' definitions in the optimised IR given section ".hot_text.<name>"; (the IR, how many found)"""
    found = 0

    def put(m):
        nonlocal found
        found += 1
        return f'{m.group(1)} section ".hot_text.{m.group(2)}" {{'
    ir = re.sub(r"^(define [^\n]*?@(" + "|".join(HOT_FNS) + r")\([^\n]*?)\s*\{$", put, ir, flags=re.M)
    return ir, found


def build_app():
    flags = [*CFLAGS, "-Ifirmware/hal", "-Ifirmware/src", "-Ibuild/gen"]
    for flag in ("FELUCCA_FLASH", "FELUCCA_OTA", "FELUCCA_OTA_DRYRUN", "FELUCCA_OTA_RAMONLY", "FELUCCA_CDC",
                 "FELUCCA_UART", "FELUCCA_UAC", "FELUCCA_UAC_TONE", "FELUCCA_UAC_48K", "FELUCCA_ICONS", "FELUCCA_SLICE", "FELUCCA_FM4",
                 "FELUCCA_CDC_DEFAULT", "FELUCCA_WINCACHE", "FELUCCA_BOOT_LZ4"):
        v = os.environ.get(flag)    # unset: the default in firmware/src/felucca.c
        if v in ("0", "1"):
            flags.append(f"-D{flag}={v}")
    v = os.environ.get("FELUCCA_VOICES")       # firmware/src/core.h NVOICE: 10 is shipped, 12 is the experiment
    if v in ("10", "12"):
        flags.append(f"-DNVOICE={v}")
    elif v:
        raise SystemExit(f"build: FELUCCA_VOICES={v!r} (the measured profiles are 10 and 12)")
    v = os.environ.get("FELUCCA_VPOOL")        # firmware/src/core.h VPOOLN: the voice pool's slots (3.5)
    if v and v.isdigit() and 0 < int(v) < 320:
        flags.append(f"-DVPOOLN={v}")
    elif v:
        raise SystemExit(f"build: FELUCCA_VPOOL={v!r} (a slot count, 1..319)")
    v = os.environ.get("FELUCCA_USB_LAYOUT")   # firmware/src/usb.c: how the USB composite presents itself (#67), 0..3
    if v in ("0", "1", "2", "3"):
        flags.append(f"-DFELUCCA_USB_LAYOUT={v}")
    # (FASE 3/8 2026-12-28) THE PART COUNT IS A BUILD INPUT, NOT AN EDIT. firmware/src/core.h NPART is `#ifndef` and
    # the tests already build six parts; until now the image could not: build.sh passed no flag, so "six parts" meant
    # "six in HOST" and five in the package. FELUCCA_NPART=6 builds the six-part image with every array, loop, mask and
    # the project record sized from NTRK, so the measurement is of the image that would ship. 5 is the default and the
    # only value that has a full budget behind it (docs/FASE2_PREPARACION_SEIS_PISTAS.md).
    v = os.environ.get("FELUCCA_NPART")        # firmware/src/core.h NPART: synth parts, 5 shipped, 6 the six-part image
    if v in ("5", "6"):
        flags.append(f"-DNPART={v}")
    elif v:
        raise SystemExit(f"build: FELUCCA_NPART={v!r} (the measured profiles are 5 and 6)")
    flags.append(f'-DFELUCCA_ID="{PRODUCT}"')
    # (FASE 8/9) THE WINDOW CACHE IS OFF IN THE IMAGE: with it on the XIP code is 3 808 B larger (measured on the
    # AC791N link, 588 524 -> 584 716) and the app area cannot hold it. Costs idle redraw work: 21 440 -> 29 952
    # pixels per idle frame, still under the 33 000 guard. The host tests keep the cache on, so the pixel sweep
    # still exercises the path; the output is identical either way (it only skips a window already on the panel).
    flags.append('-DFELUCCA_WINCACHE=0')
    # (FASE 6) ABOUT prints the build date, so __DATE__ made every rebuild a different package even from the same
    # source and toolchain. SOURCE_DATE_EPOCH (the reproducible-builds convention, already honoured by
    # tools/package_emu.py) pins it; unset, the compiler's date stands (and the host harness pins its own).
    epoch = os.environ.get("SOURCE_DATE_EPOCH")
    if epoch and epoch.isdigit():
        import datetime
        stamp = datetime.datetime.fromtimestamp(int(epoch), datetime.timezone.utc).strftime("%b %d %Y")
        flags.append(f'-DFELUCCA_BUILD_DATE="{stamp}"')
    if VERSION:
        flags.append(f'-DFELUCCA_VERSION="{VERSION}"')
    # felucca.c goes to LLVM IR without the optimizer, the main-loop functions (UI, stores, editor) are
    # marked minsize (tools/size_fns.py), then the IR is compiled at -Os. FELUCCA_SIZE=0: -Os everywhere
    # (1.9.4) measured: the per-function minsize/noinline pass (FELUCCA_SIZE=1) costs 1 180 B more than
    # compiling the one TU straight at -Oz (582 052 vs 583 232 in the same tree), and the audio hot paths are
    # inside their budgets either way (tests/target_budget.py, +0..+3 %). Direct compile is the default now;
    # FELUCCA_SIZE=1 brings the attribute pass back.
    # (1.9.4) measured: the per-function attribute pass costs 1 180 B more than compiling the one TU straight
    # at -Oz (582 052 vs 583 232 in the same tree) and the audio budgets are inside their limits either way
    # (tests/target_budget.py). Straight compile is the default; FELUCCA_SIZE=1 brings the pass back.
    size = os.environ.get("FELUCCA_SIZE") == "1"
    hot = size and os.environ.get("FELUCCA_HOTRAM") != "0"   # (0.6.78) core 0's hottest audio code in RAM (HOT_FNS)
    flags.append(f"-DFELUCCA_HOTRAM={int(hot)}")
    # (FASE 1/8) THE FACTORY LIBRARY, PACKED BY DIFFERENCE. The engine files keep their readable preset
    # tables, but only this pass compiles them (-DQG_PRESET_SOURCE=1): tools/gen_preset_pack.py reads the bytes
    # the compiler made of them, writes build/gen/preset_pack.h and decodes its own output to compare it with
    # those bytes -- a table the pack cannot reproduce stops the build instead of shipping. The app then links
    # the pack and rebuilds the exact arrays in .bss at boot (engines.c presets_pack_init): 10 404 B -> 7 680 B
    # of XIP. Measured on the AC791N link, see docs/FASE1_XIP_PRESETS_2026-11-26.md.
    tc("cc", *flags, "-w", "-DQG_PRESET_SOURCE=1", "-c", FW / "src" / "felucca.c", "-o", OUT / "preset_src.o")
    subprocess.run([sys.executable, SRC / "tools" / "gen_preset_pack.py", OUT / "preset_src.o", GEN], check=True)
    # (FASE 5c) the two pointer-free tables, LZ4-packed from the same object: the pass refuses a section with a
    # relocation and proves its own round trip before lz4_tables.h is written
    subprocess.run([sys.executable, SRC / "tools" / "gen_lz4_tables.py", OUT / "preset_src.o", GEN], check=True)
    cmain = (("cc", *flags, "-S", "-emit-llvm", "-Xclang", "-disable-llvm-optzns", "-c",
              FW / "src" / "felucca.c", "-o", OUT / "felucca.ll") if size else
             ("cc", *flags, "-c", FW / "src" / "felucca.c", "-o", OUT / "felucca.o"))
    tc_all(("cc", "-c", FW / "crt0.S", "-o", OUT / "crt0.o"),
           ("cc", "-c", FW / "hal" / "fm1_vec.S", "-o", OUT / "fm1_vec.o"),
           ("cc", "-c", FW / "hal" / "fm1_isr.S", "-o", OUT / "fm1_isr.o"),
           cmain)
    if size:
        subprocess.run([sys.executable, SRC / "tools" / "size_fns.py", OUT / "felucca.ll", OUT / "felucca_size.ll"],
                       check=True)
        cf = [f for f in flags if not f.startswith(("-I", "-D", "-W"))]
        if hot:   # (JIANT 0.6.78) optimised first, then HOT_FNS put in .hot_text, then only the code generator: a
            # section attribute before the optimiser would stop it inlining anything into them (this clang inlines
            # nothing across sections), so they come out as they were, only in RAM (app.ld)
            tc("cc", *cf, "-S", "-emit-llvm", "-c", OUT / "felucca_size.ll", "-o", OUT / "felucca_opt.ll")
            ir, n = hot_sections((OUT / "felucca_opt.ll").read_text())
            if n != len(HOT_FNS):
                raise SystemExit(f"hot RAM code: {n} of the {len(HOT_FNS)} functions found in the IR ({HOT_FNS})")
            (OUT / "felucca_hot.ll").write_text(ir)
            tc("cc", *cf, "-Xclang", "-disable-llvm-optzns", "-c", OUT / "felucca_hot.ll", "-o", OUT / "felucca.o")
        else:
            tc("cc", *cf, "-c", OUT / "felucca_size.ll", "-o", OUT / "felucca.o")
    elf = OUT / "felucca.elf"
    # (v3.5.11) THE RAM CODE IS READ FROM THE RAW LINK: in the packed link .ram_text is NOLOAD (its bytes travel
    # inside .boot_blob), so objdump over felucca.elf prints an empty listing and the no-calls rule had nothing to
    # read. Pass 1 links the same objects with the section carrying its bytes.
    rt_elf = (OUT / "felucca_pass1.elf") if os.environ.get("FELUCCA_BOOT_LZ4") == "1" else elf
    if not rt_elf.exists():
        rt_elf = elf
    # (ETAPA 1 2026-12-07) --icf=all WAS TRIED HERE AND THE LINKER REFUSED IT: "unrecognized option '--icf=all'" from
    # jieli-linux-toolchains pi32v2/bin/ld. Identical code folding is not available with this toolchain, so the
    # duplicate work is done in the source (see qg_biquad_set_shelf) or not at all.
    # (3.3.40) THE PACKED LINK: with the boot block compressed, .ram_text and .data carry no load image in XIP and
    # tools/bootpack.py writes app_boot.ld from app.ld, changing exactly those two attributes and nothing else.
    ld = OUT / "gen" / "app_boot.ld" if os.environ.get("FELUCCA_BOOT_LZ4") == "1" else FW / "app.ld"
    if not ld.exists():
        raise SystemExit(f"build: {ld} is missing (tools/bootpack.py --ld firmware/app.ld {ld})")
    tc("pi32v2/bin/ld", "-T", ld, "--gc-sections", *os.environ.get("FELUCCA_LD_SORT", "--sort-section=alignment").split(),
       "-Map", OUT / "felucca.map", OUT / "crt0.o", OUT / "fm1_vec.o", OUT / "fm1_isr.o", OUT / "felucca.o", "-o", elf)
    for sect in ("text.bin", "data.bin", "ramtext.bin", "c1text.bin", "hottext.bin", "bootblob.bin"):
        (OUT / sect).unlink(missing_ok=True)
    *_, syms, dis, rt = tc_all(("common/bin/objcopy", "-O", "binary", "-j", ".boot_blob", elf, OUT / "bootblob.bin"),
                               ("common/bin/objcopy", "-O", "binary", "-j", ".text", elf, OUT / "text.bin"),
                               ("common/bin/objcopy", "-O", "binary", "-j", ".data", elf, OUT / "data.bin"),
                               ("common/bin/objcopy", "-O", "binary", "-j", ".ram_text", elf, OUT / "ramtext.bin"),
                               ("common/bin/objcopy", "-O", "binary", "-j", ".c1_text", elf, OUT / "c1text.bin"),
                               ("common/bin/objcopy", "-O", "binary", "-j", ".hot_text", elf, OUT / "hottext.bin"),
                               ("common/bin/objdump", "-t", elf),
                               ("common/bin/objdump", "-d", elf),
                               # (v3.5.11) THE RAM CODE IS READ FROM THE RAW LINK. In the packed link .ram_text is
                               # NOLOAD (its bytes travel inside .boot_blob), so objdump over felucca.elf prints an
                               # empty listing and the "RAM makes no calls" rule below had nothing to read: it
                               # reported "0 insns" and passed. Pass 1's ELF is the same source, same objects, with
                               # the section carrying its bytes, so the rule measures the code crt0 copies.
                               ("common/bin/objdump", "-d", "-j", ".ram_text",
                                rt_elf))
    (OUT / "felucca.dis").write_text(dis)
    (OUT / "felucca.syms").write_text(syms)          # (1.2.6) for tools/engine_size.py: the sizes, without the toolchain

    def symv(name):
        return int(re.search(r"^([0-9a-f]+) .*\s" + name + r"$", syms, re.M).group(1), 16)
    img = bytearray((OUT / "text.bin").read_bytes())
    # .ram_text, .c1_text (0.6.71: the second core's loop), .hot_text (0.6.78: core 0's hot audio code) and .data follow .text at their load addresses; crt0 copies
    # them by words
    # (3.3.40) a packed section has no binary and no load address to place: it travels inside .boot_blob, which is
    # in XIP with .text and is placed by its own start symbol. An empty objcopy output is how that shows up here.
    # (3.3.40) a packed section is NOLOAD: it has no load address and no bytes of its own (objcopy still copies the
    # file range the section header names, which is nothing of ours), so it is skipped by name here, not by size.
    packed = os.environ.get("FELUCCA_BOOT_LZ4") == "1"
    for sect, lname in (("bootblob.bin", "_bb_start"), ("ramtext.bin", "_rt_load"), ("c1text.bin", "_c1t_load"),
                        ("hottext.bin", "_hot_load"), ("data.bin", "_data_load")):
        if packed and sect in ("ramtext.bin", "data.bin"):
            continue
        if not (OUT / sect).exists() or not (OUT / sect).stat().st_size:
            continue
        load = symv(lname)
        if load % 4:
            raise SystemExit(f"{lname} {load:#x} is not word aligned")
        blob = (OUT / sect).read_bytes() if (OUT / sect).exists() else b""
        if blob:
            if load - APP_XIP < len(img):
                raise SystemExit(f"{lname} overlaps the image")
            img += b"\xff" * (load - APP_XIP - len(img))
            img += blob
    img += b"\xff" * (-len(img) % 4)
    (OUT / "felucca.bin").write_bytes(img)
    return bytes(img), syms, dis, rt


def bootpack(app, ref):
    """(3.3.40) THE BOOT BLOCK, PACKED -- the two passes and the check between them.

    PASS 1 (already done) linked the raw sections, as every build did. Their bytes become build/gen/boot_blob.h.
    PASS 2 compiles with FELUCCA_BOOT_LZ4 (the decoder instead of the copy loops) and links with app_boot.ld, where
    .ram_text and .data are NOLOAD: the image stops carrying 4 644 B of code it copies to RAM anyway.

    The risk this loop closes is a stale blob: the second pass's object files are not the first pass's, so the
    blob is always rebuilt from a RAW link of the CURRENT objects, and every attempt is verified by expanding the
    packed blob and comparing it with that raw link's own sections. One reference, one check, and a failure stops
    the build.
    """
    elf = OUT / "felucca.elf"
    # the reference has to be a COPY, not a path: pass 2 relinks felucca.elf, and a path that still points at it
    # would compare the packed image with itself (measured: the first attempt reported both sections DIFFERS while
    # the sizes matched exactly, which is what reading a NOLOAD section through its file offset looks like)
    shutil.copyfile(ref, OUT / "felucca_pass1.elf")
    ref = OUT / "felucca_pass1.elf"
    py = sys.executable
    tool = str(SRC / "tools" / "bootpack.py")
    subprocess.run([py, tool, "--ld", str(FW / "app.ld"), str(OUT / "gen" / "app_boot.ld")], check=True)
    r = subprocess.run([py, tool, str(elf)], capture_output=True, text=True)
    print(r.stdout, end="")
    if r.returncode:
        raise SystemExit("build: the boot block does not pack")
    os.environ["FELUCCA_BOOT_LZ4"] = "1"
    # (3.3.40) THE REFERENCE IS PASS 1'S OWN LINK, not a second raw link of the packed objects: those carry the
    # blob too, and .text + the blob + the raw .ram_text and .data do not fit in XIP together (measured: 294 B
    # over). Pass 1 is the honest reference anyway -- it is the bytes crt0 would have copied before this change,
    # built from the same source -- so the packed image has to expand to exactly those.
    r = subprocess.run([py, tool, str(ref), "--write"], capture_output=True, text=True)
    print(r.stdout, end="")
    if r.returncode:
        raise SystemExit("build: the boot block does not pack")
    img, syms, dis, rt = app()
    v = subprocess.run([py, tool, str(elf), "--verify", str(ref)], capture_output=True, text=True)
    print(v.stdout, end="")
    if v.returncode:
        raise SystemExit("build: the packed boot block does not expand to what the raw link would have copied")
    print("bootpack: verified -- the packed boot block expands to the raw build's own sections")
    return img, syms, dis, rt


def check(img, syms, dis, rt):
    errors, notes = [], []
    m = re.search(r"^([0-9a-f]+) .*\s_start$", syms, re.M)
    if not m or int(m.group(1), 16) != APP_XIP:
        errors.append(f"_start is not at {APP_XIP:#x}")
    if img[:4] != bytes.fromhex("04818000"):
        errors.append(f"image starts with {img[:4].hex()}, not the entry stub")
    # (FASE CRITICA 2026-12-21) THE ONE BLOCK THAT MAY CALL: `.ram_text.fault*` (app.ld _rf_start/_rf_end), which
    # holds the vector stubs and fm1_fault_c. Everything else in RAM still makes no calls -- it runs while the image
    # cannot be fetched. Inside the block the rule is kept by the order of fm1_fault_c: the record is written with
    # plain stores before its first call, and a second fault there keeps the first record (in_fault).
    rf_lo = re.search(r"^([0-9a-f]+) .*\s_rf_start$", syms, re.M)
    rf_hi = re.search(r"^([0-9a-f]+) .*\s_rf_end$", syms, re.M)
    lo = int(rf_lo.group(1), 16) if rf_lo else 0
    hi = int(rf_hi.group(1), 16) if rf_hi else 0

    def in_fault(ln):
        mm = LINE.match(ln)
        return bool(lo and hi and mm and lo <= int(mm.group(1), 16) < hi)

    rt_insns = [ln for ln in rt.splitlines() if LINE.match(ln)]
    if not rt_insns:                # (v3.5.11) an empty listing is a broken gate, not a pass
        errors.append(".ram_text: the disassembly is empty, so the no-calls rule cannot run (the packed link's "
                      "section is NOLOAD: the listing has to come from the raw link, felucca_pass1.elf)")
    # (v3.5.11) A CALL IS FINE WHEN BOTH ENDS ARE IN RAM. The rule said "no calls in .ram_text" and passed only
    # because the listing was empty: the flash writer calls fl_enter and fl_exit, which are in the same section, and
    # that is exactly what it must do. What is forbidden is a call that leaves the section -- into .text, which the
    # fetch cannot reach with the flash off.
    rs_lo = re.search(r"^([0-9a-f]+) .*\s_rt_start$", syms, re.M)
    rs_hi = re.search(r"^([0-9a-f]+) .*\s_rt_end$", syms, re.M)
    rt_lo = int(rs_lo.group(1), 16) if rs_lo else 0
    rt_hi = int(rs_hi.group(1), 16) if rs_hi else 0
    call_re = re.compile(r"\bcall\s+-?\d+\s+<([^>]+)>")
    addr_rt = {}
    for ln in syms.splitlines():
        ms = re.match(r"^([0-9a-f]+) .*\s(\S+)$", ln)
        if ms:
            addr_rt[ms.group(2)] = int(ms.group(1), 16)

    def call_addr(ln):
        """the target of a call as an address. This objdump writes `call -188 <fl_enter : 1c75148 >` for a
        resolved symbol, so the address is read from the listing when it is there and from the symbols otherwise."""
        mc = call_re.search(ln)
        if not mc:
            return None
        txt = mc.group(1)
        ma = re.search(r":\s*([0-9a-fA-F]+)\s*$", txt)
        if ma:
            return int(ma.group(1), 16)
        tgt = txt.split("+")[0].strip()
        if re.match(r"^(0x)?[0-9a-fA-F]+$", tgt):
            return int(tgt, 16)
        return addr_rt.get(tgt)

    def target_in_ram(ln):
        a = call_addr(ln)
        return bool(a is not None and rt_lo and rt_hi and rt_lo <= a < rt_hi)

    rt_calls = [ln for ln in rt.splitlines()
                if re.search(r"\bcall\b", ln) and not in_fault(ln) and not target_in_ram(ln)]
    if rt_calls:                    # RAM code runs with the flash off: no calls into XIP
        errors.append(f".ram_text calls out of RAM: {rt_calls[:3]}")
    elif rt_insns:
        # (v3.5.11) INSIDE THE BLOCK, EVERY CALL HAS TO BE NAMED. The block is exempt from the rule above, so a new
        # XIP dependency in the fault path -- a helper, a table reached through a call -- passed silently. These are
        # the calls the design keeps, and they all run AFTER the record is stored: the flash tail that finishes the
        # report. (v3.5.14) The core-1 check left the list: it ran BEFORE the record, and with the flash dark its
        # fetch failed, so the block is now self-contained up to the stores.
        allowed = {"fm1_fault_tail"}
        bad = []
        fault_calls = 0
        for ln in rt.splitlines():
            if not re.search(r"\bcall\b", ln) or not in_fault(ln):
                continue
            fault_calls += 1
            mc = call_re.search(ln)
            if not mc:              # a call the listing does not name: it cannot be proven to stay in the block
                bad.append(ln)
                continue
            if mc.group(1).split("+")[0].split(":")[0].strip() in allowed:
                continue
            a = call_addr(ln)
            if a is None or not (lo <= a < hi):
                bad.append(ln)
        if bad:
            errors.append(f".ram_text.fault calls out of the block: {bad[:3]}")
        else:
            notes.append(f".ram_text: {len(rt_insns)} insns from the raw link, no calls outside .ram_text.fault, "
                         f"{fault_calls} in it and all of them named")
    for ln in dis.splitlines():     # nothing may call or load an address in the chip ROM
        mm = LINE.match(ln)
        if not mm:
            continue
        for v in re.findall(r"= (-?\d+) <|call -?\d+ <[^:>]*: ([0-9a-f]+) >", mm.group(3)):
            val = (int(v[0]) & 0xFFFFFFFF) if v[0] else int(v[1], 16) & 0xFFFFFFFF
            if 0xFFC00000 <= val < 0xFFD00000:
                errors.append(f"reference to ROM address {val:#010x}")
    if len(img) > APP_SLOT:
        errors.append(f"image {len(img)} B exceeds the app slot")

    def sym(name):
        mm = re.search(r"^([0-9a-f]+) .*\s" + name + r"$", syms, re.M)
        return int(mm.group(1), 16) if mm else 0
    bss = sym("_bss_end") - 0x01C08000
    pool = sym("_pool_end") - sym("_pool_start")
    pool_top = max(sym("_pool_end"), sym("_c1_stack_hi"))   # (the second core's stacks after the pool)
    low = sym("_low_end") - sym("_low_start")      # (1.4.6) the main-loop window: build and `mem` on the unit print
    notes.append(f"image {len(img)} B; RAM .data+.bss {bss} B of 98304; pool {pool} B, spare {POOL_END - pool_top} B; "
                 f"LOWBUF {low} B of 32768")        # the same numbers (firmware/src/console.c)
    if bss > 96 * 1024:
        errors.append("RAM region overflow")
    if POOL_END - pool_top < 8192:                # keep >= 8 KiB of the pool spare
        errors.append(f"pool headroom {POOL_END - pool_top} B < 8192 B")
    # (JIANT 0.6.78) the RAM code at the pool's top: a call reaches +-4 MiB (app.ld), so from the lowest RAM code
    # address the XIP code must end within 4 MiB; and the room left for RAM code. (1.0-GW) Measured to the end of the
    # code (_ecode, app.ld): the constants come after it and are never called (it was measured to the image's end,
    # constants and all); without the symbol (an old app.ld), to the image's end as before
    code_end = sym("_ecode") or sym("_etext")
    reach = sym("_rt_start") + 0x400000 - code_end
    ramcode = sym("_hot_end") - sym("_rt_start")
    notes.append(f"XIP code {code_end - 0x02000120} B, constants {sym('_etext') - code_end} B")
    notes.append(f"RAM code {ramcode} B of {RAMTEXT_END - sym('_rt_start')}; calls reach {reach} B past the code's end")
    if reach < 8192:
        errors.append(f"RAM code reaches only {reach} B past the XIP code's end (< 8 KiB): move RAMTEXT up (app.ld)")
    # (v3.5.36) THE HEADROOM FLOOR IS WHAT THE WINDOW KEEPS, AND THE WINDOW JUST TRADED HALF OF IT FOR REACH. app.ld
    # moved RAMTEXT's start up 1 024 B (the end did not move), so the room above the RAM code went from 2 048 to 1 024 B
    # and `reach` went from 8 244 to 9 268. The old number was not evidence of a need: the RAM code has been 3 964 B
    # since v3.5.6 and its largest step is 200 B, so 1 024 B is five times that. Both margins are now measured, not
    # inherited: reach 1 076 B over its floor, RAM code headroom 1 024 B exactly.
    if RAMTEXT_END - sym("_hot_end") < 1024:
        errors.append(f"RAM code headroom {RAMTEXT_END - sym('_hot_end')} B < 1024 B")
    return errors, notes


# Every hardware register access lives in hal/. In src/ and loader/ (comments stripped):
#  - no volatile pointer cast, except of a C object's address (`*(volatile T *)&x`: a read-once
#    of a RAM flag shared with an ISR, e.g. usb.c ota_wire_send);
#  - no literal in a register or reserved window (core SFRs 0x10000-0x13FFF, SFC 0x40000-0x43FFF,
#    GPIO/IOMAP 0x50000-0x51FFF, CPU 0x1EE0000-0x1EEFFFF, RAM top 0x01C7F000- (boot info,
#    mailbox, vectors), XIP 0x02000000-0x020FFFFF);
#  - no inline asm, except the empty compiler barrier RING_PUBLISH() (emits no instruction);
#  - no HAL register macro (a hal/ #define that is, or expands to, a volatile access).
# Linker symbols (_bss_start[], _rt_load[], ...) are plain C objects and pass.
MMIO_LIT = re.compile(r"\b0x0*(1[0-3][0-9a-f]{3}|4[0-3][0-9a-f]{3}|5[01][0-9a-f]{3}|1ee[0-9a-f]{4}|"
                      r"1c7f[0-9a-f]{3}|20[0-9a-f]{5})u?l?\b", re.I)
MMIO_CAST = re.compile(r"\(\s*(?:const\s+)?volatile\b[^()]*\*\s*\)(?!\s*&)")
MMIO_ASM = re.compile(r"\b(?:__asm__|asm)\b(?!\s+volatile\s*\(\s*\"\"\s*:::\s*\"memory\"\s*\))")


def mmio_check():
    def strip(s):
        s = re.sub(r"/\*.*?\*/", lambda m: "\n" * m.group(0).count("\n"), s, flags=re.S)
        return re.sub(r"//[^\n]*", "", s)
    defs = {}
    for h in sorted((FW / "hal").glob("*.h")):
        for m in re.finditer(r"^#define\s+(\w+)(?:\([^)]*\))?\s+(.*)$", strip(h.read_text()), re.M):
            defs[m.group(1)] = m.group(2)
    regs = {n for n, b in defs.items() if re.search(r"\bvolatile\b", b)}
    while True:                                   # macros built on register macros (FM1_WR_LIMIT_H -> FM1_X2)
        more = {n for n, b in defs.items() if n not in regs and set(re.findall(r"\w+", b)) & regs}
        if not more:
            break
        regs |= more
    errors = []
    for f in sorted([*(FW / "src").glob("*.[ch]"), *(FW / "loader").glob("*.c")]):
        for no, ln in enumerate(strip(f.read_text()).splitlines(), 1):
            where = f"{f.relative_to(FW)}:{no}"
            for rx, what in ((MMIO_LIT, "register/window address"), (MMIO_CAST, "volatile pointer cast"),
                             (MMIO_ASM, "inline asm")):
                m = rx.search(ln)
                if m:
                    errors.append(f"{where}: {what} outside hal/ ({m.group(0).strip()}); add a hal/ helper")
            used = set(re.findall(r"\b[A-Z_][A-Z0-9_]*\b", ln)) & regs
            if used:
                errors.append(f"{where}: HAL register macro {sorted(used)[0]} outside hal/; use a hal/ helper")
    return errors


def main():
    global VERSION
    ap = argparse.ArgumentParser()
    ap.add_argument("--release", metavar="X.Y", help="release build: version string vX.Y (the identity stays PRODUCT)")
    ap.add_argument("--sdk", type=Path, help="JieLi AC79 SDK checkout (default: $AC79_SDK)")
    a = ap.parse_args()
    name = "felucca.fwsc"
    if a.release:                   # (1.1.1-GW) the identity stays PRODUCT (QG-1: FM-1_965) for every build: The Firmware Hub
        # knows Pocket GammaWave by it (Felucca's FM-1_9XY per release gave 1.1 FM-1_911, Felucca 1.1's own)
        # (1.4.15) the segments are any number of digits: the first pattern took ONE digit each, so every release
        # from 1.4.10 on ("1.4.10", "1.4.14", ...) was rejected with "use X.Y, X.Y.Z..." and the tag's own
        # release run died there -- v1.4.9 was the last one that could build its package on CI.
        m = re.fullmatch(r"(\d+)\.(\d+)(?:\.\d+){0,2}(-[A-Za-z0-9]+)?", a.release)
        if not m:
            raise SystemExit(f"--release {a.release}: use X.Y, X.Y.Z, X.Y.Z.W or X.Y-suffix, one digit each")
        VERSION = "v" + a.release.lower()      # e.g. v1.0, v1.1-rc1
        name = f"felucca-{a.release}.fwsc"
    fm1pkg_make.SDK = a.sdk
    for rel, sha in SDK_SHA256.items():          # fail early without the SDK
        if hashlib.sha256(fm1pkg_make.sdk_file(rel)).hexdigest() != sha:
            print(f"warning: SDK {rel} differs from AC79NN_SDK_V1.2.1; the package will not match the reference")
    OUT.mkdir(parents=True, exist_ok=True)
    with ThreadPoolExecutor(2) as ex:
        gen, ldr = ex.submit(generate), ex.submit(build_loader)
        gen.result()
        ota = ldr.result()
    img, syms, dis, rt = build_app()
    if os.environ.get("FELUCCA_BOOTPACK", "1") != "0":
        img, syms, dis, rt = bootpack(build_app, OUT / "felucca.elf")
    errors, notes = check(img, syms, dis, rt)
    hal_err = mmio_check()
    errors += hal_err
    if not hal_err:
        notes.append("register access: hal/ only (src/, loader/ clean)")
    for n in notes:
        print("  ok   ", n)
    for e in errors:
        print("  FAIL ", e)
    if errors:
        raise SystemExit("build: checks failed")
    # (1.2.6) what each engine costs in XIP and in .data+.bss, from this build's own symbols: the report is
    # printed on every build so a budget that stops closing is seen in the build's output, not by hand later
    r = subprocess.run([sys.executable, str(SRC / "tools" / "engine_size.py"), "--strict"], cwd=SRC,
                       capture_output=True, text=True)
    print(r.stdout, end="")
    if r.returncode:
        raise SystemExit("build: an engine or the image does not fit the documented budget")
    if a.release and build_manifest.dirty():      # (v1.9.0) a release identifies itself with its commit
        raise SystemExit("build.py: --release from a dirty tree; commit or stash first, the manifest "
                         "could not say which code these bytes are")
    pkg = fm1pkg_make.ufw(fm1pkg_make.flash_image(img, fm1pkg_make.KEY), ota, PRODUCT)
    (OUT / name).write_bytes(pkg)
    print(f"app      {OUT / 'felucca.bin'}  {len(img)} B")
    # (FASE 3/8) THE IMAGE SAYS HOW MANY PARTS IT HAS. Six parts and five parts are different images with the same
    # name, and the budget report reads this line, so nobody can take a six-part ELF for the shipped one.
    print(f"parts    {os.environ.get('FELUCCA_NPART') or 5} per image (NPART)")
    print(f"loader   {LDR / 'ota.bin'}  {len(ota)} B")
    print(f"package  {OUT / name}  {len(pkg)} B, identity {PRODUCT}")
    if a.release:                   # what a release carries: the package, the app and every licence they need
        rel = OUT / f"release-{a.release}"
        shutil.rmtree(rel, ignore_errors=True)
        (rel / "LICENSES").mkdir(parents=True)
        app = f"felucca-{a.release}-app.bin"
        (rel / name).write_bytes(pkg)
        (rel / app).write_bytes(img)
        (rel / "SHA256SUMS").write_text("".join(f"{hashlib.sha256(b).hexdigest()}  {n}\n"
                                                for n, b in ((name, pkg), (app, bytes(img)))),
                                          newline="\n")   # the sums are hashed and compared across hosts
        for f in sorted((SRC / "LICENSES").glob("*.txt")):
            shutil.copy(f, rel / "LICENSES" / f.name)
        for doc in ("LICENSE", "LICENSING.md"):
            shutil.copy(SRC / doc, rel / doc)
        print(f"release  {rel}/")
    # (v1.9.0) the manifest is written after the artefacts, never before: it hashes what exists
    build_manifest.write(build_manifest.collect(
        checks={"checks": "ok" if not errors else "failed", "notes": notes, "identity": PRODUCT},
        package=name))
    return 0


if __name__ == "__main__":
    sys.exit(main())
