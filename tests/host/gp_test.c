/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 GRAN PRIX contributors
 * GRAN PRIX's instrument on the host: the keys never clash with the chord, a race runs through every stage and
 * starts the next, the sound stays within bounds. Writes a race to a WAV for listening:
 *   gp_test [OUT.wav [RACE [SECONDS]]] */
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
    static const int MAJ[7] = {0, 2, 4, 5, 7, 9, 11}, MIX[7] = {0, 2, 4, 5, 7, 9, 10};
    int root, mixo, deg, k, oct, bad = 0, far = 0;
    for (mixo = 0; mixo < 2; mixo++)
        for (root = 0; root < 12; root++)
            for (deg = 0; deg < 7; deg++) {
                const int *sc = mixo ? MIX : MAJ;
                int cp[3], i;
                for (i = 0; i < 3; i++)
                    cp[i] = (root + sc[(deg + 2 * i) % 7]) % 12;
                for (oct = -1; oct <= 1; oct++)
                    for (k = 0; k < GP_NKEYS; k++) {
                        int n = gp_map_key(k, oct, root, mixo, cp, 3), pc = n % 12, inscale = 0, onchord = 0, rub = 0;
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

int main(int argc, char **argv)
{
    const char *path = argc > 1 ? argv[1] : 0;
    uint32_t race = argc > 2 ? (uint32_t)atoi(argv[2]) : 1u;
    float secs = argc > 3 ? (float)atof(argv[3]) : 0.0f;
    static int32_t buf[2 * 256];
    FILE *f = 0;
    uint32_t frames = 0, i, blocks;
    int seen[GP_NSTATES] = {0}, laps_seen = 0, next_race = 0, clipped = 0;
    double sum2 = 0, peak = 0;
    uint32_t start_no;

    test_keys();
    gp_init();
    gp_set(S_BOOST, 8);
    gp_race(race);
    gp_play(1);
    if (path) {
        f = fopen(path, "wb");
        wav_header(f, 0);
    }
    gp_render(buf, 256, 4096);
    start_no = gp_race_no;
    blocks = (uint32_t)((secs > 0.0f ? secs : 200.0f) * 44100.0f / 256.0f);
    for (i = 0; i < blocks; i++) {
        uint32_t j;
        if (i == 5000)                            /* she plays a little: a run up the white keys */
            gp_key(7, 1);
        if (i == 5040)
            gp_key(7, 0);
        if (i > 5100 && i < 5400 && i % 30 == 0)
            gp_key((int)((i / 30) % 27), 1);
        if (i > 5100 && i < 5400 && i % 30 == 15)
            gp_key((int)(((i - 15) / 30) % 27), 0);
        gp_render(buf, 256, 4096);
        seen[gp_state] = 1;
        if (gp_lap > laps_seen)
            laps_seen = gp_lap;
        if (gp_race_no != start_no)
            next_race = 1;
        for (j = 0; j < 512; j++) {
            double v = buf[j] / 8388608.0;
            sum2 += v * v;
            if (fabs(v) > peak)
                peak = fabs(v);
            if (fabs(v) >= 0.999)
                clipped++;
        }
        if (f) {
            int16_t s[512];
            for (j = 0; j < 512; j++)
                s[j] = (int16_t)(buf[j] >> 8);
            fwrite(s, 2, 512, f);
        }
        frames += 256;
        if (!secs && next_race && gp_state == ST_LAP)
            break;
    }
    if (f) {
        fseek(f, 0, SEEK_SET);
        wav_header(f, frames);
        fclose(f);
    }
    {
        double rms = sqrt(sum2 / (frames * 2.0));
        printf("race %u: %.1f s, key %d%s, %.0f bpm, peak %.2f, rms %.3f (%.1f dBFS), steps %u\n", race,
               frames / 44100.0, gp_key_root, gp_mixo ? " mixolydian" : "", (double)gp_bpm, peak, rms, 20 * log10(rms),
               gp_steps);
        if (!secs) {
            CHECK(seen[ST_GRID] && seen[ST_LAP] && seen[ST_CALL] && seen[ST_FINISH] && seen[ST_COOL],
                  "stages seen: grid %d lap %d call %d finish %d cool %d", seen[0], seen[1], seen[2], seen[3],
                  seen[4]);
            CHECK(laps_seen == GP_LAPS, "laps %d", laps_seen);
            CHECK(next_race, "the next race began");
            CHECK(frames / 44100.0 > 100 && frames / 44100.0 < 200, "a race lasts %.0f s", frames / 44100.0);
            CHECK(rms > 0.08, "loud enough: rms %.3f", rms);
            CHECK(peak < 0.98, "peak %.3f", peak);
            CHECK(clipped == 0, "clipped %d", clipped);
        }
    }
    printf(fails ? "FAILED\n" : "ok\n");
    return fails != 0;
}
