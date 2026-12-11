/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 GRAN PRIX contributors
 * GRAN PRIX's screen, lights and controls. Part of the unity build (app.c), after the platform: gfx.c (the canvas,
 * the fonts) and announce.c (the screen reader) are in scope.
 *
 * The screen is a rainbow-striped road through a starry night, drawn whole about 25 times a second in two bands of 120
 * rows. Everything on it is the music made visible, for a player who may hear little of it:
 *   - the road scrolls at the tempo and flashes with the kick drum; its curbs pulse with the snare
 *   - it bends with the tune: up the scale, to the right; down, to the left
 *   - each note of the tune is a light that comes down the road, coloured by its pitch
 *   - her keys burst into sparkles around the kart, in the colour of the note she played
 *   - big pixel letters for the countdown, the laps, FINAL LAP, FINISH and the cup
 * Each style has its own sky: CLASSIC the starry night and its ringed planet, NIGHT CITY a striped sunset behind the
 * city, BEACH a blue day over the sea, MOUNTAIN snow-capped peaks at dusk, SNOW a winter day with snow falling, SPACE
 * a planet rising, DESERT dunes under a big sun.
 * The keys' lights show the music too: the chord playing now lit dim, the tune's note and her keys lit bright.
 *
 * The controls: PRESETS the style, SELECT the tune; SAVE skips to the next lap (held: saves the settings); HOME the
 * card of the controls (held: the OPTIONS menu, where SELECT moves and PRESETS changes). */

/* ----------------------------------------------------------- pixel font --- */
/* a 5 x 7 font for the big letters, drawn as blocks: the look of a 16-bit console's screen */
static const uint8_t PF_DIG[10][7] = {
    {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}, {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E},
    {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}, {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E},
    {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}, {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E},
    {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}, {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08},
    {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}, {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}};
static const uint8_t PF_ABC[26][7] = {
    {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}, {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E},
    {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}, {0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C},
    {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}, {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10},
    {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}, {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11},
    {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}, {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C},
    {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}, {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F},
    {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}, {0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11},
    {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10},
    {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}, {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11},
    {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}, {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04},
    {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04},
    {0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A}, {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11},
    {0x11, 0x11, 0x11, 0x0A, 0x04, 0x04, 0x04}, {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F}};
static const uint8_t PF_BANG[7] = {0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04};
static const uint8_t PF_SLASH[7] = {0x01, 0x01, 0x02, 0x04, 0x08, 0x10, 0x10};

static const uint8_t *pf_glyph(char c)
{
    if (c >= '0' && c <= '9')
        return PF_DIG[c - '0'];
    if (c >= 'A' && c <= 'Z')
        return PF_ABC[c - 'A'];
    if (c == '!')
        return PF_BANG;
    if (c == '/')
        return PF_SLASH;
    return 0;
}
static int32_t pf_w(const char *s, int32_t sc)
{
    int32_t n = 0;
    while (s[n])
        n++;
    return n ? n * 6 * sc - sc : 0;
}
static void pf_draw1(int32_t x, int32_t y, const char *s, int32_t sc, uint16_t c)
{
    for (; *s; s++, x += 6 * sc) {
        const uint8_t *g = pf_glyph(*s);
        int32_t r, b;
        if (!g)
            continue;
        for (r = 0; r < 7; r++)
            for (b = 0; b < 5; b++)
                if (g[r] >> (4 - b) & 1u)
                    cv_rect(x + b * sc, y + r * sc, sc, sc, c);
    }
}
/* big letters with a dark outline: readable over anything */
static void pf_text(int32_t x, int32_t y, const char *s, int32_t sc, uint16_t c)
{
    int32_t o = sc > 2 ? 2 : 1;
    pf_draw1(x - o, y, s, sc, C_BLACK);
    pf_draw1(x + o, y, s, sc, C_BLACK);
    pf_draw1(x, y - o, s, sc, C_BLACK);
    pf_draw1(x, y + o + 1, s, sc, C_BLACK);
    pf_draw1(x, y, s, sc, c);
}
static void pf_center(int32_t y, const char *s, int32_t sc, uint16_t c) { pf_text((240 - pf_w(s, sc)) / 2, y, s, sc, c); }

/* -------------------------------------------------------------- colours --- */
static uint16_t blend(uint16_t a, uint16_t b, uint32_t t)   /* a toward b, t 0..256 */
{
    uint32_t ar = a >> 11, ag = (a >> 5) & 63u, ab = a & 31u, br = b >> 11, bg = (b >> 5) & 63u, bb = b & 31u;
    ar = (ar * (256u - t) + br * t) >> 8;
    ag = (ag * (256u - t) + bg * t) >> 8;
    ab = (ab * (256u - t) + bb * t) >> 8;
    return (uint16_t)(ar << 11 | ag << 5 | ab);
}
/* the road's six lanes */
static const uint16_t LANE[6] = {RGB(240, 64, 88), RGB(255, 150, 48), RGB(255, 226, 64), RGB(84, 222, 110),
                                 RGB(70, 150, 255), RGB(178, 104, 246)};
/* the twelve pitch classes as twelve colours round the wheel, C red */
static const uint16_t PITCH[12] = {RGB(255, 70, 70), RGB(255, 120, 50), RGB(255, 170, 40), RGB(255, 225, 60),
                                   RGB(190, 240, 60), RGB(90, 230, 90), RGB(60, 225, 180), RGB(60, 200, 255),
                                   RGB(80, 140, 255), RGB(140, 110, 255), RGB(200, 100, 255), RGB(255, 90, 200)};
/* each style's sky: its top, its low edge (and the road's haze), the ground beside the road */
static const uint16_t PAL[GP_NSTYLES][3] = {
    {RGB(6, 6, 30), RGB(70, 30, 110), RGB(10, 8, 34)},        /* CLASSIC: a starry night */
    {RGB(18, 4, 40), RGB(210, 70, 140), RGB(14, 6, 32)},      /* NIGHT CITY: a pink sunset */
    {RGB(70, 150, 235), RGB(255, 205, 150), RGB(40, 120, 190)},   /* BEACH: a blue day, the sea */
    {RGB(28, 18, 64), RGB(240, 120, 70), RGB(34, 26, 44)},    /* MOUNTAIN: dusk, rock */
    {RGB(110, 150, 205), RGB(225, 235, 248), RGB(196, 212, 236)},   /* SNOW: a winter day, snowfields */
    {RGB(2, 2, 12), RGB(40, 14, 80), RGB(6, 4, 22)},          /* SPACE: deep space */
    {RGB(235, 130, 60), RGB(255, 215, 140), RGB(214, 158, 92)},   /* DESERT: a hot sky, sand */
};
#define STY (gp_style % GP_NSTYLES)
#define SKY_TOP (PAL[STY][0])
#define SKY_LOW (PAL[STY][1])
#define SPACE (PAL[STY][2])
#define GOLD RGB(255, 205, 60)
#define BOX RGB(20, 16, 50)

/* ---------------------------------------------------------------- state --- */
#define HZ 92                                     /* the horizon's row */
#define ROAD_ROWS (240 - HZ)
#define NORB 14
#define NPART 64
typedef struct {
    float u;                                      /* across the road, -1 .. 1 */
    uint32_t t0;                                  /* when it appeared */
    uint16_t c;
} orb_t;
typedef struct {
    float x, y, vx, vy, life;
    uint16_t c;
} part_t;

static struct {
    uint32_t keys, btn, drawn_at, last_ms;
    char msg[2][28];
    uint32_t msg_until, help_until;
    uint32_t call_at, finish_at;                  /* when FINAL LAP and FINISH began */
    uint8_t last_state, last_lap;
    uint32_t last_race;
    float curve;                                  /* the road's bend, smoothed */
    float last_glow;
    orb_t orb[NORB];
    uint8_t norb_next;
    part_t part[NPART];
    uint8_t part_next;
    uint8_t dirty;                                /* settings changed, not yet saved */
    uint32_t changed_at;
    uint16_t star_x[56];
    uint8_t star_y[56];
    uint32_t race;                                /* the race asked for (SELECT) */
    uint32_t press_at[NB], held;                  /* when each button went down; held long (acted on) */
    uint8_t menu, menu_item;                      /* the OPTIONS menu: open, its line */
    uint32_t menu_until;                          /* it closes by itself after a while untouched */
} ui;

static int32_t band0;                             /* the band's first screen row */

static void text_cat(char *d, const char *s)
{
    while (*d)
        d++;
    while (*s)
        *d++ = *s++;
    *d = 0;
}
static void int_text(int32_t v, char *b)
{
    char t[12];
    int n = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    do
        t[n++] = (char)('0' + u % 10u);
    while ((u /= 10u) && n < 11);
    if (v < 0)
        *b++ = '-';
    while (n)
        *b++ = t[--n];
    *b = 0;
}

void ui_say(const char *a, const char *b)
{
    uint32_t i;
    char t[64];
    for (i = 0; i < 27u && a && a[i]; i++)
        ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 27u && b && b[i]; i++)
        ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1600u;
    if (ann_on()) {
        t[0] = 0;
        text_cat(t, ui.msg[0]);
        if (ui.msg[1][0]) {
            text_cat(t, " ");
            text_cat(t, ui.msg[1]);
        }
        ann_say(t, 0, ANN_NOW);
    }
}

/* ------------------------------------------------------------- drawing --- */
static void disc(int32_t cx, int32_t cy, int32_t r, uint16_t c)
{
    int32_t dy;
    for (dy = -r; dy <= r; dy++) {
        int32_t w = (int32_t)fm_sqrtf((float)(r * r - dy * dy) + 0.5f);
        cv_rect(cx - w, cy + dy, 2 * w + 1, 1, c);
    }
}

static void sky_rows(int32_t y0, int32_t y1, uint32_t now)
{
    int32_t y, i;
    for (y = y0; y < y1 && y < HZ; y++) {
        uint16_t c = blend(SKY_TOP, SKY_LOW, (uint32_t)(y * 256 / HZ));
        cv_rect(0, y, 240, 1, c);
    }
    if (STY == 2) {                               /* BEACH: the sun, high; no stars by day */
        disc(64, 46, 20, RGB(255, 236, 150));
        disc(64, 46, 15, RGB(255, 250, 210));
        return;
    }
    if (STY == 4) {                               /* SNOW: flakes drifting down, each at its own pace */
        for (i = 0; i < 56; i++) {
            uint32_t t = now / (24u + (uint32_t)(i % 3) * 14u);
            int32_t sy = (int32_t)((ui.star_y[i] + t) % (uint32_t)HZ);
            int32_t dx = (int32_t)(fm_sinf((float)(t + (uint32_t)i * 9u) * 0.05f) * 6.0f);   /* a sway */
            int32_t sx = ((int32_t)ui.star_x[i] + dx + 240) % 240;
            cv_rect(sx, sy, 2 + (i % 5 == 0), 2 + (i % 5 == 0), C_WHITE);
        }
        return;
    }
    if (STY == 6) {                               /* DESERT: a big sun low over the dunes */
        int32_t x;
        disc(168, HZ - 20, 26, RGB(255, 196, 110));
        disc(168, HZ - 20, 20, RGB(255, 238, 180));
        for (x = 0; x < 240; x++) {
            int32_t h = 12 + (int32_t)(fm_sinf((float)x * 0.045f) * 7.0f + fm_sinf((float)x * 0.11f + 1.0f) * 3.0f);
            cv_rect(x, HZ - h, 1, h, RGB(200, 122, 62));
        }
        return;
    }
    for (i = 0; i < 56; i++) {                    /* the stars, twinkling */
        int32_t sy = ui.star_y[i], sx = ui.star_x[i];
        uint32_t tw = (now / 90u + (uint32_t)i * 37u) % 23u;
        uint16_t c = tw < 3u ? C_WHITE : tw < 12u ? RGB(170, 170, 210) : RGB(90, 90, 140);
        if (sy >= HZ && sy < 240)
            c = blend(c, SPACE, 120);
        if ((STY == 1 || STY == 3) && sy > HZ - 40 && sy < HZ)   /* (none in the sunset's glow) */
            continue;
        cv_rect(sx, sy, 1 + (i % 7 == 0), 1 + (i % 7 == 0), c);
    }
    if (STY == 1) {                               /* NIGHT CITY: a striped sun setting behind the city */
        int32_t dy, x;
        for (dy = -34; dy < 0; dy++) {
            int32_t w = (int32_t)fm_sqrtf((float)(34 * 34 - dy * dy) + 0.5f);
            if (dy > -14 && ((-dy) % 5) < (dy > -7 ? 3 : 2))
                continue;                         /* the stripes, wider low down */
            cv_rect(120 - w, HZ + dy, 2 * w + 1, 1, blend(RGB(255, 220, 90), RGB(255, 70, 150), (uint32_t)((dy + 34) * 7)));
        }
        for (x = 0, i = 0; x < 240; i++) {        /* the skyline, always the same */
            int32_t w = 10 + (int32_t)((i * 7u + 3u) % 4u) * 4, h = 8 + (int32_t)((i * 37u + 11u) % 7u) * 5, wy;
            if (x + w > 76 && x < 164)
                h = 4 + h / 4;                    /* low in the middle: the sun shows over it */
            cv_rect(x, HZ - h, w - 1, h, RGB(36, 14, 62));
            for (wy = HZ - h + 3; wy < HZ - 3; wy += 5)   /* lit windows */
                if (((uint32_t)(wy * 13 + x * 7) % 5u) == 0u)
                    cv_rect(x + 2 + (int32_t)((uint32_t)wy % 3u) * 2, wy, 2, 2, RGB(255, 210, 110));
            x += w;
        }
        return;
    }
    if (STY == 3) {                               /* MOUNTAIN: jagged peaks, their tops in snow */
        static const int16_t PK[5][2] = {{18, 40}, {66, 58}, {120, 34}, {168, 52}, {222, 42}};   /* x, height */
        int32_t x, k;
        for (x = 0; x < 240; x++) {
            int32_t h = 0;
            for (k = 0; k < 5; k++) {
                int32_t d = x - PK[k][0], e = PK[k][1] - (d < 0 ? -d : d) * 6 / 5;
                if (e > h)
                    h = e;
            }
            if (h <= 0)
                continue;
            cv_rect(x, HZ - h, 1, h, RGB(52, 36, 82));
            if (h > 30)
                cv_rect(x, HZ - h, 1, (h - 30) / 2 + 2, RGB(235, 230, 250));
        }
        return;
    }
    if (STY == 5) {                               /* SPACE: a nebula, and a blue planet rising */
        disc(60, 30, 22, RGB(70, 24, 110));
        disc(74, 38, 14, RGB(30, 90, 120));
        disc(160, HZ + 34, 62, RGB(40, 90, 200));
        disc(146, HZ + 26, 44, RGB(70, 140, 235));
        disc(150, HZ - 6, 7, RGB(80, 190, 120));
        return;
    }
    /* a planet low on the left, ringed */
    disc(44, 50, 15, RGB(120, 70, 170));
    disc(40, 46, 9, RGB(150, 100, 200));
    cv_rect(22, 51, 45, 2, RGB(200, 160, 240));
}

/* the road from the horizon down: a row at a time, each a slice of six lanes at its depth */
static void road_rows(int32_t y0, int32_t y1, float scroll, float kick, float snare)
{
    int32_t y;
    uint16_t lane_c[8][6][2], curb[2];
    uint32_t f, l, kb = (uint32_t)(kick * 110.0f);
    for (f = 0; f < 8u; f++)                      /* the colours by distance (8 steps of haze), bright and dark */
        for (l = 0; l < 6u; l++) {
            uint16_t b = blend(LANE[l], C_WHITE, kb), d = blend(LANE[l], RGB(30, 10, 60), 110);
            lane_c[f][l][0] = swap16(blend(b, SKY_LOW, f * 26u));
            lane_c[f][l][1] = swap16(blend(d, SKY_LOW, f * 26u));
        }
    curb[0] = swap16(blend(RGB(255, 255, 255), RGB(255, 80, 120), (uint32_t)(snare * 200.0f)));
    curb[1] = swap16(RGB(255, 60, 90));
    for (y = y0 < HZ + 1 ? HZ + 1 : y0; y < y1; y++) {
        int32_t dy = y - HZ, x, xl, xr, hw, cx, cw, lw;
        float near = (float)dy / (float)ROAD_ROWS, z = 2600.0f / (float)dy, bend = (1.0f - near) * (1.0f - near);
        uint32_t stripe = (uint32_t)(z * 0.045f + scroll) & 1u, fog = (uint32_t)((1.0f - near) * 7.99f);
        uint16_t *row = &cv_px[(uint32_t)(y - band0) * 240u], sp = swap16(SPACE);
        hw = (int32_t)((float)dy * 0.80f) + 3;
        cx = 120 + (int32_t)(ui.curve * 90.0f * bend);
        cw = hw / 14 + 1;                         /* the curbs */
        xl = cx - hw;
        xr = cx + hw;
        for (x = 0; x < 240; x++)
            row[x] = sp;
        lw = (2 * hw) / 6;
        for (l = 0; l < 6u; l++) {
            int32_t a = xl + (int32_t)l * lw, b = l == 5u ? xr : a + lw;
            uint16_t c = lane_c[fog][l][stripe];
            if (a < 0)
                a = 0;
            if (b > 240)
                b = 240;
            for (x = a; x < b; x++)
                row[x] = c;
        }
        for (x = xl - cw; x < xl; x++)            /* curbs: red and white, pulsing with the snare */
            if (x >= 0 && x < 240)
                row[x] = curb[stripe];
        for (x = xr; x < xr + cw; x++)
            if (x >= 0 && x < 240)
                row[x] = curb[stripe];
    }
}

/* a light on the road: u across it, d 0 (the horizon) .. 1 (the kart) */
static void orb_at(float u, float d, uint16_t c)
{
    int32_t dy = (int32_t)(4.0f + d * d * 112.0f), y = HZ + dy, hw = (int32_t)((float)dy * 0.80f) + 3;
    float near = (float)dy / (float)ROAD_ROWS, bend = (1.0f - near) * (1.0f - near);
    int32_t cx = 120 + (int32_t)(ui.curve * 90.0f * bend) + (int32_t)(u * (float)hw), r = 2 + dy / 9;
    disc(cx, y - r, r + 2, blend(c, C_BLACK, 140));
    disc(cx, y - r, r, c);
    disc(cx - r / 3, y - r - r / 3, r / 3, blend(c, C_WHITE, 180));
}

/* the kart, from behind: GRAN PRIX's own, a little heart on its back */
static void kart(int32_t x, int32_t y, float bump)
{
    int32_t b = (int32_t)(bump * 3.0f);
    uint16_t body = RGB(186, 132, 236), dark = RGB(110, 70, 160), tyre = RGB(28, 24, 36);
    y -= b;
    cv_rect(x - 34, y + 4, 14, 20, tyre);         /* wheels */
    cv_rect(x + 20, y + 4, 14, 20, tyre);
    cv_rect(x - 32, y + 6, 10, 2, RGB(70, 70, 80));
    cv_rect(x + 22, y + 6, 10, 2, RGB(70, 70, 80));
    cv_rect(x - 24, y - 2, 48, 22, body);         /* body */
    cv_rect(x - 20, y - 6, 40, 6, body);
    cv_rect(x - 24, y + 16, 48, 4, dark);
    cv_rect(x - 18, y + 20, 8, 4, RGB(80, 80, 90));   /* exhausts */
    cv_rect(x + 10, y + 20, 8, 4, RGB(80, 80, 90));
    disc(x, y - 14, 11, RGB(250, 250, 255));      /* the helmet */
    cv_rect(x - 11, y - 16, 22, 3, RGB(255, 120, 180));
    disc(x - 4, y + 6, 4, RGB(255, 70, 110));     /* the heart */
    disc(x + 4, y + 6, 4, RGB(255, 70, 110));
    {
        int32_t r;
        for (r = 0; r < 7; r++)
            cv_rect(x - 7 + r, y + 8 + r, 15 - 2 * r, 1, RGB(255, 70, 110));
    }
}

static void trophy(int32_t x, int32_t y)
{
    disc(x, y, 20, GOLD);
    cv_rect(x - 20, y - 20, 41, 20, GOLD);
    disc(x - 22, y - 8, 7, GOLD);
    disc(x - 22, y - 8, 3, RGB(20, 16, 50));
    disc(x + 22, y - 8, 7, GOLD);
    disc(x + 22, y - 8, 3, RGB(20, 16, 50));
    cv_rect(x - 4, y + 18, 9, 12, GOLD);
    cv_rect(x - 16, y + 30, 33, 7, RGB(200, 150, 40));
    cv_rect(x - 12, y - 14, 5, 20, RGB(255, 240, 170));
}

static void message_box(void)
{
    int32_t w0 = text_w(&FONT_B, ui.msg[0]), w1 = text_w(&FONT_B, ui.msg[1]), w = w0 + w1 + (w1 ? 10 : 0) + 24;
    int32_t x = (240 - w) / 2, y = 150;
    cv_rect(x, y, w, 26, BOX);
    cv_rect(x, y, w, 2, RGB(255, 120, 180));
    cv_text(x + 12, y + 5, &FONT_B, ui.msg[0], C_WHITE);
    if (w1)
        cv_text(x + 22 + w0, y + 5, &FONT_B, ui.msg[1], GOLD);
}

static void help_box(void)
{
    static const char *const L[][2] = {{"KEYS", "play along"},   {"PLAY", "pause / go"},
                                       {"PRESET", "style"},      {"SELECT", "next tune"},
                                       {"ALGO", "her sound"},    {"OCT - / +", "octave"},
                                       {"K1", "tempo"},          {"K2", "tune volume"},
                                       {"K3", "echo"},           {"K4", "loudness"},
                                       {"SAVE", "skip / hold: save"}, {"HOME", "hold: options"}};
    int32_t i;
    cv_rect(16, 30, 208, 186, BOX);
    cv_rect(16, 30, 208, 2, RGB(255, 120, 180));
    for (i = 0; i < 12; i++) {
        cv_text(28, 37 + i * 15, &FONT_XS, L[i][0], GOLD);
        cv_text(104, 37 + i * 15, &FONT_XS, L[i][1], C_WHITE);
    }
}

/* ------------------------------------------------------------- settings --- */
static const char *const SET_NAME[GP_NSETTINGS] = {"TEMPO", "SOUND", "TUNE", "ECHO", "LOUDNESS", "OCTAVE",
                                                   "STYLE", "MODE", "SHUFFLE", "HOLD TUNE", "COUNTDOWN", "FANFARE"};
static void value_text(int s, int v, char *t)
{
    t[0] = 0;
    switch (s) {
    case S_TEMPO:
        if (v <= 0) {
            text_cat(t, "AUTO");
        } else {
            int_text(GP_TEMPO_BPM(v), t);
            text_cat(t, " BPM");
        }
        break;
    case S_SOUND:
        text_cat(t, GP_SOUND_NAME[(unsigned)v % GP_NSOUNDS]);
        break;
    case S_OCTAVE:
        text_cat(t, v < 0 ? "LOW" : v > 0 ? "HIGH" : "MIDDLE");
        break;
    case S_STYLE:
        text_cat(t, GP_STYLE_NAME[(unsigned)v % GP_NSTYLES]);
        break;
    case S_MODE:
        text_cat(t, v == GP_ENDLESS ? "ENDLESS" : "RACE");
        break;
    case S_SHUFFLE:
    case S_HOLD:
    case S_COUNT:
    case S_FANFARE:
        text_cat(t, v ? "ON" : "OFF");
        break;
    default:
        int_text(v, t);
    }
}

/* the OPTIONS menu: its lines, in order */
static const uint8_t MENU[] = {S_MODE, S_STYLE, S_SHUFFLE, S_HOLD, S_COUNT, S_FANFARE, S_TEMPO};
#define NMENU (int)sizeof MENU

static void menu_box(void)
{
    int32_t i;
    char v[16];
    cv_rect(16, 30, 208, 186, BOX);
    cv_rect(16, 30, 208, 2, GOLD);
    cv_text(28, 38, &FONT_B, "OPTIONS", GOLD);
    for (i = 0; i < NMENU; i++) {
        int32_t y = 64 + i * 18, s = MENU[i], on = i == ui.menu_item;
        if (on)
            cv_rect(20, y - 3, 200, 17, RGB(70, 40, 120));
        cv_text(28, y, &FONT_XS, SET_NAME[s], on ? GOLD : RGB(200, 190, 255));
        value_text(s, set.v[s], v);
        cv_text(212 - text_w(&FONT_XS, v), y, &FONT_XS, v, C_WHITE);
    }
    cv_text(28, 194, &FONT_XS, "SELECT move   PRESET change", RGB(150, 140, 200));
}

static void overlay(uint32_t now)
{
    char t[24], n[12];
    int state = gp_state, cnt = gp_count;
    /* the head: the lap, and the race (or ENDLESS's tune) in its style */
    if (gp_laps && (state == ST_LAP || state == ST_CALL || state == ST_FINISH)) {
        t[0] = 0;
        text_cat(t, "LAP ");
        int_text(gp_lap, n);
        text_cat(t, n);
        text_cat(t, "/");
        int_text(gp_laps, n);
        text_cat(t, n);
        pf_text(8, 8, t, 3, gp_lap == gp_laps ? GOLD : C_WHITE);
    }
    if (!ui.menu && now >= ui.help_until) {       /* (under the cards, none) */
        const char *sn = GP_STYLE_NAME[STY];
        int32_t w;
        t[0] = 0;
        text_cat(t, gp_mode == GP_ENDLESS ? "TUNE " : "RACE ");
        int_text((int32_t)gp_race_no, n);
        text_cat(t, n);
        w = text_w(&FONT_B, t);
        if (text_w(&FONT_XS, sn) > w)
            w = text_w(&FONT_XS, sn);
        cv_rect(226 - w, 6, w + 10, 38, BOX);     /* (readable over any sky) */
        cv_text(232 - text_w(&FONT_B, t), 9, &FONT_B, t, RGB(200, 190, 255));
        cv_text(232 - text_w(&FONT_XS, sn), 28, &FONT_XS, sn, GOLD);
    }
    /* the big words */
    if (!gp_playing) {
        pf_center(52, "PAUSED", 5, C_WHITE);
        cv_text((240 - text_w(&FONT_B, "press PLAY to race")) / 2, 94, &FONT_B, "press PLAY to race", GOLD);
    } else if (state == ST_GRID || (state == ST_LAP && cnt == 0)) {
        static const uint16_t CC[4] = {RGB(90, 230, 110), RGB(255, 210, 60), RGB(255, 150, 50), RGB(255, 80, 90)};
        if (cnt <= 3) {
            const char *s = cnt == 0 ? "GO!" : cnt == 1 ? "1" : cnt == 2 ? "2" : "3";
            pf_center(cnt == 0 ? 48 : 46, s, cnt == 0 ? 7 : 9, CC[cnt]);
        } else {
            pf_center(52, "READY", 5, C_WHITE);
        }
    } else if (state == ST_CALL || (state == ST_LAP && gp_lap == gp_laps && ui.call_at && now - ui.call_at < 3200u)) {
        const char *w = gp_laps ? "FINAL LAP!" : "TURBO!";   /* (ENDLESS's key change) */
        pf_center(50, w, 3, ((now / 250u) & 1u) ? GOLD : RGB(255, 120, 180));
    } else if (state == ST_FINISH) {
        pf_center(52, "FINISH!", 5, ((now / 200u) & 1u) ? C_WHITE : GOLD);
    } else if (state == ST_COOL) {
        cv_rect(40, 50, 160, 116, BOX);
        cv_rect(40, 50, 160, 2, GOLD);
        trophy(120, 82);
        pf_center(122, "GOLD CUP", 3, GOLD);
        cv_text((240 - text_w(&FONT_XS, "well driven!")) / 2, 148, &FONT_XS, "well driven!", C_WHITE);
    }
    if (ui.menu)
        menu_box();
    else if (now < ui.help_until)
        help_box();
    else if (now < ui.msg_until)
        message_box();
}

static void parts_draw(void)
{
    int i;
    for (i = 0; i < NPART; i++) {
        part_t *p = &ui.part[i];
        int32_t s;
        if (p->life <= 0.0f)
            continue;
        s = p->life > 0.6f ? 5 : p->life > 0.3f ? 3 : 2;
        cv_rect((int32_t)p->x - s / 2, (int32_t)p->y - s / 2, s, s, p->c);
        if (s == 5) {                             /* a little star */
            cv_rect((int32_t)p->x - 6, (int32_t)p->y - 1, 13, 2, p->c);
            cv_rect((int32_t)p->x - 1, (int32_t)p->y - 6, 2, 13, p->c);
        }
    }
}

static void draw(uint32_t now)
{
    float scroll = gp_pos * 0.5f, kick = gp_kick, snare = gp_snare;
    int32_t kx = 120 - (int32_t)(ui.curve * 10.0f), i;
    for (band0 = 0; band0 < 240; band0 += 120) {
        cv_begin(240, 120, SPACE);
        cv_oy = -band0;                           /* draw in screen rows: the canvas holds rows band0 .. +119 */
        sky_rows(band0, band0 + 120, now);
        road_rows(band0, band0 + 120, scroll, kick, snare);
        for (i = 0; i < NORB; i++) {              /* the tune's notes, coming down the road */
            orb_t *o = &ui.orb[i];
            float d = (float)(now - o->t0) / 1100.0f;
            if (o->t0 && d >= 0.0f && d < 0.92f)
                orb_at(o->u, d, o->c);
        }
        kart(kx, 202, kick);
        parts_draw();
        overlay(now);
        cv_blit(0, (uint32_t)band0);
    }
    band0 = 0;
}

/* ------------------------------------------------------------- the frame --- */
static void spark(int k)                          /* her key: sparkles round the kart */
{
    int i;
    uint16_t c = PITCH[(53 + k) % 12];
    for (i = 0; i < 12; i++) {
        part_t *p = &ui.part[ui.part_next];
        float a = (float)(ui.part_next * 41 + k * 13) * 0.37f;
        ui.part_next = (uint8_t)((ui.part_next + 1u) % NPART);
        p->x = 120.0f - ui.curve * 10.0f + (float)(k - 13) * 3.0f;
        p->y = 196.0f;
        p->vx = fm_sinf(a) * (60.0f + (float)(i * 11));
        p->vy = -fm_fabsf(fm_cosf(a)) * (90.0f + (float)(i * 9)) - 30.0f;
        p->life = 1.0f;
        p->c = i & 1 ? C_WHITE : c;
    }
}

static void confetti(void)
{
    int i;
    for (i = 0; i < 6; i++) {
        part_t *p = &ui.part[ui.part_next];
        uint32_t h = ui.part_next * 2654435761u + plat_ms();
        ui.part_next = (uint8_t)((ui.part_next + 1u) % NPART);
        p->x = (float)(h % 240u);
        p->y = 20.0f;
        p->vx = (float)((int32_t)(h >> 8 & 63u) - 32);
        p->vy = 40.0f + (float)(h >> 16 & 63u);
        p->life = 1.6f;
        p->c = PITCH[(h >> 4) % 12u];
    }
}

/* the TEMPO to step from: a fixed one as it is; from AUTO, the fixed one nearest the tempo playing (not 70 BPM) */
static int tempo_from(void)
{
    float bpm = gp_state == ST_COOL ? gp_bpm / 0.68f : gp_bpm;   /* (the cup's tune plays at 0.68: gp.c) */
    int v = (int)((bpm - 65.0f) / 5.0f + 0.5f);
    if (set.v[S_TEMPO] > 0)
        return set.v[S_TEMPO];
    return v < 1 ? 1 : v > GP_TEMPO_MAX ? GP_TEMPO_MAX : v;
}

static void set_change(int s, int v)
{
    if (v != set.v[s]) {
        set.v[s] = (int8_t)v;
        gp_set(s, v);
        ui.dirty = 1;
        ui.changed_at = plat_ms();
    }
}

static void setting(int s, int d, int lo, int hi)
{
    int v = set.v[s] + d;
    char t[16];
    v = v < lo ? lo : v > hi ? hi : v;
    set_change(s, v);
    value_text(s, v, t);
    ui_say(SET_NAME[s], t);
}

static void race_to(uint32_t n)
{
    char t[12];
    if (n < 1u)
        n = 1u;
    if (n > 999u)
        n = 999u;
    ui.race = n;
    gp_race_style(n, gp_style);                   /* in the style playing (SHUFFLE's, maybe) */
    int_text((int32_t)n, t);
    ui_say(gp_mode == GP_ENDLESS ? "TUNE" : "RACE", t);
}

static void style_to(int s, int say)               /* the same race, in another style */
{
    s = (s % GP_NSTYLES + GP_NSTYLES) % GP_NSTYLES;
    set_change(S_STYLE, s);
    gp_race_style(gp_race_no, s);
    if (say)
        ui_say("STYLE", GP_STYLE_NAME[s]);
}

static void menu_say(void)
{
    char t[40], v[16];
    int s = MENU[ui.menu_item];
    ui.menu_until = plat_ms() + 15000u;
    if (!ann_on())
        return;
    t[0] = 0;
    text_cat(t, SET_NAME[s]);
    text_cat(t, " ");
    value_text(s, set.v[s], v);
    text_cat(t, v);
    ann_say(t, 0, ANN_NOW);
}

static void menu_open(int on)
{
    ui.menu = (uint8_t)on;
    ui.help_until = 0;
    if (on) {
        ui.menu_item = 0;                         /* always from the top: MODE */
        if (ann_on())
            ann_say("OPTIONS", 0, ANN_NOW);
        menu_say();
    }
}

static void menu_change(int d)
{
    int s = MENU[ui.menu_item], v = (s == S_TEMPO ? tempo_from() : set.v[s]) + d;
    if (s == S_TEMPO) {
        v = v < 0 ? 0 : v > GP_TEMPO_MAX ? GP_TEMPO_MAX : v;
    } else {
        int n = s == S_STYLE ? GP_NSTYLES : 2;    /* the others: round and round */
        v = (v % n + n) % n;
    }
    if (s == S_STYLE) {
        style_to(v, 0);
    } else {
        set_change(s, v);
        if (s == S_MODE)                          /* the race (or tune) starts again, in the new mode */
            gp_race_style(gp_race_no, gp_style);
    }
    menu_say();
}

/* HOME and SAVE: a tap, or held (HOLD_MS) */
#define HOLD_MS 600u
static void tap(int k)
{
    if (k == B_HOME) {
        if (ui.menu)
            menu_open(0);
        else
            ui.help_until = plat_ms() < ui.help_until ? 0 : plat_ms() + 6000u;
    } else if (k == B_SAVE) {
        gp_skip();
        ui_say("SKIP", gp_mode == GP_ENDLESS ? "next part" : "next lap");
    }
}
static void hold(int k)
{
    if (k == B_HOME) {
        menu_open(!ui.menu);
    } else if (k == B_SAVE) {
        if (settings_save() == 0) {
            ui.dirty = 0;
            ui_say("SAVED", "");
        } else {
            ui_say("NOT SAVED", "");
        }
    }
}

static void input(void)
{
    uint32_t keys = plat_keys(), btn = plat_buttons(), k, pkt, now = plat_ms();
    int32_t e;
    int port;
    for (k = 0; k < NKEYS; k++) {                 /* her keys */
        uint32_t bit = 1u << k;
        if ((keys & bit) && !(ui.keys & bit)) {
            gp_key((int)k, 1);
            spark((int)k);
        } else if (!(keys & bit) && (ui.keys & bit)) {
            gp_key((int)k, 0);
        }
    }
    while (plat_midi_in(&pkt, &port)) {           /* a keyboard over MIDI plays along too */
        uint32_t st = (pkt >> 8) & 0xF0u, d1 = (pkt >> 16) & 0x7Fu, d2 = pkt >> 24;
        int kk = (int)d1 - 53;
        while (kk < 0)
            kk += 12;
        while (kk >= NKEYS)
            kk -= 12;
        if (st == 0x90u && d2) {
            gp_key(kk, 1);
            spark(kk);
        } else if (st == 0x80u || st == 0x90u) {
            gp_key(kk, 0);
        }
    }
    for (k = 0; k < NB; k++) {
        uint32_t bit = 1u << k, down = btn & bit, was = ui.btn & bit;
        int longer = k == B_HOME || k == B_SAVE;  /* these act on letting go, or on being held */
        if (down && !was) {
            ui.press_at[k] = now;
            ui.held &= ~bit;
            if (longer)
                continue;
            switch (k) {
            case B_PLAY:
                gp_play(!gp_playing);             /* (the screen says PAUSED in big letters) */
                break;
            case B_OCTDN:
                setting(S_OCTAVE, -1, -1, 1);
                break;
            case B_OCTUP:
                setting(S_OCTAVE, 1, -1, 1);
                break;
            default:
                break;
            }
        } else if (down && longer && !(ui.held & bit) && now - ui.press_at[k] >= HOLD_MS) {
            ui.held |= bit;
            hold((int)k);
        } else if (!down && was && longer && !(ui.held & bit)) {
            tap((int)k);
        }
    }
    if (ui.menu && now > ui.menu_until)
        menu_open(0);
    if ((e = plat_enc(EN_PRESET)) != 0) {
        if (ui.menu)
            menu_change((int)e);
        else
            style_to(gp_style + (e > 0 ? 1 : -1), 1);
    }
    if ((e = plat_enc(EN_ALGO)) != 0)
        setting(S_SOUND, e > 0 ? 1 : -1, 0, GP_NSOUNDS - 1);
    if ((e = plat_enc(EN_SELECT)) != 0) {
        if (ui.menu) {
            ui.menu_item = (uint8_t)(((int)ui.menu_item + (int)e % NMENU + NMENU) % NMENU);
            menu_say();
        } else {
            race_to((uint32_t)((int32_t)gp_race_no + (e > 0 ? 1 : -1)));
        }
    }
    if ((e = plat_enc(EN_K1)) != 0)
        setting(S_TEMPO, tempo_from() - set.v[S_TEMPO] + (int)e, 0, GP_TEMPO_MAX);
    if ((e = plat_enc(EN_K2)) != 0)
        setting(S_TUNE, e, 0, 10);
    if ((e = plat_enc(EN_K3)) != 0)
        setting(S_ECHO, e, 0, 10);
    if ((e = plat_enc(EN_K4)) != 0)
        setting(S_BOOST, e, 0, 10);
    ui.keys = keys;
    ui.btn = btn;
}

static uint32_t lead_key(void)                    /* the tune's note on the keys (folded into their range) */
{
    int n = gp_lead_note, k;
    if (n < 0 || gp_lead_glow < 0.15f)
        return 0;
    k = n - 53 - 12 * set.v[S_OCTAVE];
    while (k < 0)
        k += 12;
    while (k >= NKEYS)
        k -= 12;
    return 1u << k;
}

static void lights(void)
{
    uint32_t beat = gp_playing && (gp_pos - (float)(int)gp_pos) < 0.6f && (gp_step & 3u) == 0;
    uint32_t play = 1u << B_PLAY | LED_PLAY_GREEN;
    plat_lights((beat ? play : 0u) | (ui.dirty ? 1u << B_SAVE : 0u) | (ui.menu ? 1u << B_HOME : 0u), ui.keys | lead_key(),
                gp_playing ? play : 1u << B_PLAY, gp_chord_keys, 1);
}

static void announce_state(uint32_t now)
{
    char t[16], n[8];
    if (gp_state != ui.last_state || gp_lap != ui.last_lap) {
        if (gp_state == ST_CALL)
            ui.call_at = now;
        if (gp_state == ST_FINISH)
            ui.finish_at = now;
        if (ann_on()) {
            if (gp_state == ST_LAP && gp_lap != ui.last_lap && gp_laps) {
                t[0] = 0;
                text_cat(t, "LAP ");
                int_text(gp_lap, n);
                text_cat(t, n);
                ann_say(t, 0, 0);
            } else if (gp_state == ST_CALL) {
                ann_say(gp_laps ? "FINAL LAP" : "TURBO", 0, 0);
            } else if (gp_state == ST_FINISH) {
                ann_say("FINISH", 0, 0);
            } else if (gp_state == ST_COOL) {
                ann_say("GOLD CUP", 0, 0);
            }
        }
        ui.last_state = gp_state;
        ui.last_lap = gp_lap;
    }
    if (gp_race_no != ui.last_race) {
        ui.last_race = gp_race_no;
        ui.call_at = 0;                           /* (a new race: no FINAL LAP left over) */
        if (ann_on()) {
            char u[32];
            u[0] = 0;
            text_cat(u, gp_mode == GP_ENDLESS ? "TUNE " : "RACE ");
            int_text((int32_t)gp_race_no, n);
            text_cat(u, n);
            text_cat(u, " ");
            text_cat(u, GP_STYLE_NAME[STY]);
            ann_say(u, 0, 0);
        }
    }
}

void ui_input_only(void) { input(); }

void ui_init(void)
{
    uint32_t i, h = 12345u;
    for (i = 0; i < 56u; i++) {                   /* the stars, always in the same places */
        h = h * 1103515245u + 12345u;
        ui.star_x[i] = (uint16_t)((h >> 8) % 240u);
        h = h * 1103515245u + 12345u;
        ui.star_y[i] = (uint8_t)((h >> 8) % 240u);
    }
    ui.race = 1;
    ui.last_state = 255;
    lcd_fill(0, 0, 240, 240, C_BLACK);
    gp_race_style(1, set.v[S_STYLE]);             /* the first race, in the style kept: its countdown */
    gp_play(1);
}

void ui_frame(void)
{
    uint32_t now = plat_ms(), i;
    float dt = (float)(now - ui.last_ms) * 0.001f;
    if (dt > 0.1f)
        dt = 0.1f;
    ui.last_ms = now;
    input();
    lights();
    announce_state(now);
    ann_tick(now);
    /* the road's bend: the tune's height, and a slow wander of its own */
    {
        float want = (float)gp_lead_rel * 0.09f + 0.45f * fm_sinf(gp_pos * 0.012f);
        ui.curve += (want - ui.curve) * (dt * 2.2f > 1.0f ? 1.0f : dt * 2.2f);
    }
    if (gp_lead_glow > ui.last_glow + 0.4f && gp_lead_note >= 0) {   /* a new note: a light on the road */
        orb_t *o = &ui.orb[ui.norb_next];
        ui.norb_next = (uint8_t)((ui.norb_next + 1u) % NORB);
        o->u = (float)gp_lead_rel * 0.1f;
        if (o->u > 0.85f)
            o->u = 0.85f;
        if (o->u < -0.85f)
            o->u = -0.85f;
        o->t0 = now ? now : 1u;
        o->c = PITCH[gp_lead_note % 12];
    }
    ui.last_glow = gp_lead_glow;
    if (gp_state == ST_FINISH && (now & 63u) < 20u)
        confetti();
    for (i = 0; i < NPART; i++) {                 /* the sparkles fly and fade */
        part_t *p = &ui.part[i];
        if (p->life <= 0.0f)
            continue;
        p->x += p->vx * dt;
        p->y += p->vy * dt;
        p->vy += 160.0f * dt;
        p->life -= dt * 1.1f;
    }
    if (ui.dirty && now - ui.changed_at > 8000u) {   /* settings kept by themselves, once she stops turning */
        if (settings_save() == 0)
            ui.dirty = 0;
        else
            ui.changed_at = now;
    }
    if (now - ui.drawn_at >= 40u) {               /* 25 frames a second */
        ui.drawn_at = now;
        draw(now);
    }
}
