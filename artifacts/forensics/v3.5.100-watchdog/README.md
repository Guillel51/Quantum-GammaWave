# Evidencia — watchdog recurrente en v3.5.100 (2026-12-27)

Esta carpeta se versiona a propósito aunque `/artifacts/` esté en `.gitignore`: es la evidencia de un incidente
P0 y la Fase 1 necesita los artefactos exactos, no aproximados.

| Archivo | Qué es |
|---|---|
| `fm1_crash_after_watchdog.json` | primera lectura del registro 0x14 (count 15) |
| `fm1_crash_read_b.json` | segunda lectura (count 18) |
| `fm1_crash_read_c.json` | tercera lectura (count 20) |
| `felucca-v3.5.100.elf` | ELF del build que produjo el `.fwsc` instalado |
| `felucca-v3.5.100.map` | MAP del mismo build |
| `transcripts.txt` | las dos pantallas, literales, sin corregir el OCR |
| `readings.log` | los comandos y su salida |
| `SHA256SUMS.txt` | hashes de todo lo anterior |

**Identidad del build**: `felucca-v3.5.100.fwsc` local tiene SHA-256
`4d59a270d3ff56f0fd0fe8164c3a4658a8c1ad8ec1ea27233b1369c108724841`, el mismo que publica el release v3.5.100.
El desensamblado no se copia (9 MB); se regenera del ELF o se toma del build del release.

El informe está en `docs/FORENSICS_WATCHDOG_V3.5.100.md`; la herramienta de decodificación, en
`tools/fm1_tr.py`.
