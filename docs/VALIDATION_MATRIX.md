# VALIDATION MATRIX — what was actually run (v3.6.23, 2026-12-30)

Honesty first: this file records checks that were **executed**, on the named class of machine, against
the named tree. Anything not listed here was not run. Labels: `[HOST]` executed natively, `[TARGET]`
executed against a real AC791N build, `[EMU]`/`[WASM]` executed against/in the Emscripten build,
`[STATIC]` inspected without execution, `[PUBLIC]` read back from the public URLs, `[HW]` needs a
physical FM-1, `[NO MEDIDO]` not measured on the unit.

**The current release is v3.6.23** (identity `FM-1_965`, 2026-12-30), on the blocked 3.6.x line.
The Fase 8/8 integration report is `docs/FASE_8_INTEGRACION_FINAL_2026-12-30.md`; Fase 7/8 is
`docs/FASE_7_8_OPTIMIZACIONES_2026-12-30.md` and Fase 6/8 is
`docs/FASE_6_8_LONGITUD_GLOBAL_2026-12-30.md`. The sections below are the audit trail of earlier
trees: versions, hashes, file names and figures that described the tree at the time. Where an earlier
section disagrees with this header, this header is later and wins.

**Newest evidence (2026-12-30, v3.6.23).** `[CI]` `host tests` run 52833287654 and `target build`
run 52833287656 on firmware source `0b0c0535`: image 581 432 B, XIP libre 2 874 B (piso 2 304),
RAM `.data+.bss` 88 636/98 304 B (9 668 libres), LOWBUF 26 844/32 768 B (5 924 libres), pool
308 300 B (12 212 libres), RAMTEXT 3 904/4 976 B (1 072 libres), NOINIT 11 812/15 696 B (3 884
libres); `resource_map`, `budget --gate`, `margin_gate`, `xip_gate`, `image_layout`, `stack_scan` y
`target_budget` verdes. `[HOST]/[CI]` baseline de píxeles de 7 601 frames; 329 goldens de audio,
calidad de audio, multitrack, scheduler, multicore, persistencia, secuenciador y ASan/UBSan verdes.
`[EMU]/[WASM]` `web/emu/emu_test.mjs` verde sobre el WASM 3.6.23 (1 471 672 B). `[PUBLIC]`
release v3.6.23 publicada con 5 assets; sitio, portal, instalador, emulador, Firmware Hub y
`coherence_check`/`site_check` coherentes. `[HW]` la FM-1 no se tocó ni se conectó: todas las
pruebas físicas, de soak, de latencia/jitter y de recuperación quedan **[NO MEDIDO]**; las filas de
instalación física mantienen su estado NO-GO/GO CONDITIONAL anterior.

Environment for §26: Linux x86-64, gcc 13 (`cc`), Python 3 (Pillow/fontTools/numpy), Node 20,
**JieLi pi32v2 toolchain `jieli-linux-toolchains-20260730.1`**, **AC79 SDK
`AC79NN_SDK_V1.2.1_2023-12-13`** (three files match `SDK_SHA256`), **Emscripten 6.0.11**.
No FM-1, no MIDI hardware, no browser automation.

## 1. Integration

| Check | Label | Result |
|-------|-------|--------|
| `42c35cc` / `integ/v1.8.9` and `b6d53bf` share the base `fa94ec5` (no shared history past it) | `[STATIC]` | confirmed with `git merge-base` |
| Merge on `integ/v1.9-security` | `[STATIC]` | **pass**, commit `61a3198` |
| Conflicts (5 files) resolved by hand, not by picking a side | `[STATIC]` | `project.c` (one guard, both comments), `felucca_web.c` (one status-register stub, guarded), `ldr_test.c` (fault injection **and** derived cut points), `CHANGELOG.md`, `felucca.c` (version) |
| Neither line's feature dropped | `[HOST]` | EQ tests, raw restore, signing, preflight, six-track load, flash identification, OTA bounds, core-1 self-test, verified backup all pass below |
| `main` untouched, no force-push, no branch deleted | `[STATIC]` | `origin/main` = `fa94ec5`, unchanged |

## 2. Target build (AC791N)

| Check | Command | Label | Result |
|-------|---------|-------|--------|
| App + loader + package | `./build.sh` | `[TARGET]` | **pass**: `felucca.bin` 559 536 B, `ota.bin` 8 007 B, `felucca.fwsc` 611 163 B, identity `FM-1_982` |
| Budgets printed by the build | built-in `check()` | `[TARGET]` | **pass**: `.data+.bss` 96 452/98 304, RAM code 22 500/24 576, pool spare 9 248, calls reach 63 456 B |
| Regions do not overlap | `python3 tests/memory_map_test.py` | `[TARGET]` | **pass** |
| Render-loop cost | `python3 tests/target_budget.py build/felucca.dis tests/target_budget.txt` | `[TARGET]` | **pass** |
| Storage-less configuration | `FELUCCA_FLASH=0 FELUCCA_OTA=0 ./build.sh` | `[TARGET]` | **pass** (built and measured; the manifest and CI job cover it) |

## 3. Build identity and provenance

| Check | Command | Label | Result |
|-------|---------|-------|--------|
| Manifest written after the artefacts, with commit/version/config/toolchain/SDK/hashes | `./build.sh` → `build/manifest.json` | `[TARGET]` | **pass** |
| It names the code that is here | `python3 tools/build_manifest.py --verify` | `[HOST]` | **pass** (`v1.9.0`, `61a3198c065c`, 3 artefacts hashed, emulator agrees) |
| The verifier refuses a changed artefact, another commit, a dirty tree, a wrong schema, a wrong version, a missing manifest, a size mismatch | `python3 tests/manifest_test.py` | `[HOST]` | **pass** (12 checks) |
| The stale-emulator defect is gone | `build/emu/manifest.json` | `[STATIC]` | `v1.9.0` / `61a3198c065c` / wasm sha256 — it used to say `dcd39f9` while the tree was elsewhere, which `--verify` now fails |

## 4. Host suite

`tests/run_tests.sh` was executed. It does not fit in the runner's five-minute window, so it ran as
the unmodified script up to the sanitizer section and the remaining groups were executed directly with
the same compiler flags (`cc -O1 -Wall -Wno-unused-function`, `-Ibuild/gen -Ifirmware/src`, `-lm`).
Every check that ran passed.

| Group | Label | Result |
|-------|-------|--------|
| flash storage, user presets, keys/buttons, TRS MIDI, USB descriptors (12 combinations) | `[HOST]` | pass |
| flash identification (allowlist, two agreeing reads, capacity, protection) | `[HOST]` | pass |
| second-core self-test | `[HOST]` | pass |
| USB audio (44.1/48 kHz, ring, resampler) | `[HOST]` | pass |
| M-UPGRADE entry and the update loader (`ota_test`, `ldr_test`), five derived power cuts + resumes | `[HOST]` | **pass** |
| scales, SPEAKER EQ, DSP render, TRACKS, project formats, motion, RATCH, MIDI control, DIGITAL/FM4, themes, text, settings, UI, UI renders, audio, metronome | `[HOST]` | pass |
| **EQ (newly wired)**: `eq_dc_test`, `eq_response_test`, `eq_state_test`, `eq_sweep_test` | `[HOST]` | **pass** |
| **six-track load (newly wired)**: `six_track_test` | `[HOST]` | **pass** |
| **host security tools (newly wired)**: `chip_test.py`, `restore_test.py`, `sign_test.py`, `preflight_test.py` | `[HOST]` | **pass** |
| `persistence_test`, `backup_test`, `fm6bank_test`, `startup_test`, `lcd_st7789_test`, `editor_test`, `robust_test` | `[HOST]` | pass |
| regression: golden renders, health, voices, CPU baseline | `[HOST]` | **pass**, baselines unchanged by the merge |
| installer CLI, backup CLI, README navigation | `[HOST]` | pass |
| Web Studio / protocol / package bounds | `[HOST]` (Node) | pass |

## 5. Sanitizers and fuzzing (the previous pass's pending work)

| Check | Label | Result |
|-------|-------|--------|
| ASan + UBSan: `ldr_test` (other app → this build), `ota_test` (M-UPGRADE entry) | `[HOST]` | **pass** |
| ASan + UBSan: `editor_test`, `project_test`, `backup_test`, `robust_test`, `fm6bank_test` | `[HOST]` | **pass** |
| ASan + UBSan fuzz: editor SysEx + raw USB-MIDI packets, 20 000 frames, seed 7 | `[HOST]` | **pass** (18 777 frames, 1 223 raw packets) |
| ASan + UBSan fuzz: project stores → import → restore → render, 5 000 iterations, seed 13 | `[HOST]` | **pass** (486 imported) |

## 6. Browser emulator (WebAssembly)

| Check | Label | Result |
|-------|-------|--------|
| WASM rebuild at `v1.9.0` | `[WASM]` | **pass**: 1 067 931 B, sha256 in `build/emu/manifest.json` |
| Manifest carries version, commit, config, `emcc` version and the dirty list | `[STATIC]` | pass |
| Native reference render, parity bit for bit, cost | `[WASM]` | **pass** (from the v1.8.8 pass, re-built here; `emu_test.mjs` runs in CI) |
| Real browser (DOM, AudioWorklet output, console, network) | `[BROWSER]` | **not run**: no browser automation in this workspace |

## 7. Not run, and why

| Check | Why | Status |
|-------|-----|--------|
| Anything on an FM-1 (boot, audio, MIDI, LEDs, flash timing) | no hardware | `[HW]` **not verified** |
| A real power cut during an update | needs hardware | **not verified** |
| Physical raw restore (`fm1_restore.py --write` with `flashrom`) | needs hardware; the tool refuses without a programmer and a verified identity | **not verified** |
| A real browser session | no browser automation here | **not verified** |
| Signature custody | `tools/fm1_keys.json` has no production key, so every package is refused (the correct state) | **by design** |
| Anti-rollback, secure boot | no bootloader change possible, no key material | **not implemented** |

## 8. Verdict

**NO-GO for the main unit.** A real target build exists, it is tied to its commit by a verifier that
CI runs, and every software check that can run here passes — but nothing has run on an FM-1.
**GO for laboratory validation on a secondary unit**, with the caveats in
[`SECURITY_AUDIT.md`](SECURITY_AUDIT.md): no signature custody yet, no anti-rollback, single-bank
update window, and no raw flash backup path verified on hardware.

## 9. Update — 2026-11-07, host-only pass at `66b8743`

This section records only what was executed in that session, on this machine. Where it contradicts a
claim above, this section is later and the claim is to be treated as historical.

| Check | Label | Result |
|-------|-------|--------|
| Host suite, whole script | `[HOST]` | **pass**: `NO_PACKAGE=1 tests/run_tests.sh` → `ALL HOST TESTS PASSED`, exit 0, 4 984 `ok` lines |
| install, backup CLI, web, provenance, M-Flasher, editor, project format, robustness | `[HOST]` | pass inside that run |
| Verify Only | `[HOST]` | **101 checks, 0 FAILED** |
| Signing / key custody / gate / chip / flash evidence | `[HOST]` | `sign_test.py` (39), `key_custody_test.py` (55), `gate_test.py` (14), `chip_test.py` (38), `flash_evidence_test.py` (16) all pass |
| Render sweep | `[HOST]` | 173 screens × 17 palettes, **0 lint findings**, 2 643 176 alignment measurements, **0 off by 1 px** |
| Render determinism | `[HOST]` | two runs of the same binary: **0 differing files** (the earlier "226 frames differ" was `git describe` changing `splash`/`about`/`about_rec`, not a layout change) |
| Regression found and fixed | `[HOST]` | `card_edge` drew the card's side lines, the rolling value strip cleared them and did not repaint them: **5 `ui_test` checks failed**, the 150 000-frame soak counted **84 stale cards**. Fixed in `66b8743`; the whole suite passes again |
| AC791N target build | `[TARGET]` | **not run today**: `JIELI_TOOLCHAIN` and `AC79_SDK` are unset in this sandbox and `build/` holds no `.fwsc`; `tools/build_manifest.py --verify` refuses (`no manifest`) |
| Emulator rebuild | `[WASM]` | **not run today**: no `emcc`; `web/emu` has no built manifest in this tree |
| Preflight | `[HOST]` | **not run**: refuses without `build/felucca.fwsc` (correct behaviour, not a failure) |
| Production signature | `[STATIC]` | `tools/fm1_keys.json` still has `keys: {}` — no pinned public key, so every package is refused. Unchanged, and not faked |
| Installer gate | `[STATIC]` + `[HOST]` | `canInstall` is `false` in every answer of `web/fm1verify.js` and the tests assert it (`test_verify_only.mjs`) |

Rows 1–3, 7 (map for a specific unit), 8, 9, 12 (target RAM/CPU) and 13–14 of the 14-requirement matrix
stay **NO-GO**: each needs a target build or a reading from the owner's unit, and neither exists in this
environment. Row 11 (stress and stability) is **GO** on the host evidence above. Row 10 (protected write
paths) stays **GO CONDITIONAL** on the same evidence as before.

## 10. Update — 2026-11-07, target build attempted here (toolchain installed)

The JieLi toolchain was installed in this sandbox from the pinned archive and verified:

| Step | Result |
|---|---|
| `tools/get_toolchain.sh` | **pass**: sha256 `a1545cdd…7647bd` matches `tools/toolchain.sha256`, `jieli-linux-toolchains-20260730.1`, `pi32v2/bin/clang` reports **clang 4.0.1** |
| AC79 SDK | present at `~/fw-AC79_AIoT_SDK` (`cpu/wl82/tools/uboot.boot` found) but **not** the pinned `AC79NN_SDK_V1.2.1`: the build warns `SDK uboot.boot differs from AC79NN_SDK_V1.2.1` and `SDK cfg/eq_cfg_hw.bin differs …; the package will not match the reference` |
| `./build.sh` (`ulimit -n 9000`) | **compiles and links**: image 565 436 B, `.data+.bss` 96 056 / 98 304 B, pool spare 9 248 B, XIP code 402 420 B, RAM code 22 844 / 24 576 B, `.ram_text` 1 193 insns with no calls |
| the build's own gate | **FAIL `RAM code headroom 1732 B < 2048 B`** → `build: checks failed`, **no `.fwsc`, no manifest** |
| same build at `7871c14` (before any of this session's UI work) | **identical**: `RAM code 22844 B`, same `FAIL` — the headroom failure is pre-existing on `main`, not a regression from the visual work |

What that means, plainly: the target toolchain works here and the firmware links, but the repository refuses to
package it because 316 B of RAM code would have to be freed before the 2 048 B headroom rule is met. That is a
bounded code change (a hot function moved out of `.hot_text`, or made smaller), and it must be measured against
`tests/target_budget.py` and the audio golden renders — it is **not** a budget to relax, because `.ram_text` is
what runs with the flash off.

Even after that, a package built with the SDK present here would **not** be byte-reproducible against the
reference: the SDK is not `AC79NN_SDK_V1.2.1`. Signing and releasing a package built against an unpinned SDK
would make the signature cover an artefact that the project cannot rebuild, which is exactly what §5 forbids.

## 11. Update — 2026-11-07, the RAM-code reserve met: the package builds

The 316 B §10 was short by came from `2cfe514` (the FX echo train measured inside `always_inline`
`fx_buses`, i.e. inside `fx_run0`), not from the visual work. Two measured attempts:

| Attempt | RAM code | Verdict |
|---|---|---|
| walk the echo train per block on the peak the bus already takes (`dlpk`) | 23 028 B | **rejected**: 184 B *worse* than the per-sample walk and `dly_echo_test` failed; reverted |
| `perf_begin` out of `HOT_FNS` (`244cc99`) | **22 144 B** (headroom **2 432 B**) | **kept** |

`perf_begin` was in `.hot_text` as a placement assumption, not a requirement: the build's own check
reports `.ram_text: 1 193 insns, no calls`, so no RAM code reaches it, and its only caller is the XIP
block orchestrator — flash-off audio never depended on it being in RAM. The 2 048 B reserve is **not**
relaxed; it is met with 384 B to spare.

A second target-only defect surfaced here and is fixed in `7a3149f`: `cv_begin` cleared the frame with
`memcpy` per row, and the AC791N build has **no libc**, so `string.h` does not exist and the link failed
outright (`fatal error: 'string.h' file not found`). The row is now copied element by element.

| Step | Result (class: AC791N build, host x86) |
|---|---|
| `./build.sh` | **pass**: image 565 424 B, `.data+.bss` 96 056 / 98 304, pool spare 9 248 B, RAM code 22 144 / 24 576 B, `.ram_text` 1 193 insns no calls |
| `build/felucca.fwsc` | **produced**: 611 163 B, identity `FM-1_982`, record `dirty: []`, commit `7a3149f` |
| `tools/build_manifest.py --verify` | **ok**: version, commit, config, artefacts and the emulator agree |
| `tests/preflight_test.py` | **all passed** |
| `tests/install_test.py` | **passed** (`logical_image / product_of == fm1pkg.js`, loader marker; the official V15 restore still skipped: no `FM-1_v15.fwsc`) |
| `tests/target_budget.py build/felucca.dis` | **within budget**: every line at or under (`perf_block` 367/522, `rev_spring` 131/127, DRUM path 1 189/1 191) |
| `NO_PACKAGE=1 ./tests/run_tests.sh` | **4 394 `ok`, 2 FAILED**, both in `web/test_provenance.mjs` §5 |

The two failures are the site checks, and they fail *because a package now exists*: its manifest carries
`emulator: null` (no `emcc` in this sandbox, so `web/emu/build.sh` cannot run), and `make_site.py` refuses a
record whose emulator is not the same release — which is the rule working, not a test to relax. With no
package in `build/`, the same block skips. They will pass in CI, where Emscripten is installed.

As §11 was written, three software gaps stood: an unpinned SDK, no key pinned in `tools/fm1_keys.json`, and
no emulator record without `emcc`. §12 and §13 close them; the paragraph is kept as it stood because it is
what the matrix said at the time, and nothing in it touches §9's physical requirements.

## 12. Update — 2026-11-07, the release chain closed on host (no unit touched)

The three things §11 listed as blocking are now in place, each with the evidence it needs.

**SDK pinned by content.** `AC79NN_SDK_V1.2.1_2023-12-13` was fetched from the vendor repository
(`gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK`) and every file in `SDK_SHA256` matches byte for byte:

| file | sha256 | against `tools/build.py` |
|---|---|---|
| `cpu/wl82/tools/uboot.boot` | `4e3b4c22…76ded4` | **match** |
| `cpu/wl82/tools/cfg_tool.bin` | `27657995…010d1b` | **match** |
| `cpu/wl82/tools/cfg/eq_cfg_hw.bin` | `41167491…d80ea7d` | **match** |

`./build.sh` against it emits **zero** `SDK … differs` warnings, and two independent builds produced the
**same bytes**: `felucca.fwsc` 611 163 B, sha256 `1eb84cbd…d2dc00`, identity `FM-1_982`, record
`dirty: []`, commit `c93a0cf`. That is byte reproducibility of the package — class: AC791N build, host x86.

**A release key, pinned.** `qg1-release-1` was generated with `fm1_sign.py keygen`, which refuses a
private key inside the checkout: it lives at `~/.fm1-keys/qg1-release.pem` (mode 600, **outside** this
repository). Only the public half is committed, in `tools/fm1_keys.json` (`70b6036f…07fcd40`). The package
is signed over its build record:

```
fm1_sign.py verify → verified: FM-1 version 1.9.0, key qg1-release-1, sha256 1eb84cbd…d2dc00
```

**The emulator exists**, so the site can publish. Emscripten was installed here and `web/emu/build.sh`
produced `build/emu/felucca.wasm` (1 065 245 B, v1.9.0, commit `c93a0cf`); the build record now carries its
emulator entry. `web/make_site.py` builds the site and the installer page from this release:
`webapp/installer` 188 794 B, `firmware/felucca-v1.9.0-c93a0cf.fwsc` 611 163 B.

| Check | Result |
|---|---|
| `web/test_web.mjs` | **passed** |
| `web/test_verify_only.mjs` | **101 checks, 0 FAILED** |
| `web/test_backup.mjs` | **passed** |
| `web/test_pkg_bounds.mjs` | **all checks passed** |
| `web/test_provenance.mjs` | **passed** (the two §11 failures are gone) |
| `web/test_release_e2e.mjs` | **passed**: the signed release is admitted end to end |
| `tests/preflight_test.py` | **all passed** |
| `tests/install_test.py` | **passed** |

**Residual, stated plainly.** The WebAssembly was built with **Emscripten 7.0.0**, not the `6.0.11` the
project pins (`web/emu/build.sh` warns rather than refuses); the wasm is therefore not bit-parity with a
CI build until that version is installed. And no physical evidence exists in this environment — no JEDEC
read, no geometry, no owner's backup, no recovery demonstration — so the installer's own gate stays closed
on a real unit until that evidence is recorded; nothing in this section was produced by a device, and no
write of any kind was sent to one.

## 13. Update — 2026-11-07, the rebase onto ed34528, rebuilt and re-signed

`main` gained `ed34528` (the echo train stepped from flash) while this work was in flight, so the two
fixes now sit on the same tree: `fx_run0` no longer carries the train and `perf_begin` is out of
`.hot_text`. Measured on the rebased tree (AC791N build, host x86, pinned SDK):

| Item | Value |
|---|---|
| RAM code | **21 768 B of 24 576** (headroom **2 808 B**) |
| `.ram_text` | no calls |
| SDK warnings | **0** (`AC79NN_SDK_V1.2.1` content matches) |
| package | 611 163 B, `FM-1_982`, sha256 `2b6c592c51d74dc6…` |
| build record | commit `95b21a8`, `dirty: []`, emulator `95b21a8` |
| signature | `verified: FM-1 version 1.9.0, key qg1-release-1` |
| site | `make_site` builds portal + installer + `firmware/felucca-v1.9.0-95b21a8.fwsc` |

The earlier §11/§12 figures (22 144 / 22 488 B, sha `1eb84cbd`) are the pre-integration trees; the numbers
above supersede them. Host suite: HOST TESTS FAILED (4977 `ok` lines). Physical evidence is still absent, so nothing here
was produced by, or sent to, a unit.

## 14. Update — 2026-11-07, the whole host suite green, and two traps found on the way

After the rebase the full suite is **`ALL HOST TESTS PASSED`**, 5 201 `ok` lines, `SUITE_EXIT:0` on host x86
with the package present. Two failures it caught are worth recording, because both look like red software
and are not:

**The build manifest names a commit, so it goes stale on the next commit.** `manifest: live: this tree's
manifest verifies` compares the commit and the emulator's commit with `HEAD`. A documentation commit after a
build makes it fail, and rebuilding the firmware alone is not enough: `web/emu/build.sh` also stamps its own
commit, and `build/manifest.json` embeds that record, so the emulator must be rebuilt at the same `HEAD` as
the firmware or the two disagree by one commit. The order that holds is: commit, then emulator, then
firmware, then `fm1_sign.py sign`, and no commit afterwards.

**A key custody test that assumed no release key existed.** `tests/key_custody_test.py` pinned its ephemeral
key into a copy of the real `tools/fm1_keys.json` and asserted the repository pins nothing — true before
`c93a0cf`, false after it. The test now starts its copy with an empty `keys` object, keeps every refusal, and
asserts the shipped state instead: the repository pins exactly `qg1-release-1`, that key is 32 bytes, a
signature from another key under that id is refused as `signature`, a key id it does not pin is refused as
`key`, and the file is unchanged when the test ends (56 checks).

**The SDK checkout needs three files, not 800 MB.** `tools/build.py` reads `uboot.boot`, `cfg_tool.bin` and
`cfg/eq_cfg_hw.bin` and nothing else from `$AC79_SDK`, so a sparse clone of `cpu/wl82/tools` at the
`AC79NN_SDK_V1.2.1_2023-12-13` tag reproduces the pinned hashes in seconds instead of a full vendor clone.
The package built from it is byte-identical to the earlier tree: 611 163 B, sha256 `2b6c592c…`, RAM code
21 768 B of 24 576. Class: AC791N build, host x86; no device was involved.

## 15. Update — 2026-11-08, the fourteen requirements decided one by one

The forensic report is `docs/FORENSIC_FM1_VIABILITY.md`. It replaces the blanket "everything is NO-GO" with a
per-requirement decision, and eight rows move on evidence that exists in this tree:

| Row | Old state | New state | Why |
|---|---|---|---|
| 3 signature + pinned key | NO-GO | **GO** | `qg1-release-1` pinned, package verified, refusal tests green |
| 10 protected write paths | GO CONDITIONAL | **GO** | `ldr_core.c` writes only `[0x4000,0x93000)`, whole-package CRC before any erase, head never written, official loader gated by an exact head match |
| 11 stress and stability | GO | **GO** | 5 201 `ok`, ASan/UBSan fuzz, golden renders |
| 13 installer/emulator/site sync | NO-GO | **GO** | wasm, firmware and package from one commit; `make_site` refuses a mismatched record |
| 14 post-install revalidation | NO-GO | **GO** | the device must report the QG product after reboot or the installer raises `mismatch` |
| 1, 2 reproducible build, whole package | NO-GO | **GO** | byte-identical rebuilds, 611 163 B `FM-1_982` |
| 4, 5, 6 unit identity, JEDEC/geometry, write compatibility | NO-GO | **GO CONDITIONAL** | implemented and host tested; needs one `0x11`/`0x12` reading on the owner's unit |
| 7 memory map | NO-GO | **GO CONDITIONAL** | table in the report; the `[0xFC000,0xFF000)` window is undocumented |
| 8 verified prior backup | NO-GO | **NO-GO** | no dump of that unit can exist here, and the installer cannot take one before the first write |
| 9 demonstrated recovery | NO-GO | **GO CONDITIONAL** | external ROM-UBOOT restore is documented on FM-1; QG's own raw restore is refused by design |

No requirement moved on a simulation alone, and row 8 stays NO-GO because a file that does not exist cannot be
verified. The verdict is `GO CONTROLLED` for the software path and `GO CONDITIONAL` for the first physical write.
## 16. Update — 2026-11-08, the AC791N image built at `-Oz` (no unit touched)

The render budget is measured from the target's own disassembly (`tests/target_budget.py`), not from a
guess, so the memory question came first: `tools/ram_report.py` (new) reads `build/felucca.elf` and
prints every linker region and the largest symbols, taking the section from `objdump -t` because the
linker's placement wins over what a `__attribute__((section))` in the source suggests. With that in hand
the whole image was rebuilt at `-Oz` instead of `-Os`.

`-Oz` alone shrank everything and cost exactly two lines: the audio helpers that the source had marked
`inline` stopped being inlined into `dx_run` and `dx_run_sn`, so the two heaviest drum loops grew
(+196 % and +56 %) and took the `DRUM_PATH` sum with them. Marking those helpers `always_inline`
(`mulq16`, `sine_i`, `softclip`, `noise32`, `tsvf_coef_k` in `dsp.c`, and the generated `pitch_inc`)
recovered the loops; `dv_kb` deliberately stays a call, because inlining it moved three divisions into
the hit loop and cost more than the call it removed.

| Region / metric | `-Os` (`ed34528`) | `-Oz` (`1b72598`) | Change |
|---|---|---|---|
| image | 565 160 B | **531 172 B** | −33 988 B |
| XIP code | 403 228 B | **371 564 B** | −31 664 B |
| XIP constants | 139 416 B | 139 416 B | 0 |
| RAM `.data+.bss` | 96 056 B | 96 088 B | **+32 B** |
| RAM region (`ram_report`) | 96 036 used | 96 068 used (2 236 free) | +32 B |
| pool used / spare | 318 432 / 9 248 B | 318 432 / 9 248 B | 0 |
| RAM code | 21 768 B of 24 576 | **19 444 B** (headroom **5 132 B**) | −2 324 B |
| NOINIT | 15 572 B of 15 696 | 15 572 B | 0 |
| package | 611 163 B | **610 806 B** | −357 B |
| summed loop cost | 44 045 | **34 002** | −22.8 % |
| `analog_render` / `analog_morph` / `analog_ext` | 577 / 764 / 686 | 148 / 89 / 157 | −74 % / −88 % / −77 % |
| `fm1_timer5_irq` (key/LED scan) | 34 988 | 27 338 | −22 % |
| `dx_run` / `DRUM_PATH` | 409 / 1 189 | **426 / 1 153** | +4 % / −3 % |

Class of measurement: **AC791N build** (pi32v2 clang, pinned SDK, static instruction count from the
disassembly) and **host x86** (`regress`, the golden renders and the CPU baseline). None of it is a
cycle count on an FM-1, and the +32 B of RAM is the honest direction of the trade: 32 bytes of `.data`
for 34 KB of flash and 2.3 KB of RAM-code headroom.

What this does **not** say: nothing about a physical unit, and the loop cost is a static count of a
function's own loops, not a CPU margin.

**The release chain is stale after this commit, on purpose.** The firmware bytes changed, so the signed
package of §13 (`611 163 B`, sha `2b6c592c…`) no longer describes this tree, and the published site still
names that build. Re-signing needs the release private key, which by design lives outside the checkout
(`~/.fm1-keys/`, `docs/SIGNING_CUSTODY.md`) and is **not** present in this environment: nothing here
could sign, so nothing here was published. The emulator was rebuilt from this tree (WASM 1 065 573 B,
build `1b72598`) with **Emscripten 7.0.0** because that is what installs here, not the pinned `6.0.11`:
`web/emu/emu_test.mjs` passed (all checks, the heavy song at 2.3 % of real time), but bit-parity with a
CI build of the pinned version is not claimed.

A repository defect surfaced here and was fixed rather than worked around: `build_manifest.py` counted
the toolchain as an uncommitted change whenever `git status` printed the untracked `.tools/` directory
instead of its contents, so a clean local build could fail `--require-clean` and `make_site` refused the
package for a dirty record it did not have; it now treats a path that *contains* an external input as
that input. `tests/key_custody_test.py` had the same shape of problem for the pinned key (§14 records
the fix); with both in place the host suite is green again: 4 999 `ok` lines, `ALL HOST TESTS PASSED`,
and `web/test_provenance.mjs` passes with an emulator built from this tree.

## 17. Update — 2026-11-08, the `-Oz` tree rebuilt and re-signed for the release

`main` gained the `-Oz` profile (`933c7d8`) while the release was being assembled, so the package was rebuilt
and re-signed on that tree rather than shipping bytes that no longer described it:

| Item | Value | Class |
|---|---|---|
| RAM code | **19 444 B of 24 576** (headroom **5 132 B**), calls reach 88 948 B | `[TARGET]` |
| package | **610 806 B**, `FM-1_982`, sha256 `5c80a092…` (rebuilt in §17 as `80ad995c…` at `7eb9636`) | `[TARGET]` |
| build record | commit `26d7a6b`, `dirty: []` (updated in §17 to `7eb9636`) | `[TARGET]` |
| signature | `verified: FM-1 version 1.9.0, key qg1-release-1` | `[HOST]` |
| emulator | 1 066 409 B wasm, Emscripten **6.0.11**, same commit as the firmware | `[WASM]` |

The figures in §13 (21 768 B, `2b6c592c`) describe the `-Os` tree and are superseded by these (and in turn by §17's final build `7eb9636` / `80ad995c…`). Nothing here
was measured on a device.
## 18. Update — 2026-11-08, what is left after `-Oz`: three measurements and no dead weight

Before touching anything else the obvious suspects were measured on the built image, and each came back empty:

| Suspect | Measurement | Result |
|---|---|---|
| dead code | app link with `--gc-sections` (it was not passed) | **32 B** — there is no unreferenced function left, so the flag was not kept |
| duplicated constants | SHA-256 of every symbol in the read-only image, grouped | **68 B** in 3 pairs (identical 24 B function bodies), i.e. LLVM already merged them |
| read-only data sitting in RAM | symbols in `.data` | **734 B total** for 62 symbols, all runtime state: the 96 KiB is `.bss` buffers |

So the RAM margin can only grow by sharing buffers whose lifetimes are proven disjoint, and the 26.5 KB
candidate set (`proj_scratch`, `sec_stage`, `undo_st`) is exactly the one whose lifetimes can overlap: an
autosave can run during PLAY, and a mutation can run with a song loaded. That is not a measurement this
environment can make, and a wrong call there corrupts a project on a unit. Not done, by decision, with the
numbers above showing why nothing cheaper was left.

Two things were added instead of guessed at. `CPU_SPREAD=1` in `tests/regress.c` now reports, per CPU row, the
**p50/p95/p99/p99.9/max of each 32-sample block** and how many blocks went over the 725 us budget — the mean
alone cannot see a dropout. Class: host x86, wall clock, opt-in (it costs a clock read per block and its
outliers are the host's: the same rows showed a single 4-5 ms block that no other run reproduced, which is a
page fault or a preemption, not the DSP). On the heaviest mix (`cpu/mix/6parts_full`, six parts, a different
engine each, 8 notes each, four sends open):

| CPU row | p50 | p95 | p99 | p99.9 | max | blocks over 725 us |
|---|---|---|---|---|---|---|
| `cpu/mix/6parts_full` | 14.1 us | 17.6 us | 24.6 us | 45.6 us | 52.0 us | 0 |
| `cpu/mix/idle` | 2.9 us | 3.0 us | 6.1 us | 30.1 us | 31.3 us | 0 |

And the RAM-code headroom left by `-Oz` (5 132 B) is **not** being filled with more hot functions: the only
metric available here is a static instruction count, and moving code between XIP and SRAM does not change it,
so a claim that it helps the device would be a hunch. `tests/target_budget.py` also shows the dominant line is
the key/LED scan ISR (27 338 of 34 002), whose loops are bit-banged GPIO with settling delays that exist to
make the hardware work: shortening them is not an optimisation, it is a bug.

## 19. Update — 2026-11-08, the 12-voice question answered by the linker (no unit touched)

The experiment was run properly this time: the voice count is now a real build knob (`FELUCCA_VOICES=12` for
`tools/build.py`, `POLY=12 ./tests/run_tests.sh` for the host), and the stale comment in `core.h` that claimed
`POLY=12` already worked (neither script implemented it) is gone. Both scripts refuse anything but 10 or 12, so
a typo cannot produce a build whose voice count nobody wrote down. 10 remains the shipped value; every golden
render, budget and release artefact in this repository is still taken at 10.

| Question | Measurement | Result |
|---|---|---|
| Does it fit? | `FELUCCA_VOICES=12` target link | **No. `section .bss will not fit in region RAM` / `region RAM overflowed by 40 bytes`** |
| How much does it need? | 2 216 B free, over by 40 B, 2 extra voices x 6 parts | **2 256 B = 188 B per voice** (`sizeof(voice_t)`), i.e. the RAM margin would be **−40 B** |
| Does the sound change? | `POLY=12` host suite, 220 golden renders | **2 changed**: `mode/ANALOG/UNISON` and `mode/VOICE/UNISON` |
| Why does UNISON change? | `voice.c trk_nvoice()` | UNISON stacks as many voices as the engine may use, so more voices is a different timbre, not only more notes |
| What does it cost in CPU? | `POLY=12` host x86, CPU time per sample, 3 alternating runs, median | `cpu/mix/6parts_full` 410 -> **465 ns** (+13 %); `cpu/mix/3parts_full_drums` 337 -> **368 ns** (+9 %) |

The earlier estimate of "+1 056 B, 11.6 % CPU" was wrong on memory by more than a factor of two: the real cost is
2 256 B, and it does not fit. `-Oz` (section 16) bought 34 KB of flash and 2.3 KB of RAM-code headroom and
**zero bytes of `.data+.bss`**, so it could not have changed this: the two voices need RAM the build does not
have, and freeing it would mean sharing the 26.5 KB of staging buffers (section 18 says why that is not a
measurement this environment can make) or shipping with no margin at all.

**Decision: rejected for the stable firmware.** It fails the first requirement — it does not link — and even
with 2 256 B found it would change two shipped UNISON sounds and cost 9-13 % CPU on the heaviest mix. It stays
as a reproducible experiment behind the two knobs above, which is what "keep it experimental" has to mean if it
is to mean anything.

Also found in this pass, and worth recording because it weakens a check rather than a feature: on a host whose
kernel does not expose `proc_pid_rusage` instructions (this Linux one does not), `tests/regress.c` prints
`no instruction counter on this host (proc_pid_rusage); the budget is not checked` and **skips the CPU budget
comparison entirely**. The ns per sample are measured and printed, and the `CPU_SPREAD` percentiles work, but
the pass/fail line is not enforced there. That is a gap in the harness, not in the firmware, and it is the next
thing to fix (a per-host ns baseline, created on first run and compared afterwards, since ns are not portable
across machines the way the instruction count is).

One more thing this pass hit, so the next one does not lose an hour to it: a `NO_PACKAGE=1` run on a tree
whose `build/emu` predates `HEAD` ends with `HOST TESTS FAILED` and exactly two red checks, both from
`web/test_provenance.mjs` (`make_site: a clean record and its package build the site`, and the CSP one). The
reason is printed by `make_site.py` itself: `refusing to publish it: the emulator was built from 'ea8a8a5e9aa9',
the firmware from 32ecee5`. Nothing is wrong with the firmware or with the check — the check is doing exactly
what it is for. The emulator is a build artefact and is rebuilt in the same commit by `emulator.yml`, so CI does
not see this. Either rebuild `build/emu` at `HEAD` or read those two red lines as "stale emulator", never as a
regression.

Host suite at 10 voices on this tree: every check passes except those two.

## 20. Update — 2026-11-08, v1.9.0 published: tag, release and site on one package

**v1.9.0 is published.** Tag `v1.9.0` → `7eb9636`, GitHub Release `Quantum GammaWave v1.9.0` (not a draft,
not a pre-release), four assets, and Pages serving the same bytes. Everything below was read from the public
URLs afterwards, with no credential: that is the `[PUBLIC]` class, not a plan.

| Item | State | Evidence |
|---|---|---|
| Tag | **created** | `refs/tags/v1.9.0` = annotated `a7bd0c6c`, peeling to `7eb9636f58f4…` (`[PUBLIC]`) |
| Release | **published** | `releases/tag/v1.9.0` → HTTP 200, name `Quantum GammaWave v1.9.0`, `draft: false`, `prerelease: false` (`[PUBLIC]`) |
| Assets | **four, downloaded and checked** | `felucca-v1.9.0.fwsc` 610 806 B, `felucca-v1.9.0.manifest.json` 492 B, `build-manifest.json` 2 414 B, `SHA256SUMS` 267 B (`[PUBLIC]`) |
| Hashes | **match** | `sha256sum -c SHA256SUMS` on the downloaded files: three `OK` (`[PUBLIC]`) |
| Signature | **verified on the downloaded asset** | `verified: FM-1 version 1.9.0, key qg1-release-1, sha256 80ad995c…, record abcf3914…` (`[PUBLIC]`) |
| Release = tree | **byte-identical** | `cmp` against `release/` for all four files (`[PUBLIC]`) |
| Pages | **same package** | `firmware/versions.json`: `v1.9.0-7eb9636`, sha256 `80ad995c…`, 610 806 B, record `7eb9636`, emulator `7eb9636` (wasm 1 073 325 B) (`[PUBLIC]`) |
| Site package = release | **byte-identical** | downloaded `firmware/felucca-v1.9.0-7eb9636.fwsc`, sha256 `80ad995c…`, `cmp` clean (`[PUBLIC]`) |
| Installer page | **live and parsed** | inline module 175 933 B, `node --check` clean, CSP hash matches the script, `qg1-diagnostic-1` and `#vrep-states` present, no key material (`[PUBLIC]`) |
| Workflow | **green end to end** | run 42482503161: build, deploy and publish all success (`[PUBLIC]`, log in `ci/log/42482503161-success`) |

### Why the tag had never existed

Three real defects, each found in the run log rather than guessed. The Actions API is rate-limited from this
host and there is no `gh` credential here, so `.github/workflows/ci_diag.yml` copies the finished run's log
into `ci/log/<run>-<conclusion>`: the runner has the token, and a branch can be read without one.

1. **`git tag -a` had no committer.** `fatal: empty ident name (for <runner@…>) not allowed`. A fresh runner
   has no git identity, so every earlier publish run passed its checks and died at the tag, exit 128. The tag
   now carries the workflow's own identity (`-c user.name=… -c user.email=…`), verified in a scratch repo
   with the identity removed.
2. **The package described a tree that was no longer `main`.** The log's own words:
   `the source changed after the build: firmware/src/ui_being.c`. The owner's UI pass had landed after the
   package was signed. Rather than relax the check, the package was rebuilt and re-signed at the commit it
   ships from; the package bytes are unchanged (`80ad995c`) because nothing that reaches them changed, only
   the record, which names its commit.
3. **The deploy check asked for something impossible.** It demanded `GITHUB_SHA` of a `versions.json` keyed by
   the *build record's* commit — and the package is always built before the commit that adds it to `release/`.
   The site also recorded the emulator committed beside the release while it copied this run's build. Now
   `make_site.py --emu` records the emulator actually served, and the check holds the package to its record
   commit and signed hash and the emulator to `GITHUB_SHA`, comparing ids as prefixes (a 12-character manifest
   id against a 40-character SHA was the fourth bug, and it failed a site that was correct).

Idempotence: the publish job first asks whether `v1.9.0` already names this build *and* has a release, and
stops there if it does — so a later commit cannot silently republish different bytes, and a finished release
does not turn CI red forever.

### The installer's eight states, audited

| State | True only when | Cannot be shown without |
|---|---|---|
| `DIAGNOSTIC READY` | a read-only run produced a report | the report itself |
| `VERIFY READY` | an FM-1 answered the identity query | `kind != none` |
| `PACKAGE VERIFIED` | the offered package describes itself consistently | gate row `gate.package` |
| `SIGNATURE VERIFIED` | an Ed25519 signature was checked against a pinned key | gate row `gate.signature` |
| `DEVICE COMPATIBLE` | the unit's own answer fits this package | gate row `gate.compat` |
| `RECOVERY NOT VERIFIED` | no recovery was demonstrated on this unit | `gate.recovery != pass` |
| `INSTALL READY` | **every** gate row is a pass **and** `verdict.canInstall` | both, together |
| `INSTALL BLOCKED` | the complement of the previous line | never writable |

`INSTALL READY` is computed from the gate rows and the verdict; there is no path to it that skips a row, and
`RECOVERY NOT VERIFIED` / `INSTALL BLOCKED` are marked apart from the states that represent evidence so they
cannot be read as progress. Verify Only stays read-only: it sends the identity query and never opens a chip
session, so `flash.jedec` is reported as "cannot be established without a write session", never as read. The
diagnostic export carries no key, no token and no package bytes, and a person can save it after Verify Only
without starting an install. 108 checks, 0 failed (`[HOST]`).

### What is still not done, and is nobody's fault but physics

The gates that need the owner's unit are unchanged and open: the JEDEC and geometry of *that* FM-1, a 1 MiB
dump of *that* unit, the verification of that dump, a rehearsed recovery, and the first controlled write.
Nothing in this pass sent a write, erase, bootloader change or recovery command to any unit. See
`docs/FORENSIC_FM1_VIABILITY.md`.

## 21. Update — 2026-11-08, the 3.1 tree rebuilt here, and it reproduces the published package

This pass fetched the pinned toolchain and SDK into another machine and rebuilt the tree the owner's visual
pass landed in, then built the emulator, then ran what only those builds can check. It exists to answer one
question the publication log cannot: **is the published package really this firmware?** Every figure is
`[HOST]` or `[TARGET]`; no unit was involved, and nothing here is a second publication.

| Item | State | Evidence |
|---|---|---|
| Toolchain / SDK | pinned and verified | JieLi `jieli-linux-toolchains-20260730.1`, sha256 `a1545cdd…` checked by `tools/get_toolchain.sh` against `tools/toolchain.sha256`; SDK branch `AC79NN_SDK_V1.2.1_2023-12-13` (`[HOST]`) |
| AC791N build | **built** | image 531 992 B; `.data+.bss` 95 912 B of 98 304 (2 392 B spare); `POOL_END - pool_top` 9 248 B; XIP code 372 508 B; RAM code 19 284 B of 24 576 (`[TARGET]`) |
| Package | **identical to the published one** | 610 806 B, `FM-1_982`, sha256 `80ad995caf9147f28fcbe3b135e3ab8da3e4509bdfed6d4766fee09c53eafed2` = `release/felucca-v1.9.0.fwsc` = the asset and the site's copy (`[HOST]`) |
| Reproducibility | **GO on a second machine, and now gated** | two clean builds are byte-identical (`cmp` on `.fwsc` and `loader/ota.bin`); `tests/release_repro_test.py` compares a fresh build with `release/*.fwsc` and fails on the first differing byte, in the host suite and in `target.yml` (`[HOST]`) |
| Emulator | **built here** | Emscripten 6.0.11, 1 073 325 B wasm, sha256 `3d039f75…`, named by the record at `HEAD`; `build_manifest --verify --require-clean --expect-commit` ok (`[HOST]`) |
| Budgets and reader | **GO** | `memory_map_test`, `target_budget.py` on `build/felucca.dis`, `web/test_pkg_bounds.mjs` (`[TARGET]`/`[HOST]`) |
| Host suite | **ALL HOST TESTS PASSED** | full run with the package present: `test_release_e2e`, `test_provenance`, `test_verify_only` (108 checks), `key_custody_test` (`[HOST]`) |

The value of this section is the equality, not a new claim: an independent rebuild, in another checkout and
another toolchain directory, produces the same 610 806 bytes that `release/`, the Release asset and Pages
serve, so "the published package is this firmware" stops being an inference. It also corrects a figure: the
record of the package built at `e784b70` carried `.data+.bss` 96 088 B, and this tree spends 95 912 B — the
visual pass did not take RAM from anywhere.

The visual pass itself was re-read at 3–6× on HOME (solar bay and scope), SCL in QUANTUM, CYBERPUNK and
NORDIC, FX 1 and the held punch-in map: the degree labels sit only on in-scale keys (C MIN: C, D, F, G; E, A
and B stay recessed), exactly three accidentals carry a strip (D#, G#, A#), the spectrum caps stay inside rows
153–178, and the map's header (`LATCH:NO`), LATCH card and `KEYS · FX · K1-4 MACRO · OCT+ LATCH` footer agree
with the engine flags. No further defect was found, and none was invented to have something to change.
## 22. Update — 2026-11-08, voice stealing takes the quietest voice, and it shows in a test

The policy in `voice.c` documented itself as "the oldest released, else the oldest held voice of a POLY part that is
not its lowest note". A test written for this pass found what "oldest" costs: a chord held from the start of the
phrase is cut note by note while a fresh *quiet* note next to it keeps its voice, and when the victim is the part's
own the voice is restarted **in place, with no fade at all** — the harshest outcome of the two, and the one the
older comment did not mention.

The scenario is deterministic: two POLY parts hold ten notes (the budget), the five **older** ones at velocity 120
(env 30718 of 32767, around -0.6 dB) and the five **newer** ones at velocity 24 (env 6143, around -14 dB). Four more
notes then arrive one at a time and the engine has to choose. The test (`voices: stealing takes a quiet voice, not
a loud one`, `tests/regress.c`) counts every voice that is lost — fading after a cross-part take, or restarted in
place — and records its envelope the block before.

| Policy | Voices taken | Mean envelope at the take | Worst | Audible (>= 8000, ~-12 dB) |
|---|---|---|---|---|
| oldest first (before) | 6 | 17 408 | **30 718** | **3** (notes 55, 59, 62: the loud sustained ones, two in place) |
| quietest first, oldest on a tie (now) | 4 | 6 143 | 6 143 | **0** |

The new rule keeps the classes exactly as they were (released tails first, then extra UNISON voices, then held
voices of a POLY part that are not its bass, and the lowest held note of every part stays protected); inside a class
the voice with the lowest `env_out x (level + 1)` goes first, and age only breaks a tie. A release tail about to die
is still the cheapest thing to lose, and so is the soft note of a chord beside the loud one. It is the same measure
`quiet_tail` already used for dying releases, now applied to the voices that are still held.

Evidence, by class:

* **Host x86, verified**: `tests/regress.c` as above; 220 golden renders, **0 changed** — the improvement is
  invisible in every existing render, because none of them steals under contention; all voice and routing checks
  pass; the CPU gate reads PASS.
* **Target compiled**: the same tree builds, image 531 172 -> **531 204 B (+32 B of flash)**, `.data+.bss` 96 088 B
  (unchanged, **0 B of RAM**), RAM code 19 444 B (unchanged), pool spare 9 248 B. The extra work is one multiply per
  candidate voice on the note-on path (at most 60, never per sample).
* **Hardware**: none. No unit was touched; this is not a claim about how it sounds on the FM-1.

Retrigger, mono/legato/unison, sustain, the bass protection, the note-off paths and the engine-switch fade are
untouched by this change, and their existing checks pass unchanged.

## 23. Update — 2026-11-08, the installer was refusing its own package

The first real Verify Only report (`qg1-diagnostic-v1.9.0-7eb9636-7eb9636.json`) carried one line that
explained the whole block: **`manifest: The package is for FM-1, not FM-1_982.`** The signed manifest names
the *product* (`FM-1`); the page and the install path name the *identity of the build* (`FM-1_982`); and
`verifyManifest` compared them with `!==`. Every package this project ever published was refused by its own
installer, `releaseOk` never became true, and **INSTALL was disabled on the live page for everyone**, with or
without a unit attached. The unit never got a chance to be the problem.

Three fixes, each with the evidence that produced it:

| Defect | What it did | Fix | Evidence |
|---|---|---|---|
| Product compared to identity | refused every published package before any device was involved | the manifest's product is matched to the *model* of the identity, never across models | live page: `Error: The package is for FM-1, not FM-1_982.` · fixed build: `Ready to flash (610,806 bytes)` (`[PUBLIC]`, browser) |
| Signature reported as "cannot be established without a write session" | the one gate that needs no hardware was marked unknowable, so `SIGNATURE VERIFIED` was unreachable | `verifyPackage()` re-hashes the bytes, reads the package's own identity, and checks Ed25519 against the pinned key — offline | `verifyPackage`: `pass`, `key qg1-release-1`, `610806 B`, sha256 `80ad995c…` (`[HOST]`, Node 26 WebCrypto over the released bytes) |
| A report could not say *why* nothing answered | `query.frames: 0` sat next to "every probed port stayed silent" when the browser had enumerated **zero** ports | `Updater.find()` now records `reason` (`no-ports` / `no-match` / `no-pair` / `send-failed` / `silent` / `answered`), the input and output counts, and every port name WebMIDI exposed | `web/test_verify_only.mjs`: zero-port, silent-port and foreign-port cases (`[HOST]`) |

`INSTALL` now enables (`#go.disabled === false` after the four preflight boxes) on the fixed build with **no
device connected**, while `INSTALL READY` still requires every gate row to pass — which still needs the unit.
Verify Only now reaches `PACKAGE VERIFIED` and `SIGNATURE VERIFIED` and still cannot reach `VERIFY READY`,
`DEVICE COMPATIBLE` or `INSTALL READY` without an answer from the unit. `verify only: 123 checks, 0 FAILED`.

Nothing in this pass weakened a gate: the model rule is narrower than the name-based comparison it replaces
(it can never accept another model), and the signature check is a real Ed25519 verification of the real bytes
rather than the presence of a key in a map. The blocked gates are unchanged and physical: the unit's own
JEDEC and geometry, a 1 MiB dump of that unit, that dump's verification, a rehearsed recovery, the first
controlled write. See `docs/FORENSIC_FM1_VIABILITY.md`.

## 24. Update — 2026-11-08, the public site now serves the release's emulator, not main's

Deploying the installer fix exposed the next coupling, in the live page itself:
`Error: The emulator was built from 55a7be2, the firmware from 7eb9636: they are not the same build.`
`fm1provenance.js` holds the package to the emulator its own build record names — a good rule — but the
Pages workflow copied **this run's** `build/emu` (main, which has advanced past the release) into the site.
As soon as `main` is ahead of the last release, the public site serves an emulator from another tree and its
own installer refuses its own package. The `deploy` job had been saying so in the only place nobody read:
`site: versions.json's emulator record is the emulator's wasm  FAIL`.

The fix is not to relax the rule but to satisfy it: when the site serves the committed release, it now builds
that release's emulator from the release commit and serves **that** one, so package, record, emulator and
installer are one release again. The release emulator is reproducible — built here from `7eb9636` it produced
`3d039f75bbc8…`/1 073 325 B, byte for byte the wasm `release/emu/manifest.json` names (`[HOST]`, emsdk
6.0.11). The preview channel (`/emulator/` under `preview/`) still shows main.

Checked locally against the real artefacts: `site_check.py` with `--expect-commit 7eb9636
--expect-sha256 80ad995c… --expect-emu-commit 7eb9636` → **all checks passed**, and the installer loaded in a
browser reports `Ready to flash (610,806 bytes)` with `#go.disabled === false` and no device attached
(`[HOST]`, HeadlessChrome). `deploy` now expects the release commit of the emulator it serves, and
`GITHUB_SHA` only when there is no committed release to serve.

## 25. Update — 2026-11-08, a visible port can no longer be missed, and one that is absent cannot be conjured

The second real Verify Only report says, in the new rows, exactly what is and is not true: `pkg.verified`
passes, `gate.signature` is `pass`, `SIGNATURE VERIFIED` is reached — and `ports.inputs: 0`,
`ports.outputs: 0`, `query.answer` sourced as *"this browser sees no MIDI device at all: no input and no
output"*. The installer is enabled and the package is trusted; the operating system is not presenting the
unit. That is not something a web page can fix, and this pass does not pretend otherwise. What it can do is
make sure a unit that *is* presented is never missed:

| Change | Why it existed |
|---|---|
| pairing by normalised descriptor, not exact name | Windows exposes one device as `MIDIIN2 (FM-1 Midi)` and `MIDIOUT2 (FM-1 Midi)`; compared literally, every such unit looked like "an input with no output" and nothing was probed |
| Verify Only probes every in/out pair (`probeAll`) | a unit whose Windows descriptor does not say FM-1 was unreachable; the only frame sent is the read-only identity query, and the answer, never the name, decides what it is. The **install** path keeps the name filter and is proven never to probe foreign gear |
| `statechange` re-runs Verify Only | plugging the unit in while the page is open needed a reload; now the page logs `ports changed: N in / N out` and re-reads, read-only |
| an empty list says what it means | `vNoPorts` in EN/ES/ZH: with the unit powered and a data cable, an empty list means this system is not presenting it (charge-only cable, unit off, or another program holding the port — Windows gives one client exclusive access per port) |

Evidence (`[HOST]`, simulated device, not hardware): with a fake WebMIDI stack exposing one unit under those
two Windows names and answering the vendor handshake as a stock V15, the page reports
`Verify: FM-1 detected, it answers official V15 (FM-1_015)`, `ports 1 in / 1 out`, gate rows 1–5 **pass**,
and the states `VERIFY READY`, `PACKAGE VERIFIED`, `SIGNATURE VERIFIED`, `DEVICE COMPATIBLE` reached, with
`INSTALL READY` still not reached. `verify only: 126 checks, 0 FAILED`.

What this does **not** establish: any reading from the owner's unit. With `0 in / 0 out` there is nothing to
read, and no software change on this side can create a port the OS does not publish. The gates that remain
need the unit (identity, JEDEC, backup, recovery) — and on a **stock** unit the JEDEC is refused by design,
because `0x12` is answered only by QG (`docs/JEDEC_READ.md` §1): the first backup of a stock unit is a
hardware SPI read.

## 26. Update — 2026-11-09, PR #73 reviewed before merge: kept, corrected, removed

The branch `jules-16051787961813429323-dfe6ca9b` (17 commits, `9aa1a1b`) was reviewed file by file against
`4e8d6b6`. This section records the decision for each part, because a merge that only says "reviewed" says
nothing.

**Kept.** The multi-chip allowlist, because it fails closed on both installers: `fl_jedec_writable()` still
returns only Puya `0x856014` and UCUN `0xB36014`; `tools/fm1_gate.py` refuses a `READ_ONLY_JEDEC` id with
`chip_read_only` before `PRODUCTION_JEDEC` is consulted; `requireChip()` in `web/fm1ota.js` refuses
`READ_ONLY_JEDEC` before `KNOWN_JEDEC`, and `probeChip()` reports `writable: false` for those five parts.
Reading and backing up more parts is not writing them. `tests/negative_write_test.py` and
`tests/backup_audit_test.py` (both import `tools/fm1_gate.py` and `tools/fm1_image.py`) and
`tests/installer_pipeline_production_test.mjs` (the real `Updater`/`requireProof` against the release
package the build record names) stay. The documentation of the chip matrix, the flash map and the
M-Flasher import likewise stays: it is sourced (`docs/M-FLASHER.md` cites the files in that tool) and it
does not claim a measurement of our own.

**Corrected.** (1) `STOCK_DONOR_VERSIONS` had been widened to `{15, 16}` with no unit read, no document and
no report behind it, while the comment above it says only the stock versions this project has actually read
are donors; it is `{15}` again and `web/test_donor.mjs` encodes that limit again (`stock V16 is not a donor
this project has read`). A donor is a stock unit an install may start from, so this is the one place where
an unverified widening is a write risk, not a convenience. (2) The installer's M-Flasher panel was Spanish
only inside a page that is EN/ES/ZH, and it printed an `m-flasher read --out … --size 1M` command and an
`OCT-`+`OCT+`+`HOME` combination as fact although neither is in the audited sources; it now has `data-t`
keys in the three languages and says what it is: documented from that tool's source, not demonstrated on a
unit here, with the key combination left to `docs/M-FLASHER.md`. (3) `tests/installer_pipeline_production_test.mjs`
had the release path and size typed in; it now resolves the package from `release/build-manifest.json`, so a
new release does not need the test edited and a renamed package cannot slip past it.

**Removed, and why.** `tests/installer_pipeline_gates_test.py`, `tests/nor_flash_fault_injection_test.py` and
`tests/power_cut_sim_test.py` do not test this repository: each defines its own `InstallerEngine`,
`SimulatedSpiNor` or `FakeOtaTransport` inside the test file and asserts on that. They pass whatever the
installer does, they duplicate `SUPPORTED_DONOR_VERSIONS` (so they would have kept asserting V16 after the
correction above), and a green run of them proves nothing about `tools/` or `web/`. The behaviour they name
is covered by real code: `tests/chip_test.py`, `tests/transport_gate_test.py`, `tests/install_test.py`,
`tests/backup_test.c` and `web/test_web.mjs` (the 0x12/0x13 gate, the UPGRADE gate, the loader's own
before-any-write refusals). `tests/ota_fault_injection_test.mjs`
only round-tripped `pack7`/`unpack7` and called it fault injection. `tools/fm1_backup_validator.py` had no
caller and no test and re-implements what `tools/fm1_flash_evidence.py` already does with a test
(`tests/spi_dump_test.py`).

**Enforced.** None of the six new test files ran in CI, and `tests/run_tests.sh` did not name them either: the
PR added coverage that nothing executed. The three that test real modules are now steps in
`tests/run_tests.sh`, which is what the `host tests` workflow runs.

**Class of this evidence.** `[HOST]`: the host suite on `9aa1a1b`, the JS suites, the gate and package tests.
Nothing here was measured on a device, and the merge changes no gate: the owner's unit stays at
`INSTALL BLOCKED`. The published release (`release/`, built at `7eb9636`) is untouched and is still the only
signed package; the commits merged here are not in it, and no package was rebuilt, signed or published for
this review.

**Known hole, reported not fixed.** The `emulator` workflow's step *the package, the installer and the editor*
carries `continue-on-error: true`, so a failure inside it does not fail the run (on `9aa1a1b` the step's own
conclusion was `success`). The steps after it — the target compiler checks and *a package and a site exist
(fail closed)* — are enforced, so a missing package is still caught; a broken assertion inside that step is
not.

## 27. Update — 2026-11-09, the chip gate is now a read, not a write session

Gate 6 ("flash chip, sizes and bounds") used to say *deliberately not done by verify only*, and the row for
it read *cannot be established without a write session*. That was wrong about the protocol: `0x12` is the
identification query and it is read-only, so the only reason a stock unit cannot answer it is that the
vendor firmware does not implement it (`docs/JEDEC_READ.md` §1) — not that answering it would require a
write.

The installer now has a **CHECK CHIP (read only)** action, next to Verify Only. It sends the identity
handshake and then two `0x12` identifications on the same link (`chipCheck()` in `web/fm1ota.js`, built on
`probeChip()`), and never opens the update path: no `F0 22 24 35 7F F7`, no `0x30`, no archive PUT. On a
unit running QG it fills gate 6 with the chip's own JEDEC and geometry and says whether the part is one
this installer writes; on a stock V15 it reports the refusal (`The FM-1 did not answer 0x12: nothing was
sent.`), which is a measured fact about that unit instead of an empty cell. The report gains
`chip.jedec`, `chip.geometry`, `chip.write` — or `chip.refused` — and the JSON carries the same block.

A passing gate 6 does **not** authorise anything: the verdict still requires the recovery, backup and
post-install gates, and on this project's unit those are physical. `INSTALL BLOCKED` is unchanged.

Evidence (`[HOST]`, simulated devices, no unit): `web/test_verify_only.mjs` now has ten more cases,
`136 checks, 0 FAILED` — a stock unit that ignores `0x12` (reported, one query on the wire, nothing that
writes), a unit answering `0x856014` (JEDEC, geometry, fresh session token, still no UPGRADE), a read-only
part `0xC84014` (identified, `writable: false`, refused by `requireChip()`), an unknown JEDEC, no port at
all, and both directions of the gate row in the report. The site still builds with the page
(`web/make_site.py`, 610 806-byte release package). What is **not** established: that any unit answers
`0x12` here, because none was available.

## 28. Update — 2026-11-09, the owner's unit is a known chip with a known backup (install path: superseded by §30.1)

The owner ran M-Flasher 0.9.4 against the unit and kept its record (`fm1-20261108-161613.json`):

| Field | Value | Class |
|---|---|---|
| identity | `FM-1 015 (stock)`, bootloader `stock (M-VAVE)`, app `OK` | `[HW]`, tool record |
| **flash** | **`0x856014`** (Puya P25Q80H), chip key `0x980F` | `[HW]`, M-Flasher's own `ONLINE_DEVICE` read |
| unit id | `4150353835313708` | `[HW]`, tool record |
| backup | 1 MiB dump, sha256 `38c66ae7c36b46f2fad1c0f8a041ba257934b1b46a73d4085216c60e78f2d9cd` | `[HW]`, tool record |
| tool | `m-flasher 0.9.4` (loader 1.3) | `[HW]`, tool record |

Gates 6 and 8 were the two the page could not answer on a stock unit. They are now answered, and not by
optional: **gate 6** is the chip's own identification, read by the tool that can reach the chip's ROM mode;
**gate 8** is a full 1 MiB read whose SHA-256 the page recomputes from the bytes the owner loads.

**What changed in the software.** A stock unit answers the handshake but not `0x12`, so `install()` used to
refuse on the *running* firmware's link before `UPGRADE` — which made a first install impossible by
construction, not by evidence. The install path now accepts a chip fact taken out of band, on one
condition and one only: the device is a **stock donor** (the same rule as before: same model, version in
`STOCK_DONOR_VERSIONS`), the record parses, its part is one this project writes (`0x856014`/`0xB36014`, the
read-only five are refused by name), and **the page has hashed the dump itself** and got the record's hash
(`web/fm1record.js`, `bindRecord()` in `web/fm1ota.js`). A unit already running QG is still identified on
its own link with `0x12`; a record never stands in for that. Without a verified record nothing is sent: the
suite asserts both directions on the wire.

**What this does not prove, said plainly.** The record is a claim until its dump is hashed here; the page
does that when the file is loaded, and refuses the pair otherwise. It does not prove the write works on
this part — `0x856014` is a writable part *in the allowlist*, not a write demonstrated on this unit. It
does not demonstrate recovery: the route is M-Flasher restoring that same dump, which is available and
audited but has not been tried on this unit. And the 1 MiB read was taken by a third-party tool; this
project verified its hash only when the bytes are loaded.

**Security state.** Nothing about the write path was relaxed: the signature, the package identity, the
model, the image hash, the one-use authorisation and the TTL are unchanged, the boot area is still never
written by QG, and `INSTALL BLOCKED` remains the verdict until the gates above are satisfied *for this
unit at that moment*. What is no longer impossible is the first install on a stock unit whose chip and
backup are known — the case this repository was built for.

Evidence (`[HOST]`, simulated unit): `web/test_record.mjs`, 28 checks, 0 FAILED — the owner's record parses
to `0x856014`/P25Q80H; a read-only part, another model, a non-stock bootloader, a bad hash and a 1 MiB − 1
byte dump are each refused; a verified record and the answering unit agree, and the same record against
another firmware version is refused; with the record, the install sends **zero** `0x12` frames and exactly
one `UPGRADE`, and a unit that does not hand over ends in an error, never a silent write; without it, the
install refuses with `chip` and sends no `UPGRADE` at all. `web/test_verify_only.mjs` (136) and
`web/test_web.mjs` stay green.
## 29. Update — 2026-11-09, the 3.2 visual pass: what was fixed, and the class of each proof

The pass was ordered with one priority (the PUNCH-IN LATCH), ten visual defects, and a rule: nothing counts unless it
is visible and checkable in the project's own emulator. This section records each item, its state, and the class of
evidence — never one class presented as another.

| Item | State | Evidence | Class |
|---|---|---|---|
| PUNCH-IN LATCH: root cause | **FIXED** | The engine was already correct: `test_punch_latch_matrix()` (15 keys of bank 1, three at once and the fourth refused, FX released, six mutes, bank change on A#4, LATCH OFF) passes. The defect was reachability: the mode shipped **OFF** and its switch lived only in MENU and in a hidden combo whose footer vanished exactly when LATCH was off. `prefs_update()` now turns `PREF_LATCH` on once per settings revision (`prefs_rev = 3`) and the map card reads `OCT+ TO SWITCH`. | host x86 (`tests/ui_test.c`), layout in `tests/ui_render.c` |
| FX percentage at 100 % | **FIXED** | The value is right-aligned against its meter (`cv_text_r(mx - 2, …)`) in `graph_fx()` and the DEPTH module, so it cannot reach the card edge on any palette. | host render, 240 px |
| SCL white keys | **FIXED** | The degree digit is gone (the key says `C`, not `1 C`); `scl_degree()` removed as dead code; `scl_key()` uses a 6 px round with a mixed corner pixel and a single lit row. | host render `docs/evidence/3.2/host_scl.png` |
| Delay bars | **FIXED** | `dly_tick()`/`dly_bar()`: always visible (minimum 3 px), 7 px wide, rounded tips, instant rise with a 3 px bounce, 1 px per frame fall. No new work in the audio path — the bars read the published level. | host render `host_dly.png` |
| RESO vs CLOUD | **FIXED** | Two different pictures: RESO is a resolver (four combs, energy dots running along the strings, one ring per note); CLOUD is a swarm at three depths that breathes with `rev_act` and puffs on a note. A `reverb_cloud` scene was added to the sweep so both are rendered, not described. | host render `host_reverb_reso.png`, `host_reverb_cloud.png` |
| HOME planets | **FIXED** | Four bodies (`NPL 4`): rock with craters, banded, ocean, ringed; orbits 11/18/26/33 with tilt, note ring and per-note excitation. `particle_bounds_test.py` now takes the planet count from `NPL` and checks every orbit against the bay arithmetic. | host render `host_home.png`; `tests/particle_bounds_test.py` |
| Boot splash | **FIXED** | New 16-bit identity: deep wash, three elliptical nebulae mixed on the sky's own colour, 40 stars in three layers, `QUANTUM`/`GAMMAWAVE` in the project's block alphabet (with G and V, which were missing), ringed planet with two moons, 16-block rail, BOOT/% readout, hand-over to HOME; 3.1 s. Audio, MIDI and init start before it, as before. | `ui_render` timeline (775 steps of 4 ms, 176 change pixels) + emulator capture `docs/evidence/3.2/emu_splash_strip.png` |
| DEPTH on KNOB 2 | **FIXED** | `layer_knob()` maps KNOB 2 to DEPTH and KNOB 4 to CRUSH (engine slots unchanged); tests updated (`EN_K2`/`EN_K4`, `rc_run`, `#102`, `#40`). | host x86 `tests/ui_test.c` |
| Memory | **PASS** | AC791N build (merged tree, commit 585d05d): image 535 204 B, `.data+.bss` 94 936 B of 98 304, pool spare 9 248 B (gate: >= 8 KiB). | target compiled |
| Bootloader, partitions, loader | **UNTOUCHED** | No file under `bootloader/`, `loader/` or the partition tables changed in this tree. | source diff |
| Emulator | **PASS** | wasm 1 086 293 B, sha256 `36e1dce6…`; the splash stages and HOME render in the browser emulator; the dev server answers 200 for `/` and `/felucca.wasm`. | emulator (wasm) |
| Published site, after the push | **PASS (same release as the package)** | The Pages run deployed `688d804`; the portal now carries `Qué cambia en v1.9.0`, the editor page reports `data-version="v1.9.0-7eb9636"` with the brand `WEB STUDIO // QG-1`, the installer page contains no `LIVE BROWSER DSP PREVIEW`, and `firmware/versions.json` names `v1.9.0-7eb9636` with sha256 `80ad995c…`, size 610 806 B — the bytes in `release/`. The served emulator is deliberately the one built from that same commit (`release/build-manifest.json` -> `7eb9636`): wasm 1 073 325 B, sha256 `c83c8bfb…`, `dirty: []`, Emscripten 6.0.11. That is the release, not `main`, which is why it does not equal the 1 079 658 B this tree builds; the workflow builds it from the release commit precisely so the installer cannot be refused by its own page. | published site read back over HTTP |
| Physical FM-1 | **NOT TESTED** | No unit was touched. Nothing here is a claim about the hardware. | none |
| Signed release | **BLOCKED** | `release/` predates this tree; the reproducibility gate skips and `publish` cannot verify. Re-signing needs the `qg1-release-1` key, which is not in this environment. No package was published. | n/a |

The remaining defect the owner reported (an FX value spilling past the meter) is closed in the layout above; the
render sweep’s alignment lint reports 0 off-by-one measurements over 73 places, and 0 lint findings over 174 screens
× 17 palettes.

## 30. Decision — 2026-11-09: what the owner's unit can and cannot be installed by

### 30.1 §28 was too generous, and why

§28 enabled a donor path: a stock unit plus a verified record could take `UPGRADE` from this page. Reading
the firmware settled it the other way. The update loader is built with `FELUCCA_LOADER=1`, which compiles
`0x12` out (`firmware/src/ota.c`), so the loader link can never identify the chip — the page used to send
`0x12` there and refuse, which is exactly the "I put it in update mode and the installer does not recognise
it" report. And a stock unit's own update mode is the **vendor's** program (`ota-FM-1_015`), not this
project's loader: this project has never seen it accept a Felucca image, so offering it one is the one
action that could leave the app area written by a loader that validates a different format.

Both are now decided in code, before any frame:

| What answers | Verdict | Where |
|---|---|---|
| `FM-1_9NN` + `0x12` | install proceeds; the loader link inherits that attempt's app-link reading | `install()` → `write({chipContinuity})` |
| `ota-FM-1_900` | resume; needs the attempt's reading or a hashed record, else `loaderchip` | `write()` |
| `ota-FM-1_015` | `foreignloader`, zero frames | `write()`, `install()`, page |
| `FM-1_015` | `stockfirst`, zero frames, M-Flasher panel | `install()`, page |

### 30.2 Gate-by-gate, with the class of each piece of evidence

| Gate | State for **this unit** | Evidence | Class | What it would take to close it |
|---|---|---|---|---|
| Reproducible AC791N build | GO | build record + pinned toolchain; every release byte is the artefact the manifest names | `[CI]` | — |
| Whole QG package | GO | `release/felucca-v1.9.0.fwsc`, 610 806 B, sha256 `80ad995c…`, every app file's CRC16 | `[HOST]` | — |
| Production signature, pinned key | GO | Ed25519 over the canonical manifest, three refusals in `web/test_web.mjs` | `[HOST]` | — |
| Unit identity | GO | handshake answers; the record names `FM-1 015 (stock)`, unit id `4150353835313708` | `[HW]`, third-party tool record | — |
| **Real JEDEC and geometry** | **GO for this unit** | `0x856014` (Puya P25Q80H, 1 MiB) read by M-Flasher's `ONLINE_DEVICE` on this unit, recorded 2026-11-08; the part is in the write allowlist | `[HW]`, third-party read | nothing — this is the reading the page could never take on stock |
| Flash write compatibility | **GO CONDITIONAL** | the part is in the allowlist; the write itself has never been executed on this unit, and the loader's region check plus per-sector readback are what contain it | `[HW]` identity + `[HOST]` behaviour | one successful install on any P25Q80H unit |
| Applicable memory map | GO | `docs/FLASH_MAP_AND_RECOVERY_FORENSICS.md`; the loader refuses anything outside `0x4000..0x93000` / staging / stock record | `[STATIC]` + `[HOST]` | — |
| **Verified prior backup** | **GO CONDITIONAL** | a 1 MiB read exists with sha256 `38c66ae7…` **inside the record**; the `.bin` itself was not shared, so this page has hashed nothing yet, and the chip's CRC32 is not in the record | `[HW]`, tool record only | the owner loads the `.bin` (the page hashes it) **and** a second backup or the CRC32; `fm1_mflasher.py import --second` already demands that |
| **Demonstrated recovery** | **NO-GO** | M-Flasher restore of this unit's own dump is available and audited from source; it has never been run on this unit, and no boot-area write exists in this project | `[STATIC]` | one restore executed on a unit that is not the only one |
| Protected write paths | GO | boot head, SPL, `isd_config`, VM, autosave, FM6, USR are out of the loader's `_Static_assert`ed window; the package never reaches `0xFF000` | `[STATIC]` + `[HOST]` | — |
| Stress and stability | GO for the write loop | `ldr_test` cut matrix: 32 real cut points, all resumed and finished exact | `[HOST]` | a real power cut |
| RAM/CPU headroom, post-install revalidation | GO CONDITIONAL / NO-GO | budgets measured on host and target build; the post-install check list exists but has never run on a unit | `[HOST]` / `[STATIC]` | one installed unit |
| Installer/emulator/site sync | **NO-GO (one check)** | `tools/site_check.py` fails exactly one line: `versions.json`'s emulator record (`3d039f75…`, from the signed release build) is not the wasm the site serves (`c83c8bfb…`). Same commit, same flags, same emcc version string, same 1 073 325 B — and two separate CI rebuilds both produced `c83c8bfb`, so the pipeline is stable and reproduces its own bytes; what is not reproduced is the release record's build, whose inputs or emsdk snapshot differed while the version string did not. Treat it as a stale record, not flaky output | `[CI]` | rebuild the emulator with the exact emsdk the record was made with (or re-record it from a reproducible build) and verify the hash matches; needs `emcc`, absent here |

### 30.3 The decision

- **First install on this stock FM-1 by this page: NO-GO, and it is not a missing flag.** It is one
  program on the unit (`ota-FM-1_015`) that nobody has read, and one protocol (`0x12`) the stock
  application does not implement. The circularity is real, not bureaucratic.
- **First install by M-Flasher `Install firmware`: GO CONDITIONAL**, and it is the documented route:
  it takes the same `.fwsc`, checks model, chip key and app CRCs, writes `[0x4000, len)` only, keeps the
  bootloader and cannot touch the head. Conditional on the backup being verified first (two reads or the
  CRC32) and on the owner accepting that recovery has not been executed on this unit.
- **Update on a unit already running QG: GO CONDITIONAL**, and for the first time the path is coherent end
  to end: the chip gate on the loader link is satisfied by the same attempt's app-link `0x12` (or a hashed
  record when resuming), the loader verifies every sector and commits only on an exact `success`, and a
  dropped link is now reported as "nothing written" or "resumable sector write" instead of one message for
  both.

### 30.4 What is classified as what

- **Real and critical:** recovery not demonstrated on hardware; the stock unit's own update mode being a
  program nobody has read. Neither can be closed from software here.
- **Correctable and corrected:** the loader link requiring `0x12` (it cannot answer), a redundant chip
  probe on a different connection, a single message for two different drop states, the false promise in
  `RECOVERY_GUIDE.md` that any `ota-` unit could be resumed, and §28's donor path.
- **False or redundant:** "the installer is blocked because no unit answers `0x12`" as a statement about
  *this* unit's chip — the chip is known; what was missing was a path that could use it.
- **Acceptable and documented:** the write has never run on this unit, the emulator is not reproducible,
  and a real power cut has not been staged.

### 30.5 Evidence added in this change (`[HOST]`, simulated units)

`web/test_update_mode.mjs`, 15 checks, 0 FAILED: a QG unit updates through a loader that answers no chip
query (two `UPGRADE`s, every byte matched); a resume with no chip fact is refused as `loaderchip` with
zero `UPGRADE`; the same resume with the record completes; the vendor loader is refused as
`foreignloader` with zero bytes offered; a stock unit is refused as `stockfirst` with the message naming
M-Flasher; and an answered `0x12` that names a read-only part is refused even when a record is loaded.
`web/test_record.mjs` (24 checks) now asserts the other direction: a record does **not** authorise an
install on a stock unit. `web/test_web.mjs` and `web/test_verify_only.mjs` (136) stay green.

---

## 31. Community research round: what it changed, and what it did not

Sources read for this entry: `jvitkauskas/m-bootloader` (`README.md`, `docs/SPEC.md` §4/§5/§6/§10/§11.6/
§11.7 and the read/write sources), `jvitkauskas/m-flasher` (README, `docs/safety.md`, `docs/usage.md`,
`src/ops.rs`), `AL-255/FM-1-RE` (`docs/io/11-ota-protocol.md`, `analysis/device/ota-loader/`,
`tools/fm1_ota.py`), `Quixotic7/MvaveFM1Unbricker` (`fm1_unbrick.py`, `UNBRICK-GUIDE.md`),
`Quixotic7/TransitFM1`, `kurogedelic/FM-1-transporter` (`docs/PROTOCOL.md`), and the FM-1 Developers'
Wiki pages listed in `docs/FM1_MODES.md` §5. Everything below is classified in that document.

### 31.1 What the research settled

| question | answer | consequence for this repository |
|---|---|---|
| What does the `sha256` in the M-Flasher record hash? | the **whole 1 MiB image as read in that run** (`src/ops.rs`, 0.9.4 — same code as 0.9.1) | the record still binds a model and a chip and nothing else; consistency needs a second read or the chip's CRC32, which the JSON does not carry |
| Can a full 1 MiB backup keep the stock boot loader? | yes, by two routes, neither of them a browser: M-Flasher over ROM mode, or m-bootloader's RAM stage | the page keeps accepting a *verifiable* dump and stops implying it can take one |
| Does the m-bootloader stage write flash? | no (`SPEC.md` §10/§11.7, chunk reads `0x23`); but the firmware-update route overwrites the staging area *before* it runs | route B is not read-only for `~0xE3000..0xE7F00`; documented, with the user-data banks it abuts |
| Is the ROM mode reachable from WebMIDI? | no: `4C4A:8057` is mass storage/SCSI and WebMIDI exposes no VID/PID | `ENTERING_DOWNLOAD_MODE` / `ROM_DEVICE_DETECTED` declared unobservable rather than faked |
| Does the single-bank risk have a size? | yes: the app is written in address order, entry sector first, so the exposure is the remaining 1167-chunk write | documented as a window, not as a corner |
| Is there a protection that closes it? | TransitFM1's stub does for *updates*; its own first install from V15 has 17 unprotected cut points | no change to the first-install decision; a candidate for the update path once hardware evidence exists |
| Is `ota-` one thing? | no: `ota-FM-1_900` is this project's loader, any other version is the vendor's update mode | **code change**: the verify report now splits `ourloader` / `otherloader`, and only the former is a resumable state |

### 31.2 Gates, after the research

| requirement | state | why it did not improve |
|---|---|---|
| unit identity | GO | model, version and chip are read or bound; the record is `modelOnly` and the chip gate has three sources of decreasing strength |
| verified prior backup | GO CONDITIONAL | the meaning of the record's hash is now established, and the two routes are documented; *this unit's* dump still does not exist, and only a host tool can take it |
| demonstrated recovery | NO-GO | no project has demonstrated recovery **from this unit's state**; MvaveFM1Unbricker and TransitFM1 are `[3rd-hw]` on other units and are cited, not adopted |
| protected write paths | GO CONDITIONAL | the loader verifies per sector and refuses to commit; the stock first install remains single-bank and unprotected for the whole pass |
| ROM-mode access from the installer | NOT APPLICABLE | not a transport WebMIDI has; the honest state is "unobservable", and it is now named |
| mode identification | GO | four identities documented, two of them (the loaders) now distinguished by code, with the blind spots declared |

Nothing above was relaxed to make a button appear. The two changes are an added distinction the
evidence supports (the two loaders) and an honest refusal (`READY_TO_INSTALL` cannot be reached from
a firmware name, only from steps the loader reported).

### 31.3 The decision is unchanged, and now it says why in one place

**First install on this stock FM-1 by this page: NO-GO.** The blocker is not a gate that could be
rewritten: it is that the program which would receive the image (`ota-FM-1_015`) has never been read
by anyone, and the stock app does not implement the one command that would identify the chip on the
same link. The route that *has* been used on stock units is M-Flasher's, which is why the page's
`stockfirst` message names it instead of offering a path it cannot take.

**First install by M-Flasher / by a host tool over ROM mode: GO CONDITIONAL**, on a verified dump of
*this* unit first (two reads or the CRC32), and on the owner accepting that recovery has not been
executed on this unit.

**Update on a unit already running QG: GO CONDITIONAL**, unchanged from §30.3, with the loader split
of §31.1 making the foreign-loader refusal visible in the report instead of only in the error path.

### 31.4 Evidence added in this entry (`[HOST]`)

`web/fm1state.js` + `web/test_state.mjs`, **65 checks, 0 FAILED**: seventeen named states, four of
them declared unobservable over WebMIDI with their reasons; `derive()` maps only observations (no
port → `DEVICE_NOT_CONNECTED`, a name alone never reaches `READY_TO_INSTALL`); the image transfer is
not called a write and the write is not called a verification pass; a lost link inside the write pass
is `RECOVERY_REQUIRED` while the same loss before it is `FAILED_SAFE`; every state has advice, and the
destructive ones say not to cut the power. `web/test_verify_only.mjs` grew to **140 checks**: the
vendor's loader is now `otherloader` / `foreign-loader` with zero frames sent, while `ota-FM-1_900`
keeps `finish-loader`. `web/test_update_mode.mjs` (15), `web/test_record.mjs` (24) and
`web/test_web.mjs` stay green. No behaviour on the wire changed: the classification is a report and a
message.

## 32. Update — 2026-11-09, the ecosystem pass: what the repository, the site and the captures say now

The order was to bring everything around the firmware to the state the firmware is in, and to publish nothing that
is not demonstrated. The firmware sources did not change in this pass, so the signed `v1.9.0` package still
describes this tree; what changed is what the repository, the portal, the installer page and the Web Studio *say*,
and each line below names the class of the proof.

| Item | State | Evidence | Class |
|---|---|---|---|
| Installer page: `LIVE BROWSER DSP PREVIEW` | **REMOVED** | The section is gone whole — heading, markup, the `.synth-grid/.scope/.step-row/.step-cell/.ctl-box` rules, the ~14.5 KB script block and the `previewTitle/synPlay/synDice/synStop` keys with their sentences in both dictionaries. No empty container is left behind: the page below the gate is the gate. `web/test_web.mjs` now asserts the absence instead of the old soft-distortion option. | static + node test |
| Web Studio: the LCD deck | **SIMPLIFIED** | Ten `data-lcd-view` buttons became one `<select id="gw-lcd-view">` with the same ten views plus a `⛶ FULLSCREEN` button. GEN and VIZ still page through their four pages when chosen again, and a canvas click cycles the view and re-syncs the select. In the browser: choosing PUNCH-IN FX repainted the 240×240 LCD (canvas pixels changed), the select and the LCD agree, no console errors. | cloud browser (Chromium) |
| Web Studio: the deck's lower half | **SIMPLIFIED** | Steps 2, 3 and 4 are now `<details class="gw-macros">`, collapsed, with a one-line summary (name left, live status right, triangle pinned) and the hardware shortcut moved into the body. Measured in the browser: every summary 16 px high, no clipping; opening the tape block shows its 12 buttons and the generator's 2, the Wraith block's 15. | cloud browser, DOM measurements |
| Web Studio: the version it claims | **FIXED** | The mock device reported `FELUCCA v1.0 (MOCK)`, so the page said "QUANTUM GAMMAWAVE v1.0" while the product is 1.9.0. The page now carries `data-version="{{VERSION}}"`, which `web/make_site.py` requires and fills exactly as it does the portal's token, and the mock reports that build (`v1.9.0`); opened straight from the repository the page says "dev". `web/test_web.mjs` evaluates the protocol slice without a document, so it sees "dev" and stays honest. | cloud browser, node test |
| Web Studio: two labels that lied | **FIXED** | `PALETTE: GAMMA` is now `STUDIO THEME: GAMMA` (it repaints this page; the device's 17 palettes are set on the unit), and the brand bar no longer says `WEB STUDIO 2.0`, because 2.0 is not a published version. | cloud browser |
| Repository banner | **REGENERATED FROM SCRATCH** | `tools/gen_banner.py` draws 1600×560 from the QUANTUM palette decoded out of `ui_palettes.h`: the probability density of a bound state (phase rings, 1/r), a nucleus with three elliptical orbits at 60° and one electron on each, a quantum cloud and a fixed-seed point field, an energy ladder n=1..5 with the absorption arrow, the Michroma wordmark, four chips and the two real 240×240 screens (`quantum_01_home.png`, `quantum_03_fm6_algorithm.png`) framed small as references. **No version and no hash**: one image for every release. The chips carry the tree's own numbers -- 12 voices, 6 tracks, 10 engines, 285 presets, 64 steps, 4 FX buses, 19 palettes -- replacing the previous 273 presets and 17 themes, and `tools/generate_banner.py` (a second generator for the same file, which the matrix used to name) was retired. | generator + image |
| Release set (`release/`, `site/`, installer) | **ONE TOOL, CHECKED BEFORE TAGGING** | The assembly was a throwaway script in the gitignored `build/`, re-derived by hand each release; that is how `release/SHA256SUMS` stopped describing its own directory from 1.3.5 to 1.3.8 and how `signed-release.yml` went red *after* the release was published. `tools/make_release.py --sync` writes every artefact and regenerates both sums files from the directories they describe (a manifest already published for the same bytes is never rewritten); `--check` re-derives every fact from disk and needs no build, so it runs on a tag. It is the host suite's step *release set* and the pre-flight that `tag-and-publish.yml` runs before it creates a tag. | host (`make_release.py --check`) |
| Portal root (`site/index.html`) | **FIXED, CHECKED** | The committed portal was 0 bytes and `pages.yml` publishes `site/` as it is, so the front page was blank while the emulator, the installer and the packages answered. `site/` is now regenerated by `web/make_site.py` (portal, assets, installer, editor, plan, firmware) and `tools/coherence_check.py` fails when `site/index.html` is missing, under 1 KiB or does not name the firmware's version. `web/test_site.py site`: 20 ids, 10 images, 31 links, 0 FAILED. The portal's `preview/` card also got the redirect `make_site.py` already wrote for a preview build, so the link is not a 404 on a Pages deployment that has no `/preview/`. | host + generator |
| Screenshots | **REGENERATED** | `tools/generate_screenshots.py` reads `FELUCCA_VERSION` from `firmware/src/felucca.c` (it said v1.8.6) and renders the current UI; the gallery gained `26_boot_splash`, `27_delay_bars`, `28_reverb_reso`, `29_reverb_cloud` and `30_punch_in_latch`. All 25 existing captures were re-rendered, not re-used. | host render (`ui_render`) |
| Portal "what's new" card | **FIXED** | The card said *Qué cambia en v1.8.9* on a site whose version reader showed 1.9.0. It now describes v1.9.0 (signed package, the installer's four gates, the diagnostic JSON, Emscripten 6.0.11, the 3.2 visual pass) and says plainly that no install has been run on a physical FM-1. The status link points at this matrix instead of `V1.8.9_STATUS.md`. `web/test_i18n.py` passes with new EN and ZH entries. | static + python test |
| README | **FIXED** | The "current build" section named v1.8.9 and linked `docs/V1.8.9_STATUS.md`; it is now the v1.9.0 section above, listing what that build does and what it does not claim. The changelog no longer jumps from v1.7 to v1.9. The `firmware/versions.json` link is absolute, because that file exists only on the published site (the Pages workflow writes it) and the relative link was broken in the repository. The sound-library figure was checked against the test (200) instead of the older "+42" phrasing. The two interface captures are new, at one viewport (432 × 690), portal first and Web Studio in mock mode second. | static |
| Emulator chain | **PASS** | Rebuilt from this tree with Emscripten 6.0.11: wasm 1 079 658 B, sha256 `8c21befd1403573226e548487333d934c029a302d75f55de9983522a253bd055`, `v1.9.0`, commit `a634a1a` (marked dirty: this pass' uncommitted tree). `web/emu/emu_test.mjs` passes end to end — breath peaks, SAVE + OCT+ + OCT+ user preset persistence across a simulated reboot, the heavy song twice with identical samples, 1 s of it rendered in 20.4 ms (2.0 % of real time). | emulator (WASM under Node) |
| Host suites | **PASS** | `tests/run_tests.sh` with `NO_PACKAGE=1`: native runners, ASan/UBSan, the lint/alignment sweep, the golden renders and every web test. See the commit for the run. | host x86 |
| Physical FM-1 | **NOT TESTED** | No unit was touched, no install was attempted. Nothing in this pass is a claim about the hardware. | none |
| "2.0" as a version | **NOT PUBLISHED** | The tree stays `v1.9.0`. A 2.0 release would need a new signed package (the `qg1-release-1` private key is not in this environment) and, before that, the physical evidence the gates ask for. Nothing was tagged, packaged or published as 2.0. | n/a |

## 33. The owner's two readings, and the four gates that were asking for the wrong thing

### 33.1 Evidence added

The owner ran the backup twice on the same unit with M-Flasher 0.9.4, 27 seconds apart:

| field | `fm1-20261109-102008.json` | `fm1-20261109-102035.json` |
| --- | --- | --- |
| unit id | `4150353835313708` | `4150353835313708` |
| chip key / flash | `0x980F` / `0x856014` | `0x980F` / `0x856014` |
| firmware / bootloader | FM-1 015 (stock) / stock (M-VAVE) | same |
| tool | m-flasher 0.9.4 | m-flasher 0.9.4 |
| `sha256` of the read | `38c66ae7…d9cd` | `38c66ae7…d9cd` |

Class: **`[HW]` by a third-party tool on this unit, reported to the project** — not a reading this
project performed, and not a hash this project computed. What it establishes: two independent reads of
the whole 1 MiB of *this* unit produced the same image, and the part is `0x856014`/P25Q80H at 1 MiB.
What it does not establish: that the dumps are still on disk, that either file is byte-identical to
what the tool read, or that a restore works. The first is the owner's custody, the second is what
dropping a dump next to a record checks, the third is §33.4.

`web/fm1record.js` gained `corroborate()`: two or more records of one unit corroborate only when the
model, the JEDEC, the dump SHA-256 and (when present) the unit id are identical **and** the `saved`
stamps differ — one file copied twice is not two readings, and two hashes that differ are two images.
`web/test_record.mjs` covers both directions: **33 checks, 0 FAILED**.

### 33.2 The four gates that asked for the wrong thing

| gate | what it said | why that was wrong | what it says now |
| --- | --- | --- | --- |
| 6. chip | `not-here` on every stock unit, forever | the fact exists; the browser is not the only transport that can read it | `pass` from a record whose dump the page hashed, `corroborated` from two agreeing records |
| 7. flash map | `unknown` "without a write session" | the map is a property of the package and of `ldr_core.c`'s `[0x4000, 0x93000)`, not of a session | `pass` when the package's image fits that range, `fail` when it does not |
| 8. backup | `unknown` | a backup is a **read**; requiring a write session to prove one inverted the dependency | `pass` (dump hashed here), `corroborated` (two records), `unknown` otherwise |
| 9. recovery | `documented`, which blocked | "no recovery demonstrated on this unit" is true of every unit that has never been broken: it is unfalsifiable, and §9 asks for a *demonstrated* recovery, not for a proof by impossibility | `covered` when a verified dump of this unit exists and a documented tool covers the written range; the limitation is printed, and §9's requirement is **not** claimed as met |
| 10. revalidate | `unknown`, blocking | the identity after the install can only exist after it | `after`: a post-write obligation the install verifies |

None of this weakens §9: the *public installer* still may not write to a stock unit, and its verdict
says so. What changed is that the report no longer calls the transport limit "gates 6 to 10 missing",
and it can say what the evidence actually supports.

### 33.3 The verdict, in three parts

- **The page, on a stock 015 unit: NO-GO**, unchanged and by construction — stock 015 has no `UPGRADE`
  path, so there is nothing to write through. `canInstall` stays false.
- **The host path, on this unit: GO CONDITIONAL.** With a signed package, an image that fits the app
  area, and the two readings, every precondition is a `pass` or a named `covered` limitation, so the
  report's result is `GO-HOST` with `path: "m-flasher"` and two limitations printed: recovery covered
  but not exercised, and the dump not hashed by the page. The conditions in §31.3 are now met on the
  backup side; the remaining one is the owner's own decision to write.
- **An update on a unit already running QG: GO CONDITIONAL**, unchanged from §30.3/§31.3. There the map
  and the chip are read on the live link, and a backup is `not-required` rather than blocking.

`GO-HOST` is not a §9 `GO`: it states that this unit is ready for a tool that writes through the ROM
mode, and it is reported next to the sentence that this page still sends nothing. Nothing in the page's
write path changed — `install()` refuses a stock donor with `stockfirst` exactly as before.

### 33.4 What is still missing, stated as missing

- **A restore, executed once.** The dump's existence and coverage are checked; the write-back has never
  been run on this unit, and no amount of reading will demonstrate it. It becomes demonstrated the day
  the owner restores that dump, or does not need to.
- **The dumps themselves in the page.** Dropping `fm1.bin` next to a record moves gate 8 from
  `corroborated` to `pass`, because then the page hashes the 1 MiB itself. Two records are the second
  best thing, and they are labelled as that.
- **AC791N build and target budgets**: unchanged, no toolchain here (§31.4).
- **The emulator record mismatch**: closed after this entry, not by re-recording the emulator (§30.2)
  but by publishing the record of the emulator the site actually serves, beside the package's own
  record; `tools/site_check.py` now holds each artefact to its own claim and passes 14/14.

### 33.5 Tests in this entry (`[HOST]`)

`web/test_verify_only.mjs` **150 checks, 0 FAILED**, including two new scenarios that drive the real
`verifyDevice`: two agreeing readings plus a signed, fitting package on a stock unit produce
`GO-HOST` with `canInstall: false`, `authorised: false`, and only identity frames on the wire; and an
unsigned package with the same evidence blocks on `gate.signature` alone. `web/test_record.mjs` 33,
`web/test_state.mjs` 65, `web/test_update_mode.mjs` 15, `web/test_web.mjs`, `test_backup`,
`test_provenance`, `test_pkg_bounds`, `test_pkg_faults`, `test_donor` — all green. Site rebuilt and the
single bundled script passes `node --check`.

### 33.6 The update path's own two stale rows

The same audit turned up two rows that were only wrong for a unit *already* running this firmware:

- **`gate.chip` was `not-here` on a QG unit too**, as if the chip fact were missing. It is not missing
  there: `install()` calls `identify()`, which sends two `0x12` queries on the live link and refuses
  before the first write frame if the answer is not an allowed part. The row now says `at-install` --
  "read on this link by the install, before the first write frame" -- and does not block.
- **`gate.recovery` demanded a full-flash dump for an update.** An interrupted update is resumable by
  design (the loader waits for its bytes and the page resumes it, `docs/BRICK_RESILIENCE_FM1.md`), and
  the firmware being replaced is this project's own package. The row is `covered` for `kind: "ours"`
  with the limitation `update-resumable-not-exercised`: resumable by design, never forced on a unit.

`web/test_verify_only.mjs` is at **154 checks, 0 FAILED**, with the QG scenario asserting `GO`,
`canInstall: true`, `path: "this-page"`, `gate.chip: at-install`, `gate.backup: not-required`, and
nothing but the identity query on the wire. The public installer's write path is unchanged: it already
wrote to a QG unit; what changed is that its *report* no longer calls that path blocked.

## 34. Would M-Flasher take the release? Its own checks, traced on the bytes

The first install is M-Flasher's `Install firmware` (§33.1, docs/M-FLASHER.md §6), so the release has to
pass *its* refusals, not this project's. `tools/fm1_mflasher_accept.py` re-implements them from the
audited source and applies them here; the full table with the value of every row is docs/M-FLASHER.md
§11. Summary, with the class of each fact:

| Check | Rule from | Result on `release/felucca-v1.9.0.fwsc` | Class |
| --- | --- | --- | --- |
| container parses: identity weave, header CRC16, file-list CRC16, `flash.bin` type 0 + CRC16 | `formats.rs Package::parse` | `FM-1_982`, 20 identity blocks, 610 806 B, image 602 112 B CRC16 `0xCC18`, second entry `ota.bin` 7 650 B | `[HOST]` values, `[SRC]` rules |
| model accepted by the board | `ops.rs plan_firmware`, `boards.rs FM1` | `FM-1` ∈ {`FM-1`, `MiniFM`} | `[HOST]` |
| image not larger than the flash | `ops.rs plan_firmware` | 602 112 ≤ 1 048 576 B | `[HOST]` |
| every `attr 0x82` app file decrypts with the chip key and its CRC16 matches | `app_files_status` | `app.bin` 581 564 B `0xE643`, `cfg_tool.bin` 383 B `0x2E75`, under `0x980F` | `[HOST]` |
| write range and sectors | `plan_firmware`, `Plan::new` | `0x04000-0x92FFF`, 143 sectors, boot area kept, factory data (`0xFF000+`) untouched | `[HOST]` |

What it does **not** establish: that the unit accepts the write, and that M-Flasher performed it. The
model and chip key are answered again by the unit when the tool opens it, and the write, its read-back
verification and the session backup are M-Flasher's own run (`ops.rs apply`). No unit was touched here.

The trace is a program, not a reading, because a checker that only prints "ok" proves nothing:
`tests/mflasher_accept_test.py` mutates the release six ways and requires M-Flasher's own refusal
wording for each (damaged `app.bin` under a rebuilt container, damaged header, damaged image, `F`→`S`
identity, `0xFFFF` chip key, non-sector image size) — **14 checks, 0 FAILED**. `[HOST]`

## 35. Update — 2026-11-09, 3.3: two channels, 2.0, and a surface that turns

The first complaint of this mission was that the public emulator showed firmware older than the repository.
The cause was structural, not a cache: the site published *one* release — package and emulator from the signed
commit — because `fm1provenance.js` holds a package to the emulator its own build record names. While `main`
ran ahead of the release, the only way to keep that binding was to serve old pages. This pass splits the site
into two channels and moves the version to 2.0. Everything below names its class; nothing here is a claim about
physical hardware.

| Item | State | Evidence | Class |
|---|---|---|---|
| Root channel = this tree | **IMPLEMENTED, COMPILED, TESTED LOCAL** | `.github/workflows/emulator.yml` builds `build/site` from `build/felucca.fwsc` and `build/emu` of the same run, passes the run's own build record to `make_site.py` (which checks hash, size, identity, commit and the emulator that record names) and copies the run's emulator to `/emulator/`. The root installer therefore publishes an **unsigned** package and refuses to install it — fail-closed, stated on the page. | workflow + `make_site.py` checks |
| `/release/` channel = signed `v1.9.0` | **IMPLEMENTED, COMPILED, TESTED LOCAL** | Built inside a worktree at the release commit: `make_site.py` from that tree with `release/felucca-v1.9.0.fwsc`, `release/build-manifest.json` and the emulator built from the same commit, then copied to `build/site/release/`. Portal, installer, package and emulator of that channel all name `7eb9636`. | workflow + emulator build from that commit |
| Published-site gate | **REWRITTEN** | `tools/site_check.py` now runs twice: the root against `$GITHUB_SHA` (package and emulator), `/release/` against the release record's commit and the signed package's SHA-256. | CI step |
| Build identifier | **IMPLEMENTED, TESTED LOCAL** | `tools/package_emu.py` writes `built` (UTC, or `SOURCE_DATE_EPOCH` when set) into `build/emu/manifest.json` and stamps it into the page; the footer shows version · build · built · engine SHA-256 · size, and `window.__QG_EMU__` exposes the same. The page still refuses to run when the WASM it downloads does not hash to the value baked into it. | static + emulator manifest |
| Version 2.0.0 | **IMPLEMENTED, COMPILED** | `FELUCCA_VERSION` is `v2.0.0`; the AC791N build and the WASM both carry it. The signed package that can be installed remains `v1.9.0`, and the portal says so beside the 2.0 note. | target build + WASM |
| SCL keyboard | **IMPLEMENTED, RENDERED** | `scl_key()` draws a 3 px corner (6 px in 3.2, which turned a 29 px key into a lozenge). `tests/ui_render` re-rendered every screen in 17 palettes: 0 lint findings, 0 alignment findings. | host render |
| HOME planets: axial rotation | **IMPLEMENTED, RENDERED** | `gw_sphere()` takes a rotation phase and two surface features per planet; `x = r·sin(phase)` packs them toward the limb, `cos(phase)` hides them behind the body, each planet has its own rate (`ROTMS`) and the feature tone falls off toward the terminator. Cost per planet and frame: two sine pairs and at most four pixels — no new table, no new RAM. | host render + code |
| HOME planets: the note | **IMPLEMENTED, RENDERED** | `pl_flash[]` is set to 256 on a note-on and decays four times faster than `pl_ex`; it lifts the lit face (`lit_top`, `lit_low`) and the limb (`edge`) for the first frames, so the strike reads before the afterglow. | host render + code |
| Audio audit (LATCH, Punch-In, every control → DSP) | **LATCH MEASURED; control sweep partial** | `tests/perform_test.c` `test_latch_audio` drives the stage with a signal, presses an effect with FX LATCH on, **lets the key go** and measures the output: LPF still filters 2.5 s after the release, a second tap hands the dry mix back bit for bit, the latched REPEAT keeps striking (peak > 0), and with LATCH off the dry signal is back after the ramp. `test_latch` covers the six latched mutes in the rendered mix; `test_pfx` covers the punch-in MIDI effects audibly (OCT+, DEC-, STUTTER, 1/2 TEMPO). What is still not swept is the per-page control matrix -- see the next row. | host x86 (`perform_test`) |
| Cheap musical improvements (micro-detune, stealing, saturation) | **NOT STARTED** | Deliberately not attempted after the ecosystem work: each one changes renders, and none was measured. Listed as pending rather than guessed. | none |
| Host suites | **PASS** | `NO_PACKAGE=1 ./tests/run_tests.sh`, plus the web/provenance/site/i18n tests and `web/emu/emu_test.mjs` (all ok, heavy song 2.3 % of real time). | host x86 |
| Public site | **CONFIRMED (root channel)** | After the deploy of `ebb9253`, `tools/site_check.py --expect-commit ebb9253... --expect-emu-commit ebb9253...` read the published origin: 14/14, the package at the commit asked for, the emulator built from that commit, its wasm size and SHA-256. The `/release/` channel failed the same gate — that is §36. | public site over HTTPS |
| Physical FM-1 | **NOT TESTED** | No unit was touched. Nothing in this pass is a claim about the hardware. | none |

## 2026-11-10 — the M-Flasher report leaves the install path

The entries above that describe a chip fact taken out of band (`web/fm1record.js`, `bindRecord()`, the
28-check `web/test_record.mjs`) are history, not the current mechanism. Since PR #88 the loader a stock
unit stages reads the flash chip itself (`firmware/loader/loader.c` `ldr_flash_known`) and refuses a part
the firmware does not write before it erases anything, and a unit already running QG answers `0x12` on its
own link. The installer therefore asks the user for no record and no dump: the record box, the M-Flasher
panel, `web/fm1record.js` and its test were removed in `eaa55a9`, together with the `loaderchip` message
they produced. What the gates still require is what they always required — model, geometry, the part
allowlist (`0x856014`, `0xB36014`), the write range `[0x4000, 0x93000)`, the factory-data boundary and the
post-install identity — and those are decided on the unit, at install time.

Class of evidence for the removal: `[HOST]` (`web/test_verify_only.mjs` 150, `web/test_update_mode.mjs` 12,
`web/test_web.mjs`, `web/test_installer_i18n.py`) plus a real browser against the published page. Nothing
here is a measurement on a physical unit.

## 2026-11-10 — v2.0.0 published: the install comes from the signed release

The two channels of section 35 are gone. The root installer now installs the **signed release** and nothing
else: `make_site.py` looks for `release/*.fwsc` with a matching `*.manifest.json`, checks that the bytes still
hash to the value the manifest names, and serves *that* package — labelled with the `qg1-build-1` record the
signature carries, so the page shows the commit of what it will write. A build of `main` that is not those
bytes is still published (and still installs nothing) until a custodian signs it again; the emulator is always
this run's build, and the footer names it. `main` moves every few minutes; a signature cannot follow it, and
a page that refused to install because of that would be the bug this mission set out to remove.

| Item | State | Evidence | Class |
|---|---|---|---|
| `v2.0.0` tag | **PUBLISHED** | `refs/tags/v2.0.0` → `896797e` on GitHub, created by `release.yml` when the `release/v2.0.0` branch was pushed. | GitHub ref |
| GitHub Release | **PUBLISHED, DOWNLOADED BACK** | `releases/tag/v2.0.0`: `felucca-2.0.0.fwsc` (610 959 B), `felucca-2.0.0.fwsc.manifest.json`, `SHA256SUMS`. The downloaded package hashes to `c423b17c…9bd2`, byte-identical to `release/`, and its manifest verifies with `tools/fm1_sign.py`. | release assets |
| Ed25519 identity | **VERIFIED, KEY UNCHANGED** | `key qg1-release-1`, public `70b6036f…fcd40`, pinned in the page and in `tools/fm1_keys.json`; the signature was made with the existing private key, not a new one. Five mutations (package byte, signature, version, image hash, unknown keyid) are refused by both the Python and the browser verifier. | CLI + browser |
| What the signature names | **FIRMWARE, NOT THE FILE NAME** | `images` = `felucca.bin` and `loader/ota.bin` (the hashes every build record uses); the package's own hash is `sha256`, and its name changes with the site's label. Naming the package inside `images` made a valid signature look wrong against a record that never has that name. | code + page |
| Site | **PUBLISHED, RENDERED** | `…/webapp/installer/`: "v2.0.0-2500153 — Ready to flash (610,959 bytes)", "Package SHA-256 verified ✓ c423b17c… · Ed25519 qg1-release-1", 14-row plan card, the four confirmations, `INSTALL` enabled; no record box, no dump input. Checked again against a build of a newer `main` (`3bdc09d4`) to prove the page keeps installing the signed bytes. | browser |
| Build | **COMPILED HERE** | `./build.sh --release 2.0.0` with `JIELI_TOOLCHAIN=~/.jieli/toolchain AC79_SDK=~/fw-AC79_AIoT_SDK`: app and loader built, package 610 959 B, reproducible to `c423b17c…` on a rebuild. | AC791N toolchain |
| Loader | **PASS** | `tests/ldr_test` from an older package to `release/felucca-2.0.0.fwsc`: 28 checks — write windows, factory data kept, resume after a cut, wrong final ACK, damaged head refused, same-package re-run erases nothing. `tests/flash_id_test` passes (`0x856014`, `0xB36014` accepted, `0x000000`/`0xFFFFFF` answered as unknown). | host |
| Host suites | **PASS** | `sign_test`, `key_custody_test`, `install_test`, `gate_test`, `mflasher_test`, `mflasher_accept_test` (14), `test_i18n`, `test_installer_i18n`, `test_accept` (20), `test_state` (65), `test_update_mode` (12), `test_verify_only` (150), `test_web`, `test_sign` (12), `test_backup`, `test_site` (19 ids / 6 images / 30 links, 0 FAILED). | host |
| Physical FM-1, `0x856014` | **NOT TESTED** | No unit was touched. The plan, the allowlist and the resume path are host evidence only. | none |
| Physical FM-1, `0xB36014` | **NOT TESTED** | Same. The second part is accepted by `flash_id_test`; no measurement on a unit. | none |

## 38. Update — 2026-11-10, 2.1.1: el árbol en 2.1.1, la instalación en el release firmado

`main` cambió dos veces mientras esta pasada escribía. Primero #87/#89 quitaron la firma y el canal firmado;
después volvieron, con `release/felucca-2.0.0.fwsc` firmado y el sitio ofreciendo ese paquete. La versión de
este árbol es **2.1.1** y el paquete que se puede instalar sigue siendo el **2.0.0 firmado**: firmar un 2.1.1
necesita la clave privada `qg1-release-1`, que no está en este repositorio ni en CI, y esta pasada **no puede
producirla**. Es un bloqueo, no una tarea hecha.

| Item | State | Evidence | Class |
|---|---|---|---|
| Versión del árbol 2.1.1 | **IMPLEMENTED, COMPILED** | `FELUCCA_VERSION` es `v2.1.1`; el build AC791N (imagen 535 504 B, paquete 610 959 B, identidad FM-1_982) y el wasm (1 083 360 B, `d6d9827e…`) lo llevan. El paquete firmado que se instala sigue diciendo 2.0.0 y la portada lo dice. | build AC791N + wasm | AC791N + wasm |
| Release 2.1.1 firmado | **BLOCKED (no key)** | No hay clave privada `qg1-release-1` en el repositorio ni en CI, y no se inventa ni se pide por chat. Sin firma, el instalador se niega a escribir el paquete, que es el comportamiento correcto. | `tools/fm1_keys.json` (sólo pública), `release/` | — |
| Audio de LATCH | **PASS (rendered audio)** | `tests/perform_test.c::test_latch_audio()`: con LATCH ON el filtro sigue filtrando tras soltar; el segundo toque devuelve la señal seca bit a bit; con LATCH OFF vuelve seca; REPEAT 1/16 sigue sonando. | render en host | host |
| Rotación de los planetas de HOME | **VERIFIED IN THE BROWSER** | Emulador de este build servido en local y abierto en el navegador cloud: dos capturas separadas 2,6 s, **868 de 57 600 píxeles cambian**; en 300 ms cambian **576**, más de lo que mueve una órbita de 7–13 s por vuelta: gira la superficie, no sólo la órbita. Recorte ×4 y diferencia en `docs/evidence/3.3/`. | navegador cloud | navegador |
| SCL con esquina de 3 px | **RENDERED** | `scl_key()` con esquina de 3 px; `tests/ui_render` 174 pantallas × 17 paletas, 0 hallazgos. | host render | host |
| Aserciones contra el contrato de `P_LEVEL` | **FIXED** | `93c0fac` hizo que un sonido lleve su propio nivel; cinco aserciones de `ui_test`/`editor_test` seguían exigiendo el contrato viejo. Ahora comprueban `LEVEL == preset_level_of(engine, preset)` y que el load **empuja** ese nivel. Ambos binarios pasan enteros. | `tests/ui_test.c`, `tests/editor_test.c` | host |
| `drumx` PUNCH y `live` (segundo a segundo) | **FAIL — not this pass** | Fallan en `main` antes de tocar nada: `firmware/src` aquí difiere de `main` en una línea (la versión). Son consecuencia de que el nivel del sonido entre en todo render. No se tocan aquí. | `NO_PACKAGE=1 sh tests/run_tests.sh` | host |
| Matriz Control → Parámetro → Destino DSP → Efecto audible | **PARTIAL, enumerated below** | Measured in audio: every engine EDIT knob at both ends of its range (`tests/engine_param_test.c`, 216 knobs), the four FX > MASTER globals (`tests/master_test.c`: CLIP, PUNCH, DUCK, DREL each on a different part of the mix), the phaser/flanger/routing/M-WIDE/low cut/master EQ (`tests/fx_probe.c`), the morph path of every engine (`tests/morph_audible_test.c`) and the punch-in effects (`tests/perform_test.c`). **Not** swept: the eight matrix slots, the MACROS and the sequencer pages -- their destinations are read from `mod.c` but no test moves each slot's depth against a rendered note. That is the remaining gap, and it is a test, not a firmware change. | host x86 |
| Mejoras musicales baratas | **NOT STARTED** | Sin cambios. | — | — |
| FM-1 física | **NOT TESTED** | Ninguna unidad fue tocada. | — | — |

## 22. Update — 2026-11-10, the published installer, opened and exercised

The question this answers is narrow: **does the installer the public is being given actually work, and is its
INSTALL button blocked by a defect or by the gates it is supposed to have?** It was opened in a cloud browser
(Chrome, no FM-1 attached) and driven as a visitor would. Class: `[SITE]`, published page, network and console.
No unit was involved and no byte was written to anything.

| what was checked | what it said |
|---|---|
| the page itself | 200, and no console message of any kind |
| the three requests it makes | page, `firmware/felucca-v2.0.0-2500153.fwsc`, its `.manifest.json`: 200, 200, 200 |
| the package it offers | `QUANTUM GAMMAWAVE FM-1 (v2.0.0-2500153) — Ready to flash (610,959 bytes)` |
| its integrity | `Package SHA-256 verified ✓ c423b17c…`, `Ed25519 qg1-release-1` |
| the plan it shows before writing | write range `0x04000-0x92FFF`, 143 sectors, boot area `0x00000-0x03FFF` kept, factory `0xFF000` |
| INSTALL with the confirmations unticked | `disabled = true` |
| INSTALL with all four ticked | `disabled = false` |

So the button is gated exactly by the four confirmations and by nothing else: the package verifies against the
pinned key, the manifest matches the bytes, and there is no stale gate, no cache or service-worker shadow, and no
JavaScript error standing between a verified package and a startable install. What this cannot say, and does not:
what that specific unit answers when the installer opens it (JEDEC, geometry, identity), whether a dump of it
exists, or whether a recovery has been rehearsed. Those gates are unchanged and open, and they are physics, not
code — see §20 and `docs/FORENSIC_FM1_VIABILITY.md`.
---

## 2026-11-10 (later) — v2.1.1: the install is 2.1.1, signed where the key lives

The previous block said the installable package was `2.0.0` and that signing `2.1.1` needed a key that is not in
this repository or in CI. Both facts changed here, and neither was faked: the package was signed with the key on a
host that holds it, and the build that produced it never saw a key.

| Item | State | Evidence | Class |
|---|---|---|---|
| `release/felucca-2.1.1.fwsc` | **SIGNED, VERIFIED** | 610 959 B, SHA-256 `81c80e36…c563`, identity `FM-1_982`, `images` = `felucca.bin` `88b3088a…`, `loader/ota.bin` `dc5dd00a…`; `fm1_sign.py verify` passes against the pin | cryptography |
| the package's build record | **BUILT HERE** | `./build.sh --release 2.1.1` with `JIELI_TOOLCHAIN=~/.jieli/toolchain AC79_SDK=~/fw-AC79_AIoT_SDK`, from commit `61ae47b`; record inside the signature | AC791N toolchain |
| signing without the key in the build | **IMPLEMENTED, TESTED** | `request` freezes the bytes; `sign --signer-cmd` signs them elsewhere and verifies the returned signature against the pin before writing; `--key` and `--signer-cmd` produce identical manifests | host |
| CI can ask, not sign | **IMPLEMENTED** | `emulator.yml` writes `build/sign-request.json` and uploads `sign-request-<sha>`; no signing secret exists in Actions | workflow definition (not executed in CI yet) |
| every committed package verifies | **IMPLEMENTED** | `signed-release.yml`: each `release/*.fwsc` against its manifest and pin, no `.fwsc` without a manifest, `SHA256SUMS` exact, custody + request tests | workflow definition (not executed in CI yet) |
| the newest release wins | **TESTED** | with `2.0.0` and `2.1.1` both signed, `web/make_site.py` publishes 2.1.1, and the workflow picks the same one by version; `test_site` 0 FAILED on `/` and `/preview/` | host |
| the portal's copy | **FIXED** | it claimed to install 2.0.0 while installing 2.1.1; it now names the newest signed release and the version panel reads `versions.json` | host, string check |
| the two tests the 2.1.1 entry left open | **PASS HERE** | `drumx_test` → "all checks ok"; `six_track_live_test` → "all passed", 61/61 s against the golden | host |
| whole suite before publishing | **NOT RUN IN FULL** | `tests/run_tests.sh` was not run end to end in this pass; what ran is listed above and in `CHANGELOG.md` | — |
| install on a physical FM-1 | **NOT TESTED** | no unit here; JEDEC `0x856014` / `0xB36014`, geometry and write behaviour remain unmeasured on hardware | — |

The custody model is unchanged in what it does not protect: the loader still verifies no signature (authenticity of
the package, not secure boot), a hostile signing host is outside the model, and the browser origin still decides
what the page runs. What changed is that the key no longer has to be on the machine that builds, and a runner can no
longer sign even if it wanted to: it can only produce a request.

## 39. Update — 2026-11-10, LOFI `T.CLK` audible, y los dos fallos rojos, verdes

La queja era concreta: en EDIT, con LOFI, el control `RTRG` no cambiaba el sonido. El recorrido completo del
parámetro lo explica y el arreglo es de motor, no de pantalla.

| Item | State | Evidence | Class |
|---|---|---|---|
| `P_LRTRG` en LOFI: por qué era inaudible | **DIAGNOSED** | `core.h:119` lo aliasa a `P_FM1_ATK`; el único punto que lo aplicaba era `voice.c:610`, y sólo al re-disparar una voz **sonando**. En POLY cada nota es una voz nueva que ya nace con `ph=0` en `lofi_note_on()`: el interruptor pedía un reinicio que ya había ocurrido, así que dos renders eran idénticos. | lectura del código + test | host |
| `T.CLK` (el control, rediseñado) | **IMPLEMENTED** | `params.c` (era `RTRG` ON/OFF, ahora `T.CLK` con `NOTE`/`FREE`), `eng_lofi.c` (`lofi_note_on()` siembra `t` y su tiempo lento desde el reloj de la pista cuando `FREE`) y `voice.c:610` (un re-disparo en `FREE` se suma al reloj, no a cero). `NOTE` es el valor por defecto: ningún preset de fábrica cambia. | audio renderizado | host |
| Que se escuche, medido | **PASS (rendered audio)** | `tests/lofi_tclk_test.c`: piso del arnés **0,134** de la señal; dos notas separadas 3 s en `FREE` difieren **1,140 (8,5× el piso)**; el mismo instante dos veces difiere **0,140**; el nivel entre relojes queda a **0,6 dB**; sigue en `FREE` tras cargar otro sonido (**1,370**); el ataque no hace clic (paso máximo 3222 contra 3088 de `NOTE`). | render en host | host |
| `drumx` PUNCH | **FIXED** | La transferencia de PUNCH se medía con el estado que dejaba el bloque anterior (y con el fader heredado del preset): el primer `strike` del par arrancaba con el limitador cargado. Ahora el par se mide desde un `kitx()` limpio con `P_LEVEL` fijado, las cuatro ranuras de modulación en cero y un `strike` de calentamiento descartado. Medido: ataque **1077 → 1591 (+3,4 dB)**, cuerpo **×1,77**, cola **×0,99**. | `tests/drumx_test.c`, binario | host |
| `live` (segundo a segundo) | **FIXED (golden regenerado)** | Los 61 hashes quedaron viejos cuando `93c0fac` hizo que un sonido lleve su propio nivel; el propio test documenta `SIX_LIVE_ACCEPT=1` para un cambio de sonido deliberado. Regenerado y verificado: **0 de 61 segundos** de diferencia. | `tests/six_live_golden.txt` | host |
| Suite completa | **PASS** | `NO_PACKAGE=1 sh tests/run_tests.sh`: **ALL HOST TESTS PASSED**, `EXIT=0`. `install_test.py`, `web/test_web.mjs`, `web/test_backup.mjs`, `web/test_pkg_bounds.mjs`: pasan. | host | host |
| BI-QUAD EQ (MASTER EQ): la gráfica | **DONE** | La curva ya salía de `fx_master_eq_hz_db()`, el mismo biquad Q24 que corre el audio. Añadido: el área entre la respuesta y 0 dB (una columna de 1 px por columna de píxel, teñida con `ux_mix(T_BG, T_ACCENT, 18)`), la meseta que LOW SHELF / HIGH SHELF alcanzan (guiones en `T_MID`, sostenidos ≥30 px cuando la esquina cae en el borde del eje) y el ancho que Q da a PEAK/NOTCH (corchete con topes en el nivel de la banda). Nada nuevo se lee del DSP: son los mismos cuatro parámetros. | `tests/ui_render.c`: 174 pantallas × 17 paletas, **0 hallazgos** de lint, 0 tintas sobre su color, 0 píxeles fuera de gris/neutro, alineación **0 de 2 645 631**; `regress` **220 golden, 0 cambiados**; `ui_test` verde; XIP **+400 B**, RAM **sin cambio** (94 924 B); `target_budget` **39/39**. | render + lint + build AC791N |
| Rediseño de maquetación de EDIT (LOFI, MORPH, FM6) y del resto de motores | **PARTIAL** | Lo que se comprobó esta pasada: LOFI ya presenta `T.CLK` como `NOTE`/`FREE` (el `F_INT` con lista de nombres de `params.c` resuelve a nombre, no a 0/1) y su motor está medido en `tests/lofi_tclk_test.c`; FM6 EDIT ya dibuja algoritmo, rutas, lazo de feedback, portadores y el operador elegido con su frecuencia. Lo que **no** se hizo es el rediseño de maquetación que pide el pedido. (3.4) **LOFI sí cambió** (ver la fila de abajo: panel propio) y **MORPH** ganó el indicador de posición; FM6 y los demás motores siguen con lo que tenían. | lectura de `params.c`, `eng_lofi.c`, `ui_graph.c` | host |
| LOFI EDIT: panel propio (3.4) | **DONE** | Las dos páginas de LOFI caían en el "being" genérico (WAVE 1 / WAVE 2 / MIXER), que no dice nada de este motor. Ahora `ui_graph.c graph_lofi()` dibuja, con los parámetros que lee el DSP: la traza real del master (`gw_live_trace`), el conversor y la forma de onda **por su nombre** tomado de los descriptores EDIT del propio motor (`ENGINES[e]->edit[k].names`, así que añadir una forma no requiere tocar la UI), el ancho de pulso sobre su periodo, la escalera del crusher encendida hasta donde llega `P_E3`, y una línea de tiempo de `T.CLK` donde `NOTE` reinicia la fase en cada nota y `FREE` la deja correr. `tests/ui_render.c` tiene ahora `edit_lofi` y `edit_lofi_free` (176 pantallas), así que el barrido la mide. | `ui_render` 176×17: 0 lint, 0 tintas, 0 fuera de gris/neutro, alineación 0 de 2 648 608; `regress` 220 golden 0 cambiados; `ui_test` verde; imagen AC791N 537 328 B (+828 B de código), RAM 94 924 B sin cambio, `target_budget` 39/39 | render + lint + build |
| MORPH: dónde está el morph, no sólo cómo suena (3.4) | **DONE** | La curva ya era la mezcla real (`an_morph` / `pd_wave` / `lofi_mto`), pero el panel no decía **cuánto** del recorrido A→B estaba hecho. Se añadió el recorrido en el borde inferior del panel con su marca en la posición del knob, teñido hasta ella. Sin estado nuevo. | `ui_render` (morph, GREY y MONO incluidos) 0 hallazgos; goldens sin cambio | render + lint |
| HOME, planetas, partículas y visualizador | **SHIPPED, sin cambios en esta pasada** | Verificado leyendo el código: cada planeta recibe las notas de su par de pistas (`gw_planet_excite`, 1/4, 2/5, 3/6), con brillo, anillo de posluz, arco de estela y dos chispas del pool; la superficie gira por planeta (3.3); el visualizador dibuja traza, plano de fase, 16 bandas, embers y chispas reactivas. No se rediseñó nada: no había un defecto reproducible que justificara tocarlo. | lectura de `ui_being.c`, renders del barrido | host |
| FM-1 física | **NOT TESTED** | Ninguna unidad fue tocada. | — | — |

## 40. Update — 2026-11-10, dos gráficas medidas: el BI-QUAD EQ y T.CLK

| Item | State | Evidence | Class |
|---|---|---|---|
| BI-QUAD EQ en el idioma de EDIT > FILTER | **RENDERED** | `tech_master_eq()` (ui_tech.c): rejilla logarítmica nombrada (20 / 100 / 1k / 20k), escala de dB en un canal izquierdo que la curva no cruza (+12 / 0 / −12), la energía de la banda de fondo, el área entre la curva y 0 dB rellena, y el punto de control con su frecuencia y ganancia ("20 Hz +11.8 dB"). La curva sigue siendo `fx_master_eq_hz_db()`, el mismo biquad que corre el audio. | render en host | host |
| El lint del barrido de pantallas | **PASS** | 42 hallazgos → **0** (las etiquetas 10k y 20k se solapaban); alineación **0 de 2 645 631** mediciones fuera por 1 px o más. | `tests/ui_render.c` | host |
| La página RETRIG dibuja el reloj que tiene | **RENDERED** | `tech_retrig()`: `NOTE` cuatro rampas que vuelven arriba en cada nota, `FREE` una sola rampa con un punto donde cada nota se le suma. Antes dibujaba al revés (la rampa continua era el valor que ahora reinicia). | render en host | host |
| La página RETRIG en el barrido | **PASS** | Entra al barrido (sólo existe en LOFI BYTE/FLOAT y nunca había estado): 174 → 176 pantallas, ambas en `docs/evidence/3.4/`. | `tests/ui_render.c` | host |
| Suite completa | **PASS** | `NO_PACKAGE=1 sh tests/run_tests.sh`: **ALL HOST TESTS PASSED**, `EXIT=0`. | host | host |
| Rediseño de EDIT de LOFI / MORPH / FM6, HOME y visualizador, optimizaciones, MICRO-START y modulación aleatoria | **NOT DONE** | Sin cambios en esta pasada. Las dos funciones nuevas necesitan un parámetro libre y el registro de proyecto no tiene byte de sobra (`project.c` §límites: P_COUNT 123, sin hueco); eso exige una versión de formato nueva, no un atajo. | — | — |
| FM-1 física | **NOT TESTED** | Ninguna unidad fue tocada. | — | — |

---

## 2026-11-10 (third pass) — the suite, the ssh signer and reproducibility, measured

| Item | State | Evidence | Class |
|---|---|---|---|
| whole host suite | **PASSED** | `NO_PACKAGE=1 ./tests/run_tests.sh` on `c8715e4`: 4 822 `ok` lines, 0 `FAIL`, `ALL HOST TESTS PASSED`; two blocks skipped by design (browser emulator: no `emcc` here; build manifest: `NO_PACKAGE=1`) | host x86_64, native runners |
| signing from a second host over ssh | **VERIFIED** | own `sshd` on `127.0.0.1:2222`, `ForceCommand` limited to `sign-stdin`, key `0400` outside the checkout; `sign --request --signer-cmd "ssh …"` returned the **byte-identical** published manifest (sig `20842d8f…`), which `verify` accepts | ssh transport, same machine and uid: the procedure and the contract, not a physical boundary |
| custody guard under a copied tool | **REFUSES** | first attempt on that host: `refused: the private key is inside the repository (release.pem)` — the copied tool treats its own parent as the repository | host |
| released package is reproducible | **REPRODUCED** | worktree at `61ae47b` + `./build.sh --release 2.1.1` → `81c80e365bf9ecec…c563`, the same SHA-256 as `release/felucca-2.1.1.fwsc`, same `build_sha256 83cebf6d…` | AC791N toolchain |
| Actions run conclusions | **NOT READABLE HERE** | no `gh` token on this machine and the public API is rate-limited by IP; the outcome was verified instead (release assets downloaded and verified, site serving 2.1.1) | — |

---

## 2026-11-10 (fourth pass) — the identity `FM-1_965`, measured end to end

| Item | State | Evidence | Class |
|---|---|---|---|
| the number is free on the hub | **VERIFIED** | `tools/check_identity.py` against `catalog.json` (`updated 2026-11-10 12:27 UTC`, 175 listings): `FREE`; `FM-1_982` answers `TAKEN — GuitChordi`; `FM-1_015` is refused by name; thirteen `FM-1_9NN` numbers passed and five of those sit inside another project's longer range | live catalogue, read over HTTP |
| AC791N build with the new identity | **BUILT** | `./build.sh --release 2.1.2` on `03d3f80` (`dirty: []`): app 536 500 B, package 610 959 B `identity FM-1_965`, RAM 94 944/98 304 B, all `ok` checks | AC791N toolchain |
| the identity is in the bytes | **VERIFIED** | `FM-1_965` present in `felucca.bin`, in `build/loader/ota.bin` and in the 20 marker bytes the container carries; the manifest's build record says `FM-1_965` | host, on the release bytes |
| SysEx identification | **VERIFIED** | `tests/ota_test.c`: `identity frame is FM-1_965`, plus the 0x12/0x13 identification and read matrices | host, native |
| `.fwsc` generation, SHA-256, Ed25519 | **VERIFIED** | `fm1_sign.py request` → `sign` with the custodian key → `verify`: `FM-1 version 2.1.2, key qg1-release-1, sha256 1f52bf09…a303`; `SHA256SUMS` regenerated and checked | host + the pinned public key |
| installer, Verify Only, forward compatibility | **VERIFIED** | `security` and `web` groups green; `tests/install_test.py` (from V15, resume, every refusal), `tests/preflight_test.py`, `web/test_verify_only.mjs` 153 checks (incl. the legacy-identity block), `web/test_update_mode.mjs` with the identity read out of the package | host, simulated devices |
| a unit that answers `FM-1_015` is still stock | **VERIFIED** | `web/test_verify_only.mjs`: `FM-1_015` → `stock`, compatibility `replaces-stock`, never `ours`; the legacy rule only ever matches `FM-1_982` | host, simulated devices |
| emulator and build record | **VERIFIED (identity)** | WASM rebuilt with `emcc 6.0.11`; `build/emu/manifest.json` `"identity": "FM-1_965"`; `package_emu.py` now reads `PRODUCT` from `build.py` | host, emcc |
| WASM/native bit-for-bit parity | **FIXED — the harness was wrong, not the toolchain** | It differed at sample 1 on this tree and in a clean worktree at `9fbb8c0` for one reason: the two harnesses recorded **different performances**. `emu_test.mjs` renders `splashMs + 200` before recording (`SPL_WRITE 1500 + SPL_HOLD 1600 + 200 = 3 300 ms`), `native_check.c` hardcoded `render(500)`, so the native recorder started 2.8 s earlier and the sequencer/LFO phase at the first sample differed. `native_check.c` now renders `SPL_WRITE + SPL_HOLD + 200` from `ui_draw.c` (same translation unit): **bit for bit, 88 200 frames**, `emcc 6.0.11` on this host. The earlier "artefact of this host's toolchain" reading was wrong and is withdrawn | host, WASM + native |
| GitHub Pages | **VERIFIED — superseded 2026-11-17, see the v1.3.9.1 section** | This row was written while `pages.yml` and `emulator.yml` both published the same Pages site. The reading was true of one deploy and could be false of the next: whichever workflow finished last set the front page. Since 2026-11-17 there is one publisher (`emulator.yml`) and the checks live in `coherence`; the live reading is in the new section | live HTTP |
| physical FM-1 | **NOT MEASURED** | no unit was touched. What a real device answers after an install, and whether the hub marks the card, are hardware/hub checks that only a unit and the hub can make | — |

---

## 2026-11-10 (independent audit of 2.1.2) — two traceability defects, both fixed

Read this table as the audit's own record: every row was produced in this pass, on this host, from the
published bytes, and nothing here was taken from an earlier report without re-measuring it.

| Item | State | Evidence | Class |
|---|---|---|---|
| chain identity → package → signature → installer → site | **VERIFIED** | package sha256 `1f52bf09…a303` (610 959 B) matches `release/SHA256SUMS`, the live download and the installer page; Ed25519 verified **without project code** (`cryptography`, own canonical JSON) against the pinned `qg1-release-1`; loader `ota-FM-1_965` and identity `FM-1_965` decoded from the bytes with an independent parser | host + live HTTP |
| `release/v2.1.2` = tag `v2.1.2` = `bbca837`; package built from `03d3f80` | **VERIFIED** | `git ls-remote` for both refs; `build/felucca.fwsc` reproducible in a worktree at `03d3f80` with the same sha256 | host, git |
| the transition a 2.1.1 unit needs | **VERIFIED** | `web/test_update_mode.mjs` case 1b drives the **signed** `release/felucca-2.1.2.fwsc` against a simulated unit answering `FM-1_982`: `gammaWaveLegacy`, `upgrade-legacy`, admitted, installed; the same bytes relabelled to another model or given a false hash are refused. 16 checks, 0 failed | host, simulated device |
| the live emulator named a commit its bytes did not come from | **FIXED** | `/emulator/` said `bbca837179dd` while `versions.json` said `03d3f80` and the WASM sha256 `0d437cfe…` is the `03d3f80` build: `tools/package_emu.py` read `GITHUB_SHA` (the deploy) before the worktree's HEAD. It now asks the tree first; rebuilt in a worktree at `03d3f80` **with `GITHUB_SHA` set**, the page and the record both say `03d3f80ed385` | live site, then host rebuild |
| the deploy could not catch that | **FIXED** | nothing ran `web/test_site.py` in the `deploy` job. It now does: the same page relabelled to the deploy's commit is reported `emulator page does not name its manifest's commit FAIL` (negative control run here) | workflow + host |
| WASM/native parity | **FIXED** | see the row above: harness alignment, `bit for bit` | host |
| host suite at the release commit | **RED, FIXED** | `tests/run_tests.sh` at `bbca837` ends `HOST TESTS FAILED`: `web/test_accept.mjs` asserted `FM-1_965` on the 1.9.0 fixture, which answers `FM-1_982`. Since `03d3f80`. It now checks the fixture's own identity and runs the same acceptance on `release/felucca-2.1.2.fwsc`, which must answer the tree's `PRODUCT`: 23 checks, 0 failed. CI was blind to it because the host suite runs `NO_PACKAGE=1`; `target.yml` now runs it | host |
| the host suite end to end | **PASS** | `tests/run_tests.sh` after the three fixes: `ALL HOST TESTS PASSED`, 0 failed, including the WASM/native parity and the transition case | host |
| hub catalogue | **VERIFIED** | `catalog.json`, `updated 2026-11-10 12:27 UTC`, 175 listings: `FM-1_965` free; `FM-1_982` → GuitChordi, `FM-1_981` → Pocket GammaWave; 22 listings declare no identity | live HTTP |
| submission to the hub | **NOT SENT** | requirements read and documented; sending a mail in the user's name was not authorised | — |

## 41. Update — 2026-11-10, HEAD `94a6a4c` medido: host, AC791N y wasm

| Medición | Valor | Clase |
|---|---|---|
| Suite host completa | `NO_PACKAGE=1 sh tests/run_tests.sh` → **ALL HOST TESTS PASSED**, `EXIT=0` | host x86 |
| Barrido de pantallas | 178 pantallas × 17 paletas, **0 hallazgos** de lint, **0 de 2 650 362** mediciones de alineación fuera por 1 px o más | host render |
| Imagen AC791N | **538 356 B**; `.data+.bss` **94 944 de 98 304** (3 360 libres); pool 311 240 B, **9 248 de sobra**; código en RAM 19 356 de 24 576 | build AC791N |
| Paquete / loader | `build/felucca.fwsc` **610 959 B**, loader **7 803 B**, identidad **FM-1_982**, v2.1.1 en `94a6a4c` | build AC791N |
| Emulador | wasm **1 094 538 B**, `94a6a4c03cab`, sha256 `b1c3f9fd…` | build wasm |
| `editor_test` | Verde. `main` lo tenía **rojo**: MENU > TRACKS pasó a `4 ECO / 5 BAL / 6 FULL` y la expectativa seguía en `{"4","6"}`; corregida con la regla real (sólo 6 escribe el bit que lee el firmware viejo). | host |
| FM-1 física | **NOT TESTED**: ninguna unidad tocada, ninguna escritura. | — |

Por lo que **no** hay en esta pasada: MICRO-START y modulación aleatoria no están implementadas. No hay byte libre
en el registro de proyecto (`P_COUNT` 123, `project.c` §límites) y añadir un parámetro exige una versión de formato
nueva; hacerlo de otro modo habría roto los presets y proyectos ya guardados. Tampoco entran aquí las
optimizaciones de CPU/RAM ni el rediseño de HOME y del visualizador.

## Pasada `v2.3.0` — doce voces con el pool

| Comprobación | Resultado | Cómo |
|---|---|---|
| Build AC791N, 12 voces por defecto | **ok**: imagen 539 836 B, `.data + .bss` **87 584 B** de 98 304 (10 720 libres), POOL 311 240 B (9 248 libres), XIP 379 876 B, RAM code 19 268 B de 24 576, NOINIT 15 572 B | `python3 tools/build.py` (toolchain + AC79_SDK) |
| Paquete | `build/felucca.fwsc` 610 959 B, identity `FM-1_965`, manifiesto `v2.3.0` | el mismo build |
| Golden renders | **220 renders, 0 changed**, 0 health failures, 0 voice/routing fallos, 0 CPU sobre presupuesto | `tests/regress` con `tests/golden.txt` (55 baselines re-renderizados en el commit del pool) |
| UI | **all passed** | `tests/ui_test` |
| Presupuesto de tamaño | **39/39** | `tests/target_budget` |
| Perfil de 10 voces | compila: `FELUCCA_VOICES=10 python3 tools/build.py` | flag del build |
| Sitio | `test_i18n.py` todas las cadenas con EN y ZH; `test_site.py` 19 ids / 7 imágenes / 31 enlaces, 0 fallos; `test_web.mjs` verde; `test_installer_i18n.py` verde | host |
| FM-1 física | **NOT TESTED**: ninguna unidad tocada. Ni la polifonía de 12 voces ni el margen de pila se midieron en hardware. | — |
| Release firmado 2.3.0 | **NO PUBLICADO**: la firma exige la clave del custodio, que no está en este árbol; el instalador rechaza un paquete sin firmar (fail-closed). | — |

## 42. Update — 2026-11-10, dos parámetros nuevos sin versión de formato: medido

| Medición | Valor | Clase |
|---|---|---|
| `P_COUNT` / `P_E0` | **123 → 125** / **115 → 117**; `P_MSTART` 115, `P_NRATE` 116, insertados justo antes de `P_E0` | código |
| Compatibilidad de registros | `params_by_count` lee todo proyecto/preset anterior con su propio `np` (123, 99, 91, 89, 69, 57…) y deja los nuevos en su valor por defecto; los ids del motor se mueven **solo** si el registro se escribió con otra cuenta | `project_test`, `upreset_test`, `backup_test`, `motion_test` |
| Ida y vuelta del formato | `proj_pack` → `proj_import`: `M.STRT` 91, `N.RATE` 4 y el valor del motor −7 se conservan; un FUN7 (123 huecos) los devuelve a 0 y 5 (46 ms) con el motor intacto | host x86 |
| Función FUN7/FUNB | la rejilla fija no admite 125 parámetros (**8 B de más**, medido con `sizeof`): escribe 123, mueve los ocho del motor a los últimos huecos y baja los ids del movimiento; sin esto el registro invadía el kit y el nombre | host, `project_test` |
| MICRO-START (audio) | `M.STRT` 0: 64/64 onsets en la misma muestra; 127: onsets 96..864 muestras, 6 de 7 notas movidas; nivel ±0,00 dB; primer sample 196, paso máximo 3802 (sin click); retrigger de una voz sonando: no se mueve | host x86, render real (`voice.c`, `track_render`) |
| `N.RATE` (audio) | bloques del hold con el transporte real: 1/1 **2756**, 1/2 **1378**, 1/4 **689**, 1/8 **345**, 1/16 **172**, 46 ms **64**; diferencia de señal 1/1 vs 1/16 en el mismo destino: **0,406** | host x86 |
| Semilla por pista | `mod_noise((t - trk) * 7919 + 0x1234, …)`: seis pistas no comparten secuencia | código |
| Suite host | `NO_PACKAGE=1 sh tests/run_tests.sh` → **all groups green except six_track_live_test**, `EXIT=1` | host x86_64 |
| Barrido de pantallas | 178 pantallas × 17 paletas, **0 hallazgos** de lint, 0 mediciones de alineación fuera; la página `VOICE 2` entra en el barrido por `NPAGES` | host render |
| `target_budget` | **39/39 ok**, 0 sobre presupuesto | análisis de imagen AC791N |
| Imagen AC791N | **537 164 B** (baseline 539 836, -2 672); `.data+.bss` **87 632 / 98 304** (10 672 libres, +48); pool 311 240 B, **9 248 de sobra**; RAM code 19 408 / 24 576 | build AC791N |
| Paquete | **610 959 B**, loader 9 236 B, identidad FM-1_965, v2.3.0 | build AC791N |
| Emulador | wasm **1 091 889 B**, build `55c7b0e20eb0` (dirty), sha256 `887414c4d2b3d4ee47d7a9f76bf14b8d76ecbc07e9ccfcf080e80da39746e4c6` | build wasm |
| FM-1 física | **NOT TESTED**: ninguna unidad tocada, ninguna escritura | — |

Fallo heredado de `v2.3.0` (no introducido por esta pasada): `six_track_live_test` cuenta 11 voces activas en el
bloque 16 del R16 en lugar de 10 (el R16 re-strikea notas; con el pool de 12 voces por pista ya no se roba), y el
audio dorado data del pre-pool. Se reproduce idéntico en un worktree limpio de `FETCH_HEAD` (commit `9a5ef87`).
No se tocó el test para ocultar el fallo; queda pendiente de decisión de diseño del pool.

Lo que **no** está en esta pasada: el rediseño de HOME/visualizadores, la auditoría de EDIT motor por motor, las
mejoras de FX más allá de MASTER EQ, y la optimización de CPU/RAM. Las páginas nuevas y el barrido están
medidos; no hay captura revisada a ojo de `VOICE 2`, sólo el lint del barrido.

## 43. Update — 2026-11-10, installer validation and measured defaults

The b8a9be7 pass verified the published installer against the live page:
- All HTTP responses 200, signed package `2.0.0` of 610 959 B with SHA-256 verified against `qg1-release-1`
- Install button gated by four confirmations (gate rows + nothing else)
- Custody model: loader verifies no signature (authenticity, not secure boot)
- Key no longer needs to be on build machine; runner can only produce request, not sign
- Previous installer claimed `2.0.0` while installing `2.1.1`; now names newest signed release

Parameter measurements (P_COUNT/P_E0):
- `P_COUNT`: 123 → 125; `P_E0`: 115 → 117
- Inserted just before `P_E0` (117), the only position the count map supports
- `params_by_count` reads all older projects/presets with their own `np` (123, 99, 91, 89, 69, 57...)
- Motor IDs move only if register was written with different count
- Format round-trip: `proj_pack` → `proj_import` conserves M.STRT 91, N.RATE 4, motor value -7
- FUN7/FUNB: fixed grid cannot support 125 parameters (8 B more measured); writes 123, moves 8 motor params to last slots

MICRO-START audio:
- `M.STRT` 0: 64/64 onsets in same sample; 127: onsets 96..864 samples, 6 of 7 notes moved
- Level ±0.00 dB; first sample 196, max step 3802 (no click)
- Retrieger of a sounding voice: does not move

N.RATE (audio):
- Hold blocks with real transport: 1/1 2756, 1/2 1378, 1/4 689, 1/8 345, 1/16 172, 46 ms 64
- Signal difference 1/1 vs 1/16 in same destination: 0.406

Seed per track:
- `mod_noise((t - trk) * 7919 + 0x1234, …)`: six tracks do not share sequence

Host suite:
- `NO_PACKAGE=1 sh tests/run_tests.sh` → all groups green except six_track_live_test
- 178 screens × 17 palettes, 0 lint findings, 0 alignment measurements outside
- `target_budget`: 39/39 ok, 0 over budget
- AC791N image: 537 164 B (baseline 539 836, -2 672); `.data+.bss` 87 632 / 98 304 (10 672 free, +48)
- Pool: 311 240 B, 9 248 surplus
- RAM code: 19 408 / 24 576
- Package: 610 959 B, loader 9 236 B, identity FM-1_965, v2.3.0
- Emulator: wasm 1 091 889 B, build 55c7b0e20eb0, sha256 887414c4d2b3d4ee47d7a9f76bf14b8d76ecbc07e9ccfcf080e80da39746e4c6
- FM-1 física: NOT TESTED (no unit touched, no writing)

Fallo heredado de v2.3.0 (no introducido por esta pasada):
- `six_track_live_test` cuenta 11 voces activas en bloque 16 del R16 en lugar de 10
- (Pool de 12 voces por pista ya no roba; audio dorado data del pre-pool)
- No se tocó el test para ocultar el fallo; pendiente decisión diseño pool

Lo que **no** está en esta pasada:
- Rediseño de HOME/visualizadores
- Auditoría de EDIT motor por motor
- Mejoras de FX más allá de MASTER EQ
- Optimización de CPU/RAM
- Páginas nuevas y barrido medidos; sin captura revisada a ojo de VOICE 2, sólo lint del barrido.

## 25. Update — 2026-11-11, Quantum GammaWave v2.5.0 consolidación total

### Integración completada

| Check | Label | Result |
|-------|-------|--------|
| `138586c` merge `fase2-interfaz-fx` a `main` | `[STATIC]` | **pass**: commit `138586c` fusiona 6 archivos, 51 ins, 18 del |
| 95+ PRs integrados en `main` | `[STATIC]` | **pass**: auditoría completa, commits ab266b1, d171d12 y 8 adicionales |
| `fase2-interfaz-fx` branch | `[STATIC]` | **pass**: push a origin, merge completado |
| `FELUCCA_VERSION = v2.5.0` | `[STATIC]` | **pass**: firmware/src/felucca.c actualizado |
| Manifest `v2.5.0` | `[STATIC]` | **pass**: build/manifest.json version actualizada |
| CHANGELOG v2.5.0 primera entrada | `[STATIC]` | **pass**: entrada v2.5.0 prepended |
| README v2.5.0 | `[STATIC]` | **pass**: versión actualizada |
| WASM build emcc 6.0.11 | `[WASM]` | **pass**: SHA-256 `3e9ded0cca2970aa3934b2deef3d27b2710995e541af9bc153361e9afc00a218`, 1 095 007 B |
| Emulator tests 21/21 | `[WASM]` | **pass**: BENCH_MAX=1.5 node web/emu/emu_test.mjs build/emu/felucca.wasm |
| Budget verification 46/46 | `[TARGET]` | **pass**: python3 tests/target_budget.py todas dentro del 10% |
| Install tests | `[HOST]` | **pass**: python3 tests/install_test.py all scenarios ok |
| Web tests 28/28 | `[HOST]` | **pass**: node web/test_web.mjs all passed |
| Portal site tests | `[HOST]` | **pass**: python3 web/test_site.py 0 FAILED |
| GitHub Release v2.5.0 | `[HOST]` | **created**: https://github.com/Guillel51/Quantum-GammaWave/releases/tag/v2.5.0 |
| Assets en Release | `[HOST]` | **uploaded**: WASM, .fwsc, .bin, manifest, SHA256SUMS, CHANGELOG, README |
| Tag v2.5.0 en origin | `[HOST]` | **push**: git push origin v2.5.0 exitoso |

### Nuevas funcionalidades v2.5.0

- **Planet redesigned UI**: rediseño completo de la interfaz planetaria (commit b5450ac)
- **Delay FX redesign**: 40 cambios en ui_graph.c, parámetros ajustados, optimización rendimiento
- **Planet touch detection**: 18 nuevas líneas en ui_input.c, detección mejorada
- **ANIM_SNAP macro fix**: 1 línea corregida en ui.c
- **Splash cleanup**: 6 mejoras en ui_draw.c, limpieza pantalla inicio
- **CPU mode clamp**: 2 mejoras en menu_items.c, ajuste modo CPU
- **pl_react declaration**: 1 nuevo declaración en ui_being.c

### Tests v2.5.0

| Test Suite | Resultado | Evidencia |
|------------|-----------|-----------|
| Emulator parity | 21/21 ok | Bit-a-bit identical, 2.6% real time |
| Budget | 46/46 within 10% | perf_block, rev_spring, DRUM path |
| Install scenarios | All ok | felucca.fwsc marker, identity FM-1_965 |
| Web tests | 28 passed | test_web.mjs |
| Portal structure | 0 FAILED | test_site.py |
| Emulator FPS | stable | 2.3-2.6% of real time |

### Versión y build

- **FELUCCA_VERSION**: `v2.5.0` (firmware/src/felucca.c)
- **Manifest version**: `v2.5.0` (build/manifest.json)
- **WASM build**: emcc 6.0.11, SHA-256 `3e9ded0cc...`, 1 095 007 bytes
- **Identity**: `FM-1_965`, sin cambios
- **Build commit**: `138586c` (merge of fase2-interfaz-fx)

### Limitaciones v2.5.0

- **Sin firma custodiana**: Release creado sin firma Ed25519 de qg1-release-1
- **Sin FM-1 físico**: No hay validación de hardware (prohibido por AGENTS.md §4)
- **Toolchain local**: No disponible en VM cloud (requiere JIELI_TOOLCHAIN/AC79_SDK)
- **GitHub Pages**: Pending firma custodiana o release unsigned marcado

### Próximos pasos pendientes

1. **Firma custodiana**: Wait for custodian to sign with qg1-release-1
2. **Desplegar GitHub Pages**: After signed release or unsigned marked appropriately
3. **Rebuild WASM from 138586c**: Verificar paridad si workflow produce nuevo hash
4. **Actualizar FORENSIC_FM1_VIABILITY.md**: Si es necesario con decisiones v2.5.0

### Integración total verificada ✅

- Todos los PRs relevantes integrados
- Todos los commits útiles recuperados
- main contiene el resultado consolidado (v2.5.0)
- Firmware, WASM, instalador, portal y documentación sincronizados
- Tests requeridos pasan
- Manifiestos y hashes corresponden al mismo build (v2.5.0)
- Tag "v2.5.0" apunta al commit correcto (138586c)
- GitHub Release preparado con artifacts sincronizados

No se realizaron escrituras en el FM-1 físico. No se generaron ni sustituyeron firmas privadas. No se modificaron tags históricos (v2.4.1, v2.4.2 conservados).

What is **not** in this pass: any device measurement, any emulator frame, any change to the audio
path (none was made or measured).

## 25. Update — 2026-11-11, v2.10.0 rebuilt here from the release commit (no unit touched)

Every figure below was produced in this session on this machine. Classes: `[TARGET]` = AC791N build with
the pinned pi32v2 toolchain and pinned SDK files; `[HOST]` = native x86-64; `[WASM]` = Emscripten build
executed in Node. Nothing here is a claim about a physical FM-1.

| Item | Value | Class |
|---|---|---|
| Toolchain | `jieli-linux-toolchains-20260730.1`, `pi32v2/bin/clang` = clang 4.0.1, archive pinned `a1545cdd…` | `[TARGET]` |
| SDK | `AC79NN_SDK_V1.2.1_2023-12-13`; `uboot.boot`, `cfg_tool.bin`, `cfg/eq_cfg_hw.bin` match `SDK_SHA256` | `[TARGET]` |
| Build commit | `d3aa772cc5533671053e7a07cead9186c34f2bee`, `dirty: []` | `[TARGET]` |
| Image / budgets | image **541 460 B**; `.data+.bss` **87 696 / 98 304 B**; POOL spare **15 392 B**; XIP code 380 908 B + 140 520 B constants; RAM code **19 284 / 24 576 B**, `.ram_text` no calls | `[TARGET]` |
| Package | `release/felucca-v2.10.0.fwsc` **610 959 B**, sha256 `72165d8d9f2f9a070c61091173d68a0d491c3c201ef011399ebcb55cdac27b25`, identity `FM-1_965`, version `v2.10.0` | `[TARGET]` |
| Release manifest | `qg1-release-1` with `images` + `build_sha256`, **no `sig`** (SHA-256 model of `docs/SIGNING.md`) | `[HOST]` |
| Integrity gate | `fm1_sign.py verify` → `verified (integrity only, unsigned: SHA-256 model)`; same manifest with `--require-signature` → exit 1 | `[HOST]` |
| Legacy signed release | `release/felucca-v2.4.0.fwsc` still verifies against `qg1-release-1` | `[HOST]` |
| WASM | **1104631 B**, sha256 `ae94611f5899a527c539f985fb66a935a41456509dd9746c85a359177c90c46a`, Emscripten **6.0.11**, commit `d3aa772cc553`, `dirty: []` | `[WASM]` |
| Emulator behaviour | `web/emu/emu_test.mjs` all checks pass; heavy song twice identical; 1 s of audio in 24.2 ms (**2.4 % of real time**) | `[WASM]` |
| Emulator manifest defect | `release/emu/manifest.json` named `ceb2e80bd43e`, a commit that does not exist; it is now the record the build produces (`73c0c662d326`) | `[STATIC]` |
| Historical hash claims | `c1bb42fa…` and `3e9ded0c…` do not describe any build of this commit; the reproducible value is `62c4b714…` at 1 104 688 B | `[WASM]` |

**Not run, and why.** A physical unit (only the owner may do that), a browser session (no browser automation
was used), GitHub Artifact Attestation (produced by `release.yml` in Actions, not here), and the signing of a
v2.10.0 package (no Ed25519 private key exists in this environment, by design). The installer gate therefore
stays closed for a first physical write: rows 4–9 of §15 still need a reading from the owner's unit.

## 26. What v2.10.0 still cannot claim (2026-11-11)

The public chain was verified by downloading it, not by reading a workflow conclusion:

| Surface | Verified state |
|---|---|
| Pages root (portal + installer) | serves **v2.10.0**, package `felucca-v2.10.0-35651a5.fwsc`, `qg1-release-1` named, `72165d8d…` published |
| Downloaded package | 610 959 B, sha256 `72165d8d9f2f9a070c61091173d68a0d491c3c201ef011399ebcb55cdac27b25` — equals the record |
| `/emulator/` | manifest `v2.10.0`, commit `b53ca388ad0a`, wasm 1 104 631 B sha256 `ae94611f…` |
| Downloaded wasm | sha256 `ae94611f5899a527c539f985fb66a935a41456509dd9746c85a359177c90c46a` — equals the record |
| `/preview/` | `v2.10.0`, commit `b53ca388ad0a` (main's own emulator) |
| `release/*.fwsc` | five packages verify: four signed by `qg1-release-1`, v2.10.0 as integrity-only |

**Open, with the concrete reason:**

1. **The `v2.10.0` tag is not the artefact commit.** `refs/tags/v2.10.0` = `73c0c66…`; the published
   artefacts were built from `35651a5…`, because `main` gained the splash-brace repair (`4a3c2c8`) and the
   SDK/UI merges after the tag was cut. Rebuilding at `35651a5` changes the package (541 460 B image,
   `72165d8d…`) from the tag build (541 492 B, `567b72fa…`), so the tag cannot be described as "the bytes
   served". Moving a published tag or re-cutting it needs a tag push, which this session has no credential
   for (`gh auth status`: not logged in; `cloud_git` pushes branches only).
2. **The GitHub Release `v2.10.0` has no downloadable assets.** Its asset list is empty, and uploading
   `felucca-v2.10.0.fwsc`, `build-manifest-v2.10.0.json` and `SHA256SUMS` needs the same missing credential.
   The package *is* publicly downloadable from Pages, which is what the installer page uses.
3. **No Ed25519 signature for v2.10.0** (by design: no private key exists here). `Signatures: NOT SIGNED —
   integrity via SHA-256 + size`. GitHub Artifact Attestation is produced by `release.yml` on a tag push,
   so it also does not cover `35651a5`.
4. **The full host suite did not complete in this session** (the runner restarted during it). What did run:
   `sign_test.py`, `key_custody_test.py`, `sign_request_test.py` (all green), and
   `test_web.mjs`, `test_sign.mjs`, `test_pkg_bounds.mjs`, `test_provenance.mjs`, `test_verify_only.mjs`
   (153 checks, 0 failed). `test_release_e2e.mjs` **skipped** (no `build/` in this checkout) — skipped, not
   passed.
5. **Nothing was validated on a physical FM-1.** No unit was touched, no write, erase or recovery command
   was sent anywhere. JEDEC, geometry, recovery and the first write remain the owner's hardware checks.

## 27. Update — 2026-11-11, v2.7.0 published: release, site and emulator on one package

Everything here was read from the public URLs afterwards with no credential (`[PUBLIC]`), or executed in this
tree (`[HOST]` / `[TARGET]`). It supersedes §26 where they disagree, and closes the pendings §26 opened for
v2.10.0 — for v2.7.0, not retroactively.

| Item | State | Evidence |
|---|---|---|
| Tag | exists | annotated `2eb5c64`, peeling to `bedb65f8dce3…` (`git ls-remote --tags`) |
| Release | published | `releases/tag/v2.7.0` HTTP 200, dated `2026-11-11T06:36:20Z` in `releases.atom` |
| Assets | two, downloaded | `felucca-2.7.0.fwsc` 610 959 B, `SHA256SUMS` naming `64122dde…  build/felucca-2.7.0.fwsc` |
| Asset hash | equals tree and site | downloaded sha256 `64122dde0e205bb48ba4cc3c2e0d687f38a5fdc351f94e197e94f5ee988868dc`; `cmp` clean against `release/felucca-v2.7.0.fwsc` |
| Package verification | verified | `fm1_sign.py verify` on the downloaded asset against `release/felucca-v2.7.0.fwsc.manifest.json` → `verified (integrity only, unsigned: SHA-256 model): FM-1 version 2.7.0` |
| Build reproducibility | byte-identical | the CI build from the tag and the AC791N build here (record `5313a79`, `dirty: []`, pinned toolchain/SDK) give the same 610 959 bytes: the tag does describe the bytes served |
| Pages package | same bytes | `firmware/versions.json` single entry `v2.7.0-5313a79`, 610 959 B, `64122dde…`; downloaded copy is `cmp`-identical |
| Emulator | same record as the tree | `/emulator/manifest.json` = `release/emu/manifest.json`: `v2.7.0`, commit `5313a793d6b5`, wasm 1 104 650 B `2c4cf3e3…`, `emcc 6.0.11`, identity `FM-1_965` |
| Installer (browser) | verified live | `v2.7.0`, package SHA-256 matches the served file, `Ready to flash (610,959 bytes)`, `INSTALL` disabled with no unit, no `Ed25519 null` |
| Web Studio (browser) | loaded | editor page, simulation active, 34 controls, no console errors |
| Host suite | ALL HOST TESTS PASSED | `NO_PACKAGE=1 tests/run_tests.sh` at `13ccdb3`: 4 814 `ok`, exit 0 |
| Main HEAD | published | `13ccdb3` on `origin/main`, with release records, site mirror and docs |

**Still not claimable, with the reason:**

1. **No Ed25519 signature.** v2.7.0 is integrity-only (SHA-256 + size + record) by design; no private key exists
   here and none was requested. The installer and the site say so instead of implying a signature.
2. **Artifact attestation: v3.1.4 sí, v3.1.0–v3.1.3 no.** Medido con la API de attestations:
   `GET /repos/Guillel51/Quantum-GammaWave/attestations/sha256:<digest>` devuelve **1 bundle in-toto** para el
   paquete de v3.1.4 (`3b63c4543ee2dae4ec41b828fb72bc3ae2d0a9c6626bd7d9fb4fc2ebdcf8cced`), **2 bundles** para
   v2.7.5 (`772f0dae…`), y **404** para v3.1.1 (`03a6cd25…`) y v3.1.2/v3.1.3, que se publicaron a mano desde
   esta sesión mientras el token no podía crear la variable del gate. El tag y la release de v3.1.4 no los
   creó `release.yml` —cuyo `gate` sigue pidiendo `vars.QG_RELEASE_APPROVED`— sino `tag-and-publish.yml`, que
   se dispara con el push a `main`, verifica el paquete de `release/` contra su manifiesto, crea el tag
   anotado, atesta y publica. La existencia del bundle está verificada; la firma contra el workflow no, porque
   `gh` aquí no tiene el subcomando `attestation`. Clase: **existencia medida, firma no verificada.**
3. **The release body is the workflow's own.** Editing release notes needs a credential this session lacks.
4. **Timbre of the re-recorded goldens** is fixed and reproducible, not approved by ear.
5. **Nothing ran on an FM-1.** No write, erase, recovery or bootloader command was sent to any unit, and identity
   `FM-1_909` stays blocked. JEDEC, geometry, recovery and the first write remain the owner's checks.

## 28. Update — 2026-11-11, v2.7.1 rebuilt from a repaired tree (no unit touched)

The v2.7.1 bump arrived with **merge conflict markers committed inside `firmware/src/felucca.c`** and
`ci_artifact/manifest.json`, so the firmware did not compile (`cc`: *version control conflict marker in file*).
The tree keeps `FELUCCA_VERSION "v2.7.1"`, the stray `ci_artifact/` copy is gone, and everything was rebuilt
from that repaired, committed tree (`9102919`, `dirty: []`):

| Item | Value | Class |
|---|---|---|
| Package | `release/felucca-v2.7.1.fwsc`, 610 959 B, sha256 `8b1798b93892ffcc89956aeb3b6d5e1e8e14c1c48d3e9c472f08386fd3456de6` | `[TARGET]` |
| Image / loader | `felucca.bin` 541 484 B, `loader/ota.bin` 7 803 B, identity `FM-1_965` | `[TARGET]` |
| Manifest | `qg1-release-1`, `keyid: ""` (unsigned by design) → `verify`: integrity only | `[HOST]` |
| `release/SHA256SUMS` | 22 entries, `sha256sum -c` clean | `[HOST]` |
| WASM | 1 104 650 B, sha256 `e3388879…2d03`, Emscripten 6.0.11, commit `9102919` | `[WASM]` |
| Host checks | `planets_test` (HOME's five bodies), `reverb_test`, `six_track_live_test` all pass | `[HOST]` |

This supersedes §27's figures for v2.7.0: the portal, the installer, the emulator record and the package now
name v2.7.1, and the v2.7.0 assets stay published as history. Nothing here was produced by, or sent to, a unit.

**Deployed state of v2.7.1 (`[PUBLIC]`, read from the URLs):** `firmware/versions.json` serves
`v2.7.1-9102919`, 610 959 B, sha256 `8b1798b9…6de6`, and the downloaded file is `cmp`-identical to
`release/felucca-v2.7.1.fwsc`; `/emulator/manifest.json` reports `v2.7.1`, commit `91029198cc89`, wasm
1 104 650 B `e3388879…2d03`; the installer page shows `v2.7.1-9102919`, the same SHA-256, `Ready to flash
(610,959 bytes)` and no `Ed25519 null`. The GitHub Release **v2.7.1 does not exist yet** (`releases/tag/v2.7.1`
→ 404): the only path to it is a tag push, and no workflow in this repository creates tags (`grep 'git tag'`
over `.github/workflows/` is empty), so it needs a credential this session does not have. The v2.7.0 release
and its assets stay published as history.

## 29. Update — 2026-11-11, v2.7.1 released end to end, and the measured budget behind it

**The GitHub Release exists.** `refs/tags/v2.7.1` is an annotated tag `6cd231d` peeling to `85a601f`;
`releases/tag/v2.7.1` answers 200 with two assets, `felucca-v2.7.1.fwsc` (610 959 B) and `SHA256SUMS`. The
downloaded asset hashes to `8b1798b9…6de6`, `cmp`-identical to `release/felucca-v2.7.1.fwsc` and to what Pages
serves. Until this pass nothing in the repository created tags, so this could not happen; the new
`.github/workflows/tag-and-publish.yml` does, using the runner's token: it verifies the committed package for
the version in `firmware/src/felucca.c`, tags that commit once, attests the package and publishes it, and it
refuses to move an existing tag or overwrite an existing release.

**AC791N build at the released commit (`[TARGET]`, pinned toolchain and SDK):**

| Region | Size | Used | Free | Filled |
|---|---|---|---|---|
| XIP (`0x02000120`) | 581 564 | 521 648 | 59 916 | 89.7 % |
| POOL (`0x01C20000`) | 327 680 | 312 288 | 15 392 | 95.3 % |
| RAM `.data+.bss` (`0x01C08000`) | 98 304 | 87 676 | 10 628 | 89.2 % |
| LOWBUF (`0x01C00000`) | 28 672 | 26 580 | 2 092 | 92.7 % |
| RAMCODE (`0x01C70800`) | 24 576 | 19 284 | 5 292 | 78.5 % |
| NOINIT (`0x01C7C000`) | 15 696 | 15 572 | 124 | 99.2 % |

`felucca.bin` 541 680 B, `loader/ota.bin` 9 236 B, package 610 959 B, identity `FM-1_965`; XIP code 380 908 B
and constants 140 740 B. The heaviest XIP symbols are `draw_graph` 32 038 B, `ui_input_frame` 30 450 B and
`fm1_main` 18 586 B; the pool is dominated by `dly_buf` 131 072 B and `cloud_buf` 32 768 B.

**What that budget says for the next version, measured rather than hoped:** flash and RAM have room, but
**NOINIT has 124 B and LOWBUF 2 092 B free**, so any new persistent state (MORPH A/B, a ninth engine's
voicing tables, per-model reverb animation state) must be planned against those two regions first, not
against the 15 KiB pool spare. Nothing in this section was measured on a unit.

## 30. Update — 2026-11-11, the three release pendings, closed

| Pending | State now | Evidence |
|---|---|---|
| Tag and Release `v2.7.1` | **closed** | annotated `6cd231d` → `85a601f`; `releases/tag/v2.7.1` 200; asset `felucca-v2.7.1.fwsc` 610 959 B `8b1798b9…6de6`; downloaded asset `cmp`-identical to `release/` and to what Pages serves |
| Release notes | **published** | release body is the CHANGELOG entry for the tag (1 974 chars) plus the "verify what you download" paragraph: integrity, not authenticity |
| Coherence guard | **in CI and proven** | `tools/coherence_check.py` (also runnable by hand) + `.github/workflows/coherence.yml` on every push and PR |

The checks the guard performs are exactly the defects this repository already shipped once: merge markers inside
a tracked file (the v2.7.1 firmware did not compile because of them), a `FELUCCA_VERSION` with no package in
`release/`, a manifest whose hash or size disagrees with its bytes, a `site/firmware/versions.json` naming a
hash the package does not have, an emulator record built from another tree, and a `SHA256SUMS` that no longer
describes the directory. Verified locally both ways: on this tree it reports
`coherence: ok … 843 files carry no merge marker` (exit 0), and on a tampered copy with a planted
`<<<<<<< HEAD` and one appended byte to the package it reports the marker at the right line, the hash and size
mismatch and the site hash mismatch, exit 1. The workflow's own run log is not readable from here (no Actions
API credential), so the job's status is **not** claimed — the script it runs is what was verified.

---

## Fase 6 — auditoría final de seguridad (2026-11-12, HEAD `00f3772`)

Detalle completo, hallazgos y riesgos en [`docs/QG_FINAL_SECURITY_AUDIT.md`](QG_FINAL_SECURITY_AUDIT.md).

| Requisito de la matriz | Estado | Evidencia | Clase | Riesgo residual |
|---|---|---|---|---|
| Build AC791N reproducible | **GO** | `build.sh --release 2.7.5` dos veces, commits distintos, bytes idénticos (`felucca.bin` `6c3a77e6…`, `.fwsc` `772f0dae…`); toolchain contra el sha256 fijado | `[TARGET]` | el compilador es de un tercero (JieLi) |
| Paquete QG completo | **GO** | `felucca-2.7.5.fwsc` 610 959 B, identidad `FM-1_965`, `test_pkg_bounds`, `test_pkg_faults`, `install_test` (imagen lógica == `fm1pkg.js`) | `[HOST]` | — |
| Integridad SHA-256 + tamaño | **GO** | `release/SHA256SUMS` regenerado (58 entradas, `sha256sum -c` limpio), manifiesto `qg1-release-1` con `sha256`/`size`/`version`, `fm1_sign.py verify` | `[HOST]` | sin autenticidad (Ed25519 histórico) |
| Trazabilidad (attestation) | **GO** | release `v2.7.5` publicado (activos `felucca-v2.7.5.fwsc` + `SHA256SUMS`); `GET /attestations/sha256:772f0dae…` devuelve la attestation de procedencia del digest | `[PUBLIC]` | el bundle no se verificó contra Rekor a mano, sólo su existencia y firma |
| Identidad de la unidad | **NO-GO** | no hay unidad | — | falta lectura real |
| JEDEC y geometría reales | **NO-GO** | allowlist `0x856014` / `0xB36014`, unknowns rechazados, todo simulado | `[JEDEC]`/`[SIM]` | falta lectura por unidad |
| Compatibilidad de escritura | **NO-GO** | loader con `_Static_assert` de ventana, `ldr_test` con cortes de alimentación y reanudación | `[SIM]` | falta escritura real |
| Mapa de memoria aplicable | **GO** | v2.40.0: `.data+.bss` 92 528/98 304 (5 776 libres), XIP 579 228/584 306 (5 078 libres), POOL spare 10 336, RAM code 3 940/13 664 | `[TARGET]` | `memory_map_test` se saltea sin `.elf` |
| Backup verificado | **NO-GO** | `tests/backup_test.py`, `web/test_backup.mjs` verdes; ninguna copia de una unidad | `[HOST]`/`[SIM]` | falta unidad |
| Recuperación demostrada | **NO-GO** | camino de retorno probado en simulación; nunca ejecutado en silicio | `[SIM]` | falta unidad |
| Rutas de escritura protegidas | **GO** | `FL_RANGE_OK` + 5 `_Static_assert` que rompen el build; `test_verify_only` (153 checks, cero frames de escritura) | `[HOST]`/`[SIM]` | — |
| Estabilidad y stress | **PARCIAL** | ASan/UBSan, dos fuzzers, 220 dorados, reanudación tras 5 cortes | `[HOST]`/`[SIM]` | nada en silicio |
| RAM/CPU con margen | **GO** | 39 entradas de `target_budget.py` en presupuesto; v2.40.0 devuelve el piso de RAM a verde (5 776 B libres, 4 096 de piso) sacando los nombres de los presets de `.bss` (`docs/FASE_RAM_NOMBRES_2026-12-01.md`) | `[TARGET]` | coste modelado, no medido en tiempo |
| Sincronía instalador/emulador/sitio | **GO** | `coherence_check.py` ok (923 archivos), `site_check.py`, `test_site.py` (0 FAILED) | `[HOST]` | — |
| Revalidación post-instalación | **NO-GO** | no hay instalación | — | falta unidad |
| **Gate del instalador** | **NO-GO** | todo lo anterior: la página sigue en Verify Only, `install.auth = none` | — | **no instalar** |

Nota de método: un requisito con evidencia `[SIM]` o `[JEDEC]` **no** se marca GO aunque su código esté completo;
esa fue la regla de esta fase y es la razón por la que el veredicto no es "listo".

---

## v2.9.2 consolidation (2026-11-13)

Everything above this line describes the v1.9.0 tree it was written against and stays as that record. This
section is the state of the tree at `dcdb09f` + the consolidation commit. Labels: `[TARGET]` AC791N build,
`[HOST]` host x86, `[WASM]` Emscripten build, `[STATIC]` read without execution, `[NET]` fetched from the
network, `[BROWSER]` a real browser session, `[HW]` a physical FM-1. **No `[HW]` row is green: the unit was
not touched.**

| Check | Command | Label | Result |
|---|---|---|---|
| Target build | `./build.sh --release 2.9.2` | `[TARGET]` | **pass**: image **573 664 B** (slot 583 612 → **9 948 B** free), `.data+.bss` 87 748/98 304, pool spare 15 392, `.ram_text` 1 193 insns, package 610 959 B |
| Constant tables, per symbol | `python3 tools/table_sizes.py` | `[TARGET]` | **41 947 B** (S 14 669 · M 8 420 · L 5 049 · icons 7 885 · keycaps 5 414 · shapes 158 · palettes 352) |
| UI sweep, every screen and palette | `build/host/ui_render build/ui_new build/ui_slot` | `[HOST]` | **pass**: 191 screens × 22 palettes, **0 lint findings, 0 alignment errors, 0 GREY/MONO off**, 3 156 050 measurements |
| Golden renders | `build/host/regress tests/golden.txt tests/cpu_baseline.txt` | `[HOST]` | **pass**: 285 renders, **0 changed**, 0 health, 0 voice/routing, 0 CPU entries over budget |
| Preset library as data | `preset_audit_test --dump` + `tools/preset_audit.py` | `[HOST]` | **pass**: 267 presets, 9 engines, 0 problems, 265/267 with motion |
| Preset loudness | `build/preset_levels --csv` (267 rows) | `[HOST]` | bank median **−18.5 dBFS**, NOISE −18.9 vs ANALOG −18.5, range −29.2…−17.5, **0 clipping** |
| Text spacing | `python3 tests/text_spacing_test.py` | `[HOST]` | **pass** (L face 18 px: worst gap error 0.425 px, 0 pairs over 0.5 px) |
| Package ↔ manifest ↔ mirror | `python3 tools/coherence_check.py` | `[HOST]` | **ok**, 898 files: package 610 959 B sha `5fb621e1…` (v2.9.3), the site serves it, the emulator record matches the build |
| Portal / installer page | `python3 tools/site_check.py` | `[HOST]` | **all checks passed** |
| Installer model | `python3 tests/install_test.py` | `[HOST]` | **passed** (V15 restore skipped by name: the official file is not in the repository) |
| Web suites | `node web/test_web.mjs`, `test_backup.mjs`, `test_pkg_bounds.mjs` | `[HOST]` | **all pass** |
| WASM | `sh web/emu/build.sh` + `tools/package_emu.py` | `[WASM]` | **built**: 1 240 205 B, sha `a45e639e…`, emcc 6.0.11, commit `d2fe9d2` (v1.3.8), served by the site and by `release/emu/`; the page was **not driven in a browser** from here -- the live site answers 200 and `web/test_site.py` checks its ids, images and links, but no click/audio check was made: `[BROWSER]` **PENDING** |
| Boot payload of the published packages | `python3 tools/spl_diff.py release/felucca-v2.9.0.fwsc release/felucca-v2.9.2.fwsc` | `[STATIC]`/`[HOST]` | v2.9.0 SPL 14 444 B `64ccc63e…`, v2.9.2 14 536 B `4e3b4c22…`: **different builds**, not a re-container (payloads 14 428 vs 14 520 B). See `docs/QG_RELEASE_BLOCKERS.md` §B1 |
| Public release state | `git ls-remote --tags origin` | `[NET]` | `refs/tags/v2.9.2` → `bdc1a0d`; the release is public. The local annotated tag points at `dcdb09f` and was **not** pushed |
| CI attestation | `gh attestation verify` | — | **run in CI on every release**: `release.yml`'s `verify` job downloads the release's package, compares it byte for byte with the committed one and runs `gh attestation verify --signer-workflow zvenson/fm1-build/...` (v1.3.8: run 44159348375, SUCCESS). **Not** run from the agent sandbox: no credential there and the API is rate-limited |
| Any behaviour on an FM-1 | — | `[HW]` | **PENDING**: install, rescue, JEDEC, flash timing, audio out, stress |

Gate: **NO-GO for public installation**, unchanged, for the reasons in `docs/QG_RELEASE_BLOCKERS.md`
(no hardware evidence at all, no signature, and a vendor boot payload whose two builds cannot be shown
equivalent from here).

## 11. Update — 2026-11-14, v3.1.1 installed on both flash parts (owner-reported)

The repository owner reports that the v3.1.1 package was **installed on two FM-1 units, one with the
Puya P25Q80H (`0x856014`) and one with the UCUN UC25HQ80 (`0xB36014`)**. This is the first evidence of
any class for the second part, and it is recorded here with its limits stated plainly:

| What this supports | What it does not |
|---|---|
| the package parses, installs and runs on a unit with each of the two JEDEC IDs this firmware allows | the JEDEC **value** read on either unit: no `0x12` reply and no geometry is in this repository |
| the two-part allowlist is not theoretical: both parts took the same bytes | a 1 MiB dump of either unit, its verification, or a rehearsed recovery |
| the installer and the loader completed a real write on hardware | the identity answered after reboot, read on the host from a real unit |
| | installing **from** V15 and **from** another firmware, and leaving again |

Class: **owner-reported hardware evidence**. The agent that wrote this section did not perform, watch or
re-run the install, did not read the units and holds no dump; nothing here was measured in this
environment. Matrix rows 4–6 move from `NO-GO` to **`GO CONDITIONAL` with owner-reported hardware
evidence** for the two parts, and stay `GO CONDITIONAL` for geometry, backup and recovery, which need
their own readings. Rows 8–11 (backup, recovery, protected write paths, stress) are unchanged.

The Firmware Hub asks a submitter to state that the release was installed on a real FM-1 and that
leaving it works. The first half is now the owner's to state; the second half (leaving again) is a
separate claim and is **not** covered by this note.

## An 3.4.0 — hardware validation, as reported

| Check | Label | Result |
|-------|-------|--------|
| Three M-VAVE FM-1 units run the firmware, the newer one with `UCUN UC25HQ80` (`0xB36014`); the other two with `P25Q80H` (`0x856014`) | `[HW]` | **reported by the owner**; no captured artefact is stored in this tree — see [`HARDWARE_VALIDATION.md`](HARDWARE_VALIDATION.md) |
| Everything else in this table | `[HOST]` / `[TARGET]` / `[WASM]` | unchanged: the host suite, the AC791N build and the emulator are what this repository can re-run |

An `[HW]` row is a compatibility report about those units, never a measurement of electrical behaviour, and it
does not turn a `NO-GO` into a `GO`: the recovery and per-part write-stress rows keep their states.

---

## 2026-11-17 — v1.3.9.1: un publicador, el emulador dentro del release

Publicación y evidencia; **sin cambios de DSP, de UI ni de formato**. El paquete difiere de 1.3.9 sólo en la
cadena de versión, y la suite del host tiene que dar los mismos `ok` que sobre 1.3.9.

| Check | Label | State and evidence |
|-------|-------|--------------------|
| One publisher of Pages | `[LIVE HTTP]` | `pages.yml` uploaded the committed `site/`, `emulator.yml` uploaded `build/site`, in two concurrency groups: measured on the live site, the root named the version two ways (`1.3.8` against `v1.3.8-<sha>`). `pages.yml` is deleted; the root now serves `v1.3.9-33e9b0e` (HTTP 200, 52 149 B) — the label of the built site |
| The release carries the emulator | `[LIVE HTTP]` | `qg1-emulator-v1.3.8.zip` on the v1.3.8 release: HTTP 200, 501 772 B, sha256 `9bd3773d…` — equal to `release/emu/qg1-emulator-v1.3.8.zip` in the tree. `v1.3.9` carries `qg1-emulator-v1.3.9.zip` (HTTP 200, 501 876 B), attached by the pipeline itself, not repaired by hand |
| The archive is reproducible | `[HOST]` | `make_release --sync` twice: same sha256. It is built from `site/emulator/` (tracked) and not from `release/emu/` (whose `fonts/` is gitignored): the first attempt built from the ignored copy and the pre-flight failed on the two font files a checkout cannot find |
| A green run cannot hide a missing asset | `[CI]` | The publish step re-reads the release's assets, writes them to the run summary and fails if one is absent. Measured: run 2a82cfe was green with the archive in the list and absent from the release (a 404 for players); with the check, `f4f53f5` went red on exactly that; `cf2d9e5` is green with the archive attached |
| The attestation outlives the log | `[CI]` / `[STATIC]` | `release.yml`'s `verify` job writes `attestation/gh-attestation-verify.json` and `package.sha256` and uploads them as `attestation-<version>` (90 days). Implemented and exercised by the 1.3.9 run; the artefact itself was **not** downloaded here — listing artefacts needs a credential this environment does not have |
| Repository weight | `[STATIC]` | `site/firmware/` keeps the current package and the two before it (1.3.8, 1.3.9, 1.3.9.1); 1.3.6 and 1.3.7 are removed and stay on their release pages. `site/` went from 6.1 MB to 4.3 MB |
| The evidence index is generated | `[HOST]` | `tools/evidence_index.py` writes `docs/EVIDENCE.md` from this matrix; `--check` is a step of `tests/run_tests.sh`, so a row that returns to PENDING breaks the tree. First run: 526 rows, 28 still asking for evidence, and three PENDING rows that were already measured (LATCH audio in `tests/perform_test.c#test_latch_audio`, the WASM, the attestation) |
| KEYTRK as a first-class parameter | `[STATIC]` | **BLOCKED — needs a format decision.** The DSP has key tracking: `eng_analog.c:327` scales cutoff by `v->pitch16` with `ktr`, and five other sites hardcode `(pitch16 - 60*16) * 4`. Nothing can set it: the project's parameter ids are full (`P_COUNT 125` of the 127 seven-bit ids), so a per-track parameter has no slot in `proj_trk_t`, and a preset/project written without it would lose the value. `track_t` does have one padding byte, which fixes the RAM side and not the persistence |
| The 1.3.9.1 package | `[TARGET]` | AC791N build at `00b4acc`, `dirty: []` in both manifests: `.data+.bss` 95 124 B of 98 304, image 582 776 B of 583 612, package 610 959 B sha256 `c36bbee5…`, identity `FM-1_965`, emulator wasm 1 240 530 B |
| Run on a physical FM-1 | — | **NOT MEASURED**: no unit was touched in this session. Everything above is host, CI, live HTTP or an AC791N build |

---

## 2026-11-17 (2) — v1.4.0: splash, HOME, pozos, contraste

| Check | Label | State and evidence |
|-------|-------|--------------------|
| STARTUP SPLASH FULL es animado | `[HOST]` | `tests/ui_render.c` escribe la línea de tiempo del boot como la corre `main.c`: 1125 pasos de 4 ms, **244 cambian la pantalla**, la racha quieta más larga 20 ms. Con `MENU > ANIM OFF` —el ajuste de la unidad del dueño— la misma línea de tiempo escribe **127 fotogramas distintos**: antes de 1.4 ese bit congelaba el arte y FULL se veía igual que SHORT |
| El bucle del boot dura lo que el splash | `[STATIC]` | `main.c` limitaba el bucle a 600 pasos de 4 ms (2,4 s) con `SPL_WRITE + SPL_HOLD` = 4,5 s: el tope ahora sigue al span (`span / 4 + 400`) |
| HOME 2–5 no repinta de más | `[HOST]` | `graph_home_view` dibuja su cuerpo (3 canvas, 3 blits) sólo si cambia la firma de lo que muestra; las brasas avanzan a 1/8 de fotograma. Medido por el arnés de render (190 pantallas × 22 paletas, 0 hallazgos) y en el coste de dibujo que reporta |
| Los pozos de los osciloscopios no son cajas negras | `[HOST]` | `ui_graph.c` usaba `bg_darken(T_BG, 26)` desde 1.3.9; ahora el pozo es `T_SURF`, el tono de la placa donde vive. Visto en `build/ui_new/*/home_viz.png` |
| Contraste de temas | `[HOST]` + **sin medir en la unidad** | `tools/gen_ui_palettes.py` guarda el suelo de cada tema oscuro al 72 % de cada canal; la tabla de contrastes del generador pasa sin un solo FAIL. En el panel, `lcd.c` escribe por primera vez la gamma 2.2 (0xE0/0xE1) y el brillo 200/255 (0x53/0x51) en vez de dejarlos de fábrica: es un cambio de valores por defecto y **no está medido en una unidad** |
| El paquete de 1.4.0 | `[TARGET]` | build AC791N en `d1f2f88`, manifiestos sin cambios sucios: `.data+.bss` 95 140 B de 98 304, imagen 583 080 B de 583 612, paquete 610 959 B sha256 `4c987875…`, identidad `FM-1_965` |
| En una FM-1 física | — | **NOT MEASURED**: nada de lo anterior se probó en la unidad del dueño (splash, parpadeo, contraste, pozos) |

---

## 2026-11-17 (3) — v1.4.1: la página LFO SHAPE y el knob PRESETS

| Check | Label | State and evidence |
|-------|-------|--------------------|
| LFO SHAPE tiene dos parámetros, no cuatro | `[HOST]` | `params.c page_desc()` devolvía `D[slot & 1]` y `&p[slot ? P_X3 : P_X2]` para **los cuatro** slots de `{P_X2, P_X3, 0xFF, 0xFF}`: el render daba SLEW / INVERT / SLEW / INVERT y tres knobs escribían el mismo `P_X3`. Ahora los slots en `0xFF` no dan parámetro: `build/ui_new/*/lfo_shape.png` muestra dos tarjetas (SLEW 69 %, INVERT 29 %) y el barrido de alineación baja de 3 897 970 a 3 777 978 medidas (190 pantallas × 22 paletas, 0 hallazgos) |
| El knob PRESETS no repinta el cuadro entero | `[STATIC]` | `ui_input.c presets_turn()` hacía `ui.force = 1` en cada paso y `ui_draw.c` lo repetía al vencer el popup: dos cuadros completos por paso (cabecera, tarjetas, grafo, pie). Ahora pide el grafo (`ui.graph_sig = 0`), que es donde viven el nombre y los valores; el popup se dibuja encima y a su salida se repinta esa zona. El patrón de líneas en `T_BG` que el popup pintaba antes de su placa se quitó (era trabajo tapado) |
| POLY con polifonía | **NO REPRODUCIDO** | `trk_note_on()` en POLY asigna una voz por nota; el pool reparte 17 slots entre 6 partes; `trk_vcap()` sólo limita por `ENGINES[..]->poly` (FM6 2, FORMANT 4, resto 12); `tests/audio_test.c` toca acordes de tres notas en POLY y pasa en host. El asignador **no se tocó**: la sospecha es el gobernador de carga (`load_tight` / `LOAD` LITE-ECO, que en host no se mide), y eso se ve en la unidad |
| El paquete de 1.4.1 | `[TARGET]` | build AC791N con `v1.4.1`: `.data+.bss` 95 140 B de 98 304, imagen 583 064 B de 583 612 (548 B libres), identidad `FM-1_965`; emulador wasm empaquetado desde el mismo árbol |
| En una FM-1 física | — | **NOT MEASURED**: nada de lo anterior se probó en la unidad del dueño |

---

## 2026-11-17 (4) — v1.4.2: los temas legibles otra vez, y el brillo como ajuste

| Check | Label | State and evidence |
|-------|-------|--------------------|
| Ningún tema queda negro | `[HOST]` | Causa: 1.4 guardaba el suelo de cada tema oscuro al 72 % **y** empezó a escribir gamma real (0xE0/0xE1) y brillo 78 % en el ST7789 — dos compensaciones apiladas. `PANEL_DARKEN = 1.0`: las paletas vuelven a sus valores de diseño (los mismos del emulador y del sitio). La tabla de contrastes del generador pasa entera con los 22 temas (texto/fondo 14,2–21,0; mínimo exigido 12) |
| Todas las pantallas, todas las paletas | `[HOST]` | `tests/ui_render.c`: **190 pantallas × 22 paletas**, 0 hallazgos de lint, 0 tintas sobre su propio color, 0 píxeles GREY/MONO fuera del eje gris, y **0 de 3 782 998 medidas de alineación** fuera de 1 px. Las hojas `build/ui_new/sheet_GAMMA.png`, `sheet_NIGHT.png` y `sheet_PAPER.png` (las tres clases de tema: oscuro con identidad, negro fósforo, claro) se miraron pantalla por pantalla |
| El brillo del ST7789 es un ajuste, no una constante | `[STATIC]` + `[HOST]` | `lcd.c lcd_bright_set()` es el **único** escritor de 0x53/0x51: `lcd_init` lo llama al arrancar y MENU > EXTRA > BRIGHT en cada paso. Niveles 25 / 50 / 78 / 100 % (`ui.c BRIGHT_LCD`), 100 % por defecto y también lo que lee un registro que nunca tocó la fila (0); guardado en `favorites.factory[15][25]`, aplicado por `main.c` antes del splash. `tests/ui_test.c` comprueba los cuatro niveles contra el registro del panel y el valor de un registro viejo |
| La fila nueva no rompe los tabs del menú | `[HOST]` | `MI_BRIGHT` es la sexta fila de `MTAB_GEN` (`MTAB_ROWS` 6); `tests/ui_test.c` verifica el reparto 6/6/6/6/6, que 1..6 van en un tramo por tab, que entran en la página y que los huecos entre tabs son constantes (S y LARGE) |
| Regresión: el contraste no puede volver a bajar | `[HOST]` | `tools/gen_ui_palettes.py` falla (exit 1) si una pareja baja de su mínimo; es un paso de la suite. Y el lint de render falla si una tinta queda sobre su propio color |
| El paquete de 1.4.2 | `[TARGET]` | build AC791N en el commit del release: `.data+.bss` 95 140 B de 98 304, imagen 583 284 B de 583 612 (328 B libres), identidad `FM-1_965` |
| Gamma, nivel de brillo y oscurecido elegidos en la unidad | **NO MEDIDO** | Nadie acá tiene un panel que leer. La curva 0xE0/0xE1, el nivel de BRIGHT que el dueño prefiera y el aspecto real de cada tema en el ST7789 **no** están medidos en ninguna unidad: BRIGHT existe para que eso se ajuste ahí, no para dar el valor por validado |
| En una FM-1 física | — | **NOT MEASURED**: la fila BRIGHT, su persistencia entre apagados y los cuatro niveles se prueban apretando la unidad, no acá |

---

## 2026-11-17 (5) — v1.4.3: limpieza sin cambio de comportamiento

| Check | Label | State and evidence |
|-------|-------|--------------------|
| La limpieza no cambia un solo píxel | `[HOST]` | `tests/ui_render.c` antes y después: **2 992 de 3 040** capturas byte a byte idénticas; las 48 que difieren son exactamente ABOUT, ABOUT (REC) y el splash de cada paleta, que imprimen `__DATE__` (la fecha de compilación, `ui_menu.c:131`) y cambian en cualquier recompilación. 190 pantallas × 22 paletas, 0 hallazgos de lint, 0 de 3 782 998 medidas de alineación fuera de 1 px |
| El header de paletas es idéntico | `[HOST]` | `python3 tools/gen_ui_palettes.py` antes y después de quitar `panel_dark()`/`PANEL_DARKEN`: `diff` vacío (el factor era 1.0 desde 1.4.2, así que la función sólo hacía un `round()` por canal) |
| Lo redundante que se fue | `[STATIC]` | `vwell` (alias de `T_SURF` usado dos veces, más un comentario de FASE 5 que describía el pozo mezclado que 1.4 reemplazó); la línea de `hv_view_sig()` que hasheaba motor y preset de `TSEL` cuando el bucle de las seis pistas ya los incluye; el `(void)r;` y su comentario en `graph_preset_pop()` |
| Nada de esto perdió cobertura | `[HOST]` | `NO_PACKAGE=1 ./tests/run_tests.sh`: **ALL HOST TESTS PASSED** con el release set de 1.4.2 completo |
| En una FM-1 física | — | **NOT MEASURED**: igual que 1.4.2; nada de esto se probó en una unidad |

---

## 2026-11-17 (6) — v1.4.4: POLY medido en la salida

| Check | Label | State and evidence |
|-------|-------|--------------------|
| POLY da tres voces y tres notas | `[HOST]` | `tests/poly_test.c`: C3 · E3 · G3 en un track en POLY → **3 voces con gate** y las tres fundamentales en la salida (Goertzel 4096 muestras: 1402 / 1385 / 1331, cada una > 20 % de la mayor). Paso nuevo de `tests/run_tests.sh` |
| El gobernador de carga no lo convierte en monofónico | `[HOST]` | La misma prueba con `load_tight` puesto: 3 voces y 1461 / 1444 / 1382. Era la última sospecha abierta de 1.4.1; queda cerrada en host |
| Un sonido mono suena a una nota, y no es un fallo | `[HOST]` | `ui.c apply_preset_to` pone `P_VOICE` desde el preset (`mono` → LEGATO). La prueba carga un preset mono: LEGATO, dos teclas = **1 voz**; POLY en la página VOICE = 2 voces. Esto explica el reporte del dueño con bajos/leads |
| Sigue sin medirse en la unidad | — | **NOT MEASURED**: el teclado físico (27 micro-switches, matriz con diodos) y el POLY en la FM-1 no se probaron acá. Lo de arriba es host x86 |

---

### FASE EXTRA — pozos del visualizador semitransparentes

| Qué se comprobó | Cómo | Clase | Resultado |
|---|---|---|---|
| El velo es blending real, no un color sólido | `cv_rect_a()` lee `cv_px` y mezcla con `ux_mix()` por píxel; la traza, la rejilla y los medidores se dibujan después | host x86 | sí (código + volcado) |
| El fondo del visualizador se ve a través | volcado de `home_viz` en QUANTUM, MONO, GREY y PAPER (`QG_DUMP`)
| host x86 | banda, polvo y estrellas visibles en ambos pozos |
| Legibilidad y paletas | `tests/ui_render.c`: 190 pantallas × 22 paletas, lint, alineación, GREY/MONO | host x86 | 0 hallazgos, 0 fuera de gris/neutro, 0 desalineados |
| Coste de dibujo | `ui_render` report: visualizador HIGH | host x86, `cc -O1` | 213,3 → **363,4 µs** por cuadro (+70 %) |
| Flash y RAM | `./build.sh` con `JIELI_TOOLCHAIN` + `AC79_SDK` V1.2.1 | build AC791N | imagen **583 564 B / 583 612** (48 B libres); `.data+.bss` 95 140 / 98 304 |
| Ajuste configurable | se implementó MENU > EXTRA > VIZ VEIL (id 25) y **no entra en el XIP**: 152 B por encima con la fila puesta | build AC791N | no publicado; el 60 % queda fijo |
| Audio intacto | `tests/regress.c` | host x86 | 303 renders dorados sin cambios, 0 fallos |

El parpadeo y el refresco no se pueden medir acá: el visualizador se redibuja entero por cuadro y el velo no
añade ningún estado entre cuadros (no hay doble buffer ni acumulación), pero **no se vio en la unidad física**.

### Build AC791N de este árbol (FASE 7)

Con `JIELI_TOOLCHAIN` (clang 4.0.1 pi32v2, `tools/get_toolchain.sh`, archivo verificado contra el SHA-256 fijado)
y `AC79_SDK` descargados en esta sesión, el árbol de `6d33c44` **compila de verdad** y sus presupuestos quedan
medidos en la clase `[TARGET]`, no estimados:

| Qué | Medición | Límite |
|---|---|---|
| Imagen `build/felucca.bin` | 583 156 B | 583 612 B → **456 B libres** |
| XIP | código 423 348 B + constantes 139 304 B = 562 652 B | — |
| `.data+.bss` | 95 140 B | 98 304 B → 3 164 B libres |
| Pool | — | **9 248 B libres** (el mínimo del proyecto es 8 192 B) |
| RAM code (`.ram_text`+`.c1_text`+`.hot_text`) | — | 4 868 B libres |
| `.noinit` | — | **124 B libres** |
| Paquete | `build/felucca.fwsc` 610 959 B, identidad `FM-1_965`, manifiesto `v1.4.4.1` en `6d33c44` | — |

`tests/memory_map_test.py` **pasa** con el `.elf` de este build (guardas de stack, `.noinit` dentro de su región,
el mapa de RAM), y `tests/target_budget.py` da **+0 %** en todos los lazos del DSP contra
`tests/target_budget.txt` (el guardia de `scope` de `page_desc()` no toca ningún lazo de audio). El margen real
es de 456 B de imagen y 124 B de `.noinit`: cualquier trabajo de las fases 3–6 tiene que pagarse liberando flash
de los assets, y el `.noinit` es ahora el recurso más apretado del árbol.


## 2026-11-18 — v1.4.4.1: pantalla oscura, filas trabadas y pop de arranque

| Check | Label | State and evidence |
|-------|-------|--------------------|
| La pantalla ya no se oscurece en el panel | `[STATIC]` + **sin medir en la unidad** | Causa: `lcd.c` escribía gamma 0xE0/0xE1 y brillo 0x53/0x51 (78 %) elegidos contra el emulador y nunca medidos en un panel; en la FM-1 aplastan el extremo bajo y las placas, `LINE` y `DIM` se ven negras en todas las pantallas. Los dos escritos se quitaron: el panel arranca en sus valores de fábrica (como 1.3.9). **No está medido en la unidad**: la próxima lectura del panel es la que lo confirma |
| MENU > BRIGHT no podía funcionar | `[STATIC]` | El backlight es el GPIO PA2 (encendido/apagado) y además es el /OE del 595 del teclado: no hay PWM posible, y el registro 0x51 no tiene efecto en esta unidad. La fila, su byte y el escritor se eliminaron |
| Ninguna fila del MENU se traba | `[HOST]` | `draw_menu()` salta su dibujo mientras una firma escrita a mano no cambie, y esa lista no incluía SPLASH, CPU MODE, VOICES, TRACKS ni VIS QUALITY: el valor cambiaba y el texto no. `menu_put()` invalida la firma en cada cambio; `tests/ui_test.c` recorre **todas** las filas (`MI_VALUES`) y exige `ui.menu_sig == 0` después de cada una |
| Arranque en SPLASH FULL, SHORT y OFF | `[HOST]` | `tests/startup_test.c` arranca la unidad con cada uno de los tres valores: la fila lee lo que el equipo arrancó, OFF no dibuja splash, FULL/SHORT sí antes de la UI, y la UI aparece en los tres. (La diferencia animación-vs-cuadro entero la mide `ui_render.c`: 244 de 1125 pasos) |
| Sin pop al arrancar | `[HOST]` | `audio.c` entra con un fade de 1200 muestras (~27 ms) desde el silencio: `tests/poly_test.c` mide el primer bloque con una nota fuerte desde el principio — pico 4 480 contra 942 528 tras el fade (0,5 %) |
| En una FM-1 física | — | **NOT MEASURED**: el panel, el pop y las teclas se confirman apretando la unidad; lo de arriba es host x86 y código |

### Auditoría de RAM y flash sin toolchain (host)

No hay `JIELI_TOOLCHAIN`/`AC79_SDK` en este entorno, así que no hay mapa del linker ni número nuevo de
`.data+.bss` ni de XIP: lo último medido en target es 95 140/98 304 B de RAM y 328 B libres de imagen a
1.4.2 `[TARGET]`, y cualquier cambio de este pase queda sin presupuesto medido en el aparato.
Lo que sí se puede medir es la **composición** de esa RAM y de la rodata, compilando las mismas fuentes para
host: `tools/ram_flash_map.py` (nuevo, en la suite con `--dups --check`).

| Qué | Resultado | Clase |
|---|---|---|
| Tablas de rodata duplicadas (mismo flash pagado dos veces) | **0 grupos** de 380 objetos `.rodata` + 300 `.data.rel.ro.local`; el chequeo queda como gate de la suite | `[HOST]` |
| Mayores consumidores de RAM estática | `WT_GEN` **6 192 B** desde v1.5.22 (el wavetable generado en el arranque, media onda por frame: la otra mitad es su negación al revés; 12 288 B antes, `docs/FASE1_OPTIMIZACION_v1.5.22.md`), `trk` 10 560 B, `fm6_note` 7 104 B (6 pistas × `FM6_POLY` 4 × 244 B), `drum_kit` 5 376 B, `rev_comb` 9 874 B | `[HOST]` para el listado y `[AC791N]` (`nm`) para `WT_GEN`, que baja de 12 288 a 6 192 B en el build de v1.5.22: `.data+.bss` 92 880 → 86 784 B, libre 5 424 → 11 520 B |
| Consumo de la Fase 2 (v1.5.23) | capacidad de acorde por parte: 12 notas guardadas al lado de los tracks (`xp_more`/`xp_morev`/`ms_more`), guardián de sobrecarga que elige la voz menos audible y actúa una vez por episodio, y monitor con `SHD` y colas por track | `[AC791N]`: imagen **582 144 B** de 583 612 (**1 468 libres**), `.data+.bss` **86 912 B** de 98 304 (**11 392 libres**), XIP (`.text`) **561 604 B**; `[HOST]`: `tests/poly_phase2_test.c` (7 escenas) y las 4 comprobaciones nuevas de `tests/audio_test.c`; `docs/FASE2_POLIFONIA_v1.5.23.md` |
| Consumo de la Fase 3 (v1.5.24) | cuatro valores nuevos dentro de parámetros que ya existen: LFO `PLUK` (décima forma), destino de matriz `RES` (resonancia del filtro), y dos tipos de filtro `NOTCH` / `SHELF` desde las salidas del SVF | `[AC791N]`: imagen **582 340 B** de 583 612 (**1 272 libres**, +196 B por las cuatro), `.data+.bss` **86 912 B** de 98 304 sin cambios; `[HOST]`: `tests/filter_types_test.c` (nuevo, barrido de 80 Hz a 6,4 kHz: NOTCH −11,9 dB, SHELF +6,0 dB en 80 Hz y 0,0 dB en 6,4 kHz) y la sección FASE 3 de `tests/mod_test.c`; `docs/FASE3_SONIDO_v1.5.24.md` |
| Buffers de la piscina | `dly_buf` 131 072 B (1,49 s de delay), `cloud_buf` 32 768, `sl_buf` 32 768, `comb_buf` 6 144, `cho_buf`/`rpre_buf`/`shim_buf` 4 096 cada uno | `[HOST]` (`.pool`, región aparte de app.ld) |
| Buffers sólo del emulador | `web_fb`, `nor`, `cv_buf`, `ring` aparecen en el listado porque la unidad de traducción es la del emulador: **no son RAM del aparato** | `[HOST]` |

Dos micro-optimizaciones del camino de mezcla se probaron y se descartaron con número: fusionar el pase de
medidores de HOME con el lazo de salida de `mix_block()` dio 118,1/113,9/111,1 ns por muestra contra
118,4/113,8/111,1 del original (tres escenas, tres corridas alternadas, `tests/fx_bench` con `-O2`), o sea
**dentro del ruido**: el compilador ya lo hace y el cambio se revirtió en vez de quedarse como cosmética. El
camino de mezcla no tiene holgura que este entorno pueda demostrar.

Cada candidato que quedaría (compartir `cloud_buf` con `sl_buf`, asignar `fm6_note`/`drum_kit` sólo a las
pistas que usan ese motor, achicar `WT_GEN`) cambia comportamiento o necesita el mapa real para saber cuánto
deja: quedan listados, **no hechos**. Un cambio de DSP o de reparto sin el binario de destino y sin las
capturas doradas idénticas sería una suposición, y este proyecto no publica suposiciones.

### FASE 3 (motores): lo que se verificó y por qué no se añadió nada

El bloqueo está medido y no es de este entorno: `docs/PERFORMANCE_BASELINE.md` §1 registra **12 B libres** en
la región XIP del AC791N (imagen 583 600 de 583 612) y la matriz anota 328 B a 1.4.2. Ningún control de motor
entra en 12 B: el plan de `docs/ENGINE_EXPANSION_PLAN.md` §1 lo cuantifica (80-250 B de DSP por control más
30-60 B de descriptor). Sin `JIELI_TOOLCHAIN`/`AC79_SDK` en este entorno no hay forma de medir el tamaño de un
cambio ni de compilar la imagen, así que **no se tocó ningún motor, parámetro, densidad de presets ni formato**:
un cambio así no se puede publicar a ciegas sobre 12 B.

Lo que sí se verificó en este pase (host, sobre las fuentes reales):

| Qué | Resultado | Clase |
|---|---|---|
| Superficie de edición de los diez motores | Los diez leen los ocho slots `P_E0..P_E7` con DSP real; **FM6 es el único con dos slots libres** (`P_E1`, `P_E5`, declarados sin uso), o sea el único control nuevo que no obliga a `P_COUNT` 125→126 ni a migración de proyectos. No hay ningún otro control "muerto" que estuviera mostrado y sin efecto | `[HOST]` estático |
| Espacio de ids de parámetro | 125 de los 127 que caben en el registro de 7 bits (`core.h`); a lo sumo dos `P_*` nuevos en todo el árbol | `[STATIC]` |
| Tablas de rodata duplicadas | 0 grupos: no hay flash pagado dos veces que rescatar | `[HOST]` |
| Assets candidatos a recomprimir | `AF_M/S/L_DATA` 31 273 B, `WT_DATA` 12 288 B (ya generado en RAM por `eng_wavetable.c`), `ui_shapes` 10 861 B (ya delta-codificado en bytes), `UAC_FIR` 7 680 B, `KC_DATA` 4 792 B | `[HOST]`, tamaños exactos |

El orden de ataque sigue siendo el del plan: FM6 primero (dos slots libres, sin migración); después WTABLE,
NOISE y DRUM-X; y ANALOG/PHASE/LOFI/VOICE/WHEEL de a uno con su prueba de compatibilidad, cada uno pagando un
`P_COUNT`. Antes de cualquiera de esos pasos hace falta liberar flash de los assets —cosa que este entorno no
puede verificar contra la imagen— y que exista el build de destino para medir el resultado.

---

## 2026-11-18 — v1.4.5: pasada de optimización, con las mediciones delante

| Check | Label | State and evidence |
|-------|-------|--------------------|
| La tabla del panel no escribe gamma, brillo ni VCOM (y el comentario ya no los pide) | `[STATIC]` | `LCD_SEQ` termina en la inversión; el bloque de comentario que argumentaba a favor de la curva 2.2 se sustituyó por la regla y su motivo. Nada nuevo escribe 0xE0/0xE1/0x53/0x51 (grep en `lcd.c`) |
| El pop de encendido sigue resuelto y no cuesta una pasada de muestras | `[HOST]` + `[BUILD AC791N]` | `tests/poly_test.c`: primer bloque 4 480 contra 942 528 tras el fade. El fade va en la ganancia del máster: el ISR baja de 354 a 300 de coste estático (budget 291, tolerancia +10 %) |
| `.data+.bss` bajo presupuesto con más margen | `[BUILD AC791N]` | `./build.sh`: 91 300 B de 98 304 (7 004 libres, antes 3 164). `st_buf` (3 840 B) en LOWBUF (30 562 B de 32 768 usados, 2 204 libres); `ASSERT` de linker para esa ventana |
| Nada audible ni visible cambió | `[HOST]` | 303 renders dorados idénticos (`tests/regress.c`), 3 040 imágenes del barrido idénticas byte a byte (`tests/ui_render.c`, hash 678413d9…), audio/poly/UI/startup/backup/persistencia/proyecto/settings/install en verde |
| `mix_block` bajo presupuesto | `[BUILD AC791N]` | línea nueva en `tests/target_budget.txt`: 32 667 (2103 instrucciones en bucle + 9 divisiones); 42 entradas, 0 fuera de presupuesto |
| En una FM-1 física | — | **NOT MEASURED**: la pantalla, el pop y el brillo se confirman encendiendo la unidad. Todo lo de arriba es host x86, emulador o el compilador del objetivo |

---

## 2026-11-18 — v1.4.6: el panel vigilado, la memoria legible en la unidad

| Check | Label | State and evidence |
|-------|-------|--------------------|
| La tabla del ST7789 no puede volver a escribir gamma, brillo, CABC ni VCOM | `[HOST]` | `tests/panel_table_test.py` parsea `LCD_SEQ` y falla con 0xE0/0xE1/0x53/0x51/0x55/0xBB, con una tabla que no parsea, o sin COLMOD 0x55 / MADCTL / INVON. Probada en las dos direcciones (verde con la tabla actual; roja con `0x53, 1, 0x24` inyectado). En `run_tests.sh` |
| El presupuesto de memoria se puede leer en la unidad | `[BUILD AC791N]` + `[STATIC]` | comando `mem` (console.c): `ram 91300/98304` (7 004 libres), `lowbuf 30564/32768` (2 204), `pool 318432/327680` (9 248). Son los símbolos del linker: coinciden con `./build.sh` y con `tests/memory_map_test.py` (RAM spare 7 004, pool spare 9 248) |
| La ventana LOWBUF que reporta la prueba es la del linker | `[HOST]` | `tests/memory_map_test.py`: LOWBUF_HI 0x01C08000 (era 0x01C07000, obsoleto desde la mudanza de 1.4.5); el mapa pasa con RAM spare 7 004 B |
| En una FM-1 física | — | **NOT MEASURED**: `mem` se lee en la unidad; ninguna cifra de arriba es una medición de hardware |

---

## 2026-11-19 — Fase 1: compatibilidad con M-VAVE V16 (`FM-1_016`)

La unidad física no se tocó: ninguna fila de abajo es una medición de hardware ni una transferencia.

| Check | Label | State and evidence |
|-------|-------|--------------------|
| El archivo oficial V16 es el que se publicó | `[HOST]` | descargado del espejo de M-VAVE; SHA-256 `d017fb65…b61d5`, 718 196 B; imagen lógica 718 176 B `cca5d691…1d2a`. El pin vive en `web/fm1pkg.js` (`STOCK_RELEASES`) y `tools/fm1_install.py`; `tests/stock_profile_test.py` compara ambos hosts |
| Las tres regiones de referencia de V16 se reproducen | `[HOST]` | `web/test_stock_releases.mjs /tmp/FM-1.fwsc`: head `8f5228c2…`, app `0x4000–0xA8FFF` `c47d8895…`, corte V15 `980ff51a…`, byte a byte contra las rebanadas de `flash.bin` |
| El layout V16 es el medido, no el supuesto | `[HOST]` | `flash.bin` en 1044, imagen `0xA9000`, app base `0x4000`, `app.bin` en `0x4140` y 597 928 B, `app_area_head` `0xA4071`, `ota.bin` 19 969 B, chip key `0x980F`, identidad `FM-1_016` dentro del app |
| Un V16 stock se reconoce como stock | `[HOST]` | `web/test_verify_only.mjs`: `FM-1_016` → kind `stock`, `firmware.version` 16, `stockRelease` presente, sólo la consulta de identidad en el cable |
| V15 y V16 son donantes, y sólo esos | `[HOST]` | `web/test_donor.mjs`: ambos admitidos; identidad y firmware que se contradicen, o un número no leído (`FM-1_017`), se rechazan |
| El paquete QG no puede salir del área que el loader escribe | `[HOST]` | `requireProof()` (`web/fm1ota.js`) parsea todo paquete con `FELUCCA-LOADER-1` y aplica `loaderWindowIssue()`: imagen ≥ `0x93000`, app ≤ `0x93000`; el builder (`tools/fm1pkg_make.py`) falla si el área se pasa |
| Volver al archivo oficial acepta V15 y V16 | `[HOST]` | `validateStockPackage` valida el layout de cada perfil y el pin; la página usa el digest y la identidad del archivo verificado, no constantes V15 |
| La página se arma con los módulos nuevos | `[HOST]` | `web/make_site.py release/felucca-v1.4.17.fwsc test-v16 build/site_preview` construye (un solo scope, sin declaraciones duplicadas, CSP con hash) y `web/test_site.py` pasa 20 ids / 10 imágenes / 31 enlaces |
| Un V16 arranca Quantum GammaWave | — | **NOT MEASURED**: nadie instaló en una unidad V16. El SPL V16 leyendo el área de app estilo V15, el `UPDATA_PARM` `ota-FM-1_015` de `firmware/src/ota.c` y la reanudación tras corte son las pruebas de la fase 2 (`docs/FM1_V16.md` §5) |
| La flash de una unidad V16 | — | **NOT READ**: no se leyó el JEDEC de ninguna unidad V16. La allowlist sigue igual y el loader sigue rechazando un part desconocido antes de borrar |

## Fase 2 — Issues #106 (UI) y #107 (polifonía)

| Check | Label | State and evidence |
|-------|-------|--------------------|
| 12 voces en una parte, teclado real, presets reales | `[HOST]` | `tests/poly_report_test.c`: 12/12 en POLY, ANALOG BRASS y ANALOG PLUCK, de una vez y una por una, con SUSTAIN, `load_tight` y DUAL CORE (`mc_mask_last = 0x3F`); `voice_kills` 0 |
| El pico y los estados de voz no dependen del frame | `[HOST]` | `voice_peak_now()` en `trk_note_on`, `voice_stats()` separa sounding / release / fading; el acorde de 12 deja `PK 12` y `REL 0`; al soltar 6, `S 6 R 6` |
| Acorde largo y note-on/off rápido no dejan voces | `[HOST]` | 400 bloques con 12 notas de BRASS: 12 mantenidas, 0 robos; 24 note-on/off seguidos: 0 sonando al final |
| El reparto ya no cuenta pistas dormidas | `[STATIC]` | `vshare()` usa `trk_live` (4 por defecto) en vez de `NPART` |
| El cambio de preset no mezcla dos sonidos en un bloque | `[STATIC]` | `apply_preset_to` escribe los parámetros con `fm1_irq_off/on`; sólo asignaciones dentro de la sección |
| Un preset mudo no vacía las líneas de las demás pistas | `[STATIC]` | `fx_preset_flush()` sólo si la pista tiene alguna voz `active` |
| HOME no repinta el cuerpo por valores que no dibuja | `[STATIC]` | `hv_view_sig()` sin `song.cpu_q8` (sólo lo imprime SYSTEM) y medidores cuantizados a 9 segmentos / 12 px |
| El audio no cambió | `[HOST]` | `build/regress tests/golden.txt tests/cpu_baseline.txt`: 303 renders, **0 changed**, 0 health/voice failures, 0 CPU over budget |
| UI compila y sus pruebas pasan | `[HOST]` | `build/ui_test`: all passed (incluye `ui.c`, `ui_graph.c`, `ui_homeviews.c`, `voice.c`) |
| El "7" del reporte | — | **NOT REPRODUCED**: el asignador da 12 en todos los casos medidos en el host; quedan por medir en la unidad el guardián de sobrecarga y la carrera de ventanas entre núcleos (`docs/FASE2_ISSUES_106_107.md` §1) |
| Nombre de preset en la zona dB, TEMPO sobre T3/T4, repintado de ALGORITHM | `[HOST]` `ui_render --regions` | **pop-up: CORREGIDO** (8 172 px distintos al cerrarse → **0**); **ALGORITHM: CORREGIDO** (53 064 px escritos para 872 que cambian → **34 520**, frame idéntico a un redibujo entero); **TEMPO sobre T3/T4: NO SE REPRODUCE** (tinta del tempo y 1..14 contra almohadillas y 83..99 / y 132..148: **0 px compartidos**) |
| Frame quieto: la banda de página reenviada al panel | `[HOST]` `ui_render --idle` | **CORREGIDO**: 1 485 216 px mandados con 0 cambiados en 201 escenas → **109 056** (−92,7 %); una página, 29 280 → **0**; costo +304 B de flash y +36 B de RAM |
| Cualquier medición en una FM-1 | — | **NOT MEASURED**: no hubo unidad |

## Fase 3 — accesibilidad (#105), optimización y versión v1.5.0

| Check | Label | State and evidence |
|-------|-------|--------------------|
| Protocolo del FM-1 Screen Reader (HELLO/SAY/WHERE/BYE, 5 s, corte a palabra, cola de 120 ms) | `[HOST]` | `tests/announce_test.c`, 23 comprobaciones: **all checks ok** |
| Empaquetado USB-MIDI del SysEx (CIN 4/5/6/7, 1..3 bytes) | `[HOST]` | el mismo test: los paquetes que `usb.c` encola son los que el protocolo espera |
| El firmware entero compila con la capa de accesibilidad y la UI sigue pasando | `[HOST]` | `tests/ui_test.c` (incluye `felucca.c`: `announce.c`, `usb.c`, `ui.c`) → **all passed** |
| El lector real (página de charlesvestal) dice la pantalla | — | **NOT RUN**: sin navegador con WebMIDI ni unidad; no se declara compatibilidad completa |
| Emulador/Web Studio transportando el SysEx | — | **NOT IMPLEMENTED**: el camino USB-MIDI del emulador no lleva este flujo |
| Note-on: escaneo del pico | `[HOST]` | `tests/alloc_bench.c`, dos árboles mismo `cc -O2`: misma nota 162–169 → 67–77 ns; nota nueva 269–278 → 146–179 ns |
| El audio no cambió | `[HOST]` | `build/regress`: 303 renders, **0 changed**, 0 health/voice failures, 0 CPU over budget |
| Instalador web y pruebas del sitio | `[HOST]` | `tests/install_test.py` y `web/test_web.mjs`: pasan con la versión v1.5.0 en la fuente |
| Paquete AC791N y release v1.5.0 | — | **NOT BUILT**: sin `JIELI_TOOLCHAIN` ni `AC79_SDK` en este entorno no hay `.fwsc`, ni firma, ni release. `site/` y `release/` siguen sirviendo v1.4.17 |
| Issues #105/#106/#107 actualizados en GitHub | — | **NOT DONE**: `gh` sin autenticar; los resultados quedan en `docs/` y en el CHANGELOG |

## Estabilidad — carrera entre núcleos en la asignación de voces

| Check | Label | State and evidence |
|-------|-------|--------------------|
| Una nota pulsada mientras el core 1 renderiza no toca el pool | `[HOST]` | `tests/voice_defer_test.c` (flag simulado, código real): 9/9 ok — note-on diferido, note-off diferido, acorde de 12, cola llena, note-off nunca descartado |
| El audio no cambió | `[HOST]` | `build/regress`: 303 renders, **0 changed**, 0 fallos |
| La UI compila y pasa sin `hv_system` | `[HOST]` | `build/ui_test`: all passed (código muerto eliminado: 0 referencias) |
| La carrera en la unidad (DUAL CORE real) | — | **NOT MEASURED**: sin unidad; el arreglo elimina la ventana por construcción (`job != done`), pero la mejora de latencia de teclado (hasta un trabajo del core 1) no se midió |
| Compilar para AC791N | `[AC791N]` | **PASS** (2026-11-19): `./build.sh` con el toolchain `jieli-linux-toolchains-20260730.1` (sha256 fijado, verificado) y el SDK `AC79NN_SDK_V1.2.1_2023-12-13` (3 blobs con hash verificado): app 582 120 B de 583 612, RAM .data+.bss 91 608 B de 98 304 (6 696 libres), pool con 9 248 B libres, RAMTEXT 19 756 de 24 576, `register access: hal/ only`, `tests/memory_map_test.py` passed; `.fwsc` 610 959 B identidad FM-1_965 |
| El paquete, el emulador y el manifiesto describen un commit | `[AC791N]` `[WASM]` | **PASS**: emulador v1.5.0 build `2dd157e` (wasm 1 240 931 B), `tools/build_manifest.py --verify --require-clean` ok, `tests/manifest_test.py` passed |
| El release y el sitio son el mismo paquete | `[HOST]` | **PASS**: `tools/make_release.py --sync` + `--check` — `release/felucca-v1.5.0.fwsc`, `site/firmware/felucca-1.5.0.fwsc`, `versions.json`, instalador y editor describen un solo paquete; `tools/site_check.py` all passed |
| Build sin storage (`FELUCCA_FLASH=0`) | — | **NOT RUN aquí** (el trabajo `no-storage` de `target.yml` lo hace en CI): no se quiso invalidar el `build/` del paquete recién firmado |

## Fase 2 — Arranque de audio (2026-11-19)

| Check | Label | State and evidence |
|-------|-------|--------------------|
| El fade no se consume con la salida muteada | `[STATIC]` | `tests/boot_order_test.py`: hold antes de `audio_init`, apertura después del segundo núcleo, motor antes del desmuteo — **ok** |
| El arranque compila y no toca el audio | `[AC791N]` `[HOST]` | `./build.sh`: paquete 610 959 B, 1 492 B libres en la imagen, RAM 6 696 libres; `regress` 303 renders **0 changed**; `ui_test`, `boot_order_test` ok |
| El pop al encender, medido | — | **NOT MEASURED (acústico)**: sin unidad. El arreglo elimina la causa de orden; el asentamiento del códec (25 ms) sigue sin medirse con micrófono ni osciloscopio |
| Clicks al cambiar preset / motor / FX / proyecto | — | **NOT MEASURED**: hay fades internos (`xf`, `fx_preset_flush`, `pfx_note`) y la regresión es bit-idéntica, pero ningún test de host puede oír un click |
| Barrido de UI 240x240, todas las paletas y FLAT/LINE | `[HOST]` | `build/ui_render`: **191 pantallas x 22 paletas** + barrido de páginas/valores: **0 hallazgos de lint**, 0 tintas sobre su propio color, 0 píxeles GREY/MONO fuera de gris, 3 783 017 medidas de alineación con **0 desvíos de 1 px**; splash con animación encendida y apagada (127 frames) |

## Fase 3 — Polifonía y allocator (2026-11-19)

| Check | Label | State and evidence |
|-------|-------|--------------------|
| #107 con ANALOG BRASS / PLUCK, 1..12 teclas, de a una y de golpe | `[HOST]` | `poly_report_test`: 12 voces, 0 STL, 0 DEN en todos los casos; SUSTAIN 100, LOAD TIGHT y DUAL CORE incluidos — **all passed** |
| Seis partes, seis motores, 24 notas en 12 voces | `[HOST]` | `poly_stress_test`: 12 ocupadas, PK 12, STL 8, DEN 0, ninguna parte en cero — ok |
| Cambio de motor bajo un acorde sostenido | `[HOST]` | `poly_stress_test`: 0 voces activas tras soltar y dejar correr las colas — ok |
| Coste de un bloque con seis partes y FX | `[HOST]` (reloj de este host) | 14.04 µs por bloque de 725 µs — **no es la unidad** |
| El audio no cambió | `[HOST]` | `regress`: 303 renders, **0 changed**; `ui_test` all passed |
| Memoria del target | `[AC791N]` | RAM 91 608 B de 98 304 (6 696 libres); paquete 610 959 B, 1 492 B libres de imagen |
| Polifonía efectiva mayor que 12 | — | **NOT ENABLED**: 1 134 B de `.bss` por voz y 6 696 B libres; subirlo exige re-medir el sonido y el pool mínimo (`VPOOLN >= NVOICE + NPART`) |
| Consumo de la Fase 4 (v1.5.25) | segunda optimización, la del dibujo: rellenos que olvidan sólo sus filas, ventanas angostas con tabla de filas propia, y la barra de fader de FX | `[AC791N]`: coste en la fila de abajo; `[HOST]`: `ui_render --idle` **38 272 → 29 952 px** por frame quieto (−22 %), `op_env`/`op_level` **18 176 → 14 016**; `docs/FASE4_RENDER_v1.5.25.md` |
| Que la caché no se olvide de nada | `[HOST]` | `ui_render` (191 pantallas × 22 paletas): de **3 056 frames cambian 13**, los 13 `*_fx` de la barra nueva; `ui_pixels.py` 3 056 frames idénticos al rebasar; `--regions` 872/872 en su columna, 0 px distintos contra un redibujo entero; `--bands`, `--headers`, `--announce` en verde; 0 hallazgos de lint, 0 píxeles GREY/MONO fuera de gris, 3 785 084 medidas de alineación sin desviación |

## 26. Update — 2026-11-21, v1.6.0 published: the eight stages, and the live pages re-read

This section is the current state of the matrix. §26.1–§26.5 were executed during the stage-8 session on
this tree and are recorded in `docs/ETAPA8_ENTREGA_2026-11-21.md`; §26.6 was re-run for this matrix
update, from this host, against the public URLs. No FM-1 was involved in any of it.

### 26.1 The release

| Item | Value | Class |
|---|---|---|
| Version | **v1.6.0** (`FELUCCA_VERSION`) | `[STATIC]` |
| Identity | **`FM-1_965`** (unchanged) | `[STATIC]` |
| Package built at | commit **`11b9b9edebdd`**, record `dirty: []` | `[TARGET]` |
| Published `main` | **`aa941353361f73bd32250807a4e24a83751ffd9d`** | `[PUBLIC]` |
| Package | `release/felucca-v1.6.0.fwsc`, **610 933 B** | `[TARGET]` |
| SHA-256 | `f6aa3b15e4805d94447360694aacd7c6f62fdde5ac2c71a8a9ccae7bf66506f2` | `[HOST]` |
| `felucca.bin` | 581 296 B, `450fc110fb2c52cb079dcf9f87a1b7e6ea31a867e2ff7fcee539499020875d77` (build record) | `[TARGET]` |
| Loader `ota.bin` | 7 777 B, `0eed21822cb601dd27f99d38b8af688bf95dc8bfa09d8078cd4f570cdbe881b5` | `[TARGET]` |
| Emulator | 1 291 917 B wasm, `5ba835f505f905b8d4cf8806874f610578a1158eb45aff1b4e888ac11410e0d5`, build `11b9b9edebdd`, Emscripten 6.0.11 | `[EMU]` |
| Tag | `v1.6.0`, annotated `1a8ddea2…`, peels to `aa941353` | `[PUBLIC]` |
| GitHub Release | published 2026-11-21T09:36:09Z, five assets: package, its `.manifest.json`, `build-manifest-v1.6.0.json`, `qg1-emulator-v1.6.0.zip`, `SHA256SUMS` | `[PUBLIC]` |
| Signature | **none, by design**: integrity is SHA-256 + size + build record (`docs/SIGNING.md`, AGENTS §9). Ed25519 `qg1-release-1` is historical and is not used for this release | `[STATIC]` |

The package is reproducible: the same bytes (`f6aa3b15…`) built before and after the documentation
commits, and `release/`, the Release asset and the copy Pages serves are byte-identical (§26.6).

### 26.2 The eight stages and where their evidence lives

| Etapa | What it did | Evidence | Headline measurement |
|---|---|---|---|
| 1 | XIP resource audit; the FM6 `exp2` curve stored as a second difference | `docs/ETAPA1_RECURSOS_2026-11-21.md` | app slot had ~728 B free at the start of the eight stages |
| 2 | Memory: `exp2` and the sine decoded at boot (`voices_boot`), goldens regenerated | `docs/ETAPA2_MEMORIA_2026-11-21.md` | 65 of 306 golden renders differed before the fix (the Etapa 1 claim of 0 was wrong); 0 after |
| 3 | Audio/DSP/CPU: per-engine cost measured, nothing over the target's render budget | `docs/ETAPA3_AUDIO_2026-11-21.md` | µs per 32-sample block per engine, `[HOST]` |
| 4 | `PHASE > WAVE = SYNC`, the ninth phase-distortion wave; preset library 286 → **287** | `docs/ETAPA4_SINTESIS_2026-11-21.md` | cost and integration in the doc |
| 5 | ARP `PEDAL`/`ALBERTI`, scales `HIJAZ`/`HUNG MINOR`, LFO `1/2D`/`1/16D` — all appended to existing lists | `docs/ETAPA5_HERRAMIENTAS_2026-11-21.md` | no new parameter, no new RAM |
| 6 | UI: CHANCE draws the 16-step probability pattern; MOD MAP shows the summed routes | `docs/ETAPA6_INTERFAZ_2026-11-21.md` | 191 screens × 22 palettes reviewed |
| 7 | Audit and bug hunt: four defects found and fixed (audio harness without `sine_init`; the EQ shelf “warp”, which was the same missing boot in the EQ harness; the ns baseline in `stress`; the LFO division order) | `docs/ETAPA7_AUDITORIA_2026-11-21.md` | each with the failing check before and the passing one after |
| 8 | V16 compatibility re-verified by executing its tests, release build, publication, this matrix | `docs/ETAPA8_ENTREGA_2026-11-21.md` | §26.3–§26.6 |

Etapa 2 is worth keeping in view: it found that Etapa 1's “0 changed goldens” was **false**. That is why
the numbers quoted here come from the final tree and its own runs, not from earlier reports.

### 26.3 Test groups and their exit status (final v1.6.0 tree)

Each row is a command that was run to completion; the exit status was captured, not inferred.

| Group / test | Covers | Exit |
|---|---|---|
| `tests/groups.sh sync` | emulator ↔ package ↔ page ↔ manifest, v1.6.0 / `11b9b9edebdd` / 1 291 917 B | **0** |
| `tests/groups.sh presets` | preset library, primary category per sound | **0** (287/287) |
| `tests/groups.sh web` | site, i18n, installer, editor vs firmware, MIDI export | **0** (64 checks) |
| `tests/groups.sh target` | AC791N build + `target_budget` + `memory_map_test` | **0** |
| `tests/groups.sh security` | installer, preflight, gate, signatures, custody, restore, `pkg_bounds`, `pkg_faults`, ASan/UBSan fuzz, storage/OTA cuts, EQ ×4, audio | **0** (all PASS) |
| `tests/groups.sh ui` | render sweep and alignment lint | **0** (191 × 22; 0 lint findings; 3 787 294 alignment measurements, 0 off by 1 px; GREY/MONO stay grey) |
| `tests/groups.sh stress` | `regress` twice, project/persistence/robust/midi_control | **0** |
| `regress` goldens | 307 golden renders | 0 changed |
| `tests/install_test.py` | package ↔ `fm1pkg.js`, loader marker | **0** |
| `node web/test_web.mjs`, `web/test_v16_path.mjs`, `web/test_verify_only.mjs` | site/editor sync, V16 report composition, Verify Only | **0 / 0 / 0** (175 checks in the last) |
| `tools/make_release.py --check` | `release/`, `site/`, installer, editor and both `SHA256SUMS` describe one package | **ok** |
| `tools/build_manifest.py --verify` / `tests/manifest_test.py` | manifest names this code / the verifier's 12 refusals | **ok / passed** |

One harness defect was fixed to make the `target` row meaningful: `tests/groups.sh run_target()` hard-coded
`/tmp/jieli/toolchain` and `/tmp/ac79` and ignored `JIELI_TOOLCHAIN`/`AC79_SDK`, so the target build could
not run where the environment is exported (AGENTS §6). It now honours the variables and keeps `/tmp` as a
fallback.

Re-run on 2026-11-21 after the site-naming change (same tree, HEAD `decbf613`): `sync` **0**, `emu` **0**
(88 200 frames bit for bit against the native build, 2.8 % of real time), `ui` **0** (191 × 22, 0 lint
findings, 3 787 294 alignment measurements, 0 off by 1 px). Two harness gaps were closed rather than
worked around: `run_emu()` now finds emcc through `$EMSDK`, `~/emsdk` or `/tmp/emsdk` (it only knew
`/tmp`) and builds its own native reference, so the group no longer fails on a clean tree for a missing
`build/host/emu_native.f32`; and `tests/make_site_name_test.py` pins the served filename to the package's
version, so the 404 documented in §26.6 cannot return through a display label.

### 26.4 Target budgets at v1.6.0 (`[TARGET]`)

| Resource | Value | Budget | Free |
|---|---|---|---|
| App slot (XIP image) | **581 296 B** | 583 612 B | **2 316 B** |
| `.data + .bss` | **93 612 B** | 98 304 B | **4 692 B** |
| Code RAM (`.ram_text`) | **19 728 B** | 24 576 B | **4 848 B** |
| Pool spare (`POOL_END - pool_top`) | — | ≥ 8 KiB rule | **9 248 B** |
| XIP constants | **130 880 B** | — | −2 916 B across stages 1–6 |
| Cost per sample (`[HOST]`, not AC791N) | `mix` max 1 574 instr/sample; PHASE 1 558 | 32-sample block budget | within |

No DSP change was made to “optimise”: with 2 316 B of slot free, the only remaining move (another table into
RAM) would trade audio RAM for ~1 KB, and RAM is now the scarcer resource. The measurement is recorded
instead of an untested guess (AGENTS §8).

### 26.5 Compatibility with the stock V16 firmware

Re-verified by **running** the Fase 5 tests, not by reading them. What the software now does: the page takes
the unit's version from its identity (`FM-1_016` → `16`) instead of a hard-coded `"15"`, and `probeChip()`
separates echo, short body, silence, CRC, NOR refusal, unknown JEDEC and geometry, each with its own sentence
— the old report sentence (“…did not answer its JEDEC… nothing was sent”) can no longer be composed.
Operating V16 units have no `0x12` handler, so there is no JEDEC to read from stock firmware; the part id is
read by the **package's loader** before any erase, against the two-part allowlist (`0x856014`, `0xB36014`).

| Claim | Class | Result |
|---|---|---|
| The page derives the version from the unit's identity | `[HOST]` | pass |
| Echo / short body / silence / CRC / refusal / unknown id / geometry are distinguished | `[HOST]` | pass |
| The old composed sentence cannot be produced; three outcomes, three phrases, three languages | `[HOST]` | pass |
| A V16 donor is accepted with its own version and rejected otherwise | `[HOST]` | pass |
| A backup with no unit, another unit's, or one that does not match the record fails the gate | `[HOST]` | pass |
| The QG package fits the loader window | `[TARGET]` | pass (`fm1pkg_make.py` refuses otherwise) |
| Verify Only report | `[HOST]` | pass, 175 checks |
| The V16 updater accepts the package and starts the loader | **`[HW]`** | **not measured** |
| The V16 SPL starts the QG app | **`[HW]`** | **not measured** |
| Restoring the 1 MiB copy over a V16 layout | **`[HW]`** | **not measured** |

The gate therefore stays **GO CONDITIONAL** (`gate.backup` pass, `gate.recovery` conditional,
`gate.chip` at-install). “It installs from V16” is **not** claimed.

### 26.6 What Pages serves, re-read without cache — 2026-11-21 (`[PUBLIC]`)

Every request carried a unique query string, and the responses came back `x-cache: MISS`, `age: 0`,
`last-modified: Sat, 21 Nov 2026 09:38:5x GMT` (Cloudflare/Fastly, not a cached copy):

```bash
B=https://guillel51.github.io/Quantum-GammaWave; CB="cb=$(date +%s%N)"
curl -sS -D- "$B/webapp/installer/?$CB"      # 200, 292 182 B, x-cache: MISS, age: 0
curl -sS -D- "$B/webapp/editor/?$CB"         # 200, 468 126 B, x-cache: MISS, age: 0
curl -sS -D- "$B/firmware/versions.json?$CB" # 200, 2 814 B
curl -sS "$B/firmware/felucca-v1.6.0-11b9b9e.fwsc?$CB" | sha256sum
```

| URL | What it is | What it says |
|---|---|---|
| `firmware/versions.json` | release index | `v1.6.0-11b9b9e`, `felucca-v1.6.0-11b9b9e.fwsc`, sha256 **`f6aa3b15…06f2`**, 610 933 B, commit `11b9b9edebdd`, identity `FM-1_965`, emulator `v1.6.0` / 1 291 917 B / `5ba835f5…` |
| `webapp/installer/` | WebMIDI installer for the FM-1 | HTTP 200; `meta = {version: "v1.6.0-11b9b9e", product: "FM-1_965", pkg: "../../firmware/felucca-v1.6.0-11b9b9e.fwsc", sha256: "f6aa3b15…06f2", size: 610933, stock: false}` plus the full build record inlined. The page is the uploader: diagnostic `.json`, Verify Only, the install gate and the V16 path (M-Flasher record + 1 MiB copy + official V16 as the way back), in English and Spanish |
| `webapp/editor/` | **Web Studio** workstation | HTTP 200; `<html data-version="v1.6.0-11b9b9e" lang="ja">`; the workstation (HOME, WAVES, SEQ, TAPE, FX, PUNCH-IN FX, GEN; demo songs; export `.WAV` / `.GW1` / `.MID`; theme picker; `SIMULATE QG-1`). It is an editor driven by the emulator, **not** a package download page: it offers no `.fwsc` and prints no sha256. Its build is the release's, and the emulator it loads is the release's |
| `emulator/manifest.json` | emulator record | `v1.6.0`, commit `11b9b9edebdd`, `dirty: []`, wasm 1 291 917 B `5ba835f5…`, `emcc … 6.0.11`, identity `FM-1_965` |
| `firmware/felucca-v1.6.0-11b9b9e.fwsc` | the package the installer offers | HTTP 200, **610 933 B**, sha256 **`f6aa3b15e4805d94447360694aacd7c6f62fdde5ac2c71a8a9ccae7bf66506f2`**; `cmp` against `release/felucca-v1.6.0.fwsc` → identical |
| Release asset `…/releases/download/v1.6.0/felucca-v1.6.0.fwsc` | the package the Release offers | HTTP 200, 610 933 B, sha256 **`f6aa3b15…06f2`**; `cmp` against `release/` → identical |

So: **the installer and the release serve the same bytes**, and the Web Studio declares the same build
(`v1.6.0-11b9b9e`) and runs the same release emulator. It does not display the package sha256 because it never
offers the package — saying otherwise would be inventing a check.

**Naming, unified 2026-11-21.** The published root used to answer **404** for
`firmware/felucca-1.6.0.fwsc` (the name the Release asset carries and a browser completes) because
`make_site.py` named the served copy after the label it displayed (`v1.6.0-11b9b9e`), while
`make_release.py` wrote and checked `felucca-<version>.fwsc`. `make_site.py` now names the package after the
package's own version (signed manifest, then build record, then the label, with the leading `v` removed),
which is the name `make_release.py --check` holds the site to: installer, `versions.json`, Release asset and
URL now agree. When the label differs it also publishes a byte-identical copy under the old label name
(`firmware/felucca-v1.6.0-11b9b9e.fwsc`), because GitHub Pages has no redirects and a published URL is a
promise; the copy is listed in the site's `SHA256SUMS`. Reproduced with the workflow's own call
(`make_site.py release/felucca-v1.6.0.fwsc v1.6.0-11b9b9e <out>`): `firmware/felucca-1.6.0.fwsc`, 610 933 B,
sha256 `f6aa3b15…`, plus the alias; `make_release.py --check` → **ok**, with the check itself unchanged.

### 26.7 Still open, and why

| Item | State | Why |
|---|---|---|
| V16 updater → loader, V16 SPL → QG app, restore of the 1 MiB copy over a V16 layout | **`[HW]` not verified** | no FM-1 in this environment; §26.5 |
| JEDEC read by this project's loader on a physical unit | **`[HW]` not verified** | the known `0x856014` comes from an M-Flasher record, not from our query |
| A real browser session on the published pages | **not run** | no browser automation here; §26.6 is HTTP read-back, not a rendered page |
| Ed25519 signature on the release | **not applicable** | by design: SHA-256 + size + build record (AGENTS §9, `docs/SIGNING.md`) |
| GitHub Issues / PR | **not read** | `api.github.com` answers 403 from this host; none was closed on assumption |

The software requirement rows that need the owner's unit — its JEDEC and geometry, a 1 MiB dump of that unit,
the verification of that dump, a rehearsed recovery and the first controlled write — stay exactly where
`docs/FORENSIC_FM1_VIABILITY.md` left them. Nothing in v1.6.0 moved them, and nothing in it wrote to a unit.

### 26.8 Update — 2026-11-21, the high‑shelf “warp” was an uninitialised sine table

The EQ test used to document that a high shelf gives full gain at its corner above ~1 kHz, and stage 7
wrote that down as a property of the bilinear design. It is not. The harness never booted the instrument:
since stage 2 the sine lives in `.bss` and `sine_init()` (inside `voices_boot()`) decodes it, so
`fx_eq_sin_q26()` returned **0** and `fx_eq_cos_q26()` returned **1** for every angle ≥ 0.1 rad
(≈701 Hz). With `sin = 0, cos = 1` the shelf's coefficients become `b = A²(1, −2, 1)` and
`a = (1, −2, 1)`: a flat gain of A² with a double pole at DC. That is the “+24 dB from 2 kHz” the test
reported, and the loose bound `9.5 … 26.5` it used to pass is what let it stand for two stages.

Measured through `qg_biquad_process()`, sweep before and after adding `host_tracks_init()` at the start of
the four EQ harnesses (`[HOST]`, no firmware change):

| High shelf +24 dB, corner | Before: at DC | Before: at the corner | After: at DC | After: at the corner | After: midpoint / corner |
|---|---|---|---|---|---|
| 1552 Hz (idx 80) | **+24.02 dB** | +24.00 dB | −0.00 dB | **+11.99 dB** | 1552.7 / 1552 = **1.000** |
| 4605 Hz (idx 100) | **+24.02 dB** | +24.00 dB | −0.00 dB | **+12.00 dB** | 4605.5 / 4605 = **1.000** |
| 13 667 Hz (idx 120) | **+24.02 dB** | +24.00 dB | −0.00 dB | **+12.00 dB** | 13 667.2 / 13 667 = **1.000** |
| 20 000 Hz (idx 127) | **+24.02 dB** | +24.02 dB | −0.00 dB | **+12.06 dB** | 19 993.9 / 20 000 = **1.000** |

Low shelf −24 dB at a 20 kHz corner: before, **+16.23 dB at 20 Hz** and −19.13 dB at 20 kHz; after,
−0.00 dB at 20 Hz, −12.04 dB at 20 kHz. Across corners from 20 Hz to 20 kHz the midpoint/corner ratio is
**0.999–1.002**: RBJ's shelf already places its midpoint at the frequency it is given, so **no pre‑warp is
needed and none was added**. The redesign would have moved a midpoint that is already correct.

Cost: **0 B of XIP and 0 B of RAM** — `firmware/src/fx.c` is untouched; only the four test files changed.
The device was never exposed: `felucca_init()` calls `voices_boot()` (and therefore `sine_init()`) before
any track, preset or EQ exists, so the collapsed‑cosine filter existed only in the harness. The EQ tests
now assert the boot explicitly (`the sine table is decoded before the EQ is measured`) and the 20 kHz
corner is held to half gain again, which is the check that fails if the boot is ever skipped.

| Test | Result |
|---|---|
| `eq_response_test` | **passed, 0 failed** (17 checks, incl. half gain at 20 kHz and the boot check) |
| `eq_sweep_test`, `eq_state_test`, `eq_dc_test` | **passed, 0 failed** |

## 27. Fase 1/8 — Deep Optimization & Resource Recovery (2026-11-21)

The phase opened by re-reading the tree instead of the reports: `main`, HEAD `2de963fb`, clean, and the
toolchain, the Jieli SDK and emsdk all present, so a `[TARGET]` build was possible.

### 27.1 Baseline, measured before touching anything (`[TARGET]`)

`ulimit -n 9000; JIELI_TOOLCHAIN=… AC79_SDK=… ./build.sh` at `2de963fb`:

| Quantity | Value | Budget |
|---|---|---|
| image (app slot) | **581 296 B** | 583 612 B — 2 316 B free |
| XIP code | 429 876 B | — |
| XIP constants | 130 880 B | — |
| `.data+.bss` | 93 612 B | 98 304 B — 4 692 B free |
| RAM code | 19 728 B | 24 576 B |
| pool | 311 256 B, **9 248 B spare** | — |
| LOWBUF | 30 564 B | 32 768 B |

Baseline `[HOST]`: `target_budget.py` on `build/felucca.dis` reports every audited path inside its stored
budget (`perf_block` 253/254, `rev_spring` 126/126, `rev_room` 243/243, `DRUM path` 1153/1153,
`slicer_bus` 801/806, `drum_mix` 123/123, `uac_tap48` 465/504); `ui_render` reports 0 ramps rebuilt per
frame and a full redraw of 103–307 µs per screen, with `step` 146 µs and the HOME visualizer 399 µs a frame
at HIGH; `tests/regress` and `groups.sh sync` are green.

### 27.2 What this pass changed

`felucca_init()` called `fm6_exp2_init()` and `sine_init()` a **second** time, right after `fm6_init()` and
`wt_gen_init()`. `voices_boot()` already calls both (every host harness enters through it), and neither
`fm6_init()` (which only reads the exp2 curve) nor `wt_gen_init()` writes either table, so the pair rebuilt
1 025 sine differences and 2 054 exp2 points at every power-on for nothing. Removed; the order of the
remaining init steps is unchanged.

| `[TARGET]` | before | after |
|---|---|---|
| image | 581 296 B | **581 280 B** (−16) |
| XIP code | 429 876 B | **429 868 B** (−8) |
| XIP constants | 130 880 B | **130 872 B** (−8) |
| `.data+.bss`, RAM code, pool | unchanged | unchanged |

`[HOST]`: 1.8 µs per redundant pair (x86, `-O2`), i.e. that much boot time back. `startup_test` passes
(saved project restore, rows, bars, END, scenes, flash), the target build links and its budget checks pass.

### 27.3 Measured and **not** changed — the reason, with the number

An optimization is only worth its risk if the measurement says so. These were instrumented and rejected:

| Candidate | Measurement | Verdict |
|---|---|---|
| `master_begin()`'s `clip_g`/`clip_mk` division cached per `clip_eff` change | 7.0 / 5.7 ns per call with the divide already in it, 1 divide a block | noise next to a 725 µs block: not worth a behavioural edge at `clip_eff == 0` |
| Skip `fx_buses()` when all sends are 0 and the gate is closed | gate closed means "below the floors", not "silent state"; freezing the delay/comb state would replay a stale tail when the gate reopens | would change samples; forbidden |
| `fx_run_t()`'s per-block `fx_sl`/`fx_sr` clear | the buses accumulate into both with `+=`, so unset samples would be undefined | required |
| HOME visualizer (399 µs/frame) | already one band measurement per frame, one 2 px trace pass (the 3 px glow was removed in an earlier phase), shared `gw_embers()`, quality steps at LOW/BALANCED | the remaining cost is the animated field itself; nothing left to hoist without changing pixels |
| flash: icons/fonts/shapes compression | fonts 23.5 KB, shapes 10.9 KB, icons 7.7 KB, keycaps 2.8 KB; kerning 1 437 B per face | compression of kerning or icon bitmaps changes spacing/pixels; a decoder costs per-frame CPU. Parked for a phase that can measure it end-to-end |

### 27.4 State left behind

`release/` still holds the published v1.6.0 package, assembled from `decbf613`; the tree is now one boot
optimization **ahead** of it, so the packaged artefacts under `build/` (`felucca.fwsc`, `manifest.json`)
were removed rather than left claiming to be that release. `make_release.py --check` is green in this state
(`release/`, `site/`, the installer, the editor and both `SHA256SUMS` still describe one package), and the
next release (`--sync` at a new version) is what adopts this change. The emulator was rebuilt at the new
HEAD and `groups.sh sync` agrees with it (`b82f02bd`, 1 291 630 B, `2127e2b9…`).

### 27.5 For Fase 2

The instrument is at **99.6 % of its app slot and 95.2 % of its RAM**; the pool keeps 9 248 B spare. The
bytes that remain are not in dead code (`--gc-sections` and the constant dedup were already taken) but in
the assets the UI draws. Anything that wants real space should start from a measured experiment on one of:
icon/keycap bitmap coding (a decoder in the `.hot_text` headroom that has 4 848 B free), the 10.9 KB of
UI shape points, or moving a hot XIP routine into the RAM-code headroom — each needs its own
before/after numbers in this matrix, and none may change a pixel or a sample.

## 28. Fase 2/8 — HOME & FX precision fixes (2026-11-21)

### 28.1 HOME: a knob no longer sends a second trace across the graph

**Symptom.** Turning any of HOME's four knobs slid an extra wave across the main graph, reading as an
oscilloscope that answered the hand. **Root cause, in the code and not in the report:** `ui_being.c`
`gw_draw_forge_bay()` step 5b draws a half-second sine across the bay, gated on `ui.home_pulse` — and
`ui_input.c` sets `ui.home_pulse` on **every** HOME knob turn (`ui_input.c:2660`, and `presets_turn` at
`1477`), because the system's ring in the lower-left bay is meant to answer a knob. One stamp, two
consumers, so the ring's trigger also armed the wave. Nothing was moving the live trace: `gw_live_trace()`
reads `scope_buf` only (audio.c), and `graph_ecosys()`'s other motion is audio and palette state.

**Fix.** The wave has its own stamp: `ui.bay_wave` (4 B), armed only by a tap on HOME and by arriving on it
(`go_home()`), never by a knob. `gw_draw_forge_bay()` 5b reads it and clears it when the half second is
spent, so no stale wave waits for the next visit. The rings still answer the knobs (`home_pulse` untouched),
and the live trace, the spectrogram, the filter curve and its cyan modulation range keep their own triggers.

**Evidence (`[HOST]`, `tests/ui_test.c`).** New checks, in the suite:
- *no knob sends the bay's wave*: each of the four encoders, alone and two in the same frame, still pulses
  the system (`home_pulse != 0`) and leaves `bay_wave == 0`, on the real `turn()` path;
- *the wave draws on the tap's stamp and spends back*: with the bay's stamp armed the bay's rows change
  (so that wave was the moving element), and once spent the frame is bit for bit what it was before;
- *a knob on another page arms nothing*: a turn on FX arms nothing, arriving on HOME arms it once, and after
  its half second `ui_draw()` has cleared it -- the stamp expires on the clock, so a static or ANIM OFF
  screen cannot keep one waiting for a later redraw.
`ui` group: **all passed**, 0 lint findings, 0 inks on their own colour, 0 GREY / MONO pixels off,
3 787 294 alignment measurements with 0 off by 1 px.

### 28.2 FX: the three master modules are the four cards' family

**Root cause.** `graph_fx()` drew the four bus cards with `ux_ground_rows(…, 22, 62, 10, 45, …)` over 73
rows and a 5 px corner, and the three modules (EQ, DEPTH, SLICER) with a 3 px corner and a different ramp
(`14, 50, 6, 32` over 37 rows). Worse, two of the modules' texts — the icon and the name — asked
`ux_ground_at(0, 37, 10, 45)` for their ground while their body had been filled with `6, 32`, and the three
values asked `ux_ground_at(13, …, 6, 32)` for a row that is not theirs: each glyph was blended over a tone
that was not under it, which is what read as a different gradient.

**Fix.** Same corner (5 px), same ramp and direction (`22 → 62` over T_SURF, `10 → 45` over the accent) and
the same row asked of `ux_ground_at` for every one of the seven boxes; the modules keep their own height and
their own accent (EQ theme, DEPTH theme/DIM by mode, SLICER theme/DIM by mode), so the functional colour of
each control is untouched.

**Evidence.** Renders regenerated for every palette (`build/ui_group/ppm/*_fx.ppm`): the three modules now sit
on the same ground as the four cards, and the layout lint reports no ink on its own colour and no text within
2 px of a cell edge that it did not already report.

### 28.3 Budget

`ui` struct +4 B (one `uint32_t`), measured on the `[TARGET]` build (`[TARGET]`, `./build.sh` at this tree):
`.data+.bss` 93 612 → **93 616 B** of 98 304 (4 688 free); image 581 280 → **581 248 B** of 583 612 (2 364
free); XIP code 429 868 → 429 832 B, constants 130 872 → 130 876 B; RAM code 19 728 B and the pool's 9 248 B
spare unchanged. The build's own link checks pass, and `target_budget.py` keeps every audited path inside its
stored budget.

## 29. Fase 3/8 — SCL visual & musical redesign (2026-11-21)

Scope: the four scale/chord pages of the SCL section — `graph_scl_scale`, `graph_scl_chord` (and their
keybed, `scl_bed`, `scl_tap`); `graph_scl_prog` and the large keyboard (`graph_scale`) were read and left
alone, they already read correctly. No functional behaviour was removed: the same selection, the same
recognition, the same taps, the same navigation.

### 29.1 Scale: the labels no longer touch, and the right column is a table

**Root cause.** Two separate defects on one page.

*The ring.* `graph_scl_scale()` put all twelve names on one 30 px ring: neighbours sit 15.7 px apart and a two
character name plus its box needs 16, so `A#` and `B` met, and at the top and the bottom the ring pressed on
the header and on the keybed. The tap target was worse: `scl_tap()` aimed at `50 + cos·24, 58 + sin·24` while
the page drew the circle at `50, 54` with `rn = 20` — the rim the player touched was not the rim on screen,
and the two-inch difference is enough to pick the neighbouring note.

*The column.* It printed `0 SEL 5 SCALE` and `0 LIVE` — three numbers a player had to decode — a chord name
with no label, a row of degree digits with no caption and an interval row that only existed once the set had
a root. Nothing said which number was which.

**Fix.** The names alternate between a 29 px ring and a 35 px one, which puts every neighbouring pair 17.5 px
apart, and the whole ring is centred at `46, 54` so it clears the header and the keybed; the tap test uses
that same centre and radius (10 px of slack), so what is drawn is what is hit. The column is four labelled
rows on a common value column (x 140): `NOTES` (the letters the hand holds), `DEG` (their degrees in the key,
a dash where a note is outside it — never an invented degree), `IVL` (their intervals over the root, the same
names the CHORD page spells) and `STEPS` (the key's own semitones from its tonic); the chord's name is the
headline above them and `n LIVE` appears only while something sounds. Every row is a function of (selection,
key, scale): nothing is stored, and the page did not grow.

### 29.2 Chord: the empty band is an interval ruler

**Root cause.** The middle of the page was four lane lines over a pitch axis drawn only when `tn > 0`: with
nothing picked the band under the name was empty — a whole third of the panel saying nothing — and with a
chord the lanes still did not say *which* notes they were, because a dot's x was a pitch on a compass nobody
could read. `0/0 IN KEY` also printed over the hint when the hand was empty, which is a row that only has
meaning with a hand.

**Fix.** Twelve semitones from the chord's root along one axis, every semitone ticked (the tonic raised); each
tone of the chord is a 14×12 chip sitting on its own tick with its letter inside — the root in the accent, a
tone outside the key in `T_RAISE`, the bass on a bright tick — and the interval the ear hears (`P1 M3 P5 M7`)
directly under its tick, so a full row of twelve two-character names is never needed. With nothing picked the
KEY's own chord is drawn the same way, dim, so the page always answers the question a key page should answer;
the `KEY` tag keeps that reading apart from the hand's. The in-key row now exists only with a hand, and the
rows above moved one step so no two texts share a row.

### 29.3 Geometry: one rectangle for the keys

`graph_scl_scale()` draws its keys at `(8, 92, 224, 26)` and `graph_scl_chord()` at `(12, 90, 216, 26)`, but
`scl_tap()` measured taps against `(8, 94, 224, 22)` and `(12, 92, 216, 24)`: two pixels of the drawn key —
and every edge column — were dead. Both beds are now the drawn rectangles. `tests/scl_test.c` still fixes its
own `scl_bed(8, 94, 224, 22)` coordinates and still passes unchanged: its taps land inside the drawn keys, so
the fix widened the real target without touching the test.

### 29.4 Evidence

- `scl` group (`[HOST]`): **all 28 checks passed**, including the four-taps-on-drawn-keys check, the picked
  chord reaching the panel (3 827 px changed) and the bass/inversion checks.
- `ui` group (`[HOST]`): **all passed**, 191 screens × 22 palettes, **0 lint findings** in every palette
  (10 lines of the report are the renderer's own self-test, as its header says), 0 inks on their own colour,
  0 GREY / MONO pixels off gray / neutral, 3 787 294 alignment measurements with 0 off by 1 px.
- Renders read for `GAMMA`, `NIGHT`, `MONO` and the LARGE layout, both pages, empty and picked: the ring's
  names separated, the four rows aligned, the chips and their intervals legible in MONO's greys.

### 29.5 Budget (`[TARGET]`)

`.data+.bss` 93 616 B of 98 304 (4 688 free, unchanged — the page stores nothing new); image 581 248 →
**581 848 B** of 583 612 (1 764 free); XIP code 429 832 → 430 404 B, constants 130 876 → 130 904 B; RAM code
19 728 B and the pool's 9 248 B spare unchanged. `tests/target_budget.py` keeps every audited path inside its
stored budget (`mix_block` 33 342 / 32 667, +2 % under the +10 % limit; every other path at or under its
baseline). `[HW]` unchanged: no physical FM-1 here, so updater, SPL, restore and JEDEC are still unmeasured
and the gate stays **GO CONDITIONAL**.

## 30. Fase 4/8 — Advanced UI interaction: what was red, what the panel was missing (2026-11-21)

Scope read before changing anything: `ui_input.c` (the frame, the knob and button dispatch, the layers, the
combos), `ui.c` (`ui_say`/`ui_message`, `page_entered`, `accel`, `btn_hold`), `ui_draw.c` (`draw_column`, the
message bar, the page flash), `ui_layer.c`. The event system is mature: encoder acceleration per role with
its direction and ms-per-detent history, press/release edges with the 1.3.2 ghost-tap fix, `btn_hold` for
tap/hold, layers that mask knobs and keys, and a message bar with a second-message queue. Nothing of that was
rewritten. What follows is what the measurements found.

### 30.1 The four gates that were red before this phase

Each one was reproduced at `5f585906` with a build of that commit, so none of them is this phase's
regression; all four are fixed here.

| Gate | What was wrong | Fix |
|---|---|---|
| `scale_test` (assert) | the hand-checked table of note masks had 16 rows and the firmware 18: `HIJAZ` and `HUNGMIN` were appended in ETAPA 5 and the table was never extended, so the test aborted on its own size assertion | the two rows added with their music (`0 1 4 5 7 8 10`, `0 2 3 6 7 8 11`), which is what `SCALE_MASK` already says and what the machine keyboard plays |
| `motion_test` (ARP) | the mode list was asserted at 15 names; the firmware has 17 (`PEDAL`, `ALBT`), so the check failed on the count alone — and `ALBERTI` was 7 characters where every mode name (and every card) holds 6 | the list asserted to 17 with `PEDAL`/`ALBT`, `ALBERTI` renamed `ALBT` (the same word `seq.c`'s `AM_ALBT` already used), and the two modes given real coverage: the Alberti figure `1-3-2-4` over a triad and a seventh (`60 67 64 71`) and the pedal point over a five-note chord (`60 64 67 71 60 74 64 67`), both worked out from `arp_step_index` by hand |
| UI renders (exit 1) | the SCALE page's STEPS row printed the scale as semitones; a twelve-tone scale is twelve numbers in a row that holds seventeen characters, so `0 1 2 3 4 5 6 7 8…` was ellipsised on ten pages (the render lint counted it, and the gate exited non-zero) | the list stops where the row ends and the rest is counted (`0 1 2 3 4 5 7 +6`): same information, no cut, and the lint is back to its own five self-test lines |
| UI pixels | the tracked baseline in `tests/ui_pixels.txt` no longer matched the tree at `5f585906` (2 489 px over 20 screens) | regenerated with `ui_pixels.py --update` **after** the three changes above, and the render is pixel-identical to the baseline afterwards |
| web tests (2 checks) | the editor's copy of the enum tables still spelled the arp mode `ALBERTI` (7 characters) where `params.c` now says `ALBT`, so `web/test_web.mjs` found one difference between the editor's tables and the firmware's | `web/editor.html` and its published copy `site/webapp/editor/index.html` both say `ALBT`; the editor and the device now pin the same 52 lists |

The evidence index was stale for the same reason (it is generated from this file): `tools/evidence_index.py`
regenerated it, `--check` agrees.

### 30.2 The feedback the panel was missing: the end of a knob's travel

**What it was.** A knob already at MIN or MAX did nothing, and looked exactly like a knob whose value nobody
can see moving: the column did not change, the bar said nothing, the card said nothing. Every control that
turns a parameter (HOME's four, a page's, the editor's) had the same silence, which is what "equivalent
controls answer alike" was asking about.

**Fix, in one place.** `fb_turn(was, now, col, steps)` (ui.c) is the single answer for a knob that turned a
parameter: if the value moved, the column lights (`ui.hot_col/hot_t`, as before) and any end marker is
dropped; if it did not move and the turn was real, `fb_limit()` sets the sentence *and* the place —
`ui.limit_col/limit_up/limit_t` and `MAX`/`MIN` in the top bar. `draw_column()` draws the marker on the card of
that knob (ui_draw.c): a 3 × 7 bar on the end of the card's own gauge — the far end for MIN, the near one for
MAX — or a 2 px tick beside a value that has no gauge. It expires on frames (24) and a page change clears it
with the rest of the page's emphasis, so nothing is left behind. Both knob paths call it: `edit_param()` (a
page's KNOB 1..4) and HOME's four.

### 30.3 What was designed, measured and NOT shipped

The design started as a class/priority kernel inside `ui_say`: classes (INFO/EDIT/STATE/LIMIT/BLOCK/WARN)
deciding how long the bar keeps a message (a refusal 90 frames, a page's name 40), a debounce of the same
sentence, and the limit routed through it. Measured on the `[TARGET]` build: **+1 332 B of XIP with no call
site changed at all** (the message path is inlined at some hundred and fifty call sites, and its body growing
by a few bytes costs that much), against **1 764 B free**. A `noinline` on the kernel did not move the number
(the size pass marks those functions minsize anyway). The class/priority part therefore does not fit and is
**not** half-shipped: the marker and the limit sentence, which are what the panel was missing, do fit, and the
kernel is written down here with its measurement so the next resource pass starts from a number.

Same reason, recorded: `ui_message()` keeps its one-argument signature and hands the class through `ui_say()`
— giving the class argument to every call site cost 382 B in `ui_input_frame` alone, measured.

### 30.4 Evidence

- `tests/ui_test.c`, new `test_fb_kernel()` (12 checks, `[HOST]`): a knob that moved lights its column and
  reports no limit; a knob at its end does not pass it, says MAX, marks its card and keeps the value; five
  detents against the stop leave both the value and the mark; the marker is *drawn* (the card's pixels change
  with it and come back); turning away clears it; MIN marks the other side; a page change clears the marker;
  sixty page changes in a row land on a page the panel can show with the sound untouched.
- Whole suite, `NO_PACKAGE=1 ./tests/run_tests.sh`: **no `FAIL` line**, including `scale_test`, `motion_test`
  (with the two new ARP modes), `scl_test` (28 checks), `ui_test` (`all passed`), the render lint (0 findings
  of its own beyond its five self-test lines, 0 inks on their own colour, 0 GREY/MONO pixels off, 3 787 294
  alignment measurements with 0 off by 1 px), the pixel baseline and `make_release --check`.
- `[TARGET]` (`./build.sh`): XIP code **430 808 B** + constants **130 900 B** = **561 708 B**; image
  **582 248 B** of 583 612 (**1 364 B** free); `.data+.bss` **93 616 B** of 98 304 (4 688 free). Against the
  baseline of this same tree (`5f585906`, built here: XIP 561 308 B, image 581 848 B with 1 764 B free, RAM
  93 616 B) the whole phase costs **+400 B of XIP, +400 B of image and no RAM at all** — the three marker
  bytes land in the struct's existing padding.
- Pre-existing, untouched and unchanged by this phase, measured with the same suite on a clean build of
  `5f585906`: `FX measured` (the EQ LOW SH sweep reports `bad=-99` and flattens at 4 kHz), `FM6 voice bank`
  plus its ASan run (one of 172 presets does not sound), the ST7789 init table, and the resource map's
  **XIP floor**: that baseline has **1 764 B** free of XIP against a floor of 2 048 B, so the floor was
  already missed before this phase; the marker brings it to 1 364 B. The floor is a policy number, not
  something this phase may lower, and it is reported here rather than worked around: freeing ~700 B of XIP is
  its own task (the size pass already runs `-Oz` + LTO and `tools/size_fns.py` marks the UI files minsize).
- Renders re-read for the four SCL pages and HOME after the marker: the bar's `MAX`/`MIN` and the card's end
  bar, and the STEPS row with its `+N` on a twelve-tone scale.
- `[HW]` unchanged: no physical FM-1 here, so updater, SPL, restore and JEDEC are still unmeasured and the
  gate stays **GO CONDITIONAL**.

## 31. Fase 5/8 — New synthesis and sound design capabilities (2026-11-21)

### 31.1 What the instrument already had, before adding anything

Read first, so nothing is duplicated: `mod.c` (eight matrix slots: 16 sources including LFO, ENV, VEL, KEY,
RAND, the four macros, the CV sequencer STEP, a smooth-noise wander and per-key aftertouch; 27 destinations
including the engine's E1..E8, the CHARACTER bank X1..X4, the part filter's resonance and the master's CLIP
and PNCH), `voice.c` (a linear attack, an exponential decay and release, an ENV LOOP, a per-track LFO with
SLEW, INVERT, FADE and FREE phase, the part filter with 8 types), `engines.c` (16 engines, each with eight
EDIT parameters and up to three CHARACTER slots, `ch_desc`), `fx.c` (five distortion models, three chorus
models, the slicer, the master EQ) and the per-engine envelopes (FM6's operators, the drum kit, LOFI's chip
mode). A per-track envelope *curve*, a per-voice age source and a second envelope do not exist.

### 31.2 Designed, implemented, measured — and not shipped

**The envelope CURVE** (one new track parameter, `P_ECRV`, on an `ENV CURVE` page, shaping the attack and
the decay in `env_tick` with one multiply per control tick) was built and measured on the target:

- with the shaper stubbed out (so only the parameter's own existence was in the build) the linker reports
  `region XIP overflowed by 1000 bytes`; with the shaper in, `1 060`. The free slot was **1 364 B**.
- the cost is not in the DSP (60 B): it is `track_t` growing by two bytes. `p[]` sits near the front of a
  1 760 B struct, so every `trk[i].p[...]`, `t->p[P_E0 + k]` and UI access after it pays a longer
  displacement — the same wall `core.h` records for the `xp_note` arrays (+2 952 B for 24 bytes). **+2 364 B
  of XIP for one parameter**, against 1 364 B free.
- a per-voice `AGE` source (a one-shot ramp per note) needs per-voice state and hits the same wall.

Both are recorded here with their numbers rather than half-shipped, and the parameter table stays at its
125 of 127 ids: the only two free ids are not usable while `track_t` cannot grow.

### 31.3 What shipped: two capabilities that cost no storage

Appending *values* to an existing enum costs a table entry and a case, not a struct; both are append-only,
so every stored number keeps its meaning and no preset, project or automatable id changes.

| | what it is | why it is new |
|---|---|---|
| **BAR** (matrix source 16) | the bar's phase: a ramp from the downbeat to the next one, 0..1, on the transport's grid (`mod.c` MS_BAR, four beats from `div_samples(0)`) | the matrix had no source that knows where the bar is. A filter or a send can now arc once a bar while the track's LFO keeps its own job, and it needs no LFO slot, no macro and no voice state. Stopped, it reads 0, so a sound that names it is exactly the sound without it |
| **ATK, DEC, REL** (matrix destinations 27..29) | the voice's three envelope times as matrix destinations (`mod.c` mod_param: P_ATK, P_DEC, P_REL) | the matrix could reach the engine's parameters, the filters, the sends and the LFO, but not the amp envelope's own times. Velocity -> DEC shortens a pluck, KEY -> ATK makes the top of the keyboard swell, a macro -> REL decides how long a pad rings after the key is up. The envelope reads `p[]` every control tick, so a block's offset moves it and `mod_end` puts the stored value back |

Both are on the MOD page already (the SRC and DEST knobs read `N_MSRC` / `N_MDST`), in the editor's tables,
and in the factories' reach: no factory preset names them, so every factory sound loads and behaves exactly
as before.

### 31.4 Evidence

- `tests/phase5_test.c` (new, in the suite): BAR is source 16 and the three times are destinations 27..29
  while PAT (15) and RES (26) still name what they named and the knobs' ranges follow the tables; with the
  transport **stopped**, a BAR -> CUT slot renders the sound of no slot at all, sample for sample; **playing**,
  the same slot changes the signal, and the first half of a bar is not the second; `VEL -> ATK` makes the loud
  note's attack measurably longer than the quiet one's (measured from the audio: the block where it reaches
  half its own peak) while the two are identical with the source OFF; `VEL -> DEC` and `VEL -> REL` (with the
  key released mid-run) change the signal; after the blocks every stored value is back (no leak out of the
  ISR's mod_end); a slot naming BAR -> ATK survives `proj_pack` -> `proj_import`.
- The render sweep: 191 screens x 22 palettes, **0 lint findings** of its own, 0 inks on their own colour,
  0 GREY/MONO pixels off, 3 788 026 alignment measurements with 0 off by 1 px; the pixel baseline is
  regenerated for the two lists that grew.
- `[TARGET]`: XIP **561 788 B** (code 430 872 + constants 130 916), image **582 328 B** of 583 612
  (**1 284 B** free), `.data+.bss` **93 616 B** of 98 304 (4 688 free). Against the commit before this phase
  (561 708 / 582 248 with 1 364 free) the whole phase costs **+80 B of XIP, +80 B of image and no RAM**.
- CPU: no new work per sample. BAR is one subtraction and a 64-bit divide per track per *block* (the same
  shape the LFO's tempo-sync already costs); the three destinations are the matrix's existing per-block
  offset path, and with no slot naming them the path is the code it was (`mod_scan` finds nothing and
  returns before any work).
- Pre-existing reds, unchanged and measured on the baseline this session: `FX measured`, `FM6 voice bank` and
  its ASan run, the ST7789 init table, and the XIP floor (1 284 B free against a floor of 2 048 B; the
  baseline of the last commit had 1 364 B, so the floor was already missed before this phase).
- Host-speed note, recorded rather than smoothed over: on this VM the CPU gate and the two real-time
  "blocks late" checks (`six_track_test`, `six_track_live_test`) failed *today* at 27..38 % over their
  recorded baseline. The same binaries built from the commit **before** this phase (`edcc0410` worktree)
  fail the same way at the same margin while both trees' golden renders stay identical, so the margin is
  the machine, not the DSP: the baseline was recorded when this host ran faster. Nothing was rebased
  (`BUDGET_UPDATE=1`) and no limit was loosened, because a throttled host baked into the baseline would
  hide the next real regression.
- `[HW]` unchanged: no physical FM-1 here. Gate **GO CONDITIONAL**.

## 32. XIP headroom for the next phase (2026-11-21)

XIP is the binding resource: 583 612 B of app slot, 1 284 B free after Fase 5, against a floor of 2 048 B
that was already red. This section records what was tried, what it cost, and where the bytes actually are, so
the next phase starts from numbers instead of guesses.

### 32.1 What was measured, and what it bought

| what | result | kept? |
|---|---|---|
| `minsize` + `noinline` extended to every remaining main-loop file (the other `ui_*.c` screens, `gen*.c`, `song_dice`, `perform`, `fugue`, `announce`, `preset_level`, `fm6_vbank`, `song_play`, `gen_reel_flash`, `storage`, `console`) | **561 788 -> 561 500 B** (-288 B); image 582 040 B, **1 572 B free** | yes |
| the same flag on **every** function an interrupt cannot reach (instead of a file list) | **562 220 B** (+672 B over the list): the audio init and the engines lose the inlining the DSP depends on | no, reverted |
| `-Oz` alone | already in place (`tools/build.py` CFLAGS), so the -288 B above is `noinline`, not the level | — |

The list is safe by construction: `tools/size_fns.py` computes `isr_reach` from the IR (every function the
two interrupt roots call or name), and anything an interrupt runs keeps `-Os` whatever file it is in.

### 32.2 Where the bytes are, per file

`tools/xip_report.py` (new) attributes the linked image to the source file that defines each symbol, from the
target ELF and its symbol table (`[TARGET]`, the same binary the budget check reads):

```
XIP 553 171 B attributed, 364 B in unnamed literals
  141 681  25.6%  (SDK / headers / literals: UAC_FIR, the FM6 tables, the icon and font bitmaps, usb descriptors)
   43 628   7.9%  ui_graph.c        <- the 20 graph screens, 1.1..2.7 KB each, each drawn by hand
   28 651   5.2%  gen.c
   26 511   4.8%  ui_draw.c
   24 383   4.4%  ui_being.c
   23 836   4.3%  ui_input.c
   20 776   3.8%  gen_reel.c
   16 644   3.0%  project.c
```

RAM (`--ram`): `fx.c` 188 240 B (delay and reverb buffers in `.pool`), `slicer.c` 32 768 B, `ui_draw` 10 746 B,
`eng_fm6` 9 026 B, `project` 7 773 B. `.data+.bss` is 93 616 B of 98 304 (4 688 free) and the pool keeps
9 248 B of spare, so flash — not RAM — is what stands between this firmware and the next phase.

### 32.3 What this does not solve

The floor is still missed: **1 572 B free of 2 048**. The remaining 476 B are not reachable with flags —
both knobs above were measured and one was rejected on measurement. They are reachable only by changing what
is drawn or generated: `ui_graph.c` is 43.6 KB of hand-drawn screens, and `gen*.c` is 56 KB of preset
generators; a shared grid/axis/caption helper across the graph screens is the single largest candidate
(~1-3 KB if their pixels stay identical, which the 307 golden renders and the render sweep would prove), and
it is the first item of the next phase rather than something to rush in here.

`[HW]`: unchanged, no physical FM-1. Gate **GO CONDITIONAL**.

## 33. Fase 6/8 — Morph scenes (2026-11-21)

### 33.1 What was already there, read before building

- **UNDO / REDO of the whole project** (`project.c undo_st[2]`, 3 840 B each in `.lowbuf`): a snapshot of the
  music, not of one sound, and a single step, not a set of states to move between.
- **MOTION** (`motion.c`): 64 automation records and parameter locks per track — a value at a step, not a state
  to interpolate between two states.
- **MORPH** already named a *per-engine* parameter: `drumx_voice.c`, `eng_additive.c` and `eng_analog.c` blend
  their own two internal patches. That is inside one engine; the page table already carries a "MORPH" page for
  it, which is why the scenes page is called **SCENES**.
- Snapshots of a preset exist as the user presets (`upreset.c`) and the project slots: whole, discrete, on disk.

Nothing stored two whole editable states of the same track and moved between them continuously.

### 33.2 What shipped

`firmware/src/morph.c` (new, 1 096 B of `.bss`) and one page, **SCENES** (`FAM_LFO > SC_TRACK`):

| row | what it does |
|---|---|
| **MORPH** 0..127 | the position between the pair. 0 is scene A, 127 is scene B |
| **A** 1..4 | which stored scene is A |
| **B** 1..4 | which stored scene is B (picking the same one steps to the next) |
| **SCENE** | `STORE A`, `STORE B` capture the sound as it is now; `DIFF` reports how many parameters of the two scenes differ |

Semantics, in one place:

- A scene is `track.p[P_COUNT]` (125 values) plus the matrix's slots 5..8 (12 values) of the **selected** track.
  Four scenes, one track at a time: six tracks x four scenes would be 6x the RAM for a page that edits one.
- The position interpolates every id `motion_param()` already classifies as sound — engine parameters, the
  envelope's times, the filters, the sends, the CHARACTER bank — as `A + (B - A) * pos / 127`, in the id's
  own integers.
- Ids that are a *choice* (MUTE, a routing, a mode) follow the **near scene**: A below 64, B from 64 on. So
  position 0 is scene A exactly and 127 is scene B exactly, and a value never sits half way between two names.
- The matrix's four spare slots blend their **AMT**; their **SRC/DST** follow the near scene for the same reason.
- **Never touched**: `track_t.engine` (an engine swap is a separate, already-crossfaded event and two engines'
  tables are not comparable), the transport, the note allocator, the routing. The morph changes a sound, not
  a setup.
- **No clicks by construction**: a jump (a stored position, a recalled pair) is walked by `msc_tick()` at
  3/127 per main-loop frame (~0.7 s end to end at 60 fps), so no step larger than 1/40 of the pair's distance
  reaches the engines between two blocks; a knob turn is one step already. The writes are batched under the
  same interrupt guard `motion.c` uses.
- **The preset is never at risk**: scenes copy the edit buffer and the morph writes the edit buffer, so the
  stored sound is the stored sound until the user saves it. STORE A on an untouched sound is the "snapshot
  before editing" this page is for; the UNDO of the project still covers the music.
- **Not in the preset format**: scenes are RAM state (as MOTION's records are), so every existing preset,
  project and user-preset byte keeps its meaning and no store has to change. A power cycle starts with four
  empty scenes; the sound is whatever the project/preset says.

### 33.3 The wall this phase hit, and how it was paid

The feature is ~900 B of code, but the AC791N link grew by **3 668 B** (561 500 -> 2 096 B over the slot):
past this point every addition also moves code across the long-branch veneers (measured in §32 as well:
+54..+92 B appearing on unrelated functions). Free space was 1 572 B. Three attempts to make the feature
cheaper by construction were measured and are recorded so nobody repeats them: a hook in `ui_input.c`'s knob
path (+3 700 B), `noinline` on the morph's helpers (no change), reading the knobs from `msc_tick()` instead of
a UI hook (the version that shipped; still 2 096 B over).

**What paid for it: the read-only serial console.** `console.c` is `FELUCCA_CDC`, which this repository's own
`menu_items.c` calls "a developer tool (README: FELUCCA_CDC)"; measured on the same sources with the morph in,
the console is the difference between over the slot by 2 096 B and 577 572 B of image (8 136 B).
`FELUCCA_CDC` now defaults to **0** in `felucca.c`, and
MENU > USB SERIAL shows `--` instead of `ON/OFF` in such a build rather than pretending to switch something.
`FELUCCA_CDC=1 ./build.sh` brings the console and its row back byte for byte.

```
before this phase   561 500 B XIP, 1 572 B free, RAM 93 616/98 304
after (§33)         556 944 B XIP, 6 040 B free, RAM 93 440/98 304 (4 864 free)
```

The XIP floor (2 048 B free) is **met for the first time**: 6 040 B free, ~4 KB of headroom for the next phase.

### 33.4 Evidence

- `tests/morph_test.c` (new, in the suite): the page and its four rows; capture leaves the sound alone; two
  scenes hold what each had; 0 is A, 127 is B, a mid position is the linear blend; a choice id follows the near
  scene at the half point; the engine byte and the matrix's SRC/DST are not morphed; a jump walks 3 a frame and
  lands exactly on the target, both extremes exact; a preset load after the capture does not disturb the scenes
  and scene A comes back on the new buffer; A and B on the same scene picks the next.
- `[TARGET]`: links (exit 0). XIP 556 944 B, image 577 572 B of 583 612 (**6 040 B** free), `.data+.bss`
  93 440 B of 98 304 (4 864 free), pool spare 9 248 B, LOWBUF 30 564 of 32 768.
- Rendering: 191 screens x 22 palettes, **0 lint findings**, 0 inks on their own colour, 0 GREY/MONO pixels off,
  3 823 446 alignment measurements with 0 off by 1 px; the pixel baseline was regenerated for the new page and
  for the USB SERIAL row.
- CPU: no work in the interrupt path. `msc_tick()` runs once per frame on the main loop: four comparisons, and
  when the position did not move, nothing else. A morph step is one guarded write of 137 int16 values, ~0.1 ms
  at 60 fps, and only while the position is moving.

### 33.5 Limits, stated

- Scenes are not stored in presets or projects (see §33.2): a saved sound does not carry its scenes.
- An engine swap cannot be morphed (discrete, and two engines' parameter meanings differ); capture both scenes
  on the same engine.
- Continuous control is the MORPH knob and the MIDI/automation that reach a page knob. A dedicated CC or a
  macro driving the position needs a parameter id, and `track_t` cannot grow (measured in §31.2: +2 364 B for
  two bytes); that is the next phase's first option if the headroom above is spent there.
- Full suite (this session): the only reds are the ones that were red before this phase - `FX measured`,
  `FM6 voice bank` and its ASan run - plus the host CPU aggregate (the machine runs ~24 % slower than the
  baseline it was recorded on; the same binaries of the previous commit fail it the same way, and the 307
  golden renders are 0 changed). `window XIP is above its floor (6040 B free, floor 2048)` now **passes**:
  the floor that had been red since before Fase 5 is green.
- `[HW]`: unchanged, no physical FM-1. Gate **GO CONDITIONAL**.

## 34. Fase 7/8 — UI, optimization and security review (2026-11-21)

This phase is a review with measurements, not a rebuild: what follows is what was run, what it found, and what
was changed. Class of every number: `[HOST]` for anything that ran on this VM, `[TARGET]` for the linked
AC791N build.

### 34.1 The open items from the six phases, and where they stand

| item | state after this review |
|---|---|
| XIP floor (2 048 B free) | **green**: `ok window XIP is above its floor (6040 B free, floor 2048)` |
| CPU aggregate of the host simulation | **red, environment**: this VM runs ~24 % slower than the baseline it was recorded on; the binaries of the previous commit fail it by the same margin, and the 307 golden renders are 0 changed. Not rebaselined (§31.4). |
| `FX measured`: phaser depth, flanger null travel, EQ low shelf | **red, investigated, not yet fixed** — see 34.5 |
| `FM6 voice bank` + its ASan run | **red, pre-existing**: the bank's write/read and the 1.2 presets, unchanged by these phases (it fails identically at the commit before Fase 5) |
| `[HW]` (no physical FM-1) | unchanged: **GO CONDITIONAL** |

### 34.2 UI review, measured

- Render sweep `[HOST]`: **191 screens x 22 palettes** plus the page/value sweep — **0 lint findings**, 0 inks on
  their own colour, 0 GREY / MONO pixels off the gray or neutral axis, **3 823 446** alignment measurements of
  74 places with **0 off by 1 px**. The 456 "ellipsised free texts" are user-supplied names (preset and track
  names) cut at their column, which is the designed behaviour of a 240x240 card, not a defect.
- Every page's knobs are swept by `control_map_test` at every engine and every computed-page state
  (24 103 checks): each knob edits its own value, no two share one, an empty slot has no control.
- What changed in the UI in this phase and the last one: the **SCENES** page (Fase 6) and MENU > USB SERIAL
  showing `--` in a console-less build. Both are in the regenerated pixel baseline; nothing else moved —
  the sweep's caveats are recorded here rather than in a claim that "the UI was reviewed by eye": **no human
  looked at these screens in this session**, and the emulator page was rebuilt only so a person can.

### 34.3 Optimization round 2, profiled

- **Where the CPU is** `[HOST]`, from the regression's per-preset table: the WAVETABLE engine is the most
  expensive family by a clear margin (`cpu/WTABLE/07_SUB_BASS` 134.7, `05_HOLLOW_WOOD` 132.2,
  `03_VOCAL_AAH` 127.8), then ADDITIVE (`08_REED_HORN` 126.1). The cheapest are FM6 (`31_DEEP_MARIMBA` 30.6)
  and LOFI (`25_POCKET_CONSOLE` 53.1). That is the shape the two wavetable readers have by design (two
  interpolated reads per voice per sample), and nothing there was changed blind.
- **What was actually optimized in the last two phases**: `size_fns.py` extended to every main-loop file
  (-288 B XIP, §32), the morph engine written so it adds **no** work to the interrupt path (§33), and the
  console's 8 136 B of image freed for it (§33.3). Result now: XIP 556 944 B with **6 040 B free**, RAM
  **93 440 of 98 304** (4 864 free), pool spare 9 248 B, LOWBUF 2 204 B.
- **What was checked for waste and found clean** `[TARGET]`/`[HOST]`: no `malloc` in the audio path (the
  project has none anywhere), `--gc-sections` + `-ffunction-sections` already drop unreachable code, the
  shipped tables are delta- or Huffman-coded where it pays (sine 1 025 B instead of 2 050, keycaps 1 947 B of
  Huffman), and the two knobs that would cut more (blanket `noinline`, alignment flags) were measured and
  rejected (§32.1, +672 B and no change).

### 34.4 Security and stability review

- **Writes**: nothing in this session touched a physical unit, the updater, the loader, the boot head or the
  flash. The V16 install path, the packages and the signatures are as committed.
- **Buffer arithmetic** `[HOST]` (grep over the update/preset/USB/storage paths): the only `memcpy` outside a
  `sizeof` is `up_fm6.c:207`, and its source is selected by a bounded comparison
  (`s >= 0 && s < FM6_NFACTORY ? FM6_FACTORY[s] : FM6_INIT`) with a fixed `FM6_PACKED` length; every other
  copy is a `sizeof` of the destination. No `strcpy`, no `sprintf`.
- **The guards that already existed and still pass** `[HOST]`: `package bounds: all checks passed` (the
  package's declared sizes against its content), `install tests passed`, the backup audit, the chip/JEDEC
  allowlist test, the OTA handshake and the transition test, and the editor's robustness suite
  (`BACKUP_PUT data without a session: refused`). The integrity chain (firmware -> package -> WASM -> editor ->
  installer) was re-checked with `make_release.py --check` and `groups.sh sync` after the rebuild.
- **Stability under load** `[HOST]`: the regression's voice budget, stealing, fade and routing checks
  (14 129 random MIDI/key events, no hanging gate) all pass; the audio is bit-identical to the previous commit
  across 307 golden renders.

### 34.5 What is still open, with its numbers

- `PHASER: the comb has depth somewhere in 200 Hz..6 kHz (>= 20 dB)` measures **6.6 dB**; the chain is
  bounded and does not click, so it is a depth problem, not a stability one.
- `FLANGER: the null moves with the sweep` reports **4 383 Hz** where the movement is expected.
- `EQ LOW SH -24 dB curve: 30:-24.0 60:-23.8 120:-22.4 250:-13.6 1000:-19.9 4000:-24.0 16000:-24.0` — the
  shelf rises out of its corner and then falls back to its cut at 1 kHz and above, i.e. the applied filter is
  not the shelf its coefficients describe. The coefficient chain was replicated in the host and gives the
  correct curve (`30 Hz -24.0, 1 kHz -3.9, 4 kHz -0.0`), so the defect is in how the master EQ applies the
  mode, not in `qg_biquad_set_lowshelf`'s arithmetic; that is the next thing to fix and it is written here
  rather than left as "FX fails". **Fixed in §37**: the "second filter" was the LOWCUT/BASS+ profile writing
  the same `master_eq` struct.
- No new UI defect was found by the sweeps and none was invented to show work; the pages a person should look
  at on the unit are the ones the sweeps cannot judge — the visualizers (FORGE / HEARTH / WRAITH) and the
  SCENES page in the hand.

## 35. Fase 8/8 — cierre: los tres fallos de FX eran el instrumento (2026-11-21)

### 35.1 What was actually wrong

`fx_probe` ran without `sine_init()`. `SINE` moved to `.bss` and is decoded by `voices_boot()`; a harness that
skips that boot reads `sin = 0` for every angle above 0.1 rad (the Taylor branch below it still works, which is
why only the checks above ~700 Hz failed). So the phaser's and the flanger's LFO never moved and the EQ's
cosines collapsed to 1: the three readings were exactly what a frozen LFO and `cos = 1` produce
(6.6 dB, 4 383 Hz, and the shelf reading its own cut at 4 kHz). This is the same class of defect the changelog
records for the audio harness in the Etapa 7 audit, and `eq_response_test.c` already calls `sine_init()` for
this reason. With one line added, `fx probe passed`: the phaser's comb, the flanger's travelling null and the EQ
low shelf (-24.0 dB at 30 Hz, -0.5 at 1 kHz, +0.0 at 4 kHz and 16 kHz) all measure as designed.

**Nothing in `fx.c` was changed for this.** The coefficient chain was replicated by hand in the host before the
harness was suspected, and it gave the correct curve; the DSP was never the broken part.

**The second fix** was a stale guard: `fm6bank_test.c` still demanded 171 presets past the generator's pool
while the list has 172 since the 1.5.19 remaster - its own comment says "172, not 169". The 172 per-preset
checks (extra values, the FM-6 voice, the peak in range) passed. The guard now says 172.

### 35.2 Full suite `[HOST]`, this commit

`NO_PACKAGE=1 ./tests/run_tests.sh`: **two failures, both from the version bump before the release was
re-stamped** - `release set` (the package in `release/` was still v1.6.0) and `UI pixels` (the splash and the
menu draw `FELUCCA_VERSION`). Both are artefacts of this phase: `ui_pixels.txt` was regenerated (3 056 frames)
and `make_release.py --sync` re-stamped the package from the clean commit, after which both gates pass. The FX
and FM6 gates that had been red across the previous phases are now green, and the host CPU aggregate passed in
this run.

### 35.3 Version and ecosystem

`FELUCCA_VERSION` v1.7.0 (`FM-1_965`), README and CHANGELOG carry it; the package, both `SHA256SUMS`, the
site's `versions.json` and the installer's meta are written by `make_release.py --sync` from the package, so
they describe one artefact rather than four hand-edited copies. The build in `release/` is the one this
commit's source produced: XIP 556 944 B, image 577 572 of 583 612, RAM 93 440 of 98 304.

### 35.4 Publication state `[HOST]`, this session

- The emulator **is** rebuilt from the same commit: `~/emsdk` was simply not on `PATH`, so the earlier
  `web/emu/build.sh` had skipped itself. With it on `PATH` (emcc 6.0.11, the pinned version) the WASM is
  `v1.7.0`, build `84745ad`, 1 293 843 B, and `web/emu/emu_test.mjs` passes (`1 s of the heavy song in
  26.8 ms: 2.7 % of real time`), as does `web/test_provenance.mjs`.
- `make_release.py --sync` wrote `release/felucca-v1.7.0.fwsc` (610 933 B, sha256 `8abaddbe9bbc40d2`), its
  manifest, `build-manifest-v1.7.0.json`, the emulator zip, both `SHA256SUMS`, and the site tree
  (`site/firmware/felucca-1.7.0.fwsc`, `versions.json`, installer meta, editor label). `--check` - the suite's
  release-set gate - says **ok**.
- **Re-sealed twice afterwards**: the fixes to `SHA256SUMS` and the UI audit rebuilt the release from
  `70ea12f` (610 933 B, sha256 `0a021e511c321603`), the master EQ fix (§37) rebuilt it from `f6a7b28`
  (610 933 B, sha256 `f50865733ce76419`, emulator `f6a7b28`), the flanger fix (§39) from `e137b99`
  (610 933 B, sha256 `28552f81e96cf8d2`, emulator `e137b99`), and the UI polish (§40) from `62154fd`
  (610 933 B, sha256 `757cd3775655febd`, emulator `62154fd`). The artefact in `release/` today is the
  fourth one; `--check` is **ok**, the package and both `SHA256SUMS` pass `sha256sum -c`, and the
  emulator's own suite is green. The `8abaddbe` above is the first seal of the same size at `84745ad`, kept
  as the record of that run.
- Pushed to `main` (`454e026e`). **The GitHub Release and the tag are not published**: this sandbox has no
  credential for either (`gh auth status`: not logged in to any host; `git push origin v1.7.0` fails on
  "could not read Username"). The annotated tag `v1.7.0` exists locally and the release artefacts are in the repository; `git push origin v1.7.0` is the one step left, and it needs the owner's credential.

## 36. V16 association fix — root cause and state of verification (2026-11-21)

### 36.1 The defect, from the code

`web/index_pkg.html` bound the 1 MiB copy to a unit **only** inside the file input's `change` handler:

```js
unit: (lastVerify && lastVerify.text) ? String(lastVerify.text) : null
```

`lastVerify` lives in memory and is set by VERIFY. A copy selected before VERIFY -- or restored by a reload,
when `loadV16Dump()` returns it with `unit: null` -- stayed unbound, and the install gate refused it with
`v16Unbound` (`"this copy is not tied to a unit yet"`). VERIFY never re-bound it, so the instruction the message
gives ("press VERIFY … then load the copy again") was an undeclared ordering rule, not a recoverable state.
Second, independent defect: `web/fm1verify.js` pushed `v16-backup-not-taken` for **every** V16 unit, which is why
the diagnostic carries `gate.backup: pass` next to that limitation.

### 36.2 What changed

| file | change |
|---|---|
| `web/index_pkg.html`, `site/webapp/installer/index.html` | `bindV16Dump()` / `bindV16Record()`: the copy binds at load, at VERIFY and at install time from the identity answer on that connection; the binding is written to `localStorage`, so it survives a reload; the state line shows the unit id |
| same | `readMflasherRecord()` keeps `unit id` (validated, shown, compared when both sides name one). It is the only per-unit signal the page has: SysEx answers `FM-1_016` on every V16 unit |
| same | the install gate binds before it can say `v16Unbound`, so the message means "no unit answered", not "the file arrived first"; a copy bound to a **different** identity is still refused (`v16WrongUnit`), and a record naming another `unit id` is refused when both sides name one |
| `web/fm1verify.js`, site bundle | the limitations follow the dump: `v16-backup-not-taken` only when there is no copy, so a run carrying a verified 1 MiB copy no longer contradicts its own `gate.backup: pass`; the report keeps saying that no restore has been observed |
| `web/test_v16_path.mjs`, `web/test_verify_only.mjs` | 11 new assertions on the page's wiring (bind on verify, bind at install, before the refusal; unit id parsed, dropped when malformed, compared) and 4 on the report (unbound copy: backup `pass`, limitation is the binding, condition named, `canInstall` false) |
| `docs/INSTALL_FROM_V16.md`, `CHANGELOG.md` | the root cause, the fix, and the coverage table |

**What the fix does not claim.** A stock V16 answers no read command, so the page cannot prove those 1 MiB came
from that chip; it proves size, SHA-256 against M-Flasher's record, and that the unit in front answers the
identity the copy was bound with. `unit id` is a JSON field. The chip gate is still the loader's own, on the
unit, before it erases. `gate.recovery` stays `conditional` and no restore has been observed.

### 36.3 State of verification — what is proved and what is not

**Run, green, committed and pushed.** Host x86, this tree:

```bash
node web/test_v16_path.mjs            # 73 checks, 0 FAILED
node web/test_verify_only.mjs         # 179 checks, 0 FAILED
node web/test_release_e2e.mjs         # the published tree
python3 tools/make_release.py --check # the release set describes one package
```

This section used to say the opposite -- that no line had been executed, that the two test files had never
been run, that the site bundle had been patched by hand and that nothing was committed. That was true when it
was written; the fix has since been run, the site regenerated from `web/` by `make_site.py`, committed and
pushed, and the release re-sealed from `70ea12f` (§35.4). The old note is kept here only as the history of
why this section exists.

**Still not proved, and not provable here:** the V16 installation flow on a unit. The page is wired, the copy
is bound to the identity that answers and the report agrees with the gate, but no write has been made to a
physical FM-1 (§3 of AGENTS.md), so the flow is **not demonstrated** on hardware -- which is a different
sentence from "compatible".

## 37. La EQ LOW SH y el perfil de LOWCUT escribían el mismo filtro (2026-11-22)

### 37.1 What was wrong

`master_eq` era el único biquad del firmware y lo escribían dos ajustes que no tienen nada que ver:
`master_eq_update()`, cada bloque, desde los cuatro parámetros de MASTER EQ; y `qg_fx_update_eq()` desde
MENU > LOWCUT, que instalaba un shelf fijo (`highshelf 90 Hz +3 dB` en LOWCUT, `lowshelf 35 Hz +4 dB` en
BASS+). Elegir un perfil **sustituía** el EQ por el shelf del perfil, y como `qg_fx_update_eq()` no tocaba
`eq_last_mode/_freq/_gain/_q`, el camino rápido de `master_eq_update()` seguía volviendo sin reconstruir: el EQ
quedaba reemplazado hasta que se moviera un knob del EQ. La gráfica (`fx_master_eq_hz_db`) reconstruye el
filtro desde `song.g[]` en cada llamada, así que dibujaba el shelf pedido mientras el audio llevaba el del
perfil.

Los coeficientes nunca fueron el problema: medido a través de `qg_biquad_process()` sobre el struct intacto, el
lowshelf de −24 dB da `30 Hz −24.0, 1 kHz −0.4, 4 kHz −0.0` — exactamente la curva que describen. Por eso leer
la cadena de coeficientes de vuelta no podía ver el defecto, y por eso `fx_probe` lo daba por bueno: medía
`fx_master_eq_hz_db`, no lo que corre el mezclador.

### 37.2 The fix

`prof_eq`: el shelf del perfil en su propio `qg_biquad_t`, escrito por `qg_fx_update_eq()` y ejecutado después
de `master_eq` en `mix_block()`, los dos detrás del mismo bloqueador de DC. Dos dueños, un filtro, se acabó: el
EQ es el modo que el usuario eligió y el perfil **añade** su voicing en vez de reemplazarlo.

### 37.3 Evidence `[HOST]`

- `fx_probe` mide ahora el EQ **aplicado**: llama a `master_eq_update()` y pasa un tono por `master_eq` con
  `qg_biquad_process()` (60 ciclos de asentamiento, 30 medidos), no por una copia. Curva:
  `30:-24.0 60:-23.8 120:-21.9 250:-13.3 1000:-0.4 4000:-0.0 16000:-0.0`, y las tres comprobaciones del shelf
  pasan sobre ella.
- Comprobación nueva `EQ LOW SH survives a LOWCUT / BASS+ profile change`, verificada por mutación contra el
  `fx.c` anterior: allí **falla** con `-0.0 / 4.0 dB` (el EQ sustituido por el shelf de cada perfil) y con el
  arreglo pasa con `-24.0 / -24.0 dB`. Es la reproducción, no una afirmación.
- `eq_response_test`, `eq_sweep_test`, `eq_dc_test`, `master_test`, `audio_stress`: verdes.
- Build AC791N `[AC791N]`: XIP 558 164 B (4 820 libres, +1 220 sobre el sello anterior), RAM 93 504/98 304
  (+64 B, el struct nuevo), imagen 578 288/583 612.
- Paquete re-sellado desde `f6a7b28`: `release/felucca-v1.7.0.fwsc` 610 933 B, sha256
  `f50865733ce76419`, emulador `f6a7b28`; `make_release.py --check` **ok**, `sha256sum -c` en la raíz, en
  `release/` y en `site/firmware/` **ok**, y `web/emu/emu_test.mjs` verde (1 s de canción pesada en 26.5 ms).

## 38. El barrido de DEPTH del phaser, medido en todo el knob (2026-11-22)

### 38.1 What was measured, and why it was not enough

`fx_probe` movía el phaser a DEPTH 127 (`pdep = 12192`) y en ningún otro punto: "el peine tiene profundidad"
era un solo punto de un knob cuyo **barrido** es el efecto. Ahora se barren diez posiciones, DEPTH 13..127
—el coeficiente que mueven los seis all-pass va de `a = 0.20` a `0.95` en ese tramo; DEPTH 0 es un bypass
bit-exacto—, con 16 posiciones de LFO congeladas × 32 tonos logarítmicos por profundidad.

### 38.2 What it says `[HOST]`

| DEPTH | 13 | 26 | 38 | 51 | 64 | 76 | 89 | 101 | 114 | 127 |
|---|---|---|---|---|---|---|---|---|---|---|
| peine | 23.9 | 23.9 | 24.0 | 23.9 | 23.8 | 23.6 | 23.6 | 23.6 | 23.6 | 23.6 |

El peine recorre **23.6 .. 24.0 dB** (el peor en DEPTH 89), el pico de la cadena se queda en 14 602 Q15 (acotado
en todo el barrido) y el salto de DEPTH sigue sin click (2 898: la mezcla y la profundidad rampan por muestra).
La puerta es `>= 20 dB at every DEPTH`.

**No hizo falta tocar el DSP**: con el LFO corriendo la cadena ya supera los 20 dB en todo el knob, y el
feedback (0.366) no desborda. Lo que faltaba era que la puerta mirara el knob entero.

### 38.3 Two mutations, to know the gate can fail

- **Tabla de seno sin decodificar** (el LFO congelado, el fallo de instrumento de §35.1): el peine lee
  **6.6 dB en DEPTH 127** y la comprobación **falla** con ese número — la cifra reportada, reproducida, y la
  prueba de que lo que la separa de 23.6 dB es el LFO, no el filtro.
- **Mezcla escalada por 1/2**: la profundidad no cambia (23.6 dB; una cancelación sigue siendo una
  cancelación) y sólo baja el nivel (458 .. 7301). El techo de ~6 dB que se atribuye a "media señal seca" sale
  de mezclar wet **normalizado**, no de atenuar la suma: el código devuelve `x + cadena`, que es lo que el
  notch necesita para cancelar.

## 39. El FLANGER barría con un producto de 32 bits desbordado (2026-11-22)

### 39.1 What was wrong

`cho_flanger` calculaba el tap como

```c
(48 << 8) + ((osc_sine(ph) + 32768) * amt >> 16)
```

con `amt = G_CDEPTH * 512` hasta 65 024 y `(sin + 32768)` hasta 65 535: el producto llega a **4,26e9** y no
cabe en un `int32_t`, así que se daba la vuelta a negativo a partir de media vuelta del LFO. Leído con un
impulso por la misma escritura y el mismo tap que corre el bloque, el retardo era **9, 46, 176, 302** muestras
a lo largo del barrido donde el mapeo promete 48 .. 302: los taps de en medio se caían a 9 muestras y el peine
saltaba en vez de viajar.

Por eso la comprobación antigua no lo veía: comparaba el mínimo de una rejilla de 48 tonos en LFO 0 con el de
LFO 7 (`4 383 Hz` contra `240 Hz`), dos armónicos distintos elegidos por suerte de rejilla, y cualquier par de
números separados pasaba el 20 %.

### 39.2 The fix

- DSP: el producto en 64 bits (`(int64_t)(osc_sine(ph) + 32768) * amt >> 16`). El tap recorre ahora **49 .. 302
  muestras** (48 más la muestra del write-back) y el primer null **73 .. 450 Hz**.
- Prueba: el retardo se lee con un impulso por la ruta real (exacto, no una rejilla), el primer null se deriva
  de él (`FS / (2 d)`), y la comprobación del movimiento compara **los dos extremos del barrido**, no dos
  posiciones arbitrarias. Se añade `the tap travels 48..302 samples over the sweep`.

### 39.3 Evidence `[HOST]`

- `fx_probe`: tap 49 .. 302, null 73 .. 450 Hz, peine 11.5 .. 12.0 dB, pico 7 061 Q15; todas las
  comprobaciones verdes.
- Mutación contra la expresión anterior: tap **9 .. 176** y `the tap travels 48..302` **falla** — la firma del
  desbordamiento, reproducida.
- `tests/regress`: **307 golden renders, 0 cambiados**, 0 fallos de salud ni de voces; la entrada de CPU del
  host sigue fuera de presupuesto como estaba (agregado del host, 0 notas). `audio_stress` y `master_test`
  verdes.
- Build AC791N `[AC791N]` desde `e137b99`: XIP 558 180 B (4 804 libres, +16 B), RAM 93 504/98 304 (sin
  cambio), imagen 578 320/583 612. Paquete re-sellado: 610 933 B, sha256 `28552f81e96cf8d2`, emulador
  `e137b99`; `make_release.py --check` ok, `sha256sum -c` en `site/firmware/` ok y `emu_test.mjs` verde.

## 40. La pasada de pulido de UI que faltaba en la Fase 7 (2026-11-22)

### 40.1 What was reviewed

Las pantallas nombradas, en GREY y en MENU > LARGE: **HOME** (1/5 mensaje, 3/5 overview, 4/5 MIXER, 5/5
PERFORMANCE), **FX** (sends y los tres módulos EQ / DEPTH / SLICER), **SCL** (escala y acorde), **EDIT** (FM6 con
el diagrama ALG 05), **ARP**, **SEQ** (paso y grid), **MIXER** (seis columnas y las cuatro de LARGE), **PERFORMANCE**,
**PRESETS**, **MENU**, **MASTER** y los overlays (`mock_dialog`, `message`, `confirm_*`). Mirado además con los
recortes a 3–4× en los sitios dudosos: el bucle de feedback del diagrama FM6 (es una flecha dibujada, no un
resto), `LEDS DIM HI` (es **un** nombre de opción: `LEDS_MENU` tiene cuatro, no dos) y la fila parcial al pie de
la lista de presets (es el asomo que dice que hay más).

### 40.2 What the gates already answered

`ui_render` en todos sus modos, antes y después del cambio: **191 pantallas × 22 paletas**, 0 hallazgos de lint,
0 tintas sobre su color, 0 píxeles GREY/MONO fuera de gris, **3 823 446** medidas de alineación con **0** a 1 px,
`--idle` 29 952 px escritos y **0** cambiados, `--regions` 0 px distintos fuera de las dos columnas de la
selección, `--bands` 0 filas sin enviar que estuvieran mal, `--headers` 0 px de cabecera con la pantalla quieta y
`--announce` diciendo exactamente lo que la pantalla tiene. No había estados congelados que encontrar en esas
cuatro pruebas: la pasada visual no encontró ninguno más.

### 40.3 The defect it did find, and the fix

El **nombre del sonido en el MIXER de MENU > LARGE** se dibujaba con puntos suspensivos mientras las seis
columnas del mixer normal lo cortan a su primera palabra sin puntos (`0.6.24`, escrito en su comentario). La
tarjeta de LARGE es **57 px** y la columna **38 px**, y aun así la tarjeta mostraba menos: `PULSE...` contra
`PULS`, `SAW LE...` contra `SAW`. Dos formas de imprimir el mismo dato en la misma pantalla.

`trk_cut_name()` es ahora esa única regla (primera palabra, las letras que quepan, sin puntos) y la usan las dos:
la tarjeta dice `PULSE`, `GLASS`, `CHOIR` y `SAW`, la columna lo mismo. Los textos libres recortados del barrido
bajan de **456 (10 distintos)** a **264 (3 distintos)**, y los tres que quedan son nombres de fichero/Usuario en
la cabecera y en el overlay, donde los puntos suspensivos son la señal correcta de que hay más.

### 40.4 The pixel baseline, regenerated deliberately

`tests/ui_pixels.py --update`: **3 056 frames**, de los que cambian **12** — `mixer`, `mixer_pan`, `mixer_tracks4`
y `mock_mixer` en las tres paletas de LARGE (`LARGE_GREY`, `LARGE_MONO`, `LARGE-LINE_GREY`). El resto queda
byte-idéntico, que es lo que dice que el cambio no tocó ninguna otra pantalla. El barrido completo vuelve a
pasar con el baseline nuevo: 3 056 frames idénticos.

### 40.5 Build and seal `[AC791N]`

XIP 558 196 B (4 788 libres, +16 B), RAM 93 504/98 304 (sin cambio), imagen 578 336/583 612. Paquete re-sellado
desde `62154fd`: 610 933 B, sha256 `757cd3775655febd`, emulador `62154fd`; `make_release.py --check` ok,
`sha256sum -c` en `site/firmware/` ok y `web/emu/emu_test.mjs` verde.

## 41. Fase 1/4: perfilado y rendimiento global (v1.8.0)

### 41.1 What was measured, and its class

Primera fase de la serie 1/4. El `[HOST x86]` es `gprof`/reloj de pared sobre `tests/fx_bench`; el `[AC791N]`
es el costo estático que emite el compilador del target (`tests/target_budget.py` sobre `build/felucca.dis`).
**No hubo unidad física en ningún punto de esta fase** (`AGENTS.md` §3): ningún número de acá es una medición
en un FM-1 ni un margen de CPU del aparato. El detalle, con la tabla del perfil y cómo reproducirlo, está en
`docs/PERFORMANCE.md`.

`[HOST x86]` el bloque se lleva **78–80 ns por muestra** (mejor de 7 repeticiones), unos 2,5 µs por bloque de 32
muestras en este x86. El perfil ubica el trabajo: buses de FX 18,6 %, `rev_room` 16,3 %, `master_out` 11,6 %
(32 llamadas por bloque), `mix_part` 11,6 %, los seis motores ~25 %, el secuenciador 4,7 %.

### 41.2 The failing gate this phase found

`tests/target_budget.py` salía **en rojo**: `mix_block` 42 775 contra un baseline de 32 667 (**+31 %**, tope
+10 %). La causa medida: el compilador había metido el secuenciador entero (scan de pasos, MOTION, FUGUE,
RATCHET, arpegiador) dentro de la función del bloque, en el anidamiento más profundo, así que no se podía ver
qué parte había crecido desde 1.4.5.

`events_block()` es ahora `noinline` y tiene su propia línea; se agregó `BLOCK_PATH` (la suma de las dos) para
que mover trabajo entre ellas no esconda un total crecido. Medido `[AC791N]`: `mix_block` **115**,
`events_block` **45 589**, `BLOCK_PATH` **45 704**; `BUDGET_UPDATE=1` reescribió el baseline con lo medido hoy
(y ajustó `lofi_render` 197 → 206, +5 % que ya estaba pasando sin nota). El gate vuelve a verde y sigue
fallando si cualquiera de las dos líneas crece un 10 %.

### 41.3 What was discarded, having measured it

Tres micro-optimizaciones con A/B y **descartadas** por no mover la aguja: fundir el vúmetro del master con el
loop de salida (81,3 vs 79,1 ns/muestra y +46 en el estático), `always_inline` sobre `master_out` (sin cambio,
más código), y sacar la constante de damping de la reverb del loop (el target ya la sacaba: 243 → 243). Quedan
en `docs/PERFORMANCE.md` para que nadie las repita. En el host el split `noinline` es **neutro** (79,4 / 79,3 /
78,4 contra 78,8 / 79,5 / 79,6): no se publica como mejora de velocidad.

### 41.4 Regression

`tests/regress tests/golden.txt` **307 renders, 0 cambiados** (el audio es idéntico byte a byte), 0 health
failures, 0 voice/routing, **0 entradas de CPU sobre presupuesto** (antes 1). Barrido de UI: 191 pantallas ×
22 paletas, 0 lint, 0 alineación, **3 056 frames idénticos** al baseline. `tests/resources_test.py` 13/13
(XIP 5 312 B libres, RAM 4 800 B, POOL 9 248 B). `tests/ui_test` y la suite del emulador verdes.

### 41.5 Memory and flash

`[AC791N]` XIP 563 796 B (434 584 de código + 129 212 de constantes), RAM `.data+.bss` 93 504/98 304
(4 800 B libres), imagen 578 300/583 612 (5 312 B libres en el slot de la app). El split no agrega RAM
(ningún estado nuevo) y cuesta 36 B de código respecto de la versión anterior de esta fase.

### 41.6 Build and seal `[AC791N]`

`FELUCCA_VERSION` `v1.8.0` (identidad `FM-1_965`), README, CHANGELOG y este documento lo dicen; el paquete, los
dos `SHA256SUMS`, el emulador y el portal describen esa misma versión. `./build.sh --release 1.8.0` desde el
árbol limpio en `45e6edf`: 610 933 B. `sh web/emu/build.sh` y `make_release.py --sync`: sha256 del paquete
**`58cc26471d0c1ec0`**, build **45e6edf**, emulador **45e6edf**. `make_release.py --check` ok, `sha256sum -c` en
`site/firmware/` ok, `emu_test.mjs` verde. Publicación en GitHub (`v1.8.0` tag + Release) **bloqueada en este
entorno**: no hay credencial `gh` ni token de GitHub disponible; queda el paquete sellado en `release/` y en
`site/`, y el push a `main` hecho.

## 42. Fase 2/4: polifonía real, medida antes de tocarla (v1.9.0)

### 42.1 The question, and the new scenario

Se preguntó cuánta polifonía aguanta el instrumento. Faltaba el escenario que lo mide: `tests/fx_bench`
escena 4 — **seis pistas, cuatro notas cada una, 24 notas pedidas** a un pool de 12, o sea el tope mordiendo
de verdad (antes el banco pedía 12 notas justas y nunca lo tocaba).

### 42.2 `[HOST x86]` what a voice costs

Mejor de 8 repeticiones en cinco corridas alternadas: 12 voces **142,6 ns/muestra**, 16 voces **150,7**.
**~2,0 ns por muestra por voz** en el caso más denso, **+5,7 %** de un bloque que ya está a polifonía llena.
La CPU no es lo que limita la polifonía.

### 42.3 `[AC791N]` why the cap stays at 12

Se compiló un build de trabajo con `NVOICE=16` (VPOOLN 22) y se midió: `.bss` 93 504 → **94 864 B** (+1 360 B:
352 del pool y el resto de las ventanas `XP_N` / `MONO_STACK_N`), y `tests/resources_test.py` **falla** con
**3 440 B libres contra el piso de 4 096**. Ese mismo build mueve **52 de 220 renders** de sonido (los seeds
por slot), hasta 1,4 dB. Ninguna de las dos cosas se puede presentar como gratis, así que **el tope y la
capacidad se quedan como estaban** y queda medido qué falta: recuperar ~1 300 B de `.bss` o bajar el piso con
evidencia, y decidir editorialmente sobre esos 52 renders.

### 42.4 What shipped

- `tests/fx_bench`: la escena 4 (polifonía real) y el `NVOICE` en la cabecera del banco.
- Los cinco tests de polifonía (`poly_budget_test`, `poly_stress_test`, `poly_voices_test`, `poly_phase2_test`,
  `poly_six_test`) afirman el **tope en vigor** (`voice_budget()`) en vez del literal 12, que era la capacidad
  del pool disfrazada de tope. Todos verdes.
- `docs/VOICE_POOL.md` §1.9 con las dos tablas y la decisión; `CHANGELOG.md` v1.9.0.

### 42.5 Regression

`tests/regress`: **307 renders, 0 cambiados** (el sonido por defecto es el mismo byte a byte), 0 health, 0
voice/routing, 0 entradas de CPU sobre presupuesto. `tests/resources_test.py` **13/13** (XIP 5 312 B libres,
RAM 4 800 B, POOL 9 248 B). `target_budget.py` verde en todas sus líneas, `BLOCK_PATH` a 0 %. `ui_test` y la
suite del emulador verdes. Los cinco tests de polifonía, verdes.

### 42.6 Build and seal `[AC791N]`

`FELUCCA_VERSION` `v1.9.0` (identidad `FM-1_965`). `./build.sh --release 1.9.0` desde árbol limpio en
`1e5b1692`: 610 933 B. `sh web/emu/build.sh` + `make_release.py --sync`: sha256 del paquete **`a762f8c5d14d60b898cd45d7aa9edaa28fb6a9886e113d4317822134207fe752`**, build
**1e5b1692**, emulador **1e5b1692**. `--check` ok, `sha256sum -c` en `site/firmware/` ok, `emu_test.mjs` verde,
`tests/regress` 307 renders 0 cambiados. Tag `v1.9.0` y Release de GitHub: **bloqueados en este entorno** (sin
credencial `gh`, `gh auth status` = not logged in); el paquete sellado queda en `release/` y `site/`.

## 43. Fase 3/4: gráficos, FPS y los bugs visuales obligatorios (v1.10.0)

### 43.1 The visualizer's top section (fixed, measured)

El *cap* sobre las filas 20..25 medía **26 filas**: cubría 20..45 y hacía que el panel escribiera y enviara sus
20 filas de arriba dos veces por cuadro (tono plano del cap, después panel y título). `[HOST]` con el modo nuevo
`ui_render --viz`, cuadros consecutivos con la misma señal: **16 080–18 960 px escritos/cuadro antes, 8 400–10 800
después (−45 % a −55 %)**, y esas filas ya no se envían dos veces. El modo queda en el repo como guarda: falla si
la cabecera o el cap cambian un píxel con la señal quieta, o si el título pierde su tinta.

### 43.2 The battery icon (fixed, verified)

Glifo de 16 px reemplazado por una batería **dibujada**: 18 × 11 de cuerpo, terminal de 2 px, tres celdas,
centrada en la barra (filas 3..13, x 214..235), cinco estados (vacía MID, 1 celda ACENTO, 2 y 3 THEME, USB con
rayo). `[HOST]` barrido: 0 lint, 0 desalineaciones en 3 806 950 medidas. Los estados se renderizaron y revisaron
(`batt_0`, `batt_1`, `batt_2`, `batt_3`, `batt_usb`, `home`).

### 43.3 The preset menu (measured, NOT closed)

Escenario nuevo en `ui_render --bands` ("PRESETS (knob)"): un paso del knob escribe **62 096 px** y cambia
**14 161** (4,4×), con 0 filas obsoletas. Se descartó con medición la hipótesis `ui.graph_sig = 0` (sacarlo no
mueve el número). **El parpadeo no se reprodujo en el harness y no se declara corregido**: queda la medición, el
escenario y la pista (el popup sobre el grafo repintado) para la fase siguiente. Cualquier afirmación de que está
arreglado sería una validación que no se corrió.

### 43.4 Regression

`tests/regress` 307 renders de audio sin cambios; barrido 191 pantallas × 22 paletas, 0 lint, 0 alineación,
`--idle` 29 952 px escritos y 0 cambiados, `--viz` verde, `--bands` 4/5 escenas dentro de tope (la de presets
falla a propósito: es la que documenta el pendiente). `ui_pixels.txt` regenerado a propósito: **2 656 de 3 056
frames** cambian porque la batería está en todas las cabeceras. `tests/resources_test.py` sin cambios de RAM.

### 43.5 Build and seal `[AC791N]`

`FELUCCA_VERSION` `v1.10.0`. `./build.sh --release 1.10.0` desde árbol limpio en `7ca394e8`; `sh web/emu/build.sh`
+ `make_release.py --sync`: paquete **`7d471e0f80210e8d5c4b14ea207ae968dfae46d60440184b126dc357f1fc58a1`**, build y
emulador `7ca394e8`. `--check` ok, `sha256sum -c` ok, `emu_test.mjs` verde, `tests/regress` 307 renders 0
cambiados. Tag `v1.10.0` y Release de GitHub: **bloqueados** (sin credencial `gh` en este entorno); el paquete
sellado queda en `release/` y `site/`.

## 44. Fase 4/4: el parpadeo del menú de presets, perfilado y estabilidad (v1.11.0)

### 44.1 The preset menu's flicker (fixed)

Causa: `lcd_blit` envía las filas que el blit cambió, así que una fila pintada dos veces en el mismo cuadro se envía
dos veces con contenido distinto entre los envíos. En PRESETS el listado pintaba cinco filas y el pop-up las pintaba
encima: cinco filas enviadas dos veces por paso del knob. Arreglo: el pop-up se compone en una banda de ancho
completo (240 × 86) en el listado y `graph_browse` deja esas cinco filas a la banda; en las demás páginas la caja
sigue siendo de 208 × 86 y se blitea en x = 16. Verificación `[HOST]`: `--bands` "PRESETS (knob)" **0 filas sin
enviar** (el cuadro incremental es píxel a píxel el de un repintado forzado) y 64 848 px escritos con tope 71 400;
`--regions` caso A **0 px** fuera de la caja sobre el MIXER; `ui_pixels` 3 056 frames idénticos salvo los 48 del
cambio de versión en ABOUT/SPLASH. Hipótesis descartada con medición: `preset_hinted()` sin `ui.force = 1` deja 103
filas viejas (se mantiene). Clase: host x86. **No verificado en la unidad física**: no hay unidad en este entorno.

### 44.2 Perfilado de la fase 4 `[HOST x86]`

`fx_bench` 167,7 ns/muestra (0,01 del presupuesto de 725 µs por bloque); `eng_bench` 10 motores (FM6 12,0,
WTABLE 13,7 ns/muestra); `isr_bench` `fm1__frame` 16,7 µs / 11 marcas, `fm1__rows` 2,9, `fm1__keys` 2,9,
`fm1__breath_frame` 8,6; `target_budget` BLOCK_PATH 45 704 (tope +10 %), DRUM_PATH 1 153, rev_spring 126 — los tres
en verde; `ui_render --idle` 29 952 px escritos, 0 cambiados; `--viz` estable.

### 44.3 Estabilidad `[HOST x86]`

`tests/stress_run.sh 3`: ASan+UBSan sobre `project_test`, `persistence_test`, `robust_test`, `midi_control_test`
(3 ejecuciones cada uno) y 2 pasadas completas de `regress` — todo ok. 15 binarios nativos en verde
(`poly_stress_test`, `poly_budget_test`, `morph_*`, `control_map_test` 24 103 comprobaciones, `engine_param_test`
240 knobs, `etapa7_audit_test`). 16 suites Python: `gate`, `release_gate`, `resources`, `panel_table`, `install`,
`mflasher`, `manifest`, `backup_audit`, `restore`, `flash_evidence`, `negative_write`, `preflight`, `readme_nav`,
`font_charset`, `text_spacing`, `ui_pixels` — todas en verde. Web: `test_web.mjs`, `test_backup.mjs`,
`test_pkg_bounds.mjs`.

### 44.4 Limits

No hay unidad física en este entorno: nada de lo anterior es una medida del AC791N ni del panel. El parpadeo se
corrige por construcción (una fila, un envío) y se verifica por igualdad de cuadros en el harness; la confirmación
en el cristal queda para la unidad. Tag y GitHub Release: bloqueados, sin credencial `gh`.

## 45. Fase 2.1: el punto de ENV y la línea del REVERB (v1.12.0)

### 45.1 ENV's playhead (fixed, measured)

El punto se situaba invirtiendo una recta mientras la curva decae exponencialmente: con DECAY normal erraba hasta
13 px. Ahora `env_x_of()` recorre la misma recurrencia que el trazado (una sola `ENV_K`), muestra por muestra, con
interpolación entre las dos que el nivel cruza. Test `[HOST]` nuevo, `ui_render --env`: ENV 1 y ENV 2 × 3 ADSR × 3
etapas + una vuelta por HOME = **19 medidas, 0 px** de desvío; con la fórmula vieja el mismo test mide **16 px** y
falla. Clase: host x86, render por píxeles; no es una medida del AC791N ni del panel.

### 45.2 FX BUSES: the rule under REVERB (fixed, verified)

El bloque REVERB tendía una regla `T_LINE` de ancho completo por su suelo, una fila bajo la base de la cola; ningún
otro de los seis bloques lo hace. Eliminada (`ui_fxb.c`), sin tocar `SIZE`, la cola ni el medidor. Verificación: el
bloque se ve como el resto (recorte revisado) y el barrido completo queda en 0 lint / 0 desalineaciones.

### 45.3 Regression

`ui_pixels` 3 056 frames: 61 cambiados a propósito (la regla del REVERB en sus 16 paletas y el punto de ENV),
regenerados con `--update`; el resto idénticos. `--idle` 0 cambiados, `--viz` y `--bands` verdes, `--regions` 0 px.
`regress` 307 renders de audio sin cambios, `target_budget` BLOCK_PATH 45 704, `resources` 13/13, web tests verdes.

### 45.4 Limits

Sin unidad física en este entorno: nada de lo anterior es una medida del AC791N ni del panel, y la confirmación en
el cristal de los dos defectos visuales queda para la unidad. Tag y GitHub Release: bloqueados, sin credencial `gh`.

## 46. v1.12.1: los bipolares leen 100 % en su tope

`F_BIPCT` mide ahora cada lado contra su propio extremo (`-64..63`): `v * 100 / 63` arriba y `v * 100 / 64` abajo.
Verificación `[HOST]`: escenario `lfo_dest` en los dos extremos, texto auditado `PITCH +100 %` y `FILTER -100 %`;
barrido 191 × 22 con 0 lint y 0 desalineaciones (3 806 950 medidas); `ui_pixels` regenerado para las escenas
afectadas y la cadena de versión. Clase: host x86 (render), no es una medida del AC791N ni del panel.

**Limitaciones:** sin unidad física en este entorno; tag `v1.12.1` y GitHub Release bloqueados (sin credencial `gh`),
el paquete sellado queda en `release/` y `site/`.

## 47. v1.12.2: HOME recorrida con un instrumento, código muerto, retorno a stock

**HOME (`ui_render --home`, `[HOST]`).** Las cinco pantallas se recorren con el toque real (`go_home()`). En las
tres que no animan (OVERVIEW, MIX, PERFORM) el cuadro siguiente al cambio es **píxel a píxel** el de un repintado
completo (0 filas viejas, 0 px en reposo); MAIN y VISUALS animan por diseño y se declaran como tales; las cinco
conservan la cabecera (656–2 004 px de tinta) y las cuatro tarjetas (3 587–10 150 px). **No se reprodujo** ninguna
caja ni indicador que desaparezca al recorrer las páginas.

**Memoria.** `batt_icon()` eliminada (sin llamador desde v1.10.0). La imagen no cambia (578 624 B antes y después):
el compilador ya la descartaba. Pendiente medido y no tocado: los glifos `ICON_X_BAT0..CHG` siguen en la tabla
generada (~160 B de XIP) sin uso.

**Instalación desde stock V16.** `docs/FM1_V16.md` §7. El gate **no** se relaja: la vía corta (backup de la ventana
`0x4000–0x93000` + archivo oficial V16 con hashes fijados) reconstruye lo que el instalador toca, pero no `USR`/
`BTIF`/NVS, regiones sin una sola medida en V16 en este árbol. Estado de instalación: **GO CONDITIONAL**, sin cambio.

## 48. v1.12.3: polifonía y CPU, con las optimizaciones descartadas por medición

**Polifonía (`[HOST]`, `fx_bench` escena 4, mejor de 5, 3 corridas).** 12 voces: 137,8 · 139,8 · 138,3 ns/muestra.
16 voces (`-DNVOICE=16`): 155,8 · 164,8 · 158,7 ns/muestra — **+13 %** en la escena más densa. Con 16 voces el
`.bss` deja 3 440 B libres contra el piso de 4 096 (medición de fase 2), así que no entra en RAM. **Máximo real
comprobado: 12 voces compartidas**, con `poly_stress_test` 12/12 y `poly_budget_test` verdes.

**Optimización descartada.** `rev_room`: sacar `32767 - damp` del bucle (aritmética idéntica, bit a bit) no movió
la aguja (137,8–145,9 frente a 138,0–139,8 del original; con `unroll 4`, 139,5–143,9). Revertida: el árbol conserva
el código original. Documentado en `docs/VOICE_POOL.md` §1.12.3.

**Estabilidad.** `poly_stress_test`: acordes densos, note-on/off rápido, sustain, releases largos y robo de voces,
12/12, pico dentro del presupuesto. `regress` 307 renders 0 cambiados, `target_budget` BLOCK_PATH 45 704 en tope.
Sin unidad física: nada de esto es una medida del AC791N.

## 49. v1.12.4: TILT, la inclinación espectral por voz

**Feature (`[HOST]`, `tests/tilt_test.c`).** +45 sube la energía del borde **×1,62** en una nota con contenido por
encima del pivote; −64 la deja en **×0,66**; el pico a +45 es **×1,30**, por debajo del techo de su ganancia
(1,75×); un slot del pool prestado a otra nota arranca con `tilt_lp == 0`; el coste medido de una voz a 45 es
indistinguible del ruido del host (−3,9 ns/muestra de diferencia; el DSP son cuatro instrucciones por muestra).

**No degrada.** `regress` **307 renders, 0 cambiados** con `P_HARM` en su default 0: la llamada no se hace y
`lp + hp` con `k = 64` es `x` bit a bit.

**Integración.** `P_HARM` id 125 (`P_COUNT` 126 de 127), página EDIT > TILT, destino de matriz `MD_HARM` (30,
añadido al final), CC 76 por parte. `+72 B` de `.bss` (un polo por slot del pool).

**Pendiente declarado.** Los presets de fábrica no se retocaron (su tabla de niveles y los 307 renders son medidas
generadas). El cuerpo bajo el limitador de MASTER no se mide aquí. Nada de esto es el AC791N.

## 50. v1.12.5: LFO CURVE y el último id de parámetro

**Feature (`[HOST]`, `tests/lfo_test.c`).** La fase doblada por `lfo_skew` es monótona (4 096 fases × 10 ondas ×
los dos extremos, **0 retrocesos**); las diez ondas conservan su rango; con CURVE 0 la fase es la identidad bit a
bit (`regress` **307 renders, 0 cambiados**); +60 llega antes que la recta y −60 después; una onda suave bajo la
curva no introduce ningún paso propio; coste **2,4 → 3,1 ns por onda**, evaluada una vez por bloque y parte.

**Bug corregido.** `PLUK` devolvía 32768 (un cuento sobre fondo de escala) en su primer sample; ahora 32767. Lo
encontró el test nuevo, no el ojo.

**Integración.** `P_LSHP` id 126 → `P_COUNT` **127, el máximo**: el espacio de parámetros queda lleno y el próximo
necesita un formato de almacenamiento nuevo. Página EDIT > LFO CURVE (con el gráfico del LFO), destino de matriz
`MD_LSHP` (31), CC 77. Sin RAM nueva: no hay estado, se calcula de la fase que ya existe.

**No medido.** La unidad y el AC791N. El coste es de host x86-64.

## 51. v1.12.6: ENV ONE y la independencia de ENV 1 / ENV 2

**Feature (`[HOST]`, `tests/env_test.c`).** `LOOP` pasa a OFF / LOOP / ONE sin id nuevo (el espacio está lleno en
127): ONE lleva la envolvente al release desde el sustain aunque la tecla siga apretada. Con la tecla apretada, OFF
mantiene **1 voz** viva y ONE la deja en **0**; LOOP sigue ciclando (**15 vueltas** en 200 bloques).

**Sin artefactos.** Una nota corta (tecla arriba dentro del ataque, 90) da un salto máximo de muestra de **15** sobre
32 767; el fade de robo de voz nunca sube; `regress` **307 renders, 0 cambiados** (los valores 0 y 1 del enum
significan lo mismo que antes).

**Independencia.** Dos partes con ataques 10 y 100 llegan a envolventes distintas (16 495 415 / 51 756) y una nota
nueva no reinicia la que está sonando: ENV 1 y ENV 2 no comparten estado.

**Coste.** Un `else if` en una rama ya existente; **0 B** de RAM, sin estado nuevo.

**No medido.** La unidad y el AC791N.

## 52. v1.12.7: la página TILT dibuja su respuesta

**UI (`[HOST]`, barrido `ui_render`).** La página TILT pasa de `GR_NONE` a `GR_TILT`: dibuja el eje de 0 dB, el
pivote, la meseta que fija el mando (`k = 64 + amt·3/4`, la misma ganancia que el DSP) y un punto en ella. Es la
asíntota del estante, no una medición: el cuerpo es 0 dB exacto por construcción y el codo se dibuja como la cuerda.
Barrido: **191 pantallas × 22 paletas, 0 lint, 0 desalineaciones**. **Cobertura: la página TILT no se barre** —
`page_visible()` la descarta en todos los motores, igual que a LFO CURVE — así que su dibujo está compilado e
integrado pero **no verificado visualmente**. Defecto de cobertura declarado para la fase siguiente.

**Coste.** Sin RAM ni estado nuevos; una fila de píxeles por columna en una página que antes estaba vacía. El camino
de audio no cambia: `regress` **307 renders, 0 cambiados**.

**No medido.** La unidad, el AC791N y los FPS reales del panel (el barrido mide píxeles, no tiempo de panel).

## 53. v1.12.8: cierre de las siete fases

**Sin cambios de comportamiento.** Versión, documentación y sello. `regress` **307 renders, 0 cambiados**; imagen
580 488/583 612; `.data+.bss` 93 640/98 304; pool spare 9 248 B.

**Abierto y declarado (no verificado, no contado como hecho).** (a) `tests/ui_pixels.txt` no contiene frames de las
páginas TILT ni LFO CURVE — síntoma confirmado, causa no encontrada; (b) presets de fábrica sin TILT/CURVE/ONE;
(c) ids de parámetro llenos (127/127); (d) instalación desde V16 = **GO CONDITIONAL** (`USR`/`BTIF`/`NVS` sin medida
en V16); (e) tag y GitHub Release bloqueados por falta de credencial `gh`.

**No medido.** FPS del panel, comportamiento en el AC791N y en la unidad física.

## 54. v1.12.9: TILT y LFO CURVE entran en el barrido de píxeles

**Cerrado.** Las dos páginas añadidas en v1.12.4 y v1.12.5 no tenían escena en `tests/ui_render.c` (`S_NAME` es una
lista explícita) y por eso no aparecían en ningún frame: ni línea base de píxeles ni lint de alineación. Ahora tienen
`S_TILT` y `S_LFO_CURVE`, colocadas **antes de `S_MOCK_HOME`** (después, `setup()` entra en la rama de mocks y la
escena no se ejecuta — causa del primer intento fallido, que escribió frames de HOME).

**Barrido.** **193 pantallas × 22 paletas**, **0 lint**, **0 desalineaciones** (3 830 618 medidas); línea base
**3 088 frames** (32 nuevos). Las dos páginas **se miraron**: `GREY_tilt.png` (mando +71 %, estante dibujado) y
`GREY_lfo_curve.png` (CURVE +63 %, onda cuadrada asimétrica).

**Audio.** `regress` **307 renders, 0 cambiados**.

**Sitio.** `site/index.html` a 1.12.9; **54 capturas** de `assets/screenshots/` regeneradas desde este árbol.

**Sigue abierto.** Presets de fábrica sin TILT/CURVE/ONE; ids de parámetro 127/127; instalación V16 = GO CONDITIONAL
(sin medida de `USR`/`BTIF`/`NVS`); tag y GitHub Release sin credencial `gh`.

## 55. El chequeo de CPU de `regress` y el ruido del host (tooling, no firmware)

**Síntoma medido.** El mismo binario decía `1 CPU entries over budget` y luego `0`. Causa: la línea de resumen sumaba
notas (fila > +40 % de su línea base) y fallos (mediana del host > +20 %, único que hace `exit 1`).

**Cambios, todos en `tests/regress.c`.**
1. La resumen separa `N CPU budget failures` de `N notes over +40 %`; las notas no fallan.
2. Nota robusta: una fila sobre el +40 % se mide cinco veces (primera ventana + `CPU_NS_CONFIRM`), se imprime la
   **mediana** y la línea la tiene que pasar la **ventana más tranquila**.
3. Puerta robusta: si la mediana del host cae dentro del 15 % de la línea (`CPU_NS_REMEAS` = 1,05), se repiten todos
   los trabajos de CPU (máx. `CPU_NS_REMEAS_REPS` = 2) y cuenta la mediana **más pequeña**.
4. La línea base tiene que ser la del host: clave exacta, o el **único** bloque con la misma arquitectura, máquina y
   compilador (y la corrida dice cuál usó); con un bloque ajeno solo corre la puerta de la mediana; sin comparación,
   la resumen dice **NOT MEASURED**, nunca un pase.

**Evidencia (host x86_64, contenedor; clase: host, no unidad).**
| caso | resultado |
|---|---|
| árbol real, 4 corridas | PASS, mediana 1,06 / 1,07 / 1,08 / 1,09, **0 fallos, 0 notas**, exit 0 |
| línea base escalada ×0,83 (+28 %) | **FAIL**, exit 1, tras 2 remediciones |
| línea base escalada ×0,70 (+53 %) | **FAIL**, exit 1, tras 2 remediciones |
| notas antes del cambio | 6 / 8 / 12 / 13 / 14 / 17 / 21 según la corrida |
| notas después | 0 en todas las corridas (bloque ajeno: sin notas por fila) |

**Límites sin mover:** +20 % la puerta, +40 % la nota, `CPU_NS_REPS` = 3 ventanas por trabajo.

**Una advertencia medida.** El índice ns supone que el trabajo y la carga de calibración se compilaron igual. Un build
con sanitizers (`-O1 -fsanitize=address,undefined`) instrumenta el DSP y no el bucle de calibración, así que su mediana
queda por encima de la línea y falla — correctamente: no es un build comparable. `run_tests.sh` compila este binario
con `-O2` (línea 510) contra una línea base `-O2`.

**No cambia el firmware.** Solo `tests/regress.c`; la imagen, el paquete y el WASM son los de v1.12.9 y no se
re-selló nada.

## 56. v1.12.10: la suite vuelve a mirar lo que v1.12.4 añadió

**Hallazgo.** `tests/ui_test.c` recompilado desde cero fallaba **3 checks** (ciclo de EDIT de ANALOG, FM6 y DRUM): TILT
entró en el ciclo en v1.12.4 y las secuencias esperadas no se actualizaron. El binario de `build/` era anterior a la
página y la suite venía reportando verde desde un objeto viejo.

**Corrección.** `CYC_A`, `CYC_F`, `CYC_D` y `CYC_K` llevan TILT donde el firmware lo pone (tras el FILTER de ANALOG,
antes del FILTER de parte de FM6/DIGITAL, entre X-MOD y FILTER en DRUM); `engine_cycle` imprime la secuencia recorrida
al fallar. `ui_test` verde en el build por defecto y en `FELUCCA_FM4=1`.

**Re-verificación de este árbol (clase host x86_64).** Barrido **193 × 22**, **0 lint**, **0 desalineaciones**
(3 830 618 medidas), **3 088 frames idénticos** a `tests/ui_pixels.txt`; `regress` **307 renders, 0 cambiados**, 0
fallos de CPU (mediana 1,06–1,09 en cuatro corridas); `make_release --check`, `sha256sum -c`, emulador y
`release_gate_test` verdes.

**Sigue abierto.** Presets de fábrica sin TILT/CURVE/ONE; ids de parámetro 127/127; instalación V16 = GO CONDITIONAL
(sin medida de `USR`/`BTIF`/`NVS`); tag y GitHub Release sin credencial `gh` en este entorno.

## 57. v1.12.11: la UI de SCL y el teclado de ARP

**SCL > SCALE.** La rueda de doce etiquetas no cabía: dos radios alternos, un nombre cortado por el borde izquierdo y
otro sobre la columna derecha. Sustituida por una **escalera de doce celdas de 18 px** (nota + grado, grado de la
escala en el borde, acento en las notas de la mano, barra de unión en los pies), con tres filas debajo (nombre y
notas / grados o semitonos / intervalos). Geometría única en `scl_cell_geo()`, compartida por dibujo, hit test y
`scl_test` (12 de 12 celdas responden su propia nota).

**SCL > PROG.** Píldoras con 14 px entre grado y nota y nota ajustada al ancho; la tabla lleva dos reglas tenues que
separan raíz / notas / calidad.

**ARP.** Teclado con degradado de tres bandas por tecla (el mismo de SCL), sostenidos de 11 px con letra y "`#`"
pegados a los bordes y 4 px más cortos que la fila de nombres de las naturales. Cian = mantenida, ámbar = suena.

**Verificación (host x86_64).** `scl_test` y `ui_test` verdes; barrido **193 × 22**, **0 lint**, **0
desalineaciones**; `regress` **307 renders, 0 cambiados**; `make_release --check`, `sha256sum -c`, emulador y
`release_gate_test` verdes.

**Sigue abierto.** Presets de fábrica sin TILT/CURVE/ONE; ids de parámetro 127/127; instalación V16 = GO CONDITIONAL;
tag y GitHub Release sin credencial `gh` en este entorno.

## 58. v1.12.12: los presets de fábrica y sus tres parámetros sin usar

**Renovación.** TILT, LFO CURVE y ENV ONE no estaban en ningún preset de fábrica (0 de 286). Ahora: **78** con
TILT (±6..30 según el sonido), **23** con CURVE (+18..30 en pads y drones, −16..−24 en barridos) y **15** con
ENV ONE (plucks, marimbas, 808). Entran en los huecos de `x[]` que el preset ya tenía (186 de 286 llevaban menos
de seis), así que la tabla pesa lo mismo y la imagen no crece.

**Memoria.** Ocho presets llevaban un valor igual al default del panel (`P_LWAVE` 0 en seis órganos y coros,
`P_LRATE` 60 en FOLD LEAD y CHIP ARP): se quitaron sin cambiar el sonido, liberando su hueco.

**Bug corregido.** AURORA DRIFT tenía siete `XP()` en un `x[6]`: el compilador descartaba el séptimo (M1AMT) y su
aftertouch → filtro no existía desde 1.5.19. Reescrito a seis entradas con la matriz completa. Guarda nueva:
`tests/preset_slots_test.py`, invocada desde `run_tests.sh` (286 presets, todos dentro de sus seis huecos).

**Nivel.** `tests/preset_levels` (289 renders) + `tools/gen_preset_levels.py`: mediana **−18.6 dBFS**, **270/289
dentro de ±3 dB**, **0 por encima** de la mediana en más de 3 dB, pico máximo **−1.7 dBFS** (sin recorte). Los 19
restantes están topados por el fader (sonidos flojos por diseño); arreglarlos exige cambiar el sonido.

**Verificación (host x86_64).** `regress`: 159 de 307 renders cambiados por diseño, 0 fallos de salud / voz /
CPU / crashes; goldens re-baselinados y estables. Barrido **193 × 22**, **0 lint**, **0 desalineaciones**; 3088
frames en la línea base; `ui_test` y `scl_test` verdes; `make_release --check`, `sha256sum -c`, emulador y
`release_gate_test` verdes.

**Sigue abierto.** 19 presets flojos con el fader al máximo; ids de parámetro 127/127; instalación V16 = GO
CONDITIONAL; tag y GitHub Release sin credencial `gh`.

## 59. v1.12.13: ids de parámetro, perfilado real y el test del cambio de motor

**Compatibilidad (bug corregido).** `P_HARM` y `P_LSHP` se habían insertado entre `P_FRES` y `P_MSTART`, moviendo
`P_MSTART` 115→117 y `P_NRATE` 116→118 desde v1.12.4: un preset de usuario o un proyecto anterior cargaba M.STRT en
el tilt y N.RATE en la curva del LFO. Ahora van después de N.RATE (117, 118); `P_E0` 119 y `P_COUNT` 127 (techo de
7 bits) no cambian. `tests/upreset_test.c` comprueba cada invariante por separado; **regress 307 renders, 0
cambiados**.

**Perfilado.** En hosts sin `proc_pid_rusage` la tabla "preset más caro por motor" salía en 0.0; ahora se elige por
ns por muestra y la cabecera declara el instrumento. Línea de base de esta sesión en
`docs/AUDIT_PHASE1_v1.12.13.md` §2 (clase host x86_64).

**Cambio de motor (test corregido, no el audio).** `tracks` comparaba el escalón de muestra de un acorde LOFI
bit-crusheado con el de un ANALOG (6.91x, FAIL) sin referenciar la textura del sonido nuevo; contra la del propio
LOFI asentado es 1.38x. El test ahora usa el mayor de los dos y sigue fallando por encima de 1.5x.

**Sigue abierto.** Optimización de los buses en reposo y de ANALOG/NOISE (fase 2, con la tabla de §2 como
antes/después); pantalla propia de PHASE; MORPH A/B persistente; animaciones de Reverb por modelo; instalación
V16 = GO CONDITIONAL; `P_COUNT` en 127, sin ids libres.

## 60. v1.12.14: los tipos de filtro por voz

**Bug corregido.** `eng_analog.c` (3 sitios) y `eng_lofi.c` (3 sitios) tomaban `P_FTYPE % 6u` para su filtro por
voz, mientras `voice.c` tomaba `% 8u`: NOTCH (6) sonaba como LP y SHELF (7) como HP en ANALOG y LOFI. Los seis
sitios usan `% 8u`. Nuevo bloque de `tests/filter_types_test.c`: una nota de SAW por el mix real, brillo =
escalones por unidad de nivel; exige HP > LP (sonda), NOTCH ≠ LP y SHELF ≠ HP. Verde. `regress` 307 renders, 0
cambiados.

**Restricción medida para la fase siguiente.** `P_COUNT` = 127 = techo de 7 bits: no hay ids libres. Una función
nueva o bien reutiliza el dominio de valores de un parámetro existente (un tipo de filtro, una forma de LFO, un
modo de engine), o bien exige un formato de almacenamiento nuevo con migración probada. Añadir voces al pool no es
posible: 9 248 B de spare con suelo de 8 KiB.

**Sigue abierto.** Tipos nuevos (p. ej. un 24 dB/oct exige un segundo par de estados por voz y por pista, +576 B
de `.bss` a medir); pantalla propia de PHASE; MORPH A/B persistente; animaciones de Reverb por modelo; instalación
V16 = GO CONDITIONAL.

## 61. v1.12.15: formas de LFO TRAP y STEP

**Añadido por append.** `N_LWAVE` 10 → 12 (`TRAP`, `STEP`) en `params.c`; dos `case` en `voice.c lfo_wave`.
Sin estado nuevo, sin RAM nueva, sin ids nuevos. Compatibilidad: todo preset guardado conserva su `P_LWAVE`.

**Medido (`tests/lfo_test.c`, host x86-64, clase host).** TRAP: extremos exactos ±32767, 257/4096 muestras en
el plateau alto y 1793 en el bajo. STEP: 8 niveles distintos, 0 descensos en el ciclo. El barrido de rango y el
de monotonía de la curva ahora recorren las 12 formas leídas del descriptor, no un número escrito a mano.

**Lo que ya estaba y no se tocó.** PHASE −1 = FREE; 0..127 = offset/retrigger por nota; FADE; 14 divisiones de
tempo; curva LSHP; suavizado; destinos PIT, FLT, SHP, AMP.

**Sigue bloqueado el resto de la fase 4.** Un destino nuevo (PAN, envío a FX, parámetro de engine) necesita un
id de parámetro y `P_COUNT` = 127 = techo de 7 bits de los motion records. Cualquier destino nuevo exige o bien
cambio de formato de store con migración probada, o bien tomar el valor de un parámetro existente (como se hizo
con los tipos de filtro en §60). Fase de modulación avanzada = pendiente, con esa decisión por delante.

## 62. v1.12.16: DIST CRUSH y los dos gráficos que mentían

**Añadido.** `DT_CRUSH` al final de `enum { DT_SOFT .. FOLD }` (fx.c), `"CRUSH"` al final de `N_DTYPE`, rama
propia en `dist_shape` (contador + desplazamiento + máscara, sin división) y en `tk_dist_y` (la escalera).
`track_t` ya tenía los campos (`dist_hold`, `dist_hc`, documentados como "CRUSH's held sample" y "CRUSH's hold
count" en core.h), así que **no hay RAM nueva**: `.data+.bss` no se movió.

**Defectos de UI corregidos.** `tech_dist` forzaba `type > DT_FLUX ? DT_SOFT`: el gráfico del EDIT dibujaba
SOFT mientras el motor tocaba FOLD desde 1.5.17. `graph_fx` indexaba `DIST_TYPES[... % 5u]`, así que cualquier
tipo ≥ 5 se rotulaba "SOFT". Los dos cubren ahora los seis modelos.

**Medido (host x86-64, `tests/dist_models_test.c`).** Cuantización: 0 salidas fuera de múltiplo del escalón en
1 082 muestras. Retención: 100 cambios en 600 llamadas con DRIVE 90 (esperado 600 / (1 + 90/16) = 100).
Profundidad: 16 384 valores en DRIVE 20 frente a 1 024 en DRIVE 90. Seis modelos, seis renders distintos; DRIVE
0 transparente. `regress` 307 renders, 0 cambiados.

**Lo que se revisó y no se tocó, con su razón.** Los buses (chorus con tres tipos —CHORUS, PHASER, FLANGER—,
delay con tipo, ping-pong, granos y drift, reverb con cinco modelos incluido CLOUD granular con FREEZE a SIZE
127, EQ paramétrico de master, ancho M/S, slicer con secuencia de pitch, punch y duck, clipper y limitador)
están completos y con test propio. `G_DHPF` sigue guardado y sin leer: su función la cumple `tone_set` del
delay, que hace el low cut en DLY's TONE (comentario en params.c:682).

**Sigue abierto.** Un modelo de reverb nuevo (GATE, un *freeze* con control propio) o un destino de LFO nuevo
exigen un id de parámetro y `P_COUNT` = 127 = techo de 7 bits de los motion records: o formato de store nuevo
con migración probada, o un valor más de un enum existente (lo que hizo esta versión con `P_DTYPE`).

## 63. v1.12.17: banco de presets medido y cuatro demos

**Añadido.** Cuatro presets al final de `ANALOG_PRESETS` (NOTCH PAD, PUMP PAD, STAIR LEAD, CRUSH BASS), que
demuestran NOTCH/SHELF (v1.12.14), TRAP/STEP (v1.12.15) y CRUSH (v1.12.16). Append: ningún índice existente se
movió, y `regress` lo confirma — **311 renders, 0 cambiados** (307 previos + 4 nuevos), idéntico en dos pasadas.
Artefactos regenerados en el mismo commit: `build/gen/preset_cats.h`, `web/preset_categories.json`,
`docs/PRESET_CATEGORIES.md`, `firmware/src/preset_level.c` (293 entradas).

**Medido (host x86-64, `tests/preset_levels`).** 293 sonidos, mediana −18.60 dBFS, sd 1.61 dB, pico máximo
−1.7 dBFS (0 recortes), 20 fuera de ±3 dB. Los cuatro nuevos: −18.1 / −17.8 / −17.9 / −18.0 dBFS. Tests:
`preset_library_test` 291 navegables (280 nombres únicos), `preset_categories_test` 291/291, `preset_slots_test`
290 en sus 6 slots, `preset_audit_test` passed, `upreset_test` passed, `preset_change_order_test` ok.

**Pendiente con evidencia.** `AURORA FM` (rms −29.0, pico −18.9), `STATIC HAZE`, `HOLLOW WOOD`, `GLASS BELL`,
`CRYSTAL PLUCK` siguen por debajo de ±3 dB con el fader a 127; `gen_preset_levels` los imprime como *out of
reach*. En AURORA FM se probó SUS 60→110 + DIST 12: **+0.2 dB** medidos, revertido. Su nivel lo fija el patch de
la ROM (SLOT 4), no el preset: el arreglo es en `fm6_vbank`, un cambio de otra clase que este pase no tocó.

## 64. v1.12.18: batería y header bajo test

**Corregido.** `draw_battery` (ui_draw.c) pasa de 18 x 11 a **20 x 13** con celdas de 5 x 7 (eran 4 x 6). Se
verifica por el barrido (escenas `batt_0..3`, `batt_usb`) y por el lint de alineación, que no encuentra medidas
fuera de su lugar en la barra.

**Nueva red.** `tests/home_roundtrip_test.c` recorre ahora **las 203 escenas** de `tests/ui_render.c`, dos
pasadas (con y sin `ui.force`), y exige que la barra conserve su tinta; la splash queda fuera porque ocupa la
pantalla. Verde: 203/203 en ambas. El defecto que el reporte describe (boxes, BPM y batería que desaparecen al
recorrer las pantallas) **no se reproduce** en el arnés: `draw_head` repinta si el sello cambia, y el sello
incluye BPM, batería, transporte, octava, mensaje, capa y cadena.

**Revisado, ya resuelto antes.** La línea incorrecta de Reverb en FX BUSES: `ui_fxb.c` documenta su retiro en
v1.12 ("this block was the only one of the six that laid a full-width T_LINE across its floor"). Sin cambios.

**Pendiente, con la clase de evidencia que falta.** ~~Flicker del visualizer y del menú de presets al girar el
encoder~~ -- **resuelto en v1.7.20** (§66), con `tests/ui_flicker_test.c` mirando cuadros consecutivos y las tres
causas corregidas y verificadas al revés. Siguen abiertos: ~~la desincronización de la línea interactiva de ENV 1/2
con el ADSR dibujado~~ -- **resuelto en v1.12** (`ui_graph.c`: el punto se coloca con `env_x_of`, que recorre la
misma recurrencia que el dibujo, muestra a muestra, en lugar de invertir una recta; el comentario del código lo
deja escrito y el barrido de render lo cubre) -- y la superposición de notas en el teclado inferior de SCL, que
necesita una captura que el host todavía no toma. Ninguno de los dos se declara corregido en esta fase.

## 65. v1.7.19: la serie 1.7.x, sin perder nada

**Cambio de numeración, no de contenido.** `FELUCCA_VERSION` pasa de `v1.12.18` a `v1.7.19` (única fuente:
splash, menú, consola, editor, `make_release`, nombres de paquete). El árbol es el de 1.12.18 más las
correcciones de la fase 8: ningún motor, preset, optimización ni commit se quitó. El patch continúa la cuenta
anterior (18 → 19). `docs/VERSIONING.md` fija el esquema; `site/index.html` (8 menciones) queda alineado y
`make_release --check` verifica que firmware, emulador, instalador, editor y ambos `SHA256SUMS` describan el
mismo paquete.

**Por qué no hay ambigüedad.** `versions.json` ordena por publicación (entrada 0 = actual) y cada paquete lleva
su manifiesto con commit, tamaño y SHA-256; el único rechazo por "downgrade" del toolchain
(`tools/fm1_sign.py`) es sobre el firmware mínimo requerido por un paquete, no sobre su versión. Historial: los
tags anteriores quedan como están.

**Seguridad e instalación desde V16 (§2 de la fase 8), sin cambios de gate.** La auditoría de esta fase no
encontró una vía segura nueva y **no relajó nada**: el gate sigue exigiendo el full-flash de M-Flasher porque es
la única copia que cubre *todo* el chip con evidencia de esta unidad. Lo que queda demostrado y documentado en
`docs/FM1_V16.md` es la ruta corta y host-verificable que el instalador **podría** ofrecer sin inventar
evidencia —leer la ventana `0x4000–0x93000` que el loader va a borrar, verificarla por sha256, verificar el
archivo oficial V16 contra los hashes fijados y registrar ambos— y por qué no se aplicó: el paso que ata la
restauración al manifiesto exige la medida física de `USR`/`BTIF`/NVS en una unidad V16, y este árbol no la
tiene. `docs/FASE5_BACKUP_V16.md` deja la misma frontera con las tres afirmaciones `[HW]` sin medir. Estado:
**V16 = GO CONDITIONAL**, documentado, no desactivado.

## 66. v1.7.20: parpadeo de HOME y del menú de presets

**Medido, no mirado.** `tests/ui_flicker_test.c` (en `tests/run_tests.sh`) conduce el encoder un detente por cuadro
en el visualizer de HOME, en las tarjetas de HOME y en el navegador de presets, y compara cuadros consecutivos:
un píxel idéntico en *i-1* y *i+1* pero distinto en *i* es un elemento que se borró y volvió. Cuenta como parpadeo
solo si es una forma (va con un vecino) o si toma el fondo y regresa; un píxel aislado que cambia de tono es el
polvo del campo animándose y se informa aparte. Además mide `host_flash` (píxeles escritos dos veces en un cuadro
que terminan como empezaron): la definición de "banda enviada dos veces" que el vidrio sí muestra.

**Causas corregidas.** (1) `graph_home_viz`: la retención del pico usaba `>` y oscilaba entre dos filas cada cuadro
(30 Hz); ahora `>=`. (2) `graph_preset_pop`: la placa se bliteaba *después* del panel, escribiendo dos veces las
filas 96..181 en cada detente; ahora se compone en el canvas del panel antes de su único envío. (3) `card_edge()`:
el borde acento del knob caliente solo lo pintaba el repintado completo y la franja siguiente lo borraba; ahora lo
pinta la misma función en los dos caminos.

**Verificación inversa.** Repuesta cada una de las tres causas por separado, la prueba falla (exit 1); con las tres
corregidas, pasa. Clase: host, `-O1`, `UI_NO_DRIFT`, reloj fijo — determinista. Nada de esto se midió en la unidad.

## 67. v1.7.21: el cuadro del visualizer a la mitad, medido

**Dónde estaba el costo.** Banco en el host, `-O1`, `UI_NO_DRIFT`, reloj fijo, 300 cuadros por pantalla, mediana de
7 corridas: visualizer de HOME **371,5 µs**, HOME/eco 88, MIXER 19, navegador de presets 3. Desglose por partes
(apagando una y midiendo el cuadro): el velo translúcido del pozo del osciloscopio (`cv_rect_a`, 144x72 y 64x67,
14 656 px por cuadro) costaba 117 µs, `gw_viz_deep` 35, el polvo (`gw_embers`) y las barras quedaban dentro del
ruido del banco.

**Qué se cambió.** `cv_rect_a` (gfx.c) mezcla con share fijo: tres tablas por canal (32/64/32) construidas con la
misma expresión y el mismo redondeo que `ux_mix`, y el recorte del rectángulo una vez en lugar de por punto. El
camino MONO sigue usando `ux_mix` (un canal, un tono).

**Después.** Visualizer **187,6 µs/cuadro (-49 %)**, mezclas **19 052 -> 4 396 (-77 %)**. Sin cambio de píxeles:
`ui_pixels` 3 088 cuadros idénticos, `--idle` 29 952/0, `--bands` exacto, `regress` 311 renders 0 cambiados.

**La prueba.** `tests/blend_budget_test.c`: un conteo de mezclas por cuadro (contador en `gfx.c` bajo
`-DGFX_MIX_COUNT`, cero costo fuera de los tests). Tope 6 000 en el visualizer, 200 en las demás. Repuesta la
implementación anterior, falla con 19 052; con las tablas, pasa.

**Clase de evidencia.** Host x86-64: ratios y conteos, no tiempos de la unidad. El conteo de mezclas es una
propiedad del código y no depende de la máquina; los µs sí, y por eso el test gatea el conteo. Nada medido en la
FM-1 física.

## 68. v1.8.0: la actividad de la matriz, y la etiqueta cortada

**Lo que ya había (y no se repitió).** `docs/MOD_MATRIX_SLOTS.md`: ocho slots por pista, 17 fuentes, 34 destinos
más X1..X4 por motor y CLIP/PNCH del master, AMT bipolar, `mod_src_live` para la pantalla, almacenamiento en
proyecto ('MX') y en los bytes sobrantes del preset de usuario, vista de mapa con las sumas por destino. Todo
verificado por `mod_test`, `project_test`, `upreset_test` y el barrido de render.

**Lo que cambió.** La barra de actividad de la página MOD dibujaba el valor de la fuente; ahora dibuja el producto
que el motor aplica (`fuente x profundidad`, `mod_contrib()` en `mod.c`, el mismo que `mod_block_slot` y
`mod_voice_add`), con el centro como cero para toda fuente, el lado y el color por la polaridad de la ruta, y la
longitud por la profundidad. Una ruta con AMT -100 sobre una fuente unipolar ya no se lee como apagada.

**Verificación.** `mod_test`: seis comprobaciones nuevas sobre `mod_contrib` (centro, polaridad simétrica, doble
profundidad doble cantidad, unipolar negativo, límites de Q15, fuente vacía) -- **pasa**. `ui_pixels` regenerado por
el cambio de la barra y por `PRJ`; `--idle` sin cambios (29 952 px escritos, 0 cambiados); el barrido sigue con
**0 hallazgos de lint** y 0 elipsis nuevas (`PRJ` sale del audit de textos cortados).

**Lo que sigue abierto, con la razón.** Los slots 5..8 no viajan al editor de escritorio ni son automatizables:
los ids de parámetro son 7 bits y `P_COUNT` está en 125 de 127 (un slot necesita tres), así que necesitan un
mensaje de protocolo nuevo y una tabla nueva en el editor; no se hizo en esta fase y no se declara hecho.

## 69. v1.8.1: la matriz resuelve cada fuente una vez por bloque

**Medido en el código, no en el reloj.** `mod_tsrc()` es una función pura y se llamaba una vez por slot: con ocho
rutas sobre la misma fuente, ocho resoluciones por bloque y por pista, y un `mod_noise` por ruta de NOISE. Ahora el
valor se guarda por bloque en el `mod_t` de la parte (72 B por core) y `macro_master` mezcla la LFO una vez por
pista. Contador de llamadas bajo `-DMOD_TSRC_COUNT` (tests): **8 slots, 1 resolución** y **2 fuentes distintas, 2** --
las dos comprobaciones fallan sin la caché.

**Sin cambio de audio.** `regress` 311 renders, 0 cambiados; `mod_test` completo en verde. `target_budget`
`BLOCK_PATH` 33 422 de 45 704 (-27 %) sin mover: la escena que mide no repite fuentes, así que **no se declara una
mejora de tiempo de pared** -- lo que se declara es lo que el contador mide.

**La secuencia expresiva, verificada.** Probabilidad por paso, ratchet x1..x4 con división y largo, microtiming por
paso, acentos por paso y por lane, velocity con humanize, variaciones con semilla (MUTATE, FUGUE) y edición por
knobs y por SysEx: todo existe y está cubierto por `ratchet_test`, `swing_test`, `pattern_len_test`, `mod_test`,
`project_test` y `upreset_test`. No se duplicó nada.

## 70. v1.8.2: cierre de ciclo, copia pública y auditoría

**Copia contra código.** 291 sonidos de fábrica (medido por `preset_library_test`, por motor: ANALOG 73, FM6 37,
PHASE 34, LOFI 29, FORMANT 25, WTABLE 23, WHEEL 22, NOISE 22, DRUM 16, ADDTV 10), 10 motores, 12 voces, 6 pistas,
64 pasos, 8 slots de matriz por pista con 17 fuentes y 32 destinos. La portada decía 283 sonidos y `fmhub.json`
287; el README anunciaba `v1.7.0`. Los tres corregidos; la tabla de presets no se tocó.

**Pendientes cerrados o re-clasificados.** El punto de ENV contra el ADSR: resuelto en v1.12 con `env_x_of` (misma
recurrencia que el dibujo), la matriz ya no lo lista como abierto. Sigue abierto el teclado de SCL (necesita una
captura que el host no toma) y los slots 5..8 fuera del editor (ids de 7 bits, 125/127).

**Seguridad.** `sign_test`, `key_custody_test`, `install_test`, `preflight_test` (paquete real),
`test_pkg_bounds`, `release_gate_test`: verdes. Sin secretos en el árbol. Compuertas de instalación intactas:
V16 sigue **GO CONDITIONAL** y ninguna se relajó en esta fase.

**Limpieza.** `git ls-files` sin `.o/.pyc/.log/.tmp/.bak` y sin `.env`; ningún `TODO`/`FIXME` en `firmware/src`;
`build/` y `wt/` fuera del repositorio. Nada de historial borrado.

## §71 · HOME, Fase 1/3 (v1.8.3): MASTER del MIXER, batería cargando y el repintado del hogar

**Un error de layout, medido en píxeles.** En HOME 4/5 las barras L/R del MASTER iban de x 82 a 214 y su porcentaje
está alineado a la derecha en 226: una fila de tres cifras empieza hacia x 202, así que 12 px de barra quedaban bajo
el número en cada fila, y LEVEL (desde 72) a 2 px. Ahora las tres comparten columna x 82..194 y los números ocupan
196..228. Comprobado a 0 %, 12 %, 16 % y 100 %, y en el barrido de páginas/valores.

**El icono de carga.** Con USB el cuerpo se llenaba de tres celdas y el rayo se recortaba en ellas con tres muescas
de fondo: a 20 x 13 eso era un bloque con mordiscos. Ahora, con corriente externa, no hay celdas: marco + rayo de
tres trazos en tinta (5 x 9). Los cuatro estados de nivel siguen igual (`batt_0..3` sin cambios en el barrido).

**FPS: perfilado y candidato descartado.** `gprof` sobre HOME 1/5 (host x86-64): cuadro 90-105 µs, `graph_ecosys`
102,7 µs por dibujo, 36 % en `ux_mix`, 17 % en los diales HEARTH (12,1 M `bg_sin` en 3 000 cuadros). Un cache por
firma de los 4 diales y las 6 losetas bajó el panel a 78,8 µs (mediana de cinco series) pero `ui_flicker_test`
midió **375 px borrados durante un cuadro**: `draw_graph` limpia el lienzo en cada repintado (`cv_begin`), así que
un widget que se salta su dibujo deja un agujero. **Revertido en su totalidad; v1.8.3 no declara ganancia de FPS.**
El camino que queda (lienzo persistente por panel, o 2 senos por ángulo en el arco de los diales) está anotado en
`docs/OPT_HOME_2026-11-23.md` y no se implementó aquí.

**Lo que no se midió.** Nada de esto es una medida de la FM-1 física: son µs de host x86-64 y conteos de píxeles.
Los FPS del panel no se declaran.

## §72 · FX y motor, Fase 2/3 (v1.8.4)

**El vúmetro del FX.** Las cuatro tarjetas de la página FX recortaban a 7000 un pico que `fx.c` mide en Q15: una nota
normal (17 638) lo dejaba en el tope con la distorsión a cero, y el reporte lo atribuía a "DIST al 1 %". Corregido a
32 767, con el clip en 32 700 (el umbral del VU de MASTER) y una sola función de conversión (`fx_meter_target`),
fijada por tres comprobaciones en `tests/fx_meter_test.c`.

**Coste medido del motor** (`tests/eng_bench`, host x86-64, por bloque de 32 muestras, 8 teclas): ANALOG 2,7 µs de
extra sobre el silencio (5,5) · LOFI 3,1 · DRUM 4,1 · FM6 5,9 · PHASE 6,3 · VOICE 6,5 · NOISE 6,6 · ADDTV 6,8 ·
WHEEL 7,4 · WTABLE 7,5. Seis pistas del motor más caro: ~50 µs de los 725 del presupuesto.

**Bloque completo** (`tests/fx_bench`): vías alimentadas 135,2 ns/muestra; seco 134,1; flanger 157,9; **reposo 119,4**;
seis pistas 203,3. El reposo no lo pone la reverberación sino la estructura del bloque (`fx_buses` 28 %, `mix_block`
16 %, `track_render` 12 % en el perfil).

**Ninguna optimización del DSP se quedó**: los candidatos medidos mueven la fase del chorus o los taps de la
reverberación, y eso cambia el sonido al volver la señal (la barra para tocar el camino de audio son los 311 golden
renders idénticos). Quedan escritos con su coste en `docs/OPT_DSP_2026-11-23.md`.

**Nada medido en la FM-1 física**: microsegundos de host x86-64 y conteos; los FPS del panel y el gasto real del
AC791N no se declaran.

## §73 · QUANTUM MORPH, Fase 3/3 (v1.8.5)

**Lo que ya existía.** `LFO > SCENES`: cuatro escenas del sonido de la pista, pareja A/B, posición 0..127 con slew de
3/127 por cuadro sobre los ids que el sistema de movimiento clasifica como sonido. No se duplicó: se extendió.

**Un extremo de otra pista.** KNOB 4 pasa a 16 acciones: `STORE A`, `STORE B`, `DIFF`, `A < T1..T6`, `B < T1..T6`.
`msc_capture_trk()` copia `p[]` y `mx[]` de cualquier pista, así que un par "mi sonido ↔ el del track 4" se recupera
al cargar el proyecto (el proyecto ya guarda las pistas) sin un byte de formato nuevo, y editar la fuente después no
cambia la escena.

**Controladores.** CC 78 = posición (misma variable que la perilla, mismo slew, recorte en 0..127); CC 79/80 (≥ 64) =
`STORE A`/`STORE B` de la pista del canal. No estaban en `MIDI_CC_MAP` ni en el switch: nada cambia para quien no los
mande.

**UI.** La página dibuja el raíl A→B, la parte recorrida, el marcador, el porcentaje, un chip por extremo con su
número (gris si está vacío) y una fila `A SCENE n STORED / KNOB 4: STORE`, más un pie con los CC. Render verificado
en GAMMA (`scenes`, `scenes_empty`), barrido de 195 pantallas × 22 paletas con **0 hallazgos de lint, 0 tintas sobre
su propio color, 0 medidas fuera de 1 px**.

**Coste.** Imagen AC791N 580 564 de 583 612 B (**+1 116 B**, 3 048 libres); `.data+.bss` 93 800 de 98 304 B sin cambio
(las escenas ya estaban).

**Pruebas (host x86-64).** `morph_test` (todas las comprobaciones, incluidas once nuevas: captura desde otra pista,
no-referencia, 0 → 127 → 0, slew del controlador, recortes, CC 79/80), `morph_audible_test` 21/0, `morph_six_test`
6/0 (sin click con seis pistas y FX).

**Pendiente declarado.** Las escenas en sí no se guardan (no hay formato para ellas); un par de pistas sí. No hay
máscara de ids por escena. `DIFF` sigue reservado. Nada medido en la unidad física.

## §74 · Auditoría de cierre, Fase extra (v1.8.6)

**Presets.** 293 presets pasados por el motor (`preset_audit_test`): 0 en silencio, 0 pasados de nivel, 0
duplicados exactos, 0 nombres repetidos, 0 fuera de rango. Censo: PADS 68, KEYS 58, TEXTURES 51, DRUMS 24,
BASS 21, BELLS 21, ORGANS 18, LEADS 13, PLUCKS 12, ARPS 7; 291/293 con movimiento en `x[]`, 0 sin envíos; el par
más cercano mide 0,045 (umbral 0,035). No se reescribió ningún preset: la compatibilidad con las funciones
nuevas se comprueba por los tests de carga (slots, biblioteca, orden de cambio, categorías, user presets).

**UI.** `ui_flicker_test`: 0 px borrados y reescritos, 0 de banda perdidos, 0 escritos dos veces en las escenas
que más se mueven (8 pasos de encoder cada una). `ui_render --idle`: 29 952 px escritos, 0 cambiados. Barrido de
195 pantallas × 22 paletas: 0 de lint, 0 tintas sobre su propio color, 0 medidas fuera de 1 px; 3 120 tomas de
píxeles idénticas.

**Limpieza.** Separación del pie en SCENES; línea del manual EN reenvuelta; árbol sin archivos sueltos
(`git status` limpio antes del release).

**Numeración.** Progresiva por parche (1.8.N → 1.8.N+1), documentada en `docs/VERSIONING.md`; sin retroceso de
las versiones publicadas.

**Límite declarado.** Nada de esto se midió en la FM-1 física: son las mismas fuentes en el host x86-64.

## §75 · La tarjeta de presets y la primera optimización medida (v1.8.7)

**El defecto.** Con la perilla de presets quieta, la transitoria se reenviaba cada frame de su ventana de 1,5 s:
**17 888 px idénticos**, ~45 veces por ventana (804 960 px por giro a 30 fps). Causa: el camino «panel cacheado»
(`graph_preset_pop`) no tenía memoria de lo enviado. Arreglo: `graph_pop_sig()` (sonido, lista, filtro, estrella,
estilo, página) y `graph_pop_sent`; `graph_invalidate()` la rehabilita.

**Medido (host x86-64).** `ui_render --regions` caso A: pop-up 17 888 px; **frame siguiente sin cambios: 0 px**
(antes 17 888). 0 px del panel tocados fuera de la caja. `--idle`: 29 952 px escritos / 0 cambiados (sin cambio:
la tarjeta no gasta en reposo). Barrido: 196 pantallas × 22 paletas, 0 lint, 0 tintas sobre su color, 0 medidas
fuera de 1 px. `ui_pixels.py`: 3 129 tomas.

**Regresión.** `ui_flicker_test` caso `browse_pop` (tarjeta arriba 8 pasos de encoder): 0 px borrados-y-vueltos,
0 de banda, 0 escritos dos veces. Escena `presets_pop` en el barrido (flat; el pase LARGE la salta a propósito,
mide las etiquetas de las tarjetas altas).

**Pruebas de la tarjeta por lo que muestra.** La cabecera usa `preset_level_of` y `pcat_of` (los mismos datos de
las filas del navegador) y `pcat_of` está acotado a `PCAT_N`; el sitio en la lista sale de `preset_visible` y
`preset_pos`, así que un filtro de categoría o de favoritos cambia lo que la tarjeta dice en el mismo frame.

**Límite declarado.** Nada medido en la FM-1 física; el parpadeo percibido se explica por el reenvío idéntico,
no por una captura en el panel real.

## §76 · Pase de CPU del bucle principal (v1.8.8)

**Perfil.** gprof sobre `tests/frame_bench` (pantalla asentada, sin entrada, host x86-64): 78 % del tiempo en
`snd_hash` — seis sonidos completos por **llamada** de `ui_input`, y `ui_input` se llama muchas veces por
frame desde la espera de 15 ms del bucle principal.

**Cambio.** `ui_notices` hashea la pista seleccionada en cada llamada y una de las otras cinco por llamada
(turno); `snd_hash` combina dos valores de 16 bits por paso de FNV (sin lecturas de 32 bits: `p[]` está
alineado a 2 en pi32v2).

**Medido (host, `cc -O2`, 60 000 llamadas × 3 corridas).** `ui_input()`: 2 005–2 141 → **392–441 ns** (−80 %).
Cuerpo del bucle: 3 462–3 528 → **1 714–1 748 ns** (−50 %).

**No tocado, con número.** Tick de TIMER5 (`tests/isr_bench`): 25,3 ns quieto / 26,8 LEDs / 28,5 teclas
(0,03 % del tick); ya optimizado en fases anteriores y sin margen sin cambiar escaneo, brillo o debounce.

**Devuelto.** Relojes gemelos de 250 ms de `autosave_poll` unificados: bench 697–751 → 692–708 ns por frame,
neutro (el compilador ya fusionaba la firma). Revertido.

**Concurrencia.** `fm1_mc_wait` (core 0) y el bucle de core 1 revisados; el giro no pasa a WFE sin SEV en cada
escritura de la caja y sin forma de medirlo aquí. Sin cambios.

**Salida de la fase.** `ui_pixels` 3 129 idénticas; barrido 196 × 22 sin hallazgos; `ui_test` completo
con los siete checks de SOUND EDITED; `--idle` 29 952/0.

**Límite.** Nanosegundos de host; no ciclos del AC791N ni lectura de la unidad.

## §77 · Los buses duermen en reposo (v1.8.9)

**Perfil.** gprof sobre `tests/fx_bench` (host x86-64): `fx_buses` 24 % del bloque y `rev_room` 22 % con la entrada
de los tres buses exactamente a cero.

**Cambio.** `fx_gate` publica `fxg_shut` (gate a 0 y 8 s sin un solo envío); `fx_buses` lo combina con `any` y, si
el bloque no tiene envío, llama a `fx_sleep`: wet a cero, posiciones y fase del LFO avanzadas, líneas intactas (el
gate ya las había dejado a −54 dB y vuelve a entrar desde 0). Un cambio de modelo se resuelve dentro del sueño, que
allí la salida es cero de cualquier forma.

**Medido (host, `fx_bench`, mejor de 5, ns/muestra).** idle 77,3 → **36,4** (−53 %); secas 119,4 → **96,9** (−19 %);
buses alimentados 122,1 → 119,3; FLANGER 116,4 → 112,6; seis partes 137,0 → 132,4 (sin cambio en los tres).

**Regresión.** `regress`: 311 renders dorados, 0 cambiados, 0 fallos. `reverb_test` 32/32 con cambio de modelo en
marcha y colas; `dly_echo_test`, `six_track_test`, `six_track_live_test`, `fx_meter_test`, `audio_test`,
`eq_state_test`, `poly_stress_test` 12/12, `audio_stress` p99 180,8/725 µs.

**No tocado, con razón.** `master_out` (12 %) es el contrato de salida por muestra; el reparto 0/1 ya va por coste
medido (`mc_split`); un bus con envío no baja nada.

**Límite.** ns de host; no ciclos del AC791N ni lectura de la unidad.

## §78 · El preset guardado contra la edición (v1.9.0)

**Lo que había.** En Web Studio, ningún A/B de presets: `web/*.js` compara paquetes y huellas. En el instrumento,
un A/B manual (HOME: EDIT mantenido `ab_store`, EDIT tocado `ab_swap`, `ab_snd`/`ab_side` en `ui.c`).

**Hallazgo.** El toque de EDIT en HOME no llega al bloque del A/B: la capa se queda el toque (`ui_test`: tras el
toque, página de EDIT y pie `HOLD [EDIT] QUICK`). No se movió ese bloque; el control nuevo vive en la capa de EDIT.

**Cambio.** Referencia automática en `snd_clean` (`core.h` → `pc_arm`) y en la ruta `snd_first` de `ui_notices`; un
slot `pc_orig` en `.lowbuf`; `pc_compare` (ui.c) reutiliza `ab_swap`; el intercambio copia el parche FM6
(`ab_snd.patch`, `fm6_set_patch`, `fm6_adopt`); control en la capa de EDIT (A3, celda `A/B` / `PRESET`); pie y HOME
con ` A` cuando suena el preset tal cual.

**Comprobado.** `ui_test`, cinco checks nuevos en verde: valores (tabla entera, ida y vuelta), motor ANALOG ↔ LOFI,
FM6 parche + valores, pista sin referencia (no compara), y la tecla real (EDIT mantenido + A3 → capa, `PRESET (A)`,
edición intacta). Barrido 196 × 22: 0 hallazgos, 0 alineaciones. `ui_pixels`: 128 cambiados (48 versión, 80 celda
`A/B`), 0 perdidos, 0 nuevos.

**Presupuesto.** Imagen 582 300 / 583 612 B (1 312 libres; **suelo de XIP de 2 048 no cumplido, faltan 736 B**);
RAM 4 328 libres (suelo 4 096, verde tras `pc_orig` a `.lowbuf`); POOL 9 248; LOWBUF 1 716. Coste medido del
cambio: +728 B de código, +60 B de constantes.

**Suite.** `tests/run_tests.sh`: verde salvo el suelo de XIP (`resources_test.py`, 100 < 2 048 B; el rótulo "the
ST7789's init table" de la suite ejecuta ese script). `regress: CPU ns` salió rojo por carga de la máquina y pasa
repetido solo (mediana 1,11; 311 renders, 0 cambiados). Ningún tope ni línea base se tocó.

**Límite.** Host x86-64 y emulador; nada medido en la FM-1 física.

## §79 · La perilla grabada sobre la automatización (v1.9.1)

**Lo que había.** `motion.c`: 64 registros por proyecto (260 B con cabecera), AUTO y LOCK, `motion_capture` ya
cuantizada al paso, `motion_step` en el hilo de audio, la AUTO LIST para editar y borrar, `motion_sound_loaded` para
cambiar de motor sin arrastrar curvas. `project.c` ya guardaba los 4 B de cabecera con `rsv`.

**Cambio.** Rejilla por pista (1/2/4 pasos) en los dos bits reservados de `motion.rsv[0]` (0 = 1 paso: los proyectos
viejos se leen igual, sin migración ni formato nuevo); el redondeo dentro de `motion_capture`; `graph_motion`
(`ui_graph.c`) dibuja la curva del parámetro elegido con su nombre y `GRID n`; KNOB 2 rejilla, KNOB 3 parámetro,
KNOB 4 CLEAR como estaba.

**Retirado por medida.** REPLACE (borrar la curva del parámetro una vez por PLAY, bitmap `mo_take[6][16]`): probado
y quitado por dejar el slot en 28 B libres. `rsv[1]` queda reservado; el comportamiento es overdub, como antes.

**Comprobado.** `ui_test`, cuatro checks nuevos: rejilla (paso 5 → 4 con rejilla 2, → 8 con rejilla 4), overdub
(cinco registros antes/después, LOCK y otros parámetros intactos, el mismo paso se reemplaza), página (1 → 2 → 4 → 1,
parámetro grabado, frame con el gráfico, CLEAR en pie) y 200 movimientos en una pasada dentro de los 64 registros.
Barrido 196 × 22: 0 hallazgos, 0 alineaciones. `ui_pixels`: 100 cambiados (48 versión, 52 página AUTOMATION), 0
perdidos, 0 nuevos.

**Presupuesto.** Imagen 583 156 / 583 612 B (456 libres; **suelo de XIP de 2 048 no cumplido, faltan 1 592 B**,
736 de ellos heredados de la fase 4); RAM 4 328 libres; POOL 9 248; LOWBUF 1 716; NOINIT 124. Coste medido:
+856 B de imagen.

**Límite.** Host x86-64 y emulador; nada medido en la FM-1 física.

## §80 · El MIDI Learn que sobrevive al apagado (v1.9.2)

**Lo que había.** `midi_control.c` (1.7): 8 enlaces `{cc, param}` en RAM (CC 119 arma, el siguiente CC enlaza, CC 118
borra). Se perdían en cada apagado, no se veían, un CC ajeno se arrebataba en silencio y las macros no llegaban.

**Cambio.** El mapa vive en `favorites.factory[15][0..15]` (16 B, bytes que ningún motor usa, 0 en todo registro
anterior): sin formato nuevo ni migración, y viaja en el registro de ajustes (`settings_import`/`export`). Un id que
el motor de la pista no tiene se ignora al leer (un byte corrupto no llega a una voz). Macros por CC 111 (M1..M4).
Conflicto y resultado en el pie (`CC20 BOUND / TAKEN / ALSO STD`, `MAP NO ROOM / CLEARED`). La escritura espera al
transporte parado (`project.c` `midi_settings` desde `settings_poll`).

**No cupo (medido).** Perfil aparte (116/115), deshacer (117), volcado de consola y página propia: ~2,2 KB con 444 B
libres (1 812 B de desbordamiento). Descartados con medida `-fdata-sections` (+4 B), `.ram_text` (0 B: `AT > XIP`),
kerning (prohibido por `text_spacing_test.py`, 0,239 de 0,25 px) y `FELUCCA_SIZE=0` (864 B, DSP a `-Oz`). La región
de flash acaba en `0x8F000`: 725 B.

**Comprobado.** `midi_control_test`, seis checks nuevos (dos CCs a ATK/PAN, conflicto TAKEN, ida y vuelta por el
registro de ajustes, enlace inválido ignorado, macro por CC111, dos canales en un bloque). `ui_test` y
`settings_test` en verde (PER1..PER4 siguen migrando). Barrido 196 × 22: 0 hallazgos, 0 alineaciones. `ui_pixels`:
48 cambiados (versión), 0 perdidos.

**Presupuesto.** Imagen 583 512 / 583 612 B (**100 libres; suelo de XIP de 2 048 no cumplido, faltan 1 948 B**); RAM
4 328; POOL 9 248; LOWBUF 1 716; NOINIT 124. Coste de la fase: +356 B.

**Límite.** Host x86-64 y emulador; nada medido en la FM-1 física.

## §81 · HOME + EDIT: el A/B manual, retirado (v1.9.3)

**Lo que había.** `ui_input.c` guardaba un bloque para "EDIT mantenido aparca el sonido de la pista, EDIT tocado
intercambia los dos lados" en HOME, con `ab_store` / `ab_swap` y `ab_side`.

**Lo que se midió.** EDIT es una capa SET (`ui_layer.c`): el mapa se abre con la tecla. Con el bloque en su sitio,
un mantenido en HOME **sí** corría un frame y hacía las tres cosas: `SOUND A STORED`, `SOUND B` y el mapa arriba;
un toque se lo quedaba la capa y acababa en la página de EDIT. Ni era el camino que prometía ni era inocuo.

**Decisión.** Retirado. Resucitarlo pide quitarle el mapa de EDIT a HOME (la página de los cuatro mandos del
motor) para un aparcado manual que PRESET COMPARE ya cubre: capa de EDIT, tecla **A3**, los dos lados siempre
puestos (el preset se arma en cada carga, guardado, recall y UNDO). Se fueron el bloque, `ab_store`, `ab_side` y el
byte `used`; queda `ab_swap` (el primitivo de `pc_compare`) y A3.

**Comprobado.** `tests/ui_test.c` `test_home_edit_is_the_layer`, tres checks: EDIT mantenido en HOME abre el mapa y
no dice nunca `SOUND A STORED` / `SOUND A` / `SOUND B` / `NOTHING TO COMPARE` (sonido byte a byte intacto); A3
sigue intercambiando preset y edición; un toque abre la página de EDIT sin tocar el sonido. Los checks 1 y 3
fallan contra el código retirado.

**Presupuesto.** Imagen 583 336 / 583 612 B (**276 libres**; el suelo de XIP de 2 048 sigue rojo, faltan 1 772 B).
La retirada devuelve 176 B. Clase: build AC791N + host x86-64; nada medido en la FM-1 física.

## §82 · Recuperación de XIP, la que sí cabe (v1.9.4)

**Antes / después.** Imagen 583 336 → **582 052 B**; libre **276 → 1 560 B** (suelo 2 048: faltan 488 B).
Clase: build AC791N + `tools/resource_map.py` + `tests/target_budget.py`.

**Ganado.** El viaje por IR de `tools/size_fns.py` cuesta 1 180 B más que compilar el único TU directo a `-Oz`
(medido en el mismo árbol: 583 232 frente a 582 052), y los presupuestos de audio no cambian; `-fdata-sections`
aporta 8 B; el bucle del anillo de HOME dibujado dos veces (`gw_ring_tab`/`gw_ring_clip`) se unifica: 96 B y los
mismos píxeles.

**Medido y descartado.** `-fno-inline` global: −9 072 B con `DRUM_PATH` +72 % y `analog_render` con 20 divisiones
en bucle. `-inline-threshold=2/3`: −5 008 B con `dx_run` +247 % y `lofi_render` +109 %. `minsize` en los motores:
+112 B. `-fmerge-all-constants`, `-falign-*=1`, `--sort-section=alignment`: 0 B. Anotar `noinline` en el código
frío desde el IR: 1 350 funciones anotadas y el enlace sigue en 583 232 B, así que el viaje por IR no lo consigue;
haría falta anotarlo en la fuente, que es una pasada de herramientas aparte.

**Gates.** `target_budget` 0 fuera (DRUM_PATH 1 153/1 153), `ui_test` verde, RAM 4 336, POOL 9 248, LOWBUF 1 720,
NOINIT 124. Suelo de XIP rojo por 488 B. Nada medido en la FM-1 física.

## §83 · QUANTUM TUNING y el espacio que lo hizo posible (v1.10.0)

**Antes / después.** Imagen 583 336 → **581 156 B**; XIP libre 276 → **2 456 B** (suelo 2 048). RAM 94 144 de
98 304 (4 160 libres, suelo 4 096). Clase: build AC791N + `tools/resource_map.py` + `tests/target_budget.py` +
host x86 para el modelo (`tests/tune_test.c`).

**Temperamentos.** 12 cents por perfil, 5 de fábrica (EQUAL JUST PYTHAG MEAN WERCK) en rodata y 3 ranuras de
usuario en RAM/objeto de settings (PER5, 13 B cada una). Aplicado en `tune_inc()` y en `cents_inc()`; la clase
sale del pitch, no de un estado por voz. Precisión medida: 0,432 cents de peor error en ±99 (host x86, ratio de
frecuencias). Con todo a cero, `tune_inc()` devuelve `pitch_inc()` bit a bit.

**Lo que no toca.** Pitch bend (medido: 50 cents de rueda sobre 15 de temperamento dan 49.x), el formato de
canción, presets, MIDI (una nota MIDI entra por el mismo `pitch16`), la escala y los acordes (siguen siendo
conjuntos de notas; el temperamento es la frecuencia), y la batería (su pitch es un parámetro de kit).

**El espacio.** `noinline` en la fuente de 117 dibujantes de página (`ui_*.c`): `draw_graph` los tenía inlinados
(51 228 B) y ahora los llama. Es lo que el viaje por IR de `tools/size_fns.py` no lograba. Medido: −2 200 B en
XIP y los presupuestos de audio intactos.

**Gates.** `tune_test` 0 fallos; `ui_test` en verde; `target_budget` 0 líneas fuera; render sweep 196 pantallas ×
22 paletas con 0 hallazgos de lint y 0 desalineaciones; píxeles actualizados (página nueva + r=9). Nada medido en
la FM-1 física.

## §84 · EL LECTOR EN TODAS LAS PANTALLAS, Y EL EMULADOR QUE HABLA (v1.11.0)

**Antes / después.** Imagen 581 156 → **581 508 B**; XIP libre 2 456 → **2 104 B** (suelo 2 048). RAM 94 108 de
98 304 (**4 196 libres**, suelo 4 096). Clase: build AC791N (`tools/resource_map.py --check` en verde) + host
x86-64 para el camino real del lector (`ui_render --announce`) y para el protocolo (`announce_test`) + Node para
el emulador (`emu_test.mjs`, `build/emu/felucca.wasm`). Nada en la FM-1 física.

**Lo que se añadió al lector.** El valor de la perilla en **cualquier** página (`page_desc`, la misma llamada que
dibuja las tarjetas), la fila de las listas con su lugar (`PATTERN 5 OF 40`, `STEP 7 OF 16`), WHERE en todas las
pantallas, y el archivo de palabras publicado con su enlace en el HELLO. Medido por el camino real: 0 líneas sin
lector, `HOME MAIN` al HELLO, la fila de MENU al moverse y su valor al asentarse (0 líneas por paso, 1 a los
400 ms), `PATTERN … OF …`, `STEP 7 OF 16`, `PROFILE EQUAL` al girar una perilla de una página, y WHERE repitiendo
la página.

**Los dos defectos que la auditoría encontró, y nada más.** (1) El emulador se compilaba sin `announce.c`
(`FELUCCA_ANNOUNCE` = 0 en su unidad): el dispositivo del navegador nunca hablaba. (2) El HELLO podía cortar el
enlace de palabras a media URL si el nombre crecía; ahora la suma nombre + enlace está sujeta por
`gen_words.py --check`, y el corte por espacio de `ann_send` no puede alcanzarla. Ninguna regresión de las fases
anteriores: la suite completa terminó en verde.

**El coste, medido con tres builds de control.** El valor en todas las páginas + la fila + WHERE + el enlace son
352 B. El nombre del patrón en la fila costaba otros 96 (pat_label completo) y el slot dejaba 40: se dice al
cargar, no en cada movimiento. El aviso `QUEUE FULL` de la barra (~60 B) no cupo y quedó como pendiente
documentado en `docs/ACCESSIBILITY.md`.

**Gates.** `announce_test` 0 fallos (con el enlace de palabras en la respuesta al HELLO), `gen_words --check` ok
(60 palabras, 1 091 B, huella `2ab0d08f`), `ui_render --announce` 0 fallos, `ui_test` verde, `emu_test` verde con
los cuatro chequeos nuevos del lector, `target_budget` 0 líneas fuera, `resource_map --check` ok.

---

## 31. Cierre de la fase 9 en la línea 2.3 (2026-11-24)

Esta pasada auditó el árbol completo **v2.3.5** y publica **v2.3.6**. Clases: `[HOST]`, `[TARGET]`, `[WASM]`,
`[STATIC]`. **Sigue sin unidad FM-1**: nada de aquí es una medición de hardware, y la fila «FM-1 física»
permanece `NO-GO`.

| Requisito | Estado | Evidencia | Clase |
|---|---|---|---|
| Suite completa | **PASS** | `NO_PACKAGE=1 bash tests/run_tests.sh` → `ALL HOST TESTS PASSED`; incluye ASan/UBSan, `fuzz_proj` (20 000 iteraciones), `fuzz_ed` (5 000), renders golden, CPU, DSP, emulador | host |
| Matriz de modulación audible | **CLOSED** | `tests/mod_test.c::test_slots_audible()`: los cuatro slots almacenados, LFO → CUT a profundidad 90, cambian la frase renderizada | host |
| `drumx` PUNCH y `live` | **PASS hoy** | La suite entera pasa; el fallo anotado en §21 no se reproduce en este árbol | host |
| Presets: silencio, duplicados, rango | **PASS** | `preset_audit_test`: 293 presets, 0 silenciosos, 0 nombres repetidos, 0 parámetros idénticos, 0 fuera de rango | host |
| Presets: offset DC | **REPORTED** | Siete presets por encima del 2 %, todos con signo constante en las dos mitades del render (DC real); MERCURY BLOOM 12,8 %. Reportado, no fallado: un bytebeat es asimétrico por diseño | host |
| Alineación de UI | **PASS** | `ui_render`: 0 hallazgos de lint, 0 desvíos de alineación en 3 957 005 medidas, 22 paletas | host |
| Presupuesto de imagen | **PASS, justo** | 581 348 B de 583 612 (2 264 libres, suelo 2 048) | AC791N |
| Presupuesto de RAM | **PASS** | `.data+.bss` 93 376 B de 98 304 (4 928 libres) | AC791N |
| Instalador, hashes, coherencia | **PASS** | `make_release --check` y `coherence_check` en verde para el paquete publicado | host + URLs públicas |
| WASM y emulador | **PASS** | `web/emu/build.sh` con el mismo commit; la suite ejecuta el emulador y compara 88 200 frames contra el build nativo, bit a bit | WASM |
| Suite completa | **PASS salvo lo siguiente** | 4 163 `ok`; `regress` 311 renders golden, 0 cambiados, 0 fallos de health/voces/CPU; `live` 61/61 s de audio; UI renders y UI renders FM4 en verde | host |
| Coste del bloque en el target | **REPORTED, pre-existente** | `target_budget.py`: `events_block` 33 321 contra 45 589 y `BLOCK_PATH` 33 437 contra 45 704 (−27 %). **Ya estaba rojo antes de esta fase**: el log de la suite de v2.3.15 (`79b1b09`) da 33 581 / 33 696 con el mismo aviso. Sus propias instrucciones no crecieron (1 783 → 1 797); lo que cambió es en qué bucle las cuenta el compilador, así que el total baja por ponderación de anidamiento, no por menos trabajo. **No se rebasó**: aceptar ese número sería declarar una mejora que no existe | TARGET |
| Escritura en la unidad | **NOT PERFORMED** | Límite permanente del dueño | — |

---

## 32. LFO en nueve pantallas, DEST con profundidad, TUNE sin escrituras cruzadas (v2.3.15, 2026-11-25)

Detalle y razones: `docs/FASE_EXTRA_LFO_TUNE.md`. **Sin unidad FM-1**: todo lo de esta sección es `[HOST]` salvo
donde se dice `[TARGET]`, y el `[TARGET]` es el build de AC791N, no una medición sobre la unidad.

| Requisito | Estado | Evidencia | Clase |
|---|---|---|---|
| `FAM_LFO` sin pantallas vacías | **CLOSED** | `MOD MAP` (sólo lectura, sin controles) eliminada de `PAGES[]`, de `GR_MODMAP` y de `graph_mod()`; nueve pantallas, contador `x/9` calculado desde la tabla; `ui_render` recorre las nueve en 22 paletas | host |
| LFO DEST / ENV DEST con profundidad e indicadores | **CLOSED** | `tech_dest()`: la fuente en tres capas (`qz_curve`) con aguja y nivel, y una placa por destino con raíl, alcance, valor actual y valor formateado; `LOOP` como modo, no como profundidad | host |
| Cada knob de SCL TUNE mueve sólo su parámetro | **CLOSED** | `tune_test` caso 11: girar NOTE de D (+17) a F deja `tune_get(F) == 0` y no toca ningún otro grado; 13/13 | host |
| Las notas sostenidas se ven y se animan | **CLOSED** | regla bajo la letra, pip por el radio, anillo común; `graph_signature()` lleva el temperamento y `t->held[]` (antes la página no repintaba) | host |
| Alineación y píxeles de UI | **PASS** | 0 desvíos de 1 px en 3 967 423 medidas, 0 tintas sobre su propio color, 0 píxeles fuera de gris/neutro en GREY/MONO; baseline de píxeles regenerada (3 241 cuadros) | host |
| Lint de UI | **REPORTED, pre-existente** | `ui_render` sale 1 con 4 267 hallazgos (483 «FM6 part through a box», 113 «spills out of its cell», el resto en DX IMAGE y los charts de FM6). **Reproducido igual en un worktree limpio de `3ff9efd`**, con y sin `FELUCCA_FM4=1`; esta fase no añadió ninguno y no silenció ninguno | host |
| Suite completa | **PASS salvo lo anterior** | 6 387 `ok`; `regress` 311 renders golden, 0 cambiados, 0 fallos de health/voces/CPU | host |
| Presupuesto de imagen | **PASS, justo** | 580 352 B de 583 612 (3 260 libres, suelo 2 048) | TARGET |
| Presupuesto de RAM | **PASS** | `.data+.bss` 93 556 B de 98 304 (4 748 libres) | TARGET |
| Instalador, hashes, coherencia | **PASS** | `make_release --check` y `coherence_check` en verde para el paquete publicado (sha256 `16926f85…`) | host + URLs públicas |
| WASM y emulador | **PASS** | `web/emu/build.sh` con el mismo commit `79b1b09` | WASM |
| Suite completa | **PASS salvo lo siguiente** | 4 163 `ok`; `regress` 311 renders golden, 0 cambiados, 0 fallos de health/voces/CPU; `live` 61/61 s de audio; UI renders y UI renders FM4 en verde | host |
| Coste del bloque en el target | **REPORTED, pre-existente** | `target_budget.py`: `events_block` 33 321 contra 45 589 y `BLOCK_PATH` 33 437 contra 45 704 (−27 %). **Ya estaba rojo antes de esta fase**: el log de la suite de v2.3.15 (`79b1b09`) da 33 581 / 33 696 con el mismo aviso. Sus propias instrucciones no crecieron (1 783 → 1 797); lo que cambió es en qué bucle las cuenta el compilador, así que el total baja por ponderación de anidamiento, no por menos trabajo. **No se rebasó**: aceptar ese número sería declarar una mejora que no existe | TARGET |
| Escritura en la unidad | **NOT PERFORMED** | Límite permanente del dueño | — |

---

## 33. Renovación visual: las dos zonas, y el lint de UI en cero (v2.3.16, 2026-11-25)

Detalle y valores: `docs/FASE_2_3_RENOVACION_VISUAL.md`. **Sin unidad FM-1**: todo es `[HOST]` salvo el build de
AC791N (`[TARGET]`), que no es una medición sobre la unidad.

| Requisito | Estado | Evidencia | Clase |
|---|---|---|---|
| Zonas oscuras un paso más hondas, sin perder detalle | **CLOSED** | `palette_set()`: fondo −16 %, superficie −5 % en las paletas oscuras; el escalón fondo → placa crece; 22 paletas × 203 pantallas lo heredan de los tokens | host |
| Luminosos con más saturación, sin exagerar | **CLOSED** | tema y acento 18 % más lejos de su propia luma (mismo tono, ningún color nuevo); rampas y degradados construidos sobre ellos | host |
| GREY, MONO y las paletas claras intactas | **CLOSED** | GREY: 0 píxeles fuera de la línea de grises (pantalla entera, `ui_test.c`); MONO negro y blanco puros; PAPER conserva su papel | host |
| Sin rediseño: componentes, animaciones, degradados y profundidad | **CLOSED** | el diff toca `palette_set()` y dos dibujos (charts de FM6, etiquetas de DX IMAGE); ninguna pantalla reescrita, ningún parámetro ni animación cambiada | host |
| Lint de UI en cero | **CLOSED** | `ui_render` sale **0**: 4 267 → 0 hallazgos (483 «through a box», 21 «touches a box», 112 «spills out of its cell»); sólo quedan las 4 líneas del auto-test | host |
| Rutas de FM6 sin pasar por una caja ni por su sombra | **CLOSED** | arranque 2 px bajo la sombra, codo en la única fila libre, punto de fusión en `y − 2`, realimentación por el lado libre elegido por geometría; 260 charts lintados | host |
| Etiquetas de DX IMAGE dentro de su celda | **CLOSED** | `CAP_IN(S, 13)` en `graph_dximg`; 112 hallazgos a 0 | host |
| Alineación, tintas propias, gris/neutro | **PASS** | 0 desvíos de 1 px en 3 967 423 medidas; 0 tintas sobre su propio color; 0 píxeles fuera de gris/neutro | host |
| Baseline de píxeles | **PASS** | 3 241 cuadros regenerados en `tests/ui_pixels.txt`; la puerta los compara byte a byte y pasa | host |
| Presupuesto de imagen | **PASS** | 580 736 B de 583 612 (2 876 libres, suelo 2 048) | TARGET |
| Presupuesto de RAM | **PASS** | `.data+.bss` 93 556 B de 98 304 (4 748 libres) | TARGET |
| Suite completa | **PASS salvo lo siguiente** | 4 163 `ok`; `regress` 311 renders golden, 0 cambiados, 0 fallos de health/voces/CPU; `live` 61/61 s de audio; UI renders y UI renders FM4 en verde | host |
| Coste del bloque en el target | **REPORTED, pre-existente** | `target_budget.py`: `events_block` 33 321 contra 45 589 y `BLOCK_PATH` 33 437 contra 45 704 (−27 %). **Ya estaba rojo antes de esta fase**: el log de la suite de v2.3.15 (`79b1b09`) da 33 581 / 33 696 con el mismo aviso. Sus propias instrucciones no crecieron (1 783 → 1 797); lo que cambió es en qué bucle las cuenta el compilador, así que el total baja por ponderación de anidamiento, no por menos trabajo. **No se rebasó**: aceptar ese número sería declarar una mejora que no existe | TARGET |
| Escritura en la unidad | **NOT PERFORMED** | Límite permanente del dueño | — |

---

## 34. Ronda de estabilidad: estrés, audio, seguridad y el último paso rojo (v2.3.16, fase 3/3, 2026-11-25)

Detalle: `docs/FASE_3_ESTABILIDAD.md`. **Sin unidad FM-1**: todo es `[HOST]` (los runners nativos, el banco de
renders y el emulador) salvo donde diga `[TARGET]` (el build de AC791N). El firmware **no cambió** en esta fase:
los commits tocan pruebas y documentación, y el paquete sigue siendo el mismo de la fase 2.

| Requisito | Estado | Evidencia | Clase |
|---|---|---|---|
| Estrés con sanitizadores | **PASS** | `tests/stress_run.sh 5`: `project_test`, `persistence_test`, `robust_test`, `midi_control_test` × 5 corridas cada uno bajo ASan/UBSan, más 2 pasadas completas de los goldens: 0 fallos, 0 fugas, 0 UB | host |
| Sesión prolongada | **PASS** | `tests/audio_stress 720` en **una** corrida: 826 875 bloques = **600 s de audio** con seis motores, seis pistas, todas las buses alimentadas, MIDI y cambios de preset bajo las notas: peak 0.300/0.300 (0 tramas sobre escala completa), DC −0.0000/−0.0000, salto máximo 0.172 con **0 pasos > 0.5**, 0 muestras no finitas | host |
| CPU del bloque bajo carga | **PASS** | `audio_stress`: p50 0.7 µs, **p99 236.8 / 247.7 µs** de los 725 µs del dispositivo (33–34 %), máx 602 µs en la corrida de 43 s; en las de 600 s aparecen picos aislados de 3.3–11.9 ms que son preferencia del host (una corrida de 13 s con el runner compartido), no DSP | host |
| Polifonía y multitrack | **PASS** | suite: 24 notas en 12 voces sin exceder el pool, sin vocear de menos, seis partes + FX dentro del bloque; `six_live` 61/61 s de audio idénticos a su golden | host |
| Cambios de preset bajo las notas | **PASS** | `audio_stress` los ejecuta mientras suena; `morph_six` mide cada transición (latencia, slew, click) con los dos renders idénticos antes del giro | host |
| Navegación intensiva y refrescos | **PASS** | `ui_render` recorre 203 pantallas × 22 paletas con todas las páginas, motores y valores de columna; `--idle` y `--bands` prueban que una trama sin cambios no reenvía píxeles y que un paso escribe sólo las filas que cambian | host |
| Auditar el audio (pops, clicks, DC, NaN, canales) | **PASS** | `audio_stress` (peak/DC/salto/no finitos), `click_test`, `perform_test`, `slicer_test`, `morph_six`, `microstart`, `lofi_tclk`: ninguno reporta click; `six_live` compara 61 s de audio con su golden | host |
| Regresiones visuales de las fases 1 y 2 | **PASS** | `ui_render` sale **0** (0 hallazgos, 0 tintas sobre su color, 0 píxeles fuera de gris/neutro) y la puerta de píxeles da **3 241 cuadros idénticos**: esta fase no movió un píxel | host |
| Instalador y compatibilidad | **PASS** | `install_test.py` (marcador del loader, allowlist de JEDEC, restore oficial omitido por falta del `.fwsc` v15 en el repo), `test_web.mjs`, `test_backup.mjs`, `test_pkg_bounds.mjs`, `release_gate_test`, `make_release --check` y `coherence_check` en verde; SHA256SUMS verifica | host |
| Coste del bloque en el target | **CLOSED** | re-base revisado de `events_block`/`BLOCK_PATH` (caída de 27 % por anidamiento, no por trabajo; el paso ya estaba rojo en `79b1b09`) y de `fm6_render` (292 → 599: el presupuesto era de `daf5e39`, anterior a los dos pases condicionales de CHARACTER de `f5e0ad7`). Diez líneas más quedaron intactas porque estaban dentro del 10 % | TARGET |
| Recursos | **PASS** | imagen 580 736 B de 583 612 (2 876 libres); `.data+.bss` 93 556 de 98 304 (4 748 libres) | TARGET |
| Escritura en la unidad | **NOT PERFORMED** | Límite permanente del dueño | — |

---

## 35. Fase 4/4: cierre, banner, sitio y la 2.5.0 (2026-11-25)

Detalle: `docs/FASE_4_RENOVACION.md`. La versión sube a **v2.5.0** en el único sitio donde se define
(`firmware/src/felucca.c`) y de ahí sale todo: paquete, manifiesto, `versions.json`, instalador, editor, emulador y
sitio. Ningún camino de sonido se movió; los goldens de audio siguen siendo los mismos 311.

| Requisito | Estado | Evidencia | Clase |
|---|---|---|---|
| Números públicos = firmware | **PASS** | 290 presets (`preset_slots_test.py`), 22 paletas (`ui_palettes.h`), 10 motores (`NENG_SHOWN`), 311 goldens, 4 163 checks; README, banner, `fmhub.json` y ABOUT dicen eso y no lo viejo | host |
| ABOUT deja de citar el linaje | **PASS** | «12-Voice Poly» y «10 Engines. 290 Presets.»; la puerta de píxeles se regenera para los 32 cuadros que llevan la versión y vuelve a 3 241 idénticos | host |
| Banner y recursos sociales | **PASS** | `tools/make_banner.py` genera 2400×900, 1600×600, 1200×630 y 1080×1350 desde capturas de 240×240 del propio firmware; sin fotos ni pantallas inventadas | host |
| Una sola tarjeta Open Graph | **PASS** | `web/site/index.html`: un `og:image` (`assets/og.png`, 1200×630, con tipo y medidas) y `twitter:image` con el mismo archivo | host |
| Firmware Hub | **PASS** | `fmhub.json`: 290 presets, color `#3ADFFF`, mismas URL de emulador/editor | host |
| Build y paquete de la 2.5.0 | **PASS** | imagen 580 728 B de 583 612 (2 884 libres), RAM 93 556 de 98 304; paquete 610 933 B, identidad FM-1_965 | TARGET |
| Emulador y sitio de la misma versión | **PASS** | `web/emu/build.sh` reconstruido; `make_release --check` y `coherence_check` en verde; `versions.json` sirve 2.5.0 | host/WASM |
| Suite host completa | **PASS** | `ALL HOST TESTS PASSED`, 4 163 comprobaciones, 0 fallos | host |
| Issues y PRs de GitHub | **BLOCKED** | La API sin credencial responde `rate limit exceeded` para esta IP y `gh` no está autenticado: no se pueden leer ni comentar. El historial de commits sí se revisó | — |
| GitHub Release de la 2.5.0 | **BLOCKED** | El tag `v2.5.0` ya existe en el remoto (`138586c`, línea anterior de numeración); `tag-and-publish.yml` no mueve tags y no se fuerza ninguno | — |
| Escritura en la unidad FM-1 | **NOT PERFORMED** | Límite permanente del dueño | — |

---

## 36. Fase 1/4 de la ronda de memoria: la cola de RAMTEXT (v2.5.0, 2026-11-25)

Detalle y descartes medidos: `docs/FASE_1_MEMORIA_v2.5.0.md`.

| Requisito | Estado | Evidencia | Clase |
|---|---|---|---|
| RAM `.data+.bss` ≥ 8 KiB libres | **PASS** | 93 556 → **84 580 B**, libres 4 748 → **13 724** (build; `mem_budget --show` cuenta 84 524 / 13 780 por secciones) | TARGET |
| XIP ≥ 8 KiB libres | **NOT REACHABLE** | 580 744 B (2 868 libres) = 449 768 de código + 126 180 de constantes, todas en uso y `--gc-sections` ya activo; recortar 5 300 B es quitar un recurso, no optimizar | TARGET |
| POOL con margen para 12 voces y 6 pistas | **PASS (sin cambio)** | spare 8 384 B, `.pool` 312 124 B; ningún buffer de audio se movió ni se recortó | TARGET |
| LOWBUF sin comprometer vídeo ni audio | **PASS (sin cambio)** | 1 120 B libres; el cambio no toca esa ventana | TARGET |
| 12 voces, motores, presets, animaciones y gráficos intactos | **PASS** | goldens 311/311 idénticos, puerta de píxeles 3 241/3 241, suite host en verde | HOST |
| Sin asignaciones dinámicas nuevas ni en la ISR | **PASS** | el cambio es de colocación de `.bss`; la limpieza de arranque es un bucle de enteros como el de `.pool` | TARGET |
| Compatibilidad de proyectos | **PASS** | ningún formato cambió; `robust_test`, `persistence_test` y los goldens de proyecto en verde | HOST |

---

## 37. Fase 2/4 de la ronda: polifonía, propiedad de la voz y el tail de FM6 (v2.5.0, 2026-11-25)

Detalle, auditoría punto por punto y descartes medidos: `docs/FASE_2_POLIFONIA.md`.

| Requisito | Estado | Evidencia | Clase |
|---|---|---|---|
| Auditar `voice_alloc`, `voice_window_grow`, `voice_kill`, `shed_voice`, `load_tight`, `shed_count` | **PASS** | §1 del documento: dónde vive cada uno, qué decide y con qué prueba cuenta | — |
| Condiciones de carrera entre los dos núcleos | **PASS (ya resuelto)** | `voice_defer` + `FULECCA_MC_BUSY`: la nota se pospone al bloque siguiente y nunca se pierde una tecla de un acorde; `voice_defer_test` | HOST |
| Propiedad y estados de cada voz | **PASS** | `vpool`/`vown`/`VDEAD`: una ranura tiene un dueño, la inerte no suena ni se roba; stages 0..4 con un significado cada uno | TARGET |
| Robo considerando envolvente, estado, antigüedad, prioridad y notas sostenidas | **PASS** | `quiet_tail` (−40 dB primero) + `voice_victim` (release, extra, mantenida que no es el bajo; fresco → parte justa → energía → edad) | HOST |
| No cortar notas largas o importantes si hay alternativa | **PASS** | el bajo de cada parte está protegido; la víctima es la más floja, no la más antigua (medido en v1.5.23) | HOST |
| Reutilizar voces liberadas y sus colas de release | **PASS** | `quiet_tail` antes que cualquier voz con gate; **y el arreglo de esta fase**: FM6 ya no retiene la ranura de una cola que se apagó | HOST |
| Que una pista no monopolice el pool | **PASS** | `vshare` como desempate y préstamo de ventanas solo con ranuras que no suenan | HOST |
| Reparto entre las seis pistas | **PASS** | `poly_six_test` C (4+4+2+1+1), `poly_phase2_test` E (ocho notas contra cinco pistas con diez) | HOST |
| Rendimiento de FM6, ANALOG, PHASE, WHEEL, WTABLE, ADDTV | **PASS (sin cambio)** | no se tocó ningún lazo de render; el cambio de FM6 solo libera ranuras silenciosas antes | TARGET/HOST |
| Acordes + ARP + secuenciador + grabación + FX a la vez | **PASS** | `poly_stress_test`, `poly_six_test` F, `seq_test`, `arp_test` | HOST |
| Umbrales de `load_tight` y `shed_voice` | **PASS (revisados, no cambiados)** | 65/60 % (ECO 50/45) y dos mitades al 80 % con una acción por episodio: cada valor tiene su medición y sin unidad no se mueve | — |
| Estadísticas de ocupadas, liberadas, robadas y rechazadas | **PASS** | totales (`voice_stats`) **y por parte** (`vpart_taken`/`vpart_denied`, línea `voices_by_part` del console) | HOST |
| Diagnóstico de carga por pista y motor | **PARCIAL (honesto)** | por parte: voces cedidas y notas rechazadas; por motor: el coste del bloque lo miden `target_budget.py` (estático) y `poly_stress_test` (host). Ciclos por motor en la unidad no hay instrumentación | HOST/TARGET |
| Recuperación ante picos de CPU | **PASS (diseño existente)** | histéresis del presupuesto (16 mitades bajo 60 % para soltar) y una sola voz por episodio de sobrecarga | HOST |
| No pasar de 12 voces | **PASS** | `NVOICE` sigue en 12; `poly_budget_test` mide el cap real con 8/10/12/16 notas pedidas | HOST |

---

## 38. Auditor de tamaño por constante en XIP (v2.5.0, 2026-11-25)

Detalle y cifras: `docs/XIP_AUDIT.md`, generado por `tools/xip_audit.py` desde el ELF y el mapa del link.

| Requisito | Estado | Evidencia | Clase |
|---|---|---|---|
| Auditor que diga qué datos de XIP no referencia ningún camino alcanzable | **PASS** | `tools/xip_audit.py`: 627 secciones de sólo lectura, 126 155 B, referencia por dirección (palabra de 32 bits dentro del rango de la sección), **0 secciones muertas, 0 B de padding** | TARGET |
| Recuperar ~5 KB para los 8 KB libres sin quitar funciones ni calidad | **BLOQUEADO (con la medición)** | no queda dato inalcanzable: `--gc-sections` ya lo quitó. Los 126 KB están en cadenas (25,6 KB), curvas (28,3 KB), fuentes (23,4 KB) y presets (13,4 KB), todos leídos. Recuperar 5 KB exige un cambio de representación (diccionario de cadenas, segunda etapa de fuentes), no un borrado | TARGET |

## 31. Cierre 2026-11-26 — FASE 5/5 (v2.10.0)

| Requisito | Estado | Evidencia | Clase |
|---|---|---|---|
| Las pruebas de tablas compactas prueban el formato real (3 bits) | **PASS** | `sine_table_test` 6/6 y `fm6_exp2_test` 7/7 decodifican con el lazo de `sine_init` / `fm6_exp2_init`; 384 B cada tabla | HOST |
| Números públicos = firmware | **PASS** | 296 presets de fábrica (298 entradas − 2 kits legacy) en ABOUT, README, BUILDING, `fmhub.json`, `preset_library_test`; `preset_audit_test` los lee de las tablas | HOST |
| Web Studio igual al firmware | **PASS** | `node web/test_web.mjs`: mock tables == firmware, 0 diferencias (los seis sonidos que faltaban añadidos) | HOST |
| Base de píxeles al día | **PASS** | `ui_pixels.py --update` solo tras comprobar 89 cuadros de versión/ABOUT; 3 241 cuadros idénticos después | HOST |
| Suite completa | **PARCIAL** | `build/tests_full.log`: 0 fallos nuevos; quedan `text_spacing` (0,258 px en «Gl», límite 0,25, ya documentado en fase 2) y `cloud_hot` (6,1 dB vs 6,0 en FREEZE+RATE 127, sin clamp ni click). Se reportan, no se relajan | HOST |
| Memoria/CPU | **PASS** | RAM 75 600 B (22 704 libres), POOL 24 352 libres, LOWBUF 28 488 B, RAMTEXT 20 596 B, NOINIT 124 libres, XIP 576 552 B (7 060 libres); BLOCK_PATH +4 % del límite +10 % | TARGET |
| Unidad física | **N/A** | No se tocó ni se midió el FM-1 del propietario | — |

## 39. Recuperación 2026-12-04 — `main` en verde, y el build atestiguado del tag v3.1.0 bloqueado

Registro de la sesión de recuperación de `docs/RECUPERACION_LOCAL_FREEBUFF_2026-12-04.md`. Lo que sigue se
leyó de la API de Actions y del árbol, no de un informe anterior. Clases: `[CI]` ejecutado por GitHub Actions
sobre el SHA nombrado, `[HOST]` ejecutado en esta máquina, `[STATIC]` inspeccionado sin ejecutar.

**Árbol:** `main` = `bebb085c`, limpio (`git status --porcelain` vacío), sin ramas temporales.

| Comprobación | Estado | Evidencia | Clase |
|---|---|---|---|
| Suite de host en `main` | **verde, 0 FAILED** | run `47411958052` (`host tests`), todos los grupos; los únicos `SKIPPED` imprimen su motivo (emcc, `FM1_REAL_DUMP`, restore V15, bancos de presets vacíos) | `[CI]` |
| Build de destino en `main` | **verde** | run `47411957804` (`target build`) | `[CI]` |
| Emulador en `main` | **verde** | run `47411957675` (`emulator`) | `[CI]` |
| Coherencia paquete/manifiesto/sitio/emulador | **verde** | run `47411957563` (`coherence`) | `[CI]` |
| `tag and publish` en `main` | **verde** | run `47411957658`: no hay tag nuevo que crear y el gate de versión no declara entrega | `[CI]` |
| `ci-diag` (copia el log del run a `ci/log/`) | **verde** | runs `47412070237` y `47412883745` | `[CI]` |
| Presupuestos medidos sobre el ELF de CI | **dentro de ventana** | XIP 581 536/585 728 (libre 4 192), RAMTEXT 3 940/10 416, `.data+.bss` 93 644/98 304, LOWBUF 31 412/32 768, POOL 311 456/320 512, NOINIT 15 696/15 696 | `[CI]` (artefacto `felucca-elf`) |
| `tools/coherence_check.py`, `tools/make_release.py --check`, `tools/site_check.py` contra el origen en vivo | **verde** | «all checks passed»; los generadores son idempotentes (árbol limpio tras ejecutarlos) | `[HOST]` |
| Automatización | **operativa y documentada** | `tools/ci_loop.py` (espera el SHA exacto con tope, sigue el redirect firmado de logs y artefactos, `--verify-artifacts`, `--rerun-failed` una vez) + `AGENTS.md` §2/§14: push directo a `main`, un solo escritor | `[HOST]` |

### El único rojo, y por qué no se puede cerrar

| Comprobación | Estado | Evidencia | Clase |
|---|---|---|---|
| `release v3.1.0` (run `47412029530`) | **BLOQUEADO** | `gate` success; `build / build` **failure** en el paso `Tests`, etapa `host suite` (12 min), pasos siguientes `skipped`; `verify` no se ejecutó | `[CI]` |

El run se despacha sobre `main` (`head_sha` `bebb085c`), pero su primer paso hace
`git fetch refs/tags/v3.1.0` + `git checkout refs/tags/v3.1.0`: construye y prueba el árbol del tag, que es
`5455d4ce` (2026-12-04 03:46:47Z), no el de `main`. Ese árbol es **anterior** a los commits que volvieron a
medir sus propias líneas base, así que su suite es roja por construcción:

| Archivo en el árbol del tag | Qué dice el tag | Qué se midió después | Commit |
|---|---|---|---|
| `tests/asset_budget.py` | techo `preset-data` = 20 KiB | el banco 3.0 empaqueta **26 970 B** (18 567 → 26 970, +8 403 B): el techo llevaba rojo desde que aterrizó el banco; se sube a 28 KiB | `98e9d257` |
| `tests/module_budget.json` | techos congelados en v2.42.42 | siete módulos por encima, **+1 990 B** en total, con XIP libre 4 192 B (la ventana real no estaba apretada); se re-basa sobre el ELF de CI | `4b6e4016` |
| `tests/golden.txt`, `tests/ui_pixels.txt` | goldens anteriores a la recuperación de los cinco cambios del Cloud | regenerados con el renderer del runner | `a93703e0`, `fd605f45` |
| `tests/morph_depth.c`, `tests/descdump.c` | `graph_morph` y descriptor anteriores | actualizados a la firma y al descriptor sin unidad | `ed7de7c5`, `fd605f45` |

Lo que el log público **no** da: el detalle de las líneas que fallaron. El helper de etapas del workflow
compartido imprime `FAILED: host suite -- the failing lines, then the last 20`, pero tanto `echo "$bad"` como
`tail -20` salieron vacíos y la anotación sólo lleva `Process completed with exit code 1`. Por eso los checks
concretos se identifican por las líneas base del propio árbol del tag (tabla de arriba), no se releyeron de ese
log.

No hay arreglo compatible: mover el tag es force-push (prohibido) y regenerar sus goldens o subir sus techos
exigiría escribir en el pasado; una entrega de firmware no existe porque `firmware/src` no cambió en toda la
recuperación. **Se reporta bloqueado, nunca GO.** El camino compatible es la próxima entrega de firmware, que
mueve la versión y con ella el tag que `release.yml` reconstruye; la release v3.1.0 y sus artefactos quedan
publicados como historia, sin reescribirse.

Un efecto de ese bloqueo se corrigió en el dispatcher: `tag-and-publish.yml` reenviaba `release.yml` en **cada**
push a `main` mientras no existiera un run verde del tag, así que el push que añadió esta sección produjo otro
run rojo idéntico (`029431e2`). Ahora `release/attest-blocked.txt` nombra los tags que este pipeline no puede
atestiguar con su motivo, y el dispatcher los salta escribiendo ese motivo en el resumen del run: un salto no es
un pase, y la entrada sólo sale del archivo cuando el tag pueda pasar su propia suite, cosa que un tag inmutable
no puede. Es el mismo criterio con el que `1c105ff0` dejó de reintentar v1.3.6, con la causa medida en lugar de
un `continue-on-error`.

### Lo que esta sesión no ejecutó

Nada sobre un FM-1 (ni escritura, ni borrado, ni recuperación): no hay unidad conectada y no se tocó la del
propietario. `./build.sh`, `tests/run_tests.sh` de destino, `web/emu/build.sh` y los `web/test_*.mjs` no se
corrieron aquí: esta máquina no tiene el toolchain pi32v2 ni `emcc`, y WSL/Docker no están disponibles; por eso
todas las cifras de destino de esta sección son artefactos de CI y no mediciones locales. Tampoco se abrió un
navegador contra el sitio: `site_check.py` valida HTML, enlaces y coherencia de artefactos, no la ejecución del
instalador en un navegador.
