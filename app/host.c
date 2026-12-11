/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal
 * Copyright (C) 2026 GRAN PRIX contributors
 * GRAN PRIX in fm1-base's host simulator: its checks for "expect" (fm1-base's own: store_writes midi_out
 * peak_db_max peak_db_min ...). GRAN PRIX's: playing state lap laps count race steps sound octave tempo bpm style
 * (playing) setstyle (asked for) mode (playing) setmode menu menuitem hold shuffle countdown fanfare colors keyglowN. */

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
    else if (!strcmp(what, "tempo"))
        g = set.v[S_TEMPO];
    else if (!strcmp(what, "bpm"))
        g = (int)(gp_bpm + 0.5f);
    else if (!strcmp(what, "laps"))
        g = gp_laps;
    else if (!strcmp(what, "style"))
        g = gp_style;
    else if (!strcmp(what, "setstyle"))
        g = set.v[S_STYLE];
    else if (!strcmp(what, "mode"))
        g = gp_mode;
    else if (!strcmp(what, "setmode"))
        g = set.v[S_MODE];
    else if (!strcmp(what, "menu"))
        g = ui.menu;
    else if (!strcmp(what, "menuitem"))
        g = ui.menu_item;
    else if (!strcmp(what, "hold"))
        g = set.v[S_HOLD];
    else if (!strcmp(what, "shuffle"))
        g = set.v[S_SHUFFLE];
    else if (!strcmp(what, "countdown"))
        g = set.v[S_COUNT];
    else if (!strcmp(what, "fanfare"))
        g = set.v[S_FANFARE];
    else if (!strcmp(what, "colors"))
        g = set.v[S_COLORS];
    else if (!strncmp(what, "keyglow", 7))
        g = (int)(gp_key_glow[atoi(what + 7) % GP_NKEYS] * 100.0f);
    else
        return 0;
    *got = g;
    return 1;
}
