#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Static checks for the official portal.

The portal is one HTML file plus its screenshots. This verifies the parts that
do not need a browser: unique ids, real local assets, the routes the Pages
workflow creates, no placeholder copy, and (when build/site exists) that the
version page's SHA-256 and size are those of the .fwsc actually published.

  python3 web/test_site.py [SITE_DIR]
"""
import hashlib
import json
import re
import sys
from html.parser import HTMLParser
from pathlib import Path

HERE = Path(__file__).resolve().parent
SOURCE = HERE / "site"
ROUTES = ("emulator/", "webapp/editor/", "webapp/installer/", "firmware/versions.json")
REQUIRED = ("Quantum", "QUANTUM", "FM-1", "versions.json", "SHA-256", "Web Studio", "Install", "Web Site",
            "Web Emulator")
# The portal names the browser build "Web Emulator" and keeps the Quantum identity: Solar Heat was the
# original palette and must not come back as the dominant design or as the access name.
FORBIDDEN = ("Emulador WASM", "Solar Heat", "Solar <em>")


class Page(HTMLParser):
    def __init__(self):
        super().__init__()
        self.ids, self.assets, self.links, self.errors = set(), [], [], []

    def handle_starttag(self, tag, attrs):
        a = dict(attrs)
        if "id" in a:
            if a["id"] in self.ids:
                self.errors.append(f"duplicate id {a['id']}")
            self.ids.add(a["id"])
        if tag == "img":
            if not a.get("src"):
                self.errors.append("img without src")
            else:
                self.assets.append(a["src"])
            if not a.get("alt"):
                self.errors.append(f"img without alt: {a.get('src', '?')}")
        if tag == "a" and a.get("href"):
            self.links.append(a["href"])


def main(site_dir=None):
    src = SOURCE / "index.html"
    page = Page()
    html = src.read_text(encoding="utf-8")
    page.feed(html)
    bad = list(page.errors)
    for asset in page.assets:
        if asset.startswith(("data:", "http")):
            continue
        if not (SOURCE / asset).is_file():
            bad.append(f"missing source asset {asset}")
    text = src.read_text(encoding="utf-8")
    for route in ROUTES:
        if f'href="{route}"' not in text:
            bad.append(f"missing route {route}")
    for word in REQUIRED:
        if word.lower() not in text.lower():
            bad.append(f"missing copy: {word}")
    for word in FORBIDDEN:
        if word.lower() in text.lower():
            bad.append(f"forbidden copy: {word}")
    # (2.0) the portal is the page you are on, so it does not list itself: three accesses, the emulator
    # first (the highlighted one), then the studio, then the installer. A link to "./" inside "./" is the
    # redundant "Website" section this check used to require.
    at = text.find('id="accesos"')
    if at < 0:
        bad.append("no access section")
    else:
        order = [text.find(h, at) for h in ('href="emulator/"', 'href="webapp/editor/"',
                                            'href="webapp/installer/"')]
        if any(i < 0 for i in order):
            bad.append("the access section misses one of the three links")
        elif order != sorted(order):
            bad.append("the emulator is not the first access")
        primary = text[at:order[1]] if order[1] > 0 else ""
        if 'class="access-card primary"' not in primary:
            bad.append("the emulator is not the highlighted access")
        if 'href="./"' in text[at:at + text[at:].find("</section>")]:
            bad.append("the access section links to the portal itself")
    if "location.hash === \"#emu\"" in text:
        bad.append("the portal still redirects a #emu hash to the emulator")
    if "TODO" in text or "lorem ipsum" in text.lower():
        bad.append("placeholder copy")
    if ".reveal { opacity: 0" in text:
        bad.append("reveal hides copy until the scroll observer runs")
    if 'id="ver-sha"' not in text or "versions.json" not in text:
        bad.append("version panel is not wired to versions.json")
    # (v3.0.6) ONE LANGUAGE IN THE SOURCE. The portal used to ship Spanish copy with a runtime i18n layer that
    # translated it on load; the owner asked for English everywhere, so the copy is English now and the layer is
    # gone. What this check protects is that the page still DECLARES its language for screen readers and that the
    # removed machinery does not come back half-alive: an English page with a selector that switches nothing is
    # worse than no selector.
    if '<html lang="en">' not in text:
        bad.append("the portal does not declare lang=\"en\"")
    for gone in ('id="lang"', 'i18n.js', "QG_I18N", "Español", "中文"):
        if gone in text:
            bad.append(f"the portal still carries the removed language machinery ({gone!r})")

    if site_dir:
        out = Path(site_dir)
        versions = out / "firmware" / "versions.json"
        if not versions.is_file():
            bad.append(f"missing {versions}")
        else:
            listed = json.loads(versions.read_text(encoding="utf-8"))
            if not isinstance(listed, list) or not listed:
                bad.append("versions.json is empty")
            else:
                for entry in listed:
                    pkg = out / "firmware" / entry["file"]
                    raw = pkg.read_bytes() if pkg.is_file() else b""
                    if not raw:
                        bad.append(f"missing package {pkg}")
                    elif hashlib.sha256(raw).hexdigest() != entry["sha256"]:
                        bad.append(f"SHA-256 mismatch for {pkg}")
                    elif len(raw) != entry["size"]:
                        bad.append(f"size mismatch for {pkg}")
        for asset in page.assets:
            if not asset.startswith(("data:", "http")) and not (out / asset).is_file():
                bad.append(f"missing built asset {asset}")
        for href in page.links:
            if href.startswith(("http", "mailto:", "#", "data:")):
                continue
            target = out / href.split("#", 1)[0].split("?", 1)[0]
            if not (target.is_file() or (target.is_dir() and (target / "index.html").is_file())):
                bad.append(f"link goes nowhere in the build: {href}")
        # The portal test above only follows the portal's links. The same depth mistake used to
        # hide in /emulator/ and /webapp/editor/ (their links resolve from a different directory),
        # so verify every local href in each generated page as the browser would. The optional
        # stock FM-1.fwsc is intentionally absent from a build without it and is not fetched.
        built_pages = [out / "index.html", out / "emulator" / "index.html",
                       out / "webapp" / "editor" / "index.html", out / "webapp" / "installer" / "index.html"]
        for built in built_pages:
            if not built.is_file():
                bad.append(f"missing built page {built}")
                continue
            sub = Page()
            sub.feed(built.read_text(encoding="utf-8"))
            for href in sub.links:
                if href.startswith(("http", "mailto:", "#", "data:")) or "FM-1.fwsc" in href:
                    continue
                target = (built.parent / href.split("#", 1)[0].split("?", 1)[0]).resolve()
                if not (target.is_file() or (target.is_dir() and (target / "index.html").is_file())):
                    bad.append(f"link goes nowhere from {built.relative_to(out)}: {href}")
        # (v2.0.0) the site's emulator is the one its own record names: the root serves the emulator built
        # from the commit of the signed package, /preview serves this build's. Comparing that copy with
        # build/emu would call the stable channel stale for doing exactly what it is meant to do.
        emu, built = out / "emulator", HERE.parent / "build" / "emu"
        versions = out / "firmware" / "versions.json"
        if (emu / "manifest.json").is_file() and versions.is_file():
            try:
                a = json.loads((emu / "manifest.json").read_text(encoding="utf-8"))
                b = (json.loads(versions.read_text(encoding="utf-8"))[0].get("emulator") or {})
            except (ValueError, IndexError) as e:
                bad.append(f"bad emulator manifest: {e}")
            else:
                if b and a.get("commit") != b.get("commit"):
                    bad.append(f"the emulator beside this site is not the one its record names "
                               f"({a.get('commit')} != {b.get('commit')}) in {emu}")
                if a.get("commit") and f'<code id="build-commit">{a["commit"]}</code>' not in (emu / "index.html").read_text(encoding="utf-8"):
                    bad.append("emulator page does not name its manifest's commit")
        # (FASE 8) `sha256sum -c` IS THE CONTRACT OF THAT FILE, so a line is two fields and nothing else.
        # An annotated entry -- "…  felucca.bin  (577572 B, from the build record)" -- reads as a file name,
        # cannot be opened, and fails the whole file, taking the package's own check down with it.
        sums = out / "firmware" / "SHA256SUMS"
        if sums.is_file():
            import re as _re                       # (hashlib is the module's own: a local import would shadow it)
            for no, line in enumerate(sums.read_text(encoding="utf-8").splitlines(), 1):
                if not line.strip():
                    continue
                h, sep, name = line.partition("  ")
                if not sep or not _re.fullmatch(r"[0-9a-f]{64}", h) or not name or " " in name:
                    bad.append(f"firmware/SHA256SUMS:{no} is not a `sha256sum -c` line: {line[:60]!r}")
                    continue
                f = out / "firmware" / name
                if not f.is_file():
                    bad.append(f"firmware/SHA256SUMS names {name}, which is not on the site")
                elif hashlib.sha256(f.read_bytes()).hexdigest() != h:
                    bad.append(f"firmware/SHA256SUMS says {h[:16]}… for {name}, the file hashes differently")

    # the access grid: WEB SITE is the dominant box and fills it, Web Studio shares the editor's,
    # USB INSTALLER is the only way in (the FLASH FM-1 entry is gone) and takes both cells it
    # shared with it, and the emulator is never called "Emulador" on this page
    acc = html.split('id="accesos"', 1)[-1].split("</section>", 1)[0]
    if ".access-card.primary { grid-column: 1; grid-row: 1 / span 2; align-content: space-between; }" not in html:
        bad.append("the primary access card does not span both rows and fill them")
    if ".access-card { display: grid; gap: 7px; min-height: 100%;" not in html:
        bad.append("an access card does not fill its box")
    if ".access-card.wide { grid-column: 2; grid-row: 2; }" not in html:
        bad.append("USB INSTALLER does not sit under the studio in the second column")
    for want in ('WEB EMULATOR', 'Web Emulator', 'WEB STUDIO · WEBAPP / EDITOR', 'USB INSTALLER',
                 'Open Web Emulator'):
        if want not in acc:
            bad.append(f"the access grid is missing {want!r}")
    if 'WEB SITE' in acc:
        bad.append("the access grid still lists the portal inside the portal")
    for wrong in ('Abrir el emulador', '>Emulador<', 'COPYLEFT', 'FLASH FM-1', 'Flash FM-1'):
        if wrong in acc:
            bad.append(f"the access grid still says {wrong!r}")
    if not re.search(r'<a[^>]*class="access-card primary"[^>]*href="emulator/"', acc):
        bad.append("the whole emulator card must be the link (the anchor carries the card)")
    if '.access-card.primary, .access-card.wide { grid-column: auto; grid-row: auto; }' not in html:
        bad.append("the dominant access card keeps two rows on a phone")

    # (7.x) the support box: a plain external link to Mercado Pago, nothing else
    sup = html.split('id="apoyo"', 1)[-1].split("</section>", 1)[0] if 'id="apoyo"' in html else ""
    if 'href="https://link.mercadopago.com.uy/quantumgammawave"' not in sup:
        bad.append("the support section does not link to Mercado Pago")
    if 'target="_blank"' not in sup or "noopener" not in sup:
        bad.append("the support link does not open externally and safely")
    for wrong in ("paypal", "stripe", "<form", "fetch(", "XMLHttpRequest"):
        if wrong in sup.lower():
            bad.append(f"the support section carries {wrong!r}: it must stay a plain link")
    # (v3.1.7) the box is written in the project's own language -- the commit that brought the Mercado
    # Pago link in wrote it in Spanish, and the portal the site serves is that one. The check names the
    # copy the reader gets, not the English draft the template used to carry: it had drifted, and this
    # test passed only because it read `web/site/index.html` while the site served `site/index.html`.
    for want in ("Apoyá Quantum GammaWave", "Donar con Mercado Pago"):
        if want not in sup:
            bad.append(f"the support section is missing {want!r}")

    for line in bad:
        print(f"site: {line} FAIL")
    print(f"site: {len(page.ids)} ids, {len(page.assets)} images, {len(page.links)} links, "
          f"{len(bad)} FAILED")
    return 1 if bad else 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1] if len(sys.argv) > 1 else None))
