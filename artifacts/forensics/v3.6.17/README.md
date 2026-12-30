# forensics/v3.6.17 — captura fisica `CPU EXCEPTION v3.6.17` (PC OUT OF RANGE)

Artefactos del informe `docs/FORENSICS_CPU_EXCEPTION_V3.6.17.md`. Solo lectura: no se modifico firmware.

| archivo | que es |
|---|---|
| `transcript_raw.txt` | las dos pantallas de la unidad, literales, sin corregir |
| `transcript_normalized.txt` | la misma captura contra el contrato de la pagina de v3.6.17, con cada diferencia explicada |
| `decode.txt` | cada palabra del registro decodificada y atribuida a su escritor |
| `disasm_pc_02071310.txt` | desensamblado de `graph_slicer` desde su inicio hasta 0x020713c0 (>= 32 instrucciones antes y despues de 0x02071310) |
| `disasm_rets_0201407a.txt` | `audio_diag` + `fm1_alnk0_irq` completa (0x02014062..0x02014286) |
| `disasm_isr_alnk0_wrapper.txt` | wrapper asm `isr_alnk0` (vector 11) |
| `disasm_fm1_ticks.txt` | `fm1_ticks` (hoja) |
| `symbols.txt` | simbolos usados, con direccion y tamano |
| `elf_symbols.json` | los mismos en JSON: lo lee `tests/crash_v3617_symbols_test.py` |
| `felucca.elf`, `felucca.map`, `manifest.json` | ELF/MAP/manifiesto exactos de v3.6.17 (artefacto de CI `ac791n-c5312882...`, run 52602937379) |
| `SHA256SUMS.txt` | hashes de todo lo anterior y del `.bin`/`.fwsc` de la release |

Los cuatro extractos de desensamblado, `symbols.txt` y `elf_symbols.json` salen de
`python3 tools/forensics_v3617.py --elf felucca.elf --dis felucca.dis` (mismos bytes que aqui, LF).

Identidad: tag `v3.6.17` -> commit `2c10bfb74a86ade5d3b0bdcff6e50fb0e4bf179b`; fuentes `c531288292fa7cd7bdcf2a6dbd17f33436aee76f`;
ELF SHA-256 `0a8bca3e5ca8fa80544953b6ce0b361432e5117948e1c4a542fc2dea4024fe11`;
`.bin` `ae12bc1d76da47a58bece57cfaee11fae155ab1ab8e5b6eb208690bd66ebbc10` (581 168 B);
`.fwsc` `fb448061ac016eca573f263d1e0f00a0ffe2e114a5ade1fe744d81df792786bd` (610 572 B).

Reproduccion HOST: `tests/crash_v3617_forensics_test.c` (la captura contra `crash_info.h`) y
`tests/crash_v3617_symbols_test.py` (las direcciones contra `elf_symbols.json` + el desensamblado).
