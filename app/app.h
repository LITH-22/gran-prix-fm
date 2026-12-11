/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal
 * Copyright (C) 2026 GRAN PRIX contributors
 * GRAN PRIX for the M-VAVE FM-1. Built on AMB-1 by Charles Vestal and fm1-base.
 * The app's half of the contract with fm1-base (device/unity.c, host/plat_host.c), and its settings. */
#pragma once
#include <stdint.h>
#include "plat.h"
#include "gp.h"

#define APP_NAME "GRAN PRIX"
#define APP_SPLASH_RGB RGB(255, 120, 180)
#define APP_BLOCK 256u                   /* frames per audio block: 5.8 ms at 44.1 kHz */
#define APP_GAIN(m) (m)                  /* MASTER straight, not squared: loud sooner on the dial */
#ifdef APP_VERSION
#define GP_VERSION APP_VERSION
#else
#define GP_VERSION "DEV"
#endif

/* the store: the settings, and the panel calibration (the platform's) */
enum { OBJ_SET, OBJ_PANEL, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u}
#define SET_MAGIC 0x50524732u            /* "GRP2": v0.2's settings */
#define SET_MAGIC_V1 0x50524731u         /* "GRP1": v0.1's, taken over once */

typedef struct {
    uint32_t magic;
    int8_t v[GP_NSETTINGS];              /* gp.h S_* */
    uint8_t rsv[16 - GP_NSETTINGS];
} settings_t;
extern settings_t set;

void settings_defaults(void);
void settings_load(void);
int settings_save(void);                 /* 0 = saved */
void settings_apply(void);

void ui_init(void);
void ui_frame(void);
void ui_input_only(void);
void ui_say(const char *a, const char *b);

/* the contract: the platform calls these */
void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t gain_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);

/* the host simulator's checks (app/host.c) */
#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
