/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal
 * Copyright (C) 2026 GRAN PRIX contributors
 * GRAN PRIX for the M-VAVE FM-1: the instrument (gp.h says what it does). The command queue and the threading follow
 * AMB-1's (Charles Vestal, MPL-2.0); the rest is GRAN PRIX's own. Float only, no libm: fastmath.h. */
#include "gp.h"
#include "fastmath.h"

#ifdef PLAT_HOST
#define GP_POOL
#else
#define GP_POOL __attribute__((section(".pool")))
#endif
#define BARRIER() __asm__ volatile("" ::: "memory")

const char *const GP_SOUND_NAME[GP_NSOUNDS] = {"PIANO", "BELLS", "TRUMPET", "ORGAN"};

/* ------------------------------------------------------------ commands --- */
enum { C_SET, C_PLAY, C_RACE, C_KEY, C_PANIC };
#define QN 64u
static volatile uint32_t q_cmd[QN];
static volatile int32_t q_a[QN], q_b[QN];
static volatile uint32_t q_w, q_r;
static void post(uint32_t c, int a, int b)
{
    uint32_t w = q_w;
    if (w - q_r >= QN)
        return;                                   /* full: dropped (never at a human's pace) */
    q_cmd[w % QN] = c;
    q_a[w % QN] = a;
    q_b[w % QN] = b;
    BARRIER();
    q_w = w + 1u;
}
void gp_set(int s, int v) { post(C_SET, s, v); }
void gp_play(int on) { post(C_PLAY, on, 0); }
void gp_race(uint32_t n) { post(C_RACE, (int)n, 0); }
void gp_key(int k, int on) { post(C_KEY, k, on); }
void gp_panic(void) { post(C_PANIC, 0, 0); }

/* ----------------------------------------------------------------- UI state --- */
volatile uint8_t gp_playing, gp_state, gp_lap, gp_count = 255, gp_mixo;
volatile uint32_t gp_race_no, gp_steps, gp_chord_keys;
volatile float gp_pos, gp_bpm, gp_kick, gp_snare, gp_lead_glow;
volatile uint8_t gp_step, gp_chord_root, gp_key_root;
volatile int8_t gp_lead_note = -1, gp_lead_rel;
volatile float gp_key_glow[GP_NKEYS];

static int set_v[GP_NSETTINGS] = {5, 0, 6, 4, 8, 0};

/* ------------------------------------------------------------ randomness --- */
static uint32_t rs = 0x9E3779B9u;                 /* the tune's: seeded by the race's number */
static uint32_t rnd(void)                         /* Marsaglia's xorshift (2003): 13, 17, 5 */
{
    rs ^= rs << 13;
    rs ^= rs >> 17;
    rs ^= rs << 5;
    return rs;
}
static int irand(int n) { return n > 0 ? (int)((rnd() >> 8) % (uint32_t)n) : 0; }
static int chance(int pct) { return irand(100) < pct; }
static uint32_t ns = 22222u;                      /* noise, apart from the tune's */
static inline float noise(void)
{
    ns ^= ns << 13;
    ns ^= ns >> 17;
    ns ^= ns << 5;
    return (float)(int32_t)ns * (1.0f / 2147483648.0f);
}

/* ------------------------------------------------------------------ sine --- */
#define SN 1024
static float sn_tab[SN + 1];
static inline float sine(float ph)               /* ph in turns, any value */
{
    float f, x;
    int i;
    ph -= (float)(int)ph;
    if (ph < 0.0f)
        ph += 1.0f;
    x = ph * (float)SN;
    i = (int)x;
    f = x - (float)i;
    return sn_tab[i] + (sn_tab[i + 1] - sn_tab[i]) * f;
}
static float mtof(float n) { return 440.0f * fm_exp2f((n - 69.0f) * (1.0f / 12.0f)); }

/* ----------------------------------------------------------------- harmony --- */
static const int8_t MAJOR[7] = {0, 2, 4, 5, 7, 9, 11};
static const int8_t MIXO[7] = {0, 2, 4, 5, 7, 9, 10};
static const int8_t *scale_of(int mixo) { return mixo ? MIXO : MAJOR; }

/* a scale index (0 = the root, 7 the octave above) to semitones above the root */
static int sidx_semi(int s, int mixo)
{
    int o = s >= 0 ? s / 7 : -((6 - s) / 7);
    return scale_of(mixo)[s - 7 * o] + 12 * o;
}
/* the chord on degree d: its tones as pitch classes (absolute), 3 */
static int chord_pcs(int root, int mixo, int d, int *pcs)
{
    const int8_t *sc = scale_of(mixo);
    int i;
    for (i = 0; i < 3; i++)
        pcs[i] = (root + sc[(d + 2 * i) % 7]) % 12;
    return 3;
}
static int is_in(int pc, const int *pcs, int n)
{
    int i;
    for (i = 0; i < n; i++)
        if (pcs[i] == pc)
            return 1;
    return 0;
}

/* key k (0 = F3, MIDI 53) to the note it plays: a white key the scale's nearest note (ties up); a black key the
 * chord's nearest; then a note a semitone above a chord tone (it would rub) down onto it. Pure: tested. */
int gp_map_key(int k, int octave, int root, int mixo, const int *cp, int nc)
{
    static const uint8_t BLACK[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};   /* by pitch class, C = 0 */
    int note = 53 + k + 12 * octave, pc = note % 12, d, best = note;
    const int8_t *sc = scale_of(mixo);
    if (BLACK[pc]) {                              /* the chord's nearest */
        for (d = 0; d <= 6; d++) {
            if (is_in((pc + d) % 12, cp, nc)) {
                best = note + d;
                break;
            }
            if (is_in((pc + 12 - d) % 12, cp, nc)) {
                best = note - d;
                break;
            }
        }
        return best;
    }
    for (d = 0; d <= 6; d++) {                    /* the scale's nearest, up first */
        int i, up = (pc - root + 12 + d) % 12, dn = (pc - root + 24 - d) % 12, hit = 0;
        for (i = 0; i < 7; i++)
            if (sc[i] == up) {
                best = note + d;
                hit = 1;
                break;
            }
        if (hit)
            break;
        for (i = 0; i < 7; i++)
            if (sc[i] == dn) {
                best = note - d;
                hit = 1;
                break;
            }
        if (hit)
            break;
    }
    if (!is_in(best % 12, cp, nc) && is_in((best + 11) % 12, cp, nc))
        best -= 1;                                /* a semitone above a chord tone: onto it */
    return best;
}

/* -------------------------------------------------------------- the voices --- */
/* two operators: a modulator (with feedback) into a carrier; or a square (polyBLEP) for the beeps */
enum { W_FM, W_SQUARE };
typedef struct {
    uint8_t wave;
    float ratio;                                  /* the modulator's frequency, times the note's */
    float i_peak, i_sus, i_dec;                   /* the index (radians): at the start, held, and how fast it falls (s) */
    float fb;                                     /* the modulator's feedback */
    float att, dec, sus, rel;                     /* seconds; sus 0..1 */
    float vib, vib_rate, vib_delay;               /* vibrato: semitones, Hz, seconds before it starts */
    float level;
} patch_t;

static const patch_t P_LEAD = {W_FM, 1.0f, 3.0f, 1.6f, 0.18f, 0.35f, 0.006f, 0.30f, 0.72f, 0.09f, 0.22f, 5.6f, 0.16f, 0.46f};
static const patch_t P_BASS = {W_FM, 1.0f, 4.0f, 1.8f, 0.10f, 0.55f, 0.003f, 0.25f, 0.55f, 0.06f, 0.0f, 0.0f, 0.0f, 0.30f};
static const patch_t P_STAB = {W_FM, 1.0f, 1.5f, 0.7f, 0.12f, 0.25f, 0.004f, 0.18f, 0.35f, 0.08f, 0.0f, 0.0f, 0.0f, 0.10f};
static const patch_t P_PAD = {W_FM, 2.0f, 0.9f, 0.6f, 0.80f, 0.10f, 0.35f, 1.2f, 0.80f, 0.90f, 0.08f, 4.5f, 0.4f, 0.075f};
static const patch_t P_ARP = {W_FM, 2.0f, 1.8f, 0.2f, 0.08f, 0.0f, 0.002f, 0.18f, 0.0f, 0.12f, 0.0f, 0.0f, 0.0f, 0.11f};
static const patch_t P_SOFT = {W_FM, 1.0f, 1.6f, 0.5f, 0.30f, 0.05f, 0.012f, 0.7f, 0.45f, 0.35f, 0.15f, 5.0f, 0.3f, 0.26f};
static const patch_t P_BEEP = {W_SQUARE, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.002f, 0.05f, 0.9f, 0.04f, 0.0f, 0.0f, 0.0f, 0.22f};
/* her sounds (S_SOUND) */
static const patch_t P_HERS[GP_NSOUNDS] = {
    {W_FM, 1.0f, 3.0f, 0.4f, 0.35f, 0.25f, 0.002f, 1.6f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, 0.42f},     /* PIANO: an FM e-piano */
    {W_FM, 3.0f, 2.2f, 0.15f, 0.25f, 0.0f, 0.001f, 1.9f, 0.0f, 0.8f, 0.0f, 0.0f, 0.0f, 0.36f},     /* BELLS */
    {W_FM, 1.0f, 2.8f, 1.6f, 0.15f, 0.45f, 0.012f, 0.3f, 0.8f, 0.15f, 0.25f, 5.5f, 0.25f, 0.34f},  /* TRUMPET */
    {W_FM, 1.0f, 1.2f, 1.2f, 1.0f, 0.15f, 0.008f, 0.1f, 1.0f, 0.08f, 0.12f, 6.0f, 0.1f, 0.26f},   /* ORGAN */
};

enum { E_OFF, E_ATT, E_DEC, E_REL };
typedef struct {
    const patch_t *p;
    float ph, mph, fbz;                           /* carrier, modulator (turns), the modulator's last */
    float inc, inc_to, glide;                     /* the note's increment, where it glides to, how fast */
    float ie;                                     /* the index's envelope: 1 .. 0 */
    float env, vel;
    uint8_t stage;
    int8_t note;
    int32_t gate;                                 /* samples until it lets go (-1: held until told) */
    float age;                                    /* seconds since the note began (vibrato) */
    float vph;
    float pl, pr;                                 /* pan */
    float k_att, k_dec, k_rel, k_ie;              /* per-sample rates */
} voice_t;

static void v_on(voice_t *v, const patch_t *p, int note, float vel, int32_t gate, float pan, int legato)
{
    float f = mtof((float)note) / GP_SR;
    v->p = p;
    v->note = (int8_t)note;
    v->vel = vel;
    v->gate = gate;
    v->pl = 1.0f - pan;
    v->pr = 1.0f + pan;
    v->k_att = p->att > 0.0f ? 1.0f / (p->att * GP_SR) : 1.0f;
    v->k_dec = p->dec > 0.0f ? 1.0f / (p->dec * GP_SR) : 1.0f;
    v->k_rel = p->rel > 0.0f ? 1.0f / (p->rel * GP_SR) : 1.0f;
    v->k_ie = p->i_dec > 0.0f ? 1.0f / (p->i_dec * GP_SR) : 1.0f;
    if (legato && v->stage != E_OFF && v->stage != E_REL) {   /* a glide into the next note */
        v->inc_to = f;
        v->glide = 0.004f;
        return;
    }
    v->inc = v->inc_to = f;
    v->glide = 0.0f;
    v->ie = 1.0f;
    v->age = 0.0f;
    v->stage = E_ATT;
    if (v->env < 0.0001f) {
        v->ph = v->mph = 0.0f;
        v->fbz = 0.0f;
    }
}
static void v_off(voice_t *v)
{
    if (v->stage != E_OFF)
        v->stage = E_REL;
}

static inline float poly_blep(float t, float dt)
{
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1.0f;
    }
    if (t > 1.0f - dt) {
        t = (t - 1.0f) / dt;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}

/* one voice into the mix, n samples (the vibrato and the glide each block) */
static void v_run(voice_t *v, float *l, float *r, uint32_t n, float gain)
{
    const patch_t *p = v->p;
    uint32_t i;
    float inc, vib = 0.0f, amp;
    if (v->stage == E_OFF || !p)
        return;
    if (v->glide > 0.0f)
        v->inc += (v->inc_to - v->inc) * fm_minf(1.0f, v->glide * (float)n);
    if (p->vib > 0.0f && v->age > p->vib_delay) {
        float depth = fm_minf(1.0f, (v->age - p->vib_delay) * 3.0f) * p->vib;
        v->vph += p->vib_rate * (float)n / GP_SR;
        if (v->vph >= 1.0f)
            v->vph -= 1.0f;
        vib = sine(v->vph) * depth;
    }
    v->age += (float)n / GP_SR;
    inc = v->inc * (vib != 0.0f ? fm_exp2f(vib * (1.0f / 12.0f)) : 1.0f);
    amp = p->level * v->vel * gain;
    for (i = 0; i < n; i++) {
        float s, e;
        switch (v->stage) {                       /* the envelope */
        case E_ATT:
            v->env += v->k_att;
            if (v->env >= 1.0f) {
                v->env = 1.0f;
                v->stage = E_DEC;
            }
            break;
        case E_DEC:
            v->env += (p->sus - v->env) * v->k_dec * 4.0f;
            break;
        case E_REL:
            v->env -= v->env * v->k_rel * 5.0f + 0.000002f;
            if (v->env <= 0.0f) {
                v->env = 0.0f;
                v->stage = E_OFF;
            }
            break;
        }
        if (v->gate > 0 && --v->gate == 0)
            v->stage = E_REL;
        e = v->env;
        if (p->wave == W_SQUARE) {
            float t = v->ph;
            s = (t < 0.5f ? 1.0f : -1.0f) + poly_blep(t, inc) - poly_blep(t + (t < 0.5f ? 0.5f : -0.5f), inc);
            s *= 0.6f;
        } else {
            float idx = p->i_sus + (p->i_peak - p->i_sus) * v->ie, m;
            v->ie -= v->ie * v->k_ie * 4.0f;
            m = sine(v->mph + p->fb * v->fbz * 0.159f);
            v->fbz = m;
            s = sine(v->ph + idx * m * 0.159155f);
            v->mph += inc * p->ratio;
            if (v->mph >= 1.0f)
                v->mph -= (float)(int)v->mph;
        }
        v->ph += inc;
        if (v->ph >= 1.0f)
            v->ph -= 1.0f;
        s *= e * amp;
        l[i] += s * v->pl;
        r[i] += s * v->pr;
    }
}

#define N_CHORD 3
#define N_HERS 6
#define N_ARP 2
static voice_t lead, bass, beep, chord_v[N_CHORD], hers[N_HERS], arp_v[N_ARP];
static int8_t hers_key[N_HERS];                   /* which key each of her voices plays, -1 none */
static uint32_t hers_age[N_HERS];

/* ----------------------------------------------------------------- drums --- */
typedef struct {
    float env, ph, f, f0, f1, fk, dk, tone, nz, lp, bp, hp, lvl;
} drum_t;
enum { D_KICK, D_SNARE, D_HAT, D_TOM, D_CRASH, N_DRUM };
static drum_t dr[N_DRUM];

static void drum_hit(int d, float vel, float pitch)
{
    drum_t *x = &dr[d];
    x->env = vel;
    switch (d) {
    case D_KICK:
        x->f0 = 190.0f, x->f1 = 62.0f, x->fk = 1.0f / (0.03f * GP_SR), x->dk = 1.0f / (0.22f * GP_SR);
        x->lvl = 0.55f;
        x->tone = 1.0f;                            /* the knock: a short burst near 1 kHz */
        gp_kick = 1.0f;
        break;
    case D_SNARE:
        x->f0 = 230.0f, x->f1 = 180.0f, x->fk = 1.0f / (0.02f * GP_SR), x->dk = 1.0f / (0.16f * GP_SR);
        x->lvl = 0.55f;
        gp_snare = 1.0f;
        break;
    case D_HAT:
        x->dk = 1.0f / (0.035f * GP_SR);
        x->lvl = 0.10f;
        break;
    case D_TOM:
        x->f0 = pitch * 1.6f, x->f1 = pitch, x->fk = 1.0f / (0.05f * GP_SR), x->dk = 1.0f / (0.22f * GP_SR);
        x->lvl = 0.6f;
        break;
    case D_CRASH:
        x->dk = 1.0f / (1.1f * GP_SR);
        x->lvl = 0.12f;
        break;
    }
    x->f = x->f0;
}

static void drums_run(float *l, float *r, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        float s = 0.0f, z;
        drum_t *x;
        x = &dr[D_KICK];                          /* a sine falling in pitch, and a click */
        if (x->env > 0.0005f) {
            x->f += (x->f1 - x->f) * x->fk * 3.0f;
            x->ph += x->f / GP_SR;
            if (x->ph >= 1.0f)
                x->ph -= 1.0f;
            s += sine(x->ph) * x->env * x->lvl;
            if (x->tone > 0.001f) {
                z = noise();
                x->bp += (z - x->bp) * 0.15f;
                s += (z - x->bp) * x->tone * 0.25f;
                x->tone *= 0.9965f;               /* ~6 ms */
            }
            x->env -= x->env * x->dk * 4.0f;
        }
        x = &dr[D_SNARE];                         /* a tone and band-passed noise */
        if (x->env > 0.0005f) {
            x->f += (x->f1 - x->f) * x->fk * 3.0f;
            x->ph += x->f / GP_SR;
            if (x->ph >= 1.0f)
                x->ph -= 1.0f;
            z = noise();
            x->lp += (z - x->lp) * 0.35f;         /* ~2.6 kHz: a gentle snare */
            x->bp += (x->lp - x->bp) * 0.08f;
            s += (sine(x->ph) * 0.55f + (x->lp - x->bp) * 1.4f) * x->env * x->lvl;
            x->env -= x->env * x->dk * 4.0f;
        }
        x = &dr[D_HAT];                           /* noise, its lows taken out: soft, not sharp */
        if (x->env > 0.0005f) {
            z = noise();
            x->lp += (z - x->lp) * 0.6f;
            x->hp += (x->lp - x->hp) * 0.25f;
            s += (x->lp - x->hp) * x->env * x->lvl;
            x->env -= x->env * x->dk * 4.0f;
        }
        x = &dr[D_TOM];
        if (x->env > 0.0005f) {
            x->f += (x->f1 - x->f) * x->fk * 3.0f;
            x->ph += x->f / GP_SR;
            if (x->ph >= 1.0f)
                x->ph -= 1.0f;
            s += sine(x->ph) * x->env * x->lvl;
            x->env -= x->env * x->dk * 4.0f;
        }
        x = &dr[D_CRASH];
        if (x->env > 0.0005f) {
            z = noise();
            x->lp += (z - x->lp) * 0.5f;
            x->hp += (x->lp - x->hp) * 0.12f;
            s += (x->lp - x->hp) * x->env * x->lvl;
            x->env -= x->env * x->dk * 4.0f;
        }
        l[i] += s;
        r[i] += s;
    }
}

/* ---------------------------------------------------------------- the tune --- */
#define BAR 16
#define PH_BARS 8
#define PH_N (PH_BARS * BAR)
typedef struct {
    int8_t s[PH_N];                               /* a note's scale index at its start, -128 none */
    uint8_t len[PH_N];                            /* its length, sixteenths */
    uint8_t acc[PH_N];                            /* accented */
} phrase_t;

typedef struct {
    uint8_t root, mixo;
    float bpm;
    int8_t prog_a[PH_BARS], prog_b[PH_BARS], prog_cool[PH_BARS];
    uint8_t bass_a, bass_b, comp_a, comp_b;
    phrase_t mel_a, mel_b, mel_cool;
    int base;                                     /* MIDI note of scale index 0 */
} song_t;
static song_t song;

/* four-bar loops of degrees (0 = I); 6 is bVII in Mixolydian */
static const int8_t PROG_MAJ[][4] = {{0, 4, 5, 3}, {0, 3, 4, 3}, {5, 3, 0, 4}, {0, 5, 3, 4}, {3, 4, 2, 5},
                                     {0, 2, 3, 4}, {1, 4, 0, 5}, {0, 4, 3, 4}, {3, 0, 4, 5}, {0, 3, 5, 4}};
static const int8_t PROG_MIX[][4] = {{0, 6, 3, 0}, {0, 3, 6, 3}, {0, 6, 3, 4}, {3, 6, 0, 0}, {0, 4, 6, 3}};
#define N_PMAJ (int)(sizeof PROG_MAJ / sizeof PROG_MAJ[0])
#define N_PMIX (int)(sizeof PROG_MIX / sizeof PROG_MIX[0])

static void prog_make(int8_t *p, int turnaround)
{
    const int8_t *a = song.mixo ? PROG_MIX[irand(N_PMIX)] : PROG_MAJ[irand(N_PMAJ)];
    int i;
    for (i = 0; i < 8; i++)
        p[i] = a[i & 3];
    if (turnaround)                               /* the last bar leans home: V (or IV in Mixolydian) */
        p[7] = song.mixo ? 6 : 4;
}

/* one beat's rhythm, four sixteenths: bit i an onset on sixteenth i */
static int cell(int busy)
{
    static const uint8_t C[] = {0x1, 0x5, 0x4, 0x9, 0x7, 0xD, 0x0, 0x5, 0x1, 0x5};
    static const uint8_t W_BUSY[] = {2, 5, 2, 2, 1, 1, 1, 3, 1, 2};
    static const uint8_t W_CALM[] = {6, 3, 1, 2, 0, 0, 2, 1, 4, 1};
    const uint8_t *w = busy ? W_BUSY : W_CALM;
    int tot = 0, i, x;
    for (i = 0; i < 10; i++)
        tot += w[i];
    x = irand(tot);
    for (i = 0; i < 10; i++) {
        if (x < w[i])
            return C[i];
        x -= w[i];
    }
    return 1;
}

/* a two-bar rhythm: 32 sixteenths, bit i an onset */
static uint32_t motif_rhythm(int busy)
{
    uint32_t m;
    int b, n, i, tries = 0;
    do {
        m = 0;
        for (b = 0; b < 8; b++) {
            int c = cell(busy);
            if (b == 0)
                c |= 1;                           /* the motif starts on the one */
            if (b == 7 && chance(60))
                c = chance(50) ? 0 : 1;           /* and breathes at its end */
            m |= (uint32_t)c << (4 * b);
        }
        for (n = 0, i = 0; i < 32; i++)
            n += (int)(m >> i & 1u);
    } while ((n < (busy ? 7 : 4) || n > (busy ? 14 : 8)) && ++tries < 20);
    return m;
}

static int chord_tone_near(int s, int deg)        /* the chord's scale index nearest s (scale-index space) */
{
    int d, best = s, bd = 99;
    for (d = -4; d <= 4; d++) {
        int t = s + d, r = ((t - deg) % 7 + 7) % 7;
        if ((r == 0 || r == 2 || r == 4) && (d < 0 ? -d : d) < bd) {
            bd = d < 0 ? -d : d;
            best = t;
        }
    }
    return best;
}
static int clamp_i(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

#define S_LO 0
#define S_HI 10
#define S_MID 5
/* pitches for a two-bar unit at bar b0 of prog, onsets in rhythm; contour: the motif's first pitches to follow
 * (shifted), or 0 for new ones */
static void unit_pitches(phrase_t *ph, int b0, uint32_t rhythm, const int8_t *prog, const int8_t *follow, int shift,
                         int8_t *made, int end_home)
{
    int i, s = S_MID + irand(3) - 1, k = 0, last = -1;
    for (i = 0; i < 32; i++) {
        int at = b0 * BAR + i, deg = prog[b0 + i / 16], strong = (i % 8) == 0;
        if (!(rhythm >> i & 1u))
            continue;
        if (follow) {
            s = follow[k] + shift;
        } else {
            int r = irand(100);
            if (k == 0)
                s = chord_tone_near(s, deg);
            else if (r < 62)
                s += chance(50) ? 1 : -1;
            else if (r < 74)
                ;                                 /* the same note again */
            else
                s += (chance(50) ? 1 : -1) * (2 + irand(2));
            if (s > S_HI - 1)
                s -= 2;
            if (s < S_LO + 1)
                s += 2;
        }
        if (strong)
            s = chord_tone_near(s, deg);
        s = clamp_i(s, S_LO, S_HI);
        made[k++] = (int8_t)s;
        ph->s[at] = (int8_t)s;
        ph->acc[at] = (uint8_t)strong;
        last = at;
    }
    if (end_home && last >= 0) {                  /* the phrase's last note: a home note of its chord */
        int deg = prog[last / BAR];
        ph->s[last] = (int8_t)chord_tone_near(ph->s[last] > S_MID + 2 ? S_MID : ph->s[last], deg);
    }
}

static void phrase_lengths(phrase_t *ph, int legato)
{
    int i, j;
    for (i = 0; i < PH_N; i++) {
        if (ph->s[i] == -128)
            continue;
        for (j = i + 1; j < PH_N && ph->s[j] == -128; j++)
            ;
        j -= i;                                   /* to the next note */
        if (j > 8)
            j = legato ? 12 : 6;
        else if (!legato && j > 1)
            j -= 1;                               /* a little air between notes */
        ph->len[i] = (uint8_t)j;
    }
}

/* an eight-bar phrase in four two-bar units: a motif, its echo, a contrast (or the motif a step up), a cadence */
static void phrase_make(phrase_t *ph, const int8_t *prog, int busy)
{
    int8_t m0[32], m1[32], tmp[32];
    uint32_t r0 = motif_rhythm(busy), r2;
    int i, n0;
    for (i = 0; i < PH_N; i++) {
        ph->s[i] = -128;
        ph->len[i] = 0;
        ph->acc[i] = 0;
    }
    unit_pitches(ph, 0, r0, prog, 0, 0, m0, 0);
    for (n0 = 0, i = 0; i < 32; i++)
        n0 += (int)(r0 >> i & 1u);
    unit_pitches(ph, 2, r0, prog, m0, 0, m1, 0);  /* the motif again, fitted to its chords */
    if (chance(50)) {
        unit_pitches(ph, 4, r0, prog, m0, chance(60) ? 1 : 2, tmp, 0);   /* a sequence: the motif higher */
    } else {
        r2 = motif_rhythm(busy);
        unit_pitches(ph, 4, r2, prog, 0, 0, tmp, 0);
    }
    /* the cadence: the motif's first bar, then one long note */
    r2 = (r0 & 0xFFFFu) | 1u << 16;
    unit_pitches(ph, 6, r2, prog, m0, 0, tmp, 1);
    (void)n0;
    phrase_lengths(ph, !busy);
}

static void song_make(uint32_t n)
{
    static const uint8_t ROOTS[] = {0, 2, 3, 5, 7, 8, 10};   /* C D Eb F G Ab Bb: the tune sits mid-range */
    rs = n * 0x9E3779B9u + 0x7F4A7C15u;           /* murmur3's finalizer: neighbouring races far apart */
    rs ^= rs >> 16;
    rs *= 0x85EBCA6Bu;
    rs ^= rs >> 13;
    rs *= 0xC2B2AE35u;
    rs ^= rs >> 16;
    if (!rs)
        rs = 1u;
    song.root = ROOTS[irand(7)];
    song.mixo = (uint8_t)chance(22);
    song.bpm = (float)(132 + irand(5) * 6);       /* 132 .. 156 */
    song.base = song.root + (song.root <= 4 ? 60 : 48);   /* the tune's index 0: Bb3 .. E4 */
    prog_make(song.prog_a, 1);
    do
        prog_make(song.prog_b, 1);
    while (song.prog_b[0] == song.prog_a[0] && song.prog_b[1] == song.prog_a[1] && chance(80));
    if (song.prog_b[0] == 0)                      /* the B phrase opens away from home */
        song.prog_b[0] = song.mixo ? 3 : (chance(50) ? 3 : 5);
    {
        static const int8_t COOL[][4] = {{0, 5, 3, 4}, {0, 3, 0, 4}, {3, 4, 0, 0}, {0, 2, 3, 4}};
        const int8_t *c = COOL[irand(4)];
        int i;
        for (i = 0; i < 8; i++)
            song.prog_cool[i] = c[i / 2];         /* two bars a chord */
        if (song.mixo)
            for (i = 0; i < 8; i++)
                if (song.prog_cool[i] == 2)
                    song.prog_cool[i] = 6;
    }
    song.bass_a = (uint8_t)irand(4);
    song.bass_b = (uint8_t)irand(4);
    song.comp_a = (uint8_t)irand(2);
    song.comp_b = (uint8_t)(1 - song.comp_a);
    phrase_make(&song.mel_a, song.prog_a, 1);
    phrase_make(&song.mel_b, song.prog_b, 1);
    phrase_make(&song.mel_cool, song.prog_cool, 0);
}

/* --------------------------------------------------------------- the race --- */
/* the race's plan: segments of bars */
enum { G_GRID, G_INTRO, G_A, G_B, G_CALL, G_FINISH, G_COOL };
typedef struct {
    uint8_t kind, bars, lap, intensity;           /* intensity: 0 lap 1, 1 lap 2 (arpeggio), 2 the final lap */
} seg_t;
static const seg_t PLAN[] = {
    {G_GRID, 3, 1, 0},                              /* READY, then 3 2 1 GO, two beats each */
    {G_INTRO, 4, 1, 0}, {G_A, 8, 1, 0}, {G_B, 8, 1, 0},
    {G_A, 8, 2, 1}, {G_B, 8, 2, 1},
    {G_CALL, 1, 3, 2}, {G_A, 8, 3, 2}, {G_B, 8, 3, 2}, {G_A, 8, 3, 2},
    {G_FINISH, 4, 3, 2},
    {G_COOL, 8, 3, 0},
};
#define N_SEG (int)(sizeof PLAN / sizeof PLAN[0])

static int seg, seg_bar, step;                    /* where we are */
static float step_len, step_left;                 /* samples */
static float race_pos;
static int transpose;                             /* the final lap: a semitone up */
static float tempo_mul = 1.0f;
static int duck_left;                             /* samples the tune keeps back for her */
static int chord_now[3], chord_deg;
static int pending_race = -1;

static float speed_of(void) { return fm_exp2f((float)(set_v[S_SPEED] - 5) * 0.06f); }   /* 0.81 .. 1.23 */
static void tempo_set(void)
{
    const seg_t *g = &PLAN[seg];
    float bpm = song.bpm * tempo_mul * speed_of();
    if (g->kind == G_COOL)
        bpm = song.bpm * 0.68f * speed_of();
    if (bpm < 60.0f)
        bpm = 60.0f;
    gp_bpm = bpm;
    step_len = GP_SR * 60.0f / (bpm * 4.0f);
}

static int degree_now(void)
{
    const seg_t *g = &PLAN[seg];
    switch (g->kind) {
    case G_A:
        return song.prog_a[seg_bar];
    case G_B:
        return song.prog_b[seg_bar];
    case G_INTRO:
        return song.prog_a[seg_bar & 3];
    case G_CALL:
        return song.mixo ? 6 : 4;
    case G_FINISH: {
        static const int8_t F[4] = {3, 4, 0, 0};
        return F[seg_bar & 3];
    }
    case G_COOL:
        return song.prog_cool[seg_bar];
    }
    return 0;
}

static int root_now(void) { return (song.root + transpose) % 12; }
static int note_of(int s) { return song.base + transpose + sidx_semi(s, song.mixo); }

static void chord_update(void)
{
    int k, oct = set_v[S_OCTAVE];
    uint32_t keys = 0;
    chord_deg = degree_now();
    chord_pcs(root_now(), song.mixo, chord_deg, chord_now);
    gp_chord_root = (uint8_t)chord_now[0];
    gp_key_root = (uint8_t)root_now();
    for (k = 0; k < GP_NKEYS; k++)
        if (is_in((53 + k + 12 * oct) % 12, chord_now, 3))
            keys |= 1u << k;
    gp_chord_keys = keys;
}

static void race_start(uint32_t n)
{
    int i;
    gp_race_no = n;
    song_make(n);
    seg = 0;
    seg_bar = 0;
    step = 0;
    race_pos = 0.0f;
    transpose = 0;
    tempo_mul = 1.0f;
    gp_mixo = song.mixo;
    tempo_set();
    step_left = 0.0f;                             /* the first sixteenth now */
    v_off(&lead);
    for (i = 0; i < N_CHORD; i++)
        v_off(&chord_v[i]);
    chord_update();
}

/* ----- the parts, each sixteenth */
static const int8_t BASS_PAT[4][16] = {
    /* 0 root, 12 its octave, 7 its fifth, -1 rest */
    {0, -1, 12, -1, 0, -1, 12, -1, 0, -1, 12, -1, 0, -1, 12, -1},
    {0, -1, 0, -1, 0, -1, 0, -1, 0, -1, 0, -1, 0, -1, 7, -1},
    {0, -1, -1, 0, -1, -1, 0, -1, 0, -1, -1, 0, -1, -1, 12, -1},
    {0, -1, -1, -1, 7, -1, -1, 0, 0, -1, -1, -1, 7, -1, 12, -1},
};

static void play_bass(int pat, int st, float vel)
{
    int iv = BASS_PAT[pat & 3][st], n;
    int8_t len = 1;
    if (iv < 0)
        return;
    while (st + len < 16 && BASS_PAT[pat & 3][st + len] < 0)
        len++;
    n = 36 + (chord_now[0] + 12 - 0) % 12 + iv;   /* C2 .. B2: its overtones carry on a small speaker */
    if (n < 40)
        n += 12;
    v_on(&bass, &P_BASS, n, vel, (int32_t)(step_len * (float)len * 0.8f), 0.0f, 0);
}

static void play_chord(const patch_t *p, int len, float vel)
{
    int i, n[3];
    for (i = 0; i < 3; i++) {                     /* close voicing from G3 up: E3 .. E4 */
        n[i] = 52 + ((chord_now[i] - 4 + 12) % 12);
        if (i && n[i] <= n[i - 1])
            n[i] += 12;
        if (n[i] > 66)
            n[i] -= 12;
        v_on(&chord_v[i], p, n[i], vel, (int32_t)(step_len * (float)len * 0.9f), (float)(i - 1) * 0.35f, 0);
    }
}

static void play_comp(int pat, int st)
{
    if (pat == 0) {                               /* the off-beats */
        if ((st & 3) == 2)
            play_chord(&P_STAB, 1, 0.9f);
    } else {                                      /* a push: 1, the "and" of 2, 3 ... */
        if (st == 0 || st == 6 || st == 8)
            play_chord(&P_STAB, st == 6 ? 2 : 3, 0.85f);
        if (st == 14)
            play_chord(&P_STAB, 2, 0.7f);
    }
}

static void play_lead_at(const phrase_t *ph, int at, const patch_t *p, float vel_mul)
{
    int s = ph->s[at], n, rel;
    float duck = duck_left > 0 ? 0.55f : 1.0f;
    if (s == -128)
        return;
    n = note_of(s);
    rel = s - S_MID;
    gp_lead_rel = (int8_t)(rel < -8 ? -8 : rel > 8 ? 8 : rel);
    gp_lead_note = (int8_t)n;
    gp_lead_glow = 1.0f;
    v_on(&lead, p, n, (ph->acc[at] ? 1.0f : 0.84f) * vel_mul * duck * (0.5f + 0.1f * (float)set_v[S_TUNE]),
         (int32_t)(step_len * (float)ph->len[at] - 30.0f), 0.0f, ph->len[at] <= 1);
}

static void play_arp(int st)
{
    static uint8_t which;
    int i = st & 3, n, k = (st >> 2) & 1;
    static const int8_t ORDER[4] = {0, 1, 2, 1};
    n = 64 + ((chord_now[ORDER[i]] - 4 + 12) % 12) + (i == 3 && k ? 12 : 0);   /* E4 .. E5 */
    v_on(&arp_v[which], &P_ARP, n, (st & 3) == 0 ? 1.0f : 0.7f, (int32_t)(step_len * 0.9f), which ? 0.45f : -0.45f, 0);
    which ^= 1u;
}

static void drums_rock(int st, int final, int fill)
{
    if (fill && st >= 8) {                        /* the phrase's last half-bar: a fill down the toms */
        static const float TOM[8] = {196.0f, 0, 175.0f, 0, 147.0f, 147.0f, 110.0f, 110.0f};
        if (st >= 12 || (st & 1) == 0) {
            if (TOM[st - 8] > 0.0f)
                drum_hit(D_TOM, st >= 12 ? 0.9f : 0.75f, TOM[st - 8]);
            else
                drum_hit(D_SNARE, 0.7f, 0);
        }
        if (st == 8)
            drum_hit(D_KICK, 0.9f, 0);
        return;
    }
    if (final ? (st & 3) == 0 : (st == 0 || st == 8 || st == 10))
        drum_hit(D_KICK, st == 0 ? 1.0f : 0.85f, 0);
    if (st == 4 || st == 12)
        drum_hit(D_SNARE, 1.0f, 0);
    if (final ? 1 : (st & 1) == 0)
        drum_hit(D_HAT, (st & 3) == 2 ? 1.0f : 0.6f, 0);
}

static void beep_at(int n, float secs)
{
    v_on(&beep, &P_BEEP, n, 1.0f, (int32_t)(secs * GP_SR), 0.0f, 0);
}

/* the bar starts: the chord, the countdown, the stage */
static void bar_start(void)
{
    const seg_t *g = &PLAN[seg];
    chord_update();
    gp_lap = g->lap;
    switch (g->kind) {
    case G_GRID:
        gp_state = ST_GRID;
        break;
    case G_CALL:
        gp_state = ST_CALL;
        break;
    case G_FINISH:
        gp_state = ST_FINISH;
        break;
    case G_COOL:
        gp_state = ST_COOL;
        break;
    default:
        gp_state = ST_LAP;
    }
    if (seg_bar == 0 && (g->kind == G_INTRO || (g->kind == G_A && g->intensity > 0 && PLAN[seg - 1].kind != G_A)))
        drum_hit(D_CRASH, 1.0f, 0);
}

static void tick(void)
{
    const seg_t *g = &PLAN[seg];
    int st = step, at = seg_bar * BAR + step, phrase_end = seg_bar == g->bars - 1;
    if (st == 0)
        bar_start();
    gp_step = (uint8_t)st;
    switch (g->kind) {
    case G_GRID:                                  /* READY a bar; then 3, 2, 1: low beeps; GO: a high one */
        if (seg_bar == 0) {
            gp_count = 4;
        } else if ((st & 7) == 0) {
            int c = 3 - ((seg_bar - 1) * 2 + (st >> 3));
            gp_count = (uint8_t)c;
            if (c > 0)
                beep_at(69, 0.22f);               /* A4 */
            else
                beep_at(81, 0.7f);                /* A5 */
        }
        break;
    case G_INTRO:
        gp_count = st < 8 && seg_bar == 0 ? 0 : 255;   /* GO stays a moment */
        drums_rock(st, 0, 0);
        play_bass(song.bass_a, st, 0.95f);
        if (seg_bar >= 2)
            play_comp(song.comp_a, st);
        break;
    case G_A:
    case G_B: {
        const phrase_t *ph = g->kind == G_A ? &song.mel_a : &song.mel_b;
        int fill = phrase_end && (g->kind == G_B || g->intensity == 2);
        drums_rock(st, g->intensity == 2, fill);
        play_bass(g->kind == G_A ? song.bass_a : song.bass_b, st, 1.0f);
        play_comp(g->kind == G_A ? song.comp_a : song.comp_b, st);
        if (g->intensity >= 1 && !(fill && st >= 8))
            play_arp(st);
        play_lead_at(ph, at, &P_LEAD, 1.0f);
        break;
    }
    case G_CALL: {                                /* "final lap!": a rising call on the leading chord, a snare roll */
        int s = (st / 2) * 2;
        if ((st & 1) == 0) {
            int n = song.base + sidx_semi(4 + (st >> 1), song.mixo);   /* up the scale from the fifth */
            gp_lead_note = (int8_t)n;
            gp_lead_rel = (int8_t)(st >> 2);
            gp_lead_glow = 1.0f;
            v_on(&lead, &P_LEAD, n, 0.9f, (int32_t)(step_len * 1.7f), 0.0f, 0);
        }
        drum_hit(D_SNARE, 0.35f + 0.04f * (float)st, 0);
        if (st == 0 || st == 8)
            play_chord(&P_STAB, 6, 0.8f);
        if (st == 0)
            play_bass(1, 0, 1.0f);
        if (st == 15) {                           /* the lift: faster, a semitone higher */
            tempo_mul = 1.08f;
            transpose = 1;
        }
        (void)s;
        break;
    }
    case G_FINISH: {                              /* the fanfare: up the chords, a long home note */
        if (seg_bar < 2) {
            if ((st & 3) == 0 || (seg_bar == 1 && (st & 1) == 0)) {
                int k = seg_bar == 0 ? st >> 2 : st >> 1, s = chord_deg + 2 * (k % 3) + 7 * (k / 3);
                s = clamp_i(s, S_LO, S_HI);
                gp_lead_note = (int8_t)note_of(s);
                gp_lead_rel = (int8_t)clamp_i(s - S_MID, -8, 8);
                gp_lead_glow = 1.0f;
                v_on(&lead, &P_LEAD, note_of(s), 1.0f, (int32_t)(step_len * (seg_bar ? 1.7f : 3.5f)), 0.0f, 0);
            }
            drums_rock(st, 1, 0);
            play_bass(1, st, 1.0f);
            if ((st & 3) == 0)
                play_chord(&P_STAB, 3, 0.9f);
        } else if (seg_bar == 2 && st == 0) {
            gp_lead_note = (int8_t)note_of(7);
            gp_lead_rel = 2;
            gp_lead_glow = 1.0f;
            v_on(&lead, &P_LEAD, note_of(7), 1.0f, (int32_t)(step_len * 28.0f), 0.0f, 0);
            play_chord(&P_PAD, 30, 1.2f);
            v_on(&bass, &P_BASS, 36 + root_now(), 1.0f, (int32_t)(step_len * 28.0f), 0.0f, 0);
            drum_hit(D_CRASH, 1.0f, 0);
            drum_hit(D_KICK, 1.0f, 0);
        } else if (seg_bar == 2 && st >= 8) {
            drum_hit(D_SNARE, 0.25f + 0.05f * (float)(st - 8), 0);
        } else if (seg_bar == 3 && st == 0) {
            drum_hit(D_KICK, 1.0f, 0);
            drum_hit(D_CRASH, 1.0f, 0);
            play_chord(&P_STAB, 4, 1.0f);
        }
        break;
    }
    case G_COOL:                                  /* the results: slow and gentle */
        gp_count = 255;
        if (st == 0 && (seg_bar & 1) == 0)
            play_chord(&P_PAD, 32, 1.0f);
        if (st == 0 || st == 8)
            v_on(&bass, &P_BASS, 36 + chord_now[0] + (chord_now[0] < 4 ? 12 : 0), 0.7f, (int32_t)(step_len * 7.0f), 0.0f, 0);
        if ((st & 3) == 2)
            drum_hit(D_HAT, 0.5f, 0);
        if (st == 8)
            drum_hit(D_SNARE, 0.35f, 0);
        if (st == 0)
            drum_hit(D_KICK, 0.6f, 0);
        play_lead_at(&song.mel_cool, at, &P_SOFT, 0.9f);
        break;
    }
    /* on to the next sixteenth */
    gp_steps++;
    if (++step >= BAR) {
        step = 0;
        if (++seg_bar >= g->bars) {
            seg_bar = 0;
            if (++seg >= N_SEG) {                 /* the race is over: the next one */
                race_start(gp_race_no + 1u);
                return;
            }
        }
        tempo_set();
    }
}

/* ------------------------------------------------------------------- echo --- */
#define ECHO_N 13230                              /* 300 ms */
static int16_t echo_l[ECHO_N] GP_POOL, echo_r[ECHO_N] GP_POOL;
static int echo_w;
static float echo_lpl, echo_lpr;
static inline int16_t s16(float x)
{
    x *= 16384.0f;
    return (int16_t)(x > 32767.0f ? 32767.0f : x < -32768.0f ? -32768.0f : x);
}

/* --------------------------------------------------------------- the end --- */
static float comp_env, comp_g = 1.0f, out_lp1l, out_lp1r, out_lp2l, out_lp2r, gain_now, hp1l, hp1r, hp2l, hp2r;

/* her keys */
static void key_press(int k, int on)
{
    int i, slot = -1;
    uint32_t oldest = 0xFFFFFFFFu;
    if (k < 0 || k >= GP_NKEYS)
        return;
    if (!on) {
        for (i = 0; i < N_HERS; i++)
            if (hers_key[i] == k) {
                v_off(&hers[i]);
                hers_key[i] = -1;
            }
        return;
    }
    for (i = 0; i < N_HERS; i++) {                /* a free voice, else the oldest */
        if (hers_key[i] < 0 && hers[i].stage == E_OFF) {
            slot = i;
            break;
        }
        if (hers_age[i] < oldest) {
            oldest = hers_age[i];
            slot = i;
        }
    }
    {
        int n = gp_map_key(k, set_v[S_OCTAVE], root_now(), song.mixo, chord_now, 3);
        v_on(&hers[slot], &P_HERS[set_v[S_SOUND] % GP_NSOUNDS], n, 1.0f, -1, (float)(k - 13) * 0.03f, 0);
    }
    hers_key[slot] = (int8_t)k;
    hers_age[slot] = gp_steps * 64u + (uint32_t)k;
    gp_key_glow[k] = 1.0f;
    duck_left = (int)(GP_SR * 2.5f);
}

static void quiet(void)
{
    int i;
    lead.stage = bass.stage = beep.stage = E_OFF;
    lead.env = bass.env = beep.env = 0.0f;
    for (i = 0; i < N_CHORD; i++)
        chord_v[i].stage = E_OFF, chord_v[i].env = 0.0f;
    for (i = 0; i < N_ARP; i++)
        arp_v[i].stage = E_OFF, arp_v[i].env = 0.0f;
    for (i = 0; i < N_HERS; i++)
        hers[i].stage = E_OFF, hers[i].env = 0.0f, hers_key[i] = -1;
    for (i = 0; i < N_DRUM; i++)
        dr[i].env = 0.0f;
}

static void commands(void)
{
    while (q_r != q_w) {
        uint32_t r = q_r % QN, c = q_cmd[r];
        int a = q_a[r], b = q_b[r];
        BARRIER();
        q_r = q_r + 1u;
        switch (c) {
        case C_SET:
            if (a >= 0 && a < GP_NSETTINGS) {
                set_v[a] = b;
                if (a == S_SPEED)
                    tempo_set();
                if (a == S_OCTAVE)
                    chord_update();
            }
            break;
        case C_PLAY:
            gp_playing = (uint8_t)(a != 0);
            if (!a) {
                v_off(&lead);
                v_off(&bass);
                for (r = 0; r < N_CHORD; r++)
                    v_off(&chord_v[r]);
            }
            break;
        case C_RACE:
            pending_race = a;
            break;
        case C_KEY:
            key_press(a, b);
            break;
        case C_PANIC:
            quiet();
            break;
        }
    }
}

void gp_init(void)
{
    int i;
    for (i = 0; i <= SN; i++)
        sn_tab[i] = fm_sinf((float)i * (6.2831853f / (float)SN));
    for (i = 0; i < ECHO_N; i++)
        echo_l[i] = echo_r[i] = 0;
    for (i = 0; i < N_HERS; i++)
        hers_key[i] = -1;
    quiet();
    race_start(1);
    gp_playing = 0;                               /* the screen starts it, after the dedication */
}

#define BLK 256
void gp_render(int32_t *out, uint32_t n, uint32_t gain_q12)
{
    static float bl[BLK], br[BLK];
    uint32_t done = 0, i;
    commands();
    if (pending_race >= 0) {
        quiet();
        race_start((uint32_t)pending_race);
        pending_race = -1;
    }
    while (done < n) {
        uint32_t m = n - done, k;
        float tune_gain;
        if (m > BLK)
            m = BLK;
        /* the sequencer: sixteenths that fall in this chunk start it, splitting it at each one */
        if (gp_playing) {
            if (step_left <= 0.0f) {
                tick();
                step_left += step_len;
            }
            if ((float)m > step_left)
                m = (uint32_t)step_left + 1u;
            if (m > n - done)
                m = n - done;
            step_left -= (float)m;
            race_pos += (float)m / step_len;
        }
        gp_pos = race_pos;
        for (k = 0; k < m; k++)
            bl[k] = br[k] = 0.0f;
        tune_gain = 1.0f;
        v_run(&lead, bl, br, m, tune_gain);
        v_run(&bass, bl, br, m, 1.0f);
        v_run(&beep, bl, br, m, 1.0f);
        for (k = 0; k < N_CHORD; k++)
            v_run(&chord_v[k], bl, br, m, 1.0f);
        for (k = 0; k < N_ARP; k++)
            v_run(&arp_v[k], bl, br, m, 1.0f);
        drums_run(bl, br, m);
        for (k = 0; k < N_HERS; k++)
            v_run(&hers[k], bl, br, m, 1.0f);
        /* echo, a 16-bit console's kind: 3 sixteenths (at most 300 ms), darker each time round */
        {
            int d = (int)(step_len * 3.0f), dr2;
            float fbk = 0.32f, mix = 0.04f * (float)set_v[S_ECHO];
            if (d >= ECHO_N - 1)
                d = ECHO_N - 2;
            if (d < 2000)
                d = 2000;
            dr2 = d * 2 / 3;
            for (k = 0; k < m; k++) {
                int rl = echo_w - d, rr = echo_w - dr2;
                float el, er, in = (bl[k] + br[k]) * 0.5f;
                if (rl < 0)
                    rl += ECHO_N;
                if (rr < 0)
                    rr += ECHO_N;
                el = (float)echo_l[rl] * (1.0f / 16384.0f);
                er = (float)echo_r[rr] * (1.0f / 16384.0f);
                echo_lpl += (el - echo_lpl) * 0.35f;
                echo_lpr += (er - echo_lpr) * 0.35f;
                echo_l[echo_w] = s16(in + echo_lpr * fbk);
                echo_r[echo_w] = s16(in + echo_lpl * fbk);
                if (++echo_w >= ECHO_N)
                    echo_w = 0;
                bl[k] += echo_lpl * mix;
                br[k] += echo_lpr * mix;
            }
        }
        /* the end: a gentle top (no hiss for ears that hear it as noise), a compressor, a soft limit */
        {
            float boost = 0.1f * (float)set_v[S_BOOST];
            float thr = 0.5f - 0.3f * boost;      /* 0.5 .. 0.2 */
            float makeup = 1.0f + 1.6f * boost;
            float g = (float)gain_q12 * (1.0f / 4096.0f) * 8200000.0f;
            for (k = 0; k < m; k++) {
                float l = bl[k], r = br[k], a, lv;
                out_lp1l += (l - out_lp1l) * 0.65f;   /* ~7 kHz, twice */
                out_lp1r += (r - out_lp1r) * 0.65f;
                out_lp2l += (out_lp1l - out_lp2l) * 0.65f;
                out_lp2r += (out_lp1r - out_lp2r) * 0.65f;
                hp1l += (out_lp2l - hp1l) * 0.0145f;   /* ~100 Hz high-pass, twice */
                hp1r += (out_lp2r - hp1r) * 0.0145f;
                hp2l += (out_lp2l - hp1l - hp2l) * 0.0145f;
                hp2r += (out_lp2r - hp1r - hp2r) * 0.0145f;
                l = out_lp2l - hp1l - hp2l;
                r = out_lp2r - hp1r - hp2r;
                a = fm_maxf(fm_fabsf(l), fm_fabsf(r));
                comp_env += (a - comp_env) * (a > comp_env ? 0.01f : 0.00012f);
                if ((k & 15u) == 0) {
                    float want = comp_env > thr ? fm_powf(thr / comp_env, 0.7f) : 1.0f;
                    comp_g += (want - comp_g) * 0.3f;
                }
                gain_now += (g - gain_now) * 0.004f;
                lv = comp_g * makeup;
                l = fm_tanhf(l * lv * 1.1f) * 0.92f;
                r = fm_tanhf(r * lv * 1.1f) * 0.92f;
                out[2 * (done + k)] = (int32_t)(l * gain_now);
                out[2 * (done + k) + 1] = (int32_t)(r * gain_now);
            }
        }
        if (duck_left > 0)
            duck_left -= (int)m;
        /* the screen's glows fade */
        {
            float f = fm_exp2f(-(float)m / (0.18f * GP_SR));
            gp_kick *= f;
            gp_snare *= f;
            gp_lead_glow *= f;
            f = fm_exp2f(-(float)m / (0.5f * GP_SR));
            for (i = 0; i < GP_NKEYS; i++)
                gp_key_glow[i] *= f;
        }
        done += m;
    }
}

#ifdef GP_DUMP
#include <stdio.h>
/* the tune as text (tests): each bar's chord, then its notes on the sixteenths */
void gp_dump(uint32_t n);
void gp_dump(uint32_t n)
{
    static const char *const NN[12] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
    static const char *const RN[7] = {"I", "ii", "iii", "IV", "V", "vi", "vii"};
    const phrase_t *ph[3] = {&song.mel_a, &song.mel_b, &song.mel_cool};
    const int8_t *pr[3] = {song.prog_a, song.prog_b, song.prog_cool};
    int p, b, i;
    song_make(n);
    printf("race %u: %s%s, %.0f bpm\n", n, NN[song.root], song.mixo ? " mixolydian" : " major", (double)song.bpm);
    for (p = 0; p < 3; p++) {
        printf("%s\n", p == 0 ? "phrase A" : p == 1 ? "phrase B" : "cool-down");
        for (b = 0; b < 8; b++) {
            printf("  %-4s|", song.mixo && pr[p][b] == 6 ? "bVII" : RN[pr[p][b]]);
            for (i = 0; i < 16; i++) {
                int s = ph[p]->s[b * 16 + i];
                if (s == -128)
                    printf(" .  ");
                else {
                    int m = song.base + sidx_semi(s, song.mixo);
                    printf("%-3s%d", NN[m % 12], m / 12 - 1);
                }
            }
            printf("\n");
        }
    }
}
#endif
