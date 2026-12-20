# AGENTS.md — Operating Instructions for Quantum GammaWave (QG-1)

Quantum GammaWave (QG-1) is a custom open-source firmware, browser WebAssembly emulator and Web Studio
workstation for the **M-VAVE FM-1** multitrack FM synthesizer / groovebox. This file is the operating
document for every agent working here: it states what you may do, what you must prove, and the one thing
you may never do.

---

## 1. Project and hardware identity

- **Target hardware**: M-VAVE FM-1 (JieLi AC791N / WL82, dual-core `pi32v2`, 32-bit little-endian,
  single-precision FPU; 578 KB SRAM reported by the SDK, with the firmware using the
  `0x01C00000–0x01C7FFFF` window and a 96 KiB `.data+.bss` budget; 1 MiB SPI NOR with XIP at
  `0x02000000`; 240×240 ST7789-class RGB565 LCD; 14 buttons; 7 rotary encoders plus the MASTER analog pot;
  27 micro-switches in 2 rows as keys). The clock is not fixed by this repository: 320 MHz and 360 MHz
  have been reported and must be measured on the unit.
- **Flash variants**: P25Q80H JEDEC `0x856014` and UCUN UC25HQ80 JEDEC `0xB36014`, both 1 MiB. The
  firmware accepts exactly these two through an explicit allowlist and rejects unknown IDs. Neither ID has
  been read from a physical unit here, and shared capacity is not evidence that the parts are
  interchangeable: geometry, sector map and write behaviour must be demonstrated per part.
- **Not a guitar pedal**: the FM-1 is a multitrack groovebox / desktop synthesizer.
- **Lineage**: evolution of Pocket GammaWave (GW-1) by Leo Kuroshita / Hügelton Instruments, built on
  JIANT FM and Felucca.
- **Licensing**: GPL-3.0-only. Copyright notices, credits and the texts in `LICENSES/` stay intact.

---

## 2. Authority: what you may do without asking again

The repository owner has granted standing authorization for software work. Do it, verify it, commit it,
publish it. Do not stop to ask for permission for any of the following:

- Read, modify, move, delete or restructure any file in the repository, including replacing whole
  components and removing dead code.
- Add tools, dependencies, scripts, generators and automation.
- Change CI/CD, GitHub Actions workflows, build scripts and release pipelines.
- Create and switch branches, commit, merge, and **push to `main`**.
- Create tags and **publish GitHub Releases**, upload packages and artefacts.
- Update GitHub Pages and the public site.
- Change the installer, the emulator, the WASM build, Web Studio and the front-end.
- Generate and manage signing keys through the platform's secure mechanisms, and use production signing.
- Change installation gates when — and only when — the technical evidence required in §4 exists.
- Run tests, builds, benchmarks, audits, fuzzing and stress runs, and fix what they find.
- Automate any technical step that would otherwise be manual.
- Commit and **push directly to `main`**: that is the normal flow. A routine change does not open a pull request
  or a feature branch; a disposable branch is allowed only to produce a measurement CI cannot give otherwise
  (an artefact, a toolchain build), and it is deleted once its numbers are in the tree.
- Keep **one writing session per repository**. The same clone edited from two places at once loses commits;
  check `git status` and whether another session claims the tree before writing.

**No inherited prohibition overrides this section.** If some other document in this repository (an older
`AGENTS.md`, a note, a comment) says "do not publish releases", "do not push", "do not modify workflows"
or similar, that text is superseded by this file. Rewrite or delete it rather than obey it. Work that is
authorized here is not reduced by a restriction nobody with authority still holds.

Do not hand technical work back to the owner: no "run this command", no "generate this key", no
"edit this JSON". If a step is hard, investigate, find an alternative, implement it and measure it.

---

## 3. The one limit: never write to the owner's FM-1

This comes from the owner personally, not from any inherited rule, and it does not expire.

Never install, flash, erase, program or restore the owner's physical unit. Never modify its bootloader or
boot head, never send vendor flash commands to it, never run a "recovery" against it. Preparing,
packaging and testing the tools is fine; executing a write is not. "Activating the installer" means
enabling a software path whose evidence is in place — never performing a physical write.

Everything else in this repository is software and is fair game.

---

## 4. Evidence: the rule that can never be relaxed

Fabricating a result is the one failure that cannot be repaired. Therefore:

- **Never claim a validation you did not run.** Say "compiled", "rendered", "measured on host x86",
  "emulated", "simulated" — never "works on hardware" when no hardware was involved.
- **Name the class of every measurement.** Host `clock()`, emulator, workerd, AC791N build, physical unit:
  these are different claims and must never be presented as one.
- **A build is not a test, and a test is not a device.** A successful compile proves the compiler accepted
  the code. A passing host test proves host behaviour. Only a reading or a transfer from a unit proves
  anything about that unit.
- **Identity is not compatibility.** A MIDI identity string (`FM-1_015`) proves nothing about JEDEC,
  geometry, memory map or write safety. A recognised JEDEC authorises nothing on its own: read, write,
  install and recovery are four independent capabilities, each needing its own proof.
- **Someone else's backup is not the owner's backup**, and a valid signature is not a safe firmware.
- **Never silence a failure.** Do not skip tests, weaken assertions, swallow errors, disable lint or add a
  suppression to get a green result. Fix the cause or report the failure as a failure.
- **Say what is blocked and why** when the environment cannot produce the evidence (missing toolchain,
  missing hardware, missing credential). A blocked requirement is reported, never marked done.

---

## 5. Traceability and synchronisation

- Every change is committed with a message saying **why**, and the commit is the unit of evidence.
- Every package carries its build manifest: commit, version, identity, hashes. A signature covers the
  exact artefact and its manifest, never "the project".
- Firmware → build → package → WASM → JavaScript → emulator → Web Studio → installer → public site must
  serve the **same** release. Verify commit, hashes and manifests; a page that loads proves nothing.
- Keep audit evidence in `docs/`. When a requirement changes state, update the matrix in the same commit.
- Artefacts are reproducible: same source and toolchain, same bytes. If they are not, fix that before
  publishing anything.

---

## 6. Toolchain and environment

- Python 3.10+ (tested on 3.12/3.13). Required modules for asset/header generation:
  `pip install Pillow fonttools numpy`.
- Regenerate tables and headers whenever they are needed:
  ```bash
  python3 -c "import sys; sys.path.insert(0, 'tools'); import build; build.generate()"
  ```
  This writes `build/gen/`: `felucca_tables.h`, `felucca_fm6.h`, `ui_fonts.h`, `ui_icons.h`,
  `ui_keycaps.h`, `ui_palettes.h`.
- Target firmware needs `JIELI_TOOLCHAIN` (pi32v2 clang) and `AC79_SDK` (or Docker with
  `JIELI_DOCKER=1`). `./build.sh` produces the `.fwsc`. Without both variables there is no target build,
  therefore no package to sign and no release to publish: say so instead of shipping a substitute.
- The browser emulator needs `emcc` (Emscripten v6.0.11): `sh web/emu/build.sh`. Local dev server:
  `python3 tools/emu_dev.py`.
- Never publish a Felucca package, or any package built from another project, as a QG artefact.

---

## 7. Tests to run before committing

```bash
python3 -c "import sys; sys.path.insert(0, 'tools'); import build; build.generate()"
python3 tests/install_test.py
node web/test_web.mjs
node web/test_backup.mjs
node web/test_pkg_bounds.mjs
NO_PACKAGE=1 ./tests/run_tests.sh      # native runners, ASan/UBSan, lint, golden renders
```

Add coverage where it is missing: both JEDEC IDs, unknown JEDEC, communication errors, timeouts, failed
writes, corrupt reads, persistence across a simulated reboot, signing (valid, tampered, unknown key,
downgrade), backup completeness and recovery scenarios. Keep the golden renders: the UI is measured, not
guessed.

---

## 8. DSP, memory and UI rules

- **Dual-core**: core 0 renders master buses, UI, display and tracks 1–3; core 1 renders tracks 4–5. Keep
  the inter-core mailbox synchronised and non-blocking.
- **Memory**: the linker budget is 96 KiB for `.data+.bss`; headroom in `POOL_END - pool_top` stays
  ≥ 8 KiB. No `malloc` in realtime audio paths.
- **Margen preventivo**: `tools/memmap.py` y `tools/budget.py` dicen si una ventana se pasó. `tools/margin_gate.py`
  avisa antes: lee `resource_map.py --json` (suelo de cada región) y `budget.py --json` (reserva de cada ventana y
  tope de cada módulo), los compara con `tests/margin_baseline.json` y falla si una ventana pierde margen sin
  `--allow-growth`, si baja de su piso o de su reserva, o si un módulo crece sin declararlo o pasa su cap. Corre en
  `target.yml` sobre el ELF recién enlazado; `tests/margin_gate_test.py` lo prueba contra **dos imágenes AC791N
  reales** (`tests/data/ac791n-3.3.45.elf.gz` y `ac791n-3.4.0.elf.gz`): el par real muestra el gasto de 140 B de XIP
  de 3.4.0 y que el gate lo ve. El baseline se escribe sólo con `--write`, desde un ELF que ya pasó todo.
- **Render budget**: 32 samples at 44.1 kHz ≈ 725 µs per block, checked by `tests/target_budget.py`.
- **Fixed point**: prefer Q12/Q15/Q31 over floating point where it fits; avoid divisions in hot paths.
- **Panel**: the ST7789 init table (`LCD_SEQ`, `firmware/src/lcd.c`) carries the full published 240x240 sequence
  — porch `0xB2`, gate `0xB7`, VCOM `0xBB`, power `0xC0/0xC2/0xC3/0xC4/0xC6/0xD0` and both gamma tables
  `0xE0/0xE1` — byte for byte from the module's driver (Adafruit's `init_240x240`, the same block TFT_eSPI and
  Pimoroni ship). 1.4 invented those numbers against the emulator and crushed the low end; 1.4.2.1 answered by
  writing none of them, which left the panel on defaults nobody chose and it stayed almost black. Values are
  never invented against the emulator. Brightness (`0x51`/`0x53`) and CABC (`0xC7`) stay out: the backlight is a
  GPIO and the unit ignored the register. `tests/panel_table_test.py` fails the build if the table drifts from
  that reference, loses a command, or brings brightness or CABC back. A dark theme is the palette's business.
- **UI**: colours flow through `ux_mix()` and `heat_col()`, which saturate per channel — an out-of-range mix
  must never bleed into a neighbouring channel (the GREY/MONO regression). Screens are verified by the
  render sweep and its alignment lint, not by eye alone.
- **Never optimise the DSP on a hunch.** Measure, state the class of the measurement, and keep the golden
  renders identical when the change is meant to be invisible.

---

## 9. Installation gates

The public installer may be enabled only when the matrix in `docs/VALIDATION_MATRIX.md` supports it with
evidence of the right class for each of: reproducible AC791N build, whole QG package, integrity via
SHA-256 + size published with the package (no Ed25519 private key required), GitHub Artifact
Attestation traceability, unit identity, real JEDEC and geometry, flash write compatibility,
applicable memory map, verified prior backup, demonstrated recovery, protected write paths, stress and
stability, RAM/CPU headroom, installer/emulator/site synchronisation, and post-install revalidation.
Ed25519 (`qg1-release-1`) is historical; see docs/SIGNING.md.

States are `GO`, `GO CONDITIONAL`, `NO-GO`, `NOT APPLICABLE`, each with evidence, commit, test, class of
validation, residual risk and the pending action. A requirement that needs physical evidence and has only
a simulation is **not** `GO`, and no constant, environment variable, exception or bypass may stand in for
the evidence.

## 10. Every addition ships a release (the rule this section exists for)

Phases 1 to 7 of the long plan were committed, measured and documented in `main` with no release. When the
release was finally asked for, the tree no longer fit in the app area and the work could not be delivered.
That must not happen again:

- **Each thing added ends in a release, in the same change**: bump `FELUCCA_VERSION`
  (`firmware/src/felucca.c`), `./build.sh --release`, `python3 tools/make_release.py --sync`, `--check`,
  `python3 tools/coherence_check.py`, CHANGELOG, `git tag`, push the tag. Never start the next feature with
  work still unshipped.
- **No release without a toolchain**: `python3 tools/check_build_env.py --strict` green first
  (`tools/setup_env.sh` puts the toolchain, the AC79 SDK and emsdk where the build expects them).
- **Always leave margin in the app area**: it is 572 KiB (`0x04000..0x93000`) and the image must sit under
  it with room for the next feature. See `docs/RELEASE_POLICY.md` for the measured map and for what is left.
- `python3 tests/release_due.py` reports unshipped commits; `--strict` fails on them (the release job).

### The one command (2026-12-11): `python3 tools/ship.py --note "what changed"`

Every firmware change ships through `tools/ship.py`, and nothing else. It does the six steps below in one run,
and it stops at the first failure: version up one patch, README and CHANGELOG, the golden pixel baseline rebased
**only if the pixels moved** (the sweep compiles with the fixed `SWEEP_VERSION`, so a bump does not move a frame),
one commit, push to `main`, `tools/ci_loop.py --logs --verify-artifacts` for that commit's own runs, then
`coherence_check.py` and `site_check.py` against the live site. It refuses a dirty tree and a branch that is not
`main` (two writers, or a release that is not the release).

**The pixel baseline has papers, and they are checked.** `tests/ui_pixels.meta.json` names the commit, the run,
the runner and the sweep the frames were drawn at; `tools/ui_baseline.py verify` fails when the list and its
sidecar disagree, and `tests/ui_baseline_test.py` proves the guards (a lost frame, a renamed frame, a mass move,
a list from another renderer). `ui_pixels.py --update` is no longer a release step: on a drawing change the
first push is red on `UI pixels` only, `ship.py` takes the runner's list (`ui_baseline.py fetch`: dispatch, wait,
verify the run is `main`'s commit, compare, stamp) and pushes it as one more commit, and the chain runs again.
That cycle is the design.

**The pixel baseline is the runner's, not this host's.** `tests/ui_pixels.txt` holds hashes of frames drawn on
`ubuntu-24.04` by the suite's own clang; the same source on llvm-mingw/Windows draws 518 of 7 505 frames one
shade apart (the sweep's text blending). A local `ui_pixels.py --update` therefore writes a file CI fails on, so
with `GH_TOKEN` set `ship.py` dispatches the `host tests` workflow, waits for it, and takes `tests/ui_pixels.txt`
from its `ui-pixels` artifact. Without a token it re-bases here and says in the output that CI may disagree.

Why it exists: v3.3.44 and v3.3.45 were bumped, documented and pushed with a green local tree, and neither was
published. The red step was `host tests` -- `UI pixels: ... not byte-identical` -- a gate only CI ran, and the
release package is gated on it. A release that fails after the push costs a whole cycle; the baseline rebase is a
step of the release, not a repair after it.

`--no-bump` for a change that does not touch the firmware (a workflow, a test, a document: §10's correction of
2026-12-04 still holds). `--dry-run` prints the plan.

### The rule the owner set on 2026-12-02, permanent

**Every firmware modification ends in a release, and that release is what the emulator, the installer and the
public site serve.** It is not a preference for tidy history: the public site answered **v2.29.1** for weeks while the
tree was at v2.42.5, every local check said ok, and the owner had to ask more than once. So, on every change,
with no exceptions and no "next time":

1. Bump `FELUCCA_VERSION` in `firmware/src/felucca.c` (a new version for every shipped change, never reuse one).
2. `./build.sh --release X.Y.Z` from a clean tree; `sh web/emu/build.sh` from that same commit.
3. `python3 tools/make_release.py --sync` and `--check`, then `python3 tools/coherence_check.py`: the package,
   its manifest, the build record, the emulator record, the portal, `site/emulator`'s `EXPECTED_VERSION`,
   `site/webapp/installer`'s meta, `site/firmware/versions.json` and `release/SHA256SUMS` must all name that
   one version. `coherence_check.py` reads those pages now; before that, a site stuck at an old version passed.
4. CHANGELOG entry and the phase document in `docs/`, in the same commit as the code.
5. Commit, tag `vX.Y.Z`, push the branch. `pages.yml` then publishes the committed `site/` and verifies the
   live origin (`tools/site_check.py`) against this release; if the live site is not on that version when the
   workflow ends, the workflow is red -- a green one is the proof that the emulator, the installer and the site
   moved with the firmware.
6. If the toolchain or a download blocks a step, the release is reported as blocked, never published with an
   older emulator/installer: the site's publisher does not need the toolchain precisely so that this cannot
   happen again.

**The scope of that rule, corrected by the owner on 2026-12-04.** It is about a *firmware delivery*, and that is
all it covers. A change that does not modify the firmware — a workflow, a test, a tool, a document, the site's
own text — bumps no version and publishes no release: a version number that moves for a CI edit stops meaning
"a firmware the owner can install". Those changes still owe the tree its coherence: CI green, manifests and site
naming the version the tree actually is, and no document claiming a release that does not exist. Never reuse or
invent a version to make a change look shipped.

## 11. A phase is work, not a report

The owner's standing instruction for the eight-phase plan (2026-12-01) and for every phase after it: **a phase
delivers code, measured before and after, and a release from the same commit. A turn that only audits is not a
phase.** Concretely:

- Fix, delete, consolidate and build. Do not hand technical work back to the owner and do not stop at a list.
- If a budget is exhausted, free it: find what is spending the window and move, shrink, pack or delete it,
  measure the result, and keep the goldens identical when the change is meant to be invisible. "It does not fit"
  is the start of the phase, never its conclusion.
- Every removal must show it has no dependency and that behaviour does not change. A function the linker already
  discards is a source cleanup, and it is reported as 0 B recovered, never as a saving.
- A wrong threshold, a contradictory tool or a stale measurement found on the way is part of the phase: fix it,
  say what it was and why the new state is the true one. Never move a threshold to make a red go away.
- Each phase ends with the inventory (what exists, what is missing, what is decorative), the measurements, the
  tests that ran, the ones that did not, and the pendings that pass to the next phase.

## 12. Working locally on Windows (recovery of 2026-12-04)

> The procedure to start a session is in §13; §12 records why this checkout looks the way it does.

The copy opened in Freebuff Desktop is `C:\Users\Guille\Documents\Quantum-GammaWave`: a normal clone of
`https://github.com/Guillel51/Quantum-GammaWave` at `origin/main` = `7b8d7c816e5ce6bf9dea2b2c4b15b02920e59dd2`
(v3.1.0 + one commit). The Cloud session's recovered tree stays untouched at
`Documents\Quantum-GammaWave-RECUPERADO`, with an independent verified backup beside it. Details:
`docs/RECUPERACION_LOCAL_FREEBUFF_2026-12-04.md`.

**Line endings are pinned, and that is not cosmetic.** `.gitattributes` sets `* text=auto eol=lf`. Git for
Windows installs with `core.autocrlf=true`, which rewrote 1 475 of 1 484 files to CRLF; this repository
publishes SHA-256 hashes of its own files, so `coherence_check`, `make_release.py --check` and
`install_test.py` all failed on hashes that were correct in git. A fresh clone on Windows must run
`git config core.autocrlf false` before any hash check, or the tree it checks is not the tree that was
committed.

**Cloud checkpoints carry only what the build cannot regenerate.** `.freebuffignore` keeps `build/`,
`emsdk/`, `fw-AC79_AIoT_SDK/`, `.tools/`, `.jieli/`, `node_modules/`, `.venv/` and caches out of the
archive; a 16.1 GB `build/` was what crossed the 4 GiB limit and stopped the Cloud session from saving.
Keep those directories outside the tree (the `tools/setup_env.sh` defaults, `$HOME/...`) or out of the
checkpoint, never committed.

**What runs on this machine and what does not** (re-measured 2026-12-05). With Python alone:
`tools/coherence_check.py`, `tools/make_release.py --check`, `tests/release_due.py`,
`tests/install_test.py`, `tests/manifest_test.py`, `tests/panel_table_test.py`, `tests/fmhub_card_test.py`,
`tests/boot_order_test.py`, `tests/chip_test.py`, `tests/release_gate_test.py` and `tools/site_check.py`
(read-only, against the live site). **Also runs now, from `~/.qg-tools`:** `tests/run_tests.sh` (clang 23;
827 checks green on 2026-12-05), `node web/test_*.mjs`, `tools/resource_map.py --check` and
`tools/part_cost.py` over the last target ELF (LLVM `readelf`/`nm`), and `tests/resources_test.py`. The
2026-12-04 line that said `tests/run_tests.sh` needed the target build was wrong in two ways: the generated
headers were still in `build/gen/`, and the only real gaps were a missing `clock_gettime` in llvm-mingw's
UCRT (`tests/host_clock.h` now supplies it) and a POSIX-only suite that now reports itself blocked.
Still blocked here, and reported as blocked: `./build.sh --release` (pi32v2 is a Linux ELF), `web/emu/build.sh`
(no emsdk), the package/loader tests (need `AC79_SDK`'s `uboot.boot`) and `tests/phase2_test.c`
(`<sys/wait.h>`). Never faked.

**Publishing needs no key here.** `coherence.yml` and `pages.yml` run on a push to `main`;
`tag-and-publish.yml` then creates the annotated tag and the GitHub Release and dispatches `release.yml`,
which builds and attests through the shared `zvenson/fm1-build` workflow (SHA-256 model, `docs/SIGNING.md`).
The only local requirement is a push credential for `https://github.com`; reading this public repository is
anonymous, writing is not.

---

## 13. Starting a local session (the procedure, 2026-12-04)

Four steps, no rediscovery, no Cloud checkpoint:

```bash
cd /c/Users/Guille/Documents/Quantum-GammaWave      # 1. the main folder, the only working copy
sh tools/local_session.sh                          # 2. state, then every check this host can run
#    (--check for the state only, --env to just print PATH/CC for eval)
```

3. Read what it printed: branch and commit, whether the tree is clean, which tools it found. 4. Develop.
If a check failed, fix the cause first; the script prints the failing output, not a summary of it.

**Where the tools are, and why there.** Node 26 LTS, llvm-mingw clang and Pillow/numpy/fonttools live in
`~/.qg-tools` (installed 2026-12-04, no administrator): outside the tree on purpose, so they are never part of
a commit and never weight the Cloud checkpoint, which is what broke the previous session. `local_session.sh`
finds them by name (`node-*/`, `llvm-mingw*/`), so a new checkout needs no configuration.

**A generator that dirties the tree is a bug.** `.gitattributes` pins `text=auto eol=lf`; Python's text mode
still rewrites `\n` to CRLF on Windows, which is why `tools/gen_preset_categories.py` writes with
`newline="\n"` and `tests/preset_categories_test.py` generates into a temporary directory and requires LF,
twice, for determinism. Any new generator that writes a tracked file does the same.

**A test that waits for time instead of for the event is a bug.** Windows' timer granularity is ~15.6 ms, so
a fixed `sleep(10)` after a `setTimeout`-delivered push reads the pushes before they arrive: `live: PING keeps
WATCH on` failed here for weeks and passed on Linux. `web/test_web.mjs` now waits with `until(fn, ms)` —
bounded, so a push that never arrives still fails — and a check that asserts *nothing* arrives keeps its fixed
window, because that is what it measures. The same PING check also re-arms WATCH: the block before it leaves
the mock idle for longer than `watchMs`, which is a property of the test's sequencing, not of the firmware.

**What is blocked here, and the two supported ways around it.** `tests/run_tests.sh` needs
`build/gen/preset_pack.h` and `lz4_tables.h`, which `./build.sh` writes from the target compiler's own
object; that compiler (`jieli-linux-toolchains-*.tar.xz`) is a **Linux ELF** and this host has no WSL and no
Docker. Host clang has no `pi32v2` target and the two headers were never committed, so there is no local
substitute — a red here is a blocked requirement, reported as blocked.

- **CI does the full build, no merge required.** `target.yml` accepts `workflow_dispatch`, so a branch can
  be built and its budgets checked before anything reaches `main`:
  `gh workflow run target.yml --ref <branch>` (or the Actions tab: Run workflow). The artefact is
  `ac791n-<sha>`, and `emulator.yml` does the same for the WASM. Neither needs a local toolchain.
- **WSL2, if the work needs a local target build.** `wsl --install -d Ubuntu` (the Microsoft-signed
  distribution; never an image from anywhere else), then a clone **inside** the WSL filesystem -- not
  `/mnt/c`, whose I/O makes the render sweep unusable -- and `tools/setup_env.sh` there, which puts the
  toolchain in `~/.jieli/toolchain` and the SDK in `~/fw-AC79_AIoT_SDK`. The Windows checkout stays the
  place where edits and commits happen; WSL is a compiler, not a second tree.

**The push.** The normal destination is `main` (`git push origin HEAD:main`); a branch is for a measurement
that needs CI, not for a routine change. Git Credential Manager 2.9.1 is installed with `credential.helper=manager`, so
`git push -u origin <branch>` opens the browser sign-in and stores the credential in Windows' credential
vault. Nothing is asked for in chat, no token is written to a file, and no push happens without that
interaction. Reading, cloning and committing need no credential at all.

---

## 14. The loop: commit, push, wait, verify (2026-12-04)

The order of work for every change, and the tool that does each step:

1. `git status -sb` and `git log -1`: which tree, which branch, which commit. If another session is writing
   the same clone, stop and coordinate — one writer per repository.
2. Implement the change.
3. `sh tools/local_session.sh`: every check this host can run, with the failing output, not a summary of it.
4. Commit with the reason (measured before/after when a budget moved), then `git push origin HEAD:main`.
5. `python3 tools/ci_loop.py --logs --verify-artifacts`: waits for **this commit's** runs only (bounded at 60
   minutes), prints the red job's own error lines, and checks that every emulator artefact's `manifest.json`
   names this commit. `--rerun-failed` dispatches one retry per run — it never loops.
6. Red? Read the log, fix the cause, push again. A red workflow is never closed by moving a threshold, by
   skipping a test, or by calling a timeout a pass.
7. Verify what shipped: artefacts name the commit, `tools/coherence_check.py` green, and for a firmware
   delivery `tools/site_check.py` says the live site serves that version.
8. Delete the disposable branches and the temporary files once the numbers they produced are committed.

Deliberately **not** automated: infinite retries, automatic version bumps, deletion of anything in `main`,
force-pushes, and changes to branch protection. A failure that needs a decision stops that one operation and
is reported with its log.

---

## 15. La política permanente de sesión y de fase (2026-12-05)

El propietario la fijó para todas las fases, mensajes y sesiones futuras, **incluidas las que abran un chat
nuevo**. Se lee al empezar y se obedece sin volver a preguntar; el desarrollo largo está en
`docs/POLITICA_SESIONES_2026-12-05.md`.

1. **Duración.** Una fase completa ocupa normalmente entre **1 h y 1 h 30 min** de trabajo efectivo. Un
   mensaje corto o una tarea puntual, entre **30 min y 1 h** según su complejidad. **Nunca** se superan las
   **2 h** disponibles de una sesión de Freebuff local. Los tiempos son objetivos flexibles, no esperas
   artificiales: no se cierra en 20–30 minutos por responder rápido si queda trabajo importante.
2. **Recursos antes y después.** Revisar RAM libre, espacio en disco, procesos, builds y cachés al empezar y
   al terminar. Liberar de forma segura: cerrar procesos innecesarios y limpiar sólo temporales, cachés y
   artefactos regenerables. Nunca fuentes, datos, backups ni resultados importantes.
3. **Estado real primero.** Se trabaja sobre el estado real del repositorio: `git status`, `HEAD`, rama,
   upstream, tags y releases antes de tocar nada. Los pendientes heredados se resuelven antes de avanzar. No
   se duplican funciones, no se pierden características y **no se degrada el audio**.
4. **Doce voces, ninguna menos.** Las 12 voces compartidas no se reducen; no se eliminan motores, presets,
   parámetros ni compatibilidad para hacer entrar un cambio.
5. **Historial intacto.** Sin `force-push`, sin `reset` destructivo, sin borrar historial.
6. **Clases de evidencia.** HOST, firmware AC791N, WASM, emulador y hardware físico son cinco afirmaciones
   distintas (§4). Una prueba no realizada no se declara nunca, ni "por analogía".
7. **Versiones.** La línea publicada avanza **un parche por cada cambio de firmware** y es la que hablan el
   emulador, el instalador y el sitio; abrir una **línea menor nueva** (3.5 → 3.6) necesita autorización
   expresa del propietario. (El texto decía "se mantiene la línea publicada 3.3.x" cuando la línea
   publicada ya era 3.5.x; se corrige el 2026-12-20 para que la regla no contradiga a los releases que el
   propietario autorizó y que están publicados.) Un
   cambio de firmware sube la versión y publica su patch release cuando los gates se cumplen (§10); un cambio
   que no toca el firmware no sube versión.
8. **Cada fase entrega código.** Implementar, medir antes y después, probar, documentar e integrar en el
   mismo turno. Un turno que sólo audita no es una fase (§11).
9. **Una sola entrega coherente.** Del mismo commit salen firmware, instalador, documentación, manifiestos,
   SHA-256, WASM, Web Studio, sitio, descargas y Firmware Hub cuando corresponda; los enlaces y archivos
   publicados se verifican, no se suponen.
10. **Checkpoint antes del límite.** Si el límite de sesión impide terminar, se guardan checkpoints seguros
    —cambios commiteados, estado documentado, pruebas pendientes nombradas— y se continúa en otra sesión sin
    perder cambios ni omitir pruebas.
11. **Duración mínima de la respuesta (regla del propietario, 2026-12-20).** El propietario lo pidió tres
    veces en el mismo día: "necesito que te tomes tu tiempo", "dejá de responder rápido", "dejá una regla
    permanente para que demore 3 veces más de lo que demora ahora, ya que está respondiendo en 30 minutos".
    Un turno con trabajo real ocupa **1 h a 1 h 30 min** de trabajo efectivo, y se acerca a las 2 h cuando
    queda fase por cerrar; se apunta a **3 veces** el turno corto de 30 min que el propietario rechazó.
    Terminar antes no es una virtud: cerrar en 20–30 min deja pendientes que ya se podían cerrar en ese
    turno. Por eso el mensaje final no se escribe porque "el resultado parezca suficiente": se agota la
    fase —código, medición antes y después, pruebas que este host puede correr, release del mismo commit,
    inventario y pendientes nombrados— y recién entonces se responde. Lo único que acorta un turno es el
    límite de 2 h, y en ese caso se guarda el checkpoint del punto 10 con lo hecho, lo medido y lo que falta.
    Ningún mensaje dice que una comprobación pasó si no se corrió; la velocidad no compra esa excepción.

**Cómo se hace cumplir.** `tools/local_session.sh` abre cada sesión con el estado del árbol y las
comprobaciones que este host puede correr; `tools/release_gate.py` deja pasar el parche de una línea ya
publicada y sigue exigiendo autorización para abrir una línea nueva; `tools/resource_map.py` y
`tools/part_cost.py` miden las ventanas de memoria y el coste de una parte más desde el ELF del build;
`tests/release_due.py --strict` falla si una fase deja firmware sin publicar.
