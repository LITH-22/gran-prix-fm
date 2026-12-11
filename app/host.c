/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal
 * Copyright (C) 2026 GRAN PRIX contributors
 * GRAN PRIX in fm1-base's host simulator: its checks for "expect" (fm1-base's own: store_writes midi_out
 * peak_db_max peak_db_min ...). GRAN PRIX's: playing state lap count race steps sound octave speed keyglowN. */

int app_expect(const char *what, int *got)
{
    int g;
    if (!strcmp(what, "playing"))
        g = gp_playing;
    else if (!strcmp(what, "state"))
        g = gp_state;
    else if (!strcmp(what, "lap"))
        g = gp_lap;
    else if (!strcmp(what, "count"))
        g = gp_count;
    else if (!strcmp(what, "race"))
        g = (int)gp_race_no;
    else if (!strcmp(what, "steps"))
        g = (int)gp_steps;
    else if (!strcmp(what, "sound"))
        g = set.v[S_SOUND];
    else if (!strcmp(what, "octave"))
        g = set.v[S_OCTAVE];
    else if (!strcmp(what, "speed"))
        g = set.v[S_SPEED];
    else if (!strncmp(what, "keyglow", 7))
        g = (int)(gp_key_glow[atoi(what + 7) % GP_NKEYS] * 100.0f);
    else
        return 0;
    *got = g;
    return 1;
}
