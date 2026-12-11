/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal
 * Copyright (C) 2026 GRAN PRIX contributors
 * GRAN PRIX for the M-VAVE FM-1: the instrument. Built on AMB-1 by Charles Vestal (its command queue, its
 * threading and its contract with fm1-base); the music engine below is new.
 *
 * A generative "Sunday race": every race is a new, original tune in the spirit of 16-bit console racing music,
 * written by the engine from the race's number and its style (the same number and style, the same tune). A style
 * (CLASSIC, NIGHT CITY, BEACH, MOUNTAIN, SNOW, SPACE, DESERT) is a kind of music: its scales and chord loops, its
 * tempos, its drums, bass and chords, and its voices.
 *
 * In RACE mode the race's shape is written too, from the same number: two to four laps, each a few phrases
 * (A, B, sometimes a breakdown), then the final lap with its rising call (faster, a semitone higher):
 *
 *   GRID     a countdown: three low beeps and a high GO (it can be turned off)
 *   LAP 1    the band starts (drums, bass, chords), then the tune: phrase A, phrase B
 *   LAPS     the tune again, its phrases in a new order, with a sparkling arpeggio added
 *   FINAL    a rising call, then faster and a semitone higher, driving drums, the tune once more
 *   FINISH   a fanfare, then COOL: a slow, gentle tune under the cup (both can be turned off); then the next race
 *
 * In ENDLESS mode the music never stops: the next phrases are chosen as it plays (the tune, its B part, a
 * breakdown, a key change), and after a few minutes a one-bar turn leads into the next tune.
 *
 * HOLD keeps the same tune instead of the next; SHUFFLE gives each new tune a style at random. TEMPO is the style's
 * own (AUTO) or a fixed BPM.
 *
 * Every voice is a small two-operator FM voice (or a square, for the beeps), voiced in the low and middle
 * register, with a gentle top end: made to be heard by ears that have lost their high frequencies, and loud
 * through the FM-1's own speaker (a compressor and a soft limiter at the end).
 *
 * The keys join in: a white key plays the race's scale nearest to it, a black key the nearest note of the chord
 * playing now; a note that would clash with the chord moves to its neighbour. Nothing she plays sounds wrong. While
 * she plays, the tune steps back a little.
 *
 * Threads: gp_render() runs in the audio interrupt. Everything else posts commands, which the render drains at the
 * start of a block; the state marked (UI) below is written by the render and only read elsewhere. */
#pragma once
#include <stdint.h>

#define GP_SR 44100.0f
#define GP_NKEYS 27                       /* the FM-1's keys: F3 .. G5 */

/* the race's stages */
enum { ST_GRID, ST_LAP, ST_CALL, ST_FINISH, ST_COOL, GP_NSTATES };

/* settings: 0..10 unless said */
enum {
    S_TEMPO,                              /* 0 AUTO (the style's), else GP_TEMPO_BPM(v) */
    S_SOUND,                              /* her keys' sound: 0..GP_NSOUNDS-1 */
    S_TUNE,                               /* the tune's level against the band */
    S_ECHO,                               /* the echo */
    S_BOOST,                              /* loudness: 0 natural .. 10 as loud and even as it gets */
    S_OCTAVE,                             /* her keys: -1, 0, +1 */
    S_STYLE,                              /* the style asked for: 0..GP_NSTYLES-1 */
    S_MODE,                               /* GP_RACE, GP_ENDLESS */
    S_SHUFFLE,                            /* 0/1: each new tune a style at random */
    S_HOLD,                               /* 0/1: the same tune again, not the next */
    S_COUNT,                              /* 0/1: the countdown */
    S_FANFARE,                            /* 0/1: the fanfare and the cup at a race's end */
    S_COLORS,                             /* the screen's colours: 0 each style's own, else a preset (ui.c; last: saved by index) */
    GP_NSETTINGS
};
#define GP_NSOUNDS 4
extern const char *const GP_SOUND_NAME[GP_NSOUNDS];
#define GP_NSTYLES 7
extern const char *const GP_STYLE_NAME[GP_NSTYLES];
#define GP_NCOLORS 7
enum { GP_RACE, GP_ENDLESS };
#define GP_TEMPO_MAX 23
#define GP_TEMPO_BPM(v) (65 + 5 * (v))    /* 1..23: 70 .. 180 BPM */

void gp_init(void);
void gp_set(int s, int v);
void gp_play(int on);                     /* the race runs / pauses (tails ring on) */
void gp_race(uint32_t n);                 /* start race n, in the style playing */
void gp_race_style(uint32_t n, int style);   /* start race n in this style */
void gp_skip(void);                       /* on to the next lap (RACE) or phrase (ENDLESS) */
void gp_key(int k, int on);               /* key k (0 = F3) pressed or let go */
void gp_panic(void);

/* the render (audio ISR): n stereo frames, 24-bit in int32; gain Q12 (MASTER) */
void gp_render(int32_t *out_lr, uint32_t n, uint32_t gain_q12);

/* state for the screen and the lights (UI) */
extern volatile uint8_t gp_playing;
extern volatile uint8_t gp_state;         /* ST_* */
extern volatile uint8_t gp_lap;           /* 1..gp_laps (RACE) */
extern volatile uint8_t gp_laps;          /* the race's laps; 0 in ENDLESS */
extern volatile uint8_t gp_style;         /* the style playing */
extern volatile uint8_t gp_mode;          /* GP_RACE, GP_ENDLESS: the mode playing */
extern volatile uint8_t gp_count;         /* the countdown: 3, 2, 1, 0 = GO; 255 none */
extern volatile uint32_t gp_race_no;      /* the race playing */
extern volatile float gp_pos;             /* sixteenths since the race began, with the fraction */
extern volatile float gp_bpm;
extern volatile uint8_t gp_step;          /* 0..15 in the bar */
extern volatile float gp_kick, gp_snare;  /* 0..1: just hit, fading */
extern volatile float gp_lead_glow;       /* 0..1: the tune's note just began */
extern volatile int8_t gp_lead_note;      /* the tune's note (MIDI), -1 none */
extern volatile int8_t gp_lead_rel;       /* that note, -8 .. +8 around the tune's middle: the road's bend */
extern volatile float gp_key_glow[GP_NKEYS];   /* her keys, fading after a press */
extern volatile uint32_t gp_chord_keys;   /* the keys (bit k) that play the chord now: lit dim */
extern volatile uint8_t gp_chord_root;    /* the chord's root, pitch class */
extern volatile uint8_t gp_key_root;      /* the race's key, pitch class */
extern volatile uint32_t gp_steps;        /* sixteenths played since boot (tests) */
extern volatile uint8_t gp_scale;         /* the race's scale: GP_MAJOR, GP_MIXO, GP_MINOR, GP_PHRYG */
enum { GP_MAJOR, GP_MIXO, GP_MINOR, GP_PHRYG, GP_NSCALES };

/* the pure parts, for the tests */
int gp_map_key(int k, int octave, int root, int scale, const int *chord_pcs, int nchord);   /* key k -> MIDI note */
