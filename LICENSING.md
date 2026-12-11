# GRAN PRIX licensing

GRAN PRIX is free software under the **Mozilla Public License 2.0** (`MPL-2.0`, full text in `LICENSE`), file by
file. If you change one of its files and share the result, share that file's source under the MPL. It is a fork of
[AMB-1](https://github.com/charlesvestal/fm1-amb) (MPL-2.0) and is built on
[fm1-base](https://github.com/charlesvestal/fm1-base) and [felucca-bsp](https://github.com/hugelton/felucca-bsp)
(`base/`, a git submodule), both MPL-2.0.

## Where the code comes from

| What | Origin | Licence |
| --- | --- | --- |
| The platform: `base/` (boot, USB and USB audio, the TRS jack, storage, the update path, screen, panel, the screen reader, the host simulator and the browser emulator, build and install tools) | [fm1-base](https://github.com/charlesvestal/fm1-base) and [felucca-bsp](https://github.com/hugelton/felucca-bsp), from [Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita (@kurogedelic), Hügelton Instruments, under MPL-2.0 with his permission ([felucca-bsp#4](https://github.com/hugelton/felucca-bsp/issues/4)) | MPL-2.0 |
| `app/app.c`, `app/app.h`, `app/host.c`, `app/dsp/gp.c` and `gp.h` (the command queue and threading), `tests/run_tests.sh`, `tests/host/emu_test.mjs`, `tools/make_pages.py`, `build.sh`, `.github/workflows/release.yml` | AMB-1, Charles Vestal; changed for GRAN PRIX | MPL-2.0 |
| The music engine (`app/dsp/gp.c`: the composer, the race, the voices, the drums, the echo), the screen and controls (`app/ui.c`), `tests/host/gp_test.c`, `tests/scenarios/`, `docs/`, `.github/workflows/pages.yml` | GRAN PRIX contributors | MPL-2.0 |
| The idea of a browser emulator for FM-1 firmware (fm1-base's emulator) | [Groove OS](https://www.groove-os.com/) by Peter Gombos; no code from it | credit only |

## Third-party material

| What | Licence | Where |
| --- | --- | --- |
| Fonts: Barlow Semi Condensed (The Barlow Project Authors), Terminus (Dimitar Toshkov Zhekov) | SIL OFL 1.1 | `base/assets/fonts/` |
| JieLi AC79 SDK: `uboot.boot`, `cfg_tool.bin`, `eq_cfg_hw.bin` are read from your SDK checkout at build time and placed in the package; no SDK files are in this tree | Apache-2.0 | <https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK> |
| m-bootloader, offered by the web installer (`base/web/m-bootloader/`) | MIT | its `LICENSE` |

## The music

All of GRAN PRIX's music is original. The firmware composes every tune itself, from a race's number, in the spirit
of 16-bit console racing music. It contains no melodies, samples, artwork or characters from any game.

## Trademarks

"Felucca" and "Hügelton Instruments" are names of Hügelton Instruments. "M-VAVE" and "FM-1" are trademarks of their
respective owners, used here only to say what hardware GRAN PRIX runs on. GRAN PRIX is independent firmware; it is
not affiliated with, endorsed by or supported by any of them.

## Radio

GRAN PRIX never enables the Bluetooth / Wi-Fi radio of the hardware.
