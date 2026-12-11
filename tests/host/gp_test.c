/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 GRAN PRIX contributors
 * GRAN PRIX's instrument on the host: the keys never clash with the chord in any scale; a race in every style runs
 * through its stages and starts the next; the options (no countdown, no fanfare, HOLD, SHUFFLE, a fixed tempo, SKIP)
 * do what they say; ENDLESS plays on into the next tune; the sound stays within bounds. Writes a race to a WAV:
 *   gp_test [OUT.wav [RACE [STYLE [SECONDS [ENDLESS]]]]] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "gp.h"

static int fails;
#define CHECK(c, ...)                                                                                                  \
    do {                                                                                                               \
        if (!(c)) {                                                                                                    \
            printf("FAIL %s:%d: ", __FILE__, __LINE__);                                                                \
            printf(__VA_ARGS__);                                                                                       \
            printf("\n");                                                                                              \
            fails++;                                                                                                   \
        }                                                                                                              \
    } while (0)

static void wav_header(FILE *f, uint32_t frames)
{
    uint32_t data = frames * 4u, v;
    uint16_t h;
    fwrite("RIFF", 1, 4, f);
    v = 36u + data;
    fwrite(&v, 4, 1, f);
    fwrite("WAVEfmt ", 1, 8, f);
    v = 16;
    fwrite(&v, 4, 1, f);
    h = 1;
    fwrite(&h, 2, 1, f);
    h = 2;
    fwrite(&h, 2, 1, f);
    v = 44100;
    fwrite(&v, 4, 1, f);
    v = 44100 * 4;
    fwrite(&v, 4, 1, f);
    h = 4;
    fwrite(&h, 2, 1, f);
    h = 16;
    fwrite(&h, 2, 1, f);
    fwrite("data", 1, 4, f);
    fwrite(&data, 4, 1, f);
}

static void test_keys(void)
{
    static const int SC[GP_NSCALES][7] = {{0, 2, 4, 5, 7, 9, 11}, {0, 2, 4, 5, 7, 9, 10}, {0, 2, 3, 5, 7, 8, 10},
                                         {0, 1, 4, 5, 7, 8, 10}};
    int root, scale, deg, k, oct, bad = 0, far = 0;
    for (scale = 0; scale < GP_NSCALES; scale++)
        for (root = 0; root < 12; root++)
            for (deg = 0; deg < 7; deg++) {
                const int *sc = SC[scale];
                int cp[3], i;
                for (i = 0; i < 3; i++)
                    cp[i] = (root + sc[(deg + 2 * i) % 7]) % 12;
                for (oct = -1; oct <= 1; oct++)
                    for (k = 0; k < GP_NKEYS; k++) {
                        int n = gp_map_key(k, oct, root, scale, cp, 3), pc = n % 12, inscale = 0, onchord = 0, rub = 0;
                        int want = 53 + k + 12 * oct;
                        for (i = 0; i < 7; i++)
                            inscale |= (root + sc[i]) % 12 == pc;
                        for (i = 0; i < 3; i++) {
                            onchord |= cp[i] == pc;
                            rub |= (cp[i] + 1) % 12 == pc;   /* a semitone above a chord tone */
                        }
                        if (!inscale && !onchord)
                            bad++;
                        if (rub && !onchord)
                            bad++;
                        if (abs(n - want) > 3)
                            far++;
                    }
            }
    CHECK(bad == 0, "keys: %d notes out of the scale or rubbing the chord", bad);
    CHECK(far == 0, "keys: %d notes more than 3 semitones from the key", far);
    /* in C major on the C chord, white keys play themselves (F3 is a white key: F, but F rubs E: E) */
    {
        int cp[3] = {0, 4, 7};
        CHECK(gp_map_key(2, 0, 0, 0, cp, 3) == 55, "G3 in C on C: %d", gp_map_key(2, 0, 0, 0, cp, 3));
        CHECK(gp_map_key(7, 0, 0, 0, cp, 3) == 60, "C4 in C on C: %d", gp_map_key(7, 0, 0, 0, cp, 3));
        CHECK(gp_map_key(0, 0, 0, 0, cp, 3) == 52, "F3 on C moves to E3: %d", gp_map_key(0, 0, 0, 0, cp, 3));
    }
}

/* a run: the settings, then race n in a style, until the next tune begins (or SECONDS) */
typedef struct {
    int seen[GP_NSTATES], laps_max, laps_said, next_race, next_style, clipped, lap1_states;
    uint32_t start_no, frames;
    double rms, peak;
    float bpm_lap;
} run_t;

static FILE *wav;
static void settle(void)
{
    static int32_t buf[2 * 256];
    gp_render(buf, 256, 4096);
}

static run_t run(uint32_t race, int style, const int *set, float secs, int her_keys)
{
    static int32_t buf[2 * 256];
    run_t r;
    uint32_t i, blocks;
    double sum2 = 0;
    int s;
    memset(&r, 0, sizeof r);
    gp_init();
    gp_set(S_BOOST, 8);
    for (s = 0; s < GP_NSETTINGS; s++)
        gp_set(s, set[s]);
    gp_race_style(race, style);
    gp_play(1);
    settle();
    r.start_no = gp_race_no;
    r.laps_said = gp_laps;
    blocks = (uint32_t)((secs > 0.0f ? secs : 400.0f) * 44100.0f / 256.0f);
    for (i = 0; i < blocks; i++) {
        uint32_t j;
        if (her_keys) {
            if (i == 5000)                        /* she plays a little: a run up the white keys */
                gp_key(7, 1);
            if (i == 5040)
                gp_key(7, 0);
            if (i > 5100 && i < 5400 && i % 30 == 0)
                gp_key((int)((i / 30) % 27), 1);
            if (i > 5100 && i < 5400 && i % 30 == 15)
                gp_key((int)(((i - 15) / 30) % 27), 0);
        }
        gp_render(buf, 256, 4096);
        if (gp_race_no != r.start_no || gp_style != (uint8_t)style) {
            r.next_race = 1;
            r.next_style = gp_style;
            if (!secs)
                break;
        }
        if (r.next_race)
            continue;
        r.seen[gp_state] = 1;
        if (gp_lap > r.laps_max)
            r.laps_max = gp_lap;
        if (gp_state == ST_LAP && gp_lap == 1)
            r.lap1_states++;
        if (gp_state == ST_LAP && gp_lap == 1 && r.bpm_lap == 0.0f)
            r.bpm_lap = gp_bpm;
        for (j = 0; j < 512; j++) {
            double v = buf[j] / 8388608.0;
            sum2 += v * v;
            if (fabs(v) > r.peak)
                r.peak = fabs(v);
            if (fabs(v) >= 0.999)
                r.clipped++;
        }
        if (wav) {
            int16_t o[512];
            for (j = 0; j < 512; j++)
                o[j] = (int16_t)(buf[j] >> 8);
            fwrite(o, 2, 512, wav);
        }
        r.frames += 256;
    }
    r.rms = sqrt(sum2 / (r.frames * 2.0 + 1.0));
    return r;
}

/* the defaults (app.c's), each run from them */
static const int DEF[GP_NSETTINGS] = {0, 0, 6, 4, 8, 0, 0, GP_RACE, 0, 0, 1, 1, 0};

static void sound_ok(const char *what, const run_t *r)
{
    CHECK(r->rms > 0.08, "%s: loud enough: rms %.3f", what, r->rms);
    CHECK(r->peak < 0.98, "%s: peak %.3f", what, r->peak);
    CHECK(r->clipped == 0, "%s: clipped %d", what, r->clipped);
}

static void test_races(void)
{
    int style;
    uint32_t race;
    for (style = 0; style < GP_NSTYLES; style++)
        for (race = 1; race <= 3; race++) {
            run_t r = run(race, style, DEF, 0.0f, race == 1);
            double t = r.frames / 44100.0;
            char what[32];
            snprintf(what, sizeof what, "%s race %u", GP_STYLE_NAME[style], race);
            printf("  %-18s %3.0f s, %d laps, rms %.3f, peak %.2f\n", what, t, r.laps_said, r.rms, r.peak);
            CHECK(r.seen[ST_GRID] && r.seen[ST_LAP] && r.seen[ST_CALL] && r.seen[ST_FINISH] && r.seen[ST_COOL],
                  "%s: stages seen: grid %d lap %d call %d finish %d cool %d", what, r.seen[0], r.seen[1], r.seen[2],
                  r.seen[3], r.seen[4]);
            CHECK(r.laps_said >= 2 && r.laps_said <= 4 && r.laps_max == r.laps_said, "%s: laps %d of %d", what,
                  r.laps_max, r.laps_said);
            CHECK(r.next_race && r.next_style == style, "%s: the next race began, in the same style", what);
            CHECK(t > 60 && t < 290, "%s: a race lasts %.0f s", what, t);
            sound_ok(what, &r);
        }
}

static void test_options(void)
{
    int set[GP_NSETTINGS];
    run_t r;
    /* no countdown, no fanfare: straight in, straight on */
    memcpy(set, DEF, sizeof set);
    set[S_COUNT] = 0;
    set[S_FANFARE] = 0;
    r = run(5, 0, set, 0.0f, 0);
    CHECK(!r.seen[ST_GRID] && !r.seen[ST_FINISH] && !r.seen[ST_COOL] && r.seen[ST_CALL] && r.next_race,
          "no countdown or fanfare: grid %d finish %d cool %d call %d next %d", r.seen[ST_GRID], r.seen[ST_FINISH],
          r.seen[ST_COOL], r.seen[ST_CALL], r.next_race);
    /* a fixed tempo: 120 BPM, whatever the style's */
    memcpy(set, DEF, sizeof set);
    set[S_TEMPO] = 11;
    r = run(2, 1, set, 30.0f, 0);
    CHECK(r.bpm_lap > 119.9f && r.bpm_lap < 120.1f, "fixed tempo: %.1f BPM", (double)r.bpm_lap);
    /* HOLD: the same race again; SHUFFLE: another style (fast, to get there sooner) */
    memcpy(set, DEF, sizeof set);
    set[S_TEMPO] = GP_TEMPO_MAX;
    set[S_HOLD] = 1;
    set[S_FANFARE] = 0;
    {
        static int32_t buf[2 * 256];
        uint32_t i, again = 0;
        r = run(7, 2, set, 1.0f, 0);
        for (i = 0; i < 40000u && !again; i++) {   /* watch the race end: race 7 starts over at the grid */
            int before = gp_state;
            gp_render(buf, 256, 4096);
            if (before != ST_GRID && gp_state == ST_GRID)
                again = 1;
        }
        CHECK(again && gp_race_no == 7 && gp_style == 2, "hold: race %u style %d again %u", gp_race_no, gp_style, again);
    }
    memcpy(set, DEF, sizeof set);
    set[S_TEMPO] = GP_TEMPO_MAX;
    set[S_SHUFFLE] = 1;
    set[S_FANFARE] = 0;
    r = run(7, 2, set, 0.0f, 0);
    CHECK(r.next_race && r.next_style != 2, "shuffle: next style %d", r.next_style);
    /* SKIP: from lap 1 to lap 2 (or the final call) at once */
    {
        static int32_t buf[2 * 256];
        int i, lap0;
        memcpy(set, DEF, sizeof set);
        set[S_COUNT] = 0;
        r = run(3, 0, set, 8.0f, 0);              /* in lap 1, past the intro */
        lap0 = gp_lap;
        gp_skip();
        for (i = 0; i < 60; i++)
            gp_render(buf, 256, 4096);
        CHECK(lap0 == 1 && (gp_lap == 2 || gp_state == ST_CALL), "skip: lap %d -> %d (state %d)", lap0, gp_lap,
              gp_state);
    }
}

static void test_endless(void)
{
    int set[GP_NSETTINGS];
    run_t r;
    memcpy(set, DEF, sizeof set);
    set[S_MODE] = GP_ENDLESS;
    set[S_TEMPO] = GP_TEMPO_MAX;                  /* fast, to reach the turn sooner */
    r = run(11, 1, set, 0.0f, 0);
    printf("  ENDLESS            %3.0f s at 180 BPM, then tune %u\n", r.frames / 44100.0, gp_race_no);
    CHECK(gp_mode == GP_ENDLESS && r.laps_said == 0, "endless: mode %d laps %d", gp_mode, r.laps_said);
    CHECK(!r.seen[ST_FINISH] && !r.seen[ST_COOL], "endless: no finish (%d) or cup (%d)", r.seen[ST_FINISH],
          r.seen[ST_COOL]);
    CHECK(r.next_race && gp_race_no == 12 && gp_state != ST_GRID, "endless: on into tune 12 (%u), no countdown (%d)",
          gp_race_no, gp_state);
    CHECK(r.frames / 44100.0 > 90, "endless: a tune lasts %.0f s at 180 BPM", r.frames / 44100.0);
    sound_ok("endless", &r);
}

int main(int argc, char **argv)
{
    const char *path = argc > 1 ? argv[1] : 0;
    uint32_t race = argc > 2 ? (uint32_t)atoi(argv[2]) : 1u;
    int style = argc > 3 ? atoi(argv[3]) : 0;
    float secs = argc > 4 ? (float)atof(argv[4]) : 0.0f;
    int endless = argc > 5 ? atoi(argv[5]) : 0;

    test_keys();
    if (path && argc > 2) {                       /* just one, to listen to */
        int set[GP_NSETTINGS];
        run_t r;
        memcpy(set, DEF, sizeof set);
        set[S_MODE] = endless ? GP_ENDLESS : GP_RACE;
        wav = fopen(path, "wb");
        wav_header(wav, 0);
        r = run(race, style, set, secs, 1);
        fseek(wav, 0, SEEK_SET);
        wav_header(wav, r.frames);
        fclose(wav);
        printf("race %u (%s): %.1f s, %d laps, key %d, %.0f bpm, rms %.3f, peak %.2f\n", race, GP_STYLE_NAME[style],
               r.frames / 44100.0, r.laps_said, gp_key_root, (double)r.bpm_lap, r.rms, r.peak);
    } else {
        if (path) {
            wav = fopen(path, "wb");
            wav_header(wav, 0);
        }
        test_races();
        if (wav) {
            fseek(wav, 0, SEEK_SET);
            wav_header(wav, (uint32_t)((ftell(wav) - 44) / 4));
            fclose(wav);
            wav = 0;
        }
        test_options();
        test_endless();
    }
    printf(fails ? "FAILED\n" : "ok\n");
    return fails != 0;
}
