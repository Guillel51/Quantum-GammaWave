# forensics/v3.6.30 — captura fisica `CPU EXCEPTION v3.6.30` (PC OUT OF RANGE)

Artefactos del informe `docs/P0_V3630_FORENSICS.md`. Solo lectura: no se modifico firmware, guards, prioridades,
watchdog, pagina de crash ni budgets.

| archivo | que es |
|---|---|
| `transcript_raw.txt` | las dos pantallas de la unidad, literales, sin corregir |
| `transcript_normalized.txt` | la misma captura contra el contrato de la pagina de v3.6.30, con cada diferencia explicada |
| `decode.txt` | cada palabra del registro decodificada y atribuida a su escritor |
| `disasm_pc_0207330c_isr_timer5.txt` | PC 0x0207330C: `isr_timer5` completa y `isr_alnk0` completa (ALNK0 empieza en 0x0207331A) |
| `disasm_rets_02000388_lcd_sync.txt` | RETS 0x02000388: `fm1_lcd_wait` y `lcd_sync` completas |
| `disasm_tr0_0201450e_ui_say.txt` | TR0 0x0201450E: `ui_say` completa |
| `disasm_tr1_0205ef4e_fm1_main.txt` | TR1 0x0205EF4E: contexto de `draw_columns`/`draw_graph` en `fm1_main` |
| `disasm_tr2_tr3_02000736_cv_begin.txt` | TR2/TR3 0x02000736/0x02000738: `cv_begin` completa |
| `symbols.txt` | simbolos usados, con direccion y tamano (`llvm-nm -S`) |
| `elf_symbols.json` | los mismos en JSON: lo lee `tests/forensics_v3630_test.py` |
| `felucca.elf`, `felucca.map`, `felucca.dis` | ELF/MAP/DESENSAMBLADO exactos de v3.6.30 (artefacto de CI `ac791n-8a0b4bfb`, run 52987442898) |
| `manifest.json` | identidad, hashes y simbolos de esta evidencia |
| `build-manifest-v3.6.30.json`, `fwsc.manifest.json` | manifiestos de build/release exactos de v3.6.30 |
| `SHA256SUMS` | hashes de todos los archivos de este directorio |

Identidad: tag `v3.6.30` -> commit de release `db36e4554ff6427d8d35ffab49d5a479b0e9a357`; fuentes del firmware
`8a0b4bfb8cb8edc44c7cc521b07410f884f2bbf1`; run target `52987442898`; artefacto `ac791n-8a0b4bfb` id `18339736977`.
ELF SHA-256 `60efe6bcb930bebb32ba1e64e082c4345772c30bc177c6b777beeb7d2e4012a9`;
MAP `efa5e9a41cf11002b6facb73cf38772b29e2b00d5d73b74eec428447ff5155f5`;
DIS `1ac224f61949d8064f5e6cf796b51551ed5d61705d542b140d38f9eb869e9089`;
`.bin` `af51303a665836f76cf7a33c1fc72d2beaf50ef31d6b95c34bbaed05deee541e` (580 072 B);
`.fwsc` `9e4a060b00696af026ab2ff29b52462a39c389d934b287501c3c76697a49556d` (610 572 B, igual al asset de release).
Toolchain: `jieli-linux-toolchains-20260730.1`, clang 4.0.1 (`c45189ee...`); configuracion: todo `default`;
SDK files en `manifest.json`.

Los cinco extractos, `symbols.txt` y `elf_symbols.json` salen de
`python3 tools/forensics_v3630.py --elf felucca.elf --dis felucca.dis --nm llvm-nm` (mismos bytes que aqui, LF).

Reproduccion HOST del decodificador:
`python3 tools/fm1_tr.py --capture artifacts/forensics/v3.6.30/transcript_raw.txt`
(usa por defecto el ELF/MAP/DIS de este directorio si no se pasan rutas) y `python3 tests/forensics_v3630_test.py`.
