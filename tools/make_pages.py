#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 Charles Vestal
# Copyright (C) 2026 GRAN PRIX contributors
# After AMB-1's tools/make_pages.py (Charles Vestal).
"""Make the GRAN PRIX site for GitHub Pages:

  index.html                  what GRAN PRIX is, and the ways in: try, install, manual, download, source
  img/                        screenshots (docs/img)
  emu/                        GRAN PRIX in the browser (app/build/emu, from ./build.sh --web)
  words/                      the screen reader's words files (app/web/words, from app/words.tsv)
  manual/index.html, img/     the manual (fm1-base's tools/manual_html.py, from docs/MANUAL.md)
  install/index.html          fm1-base's web installer (Chrome or Edge, Web MIDI)        } with a release
  firmware/granprix-X.Y.fwsc  the package the installer writes; also the download         } package only

  tools/make_pages.py OUT_DIR [PACKAGE VERSION]

The package must be a release build (./build.sh --release X.Y, or GitHub's release workflow): its identity is
what the installer checks the download against. Without one, the site has everything but the installer."""
import hashlib
import html
import json
import re
import shutil
import subprocess
import sys
from pathlib import Path

SRC = Path(__file__).resolve().parents[1]
BASE = SRC / "base"
sys.path.insert(0, str(BASE / "tools"))
from make_site import MBOOT_VERSION, product_of, read_conf, strip_module  # noqa: E402  (fm1-base's: the package format)

CONF = read_conf(SRC / "app" / "fm1.toml")
REPO = CONF["repo"]
NAME = "GRAN PRIX"

LANDING = """<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>GRAN PRIX · racing music for the M-VAVE FM-1</title>
<meta name="claude:search" content="The home page of GRAN PRIX, a free firmware that turns a small FM synthesizer into a generative racing-music machine with a rainbow-striped road on its screen. Visitors can play it in the browser, install it, or read the manual. Dark night-sky page with gold headings and pixel-art screenshots, like a chiptune or retro game site.">
<meta name="description" content="A generative racing-music firmware for the M-VAVE FM-1. Every race is a new, original tune, and a rainbow-striped road shows the music.">
<meta name="theme-color" content="#0b0a26">
<style>
:root { --night: #0b0a26; --card: #1a1546; --ink: #f6f3ff; --muted: #c9c2ee; --gold: #ffcd3c; --pink: #ff78b4;
        color-scheme: dark; }
body { background: var(--night); color: var(--ink); margin: 0; padding: 40px 18px 64px;
       font: 400 19px/1.6 system-ui, -apple-system, "Segoe UI", Roboto, sans-serif; }
main { max-width: 44rem; margin: 0 auto; }
.rainbow { height: 10px; border-radius: 5px; margin: 0 0 22px;
           background: linear-gradient(90deg, #f04058, #ff9630, #ffe240, #54de6e, #4696ff, #b268f6); }
h1 { font-size: 3.4rem; line-height: 1; margin: 0 0 .4rem; letter-spacing: .06em; color: var(--gold); }
.sub { font-size: 1.1rem; color: var(--muted); margin: 0 0 1.4rem; }
.lede { font-size: 1.22rem; margin: 0 0 1.6rem; }
h2 { font-size: 1.35rem; color: var(--gold); margin: 2.4rem 0 .6rem; }
.shots { display: grid; grid-template-columns: repeat(auto-fit, minmax(150px, 1fr)); gap: 12px; margin: 0 0 1.8rem; }
.shots img { width: 100%; height: auto; image-rendering: pixelated; border-radius: 10px; border: 2px solid #2c2566; }
.ways { display: grid; gap: 12px; margin: 0 0 1rem; }
.ways a { display: block; text-decoration: none; color: var(--ink); background: var(--card); border: 2px solid #2c2566;
          border-radius: 12px; padding: 14px 18px; }
.ways a:first-child { border-color: var(--gold); }
.ways a:hover, .ways a:focus-visible { border-color: var(--pink); }
a:focus-visible { outline: 3px solid var(--gold); outline-offset: 3px; }
.ways strong { font-size: 1.2rem; display: block; }
.ways span { color: var(--muted); font-size: 1rem; }
.ways .off { opacity: .6; }
ul { padding-left: 1.3rem; } li { margin: 0 0 .45rem; } li::marker { color: var(--pink); }
p.small { color: var(--muted); font-size: .95rem; }
a { color: var(--ink); text-decoration-color: var(--pink); text-decoration-thickness: 2px; text-underline-offset: 3px; }
code { font-size: .9em; }
</style>
</head>
<body>
<main>
<div class="rainbow"></div>
<h1>GRAN PRIX</h1>
<p class="sub">A racing-music machine for the M-VAVE FM-1</p>
<p class="lede">Switch it on and a race begins: a countdown, a few laps of a brand-new tune, a faster final
lap, a fanfare and a gold cup. Then the next race, with a new tune, in one of seven styles. Or let it play on
without stopping. Press any keys to play along: nothing you play sounds wrong.</p>
<div class="shots">
  <img src="img/screen-race.png" width="240" height="240" alt="the rainbow-striped road bending to the left, coloured note-lights coming down it, the kart at the bottom, LAP 3/3 in gold">
  <img src="img/screen-night.png" width="240" height="240" alt="The NIGHT CITY style: a striped sun setting behind a city skyline, the road leading towards it, LAP 1/2">
  <img src="img/screen-beach.png" width="240" height="240" alt="The BEACH style: the road crossing the sea at sunset, an island with a palm tree, LAP 1/3">
  <img src="img/screen-mountain.png" width="240" height="240" alt="The MOUNTAIN style: snow-capped peaks in the morning light, a rainbow road of autumn colours, LAP 1/3">
  <img src="img/screen-snow.png" width="240" height="240" alt="The SNOW style: pine trees and snow falling at a pink twilight, an icy blue road, LAP 1/4">
  <img src="img/screen-space.png" width="240" height="240" alt="The SPACE style: a banded blue planet rising in a teal nebula, LAP 1/3">
  <img src="img/screen-desert.png" width="240" height="240" alt="The DESERT style: a big sun setting over orange dunes, LAP 1/2">
  <img src="img/screen-cup.png" width="240" height="240" alt="A gold trophy and the words GOLD CUP over the road">
</div>
<nav class="ways" aria-label="Get GRAN PRIX">
  <a href="emu/"><strong>Try it in the browser</strong><span>Watch it race and play along with a mouse, a touch screen or the computer keyboard. It runs the same code as the FM-1, so you don't need one.</span></a>
  __INSTALL__
  <a href="manual/"><strong>Manual</strong><span>Start playing in a minute, then read about everything else.</span></a>
  <a href="__REPO__"><strong>Source</strong><span>On GitHub, under MPL-2.0.</span></a>
</nav>

<h2>The music</h2>
<p>Every tune is original, composed by the firmware itself in the spirit of 16-bit console racing music: a
catchy motif, its echo, a turn, and a cadence that lands home. It's played on a band of small FM voices (lead,
slap bass, chord stabs, an arpeggio) with drums and a console-style echo. The race number is the tune's seed,
so race 7 is always the same tune. Seven styles: CLASSIC (bright and quick), NIGHT CITY (minor, a steady beat,
long held chords), BEACH (relaxed and swinging, a steel drum for the tune), MOUNTAIN (fast rock, a gritty lead),
SNOW (sleigh bells and a glockenspiel), SPACE (dreamy, a running arpeggio, a long echo) and DESERT (a dum-tek
groove, a plucked lute).</p>

<p class="small">GRAN PRIX is built on <a href="https://github.com/charlesvestal/fm1-amb">AMB-1</a> by Charles
Vestal, and on fm1-base and felucca-bsp, which grew out of Felucca by Leo Kuroshita (Hügelton Instruments).
To go back to the official firmware, use "Back to the stock firmware" in the installer, or M-VAVE's own updater
from <a href="https://www.m-vave.com/download">m-vave.com/download</a>. Installing other firmware is at your own
risk. M-VAVE and FM-1 are trademarks of their owners. GRAN PRIX is not affiliated with M-VAVE or Hügelton
Instruments.</p>
</main>
</body>
</html>
"""

INSTALL = """<a href="install/"><strong>Install <em>v__VERSION__</em></strong><span>Connect your FM-1 by USB and install from Chrome or Edge. There's nothing to install on your computer.</span></a>
  <a href="firmware/__PKG__"><strong>Download __PKG__</strong><span>For the command-line installer: <code>python3 base/tools/fm1_install.py __PKG__</code></span></a>"""
NO_INSTALL = """<a class="off" href="__REPO__/releases"><strong>Install</strong><span>The installer appears here with the first release.</span></a>"""


def installer(out, pkg, version):
    raw = pkg.read_bytes()
    product = product_of(raw)
    prefix = CONF.get("id_prefix", "FM-1_0")
    if not re.fullmatch(re.escape(prefix) + r"\d{6}", product):
        raise SystemExit(f"{pkg}: identity {product!r}: make a release build (./build.sh --release X.Y)")
    if b"FELUCCA-LOADER-1" not in raw:
        raise SystemExit(f"{pkg}: no update loader in it")
    name = f"granprix-{re.sub(r'[^A-Za-z0-9.-]', '-', version)}.fwsc"
    for d in ("install", "firmware"):
        (out / d).mkdir(parents=True, exist_ok=True)
    shutil.copy(pkg, out / "firmware" / name)
    page = (BASE / "web" / "installer.html").read_text(encoding="utf-8")
    lib = "\n".join(strip_module((BASE / "web" / f).read_text(encoding="utf-8"))
                    for f in ("fm1ports.js", "fm1pkg.js", "fm1ota.js"))
    boot = BASE / "web" / "m-bootloader" / f"fm1-uboot-{MBOOT_VERSION}.fwsc"   # m-bootloader (MIT), offered after
    boot_name = f"m-bootloader-{MBOOT_VERSION}.fwsc"
    shutil.copy(boot, out / "firmware" / boot_name)
    shutil.copy(BASE / "web" / "m-bootloader" / "LICENSE", out / "firmware" / "m-bootloader-LICENSE.txt")
    meta = json.dumps({"version": version, "product": product, "pkg": "../firmware/" + name,
                       "backup": bool(CONF.get("backup")),
                       "boot": {"pkg": "../firmware/" + boot_name, "version": MBOOT_VERSION,
                                "sha256": hashlib.sha256(boot.read_bytes()).hexdigest()}})
    for mark in ("/*LIB*/", "/*META*/", "/*APP*/"):
        if page.count(mark) != 1:
            raise SystemExit(f"base/web/installer.html must contain {mark} once")
    for key, val in (("NAME", NAME), ("REPO", REPO), ("REPO_SHORT", re.sub(r"^https?://", "", REPO)),
                     ("LICENSE", CONF.get("licence", "MPL-2.0")), ("CREDITS", " " + CONF.get("credits", ""))):
        page = page.replace("{{" + key + "}}", val)
    (out / "install" / "index.html").write_text(page.replace("/*LIB*/", lib).replace("/*META*/", meta)
                                                .replace("/*APP*/", "null"), encoding="utf-8")
    return INSTALL.replace("__VERSION__", html.escape(version)).replace("__PKG__", name), name


def main(out, pkg=None, version=None):
    out = Path(out)
    if out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True)
    ways, name = NO_INSTALL, None
    if pkg:
        ways, name = installer(out, Path(pkg), version)
    (out / "manual").mkdir()
    subprocess.run([sys.executable, str(BASE / "tools" / "manual_html.py"), str(SRC / "docs" / "MANUAL.md"),
                    str(out / "manual" / "index.html"), "--name", NAME, "--repo", REPO,
                    "--tagline", CONF.get("tagline", "")], check=True, capture_output=True)
    shutil.copytree(SRC / "docs" / "img", out / "manual" / "img")
    shutil.copytree(SRC / "docs" / "img", out / "img")
    (out / "index.html").write_text(LANDING.replace("__INSTALL__", ways).replace("__REPO__", REPO), encoding="utf-8")
    emu = SRC / "app" / "build" / "emu"
    if not (emu / "app.wasm").exists():
        raise SystemExit("no app/build/emu/app.wasm: run ./build.sh --web (needs Emscripten)")
    shutil.copytree(emu, out / "emu", ignore=shutil.ignore_patterns("o2"))
    page = (out / "emu" / "index.html").read_text(encoding="utf-8")   # the name as it is said, with its space
    (out / "emu" / "index.html").write_text(page.replace(">GRANPRIX<", ">GRAN PRIX<")
                                            .replace("<title>GRANPRIX", "<title>GRAN PRIX"), encoding="utf-8")
    shutil.copytree(SRC / "app" / "web" / "words", out / "words")
    shutil.copytree(BASE / "web" / "fonts", out / "fonts")           # the emulator's fonts (../fonts/fonts.css)
    (out / ".nojekyll").write_text("")
    print(f"site: {out}: index.html, emu/, manual/, words/" + (f", install/, firmware/{name}" if name else ""))


if __name__ == "__main__":
    if len(sys.argv) not in (2, 4):
        sys.exit(__doc__)
    main(*sys.argv[1:])
