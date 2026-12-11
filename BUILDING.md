# Building GRAN PRIX

GRAN PRIX is an app on [fm1-base](https://github.com/charlesvestal/fm1-base) (`base/`, a git submodule, with
felucca-bsp inside it). Clone with `--recursive`, or after cloning:

```
git submodule update --init --recursive
```

`./build.sh` runs fm1-base's build (`base/tools/build.py`) on `app/`, whose settings are in `app/fm1.toml`. It
makes, in `app/build/`:

| File | What |
| --- | --- |
| `granprix.bin` | the firmware app |
| `loader/ota.bin` | the update loader (felucca-bsp's) |
| `granprix.fwsc` | the installable package (app + loader) |

## Prerequisites (macOS)

- Python 3 with Pillow: `pip3 install Pillow` (Homebrew's Python, with libraqm, for the fonts).
- Docker Desktop, or podman with a `docker` script that runs `exec podman "$@"` first on your PATH. The JieLi
  toolchain is Linux x86-64 only; the build runs it in a `linux/amd64` `debian:bookworm-slim` container
  (Rosetta on Apple silicon). Keep the source tree in a folder the container can share, e.g. under `/Users`.
- The JieLi Linux toolchain (clang 4.0.1 for pi32v2, from JieLi's package server): see fm1-base's README.
- The JieLi AC79 SDK (Apache-2.0). The package uses three of its files (`cpu/wl82/tools/uboot.boot`,
  `cfg_tool.bin`, `cfg/eq_cfg_hw.bin`); none of it is part of this tree or of git.

  ```
  git clone --depth 1 --branch AC79NN_SDK_V1.2.1_2023-12-13 \
      https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK.git ~/fw-AC79_AIoT_SDK
  ```

- Emscripten (optional, for the browser builds) and Node.js (optional, for their tests).

On Linux x86-64 the toolchain runs natively and no container is needed.

## Build

```
./build.sh                    # app/build/granprix.fwsc
./build.sh --release X.Y      # app/build/granprix-X.Y.fwsc, identity FM-1_473XXYYZZ
./build.sh --host             # the simulator: app/build/host/granprix_host
./build.sh --web              # the browser emulator: app/build/emu/
```

`JIELI_TOOLCHAIN` and `AC79_SDK` override the default locations (`~/.jieli/toolchain`, `~/fw-AC79_AIoT_SDK`),
`PYTHON` the Python that runs the build. The build also checks the image, RAM and pool sizes, that register access
stays in felucca-bsp, and that no double-precision code is linked.

## Tests

```
sh tests/run_tests.sh             # GRAN PRIX's
sh base/tests/run_tests.sh        # fm1-base's own
```

GRAN PRIX's: the instrument (`tests/host/gp_test.c`); the update path against `app/build/granprix.fwsc`; the browser
build in Node; and the whole app in the simulator (`tests/scenarios/*.gp`: a whole race from power-on), with audio and
screenshots in `app/build/scenarios/`.

`app/build/host/granprix_host SCRIPT OUTDIR` runs one script. The commands are listed at the top of
`base/host/plat_host.c`, and GRAN PRIX's own checks at the top of `app/host.c`.

## Install

From the command line (needs `pip3 install mido python-rtmidi`):

```
python3 base/tools/fm1_install.py app/build/granprix.fwsc
```

Installing firmware is at your own risk. Hold OCT− and OCT+ for 5 seconds for the update mode. If the FM-1 no
longer starts but reaches the chip's update mode (4C4A:8057 on USB), `base/bsp/tools/fm1_rescue.sh` puts stock
firmware back from a Mac.

## Publishing a release

A release is built on GitHub from its tag, so anyone can check that the package came from this source:
`.github/workflows/release.yml` calls the shared FM-1 builder,
[`zvenson/fm1-build` at `v1`](https://github.com/zvenson/fm1-build/tree/v1). The builder checks out the tagged
commit, installs JieLi's Linux toolchain and the AC79 SDK at its fixed tag, runs `./build.sh --release X.Y` and
`tests/run_tests.sh`, then signs build provenance for `granprix-X.Y.fwsc`. No toolchain is needed on your computer.

1. Push the tag (`git tag vX.Y && git push origin vX.Y`), or publish a release with a new tag on GitHub's website
   (Releases, Draft a new release, a new tag `vX.Y` on `main`). A tag with a suffix (`v1.1-beta`) is a prerelease.
2. When the release is published, `.github/workflows/pages.yml` rebuilds the site on GitHub Pages: the landing page,
   the browser emulator, the manual, and the installer with the new package. (In the repository's settings, Pages
   must be set to deploy from GitHub Actions.)

A local release build (`./build.sh --release X.Y`, package `app/build/granprix-X.Y.fwsc`) is still how to try one on
the FM-1 before tagging.
