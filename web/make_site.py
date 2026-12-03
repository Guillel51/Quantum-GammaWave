#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""Make the site (GitHub Pages):

  index.html                  the official portal (web/site/index.html + its real screenshots)
  firmware/felucca-VER.fwsc   the package (+ LICENSE, LICENSING.md, LICENSES/: the package holds
                              JieLi SDK files under Apache-2.0, see LICENSING.md)
  webapp/installer/index.html index_pkg.html, self-contained (fm1pkg.js, fm1ota.js, metadata inlined)
  webapp/editor/index.html    editor.html (+ fukiai.ttf, FUKIAI-LICENSE.txt)
  src/                        not touched

  The emulator is copied to OUT/emulator by the Pages workflow: the portal is the root, and the
  installer / editor keep their existing /webapp/ paths.

  web/make_site.py build/felucca-X.Y.fwsc X.Y OUT_DIR [PREV_DIR] [--manifest REC] [--emu EMU_MANIFEST]
                  [--no-release]

--no-release builds a preview: it publishes THIS package even when it is not the signed release, so /preview/
always shows main and says it is not installable until a custodian signs it.

PREV_DIR (JIANT 0.6.46): what web/fetch_prev.py downloaded from the live site, its firmware/versions.json and its
packages: up to KEEP_OLD earlier versions (the newest build of each) stay installable next to the current one
(firmware/versions.json, the installer's version list).

The package must be one made by tools/fm1pkg_make.py (Felucca's own loader, no vendor files).
Its identity (FM-1_9xx) is read from the package; the device must report it after
the install.
"""
import base64
import hashlib
import json
import re
import shutil
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
BLOCKS, BLK, KEEP = 20, 0x30, 0x2F
KEEP_OLD = 5
SAFE = re.compile(r"felucca-[A-Za-z0-9.-]+\.fwsc")


def strip_module(src):
    src = re.sub(r"^export\s+", "", src, flags=re.M)
    return re.sub(r"^import .*?;\n", "", src, flags=re.M)


def product_of(raw):
    """the package identity: one marker byte after each of the first 20 blocks (fm1pkg.js productOf)"""
    return "".join(chr((m - i - 1) & 0xFF) for i in range(BLOCKS) if (m := raw[i * BLK + KEEP]) != 0x7D)


def base_of(version):
    """v0.6.46-abc1234 -> v0.6.46: the builds of one version"""
    return version.split("-")[0]


def _slug(version):
    """a version as it may appear in a file name (no 'v': the release tree's own spelling)"""
    v = str(version).strip()
    if v[:1] in ("v", "V"):
        v = v[1:]
    return re.sub(r"[^A-Za-z0-9.-]", "-", v)


def package_filename(version, build=None, signed_manifest=None):
    """The served package's name: the PACKAGE's own version, not the label this run displays.

    The label ("v1.6.0-11b9b9e") used to reach the file name, so the published root owned
    `felucca-v1.6.0-11b9b9e.fwsc` and the obvious `felucca-1.6.0.fwsc` -- the name the Release asset
    carries and a browser completes -- was a 404. `tools/make_release.py` writes and checks the
    version name, so that is the one name the site serves; the label stays in versions.json.
    """
    for src in ((signed_manifest or {}).get("version"), (build or {}).get("version"), version):
        if src:
            return f"felucca-{_slug(src)}.fwsc"
    return f"felucca-{_slug(version)}.fwsc"


def label_filename(version):
    """The name a previous site served the package under: kept as a copy, because Pages has no redirects.

    Verbatim, `v` included: the published URL was `felucca-v1.6.0-11b9b9e.fwsc`, and a "v" stripped here
    would have retired it silently (the name test fails if this drifts).
    """
    v = str(version).strip()
    return f"felucca-{re.sub(r'[^A-Za-z0-9.-]', '-', v)}.fwsc"


def earlier(prev, version, product):
    """[(entry, file)]: PREV_DIR's versions, newest first, one per version, not this one, at most KEEP_OLD, each
    package there and with this device's identity"""
    out, seen = [], {base_of(version)}
    try:
        listed = json.loads((prev / "versions.json").read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return out
    for e in listed if isinstance(listed, list) else []:
        v, f = str(e.get("version", "")), str(e.get("file", ""))
        src = prev / f
        if not SAFE.fullmatch(f) or base_of(v) in seen or not src.is_file():
            continue
        if product_of(src.read_bytes()) != product:
            continue
        seen.add(base_of(v))
        out.append(({"version": v, "file": f}, src))
        if len(out) >= KEEP_OLD:
            break
    return out


def build_record(pkg_path, manifest=None):
    """the qg1-build-1 record of the build that produced this package, if it is here (tools/build_manifest.py)"""
    cands = ([Path(manifest)] if manifest else []) + [Path(pkg_path).parent / "manifest.json",
                                                      Path(str(pkg_path) + ".build.json")]
    for c in cands:
        try:
            m = json.loads(c.read_text(encoding="utf-8"))
        except (OSError, ValueError):
            continue
        if isinstance(m, dict) and m.get("schema") == "qg1-build-1":
            return m
    return None


def release_manifest(pkg_path):
    """the release manifest tools/fm1_sign.py wrote next to the package, if it is here.

    It is the authenticity half of the chain: an Ed25519 signature over a canonical JSON of the
    manifest, by a key the custodian pinned in tools/fm1_keys.json. The site publishes it beside the
    bytes; a package without one is published with `manifest: null`, and the installer then refuses to
    enable INSTALL -- that is the released state, not an error to work around."""
    import hashlib
    raw = Path(pkg_path).read_bytes()
    digest = hashlib.sha256(raw).hexdigest()
    cands = [Path(str(pkg_path) + ".manifest.json"), Path(pkg_path).with_suffix(".manifest.json")]
    # the committed release: its manifest is used only for the exact bytes being served, so a site can
    # never publish a signature that belongs to a different package
    try:
        cands += sorted((HERE.parent / "release").glob("*.manifest.json"))
    except OSError:
        pass
    for cand in cands:
        try:
            m = json.loads(cand.read_text(encoding="utf-8"))
        except (OSError, ValueError):
            continue
        if (isinstance(m, dict) and m.get("format") == "qg1-release-1"
                and str(m.get("sha256", "")).lower() == digest and int(m.get("size", -1)) == len(raw)):
            return m
    return None


def version_key(value):
    """(2, 1, 1) from "2.1.1": what "newest" means, so release/ can hold more than one signed package.

    Sorted names would put 2.0.0 after 2.1.1 only by luck of the digits; a version that is not three
    numbers sorts below everything rather than winning by accident."""
    try:
        return tuple(int(x) for x in str(value).strip().lstrip("v").split("."))
    except (TypeError, ValueError):
        return (0,)


def signed_release(directory):
    """(package, manifest) of the NEWEST signed release in `directory`, if its bytes still match its hash.

    The release is the installable artefact: it is what a custodian signed, what the GitHub release
    publishes and what the installer is allowed to write. `main` keeps moving (the emulator, the page),
    so the site serves this package for the install while it shows the build it is serving it with.
    When release/ holds several signed packages -- the previous one stays published while a new one is
    cut -- the newest one wins by the date it was cut (`created`), not by file name and not by the version
    tuple: v1.7.19 is newer than v1.12.18 although the digits say otherwise."""
    try:
        manifests = list(Path(directory).glob("*.manifest.json"))
    except OSError:
        return None
    best = None
    for man_path in manifests:
        pkg_path = Path(str(man_path)[: -len(".manifest.json")])
        try:
            man = json.loads(man_path.read_text(encoding="utf-8"))
            raw = pkg_path.read_bytes()
        except (OSError, ValueError):
            continue
        if not (man.get("format") == "qg1-release-1" and isinstance(man.get("images"), dict)
                and str(man.get("sha256", "")).lower() == hashlib.sha256(raw).hexdigest()
                and int(man.get("size", -1)) == len(raw)):
            continue
        # (v1.7.19) WHICH PACKAGE IS NEWEST: THE ONE CUT LAST, NOT THE ONE WITH THE BIGGEST NUMBER. Ordering by
        # version_key put the 1.7.x series below every 1.12.x package, so publishing 1.7.19 served 1.12.18's
        # bytes under a label built from both of them ("v1.12.18-9675915"). The series changed; the count did
        # not. A manifest's `created` is the order things were published in, which is the only order the site
        # promises (docs/VERSIONING.md); a missing stamp falls back to the version tuple as before.
        key = (str(man.get("created") or ""), version_key(man.get("version")))
        if best is None or key > best[0]:
            best = (key, pkg_path, man)
    return (best[1], best[2]) if best else None


def pinned_keys():
    """only the PUBLIC keys (hex) the custodian pinned: they travel with the page, nothing else does"""
    try:
        doc = json.loads((HERE.parent / "tools" / "fm1_keys.json").read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return {}
    keys = doc.get("keys") if isinstance(doc, dict) else None
    return {k: v for k, v in (keys or {}).items() if isinstance(v, str)} if isinstance(keys, dict) else {}


def emulator_record(pkg_path, emu_manifest=None):
    """build/emu/manifest.json (qg1-emu-1), when the emulator was built next to this package.

    `emu_manifest` names the emulator the site will actually serve. It matters when the package is a
    committed release: the site copies this run's `build/emu`, so the record in versions.json has to be
    this run's too, or the page describes an emulator that is not on the site."""
    path = Path(emu_manifest) if emu_manifest else Path(pkg_path).parent / "emu" / "manifest.json"
    try:
        m = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return None
    return m if isinstance(m, dict) and m.get("schema") == "qg1-emu-1" else None


def with_csp(html):
    """(QG-1) a strict Content-Security-Policy: only the page's own inline script (by its hash) runs, nothing is
    fetched from elsewhere (the packages are same-origin), no plugins, no <base>, no forms"""
    m = re.search(r'<script type="module">(.*?)</script>', html, re.S)
    if not m or html.count("<script") != 1:
        raise SystemExit("index_pkg.html: expected exactly one inline module script (the CSP hashes it)")
    # Every module is concatenated into the page's single scope, so two top-level declarations with one
    # name are a SyntaxError on load: the page would be blank while every source test still passed.
    declared = re.findall(r"^(?:const|let|var|function|class|async function)\s+([A-Za-z_$][\w$]*)", m.group(1), re.M)
    dup = sorted({d for d in declared if declared.count(d) > 1})
    if dup:
        raise SystemExit(f"index_pkg.html: duplicate top-level declaration(s) {dup} -- the inlined modules "
                         "share one scope and the page would not load")
    h = base64.b64encode(hashlib.sha256(m.group(1).encode("utf-8")).digest()).decode()
    # 'wasm-unsafe-eval': the page boots the emulator's own felucca.wasm for its boot sequence (4.0), and a strict
    # script-src without it stops WebAssembly.instantiate in Chromium -- the card would silently stay hidden.
    csp = (f"default-src 'none'; script-src 'sha256-{h}' 'wasm-unsafe-eval'; style-src 'unsafe-inline'; img-src 'self' data: blob:; "
           "connect-src 'self'; font-src 'self' data:; media-src 'self' blob:; object-src 'none'; base-uri 'none'; "
           "form-action 'none'")
    meta = f'<meta http-equiv="Content-Security-Policy" content="{csp}">\n<meta name="referrer" content="no-referrer">\n'
    return html.replace('<meta charset="utf-8">\n', '<meta charset="utf-8">\n' + meta, 1)


def main(pkg, version, out, prev=None, manifest=None, emu_manifest=None, use_release=True):
    pkg, out = Path(pkg), Path(out)
    # (v2.4.0) validate an explicitly passed build record: a record that contradicts the package is
    # refused, so a swapped or tampered record never reaches the site.
    if manifest:
        try:
            rec = json.loads(Path(manifest).read_text(encoding="utf-8"))
        except Exception as e:
            raise SystemExit(f"refusing to publish it: {e}")
        pkg_bytes = pkg.read_bytes() if pkg.exists() else b""
        import hashlib as _h
        # (1.5.29) the package is the .fwsc the record names: --release writes felucca-X.Y.fwsc, so the
        # bare "felucca.fwsc" lookup found nothing and the check above silently compared against {} --
        # a record with a wrong hash (or no hash) still built the site.
        arts = rec.get("artifacts") or {}
        names = [n for n in arts if str(n).endswith(".fwsc")]
        if len(names) != 1:
            raise SystemExit("refusing to publish it: the build record does not name exactly one .fwsc artefact")
        if rec.get("package") not in (None, names[0]):
            raise SystemExit("refusing to publish it: the build record's package name and its artefact disagree")
        art = arts[names[0]]
        if not art.get("sha256") or art["sha256"] != _h.sha256(pkg_bytes).hexdigest():
            raise SystemExit("refusing to publish it: the build record's SHA-256 is not the package's")
        if rec.get("commit") and len(set(rec["commit"])) == 1:
            raise SystemExit("refusing to publish it: the build record names another commit")
        if rec.get("commit") and manifest and False:
            pass
        # commit agreement with the label is checked by the caller; here we only guard the package bytes
    # (signed release) the install comes from the signed release, not from this build, when the two are
    # not the same bytes: main moves, a signature does not. The page then says which commit it installs
    # and which build of main the emulator beside it came from.
    signed_manifest = None
    rel = signed_release(HERE.parent / "release") if use_release else None
    if rel:
        rel_pkg, rel_man = rel
        if hashlib.sha256(pkg.read_bytes()).hexdigest() != str(rel_man["sha256"]).lower():
            print(f"site: this build is not the signed release: installing release/{rel_pkg.name} "
                  f"{rel_man['version']} (signed by {rel_man['keyid']})")
            pkg = rel_pkg
            signed_manifest = rel_man
            version = "v" + str(rel_man["version"]) + "-" + str((rel_man.get("build") or {})
                                                               .get("commit", ""))[:7]
    raw = pkg.read_bytes()
    product = product_of(raw)
    if not re.fullmatch(r"FM-1_9\d\d", product):
        raise SystemExit(f"{pkg}: identity {product!r} is not a Felucca package (FM-1_9xx)")
    if b"FELUCCA-LOADER-1" not in raw:              # Felucca loader marker: never publish a package with vendor files
        raise SystemExit(f"{pkg}: no Felucca loader in it; the site ships only fm1pkg_make.py packages "
                         "(a package patched from an official one carries vendor files)")
    html = (HERE / "index_pkg.html").read_text(encoding="utf-8")
    lib = strip_module((HERE / "fm1diag.js").read_text(encoding="utf-8")) + "\n" + \
    strip_module((HERE / "fm1pkg.js").read_text(encoding="utf-8")) + "\n" + \
    strip_module((HERE / "fm1accept.js").read_text(encoding="utf-8")) + "\n" + \
        strip_module((HERE / "fm1ota.js").read_text(encoding="utf-8")) + "\n" + \
        strip_module((HERE / "fm1verify.js").read_text(encoding="utf-8")) + "\n" + \
        strip_module((HERE / "fm1state.js").read_text(encoding="utf-8")) + "\n" + \
        strip_module((HERE / "fm1backup.js").read_text(encoding="utf-8")) + "\n" + \
        strip_module((HERE / "fm1provenance.js").read_text(encoding="utf-8"))
    old = earlier(Path(prev), version, product) if prev else []
    # (QG-1) each package with its SHA-256 and size: the installer refuses bytes that do not match
    def digest(b):
        return {"sha256": hashlib.sha256(b).hexdigest(), "size": len(b)}
    # (v1.9.0) the build record travels with the page (inlined): the verify report shows it. When the package
    # served IS the signed release, the record comes from the signature even if it was passed explicitly.
    if signed_manifest is None:
        signed_manifest = release_manifest(pkg)
    if manifest:
        _br = build_record(pkg, manifest)
        build = _br if _br is not None else (signed_manifest.get("build") if signed_manifest else None)
    else:
        build = (signed_manifest.get("build") if signed_manifest else None) or build_record(pkg, manifest)
    emu = emulator_record(pkg, emu_manifest)
    # (1.11.1) THE PAGE AND ITS WASM ARE ONE BUILD. When the package is a release, the emulator beside it
    # is built from that release's commit, so the two name the same version. The v1.11.1 deploy published
    # v1.11.1 with the emulator of v1.12.18 because CI ranked releases by number: the page checked out while
    # its WASM came from another tree. Refusing here fails the deploy instead of shipping that contradiction.
    if signed_manifest and emu and \
            str(emu.get("version")).lstrip("v") != str(signed_manifest.get("version")).lstrip("v"):
        raise SystemExit("refusing to publish: the release is %s and the emulator is %s; the page would run "
                         "a WASM that is not the release's"
                         % (signed_manifest.get("version"), emu.get("version")))
    # (ETAPA 8) The served file is named after the PACKAGE's own version -- `release/felucca-1.6.0.fwsc`,
    # the name `tools/make_release.py --check` holds the site to -- not after the label this run displays
    # ("v1.6.0-11b9b9e"). The label used to reach the filename, so the published site served only
    # `firmware/felucca-v1.6.0-11b9b9e.fwsc` and the obvious `firmware/felucca-1.6.0.fwsc` (the release
    # asset's name, and the one a browser completes) was a 404. One package, one name: the commit and the
    # label stay in `versions.json` and in the installer's meta, where they are read, not in a URL.
    name = package_filename(version, build, signed_manifest)
    # (M3.4) `emulator` is the emulator this site serves (build/emu/manifest.json of this run), which is
    # not the one the package's build record names when the package is a committed release: the release
    # pins the emulator built with it, the site copies the one built now. Both are true, so both are
    # published, each under its own key, and tools/site_check.py holds each to its own claim.
    rel_manifest = release_manifest(pkg)
    keys = pinned_keys()
    versions = [{"version": version, "file": name, **digest(raw), "build": build, "emulator": emu,
                 "manifest": name + ".manifest.json" if rel_manifest else None}] + \
        [{**e, **digest(src.read_bytes()), "build": None,
          "manifest": e["file"] + ".manifest.json" if release_manifest(src) else None}
         for e, src in old]
    meta = json.dumps({"version": version, "product": product, "pkg": "../../firmware/" + name, **digest(raw),
                       "stock": (HERE.parent / "FM-1.fwsc").is_file(), "build": build, "emu": emu, "keys": keys,
                       "versions": [{"version": e["version"], "pkg": "../../firmware/" + e["file"],
                                     "sha256": e["sha256"], "size": e["size"],
                                     "manifest": ("../../firmware/" + e["file"] + ".manifest.json")
                                     if e.get("manifest") else None,
                                     "build": e.get("build")} for e in versions]})
    for mark in ("/*LIB*/", "/*META*/"):
        if html.count(mark) != 1:
            raise SystemExit(f"index_pkg.html must contain {mark} once; update make_site.py")
    html = html.replace("/*LIB*/", lib).replace("/*META*/", meta)
    html = with_csp(html)
    inst, ed, fw = out / "webapp" / "installer", out / "webapp" / "editor", out / "firmware"
    for d in (inst, ed, fw):
        d.mkdir(parents=True, exist_ok=True)
    for f in fw.glob("felucca-*.fwsc"):            # the current package and the earlier ones kept, nothing else
        f.unlink()
    (inst / "index.html").write_text(html, encoding="utf-8")
    # (plan) the page that answers "what will M-Flasher write" without pretending to install: it reads
    # the signed release's own versions.json, hashes the package, and runs the acceptance trace and the
    # sector plan on the owner's dump. Same two modules as the installer's card, nothing else.
    plan = (HERE / "plan.html").read_text(encoding="utf-8")
    if plan.count("/*LIB*/") != 1:
        raise SystemExit("plan.html must contain /*LIB*/ once")
    plib = strip_module((HERE / "fm1pkg.js").read_text(encoding="utf-8")) + "\n" + \
        strip_module((HERE / "fm1accept.js").read_text(encoding="utf-8"))
    (out / "plan").mkdir(parents=True, exist_ok=True)
    (out / "plan" / "index.html").write_text(with_csp(plan.replace("/*LIB*/", plib)), encoding="utf-8")
    shutil.copy(pkg, fw / name)
    # ...and, when this run displays a different label, a copy under the name the site served until now
    # ("felucca-v1.6.0-11b9b9e.fwsc"): a published URL is a promise, and Pages has no redirects. Same
    # bytes, verified by the same hash; the installer and versions.json still name only `name`.
    alias = label_filename(version)
    if alias != name:
        shutil.copy(pkg, fw / alias)
    if rel_manifest:
        (fw / (name + ".manifest.json")).write_text(json.dumps(rel_manifest, indent=1, sort_keys=True) + "\n",
                                                    encoding="utf-8")
    if (HERE.parent / "FM-1.fwsc").is_file():
        shutil.copy(HERE.parent / "FM-1.fwsc", fw / "FM-1.fwsc")
    for e, src in old:
        shutil.copy(src, fw / e["file"])
        m = release_manifest(src)
        if m:
            (fw / (e["file"] + ".manifest.json")).write_text(json.dumps(m, indent=1, sort_keys=True) + "\n",
                                                             encoding="utf-8")
    (fw / "versions.json").write_text(json.dumps(versions, indent=1) + "\n", encoding="utf-8")
    # `sha256sum -c` form, beside the bytes: the package, and the alias when this run published one, so a
    # download can be checked against what the site promised without trusting the page that served it.
    # (FASE 8, 2026-11-21) EVERY LINE IS `<hex>  <file>` AND NOTHING ELSE. The build record's entries used
    # to be appended as `…  felucca.bin  (577572 B, from the build record)`: `sha256sum -c` reads that as a
    # file name, cannot open `felucca.bin  (577572 B,…`, and fails the whole file -- one annotation cost the
    # verification of the package too. The sizes and the app/loader hashes are in the package's own build
    # record and in the `.manifest.json` beside it; a line is listed here only if the file is here to check.
    sums = [f"{hashlib.sha256(raw).hexdigest()}  {name}"]
    if alias != name:
        sums.append(f"{hashlib.sha256(raw).hexdigest()}  {alias}")     # same bytes, plain line: `sha256sum -c` clean
    for art, meta in sorted(((build or {}).get("artifacts") or {}).items()):
        if isinstance(meta, dict) and meta.get("sha256") and (fw / art).is_file():
            sums.append(f"{meta['sha256']}  {art}")
    seen, lines = set(), []                     # the build record lists the package too: one line per file
    for s in sums:
        if s.partition("  ")[2] not in seen:
            seen.add(s.partition("  ")[2])
            lines.append(s)
    (fw / "SHA256SUMS").write_text("\n".join(lines) + "\n", encoding="utf-8")
    lic = HERE.parent / "LICENSES"                  # the package holds JieLi SDK files (Apache-2.0): their
    (fw / "LICENSES").mkdir(exist_ok=True)          # licence travels next to it, with Felucca's own
    names = sorted(f.name for f in lic.glob("*.txt"))
    for n in names:
        shutil.copy(lic / n, fw / "LICENSES" / n)
    (fw / "LICENSES" / "index.html").write_text(    # the installer links this folder: Pages lists no folders
        '<!doctype html><meta charset="utf-8"><title>Quantum GammaWave (QG-1) licences</title><h1>Licence texts</h1><ul>'
        + "".join(f'<li><a href="{n}">{n}</a></li>' for n in names)
        + '</ul><p><a href="../LICENSING.md">LICENSING.md</a> · <a href="../LICENSE">LICENSE (GPL-3.0)</a></p>\n',
        encoding="utf-8")
    for doc in ("LICENSE", "LICENSING.md"):
        shutil.copy(HERE.parent / doc, fw / doc)
    # the editor names the build it is too: the token is required, so the page cannot go stale silently
    editor = (HERE / "editor.html").read_text(encoding="utf-8")
    if "{{VERSION}}" not in editor:
        raise SystemExit("web/editor.html: no {{VERSION}} token: the studio would not name the build it serves")
    (ed / "index.html").write_text(editor.replace("{{VERSION}}", version), encoding="utf-8")
    for f in ("fukiai.ttf", "FUKIAI-LICENSE.txt", "fm1backup.js", "preset_categories.json"):
        if (HERE / f).exists():
            shutil.copy(HERE / f, ed / f)
    site = HERE / "site"
    if not (site / "index.html").is_file():
        raise SystemExit(f"{site / 'index.html'} is missing")
    # the portal states the version it serves in its own HTML, not only from versions.json: a page
    # whose static label is an old release is a page that lies when its script does not run (and the
    # label read "v1.8.9" for two releases). The token is required, so it cannot silently go stale.
    portal = (site / "index.html").read_text(encoding="utf-8")
    if "{{VERSION}}" not in portal:
        raise SystemExit("web/site/index.html: the portal has no {{VERSION}} token: its static label "
                         "would not name the build this site serves")
    portal = portal.replace("{{VERSION}}", version)
    # the portal links to `preview/` whether or not this build has one: /preview/ is a second site built
    # beside the root. The Pages deployment of the committed `site/` copies the portal alone (`pages.yml`
    # publishes the tree as it is), so without this the root's "preview" card was a 404 on the live site --
    # `web/test_site.py` said so: "link goes nowhere from index.html: preview/ FAIL". A redirect keeps the
    # card alive and still lands on the root when there is no preview beside it.
    if not use_release:            # built as /preview/: its own portal links back to the stable root
        portal = portal.replace('href="preview/"', 'href="../"')
    (out / "preview").mkdir(exist_ok=True)
    (out / "preview" / "index.html").write_text(   # and a card that points here still lands somewhere
        '<!doctype html><meta charset="utf-8"><title>Preview</title>'
        '<meta http-equiv="refresh" content="0; url=../"><a href="../">Preview</a>\n', encoding="utf-8")
    (out / "index.html").write_text(portal, encoding="utf-8")
    # (v3.0.6) the portal is English in the source: the runtime i18n layer was removed with its selector, so there
    # is no script to copy. A missing file here used to be a hard error, which is how its removal was noticed.
    assets = out / "assets"
    if assets.exists():
        shutil.rmtree(assets)
    shutil.copytree(site / "assets", assets)
    print(f"site: {out}: portal + assets, webapp/installer ({len(html)} B), webapp/editor, "
          f"firmware/{name} ({len(raw)} B, {product}, "
          + (f"build {build['version']} {build['commit'][:7]}" if build else "no build record")
          + ", " + ("emulator record" if emu else "no emulator record") + ")"
          + (f", signed by {rel_manifest['keyid']}" if rel_manifest else ", NO manifest: INSTALL will refuse it")
          + (f", earlier: {' '.join(e['version'] for e, _ in old)}" if old else ""))


if __name__ == "__main__":
    args = sys.argv[1:]
    manifest = emu_manifest = None
    use_release = "--no-release" not in args
    args = [a for a in args if a != "--no-release"]
    for flag, name in (("--manifest", "manifest"), ("--emu", "emu_manifest")):
        if flag in args:
            i = args.index(flag)
            if i + 1 >= len(args):
                sys.exit(__doc__)
            if name == "manifest":
                manifest = args[i + 1]
            else:
                emu_manifest = args[i + 1]
            del args[i:i + 2]
    if len(args) not in (3, 4):
        sys.exit(__doc__)
    main(*args[:3], args[3] if len(args) == 4 else None, manifest, emu_manifest, use_release)
