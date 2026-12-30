# What this tree has measured, and what it has not

Generated from [VALIDATION_MATRIX.md](VALIDATION_MATRIX.md) by `tools/evidence_index.py`; do not edit by
hand. The matrix is the record -- one row per requirement, with the class of its evidence -- and this
page is the part a person forgets: the rows that are still **not** measured, with the line they are on.

`python3 tools/evidence_index.py --check` runs in the host suite, so a row that goes back to PENDING
cannot stay invisible: the file is regenerated in the same push.

## Counts

| | |
|---|---:|
| rows in the matrix | 932 |
| rows whose state is a verdict (GO / NO-GO / PENDING / FAIL) | 475 |
| rows still asking for evidence | 34 |

Classes of evidence named across the matrix (a row can name more than one):

| class | rows |
|---|---:|
| AC791N | 29 |
| host | 210 |
| emul | 38 |
| WASM | 35 |
| render | 57 |
| browser | 14 |
| physical | 3 |
| HW | 12 |

## Not measured yet

| line | requirement | state | evidence |
|---:|---|---|---|
| [157](VALIDATION_MATRIX.md#L157) | the build's own gate | **FAIL `RAM code headroom 1732 B < 2048 B`** → `build: checks failed`, **no `.fwsc`, no manifest** |  |
| [158](VALIDATION_MATRIX.md#L158) | same build at `7871c14` (before any of this session's UI work) | **identical**: `RAM code 22844 B`, same `FAIL` — the headroom failure is pre-existing on `main`, not a regression from the visual work |  |
| [197](VALIDATION_MATRIX.md#L197) | `NO_PACKAGE=1 ./tests/run_tests.sh` | **4 394 `ok`, 2 FAILED**, both in `web/test_provenance.mjs` §5 |  |
| [242](VALIDATION_MATRIX.md#L242) | `web/test_verify_only.mjs` | **101 checks, 0 FAILED** |  |
| [310](VALIDATION_MATRIX.md#L310) | 3 signature + pinned key | NO-GO | **GO** `qg1-release-1` pinned, package verified, refusal tests green |
| [313](VALIDATION_MATRIX.md#L313) | 13 installer/emulator/site sync | NO-GO | **GO** wasm, firmware and package from one commit; `make_site` refuses a mismatched record |
| [314](VALIDATION_MATRIX.md#L314) | 14 post-install revalidation | NO-GO | **GO** the device must report the QG product after reboot or the installer raises `mismatch` |
| [315](VALIDATION_MATRIX.md#L315) | 1, 2 reproducible build, whole package | NO-GO | **GO** byte-identical rebuilds, 611 163 B `FM-1_982` |
| [316](VALIDATION_MATRIX.md#L316) | 4, 5, 6 unit identity, JEDEC/geometry, write compatibility | NO-GO | **GO CONDITIONAL** implemented and host tested; needs one `0x11`/`0x12` reading on the owner's unit |
| [317](VALIDATION_MATRIX.md#L317) | 7 memory map | NO-GO | **GO CONDITIONAL** table in the report; the `[0xFC000,0xFF000)` window is undocumented |
| [318](VALIDATION_MATRIX.md#L318) | 8 verified prior backup | NO-GO | **NO-GO** no dump of that unit can exist here, and the installer cannot take one before the first write |
| [319](VALIDATION_MATRIX.md#L319) | 9 demonstrated recovery | NO-GO | **GO CONDITIONAL** external ROM-UBOOT restore is documented on FM-1; QG's own raw restore is refused by design |
| [880](VALIDATION_MATRIX.md#L880) | **Demonstrated recovery** | **NO-GO** | M-Flasher restore of this unit's own dump is available and audited from source; it has never been run on this unit, and no boot-area write exists in this project `[STATIC]` one restore executed on a unit that is not t… |
| [883](VALIDATION_MATRIX.md#L883) | RAM/CPU headroom, post-install revalidation | GO CONDITIONAL / NO-GO | budgets measured on host and target build; the post-install check list exists but has never run on a unit `[HOST]` / `[STATIC]` one installed unit |
| [884](VALIDATION_MATRIX.md#L884) | Installer/emulator/site sync | **NO-GO (one check)** | `tools/site_check.py` fails exactly one line: `versions.json`'s emulator record (`3d039f75…`, from the signed release build) is not the wasm the site serves (`c83c8bfb…`). Same commit, same flags, same emcc version st… |
| [952](VALIDATION_MATRIX.md#L952) | demonstrated recovery | NO-GO | no project has demonstrated recovery **from this unit's state**; MvaveFM1Unbricker and TransitFM1 are `[3rd-hw]` on other units and are cited, not adopted |
| [1215](VALIDATION_MATRIX.md#L1215) | `drumx` PUNCH y `live` (segundo a segundo) | **FAIL — not this pass** | Fallan en `main` antes de tocar nada: `firmware/src` aquí difiere de `main` en una línea (la versión). Son consecuencia de que el nivel del sonido entre en todo render. No se tocan aquí. `NO_PACKAGE=1 sh tests/run_tes… |
| [1261](VALIDATION_MATRIX.md#L1261) | whole suite before publishing | **NOT RUN IN FULL** | `tests/run_tests.sh` was not run end to end in this pass; what ran is listed above and in `CHANGELOG.md` — |
| [1298](VALIDATION_MATRIX.md#L1298) | Rediseño de EDIT de LOFI / MORPH / FM6, HOME y visualizador, optimizaciones, MICRO-START y modulación aleatoria | **NOT DONE** | Sin cambios en esta pasada. Las dos funciones nuevas necesitan un parámetro libre y el registro de proyecto no tiene byte de sobra (`project.c` §límites: P_COUNT 123, sin hueco); eso exige una versión de formato nueva… |
| [1380](VALIDATION_MATRIX.md#L1380) | Release firmado 2.3.0 | **NO PUBLICADO**: la firma exige la clave del custodio, que no está en este árbol; el instalador rechaza un paquete sin firmar (fail-closed). | — |
| [1732](VALIDATION_MATRIX.md#L1732) | Identidad de la unidad | **NO-GO** | no hay unidad — falta lectura real |
| [1733](VALIDATION_MATRIX.md#L1733) | JEDEC y geometría reales | **NO-GO** | allowlist `0x856014` / `0xB36014`, unknowns rechazados, todo simulado `[JEDEC]`/`[SIM]` falta lectura por unidad |
| [1734](VALIDATION_MATRIX.md#L1734) | Compatibilidad de escritura | **NO-GO** | loader con `_Static_assert` de ventana, `ldr_test` con cortes de alimentación y reanudación `[SIM]` falta escritura real |
| [1736](VALIDATION_MATRIX.md#L1736) | Backup verificado | **NO-GO** | `tests/backup_test.py`, `web/test_backup.mjs` verdes; ninguna copia de una unidad `[HOST]`/`[SIM]` falta unidad |
| [1737](VALIDATION_MATRIX.md#L1737) | Recuperación demostrada | **NO-GO** | camino de retorno probado en simulación; nunca ejecutado en silicio `[SIM]` falta unidad |
| [1742](VALIDATION_MATRIX.md#L1742) | Revalidación post-instalación | **NO-GO** | no hay instalación — falta unidad |
| [1743](VALIDATION_MATRIX.md#L1743) | **Gate del instalador** | **NO-GO** | todo lo anterior: la página sigue en Verify Only, `install.auth = none` — **no instalar** |
| [2272](VALIDATION_MATRIX.md#L2272) | A real browser session on the published pages | **not run** | no browser automation here; §26.6 is HTTP read-back, not a rendered page |
| [2313](VALIDATION_MATRIX.md#L2313) | `eq_response_test` | **passed, 0 failed** (17 checks, incl. half gain at 20 kHz and the boot check) |  |
| [2314](VALIDATION_MATRIX.md#L2314) | `eq_sweep_test`, `eq_state_test`, `eq_dc_test` | **passed, 0 failed** |  |
| [2838](VALIDATION_MATRIX.md#L2838) | CPU aggregate of the host simulation | **red, environment**: this VM runs ~24 % slower than the baseline it was recorded on; the binaries of the previous commit fail it by the same margin, and the 307 golden renders are 0 changed. Not rebaselined (§31.4). |  |
| [3539](VALIDATION_MATRIX.md#L3539) | línea base escalada ×0,83 (+28 %) | **FAIL**, exit 1, tras 2 remediciones |  |
| [3540](VALIDATION_MATRIX.md#L3540) | línea base escalada ×0,70 (+53 %) | **FAIL**, exit 1, tras 2 remediciones |  |
| [4390](VALIDATION_MATRIX.md#L4390) | Suite de host en `main` | **verde, 0 FAILED** | run `47411958052` (`host tests`), todos los grupos; los únicos `SKIPPED` imprimen su motivo (emcc, `FM1_REAL_DUMP`, restore V15, bancos de presets vacíos) `[CI]` |

## What this page cannot say

A row is only as current as the last person who edited it, which is why the matrix is checked and this
index is generated -- but neither can turn a host test into a reading from a unit. Every row that needs
a physical FM-1 stays `PENDING` here until someone runs it on one, and nothing in this repository
writes to the owner's unit.
