<div align="center">

![Quantum GammaWave: the firmware's own HOME screen beside the name, in the QUANTUM palette](assets/branding/quantum_banner.png)

# QUANTUM GAMMAWAVE

**Five synth tracks and a drum machine. Twelve voices. Ten engines. One M-VAVE FM-1.**

`v3.3.15` · identity `FM-1_965` · GPL-3.0-only · JieLi AC791N · 240 × 240

[**Portal**](https://guillel51.github.io/Quantum-GammaWave/) ·
[**Web Emulator**](https://guillel51.github.io/Quantum-GammaWave/emulator/) ·
[**Web Studio**](https://guillel51.github.io/Quantum-GammaWave/webapp/editor/) ·
[**USB Installer**](https://guillel51.github.io/Quantum-GammaWave/webapp/installer/) ·
[**Releases**](https://github.com/Guillel51/Quantum-GammaWave/releases)

</div>

![The firmware's HOME screen: orbital system, spectrum with the filter curve, encoder row and the five-track strip](assets/screenshots/quantum_01_home.png)

*Rendered by the firmware's own drawing code at 240 × 240. Every image in this README comes from that code; there is no mock-up of the instrument, no photograph of a device this project does not have, and no illustration of a panel it does not draw.*

## What it is

Quantum GammaWave (QG-1) replaces the stock firmware of the **M-VAVE FM-1** — a desktop groovebox with a
240 × 240 screen, fourteen buttons and seven encoders — with an instrument: five synth tracks plus a drum lane, twelve shared voices
and ten synthesis engines, sequenced, played and mixed on the unit itself. Real DSP, no samples, no streaming,
no computer in the loop.

It is one ecosystem built around that firmware:

| | |
|---|---|
| **Firmware** | what the FM-1 runs: engines, sequencer, effects, UI, MIDI |
| **[Web emulator](https://guillel51.github.io/Quantum-GammaWave/emulator/)** | the same sources compiled to WebAssembly: the panel, playable in a browser |
| **[Web Studio](https://guillel51.github.io/Quantum-GammaWave/webapp/editor/)** | edits the real sound over Web MIDI / SysEx, with a live view of the panel |
| **[USB installer](https://guillel51.github.io/Quantum-GammaWave/webapp/installer/)** | checks the package's SHA-256 and size, and the flash chip, before it enables INSTALL |
| **[Portal](https://guillel51.github.io/Quantum-GammaWave/)** | current screens, download, documentation, preview channel |

The identity is part of the instrument: a 240 × 240 panel drawn entirely by the firmware, twenty-one live
palettes (24 defined in the table, AMBER, ICE and VIOLET retired; each a set of named roles, not a
colour filter), a starfield
and orbital HOME that answers the tracks,
and one type and one grid across every page. None of it is a bitmap pasted from a design tool — the pixels are
code.

## The panel

| HOME | EDIT · ANALOG | FM6 |
|---|---|---|
| ![HOME](assets/screenshots/quantum_01_home.png) | ![EDIT ANALOG](assets/screenshots/quantum_02_edit_analog.png) | ![FM6 algorithm](assets/screenshots/quantum_03_fm6_algorithm.png) |
| **SEQUENCER** | **SEQ ROLL** | **MIXER** |
| ![Sequencer](assets/screenshots/quantum_05_sequencer.png) | ![Seq roll](assets/screenshots/quantum_06_seq_roll.png) | ![Mixer](assets/screenshots/quantum_13_mixer.png) |
| **DRUM-X** | **MOD MATRIX** | **FX RACK** |
| ![Drum-X](assets/screenshots/quantum_07_drum_x.png) | ![Mod matrix](assets/screenshots/quantum_09_macro_layer.png) | ![FX rack](assets/screenshots/quantum_12_fx_rack.png) |
| **SCALES** | **ARP** | **VISUALIZER** |
| ![Scales](assets/screenshots/quantum_15_scales_chords.png) | ![Arp](assets/screenshots/quantum_16_modern_arp.png) | ![Visualizer](assets/screenshots/quantum_18_fullscreen_visualizer.png) |

Full-screen captures at 240 × 240, scaled ×3 for GitHub, are in [`assets/screenshots/`](assets/screenshots/);
the site serves its own set from the same renders.

## Engines

Ten engines, all digital, edited from the panel (`EDIT`) and from the Web Studio:

| Engine | What it is |
|---|---|
| **ANALOG** | virtual analog: two oscillators, sub, noise, ring, filter, drift |
| **FM6** | six-operator FM, 32 routings, feedback |
| **PHASE** | phase-distortion, CZ-style, two lines |
| **WHEEL** | tonewheel organ: nine drawbars, percussion, click, drive, rotary |
| **VOICE** | formant / vowel synthesis |
| **LOFI** | reduced-rate and reduced-depth digital, retrigger and clock |
| **DRUM-X** | drum synthesis: twelve kit lanes, per-hit tune and decay |
| **NOISE** | noise-based percussion and textures |
| **WTABLE** | wavetable: eight frames morphed by hand, LFO or envelope |
| **ADDTV** | additive: eight partials, each with its own phase and decay |

**309 browsable factory presets** across the ten engines, plus the two pre-1.6 DRUM kits kept as legacy entries so
an old project loads the sound it saved: 311 entries in the engine tables, counted by `tests/preset_audit_test`
(0 silent, 0 repeated names, 0 exact duplicates, 0 out of range at the time of writing).

## Voices, tracks and CPU

The instrument has **five synth parts** (`NPART 5`) plus the drum lane, and **twelve voices** shared by all of
them. `LOAD` changes how much the unit renders, never how many tracks exist:

| Setting | Voices and effects |
|---|---|
| **FULL** | everything as set: the full effects chain, animation on, 8 voices across the tracks |
| **LITE** | no animation, SHIMMER and CLOUD play as ROOM, RESO as SPRING |
| **ECO** | as LITE plus: every reverb is a spring, no slicer, no chorus, at most 4 voices per synth part and 6 between all tracks |

Twelve voices are shared by the parts, with psychoacoustic stealing: a released tail about to die goes first,
then the quietest note, and the lowest held note of a POLY part is protected. The policy is selectable
(release, quietest, oldest, hybrid; automatic by default) and the suite checks that the bass note survives in
all of them. Core 0 renders the master buses, the UI and tracks 1–3; core 1 renders tracks 4–5.

## Sequencing and performance

- **64 steps a track**, five synth tracks plus the drum lane, with per-step velocity, gate, timing, ratchet, conditions and parameter
  locks.
- **Patterns** per engine with `PATTERNS`, and **MUTATE** to vary what is already playing.
- **ARP** with modes, octaves, walk and chord memory; **SCALES / CHORDS**; **STRUM**; **ROLL**.
- **Songs**: sixteen chain rows of sections with their bar counts.
- **Punch-in FX** on the fly: stutter, arp repeat, half tempo, octave, random, decay and more.
- **Live recording**, per-track mute and solo, and a **GLO** layer that recalls a whole performance state.

## Effects

- **Five reverbs**: ROOM, SPRING, SHIMMER, RESO and CLOUD, each with its own decay and mix.
- **Delay** with its own bars, **chorus**, and a **slicer** that plays recorded material back in time.
- **Parametric master EQ** with a graphic display, a **limiter**, and **duck** / **punch** on the master bus.
- Per-track sends, an FX rack per track, and a mixer with six channels.

## Interface

- **HOME**: five screens. **MAIN** is the system — a star, five orbits and five worlds in a 91 × 55 px bay,
  each answering its tracks and its own touch, under the galaxy band; **VISUALIZER** is the full-screen scope;
  **OVERVIEW** the part at a glance; **MIX** the six channels; **PERFORM** the live settings. The footer counts
  them (`HOME n/5`).
- **Pages** for each engine, the FX rack, the mixer, the sequencer, the presets, the master bus, MIDI, the
  console and the preferences, on a 240 × 240 panel with fourteen buttons and seven encoders.
- The whole UI is rendered by the firmware sources and checked by the render sweep and its alignment lint; the
  golden renders are the reference, not a screenshot taken by hand.

## Accessibility

Quantum GammaWave speaks to the **FM-1 Screen Reader**
([charlesvestal/fm1-reader](https://github.com/charlesvestal/fm1-reader)) over USB-MIDI: the screen's name when
it changes, a HOME card's value and unit as its knob turns (once it settles, as the protocol asks), the sound a
track loads, and everything the top bar says. Nothing is sent while no reader is listening, so a DAW on the same
port never sees a byte, and the audio path gains no call. What is announced, what is not, what it costs and how
to test it: [`docs/ACCESSIBILITY.md`](docs/ACCESSIBILITY.md).

## MIDI, projects and tools

- **USB-MIDI** in and out, with channel routing, a selectable track, and **SysEx** for the Web Studio and for
  backup / restore.
- **Projects**: song slots, patterns, automation, mixer and sound, saved and loaded on the unit.
- **Web Studio** edits the real sound over Web MIDI, and its hardware view shows the panel live.
- **Backup and restore** read the unit's flash through the loader.

## Hardware

| | |
|---|---|
| Device | M-VAVE FM-1 (desktop groovebox / synthesizer) |
| SoC | JieLi AC791N / WL82, dual-core `pi32v2`, single-precision FPU |
| Memory | 578 KB SRAM reported by the SDK; the firmware keeps `.data + .bss` inside 96 KiB |
| Flash | 1 MiB SPI NOR, XIP at `0x02000000` |
| Panel | 240 × 240 ST7789-class RGB565 |
| Controls | 14 buttons, 7 rotary encoders, the MASTER pot and 27 micro-switch keys |

Only two flash parts are accepted by the loader — P25Q80H (`0x856014`) and UCUN UC25HQ80 (`0xB36014`) — and an
unknown part is refused before anything is erased.

**Stock firmware.** The installer recognises M-VAVE's official **V15 (`FM-1_015`)** and **V16 (`FM-1_016`)**
releases, pinned by SHA-256 and by the layout measured from each file, and installs over either of them; a unit
running either one can also be returned to its pinned official file. What was verified on a host, and what still
needs a unit, is in [`docs/FM1_V16.md`](docs/FM1_V16.md).

## Installing

The installer is a web page that talks to the unit over USB-MIDI, and it is the only write path:

1. Open the **[installer](https://guillel51.github.io/Quantum-GammaWave/webapp/installer/)** in Chrome or Edge,
   with a data cable (not a charge-only one).
2. It re-hashes the package (**SHA-256** + size), holds it to the published record and the version floor, and
   verifies the firmware hashes inside it. The installer names the exact file, size and SHA-256 it is about to
   write. It ships **unsigned by design**: that is integrity, not authenticity, and the page says so instead of
   implying a signature. If anything fails, INSTALL stays disabled and the page says why.
3. The loader reads the **real flash chip** on the unit and refuses anything but the two parts above.
4. The write covers `0x04000–0x92FFF`; factory data is preserved, and the loader is the recovery path.

**Before you write:** keep a backup of your unit, and read
[`FM1_INSTALLATION_SAFETY_AUDIT.md`](docs/history/FM1_INSTALLATION_SAFETY_AUDIT.md). The installer never writes
without your confirmation, and there is no secure boot on this hardware — a verified package is not a guarantee
about a particular unit.

## Building from source

```sh
# target firmware (JieLi pi32v2 clang + the AC79 SDK)
JIELI_TOOLCHAIN=/path/to/toolchain AC79_SDK=/path/to/AC79_SDK python3 tools/build.py

# the 10-voice profile, and a pool size other than the default
FELUCCA_VOICES=10 python3 tools/build.py
FELUCCA_VPOOL=18 python3 tools/build.py

# the host suite: golden renders, voice / routing checks, UI, fuzzers, ASan/UBSan, CPU budget
NO_PACKAGE=1 sh tests/run_tests.sh

# the browser emulator (needs emcc)
sh web/emu/build.sh
```

`build.sh` produces the `.fwsc` package. See [`BUILDING.md`](BUILDING.md) for the full setup and
[`docs/`](docs/) for the audits, the validation matrix and the memory baseline.

## Documentation

| | |
|---|---|
| [`docs/MANUAL.md`](docs/MANUAL.md) | the instrument, page by page |
| [`docs/VOICE_POOL.md`](docs/VOICE_POOL.md) | how the 12-voice pool works and what it measured |
| [`docs/OPTIMIZATION_BASELINE.md`](docs/OPTIMIZATION_BASELINE.md) | the memory regions and their floors |
| [`docs/VALIDATION_MATRIX.md`](docs/VALIDATION_MATRIX.md) | what is proven, by which test, on what |
| [`docs/HARDWARE_SPECS_FM1.md`](docs/HARDWARE_SPECS_FM1.md) | the unit as the code sees it |
| [`docs/EMULATOR_FIDELITY.md`](docs/EMULATOR_FIDELITY.md) | what the emulator does and does not reproduce |
| [`docs/FM1_HUB_AUDIO_PROVENANCE.md`](docs/FM1_HUB_AUDIO_PROVENANCE.md) | every distributed audio and binary asset, its author and its licence |

## What this project does not claim

- **What the physical units prove and what they do not.** Three M-VAVE FM-1 units have run this firmware, the
  newer of the three with the second of the two accepted SPI NOR parts (owner's report, recorded in
  [`docs/HARDWARE_VALIDATION.md`](docs/HARDWARE_VALIDATION.md)). No captured artefact from those units — dump,
  scope trace, recording — is stored in this repository, so treat it as a compatibility report, not as a
  measurement you can reproduce from the tree. Stack depth, interrupt timing and audio headroom **on the unit**
  are still not measured here.
- Both flash parts are accepted by the code and have been seen in the field on those three units; the write path
  is the same for both and no per-part stress campaign is claimed.
- Twelve voices are validated by the host suite and the static CPU budget as well as by playing on those units;
  no blind listening test of the stealing order is claimed.
- No secure boot, no DRM, no vendor material in the packages.

## Support Quantum GammaWave

Quantum GammaWave es un proyecto independiente de firmware y herramientas para el M-VAVE FM-1. Tu aporte
voluntario ayuda a mantener el desarrollo, mejorar el sonido, incorporar nuevas funciones, renovar la interfaz,
realizar pruebas y mantener las herramientas y el ecosistema del proyecto.

Cada contribución es bienvenida y ayuda a que el proyecto siga creciendo. ¡Muchas gracias por apoyar Quantum
GammaWave!

[**Donar con Mercado Pago**](https://link.mercadopago.com.uy/quantumgammawave)

The same link is the only support channel published in [`.github/FUNDING.yml`](.github/FUNDING.yml) and on the
[portal](https://guillel51.github.io/Quantum-GammaWave/#apoyo): there is no GitHub Sponsors account, and no
other processor is offered. Free software, GPL-3.0-only: donating changes nothing about what you can use, and
is never required.

## Credits and licence

GPL-3.0-only. Quantum GammaWave is an evolution of **Pocket GammaWave (GW-1)** by **Frederic Valente
(@fvalente)** — the GW-1 firmware line, its drum kits, its keys/trap presets and its persistence work — built on
**JIANT FM** and **Felucca** by **Leo Kuroshita (@kurogedelic) / Hügelton Instruments**. The published installer,
the emulator's CI and build record, the FX layer and the QUANTUM preset bank come from **Guillermo Lauria**;
**David Konsumer (@konsumer)** did the first install on a stock unit, the loader's chip check, the resume path
and the releases by tag. The original copyright notices, the credits and the texts in [`LICENSES/`](LICENSES/)
are kept; the JieLi SDK files that a package carries are Apache-2.0, and [`LICENSING.md`](LICENSING.md) says
which is which.
