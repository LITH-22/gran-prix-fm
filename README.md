# GRAN PRIX for the M-VAVE FM-1

GRAN PRIX turns the M-VAVE FM-1 into a little racing-music machine. Switch it on and a race begins: a countdown,
three laps of a brand-new tune, a faster final lap, a fanfare and a gold cup. Then the next race, with a new tune.
Press any keys to play along: nothing you play sounds wrong.

![The rainbow-striped road, with note-lights coming down it](docs/img/screen-race.png) ![Sparkles from the keys](docs/img/screen-keys.png) ![The gold cup](docs/img/screen-cup.png)

- **Try it in your browser** (no FM-1 needed): <https://lith-22.github.io/gran-prix-fm/emu/>
- **Install it** (Chrome or Edge, with the FM-1 plugged in): <https://lith-22.github.io/gran-prix-fm/install/>
- **Read the manual**: <https://lith-22.github.io/gran-prix-fm/manual/> (source: [docs/MANUAL.md](docs/MANUAL.md))
- **Download the firmware file**: [releases](https://github.com/LITH-22/gran-prix-fm/releases)

## The music

Every tune is original, composed by the firmware from the race's number: the same number, the same tune. A race
has a key (major or Mixolydian), a tempo, two chord progressions and three melodies. Each melody is built like a
song's phrase: a two-bar motif, its echo fitted to the next chords, a contrast or a sequence, and a cadence that
lands on a chord tone. A band of small two-operator FM voices plays it (lead, slap bass, chord stabs, an
arpeggio), with drums and an echo in the style of a 16-bit games console.

| Stage | What happens |
| --- | --- |
| READY, 3 2 1 GO! | Three low beeps and a high one |
| Lap 1 | The band, then the tune: phrase A, phrase B |
| Lap 2 | The same, with a sparkling arpeggio |
| Final lap | A rising call, then faster, a semitone higher, driving drums |
| Finish | A fanfare |
| Gold cup | A slow, gentle tune; then the next race |

When you play, a white key plays the nearest note of the race's scale, and a black key the nearest note of the
chord playing now. A note that would rub against the chord (a semitone above one of its tones) moves onto it.
`tests/host/gp_test.c` checks every key, in every key, on every chord.

## Controls

| | |
| --- | --- |
| Keys | Play along |
| PLAY | Pause / go on |
| PRESETS or SELECT | The next race (or the one before) |
| ALGORITHM | Your keys' sound: PIANO, BELLS, TRUMPET, ORGAN |
| OCT− / OCT+ | Your keys' octave |
| KNOB 1–4 | Speed, the tune's volume, echo, loudness |
| HOME | A card listing the controls |
| SAVE | Save the settings (they also save themselves 8 seconds after a change) |

## Building and testing

GRAN PRIX is an app on [fm1-base](https://github.com/charlesvestal/fm1-base) (`base/`, a git submodule), forked from
[AMB-1](https://github.com/charlesvestal/fm1-amb). Clone with `--recursive`. Details are in [BUILDING.md](BUILDING.md).

```
sh tests/run_tests.sh                                       # the instrument, the app in a simulator, the web build
./build.sh --host                                           # the simulator: app/build/host/granprix_host
./build.sh --web                                            # the browser emulator: app/build/emu/
./build.sh                                                  # the firmware: app/build/granprix.fwsc (JieLi's toolchain)
python3 base/tools/fm1_install.py app/build/granprix.fwsc   # install it over USB
```

You don't need the JieLi toolchain to make a release. Push a tag (`git tag v1.0 && git push origin v1.0`) and GitHub
builds the firmware with the shared FM-1 builder, signs it, and publishes it as a release. The site (the emulator,
the installer and the manual) then rebuilds itself on GitHub Pages.

## Credits

GRAN PRIX is built on [AMB-1](https://github.com/charlesvestal/fm1-amb) by Charles Vestal (its structure, its
command queue and threading, its tests and its site), and on [fm1-base](https://github.com/charlesvestal/fm1-base)
and [felucca-bsp](https://github.com/hugelton/felucca-bsp), from [Felucca](https://github.com/hugelton/Felucca) by
Leo Kuroshita (Hügelton Instruments). The music engine, the screen and the controls are GRAN PRIX's own. MPL-2.0;
see [LICENSING.md](LICENSING.md).

Installing other firmware is at your own risk. The web installer can put M-VAVE's own firmware back, and so can
M-VAVE's updater from <https://www.m-vave.com/download>.

M-VAVE and FM-1 are trademarks of their owners. GRAN PRIX is not affiliated with M-VAVE or Hügelton Instruments.
