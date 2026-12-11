/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal
 * Copyright (C) 2026 GRAN PRIX contributors
 * GRAN PRIX on fm1-base: the app's unity build (compiled into fm1-base's, after the platform) and the glue between
 * fm1-base's contract (app.h) and GRAN PRIX's parts: the settings, the screen (ui.c) and the instrument (dsp/gp.c,
 * its own -O2 unit). After AMB-1's app.c (Charles Vestal). */

#include "fastmath.h"

/* ---- the settings */
settings_t set;
static const int8_t SET_LO[GP_NSETTINGS] = {0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0};
static const int8_t SET_HI[GP_NSETTINGS] = {GP_TEMPO_MAX, GP_NSOUNDS - 1, 10, 10, 10, 1, GP_NSTYLES - 1, GP_ENDLESS, 1, 1, 1, 1, GP_NCOLORS - 1};
static const int8_t SET_DEF[GP_NSETTINGS] = {0, 0, 6, 4, 8, 0, 0, GP_RACE, 0, 0, 1, 1, 0};

void settings_defaults(void)
{
    int i;
    memset(&set, 0, sizeof set);
    set.magic = SET_MAGIC;
    for (i = 0; i < GP_NSETTINGS; i++)
        set.v[i] = SET_DEF[i];
}
void settings_load(void)
{
    int i;
    if (plat_store_load(OBJ_SET, &set, sizeof set) != (int)sizeof set ||
        (set.magic != SET_MAGIC && set.magic != SET_MAGIC_V1)) {
        settings_defaults();
        return;
    }
    if (set.magic == SET_MAGIC_V1) {              /* v0.1's: its sound, levels and octave kept; the rest new */
        int8_t old[6];
        memcpy(old, set.v, sizeof old);
        settings_defaults();
        for (i = 1; i < 6; i++)                   /* (not its SPEED: TEMPO is AUTO) */
            set.v[i] = old[i];
    }
    for (i = 0; i < GP_NSETTINGS; i++)
        if (set.v[i] < SET_LO[i] || set.v[i] > SET_HI[i])
            set.v[i] = SET_DEF[i];
}
int settings_save(void) { return plat_store_save(OBJ_SET, &set, sizeof set); }
void settings_apply(void)
{
    int i;
    for (i = 0; i < GP_NSETTINGS; i++)
        gp_set(i, set.v[i]);
}

#include "ui.c"

/* ---- the contract */
void app_init(void)
{
    gp_init();
    settings_load();
    settings_apply();
}
void app_render(int32_t *lr, uint32_t n, uint32_t gain_q12) { gp_render(lr, n, gain_q12); }
void app_panic(void)
{
    gp_play(0);
    gp_panic();
}
void app_ui_init(void) { ui_init(); }
void app_frame(void) { ui_frame(); }
void app_input_only(void) { ui_input_only(); }
void app_say(const char *a, const char *b) { ui_say(a, b); }

#ifdef PLAT_HOST
#include "host.c"
#endif
