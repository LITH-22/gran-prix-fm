# GRAN PRIX for the M-VAVE FM-1

GRAN PRIX turns the M-VAVE FM-1 into a little racing-music machine. Switch it on and a race begins: a countdown,
a few laps of a brand-new tune, a faster final lap, a fanfare and a gold cup. Then the next race, with a new tune,
in one of seven styles: CLASSIC, NIGHT CITY, BEACH, MOUNTAIN, SNOW, SPACE or DESERT. Or let it play on without
stopping (ENDLESS). Press any keys to play along: nothing you play sounds wrong.

![The rainbow-striped road, with note-lights coming down it](docs/img/screen-race.png) ![NIGHT CITY: a striped sun setting behind the city](docs/img/screen-night.png) ![BEACH: a sunset over the sea](docs/img/screen-beach.png) ![MOUNTAIN: snow-capped peaks in the morning](docs/img/screen-mountain.png) ![SNOW: pine trees and snow falling at twilight](docs/img/screen-snow.png) ![SPACE: a blue planet rising](docs/img/screen-space.png) ![DESERT: a big sun setting over the dunes](docs/img/screen-desert.png) ![The gold cup](docs/img/screen-cup.png)

- **Try it in your browser** (no FM-1 needed): <https://lith-22.github.io/gran-prix-fm/emu/>
- **Install it** (Chrome or Edge, with the FM-1 plugged in): <https://lith-22.github.io/gran-prix-fm/install/>
- **Read the manual**: <https://lith-22.github.io/gran-prix-fm/manual/> (source: [docs/MANUAL.md](docs/MANUAL.md))
- **Download the firmware file**: [releases](https://github.com/LITH-22/gran-prix-fm/releases)

## The music

Every tune is original, composed by the firmware from the race's number and its style: the same number and style,
the same tune. A race has a key (major, Mixolydian, minor or Phrygian dominant), a tempo, two chord progressions
and three melodies. Each melody is built like a song's phrase: a two-bar motif, its echo fitted to the next chords,
a contrast or a sequence, and a cadence that lands on a chord tone. A band of small two-operator FM voices plays it,
with drums and an echo in the style of a 16-bit games console.

| Style | Its music |
| --- | --- |
| CLASSIC | Major or Mixolydian, 132–156 BPM: rock drums, slap bass, chord stabs (v0.1's sound and tunes) |
| NIGHT CITY | Minor, 100–118 BPM: four on the floor, an octave-pulse bass, held pads, long notes |
| BEACH | Major or Mixolydian, 96–111 BPM, swung: a clave on a woodblock, a calypso bass, off-beat marimba, a steel drum |
| MOUNTAIN | Minor or Mixolydian, 160–176 BPM: driving rock drums (a double kick on the final lap), a galloping bass, chugging chords, a gritty lead |
| SNOW | Major or Mixolydian, 112–124 BPM: sleigh-bell hats, an oom-pah bass, soft held pads, a glockenspiel |
| SPACE | Minor or major, 104–116 BPM, half time: a pad under a running bell arpeggio, a sparse bass, long notes, a long echo |
| DESERT | Phrygian dominant or minor, 100–120 BPM, lightly swung: a dum-tek groove on a low tom and a woodblock, plucked chords, a lute |

The race's shape is generated too, from the same number: two to four laps, each a few phrases in a new order,
sometimes after a breakdown.

| Stage | What happens |
| --- | --- |
| READY, 3 2 1 GO! | Three low beeps and a high one (it can be turned off) |
| Lap 1 | The band, then the tune: phrase A, phrase B |
| Middle laps | The phrases in a new order, sometimes after a breakdown, with a sparkling arpeggio |
| Final lap | A rising call, then faster, a semitone higher, driving drums |
| Finish | A fanfare (it can be turned off, with the cup) |
| Gold cup | A slow, gentle tune; then the next race |

In ENDLESS mode there are no laps: the next phrases are chosen as it plays (the tune, a breakdown, a key change),
and after a few minutes a drum fill leads into the next tune. HOLD TUNE keeps the same tune; SHUFFLE picks a style
for each new one.

When you play, a white key plays the nearest note of the race's scale, and a black key the nearest note of the
chord playing now. A note that would rub against the chord (a semitone above one of its tones) moves onto it.
`tests/host/gp_test.c` checks every key, in every key, on every chord.

## Controls

| | |
| --- | --- |
| Keys | Play along |
| PLAY | Pause / go on |
| PRESETS | The style: CLASSIC, NIGHT CITY, BEACH, MOUNTAIN, SNOW, SPACE, DESERT |
| SELECT | The next race in the style (or the one before) |
| ALGORITHM | Your keys' sound: PIANO, BELLS, TRUMPET, ORGAN |
| OCT− / OCT+ | Your keys' octave |
| KNOB 1–4 | Tempo (AUTO, or 70–180 BPM), the tune's volume, echo, loudness |
| SAVE | Skip to the next lap (ENDLESS: the next part). Held: save the settings (they also save themselves) |
| HOME | A card listing the controls. Held: the options (MODE, STYLE, COLORS, SHUFFLE, HOLD TUNE, COUNTDOWN, FANFARE, TEMPO) |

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
