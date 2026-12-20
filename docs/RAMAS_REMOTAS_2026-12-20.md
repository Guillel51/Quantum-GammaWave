# Ramas remotas: qué se borró, qué se conserva y por qué (2026-12-20)

Cierre de la fase 9/9. Este documento clasifica todas las ramas de `origin` que no están fusionadas en
`main`, con la prueba que sostiene cada decisión. Una rama se borra solo cuando su parche ya está en
`main`; una rama que aún no está se conserva y se dice qué guarda.

Clase de evidencia: **git local y `git cherry`, sobre el clon de este equipo**. No hay medición de
hardware en este documento.

## Cómo se probó

`git branch -r --no-merged origin/main` da las ramas que `--merged` no ve. Como `main` avanzó después de
ellas, sus árboles ya no son iguales a `main` aunque su contenido esté dentro; comparar árboles habría
dicho "difiere" para todas. La prueba que sí vale es el identificador de parche:

```bash
git cherry origin/main <rama>     # '+' = el parche NO está en main, '-' = sí está
```

Una rama cuyos commits salen todos como `-` tiene su trabajo en `main`, aunque `main` haya crecido
encima. Borrarla no pierde ningún cambio de código: el commit sigue en el historial de `main`.

## Borradas: 12 ramas, su parche ya está en `main`

Todas salieron con `inmain=N notinmain=0`. El SHA es la punta que tenía la rama al borrarse.

| rama | punta | commits | último | asunto |
| --- | --- | --- | --- | --- |
| `docs/qg15-live-audit` | `653cdf5a` | 1 | 2026-11-02 | la auditoría del despliegue decía v1.4; el sitio ya sirve v1.5-QG |
| `feat/rebrand-security-p2` | `6bc01607` | 1 | 2026-11-02 | banner sin QG-1, arranque LCD, estrés de 6 pistas e instalador |
| `fix/emulator-wasm-pages-sync` | `7f534050` | 1 | 2026-11-10 | el emulador declara NVOICE=12 |
| `fix/release-coherence` | `18a7715a` | 2 | 2026-11-11 | coherencia del release set |
| `fix/release-v2.4.0-build-manifest` | `bb12df8d` | 1 | 2026-11-11 | build-manifest de v2.4.0 |
| `freebuff/222b35789f0959dc0a20e352` | `e39e640a` | 7 | 2026-11-13 | impedir que 3.0 se publique sin validación |
| `freebuff/4549bd389852a9607bba2622` | `499d7b48` | 5 | 2026-11-07 | chrome de HOME en MENU y ABOUT; coste del frame |
| `opt/sweep-fixed` | `45b6c3a7` | 3 | 2026-12-10 | la baseline de píxeles contra el token del barrido |
| `optimize/phase1-audit` | `a2801402` | 2 | 2026-11-11 | tabla de navegación del README (`readme_nav_test`) |
| `recovery/v2.4-complete` | `96da5d16` | 1 | 2026-11-10 | assets visuales de v2.4 |
| `recovery/v2.4.1-main` | `93d5333d` | 1 | 2026-11-10 | resumen de la auditoría de recuperación de v2.4.1 |
| `v2.4` | `96da5d16` | 1 | 2026-11-10 | la misma de `recovery/v2.4-complete` |

Antes, en esta misma fase, se borraron 11 ramas que `--merged` ya daba como fusionadas:
`feat/menu-battery`, `fx-339`, `fx/polish`, `measure/f7-m2c`, `measure/p4-visual`, `measure/xip-menu`,
`opt/margin`, `v336-measure`, `vis5`, `xip-dedup`, `xip/etapa1`.

## Se conservan: 26 ramas, y qué guarda cada una

Ninguna se borra sin una prueba que no existe hoy. Tres grupos:

1. **Mediciones que no se repitieron** (`measure/flag-jt`, `measure/flag-mf`, `measure/xip-noint`,
   `measure/v3.4.58`, `wip/ui-huecos-xip`, `ui-msg`, `sl-step`): llevan números de compilador y de
   recursos que no están en `main`. Son datos, no código pendiente; se guardan como registro.
   `measure/*` de 2026-12-15 a 2026-12-19 es de la línea 3.4.x, anterior a la 3.5.
2. **Línea v1.x–v2.x, de octubre y noviembre**: `cline/*`, `feat/v1.5-hardening`, `feat/v1.6-qg`,
   `feat/v1.7-qg`, `feat/v1.7-visual-presets`, `feat/ui-redesign-qg1`,
   `feat/quantum-real-screenshots-and-about-update-*`, `feature/fix-home-viz-and-drum-presets-*`,
   `fix/p1-extra-tab`, `fix/v1.7-ci-budget`, `fix/v1.7-ui-audit`, `integ/v2.5.0`,
   `integ/v2.5.0-visual-identity`, `jules-17619888464711981417-633f1e53`, `release/v1.5-qg`,
   `v2.7.5`. La línea 3.x reescribió UI, ASSETS y releases; su parche ya no aplica tal cual. Se
   conservan como archivo histórico, no como trabajo por hacer.
3. **Sin parche, solo un merge** (`perf/security-hardening`): el commit es un merge y `git cherry` no
   devuelve nada. Se conserva hasta que se sepa qué aporta.

## La lección que se aplicó al pipeline

El mismo día, `tag and publish` rechazó v3.5.3 porque el commit de release lleva `README.md` (su token
de versión lo escribe `make_release.py --sync`) y el gate no lo tenía en `RELEASE_PATHS`. Además,
`release_package` se saltaba la compilación solo porque el paquete existía, aunque su manifiesto
nombrara otro commit. Las dos causas están corregidas en `tools/host_suite_gate.py` y en
`.github/workflows/release_package.yml`: ahora el paquete se rehace cuando el manifiesto no nombra el
commit, y el registro del host vuelve a ser evidencia de esos mismos fuentes.
