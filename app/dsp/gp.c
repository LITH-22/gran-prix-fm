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
const char *const GP_STYLE_NAME[GP_NSTYLES] = {"CLASSIC", "NIGHT CITY", "BEACH", "MOUNTAIN", "SNOW", "SPACE",
                                                   "DESERT"};

/* ------------------------------------------------------------ commands --- */
enum { C_SET, C_PLAY, C_RACE, C_KEY, C_PANIC, C_SKIP };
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
void gp_race(uint32_t n) { post(C_RACE, (int)n, -1); }
void gp_race_style(uint32_t n, int style) { post(C_RACE, (int)n, style); }
void gp_skip(void) { post(C_SKIP, 0, 0); }
void gp_key(int k, int on) { post(C_KEY, k, on); }
void gp_panic(void) { post(C_PANIC, 0, 0); }

/* ----------------------------------------------------------------- UI state --- */
volatile uint8_t gp_playing, gp_state, gp_lap, gp_laps, gp_style, gp_mode, gp_count = 255, gp_scale;
volatile uint32_t gp_race_no, gp_steps, gp_chord_keys;
volatile float gp_pos, gp_bpm, gp_kick, gp_snare, gp_lead_glow;
volatile uint8_t gp_step, gp_chord_root, gp_key_root;
volatile int8_t gp_lead_note = -1, gp_lead_rel;
volatile float gp_key_glow[GP_NKEYS];

static int set_v[GP_NSETTINGS] = {0, 0, 6, 4, 8, 0, 0, GP_RACE, 0, 0, 1, 1, 0};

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
static const int8_t SCALES[GP_NSCALES][7] = {
    {0, 2, 4, 5, 7, 9, 11},                       /* major */
    {0, 2, 4, 5, 7, 9, 10},                       /* Mixolydian */
    {0, 2, 3, 5, 7, 8, 10},                       /* natural minor (Aeolian) */
    {0, 1, 4, 5, 7, 8, 10},                       /* Phrygian dominant: the desert's */
};
static const int8_t *scale_of(int sc) { return SCALES[(unsigned)sc < GP_NSCALES ? sc : 0]; }

/* a scale index (0 = the root, 7 the octave above) to semitones above the root */
static int sidx_semi(int s, int sc)
{
    int o = s >= 0 ? s / 7 : -((6 - s) / 7);
    return scale_of(sc)[s - 7 * o] + 12 * o;
}
/* the chord on degree d: its tones as pitch classes (absolute), 3 */
static int chord_pcs(int root, int scale, int d, int *pcs)
{
    const int8_t *sc = scale_of(scale);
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
int gp_map_key(int k, int octave, int root, int scale, const int *cp, int nc)
{
    static const uint8_t BLACK[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};   /* by pitch class, C = 0 */
    int note = 53 + k + 12 * octave, pc = note % 12, d, best = note;
    const int8_t *sc = scale_of(scale);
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
/* NIGHT CITY's: a held, reedy lead with a slow vibrato, a punchy bass, a wide pad, a soft arpeggio */
static const patch_t P_NLEAD = {W_FM, 1.0f, 2.6f, 2.0f, 0.25f, 0.55f, 0.012f, 0.4f, 0.8f, 0.22f, 0.18f, 5.2f, 0.25f, 0.40f};
static const patch_t P_NBASS = {W_FM, 1.0f, 3.2f, 2.0f, 0.08f, 0.45f, 0.003f, 0.18f, 0.6f, 0.05f, 0.0f, 0.0f, 0.0f, 0.30f};
static const patch_t P_NPAD = {W_FM, 1.0f, 1.3f, 1.0f, 1.0f, 0.35f, 0.25f, 1.0f, 0.85f, 0.7f, 0.07f, 4.0f, 0.3f, 0.07f};
static const patch_t P_NARP = {W_FM, 1.0f, 2.2f, 0.6f, 0.06f, 0.3f, 0.002f, 0.14f, 0.0f, 0.1f, 0.0f, 0.0f, 0.0f, 0.10f};
/* BEACH's: a steel drum for the tune, a marimba for the chords, a round bass */
static const patch_t P_STEEL = {W_FM, 2.0f, 2.6f, 0.5f, 0.12f, 0.0f, 0.003f, 0.55f, 0.22f, 0.3f, 0.0f, 0.0f, 0.0f, 0.48f};
static const patch_t P_MARIMBA = {W_FM, 4.0f, 1.4f, 0.0f, 0.04f, 0.0f, 0.002f, 0.22f, 0.0f, 0.12f, 0.0f, 0.0f, 0.0f, 0.13f};
static const patch_t P_BBASS = {W_FM, 1.0f, 1.8f, 0.6f, 0.12f, 0.1f, 0.004f, 0.35f, 0.45f, 0.08f, 0.0f, 0.0f, 0.0f, 0.32f};
/* MOUNTAIN's: a gritty lead (high feedback), chugging chords */
static const patch_t P_GRIT = {W_FM, 1.0f, 4.2f, 2.8f, 0.20f, 0.9f, 0.004f, 0.3f, 0.75f, 0.1f, 0.25f, 5.8f, 0.2f, 0.40f};
static const patch_t P_CHUG = {W_FM, 1.0f, 2.6f, 1.0f, 0.05f, 0.7f, 0.002f, 0.07f, 0.15f, 0.04f, 0.0f, 0.0f, 0.0f, 0.10f};
/* SNOW's: a glockenspiel for the tune */
static const patch_t P_GLOCK = {W_FM, 3.5f, 2.0f, 0.1f, 0.12f, 0.0f, 0.001f, 0.9f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, 0.46f};
/* SPACE's: a slow, soft lead with a long tail, a bell arpeggio */
static const patch_t P_SLEAD = {W_FM, 1.0f, 2.2f, 0.9f, 0.5f, 0.15f, 0.03f, 1.4f, 0.6f, 1.0f, 0.14f, 4.6f, 0.45f, 0.40f};
static const patch_t P_SARP = {W_FM, 3.0f, 1.6f, 0.3f, 0.10f, 0.0f, 0.002f, 0.35f, 0.0f, 0.3f, 0.0f, 0.0f, 0.0f, 0.09f};
/* DESERT's: a plucked lute for the tune, plucked chords */
static const patch_t P_OUD = {W_FM, 1.0f, 3.6f, 0.5f, 0.07f, 0.35f, 0.002f, 0.45f, 0.12f, 0.18f, 0.16f, 6.0f, 0.25f, 0.46f};
static const patch_t P_PLUCK = {W_FM, 1.0f, 2.2f, 0.3f, 0.05f, 0.25f, 0.002f, 0.18f, 0.0f, 0.1f, 0.0f, 0.0f, 0.0f, 0.11f};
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
enum { D_KICK, D_SNARE, D_HAT, D_TOM, D_CRASH, D_RIM, N_DRUM };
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
    case D_RIM:                                   /* a woodblock: a short knock, not a click */
        x->f0 = 1100.0f, x->f1 = 760.0f, x->fk = 1.0f / (0.006f * GP_SR), x->dk = 1.0f / (0.05f * GP_SR);
        x->lvl = 0.30f;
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
        x = &dr[D_RIM];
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
    uint8_t root, scale, style, alt;              /* alt: the style's other scale */
    float bpm;
    int8_t prog_a[PH_BARS], prog_b[PH_BARS], prog_cool[PH_BARS];
    uint8_t bass_a, bass_b, comp_a, comp_b;
    phrase_t mel_a, mel_b, mel_cool;
    int base;                                     /* MIDI note of scale index 0 */
} song_t;
static song_t song;

/* four-bar loops of degrees (0 = I); 6 is bVII in Mixolydian, VII in minor; in Phrygian dominant 1 is bII, 6 bvii */
static const int8_t PROG_MAJ[][4] = {{0, 4, 5, 3}, {0, 3, 4, 3}, {5, 3, 0, 4}, {0, 5, 3, 4}, {3, 4, 2, 5},
                                     {0, 2, 3, 4}, {1, 4, 0, 5}, {0, 4, 3, 4}, {3, 0, 4, 5}, {0, 3, 5, 4}};
static const int8_t PROG_MIX[][4] = {{0, 6, 3, 0}, {0, 3, 6, 3}, {0, 6, 3, 4}, {3, 6, 0, 0}, {0, 4, 6, 3}};
static const int8_t PROG_MIN[][4] = {{0, 5, 2, 6}, {0, 6, 5, 6}, {5, 6, 0, 0}, {0, 3, 5, 6},
                                     {0, 5, 3, 4}, {0, 2, 6, 3}, {5, 2, 6, 0}, {0, 3, 6, 2}};
static const int8_t PROG_BEACH[][4] = {{0, 3, 4, 3}, {0, 5, 1, 4}, {0, 0, 3, 4}, {3, 4, 0, 5},
                                       {0, 3, 0, 4}, {0, 1, 4, 0}, {0, 4, 0, 3}};
static const int8_t PROG_DESERT[][4] = {{0, 1, 0, 1}, {0, 1, 6, 0}, {3, 1, 0, 0}, {0, 6, 1, 0},
                                        {3, 6, 1, 0}, {0, 3, 1, 0}};
#define NPROG(a) (uint8_t)(sizeof a / sizeof a[0])

/* the bass's bars: 0 the root, 12 its octave, 7 its fifth, -1 rest */
static const int8_t BASS_ROCK[4][16] = {
    {0, -1, 12, -1, 0, -1, 12, -1, 0, -1, 12, -1, 0, -1, 12, -1},
    {0, -1, 0, -1, 0, -1, 0, -1, 0, -1, 0, -1, 0, -1, 7, -1},
    {0, -1, -1, 0, -1, -1, 0, -1, 0, -1, -1, 0, -1, -1, 12, -1},
    {0, -1, -1, -1, 7, -1, -1, 0, 0, -1, -1, -1, 7, -1, 12, -1},
};
static const int8_t BASS_NIGHT[4][16] = {         /* steady eighths, the octave pulse of a night drive */
    {0, -1, 0, -1, 0, -1, 0, -1, 0, -1, 0, -1, 0, -1, 0, -1},
    {0, -1, 12, -1, 0, -1, 12, -1, 0, -1, 12, -1, 7, -1, 12, -1},
    {0, 0, 12, 0, 0, 0, 12, 0, 0, 0, 12, 0, 0, 0, 12, 0},
    {0, -1, -1, 0, -1, -1, 0, -1, 0, -1, -1, 0, -1, -1, 7, -1},
};
static const int8_t BASS_BEACH[4][16] = {         /* a lazy calypso bounce */
    {0, -1, -1, -1, -1, -1, 0, -1, 7, -1, -1, -1, 12, -1, -1, -1},
    {0, -1, -1, 7, -1, -1, 12, -1, 0, -1, -1, 7, -1, -1, 12, -1},
    {0, -1, 7, -1, 12, -1, 7, -1, 0, -1, 7, -1, 12, -1, 7, -1},
    {0, -1, -1, 0, -1, -1, 7, -1, 0, -1, -1, 0, -1, -1, 12, -1},
};

static const int8_t BASS_GALLOP[4][16] = {        /* a mountain road's gallop */
    {0, -1, 0, 0, 0, -1, 0, 0, 0, -1, 0, 0, 0, -1, 0, 0},
    {0, -1, 0, -1, 0, -1, 0, -1, 0, -1, 0, -1, 7, -1, 12, -1},
    {0, -1, 12, -1, 0, -1, 12, -1, 0, -1, 12, -1, 0, -1, 7, -1},
    {0, 0, -1, 0, 0, -1, 0, 0, 0, 0, -1, 0, 7, -1, 12, -1},
};
static const int8_t BASS_SNOW[4][16] = {          /* oom-pah: the root and the fifth */
    {0, -1, -1, -1, 7, -1, -1, -1, 0, -1, -1, -1, 7, -1, -1, -1},
    {0, -1, -1, -1, 12, -1, -1, -1, 7, -1, -1, -1, 12, -1, -1, -1},
    {0, -1, -1, 0, -1, -1, 7, -1, 0, -1, -1, 0, -1, -1, 7, -1},
    {0, -1, -1, -1, 7, -1, -1, 7, 0, -1, -1, -1, 12, -1, 7, -1},
};
static const int8_t BASS_SPACE[4][16] = {         /* sparse and long, half time */
    {0, -1, -1, -1, -1, -1, -1, -1, -1, -1, 0, -1, -1, -1, -1, -1},
    {0, -1, -1, -1, -1, -1, 7, -1, -1, -1, 12, -1, -1, -1, -1, -1},
    {0, -1, -1, 0, -1, -1, -1, -1, 0, -1, -1, -1, 7, -1, -1, -1},
    {0, -1, -1, -1, 12, -1, -1, -1, 0, -1, -1, -1, -1, -1, 7, -1},
};
static const int8_t BASS_DESERT[4][16] = {        /* under the drum's dum and tek */
    {0, -1, -1, 0, -1, -1, 0, -1, 0, -1, -1, -1, 0, -1, -1, -1},
    {0, -1, -1, -1, 0, -1, 12, -1, 0, -1, -1, -1, 7, -1, -1, -1},
    {0, -1, 0, -1, -1, -1, 0, -1, 0, -1, 0, -1, 12, -1, 7, -1},
    {0, -1, -1, 7, -1, -1, 0, -1, 0, -1, -1, 7, -1, -1, 12, -1},
};

/* ---------------------------------------------------------------- styles --- */
enum { DR_ROCK, DR_DISCO, DR_CLAVE, DR_DRIVE, DR_SLEIGH, DR_HALF, DR_TOMS };   /* the drums */
enum { CP_STAB, CP_PAD, CP_SKANK, CP_CHUG, CP_ARP };                         /* the chords */
typedef struct {
    const int8_t (*prog)[4];                      /* the chord loops, in the main scale */
    uint8_t nprog, scale;
    const int8_t (*prog2)[4];                     /* and in the other, for pct2 % of the tunes */
    uint8_t nprog2, scale2, pct2;
    uint8_t bpm_lo, bpm_step, bpm_n;              /* the tempos: lo + step * 0..n-1 */
    uint8_t busy;                                 /* the tune: 1 lively, 0 long notes */
    uint8_t drums, comp;
    float swing;                                  /* each pair of sixteenths: the first longer by this */
    float echo;                                   /* the echo, times */
    const int8_t (*bass)[16];
    const patch_t *lead, *bassp, *stab, *arp, *pad, *soft;
} style_t;
static const style_t STYLES[GP_NSTYLES] = {
    /* CLASSIC: v0.1's sound, bright major (or Mixolydian), rock drums, chord stabs */
    {PROG_MAJ, NPROG(PROG_MAJ), GP_MAJOR, PROG_MIX, NPROG(PROG_MIX), GP_MIXO, 22, 132, 6, 5, 1, DR_ROCK, CP_STAB,
     0.0f, 1.0f, BASS_ROCK, &P_LEAD, &P_BASS, &P_STAB, &P_ARP, &P_PAD, &P_SOFT},
    /* NIGHT CITY: minor, slower, four on the floor, held pads, long notes */
    {PROG_MIN, NPROG(PROG_MIN), GP_MINOR, PROG_MIN, NPROG(PROG_MIN), GP_MINOR, 0, 100, 6, 4, 0, DR_DISCO, CP_PAD,
     0.0f, 1.5f, BASS_NIGHT, &P_NLEAD, &P_NBASS, &P_STAB, &P_NARP, &P_NPAD, &P_SOFT},
    /* BEACH: major (or Mixolydian), relaxed, swung, a clave, off-beat marimba, a steel drum */
    {PROG_BEACH, NPROG(PROG_BEACH), GP_MAJOR, PROG_MIX, NPROG(PROG_MIX), GP_MIXO, 25, 96, 5, 4, 1, DR_CLAVE, CP_SKANK,
     0.16f, 0.8f, BASS_BEACH, &P_STEEL, &P_BBASS, &P_MARIMBA, &P_MARIMBA, &P_PAD, &P_SOFT},
    /* MOUNTAIN: rock, minor (or Mixolydian), fast, driving drums, chugging chords, a gritty lead */
    {PROG_MIN, NPROG(PROG_MIN), GP_MINOR, PROG_MIX, NPROG(PROG_MIX), GP_MIXO, 35, 160, 4, 5, 1, DR_DRIVE, CP_CHUG,
     0.0f, 0.6f, BASS_GALLOP, &P_GRIT, &P_NBASS, &P_CHUG, &P_ARP, &P_NPAD, &P_SOFT},
    /* SNOW: bright major, sleigh-bell hats, an oom-pah bass, soft pads, a glockenspiel */
    {PROG_MAJ, NPROG(PROG_MAJ), GP_MAJOR, PROG_MIX, NPROG(PROG_MIX), GP_MIXO, 15, 112, 4, 4, 1, DR_SLEIGH, CP_PAD,
     0.0f, 1.0f, BASS_SNOW, &P_GLOCK, &P_BBASS, &P_STAB, &P_ARP, &P_PAD, &P_SOFT},
    /* SPACE: dreamy minor (or major), half time, a pad under a running arpeggio, long notes, a long echo */
    {PROG_MIN, NPROG(PROG_MIN), GP_MINOR, PROG_MAJ, NPROG(PROG_MAJ), GP_MAJOR, 25, 104, 4, 4, 0, DR_HALF, CP_ARP,
     0.0f, 1.7f, BASS_SPACE, &P_SLEAD, &P_NBASS, &P_STAB, &P_SARP, &P_NPAD, &P_SOFT},
    /* DESERT: Phrygian dominant (or minor), a dum-tek tom groove, plucked chords, a lute */
    {PROG_DESERT, NPROG(PROG_DESERT), GP_PHRYG, PROG_MIN, NPROG(PROG_MIN), GP_MINOR, 25, 100, 5, 5, 1, DR_TOMS,
     CP_STAB, 0.08f, 1.2f, BASS_DESERT, &P_OUD, &P_BBASS, &P_PLUCK, &P_PLUCK, &P_PAD, &P_SOFT},
};
#define ST (&STYLES[song.style])

/* the chord that leans home (the turnaround, the final lap's call); Phrygian dominant's v is diminished: bII */
static int lean_deg(void) { return song.scale == GP_MAJOR ? 4 : song.scale == GP_PHRYG ? 1 : 6; }

static void prog_make(int8_t *p, int turnaround)
{
    const style_t *y = ST;
    const int8_t *a = song.alt ? y->prog2[irand(y->nprog2)] : y->prog[irand(y->nprog)];
    int i;
    for (i = 0; i < 8; i++)
        p[i] = a[i & 3];
    if (turnaround)                               /* the last bar leans home */
        p[7] = (int8_t)lean_deg();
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

static uint32_t mix32(uint32_t h)                 /* murmur3's finalizer: neighbouring numbers far apart */
{
    h ^= h >> 16;
    h *= 0x85EBCA6Bu;
    h ^= h >> 13;
    h *= 0xC2B2AE35u;
    h ^= h >> 16;
    return h ? h : 1u;
}

static void song_make(uint32_t n, int style)
{
    static const uint8_t ROOTS[] = {0, 2, 3, 5, 7, 8, 10};   /* C D Eb F G Ab Bb: the tune sits mid-range */
    const style_t *y;
    /* CLASSIC's tune n is v0.1's race n: the same seed, the same draws in the same order */
    rs = mix32(n * 0x9E3779B9u + 0x7F4A7C15u + (uint32_t)style * 0x632BE5ABu);
    song.style = (uint8_t)((unsigned)style < GP_NSTYLES ? style : 0);
    y = ST;
    song.root = ROOTS[irand(7)];
    song.alt = (uint8_t)chance(y->pct2);
    song.scale = song.alt ? y->scale2 : y->scale;
    song.bpm = (float)(y->bpm_lo + irand(y->bpm_n) * y->bpm_step);
    song.base = song.root + (song.root <= 4 ? 60 : 48);   /* the tune's index 0: Bb3 .. E4 */
    prog_make(song.prog_a, 1);
    do
        prog_make(song.prog_b, 1);
    while (song.prog_b[0] == song.prog_a[0] && song.prog_b[1] == song.prog_a[1] && chance(80));
    if (song.prog_b[0] == 0)                      /* the B phrase opens away from home */
        song.prog_b[0] = song.scale == GP_MIXO ? 3 : chance(50) ? 3 : song.scale == GP_PHRYG ? 1 : 5;
    {
        static const int8_t COOL[][4] = {{0, 5, 3, 4}, {0, 3, 0, 4}, {3, 4, 0, 0}, {0, 2, 3, 4}};
        const int8_t *c = COOL[irand(4)];
        int i;
        for (i = 0; i < 8; i++)
            song.prog_cool[i] = c[i / 2];         /* two bars a chord */
        if (song.scale == GP_MIXO)
            for (i = 0; i < 8; i++)
                if (song.prog_cool[i] == 2)
                    song.prog_cool[i] = 6;
        if (song.scale == GP_PHRYG)               /* its iii and v are diminished, its bVI augmented */
            for (i = 0; i < 8; i++) {
                static const int8_t TO[7] = {0, 1, 1, 3, 1, 6, 6};
                song.prog_cool[i] = TO[song.prog_cool[i]];
            }
    }
    song.bass_a = (uint8_t)irand(4);
    song.bass_b = (uint8_t)irand(4);
    song.comp_a = (uint8_t)irand(2);
    song.comp_b = (uint8_t)(1 - song.comp_a);
    phrase_make(&song.mel_a, song.prog_a, y->busy);
    phrase_make(&song.mel_b, song.prog_b, y->busy);
    phrase_make(&song.mel_cool, song.prog_cool, 0);
}

/* --------------------------------------------------------------- the race --- */
/* the plan: segments of bars, written when a race (or, in ENDLESS, the next few phrases) begins */
enum { G_GRID, G_INTRO, G_A, G_B, G_CALL, G_FINISH, G_COOL, G_BRK, G_TURN };
typedef struct {
    uint8_t kind, bars, lap, intensity;           /* intensity: 0 calm, 1 the arpeggio, 2 the final lap's drive */
} seg_t;
#define MAX_SEG 24
static seg_t plan[MAX_SEG];
static int n_plan;

static uint32_t ps = 1u;                          /* the plan's randomness: apart from the tune's */
static int prand(int n)
{
    ps ^= ps << 13;
    ps ^= ps >> 17;
    ps ^= ps << 5;
    return n > 0 ? (int)((ps >> 8) % (uint32_t)n) : 0;
}
static uint32_t us = 0x2545F491u;                 /* SHUFFLE's: not the tune's, so a style is a surprise */
static uint32_t urand(void)
{
    us ^= us << 13;
    us ^= us >> 17;
    us ^= us << 5;
    return us;
}

static void add(int kind, int bars, int lap, int intensity)
{
    if (n_plan < MAX_SEG) {
        plan[n_plan].kind = (uint8_t)kind;
        plan[n_plan].bars = (uint8_t)bars;
        plan[n_plan].lap = (uint8_t)lap;
        plan[n_plan].intensity = (uint8_t)intensity;
        n_plan++;
    }
}

/* RACE: two to four laps. The first is the tune as written (A, B); the middle laps its phrases in a new order, now
 * and then after a breakdown; the final lap's call, then the tune once more, driven; the fanfare and the cup. */
static void plan_race(int grid)
{
    static const uint8_t LAPS[] = {2, 3, 3, 3, 4};
    static const uint8_t MID[][3] = {{G_A, G_B, 0}, {G_A, G_A, G_B}, {G_B, G_A, G_B}, {G_BRK, G_A, G_B}, {G_A, G_B, G_B}};
    static const uint8_t FIN[][3] = {{G_A, G_B, G_A}, {G_A, G_B, 0}, {G_B, G_A, 0}, {G_A, G_B, G_B}};
    int laps = LAPS[prand(5)], lap, i;
    const uint8_t *f;
    n_plan = 0;
    if (grid)
        add(G_GRID, 3, 1, 0);                     /* READY, then 3 2 1 GO, two beats each */
    add(G_INTRO, prand(10) < 3 ? 2 : 4, 1, 0);
    add(G_A, 8, 1, 0);
    add(G_B, 8, 1, 0);
    for (lap = 2; lap < laps; lap++) {
        const uint8_t *m = MID[prand(5)];
        if (laps == 4 && m[2] && m[0] != G_BRK)
            m = MID[0];                           /* four laps: the middle ones short */
        for (i = 0; i < 3 && m[i]; i++)
            add(m[i], m[i] == G_BRK ? 4 : 8, lap, 1);
    }
    add(G_CALL, 1, laps, 2);
    f = FIN[prand(4)];
    for (i = 0; i < 3 && f[i]; i++)
        add(f[i], 8, laps, 2);
    if (set_v[S_FANFARE]) {
        add(G_FINISH, 4, laps, 2);
        add(G_COOL, 8, laps, 0);
    }
    gp_laps = (uint8_t)laps;
}

/* ENDLESS: the tune, then a few phrases at a time, chosen as it plays; after end_target phrases, a turn into the
 * next tune */
static int end_phr, end_target, end_next, lifted;
static void plan_endless(int grid)
{
    n_plan = 0;
    if (grid)
        add(G_GRID, 3, 0, 0);
    add(G_INTRO, 4, 0, 0);
    add(G_A, 8, 0, 0);
    add(G_B, 8, 0, 0);
    end_phr = 2;
    end_target = 8 + prand(5);                    /* about three to five minutes */
    end_next = 0;
    lifted = 0;
    gp_laps = 0;
}
static void endless_more(void)
{
    int r = prand(100), up = end_phr >= 4 && prand(100) < 40 ? 2 : 1;
    n_plan = 0;
    if (end_phr >= end_target) {                  /* a one-bar turn, then the next tune (or, held, this one again) */
        add(G_TURN, 1, 0, 2);
        end_next = 1;
        return;
    }
    if (r < 18) {                                 /* a breakdown, then the tune at full drive */
        add(G_BRK, 4, 0, 0);
        add(G_A, 8, 0, 2);
        add(G_B, 8, 0, 2);
    } else if (r < 30 && !lifted && end_phr >= 4) {   /* the key change: the call, a semitone higher */
        add(G_CALL, 1, 0, 2);
        add(G_A, 8, 0, 2);
        add(G_B, 8, 0, 2);
        lifted = 1;
    } else if (r < 50) {
        add(G_B, 8, 0, up);
        add(G_A, 8, 0, up);
    } else if (r < 65) {                          /* a calm moment */
        add(G_A, 8, 0, 0);
        add(G_B, 8, 0, 1);
    } else {
        add(G_A, 8, 0, up);
        add(G_B, 8, 0, up);
    }
    end_phr += 2;
}

static int seg, seg_bar, step;                    /* where we are */
static float step_len, step_left;                 /* samples */
static float race_pos;
static int transpose;                             /* the final lap: a semitone up */
static float tempo_mul = 1.0f;
static int duck_left;                             /* samples the tune keeps back for her */
static int chord_now[3], chord_deg;
static int pending_race = -1, pending_style = -1, started, skip_req, last_odd;

static void tempo_set(void)
{
    const seg_t *g = &plan[seg];
    float base = set_v[S_TEMPO] > 0 ? (float)GP_TEMPO_BPM(set_v[S_TEMPO]) : song.bpm, bpm;
    if (g->kind == G_COOL)
        bpm = base * 0.68f;                       /* the cup's tune: slow, at any tempo */
    else
        bpm = set_v[S_TEMPO] > 0 ? base : base * tempo_mul;
    if (bpm < 45.0f)
        bpm = 45.0f;
    gp_bpm = bpm;
    step_len = GP_SR * 60.0f / (bpm * 4.0f);
}

static int degree_now(void)
{
    const seg_t *g = &plan[seg];
    switch (g->kind) {
    case G_A:
        return song.prog_a[seg_bar];
    case G_B:
        return song.prog_b[seg_bar];
    case G_INTRO:
    case G_BRK:
        return song.prog_a[seg_bar & 3];
    case G_CALL:
    case G_TURN:
        return lean_deg();
    case G_FINISH: {
        static const int8_t F[4] = {3, 4, 0, 0};
        int d = F[seg_bar & 3];
        return d == 4 && song.scale == GP_PHRYG ? 1 : d;   /* (its v diminished: bII) */
    }
    case G_COOL:
        return song.prog_cool[seg_bar];
    }
    return 0;
}

static int root_now(void) { return (song.root + transpose) % 12; }
static int note_of(int s) { return song.base + transpose + sidx_semi(s, song.scale); }

static void chord_update(void)
{
    int k, oct = set_v[S_OCTAVE];
    uint32_t keys = 0;
    chord_deg = degree_now();
    chord_pcs(root_now(), song.scale, chord_deg, chord_now);
    gp_chord_root = (uint8_t)chord_now[0];
    gp_key_root = (uint8_t)root_now();
    for (k = 0; k < GP_NKEYS; k++)
        if (is_in((53 + k + 12 * oct) % 12, chord_now, 3))
            keys |= 1u << k;
    gp_chord_keys = keys;
}

static void race_start(uint32_t n, int style, int grid)
{
    int i;
    if (n < 1u || n > 999u)
        n = 1u;
    gp_race_no = n;
    song_make(n, style);
    gp_style = song.style;
    gp_mode = (uint8_t)(set_v[S_MODE] == GP_ENDLESS ? GP_ENDLESS : GP_RACE);
    ps = mix32(rs ^ 0x6A09E667u);                 /* the plan: from the tune, so the same race, the same shape */
    if (gp_mode == GP_ENDLESS)
        plan_endless(grid);
    else
        plan_race(grid);
    seg = 0;
    seg_bar = 0;
    step = 0;
    race_pos = 0.0f;
    transpose = 0;
    tempo_mul = 1.0f;
    gp_scale = song.scale;
    gp_count = 255;
    gp_lap = plan[0].lap;
    tempo_set();
    step_left = 0.0f;                             /* the first sixteenth now */
    v_off(&lead);
    for (i = 0; i < N_CHORD; i++)
        v_off(&chord_v[i]);
    chord_update();
}

/* the next tune, after a race (or ENDLESS's turn): the next number, or with HOLD this one; with SHUFFLE, a new style */
static void next_tune(void)
{
    uint32_t n = set_v[S_HOLD] ? gp_race_no : gp_race_no + 1u;
    int style = song.style;
    if (set_v[S_SHUFFLE] && !set_v[S_HOLD])
        style = (style + 1 + (int)(urand() % (GP_NSTYLES - 1u))) % GP_NSTYLES;
    race_start(n > 999u ? 1u : n, style, set_v[S_COUNT] && gp_mode == GP_RACE);
}

/* the plan has run out: ENDLESS writes more, else the next tune */
static void plan_over(void)
{
    if (gp_mode == GP_ENDLESS && !end_next) {
        endless_more();
        seg = 0;
        seg_bar = 0;
        step = 0;
        tempo_set();
        return;
    }
    next_tune();
}

/* the lift into the final lap (or ENDLESS's key change): a semitone up, and (at the style's tempo) faster */
static void lift(void)
{
    tempo_mul = gp_mode == GP_ENDLESS ? 1.0f : 1.08f;
    transpose = 1;
}

/* FANFARE turned on or off in a race: the plan's end follows */
static void fanfare_update(void)
{
    int i, at = -1;
    if (gp_mode != GP_RACE)
        return;
    for (i = 0; i < n_plan; i++)
        if (plan[i].kind == G_FINISH)
            at = i;
    if (!set_v[S_FANFARE] && at > seg)
        n_plan = at;
    else if (set_v[S_FANFARE] && at < 0 && n_plan > 0 && plan[n_plan - 1].kind != G_COOL) {
        add(G_FINISH, 4, gp_laps, 2);
        add(G_COOL, 8, gp_laps, 0);
    }
}

/* SKIP: RACE on to the next lap (from a lap's phrases), else the next segment; ENDLESS the next segment */
static void skip_now(void)
{
    int to = seg + 1, i;
    const seg_t *g = &plan[seg];
    if (gp_mode == GP_RACE && (g->kind == G_A || g->kind == G_B || g->kind == G_BRK))
        while (to < n_plan && plan[to].lap == g->lap &&
               (plan[to].kind == G_A || plan[to].kind == G_B || plan[to].kind == G_BRK))
            to++;
    for (i = seg; i < to && i < n_plan; i++)      /* a call skipped still lifts */
        if (plan[i].kind == G_CALL)
            lift();
    v_off(&lead);
    gp_count = 255;
    if (to >= n_plan) {
        plan_over();
        return;
    }
    seg = to;
    seg_bar = 0;
    step = 0;
    tempo_set();
}

/* ----- the parts, each sixteenth */
static int bass_note(int iv)
{
    int n = 36 + chord_now[0] + iv;               /* C2 .. B2: its overtones carry on a small speaker */
    if (n < 40)
        n += 12;
    return n;
}

static void play_bass(int pat, int st, float vel)
{
    const int8_t (*b)[16] = ST->bass;
    int iv = b[pat & 3][st];
    int8_t len = 1;
    if (iv < 0)
        return;
    while (st + len < 16 && b[pat & 3][st + len] < 0)
        len++;
    v_on(&bass, ST->bassp, bass_note(iv), vel, (int32_t)(step_len * (float)len * 0.8f), 0.0f, 0);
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

static void play_arp(int st)
{
    static uint8_t which;
    int i = st & 3, n, k = (st >> 2) & 1;
    static const int8_t ORDER[4] = {0, 1, 2, 1};
    n = 64 + ((chord_now[ORDER[i]] - 4 + 12) % 12) + (i == 3 && k ? 12 : 0);   /* E4 .. E5 */
    v_on(&arp_v[which], ST->arp, n, (st & 3) == 0 ? 1.0f : 0.7f, (int32_t)(step_len * 0.9f), which ? 0.45f : -0.45f, 0);
    which ^= 1u;
}

static void play_comp(int pat, int st)
{
    const style_t *y = ST;
    switch (y->comp) {
    case CP_PAD:                                  /* held chords: a bar, or two */
        if (st == 0 && (pat == 1 || (seg_bar & 1) == 0))
            play_chord(y->pad, pat == 1 ? 16 : 32, 1.0f);
        break;
    case CP_CHUG:                                 /* every eighth, short; accents on the one and a push */
        if ((st & 1) == 0)
            play_chord(y->stab, 1, st == 0 || st == (pat ? 6 : 10) ? 0.95f : 0.6f);
        break;
    case CP_ARP:                                  /* a held chord under a running arpeggio */
        if (st == 0 && (seg_bar & 1) == 0)
            play_chord(y->pad, 32, 0.8f);
        play_arp(st);
        break;
    case CP_SKANK:                                /* the off-beats, and a soft one on the one */
        if ((st & 3) == 2)
            play_chord(y->stab, 1, 0.9f);
        else if (pat == 1 && st == 0)
            play_chord(y->stab, 1, 0.55f);
        break;
    default:
        if (pat == 0) {                           /* the off-beats */
            if ((st & 3) == 2)
                play_chord(y->stab, 1, 0.9f);
        } else {                                  /* a push: 1, the "and" of 2, 3 ... */
            if (st == 0 || st == 6 || st == 8)
                play_chord(y->stab, st == 6 ? 2 : 3, 0.85f);
            if (st == 14)
                play_chord(y->stab, 2, 0.7f);
        }
    }
}

static void lead_shows(int n, int rel)
{
    gp_lead_note = (int8_t)n;
    gp_lead_rel = (int8_t)(rel < -8 ? -8 : rel > 8 ? 8 : rel);
    gp_lead_glow = 1.0f;
}

static void play_lead_at(const phrase_t *ph, int at, const patch_t *p, float vel_mul)
{
    int s = ph->s[at], n;
    float duck = duck_left > 0 ? 0.55f : 1.0f;
    if (s == -128)
        return;
    n = note_of(s);
    lead_shows(n, s - S_MID);
    v_on(&lead, p, n, (ph->acc[at] ? 1.0f : 0.84f) * vel_mul * duck * (0.5f + 0.1f * (float)set_v[S_TUNE]),
         (int32_t)(step_len * (float)ph->len[at] - 30.0f), 0.0f, ph->len[at] <= 1);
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

static void drums_play(int st, int intensity, int fill)
{
    switch (ST->drums) {
    case DR_DISCO:                                /* four on the floor, open off-beats */
        if (fill && st >= 8) {
            drums_rock(st, 0, 1);
            return;
        }
        if ((st & 3) == 0)
            drum_hit(D_KICK, st == 0 ? 1.0f : 0.9f, 0);
        if (st == 4 || st == 12)
            drum_hit(D_SNARE, 0.9f, 0);
        if ((st & 3) == 2)
            drum_hit(D_HAT, 1.0f, 0);
        else if (intensity == 2 && (st & 1))
            drum_hit(D_HAT, 0.45f, 0);
        break;
    case DR_CLAVE:                                /* a woodblock on the clave's 3-2, a soft kick and snare */
        if (fill && st >= 8) {
            drums_rock(st, 0, 1);
            return;
        }
        if (st == 0 || st == 8 || (intensity == 2 && (st == 4 || st == 12)))
            drum_hit(D_KICK, st == 0 ? 0.95f : 0.8f, 0);
        if (st == 0 || st == 3 || st == 6 || st == 10 || st == 12)
            drum_hit(D_RIM, st == 0 ? 0.9f : 0.75f, 0);
        if (intensity >= 1 && (st == 4 || st == 12))
            drum_hit(D_SNARE, 0.5f, 0);
        if ((st & 1) == 0)
            drum_hit(D_HAT, (st & 3) == 2 ? 0.8f : 0.45f, 0);
        break;
    case DR_DRIVE:                                /* rock, pushed: the final lap a double kick */
        if (fill && st >= 8) {
            drums_rock(st, 0, 1);
            return;
        }
        if (intensity == 2 ? (st & 1) == 0 : (st == 0 || st == 3 || st == 8 || st == 10))
            drum_hit(D_KICK, st == 0 ? 1.0f : 0.85f, 0);
        if (st == 4 || st == 12)
            drum_hit(D_SNARE, 1.0f, 0);
        if ((st & 1) == 0)
            drum_hit(D_HAT, (st & 3) == 0 ? 0.6f : 0.9f, 0);
        break;
    case DR_SLEIGH:                               /* a soft beat under sleigh bells on every sixteenth */
        if (fill && st >= 8) {
            drums_rock(st, 0, 1);
            return;
        }
        if (st == 0 || st == 8 || (intensity == 2 && st == 10))
            drum_hit(D_KICK, st == 0 ? 0.95f : 0.8f, 0);
        if (st == 4 || st == 12)
            drum_hit(D_SNARE, 0.7f, 0);
        drum_hit(D_HAT, (st & 3) == 2 ? 0.9f : (st & 1) ? 0.45f : 0.65f, 0);
        break;
    case DR_HALF:                                 /* half time: the snare on three */
        if (fill && st >= 8) {
            drums_rock(st, 0, 1);
            return;
        }
        if (st == 0 || st == 10 || (intensity == 2 && st == 6))
            drum_hit(D_KICK, st == 0 ? 1.0f : 0.8f, 0);
        if (st == 8)
            drum_hit(D_SNARE, 0.9f, 0);
        if (intensity == 2 || (st & 1) == 0)
            drum_hit(D_HAT, (st & 3) == 2 ? 0.7f : 0.4f, 0);
        break;
    case DR_TOMS:                                 /* dum (a low tom and the kick) and tek (the woodblock) */
        if (fill && st >= 8) {
            drums_rock(st, 0, 1);
            return;
        }
        if (st == 0 || st == 8) {
            drum_hit(D_KICK, st == 0 ? 0.9f : 0.8f, 0);
            drum_hit(D_TOM, 0.8f, 98.0f);
        }
        if (st == 2 || st == 6 || st == 12 || (intensity == 2 && (st == 14 || st == 15)))
            drum_hit(D_RIM, st == 12 ? 0.85f : 0.7f, 0);
        if (intensity >= 1 && st == 12)
            drum_hit(D_SNARE, 0.45f, 0);
        if ((st & 3) == 2)
            drum_hit(D_HAT, 0.5f, 0);
        break;
    default:
        drums_rock(st, intensity == 2, fill);
    }
}

static void beep_at(int n, float secs)
{
    v_on(&beep, &P_BEEP, n, 1.0f, (int32_t)(secs * GP_SR), 0.0f, 0);
}

/* the bar starts: the chord, the countdown, the stage */
static void bar_start(void)
{
    const seg_t *g = &plan[seg];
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
    if (seg_bar == 0 && g->kind != G_BRK && g->kind != G_GRID &&
        (g->kind == G_INTRO || (seg > 0 && (plan[seg - 1].lap != g->lap || plan[seg - 1].kind == G_BRK ||
                                            plan[seg - 1].kind == G_CALL || plan[seg - 1].kind == G_TURN))))
        drum_hit(D_CRASH, 1.0f, 0);
}

static void tick(void)
{
    const seg_t *g;
    int st, at, phrase_end;
    if (skip_req) {
        skip_req = 0;
        skip_now();
    }
    g = &plan[seg];
    st = step;
    at = seg_bar * BAR + step;
    phrase_end = seg_bar == g->bars - 1;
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
        gp_count = st < 8 && seg_bar == 0 && seg > 0 && plan[seg - 1].kind == G_GRID ? 0 : 255;   /* GO a moment */
        drums_play(st, 0, 0);
        play_bass(song.bass_a, st, 0.95f);
        if (seg_bar >= g->bars - 2)
            play_comp(song.comp_a, st);
        break;
    case G_A:
    case G_B: {
        const phrase_t *ph = g->kind == G_A ? &song.mel_a : &song.mel_b;
        int fill = phrase_end && (g->kind == G_B || g->intensity == 2);
        drums_play(st, g->intensity, fill);
        play_bass(g->kind == G_A ? song.bass_a : song.bass_b, st, 1.0f);
        play_comp(g->kind == G_A ? song.comp_a : song.comp_b, st);
        if (g->intensity >= 1 && ST->comp != CP_ARP && !(fill && st >= 8))   /* (CP_ARP's own, already) */
            play_arp(st);
        play_lead_at(ph, at, ST->lead, 1.0f);
        break;
    }
    case G_BRK:                                   /* the breakdown: the band thins out, the chords hang, then a build */
        if (st == 0 && (seg_bar & 1) == 0)
            play_chord(ST->pad, 32, 1.1f);
        if (st == 0)
            v_on(&bass, ST->bassp, bass_note(0), 0.8f, (int32_t)(step_len * 14.0f), 0.0f, 0);
        if ((st & 3) == 2)
            drum_hit(D_HAT, 0.6f, 0);
        if (seg_bar >= 1)
            play_arp(st);
        if (phrase_end && st >= 8)
            drum_hit(D_SNARE, 0.3f + 0.08f * (float)(st - 8), 0);
        else if (st == 0)
            drum_hit(D_KICK, 0.7f, 0);
        break;
    case G_CALL:                                  /* "final lap!": a rising call on the leading chord, a snare roll */
    case G_TURN:                                  /* (ENDLESS's turn into the next tune: the same, no lift) */
        if ((st & 1) == 0) {
            int n = song.base + transpose + sidx_semi(4 + (st >> 1), song.scale);   /* up the scale from the fifth */
            lead_shows(n, st >> 2);
            v_on(&lead, ST->lead, n, 0.9f, (int32_t)(step_len * 1.7f), 0.0f, 0);
        }
        drum_hit(D_SNARE, 0.35f + 0.04f * (float)st, 0);
        if (st == 0 || st == 8)
            play_chord(ST->stab, 6, 0.8f);
        if (st == 0)
            v_on(&bass, ST->bassp, bass_note(0), 1.0f, (int32_t)(step_len * 7.0f), 0.0f, 0);
        if (st == 15 && g->kind == G_CALL)        /* the lift: a semitone higher (and faster) */
            lift();
        break;
    case G_FINISH: {                              /* the fanfare: up the chords, a long home note */
        if (seg_bar < 2) {
            if ((st & 3) == 0 || (seg_bar == 1 && (st & 1) == 0)) {
                int k = seg_bar == 0 ? st >> 2 : st >> 1, s = chord_deg + 2 * (k % 3) + 7 * (k / 3);
                s = clamp_i(s, S_LO, S_HI);
                lead_shows(note_of(s), s - S_MID);
                v_on(&lead, ST->lead, note_of(s), 1.0f, (int32_t)(step_len * (seg_bar ? 1.7f : 3.5f)), 0.0f, 0);
            }
            drums_rock(st, 1, 0);
            play_bass(1, st, 1.0f);
            if ((st & 3) == 0)
                play_chord(ST->stab, 3, 0.9f);
        } else if (seg_bar == 2 && st == 0) {
            lead_shows(note_of(7), 2);
            v_on(&lead, ST->lead, note_of(7), 1.0f, (int32_t)(step_len * 28.0f), 0.0f, 0);
            play_chord(&P_PAD, 30, 1.2f);
            v_on(&bass, ST->bassp, 36 + root_now(), 1.0f, (int32_t)(step_len * 28.0f), 0.0f, 0);
            drum_hit(D_CRASH, 1.0f, 0);
            drum_hit(D_KICK, 1.0f, 0);
        } else if (seg_bar == 2 && st >= 8) {
            drum_hit(D_SNARE, 0.25f + 0.05f * (float)(st - 8), 0);
        } else if (seg_bar == 3 && st == 0) {
            drum_hit(D_KICK, 1.0f, 0);
            drum_hit(D_CRASH, 1.0f, 0);
            play_chord(ST->stab, 4, 1.0f);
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
        play_lead_at(&song.mel_cool, at, ST->soft, 0.9f);
        break;
    }
    /* on to the next sixteenth */
    gp_steps++;
    last_odd = st & 1;
    if (++step >= BAR) {
        step = 0;
        if (++seg_bar >= g->bars) {
            seg_bar = 0;
            if (++seg >= n_plan) {                /* the plan is over: more of it, or the next tune */
                seg = n_plan - 1;
                plan_over();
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
        int n = gp_map_key(k, set_v[S_OCTAVE], root_now(), song.scale, chord_now, 3);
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
                if (a == S_TEMPO)
                    tempo_set();
                if (a == S_OCTAVE)
                    chord_update();
                if (a == S_FANFARE)
                    fanfare_update();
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
            pending_style = b >= 0 && b < GP_NSTYLES ? b : gp_style;
            break;
        case C_SKIP:
            skip_req = 1;                         /* at the next sixteenth */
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
    race_start(1, set_v[S_STYLE], set_v[S_COUNT]);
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
        /* asked for: the countdown in a race, and in ENDLESS only the first time */
        race_start((uint32_t)pending_race, pending_style, set_v[S_COUNT] && (set_v[S_MODE] == GP_RACE || !started));
        started = 1;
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
                float sw = ST->swing;             /* swung: the first of each pair of sixteenths longer */
                tick();
                step_left += step_len * (last_odd ? 1.0f - sw : 1.0f + sw);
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
            float fbk = 0.32f, mix = 0.04f * (float)set_v[S_ECHO] * ST->echo;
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
void gp_dump(uint32_t n, int style);
void gp_dump(uint32_t n, int style)
{
    static const char *const NN[12] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
    static const char *const RN[GP_NSCALES][7] = {{"I", "ii", "iii", "IV", "V", "vi", "vii"},
                                                  {"I", "ii", "iii", "IV", "v", "vi", "bVII"},
                                                  {"i", "ii", "III", "iv", "v", "VI", "VII"},
                                                  {"I", "bII", "iii", "iv", "v", "bVI", "bvii"}};
    static const char *const SC[GP_NSCALES] = {"major", "mixolydian", "minor", "phrygian dominant"};
    const phrase_t *ph[3] = {&song.mel_a, &song.mel_b, &song.mel_cool};
    const int8_t *pr[3] = {song.prog_a, song.prog_b, song.prog_cool};
    int p, b, i;
    race_start(n, style, 0);
    printf("race %u (%s): %s %s, %.0f bpm\n  plan:", n, GP_STYLE_NAME[song.style], NN[song.root], SC[song.scale],
           (double)song.bpm);
    for (i = 0; i < n_plan; i++) {
        static const char *const K[] = {"grid", "intro", "A", "B", "call", "finish", "cool", "break", "turn"};
        printf(" %s%d", K[plan[i].kind], plan[i].lap);
    }
    printf("\n");
    for (p = 0; p < 3; p++) {
        printf("%s\n", p == 0 ? "phrase A" : p == 1 ? "phrase B" : "cool-down");
        for (b = 0; b < 8; b++) {
            printf("  %-4s|", RN[song.scale][pr[p][b]]);
            for (i = 0; i < 16; i++) {
                int s = ph[p]->s[b * 16 + i];
                if (s == -128)
                    printf(" .  ");
                else {
                    int m = song.base + sidx_semi(s, song.scale);
                    printf("%-3s%d", NN[m % 12], m / 12 - 1);
                }
            }
            printf("\n");
        }
    }
}
#endif
