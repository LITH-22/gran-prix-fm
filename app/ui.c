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
 * a planet rising, DESERT dunes under a big sun; each at one of three times of day (the race's number picks it),
 * its backdrop sliding as the road bends. The road is the style's own colours, or a COLORS preset's.
 *   - the kart bounces on the kick; on the final lap, flames from its exhaust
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
/* the road's colours: its six lanes, its curbs (still, and the snare's flash), the kart's body, the driver's suit */
typedef struct {
    uint16_t lane[6], curb[2], body, suit;
} roadpal_t;
#define KART_PURPLE RGB(186, 132, 236)
#define KART_SUIT RGB(255, 70, 110)
#define WHITE_RED {RGB(255, 255, 255), RGB(255, 60, 90)}
static const roadpal_t ROADPAL[GP_NSTYLES + GP_NCOLORS - 1] = {
    /* COLORS STYLE: each style's own road */
    {{RGB(240, 64, 88), RGB(255, 150, 48), RGB(255, 226, 64), RGB(84, 222, 110), RGB(70, 150, 255), RGB(178, 104, 246)},
     WHITE_RED, KART_PURPLE, KART_SUIT},                                  /* CLASSIC: the rainbow */
    {{RGB(255, 60, 180), RGB(170, 70, 240), RGB(40, 210, 255), RGB(40, 210, 255), RGB(170, 70, 240), RGB(255, 60, 180)},
     {RGB(40, 230, 255), RGB(255, 50, 170)}, KART_PURPLE, KART_SUIT},    /* NIGHT CITY: neon */
    {{RGB(40, 200, 210), RGB(250, 220, 150), RGB(255, 120, 110), RGB(40, 150, 230), RGB(250, 220, 150), RGB(40, 200, 210)},
     {RGB(255, 255, 255), RGB(255, 120, 110)}, KART_PURPLE, KART_SUIT},  /* BEACH: sea, sand, coral */
    {{RGB(220, 70, 50), RGB(240, 140, 50), RGB(240, 200, 70), RGB(110, 170, 70), RGB(50, 140, 120), RGB(140, 70, 120)},
     WHITE_RED, KART_PURPLE, KART_SUIT},                                  /* MOUNTAIN: autumn */
    {{RGB(90, 170, 255), RGB(170, 220, 255), RGB(130, 120, 230), RGB(250, 250, 255), RGB(170, 220, 255), RGB(90, 170, 255)},
     WHITE_RED, KART_PURPLE, KART_SUIT},                                  /* SNOW: ice, candy-cane curbs */
    {{RGB(110, 60, 220), RGB(60, 40, 160), RGB(60, 200, 255), RGB(60, 200, 255), RGB(60, 40, 160), RGB(110, 60, 220)},
     {RGB(255, 255, 255), RGB(60, 200, 255)}, KART_PURPLE, KART_SUIT},   /* SPACE: violet and cyan */
    {{RGB(200, 84, 52), RGB(240, 160, 72), RGB(250, 214, 130), RGB(64, 176, 168), RGB(240, 160, 72), RGB(200, 84, 52)},
     {RGB(255, 255, 255), RGB(200, 84, 52)}, KART_PURPLE, KART_SUIT},    /* DESERT: terracotta, turquoise */
    /* the presets, the same in every style */
    {{RGB(240, 64, 88), RGB(255, 150, 48), RGB(255, 226, 64), RGB(84, 222, 110), RGB(70, 150, 255), RGB(178, 104, 246)},
     WHITE_RED, KART_PURPLE, KART_SUIT},                                  /* RAINBOW */
    {{RGB(255, 40, 200), RGB(60, 255, 120), RGB(40, 200, 255), RGB(255, 240, 40), RGB(255, 100, 40), RGB(170, 60, 255)},
     {RGB(40, 255, 220), RGB(255, 40, 200)}, RGB(60, 240, 200), KART_SUIT},   /* NEON */
    {{RGB(255, 170, 190), RGB(255, 210, 160), RGB(255, 245, 170), RGB(180, 240, 190), RGB(170, 210, 255), RGB(215, 190, 250)},
     {RGB(255, 255, 255), RGB(255, 150, 190)}, RGB(150, 225, 215), KART_SUIT},   /* PASTEL */
    {{RGB(120, 40, 140), RGB(200, 50, 120), RGB(250, 90, 90), RGB(255, 150, 70), RGB(255, 200, 80), RGB(255, 235, 140)},
     {RGB(255, 255, 255), RGB(200, 50, 120)}, RGB(70, 160, 235), KART_SUIT},     /* SUNSET */
    {{RGB(220, 220, 226), RGB(90, 90, 100), RGB(220, 220, 226), RGB(90, 90, 100), RGB(220, 220, 226), RGB(90, 90, 100)},
     {RGB(255, 255, 255), RGB(40, 40, 48)}, RGB(230, 50, 60), RGB(255, 255, 255)},   /* MONO: a red kart, a white suit */
    {{RGB(230, 159, 0), RGB(86, 180, 233), RGB(240, 228, 66), RGB(0, 158, 115), RGB(0, 114, 178), RGB(204, 121, 167)},
     {RGB(255, 255, 255), RGB(213, 94, 0)}, RGB(86, 180, 233), RGB(213, 94, 0)},     /* CLEAR: colour-blind safe (Okabe-Ito) */
};
static const char *const COLORS_NAME[GP_NCOLORS] = {"STYLE", "RAINBOW", "NEON", "PASTEL", "SUNSET", "MONO", "CLEAR"};
#define RP (&ROADPAL[set.v[S_COLORS] > 0 && set.v[S_COLORS] < GP_NCOLORS ? GP_NSTYLES - 1 + set.v[S_COLORS] : STY])
/* the twelve pitch classes as twelve colours round the wheel, C red */
static const uint16_t PITCH[12] = {RGB(255, 70, 70), RGB(255, 120, 50), RGB(255, 170, 40), RGB(255, 225, 60),
                                   RGB(190, 240, 60), RGB(90, 230, 90), RGB(60, 225, 180), RGB(60, 200, 255),
                                   RGB(80, 140, 255), RGB(140, 110, 255), RGB(200, 100, 255), RGB(255, 90, 200)};
/* each style's sky at three times of day (the race's number picks one): its top, its low edge (and the road's
 * haze), the ground beside the road */
static const uint16_t PAL[GP_NSTYLES][3][3] = {
    {{RGB(6, 6, 30), RGB(70, 30, 110), RGB(10, 8, 34)},       /* CLASSIC: a starry night */
     {RGB(30, 10, 60), RGB(200, 80, 120), RGB(24, 10, 40)},   /* violet dusk */
     {RGB(8, 20, 50), RGB(40, 140, 160), RGB(8, 18, 36)}},    /* teal dawn */
    {{RGB(18, 4, 40), RGB(210, 70, 140), RGB(14, 6, 32)},     /* NIGHT CITY: a pink sunset */
     {RGB(4, 4, 24), RGB(60, 40, 140), RGB(8, 6, 26)},        /* midnight */
     {RGB(40, 6, 30), RGB(250, 110, 60), RGB(20, 6, 24)}},    /* a red sunset */
    {{RGB(70, 150, 235), RGB(255, 205, 150), RGB(40, 120, 190)},   /* BEACH: a blue day, the sea */
     {RGB(90, 70, 170), RGB(255, 160, 90), RGB(60, 70, 150)},  /* a golden sunset */
     {RGB(6, 10, 40), RGB(40, 60, 120), RGB(10, 30, 70)}},    /* a tropical night */
    {{RGB(28, 18, 64), RGB(240, 120, 70), RGB(34, 26, 44)},   /* MOUNTAIN: dusk, rock */
     {RGB(90, 140, 220), RGB(255, 190, 170), RGB(60, 70, 80)},   /* morning */
     {RGB(4, 6, 24), RGB(40, 40, 90), RGB(16, 16, 30)}},      /* night */
    {{RGB(110, 150, 205), RGB(225, 235, 248), RGB(196, 212, 236)},   /* SNOW: a winter day, snowfields */
     {RGB(80, 80, 160), RGB(250, 180, 200), RGB(170, 170, 220)},     /* pink twilight */
     {RGB(8, 10, 40), RGB(60, 80, 140), RGB(90, 100, 150)}},  /* a snowy night */
    {{RGB(2, 2, 12), RGB(40, 14, 80), RGB(6, 4, 22)},         /* SPACE: deep space */
     {RGB(2, 8, 16), RGB(10, 80, 90), RGB(4, 12, 20)},        /* a teal nebula */
     {RGB(12, 2, 8), RGB(100, 20, 40), RGB(16, 4, 12)}},      /* a red nebula */
    {{RGB(235, 130, 60), RGB(255, 215, 140), RGB(214, 158, 92)},   /* DESERT: a hot sky, sand */
     {RGB(120, 40, 90), RGB(255, 120, 60), RGB(170, 90, 60)},  /* sunset */
     {RGB(6, 8, 36), RGB(50, 50, 110), RGB(80, 60, 70)}},     /* night */
};
static const uint8_t STARS[GP_NSTYLES] = {7, 7, 4, 5, 4, 7, 4};   /* the times of day with stars (bits) */
#define STY (gp_style % GP_NSTYLES)
#define TOD ((gp_race_no + 2u) % 3u)               /* race 1 the first */
static const uint16_t *sky = PAL[0][0];          /* this frame's (draw): style and race read once */
#define SKY_TOP (sky[0])
#define SKY_LOW (sky[1])
#define SPACE (sky[2])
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
    float last_glow, last_kick;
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
/* a see-through disc: every other pixel (a glow, a nebula) */
static void disc_dither(int32_t cx, int32_t cy, int32_t r, uint16_t c)
{
    int32_t dy, x;
    for (dy = -r; dy <= r; dy++) {
        int32_t w = (int32_t)fm_sqrtf((float)(r * r - dy * dy) + 0.5f);
        for (x = cx - w + ((cx - w + cy + dy) & 1); x <= cx + w; x += 2)
            cv_pset(x, cy + dy, c);
    }
}
/* a planet lit from the left: its night side darker, banded if asked */
static void ball(int32_t cx, int32_t cy, int32_t r, uint16_t c, int bands)
{
    int32_t dy;
    for (dy = -r; dy <= r; dy++) {
        int32_t w = (int32_t)fm_sqrtf((float)(r * r - dy * dy) + 0.5f);
        uint16_t lit = bands && (((dy + r) / 4) & 1) ? blend(c, C_WHITE, 50) : c;
        cv_rect(cx - w, cy + dy, 2 * w + 1, 1, blend(lit, C_BLACK, 120));
        cv_rect(cx - w, cy + dy, w + w / 2 + 1, 1, lit);
    }
    disc(cx - r / 3, cy - r / 3, r / 5, blend(c, C_WHITE, 140));
}
static void sun(int32_t x, int32_t y, int32_t r, uint16_t c)
{
    disc_dither(x, y, r + 6, c);
    disc(x, y, r, c);
    disc(x, y, r * 3 / 4, blend(c, C_WHITE, 150));
}
static void moon(int32_t x, int32_t y)
{
    disc_dither(x, y, 13, RGB(150, 160, 200));
    disc(x, y, 8, RGB(235, 235, 220));
    disc(x - 3, y - 2, 2, RGB(200, 200, 190));
    disc(x + 3, y + 3, 1, RGB(200, 200, 190));
}
static void cactus(int32_t x, int32_t y, int32_t h, uint16_t c)   /* a saguaro standing at y */
{
    cv_rect(x - 2, y - h, 5, h, c);
    cv_rect(x - 8, y - h + 5, 3, h / 3, c);
    cv_rect(x - 8, y - h + 2 + h / 3, 7, 3, c);
    cv_rect(x + 6, y - h + 9, 3, h / 4 + 2, c);
    cv_rect(x + 2, y - h + 8 + h / 4, 7, 3, c);
}
/* a range of peaks at x: its height, and whether x is on a peak's left (lit) face */
static int32_t peaks(const int16_t (*pk)[2], int n, int32_t x, int *left)
{
    int32_t h = 0, k;
    for (k = 0; k < n; k++) {
        int32_t d = x - pk[k][0], e = pk[k][1] - (d < 0 ? -d : d) * 6 / 5;
        if (e > h) {
            h = e;
            *left = d < 0;
        }
    }
    return h;
}

/* the sky: eight bands from the top to the horizon, dithered into each other as on a 16-bit console */
static const uint8_t BAYER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
static void gradient(int32_t y0, int32_t y1)
{
    int32_t y, x;
    for (y = y0; y < y1 && y < HZ; y++) {
        uint32_t f = (uint32_t)y * 112u / HZ, k = f >> 4, fr = f & 15u;
        uint16_t a = swap16(blend(SKY_TOP, SKY_LOW, k * 256u / 7u)), b = swap16(blend(SKY_TOP, SKY_LOW, (k + 1u) * 256u / 7u));
        uint16_t *row = &cv_px[(uint32_t)(y - band0) * 240u];
        for (x = 0; x < 240; x++)
            row[x] = BAYER[y & 3][x & 3] < fr ? b : a;
    }
}
static void stars(int32_t off, uint32_t now, int32_t low)   /* (none below low: a sunset's glow) */
{
    int32_t i;
    for (i = 0; i < 56; i++) {
        int32_t sy = ui.star_y[i] % HZ, sx = ((ui.star_x[i] + off) % 240 + 240) % 240, big = i % 7 == 0;
        uint32_t tw = (now / 90u + (uint32_t)i * 37u) % 23u;
        uint16_t c = tw < 3u ? C_WHITE : tw < 12u ? RGB(170, 170, 210) : RGB(90, 90, 140);
        if (sy >= low)
            continue;
        cv_rect(sx, sy, 1 + big, 1 + big, c);
        if (big && tw == 0u) {                    /* a bright one glints */
            cv_rect(sx - 2, sy, 6, 1, c);
            cv_rect(sx, sy - 2, 1, 6, c);
        }
    }
}

static void sky_rows(int32_t y0, int32_t y1, uint32_t now)
{
    int32_t i, x, near = -(int32_t)(ui.curve * 28.0f), far = near / 3;   /* parallax: far things move less */
    uint32_t tod = TOD;
    if (y0 >= HZ)
        return;
    gradient(y0, y1);
    if (STARS[STY] >> tod & 1u)
        stars(far / 2, now, STY == 1 || (STY == 3 && tod == 0u) ? HZ - 40 : HZ);
    if (STY == 1) {                               /* NIGHT CITY: a striped sun setting behind the city */
        int32_t dy;
        for (dy = -34; dy < 0; dy++) {
            int32_t w = (int32_t)fm_sqrtf((float)(34 * 34 - dy * dy) + 0.5f);
            if (dy > -14 && ((-dy) % 5) < (dy > -7 ? 3 : 2))
                continue;                         /* the stripes, wider low down */
            cv_rect(120 + far - w, HZ + dy, 2 * w + 1, 1, blend(RGB(255, 220, 90), RGB(255, 70, 150), (uint32_t)((dy + 34) * 7)));
        }
        for (x = far - 40, i = 0; x < 240; i++) { /* the far city, in the haze */
            int32_t w = 14 + (int32_t)(((uint32_t)i * 5u + 1u) % 3u) * 6, h = 20 + (int32_t)(((uint32_t)i * 29u + 7u) % 5u) * 7;
            if (x - far + w > 70 && x - far < 170)
                h = h / 3;
            cv_rect(x, HZ - h, w - 1, h, blend(RGB(36, 14, 62), SKY_LOW, 70));
            x += w;
        }
        for (x = near - 40, i = 0; x < 240; i++) {   /* the near city: lit windows, a light blinking on a mast */
            int32_t w = 10 + (int32_t)(((uint32_t)i * 7u + 3u) % 4u) * 4, h = 8 + (int32_t)(((uint32_t)i * 37u + 11u) % 7u) * 5, wy;
            int32_t xs = x - near;                /* (where it stands: its windows stay put as it slides) */
            if (xs + w > 76 && xs < 164)
                h = 4 + h / 4;                    /* low in the middle: the sun shows over it */
            cv_rect(x, HZ - h, w - 1, h, RGB(36, 14, 62));
            for (wy = HZ - h + 3; wy < HZ - 3; wy += 5)
                if (((uint32_t)(wy * 13 + xs * 7) % 5u) == 0u)
                    cv_rect(x + 2 + (int32_t)((uint32_t)wy % 3u) * 2, wy, 2, 2, RGB(255, 210, 110));
            if (h > 28 && i % 3 == 0) {
                cv_rect(x + w / 2 - 1, HZ - h - 6, 1, 6, RGB(36, 14, 62));
                if ((now / 600u + (uint32_t)i) & 1u)
                    cv_rect(x + w / 2 - 2, HZ - h - 8, 3, 2, RGB(255, 60, 60));
            }
            x += w;
        }
        return;
    }
    if (STY == 2) {                               /* BEACH: the sun (or the moon), clouds, the sea, an island */
        uint16_t isle = blend(RGB(16, 40, 48), SKY_TOP, 50);
        int32_t ix = 36 + near, j;
        static const int8_t FROND[5][2] = {{-15, 6}, {-10, -3}, {4, -6}, {12, -2}, {16, 7}};
        if (tod == 0u)
            sun(64 + far, 36, 16, RGB(255, 236, 150));
        else if (tod == 1u)
            sun(120 + far, HZ - 12, 24, RGB(255, 170, 90));
        else
            moon(70 + far, 30);
        if (tod < 2u)
            for (i = 0; i < 3; i++) {             /* clouds, drifting */
                int32_t cx = (int32_t)(((uint32_t)i * 97u + now / 150u) % 300u) - 30 + far, cy = 16 + i * 14;
                uint16_t c = tod ? RGB(255, 200, 190) : RGB(250, 252, 255);
                disc(cx, cy, 6, c);
                disc(cx + 9, cy - 3, 8, c);
                disc(cx + 19, cy, 5, c);
                cv_rect(cx - 5, cy, 30, 5, c);
            }
        cv_rect(0, HZ - 9, 240, 9, SPACE);        /* the sea, out to the horizon, glinting */
        for (i = 0; i < 14; i++)
            if (((now / 160u + (uint32_t)i * 7u) % 5u) < 3u)
                cv_rect((int32_t)(((uint32_t)i * 53u) % 240u) + (int32_t)((now / 300u + (uint32_t)i) & 1u) * 2,
                        HZ - 8 + (i % 4) * 2, 4 + (i % 3) * 2, 1, blend(SPACE, C_WHITE, 150));
        for (j = 0; j < 5; j++)                   /* the island, its palm */
            cv_rect(ix - 22 + j * 4, HZ - 10 - j, 44 - j * 8, 1, isle);
        for (j = 0; j < 22; j++)
            cv_rect(ix + j * j / 60, HZ - 14 - j, 3, 1, isle);
        for (j = 0; j < 5; j++) {
            cv_line(ix + 8, HZ - 36, ix + 8 + FROND[j][0], HZ - 36 + FROND[j][1], isle);
            cv_line(ix + 8, HZ - 35, ix + 8 + FROND[j][0], HZ - 35 + FROND[j][1], isle);
        }
        return;
    }
    if (STY == 3) {                               /* MOUNTAIN: a far range in the haze, near peaks lit from the left */
        static const int16_t FAR[6][2] = {{-20, 44}, {40, 60}, {100, 50}, {150, 64}, {205, 56}, {260, 48}};
        static const int16_t PK[7][2] = {{-34, 38}, {18, 40}, {66, 58}, {120, 34}, {168, 52}, {222, 42}, {272, 40}};
        uint16_t rock = blend(RGB(52, 36, 82), SKY_TOP, 60), haze = blend(rock, SKY_LOW, 130);
        for (x = 0; x < 240; x++) {
            int left = 0;
            int32_t h = peaks(FAR, 6, x - far, &left);
            if (h > 0)
                cv_rect(x, HZ - h, 1, h, haze);
            h = peaks(PK, 7, x - near, &left);
            if (h <= 0)
                continue;
            cv_rect(x, HZ - h, 1, h, left ? blend(rock, SKY_LOW, 50) : rock);
            if (h > 30)                           /* the snow, in the light and in the shade */
                cv_rect(x, HZ - h, 1, (h - 30) / 2 + 2, left ? RGB(240, 236, 250) : RGB(170, 170, 210));
        }
        return;
    }
    if (STY == 4) {                               /* SNOW: hills, pines, and flakes drifting down */
        uint16_t hill = blend(RGB(235, 240, 252), SKY_LOW, 90), pine = blend(RGB(30, 70, 60), SKY_TOP, 70);
        for (x = 0; x < 240; x++) {
            float fx = (float)(x - far);
            int32_t h = 12 + (int32_t)(fm_sinf(fx * 0.04f) * 5.0f + fm_sinf(fx * 0.09f + 2.0f) * 3.0f);
            cv_rect(x, HZ - h, 1, h, hill);
        }
        for (i = 0; i < 10; i++) {
            int32_t cx = i * 31 - 20 + near, h = 14 + (int32_t)(((uint32_t)i * 7u) % 3u) * 5, top = HZ - 3 - h, j;
            cv_rect(cx - 1, HZ - 4, 3, 4, RGB(70, 50, 50));
            for (j = 0; j < h; j++) {             /* three tiers, snow on each */
                int32_t w = j % (h / 3) + j / 5;
                cv_rect(cx - w, top + j, 2 * w + 1, 1, j % (h / 3) == 0 ? C_WHITE : pine);
            }
        }
        for (i = 0; i < 56; i++) {                /* each flake at its own pace */
            uint32_t t = now / (24u + (uint32_t)(i % 3) * 14u);
            int32_t sy = (int32_t)((ui.star_y[i] + t) % (uint32_t)HZ);
            int32_t dx = (int32_t)(fm_sinf((float)(t + (uint32_t)i * 9u) * 0.05f) * 6.0f);   /* a sway */
            int32_t sx = (((int32_t)ui.star_x[i] + dx + far) % 240 + 240) % 240;
            cv_rect(sx, sy, 2 + (i % 5 == 0), 2 + (i % 5 == 0), C_WHITE);
        }
        return;
    }
    if (STY == 5) {                               /* SPACE: nebulae, a shooting star, a banded planet rising */
        uint16_t neb = blend(SKY_LOW, C_WHITE, 60);
        uint32_t t = now % 5200u;
        disc_dither(56 + far, 30, 24, neb);
        disc_dither(78 + far, 40, 15, blend(neb, RGB(60, 200, 220), 120));
        disc_dither(196 + far, 18, 12, blend(neb, RGB(255, 120, 200), 110));
        if (t < 700u) {
            int32_t sx = 30 + (int32_t)t / 4, sy = 8 + (int32_t)t / 14;
            cv_line(sx - 14, sy - 4, sx, sy, RGB(150, 150, 200));
            cv_rect(sx, sy, 2, 2, C_WHITE);
        }
        ball(160 + near, HZ + 34, 62, RGB(50, 110, 220), 1);
        ball(208 + far, 26, 7, RGB(170, 160, 150), 0);
        return;
    }
    if (STY == 6) {                               /* DESERT: the sun (or the moon) over the dunes, and cacti */
        uint16_t sand = blend(RGB(200, 122, 62), SKY_TOP, 50), far_sand = blend(sand, SKY_LOW, 120);
        uint16_t crest = blend(sand, C_WHITE, 70), cact = blend(RGB(60, 90, 50), SKY_TOP, 50);
        if (tod == 0u)
            sun(168 + far, HZ - 22, 22, RGB(255, 210, 120));
        else if (tod == 1u)
            sun(120 + far, HZ - 14, 30, RGB(255, 120, 70));
        else
            moon(170 + far, 28);
        for (x = 0; x < 240; x++) {
            float fx = (float)(x - far), nx = (float)(x - near);
            int32_t h = 22 + (int32_t)(fm_sinf(fx * 0.03f + 1.5f) * 6.0f);
            cv_rect(x, HZ - h, 1, h, far_sand);
            h = 12 + (int32_t)(fm_sinf(nx * 0.045f) * 7.0f + fm_sinf(nx * 0.11f + 1.0f) * 3.0f);
            cv_rect(x, HZ - h, 1, h, sand);
            cv_rect(x, HZ - h, 1, 2, crest);      /* the crest, catching the light */
        }
        for (i = 0; i < 3; i++)
            cactus(i * 90 + 24 + near, HZ, 18 + (i & 1) * 6, cact);
        return;
    }
    {                                             /* CLASSIC: a ringed planet */
        int32_t cx = 44 + far, cy = 50, dx;
        uint16_t ring = blend(RGB(200, 160, 240), SKY_TOP, 40);
        for (dx = -27; dx <= 27; dx++)            /* the ring behind it */
            cv_rect(cx + dx, cy + dx / 5 - (int32_t)(fm_sqrtf(1.0f - (float)(dx * dx) / 729.0f) * 5.0f), 1, 2,
                    blend(ring, C_BLACK, 90));
        ball(cx, cy, 15, RGB(140, 90, 190), 1);
        for (dx = -27; dx <= 27; dx++)            /* and in front */
            cv_rect(cx + dx, cy + dx / 5 + (int32_t)(fm_sqrtf(1.0f - (float)(dx * dx) / 729.0f) * 5.0f), 1, 2, ring);
    }
}

/* the road from the horizon down: a row at a time, each a slice of six lanes at its depth */
static void road_rows(int32_t y0, int32_t y1, float scroll, float kick, float snare)
{
    int32_t y;
    const roadpal_t *p = RP;
    uint16_t lane_c[8][6][2], curb[2], ground[2];
    uint32_t f, l, kb = (uint32_t)(kick * 110.0f);
    for (f = 0; f < 8u; f++)                      /* the colours by distance (8 steps of haze), bright and dark */
        for (l = 0; l < 6u; l++) {
            uint16_t b = blend(p->lane[l], C_WHITE, kb), d = blend(p->lane[l], RGB(30, 10, 60), 110);
            lane_c[f][l][0] = swap16(blend(b, SKY_LOW, f * 26u));
            lane_c[f][l][1] = swap16(blend(d, SKY_LOW, f * 26u));
        }
    curb[0] = swap16(blend(p->curb[0], p->curb[1], (uint32_t)(snare * 200.0f)));
    curb[1] = swap16(p->curb[1]);
    ground[0] = swap16(SPACE);                    /* the ground beside the road, striped too: the speed shows */
    ground[1] = swap16(blend(SPACE, (SPACE >> 11) > 20u ? C_BLACK : C_WHITE, 16));
    for (y = y0 < HZ + 1 ? HZ + 1 : y0; y < y1; y++) {
        int32_t dy = y - HZ, x, xl, xr, hw, cx, cw, lw;
        float near = (float)dy / (float)ROAD_ROWS, z = 2600.0f / (float)dy, bend = (1.0f - near) * (1.0f - near);
        uint32_t stripe = (uint32_t)(z * 0.045f + scroll) & 1u, fog = (uint32_t)((1.0f - near) * 7.99f);
        uint16_t *row = &cv_px[(uint32_t)(y - band0) * 240u], sp = ground[stripe];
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
        for (x = xl - cw; x < xl; x++)            /* curbs: two colours, pulsing with the snare */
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

/* the kart, from behind: a go-kart and its driver. Pixel art, drawn at twice its size: k outline; the helmet w s,
 * its stripe p; the suit v u; the seat c; the bodywork b l d; the tyres t r (the tread); the bumper and exhaust g G e */
static const char KART[27][38] = {
    ".............kkkkkkkkkkk.............",
    "...........kkwwwwwwwwwwwkk...........",
    "..........kwwwwwwwwwwwwwwwk..........",
    "..........kwwwwwwwwwwwwwwwk..........",
    "..........kpppppppppppppppk..........",
    "..........kpppppppppppppppk..........",
    "..........kwwwwwwwwwwwwwwwk..........",
    "..........kswwwwwwwwwwwwwsk..........",
    "...........ksswwwwwwwwwssk...........",
    ".........kkvkkkkkkkkkkkkkvkk.........",
    "........kvvvvvvvvvvvvvvvvvvvk........",
    ".......kvvvvvvvvvvvvvvvvvvvvvk.......",
    "......kvvukvvvvvwvvvwvvvvvkuvvk......",
    "kkkkkkvvuk.kvvvvwvvvwvvvvk.kuvvkkkkkk",
    "kttttkvuk..kvvvvwvvvwvvvvk..kuvkttttk",
    "ktrrrkGGk.kccccccccccccccck.kGGkrrrtk",
    "kttttkGGkkccccccccccccccccckkGGkttttk",
    "ktrrrtkkbbkccccccccccccccckbbkktrrrtk",
    "ktttttklbbkkkkkkkkkkkkkkkkkbblktttttk",
    "ktrrrtkGGGGGGGGkbbbbbkGGGGGGGGktrrrtk",
    "ktttttkggggggggklllllkggggggggktttttk",
    "ktrrrtkggggggggklbbblkggggggggktrrrtk",
    "ktttttkGGGGGGGGkbbbbbkGGGGGGGGktttttk",
    "ktrrrtk........kdddddk........ktrrrtk",
    "ktttttk........kkkkkkk........ktttttk",
    ".kkkkk..........kgegk..........kkkkk.",
    "................kkkkk................",
};
static void sprite(int32_t x, int32_t y, const char *rows, int32_t w, int32_t h, int roll)
{
    const roadpal_t *p = RP;
    int32_t r, c0, c1;
    for (r = 0; r < h; r++) {
        const char *s = rows + r * (w + 1);
        for (c0 = 0; c0 < w; c0 = c1) {
            char ch = s[c0];
            uint16_t col;
            for (c1 = c0 + 1; c1 < w && s[c1] == ch; c1++)
                ;
            if (roll && (ch == 't' || ch == 'r'))  /* the tread rolls: its stripes swap */
                ch = ch == 't' ? 'r' : 't';
            switch (ch) {
            case 'k': case 'e': col = RGB(20, 16, 30); break;
            case 'w': col = RGB(250, 250, 255); break;
            case 's': col = RGB(190, 190, 210); break;
            case 'p': case 'b': col = p->body; break;
            case 'l': col = blend(p->body, C_WHITE, 110); break;
            case 'd': col = blend(p->body, RGB(30, 10, 60), 110); break;
            case 'v': col = p->suit; break;
            case 'u': col = blend(p->suit, C_BLACK, 100); break;
            case 'c': col = RGB(50, 46, 60); break;
            case 't': col = RGB(40, 36, 48); break;
            case 'r': col = RGB(84, 80, 96); break;
            case 'g': col = RGB(170, 170, 180); break;
            case 'G': col = RGB(100, 100, 112); break;
            default: continue;
            }
            cv_rect(x + c0 * 2, y + r * 2, (c1 - c0) * 2, 2, col);
        }
    }
}
static void kart(int32_t x, int32_t y, float bump, uint32_t now, int fast)
{
    int32_t sx, sy, lean = (int32_t)(ui.curve * 3.0f), roll = (int32_t)((uint32_t)(gp_pos * 2.0f) & 1u);
    for (sy = y + 23; sy < y + 28; sy++)          /* its shadow, see-through */
        for (sx = x - 36 + (sy & 1); sx < x + 36; sx += 2)
            cv_pset(sx, sy, RGB(10, 8, 20));
    y -= (int32_t)(bump * 3.0f);                  /* (it bounces on the kick) */
    sprite(x - 37 + lean, y - 28, KART[0], 37, 9, 0);   /* the helmet leans into the bend */
    sprite(x - 37, y - 10, KART[9], 37, 18, roll);
    if (fast) {                                   /* the final lap: flames from the exhaust */
        int32_t n = (now / 50u) & 1u ? 6 : 10;
        cv_rect(x - 3, y + 26, 6, n, RGB(255, 140, 40));
        cv_rect(x - 1, y + 26, 2, n - 3, RGB(255, 236, 120));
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
                                                   "STYLE", "MODE", "SHUFFLE", "HOLD TUNE", "COUNTDOWN", "FANFARE",
                                                   "COLORS"};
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
    case S_COLORS:
        text_cat(t, COLORS_NAME[(unsigned)v % GP_NCOLORS]);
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
static const uint8_t MENU[] = {S_MODE, S_STYLE, S_COLORS, S_SHUFFLE, S_HOLD, S_COUNT, S_FANFARE, S_TEMPO};
#define NMENU (int)sizeof MENU

static void menu_box(void)
{
    int32_t i;
    char v[16];
    cv_rect(16, 30, 208, 186, BOX);
    cv_rect(16, 30, 208, 2, GOLD);
    cv_text(28, 38, &FONT_B, "OPTIONS", GOLD);
    for (i = 0; i < NMENU; i++) {
        int32_t y = 62 + i * 16, s = MENU[i], on = i == ui.menu_item;
        if (on)
            cv_rect(20, y - 2, 200, 15, RGB(70, 40, 120));
        cv_text(28, y, &FONT_XS, SET_NAME[s], on ? GOLD : RGB(200, 190, 255));
        value_text(s, set.v[s], v);
        cv_text(212 - text_w(&FONT_XS, v), y, &FONT_XS, v, C_WHITE);
    }
    cv_text(28, 196, &FONT_XS, "SELECT move   PRESET change", RGB(150, 140, 200));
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
    int fast = gp_playing && (gp_state == ST_CALL || (gp_state == ST_LAP && gp_laps && gp_lap == gp_laps));
    int32_t kx, i;
    sky = PAL[STY][TOD];
    kx = 120 - (int32_t)(ui.curve * 10.0f);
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
        kart(kx, 202, kick, now, fast);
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

static void puff(void)                            /* a kick: puffs from the exhaust */
{
    int i;
    for (i = 0; i < 2; i++) {
        part_t *p = &ui.part[ui.part_next];
        ui.part_next = (uint8_t)((ui.part_next + 1u) % NPART);
        p->x = 120.0f - ui.curve * 10.0f + (i ? 2.0f : -2.0f);
        p->y = 228.0f;
        p->vx = i ? 14.0f : -14.0f;
        p->vy = -30.0f;
        p->life = 0.55f;                          /* (under 0.6: drawn a small square, not a sparkle) */
        p->c = RGB(170, 165, 190);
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
        int n = s == S_STYLE ? GP_NSTYLES : s == S_COLORS ? GP_NCOLORS : 2;   /* round and round */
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
    if (gp_kick > ui.last_kick + 0.5f)
        puff();
    ui.last_kick = gp_kick;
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
