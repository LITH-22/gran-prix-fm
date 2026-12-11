/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal
 * Copyright (C) 2026 GRAN PRIX contributors
 * GRAN PRIX for the M-VAVE FM-1: the instrument. Built on AMB-1 by Charles Vestal (its command queue, its
 * threading and its contract with fm1-base); the music engine below is new.
 *
 * A generative "Sunday race": every race is a new, original tune in the spirit of 16-bit console racing music,
 * written by the engine from the race's number (the same number, the same tune):
 *
 *   GRID     a countdown: three low beeps and a high GO
 *   LAP 1    the band starts (drums, bass, chords), then the tune: phrase A, phrase B
 *   LAP 2    the same tune, with a sparkling arpeggio added
 *   LAP 3    the final lap: a rising call, then faster and a semitone higher, driving drums, the tune once more
 *   FINISH   a fanfare
 *   COOL     a slow, gentle tune while the "results" are shown; then the next race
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
#define GP_LAPS 3

/* the race's stages */
enum { ST_GRID, ST_LAP, ST_CALL, ST_FINISH, ST_COOL, GP_NSTATES };

/* settings: 0..10 unless said */
enum {
    S_SPEED,                              /* tempo: 0 slow .. 10 fast, 5 as written */
    S_SOUND,                              /* her keys' sound: 0..GP_NSOUNDS-1 */
    S_TUNE,                               /* the tune's level against the band */
    S_ECHO,                               /* the echo */
    S_BOOST,                              /* loudness: 0 natural .. 10 as loud and even as it gets */
    S_OCTAVE,                             /* her keys: -1, 0, +1 */
    GP_NSETTINGS
};
#define GP_NSOUNDS 4
extern const char *const GP_SOUND_NAME[GP_NSOUNDS];

void gp_init(void);
void gp_set(int s, int v);
void gp_play(int on);                     /* the race runs / pauses (tails ring on) */
void gp_race(uint32_t n);                 /* start race n from its grid */
void gp_key(int k, int on);               /* key k (0 = F3) pressed or let go */
void gp_panic(void);

/* the render (audio ISR): n stereo frames, 24-bit in int32; gain Q12 (MASTER) */
void gp_render(int32_t *out_lr, uint32_t n, uint32_t gain_q12);

/* state for the screen and the lights (UI) */
extern volatile uint8_t gp_playing;
extern volatile uint8_t gp_state;         /* ST_* */
extern volatile uint8_t gp_lap;           /* 1..GP_LAPS */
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
extern volatile uint8_t gp_mixo;          /* the race is in Mixolydian (tests, the screen) */

/* the pure parts, for the tests */
int gp_map_key(int k, int octave, int root, int mixo, const int *chord_pcs, int nchord);   /* key k -> MIDI note */
