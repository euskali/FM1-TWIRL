/* SPDX-License-Identifier: GPL-3.0-only */
/* Twirl: a friendly tracker for the M-VAVE FM-1. Copyright (C) 2026 euskali.
 * On Dinghy's platform (zvenson; Felucca: Leo Kuroshita; SLOOP: isod89), see LICENSING.md. The way this file polls,
 * talks to the audio interrupt and saves only when nothing sounds is Dinghy's dinghy.c.
 *
 * What it does is what prototype/index.html does (docs/TWIRL-DESIGN.md):
 *
 *   4 tracks   DRUM, BASS, LEAD, KEYS; 8 patterns A..H of 16 steps; a song of up to 16 patterns in a row
 *   HOME       the tracks: time left to right, a lane a track, the notes drawn by their pitch
 *   EDIT       the selected track as piano-roll blocks: a key puts a note at the cursor (again: takes it away), the
 *              cursor moves on when the keys are let go
 *   SEQ        the song: PRESETS changes a slot, or adds one on the +
 *   PLAY       loops the pattern; from the song, plays the chain          REC   while it plays, the keys record
 *   ARP        erases at the cursor, held: the whole track                SEL   copies the pattern to the next empty one
 *   FX         undo                                                       SAVE  saves (and by itself, when it is quiet)
 *   SELECT     moves (lane, step, slot)   ALGORITHM  the track   PRESETS  the pattern   OCT- OCT+  the track's octave
 *   KNOB 1-4   note length, tempo, sound, track level
 *
 * The audio interrupt owns the voices: the main loop asks for a live note through a small queue (ev_put), and the
 * sequencer (seq_tick, 24 times a quarter from kit_clock.h) starts the pattern's notes. The main loop owns the song
 * and changes it while the interrupt reads it: a note is four bytes and a list grows at its end, so the worst the
 * interrupt can see is one note a step early or late.
 *
 * Rules of the road (the chip has no FPU and no libgcc): integers only, no float, no 64-bit division. */
#include <stdint.h>
static void app_idle(void);
static void clock_rt(uint32_t st);
#define LCD_IDLE app_idle                       /* while the screen's DMA runs: MIDI in (platform.c) */
#define MIDI_RT_HOOK(st) clock_rt(st)           /* clock and transport as they arrive (usb.c, midi_uart.c): kit_clock.h */
#define LCD_MIRROR 1                            /* what is painted also goes to FM-1 Mirror: kit_mirror.h */
#define CV_MAX (240u * 240u)                    /* a view is drawn whole, then sent in one go */
#define APP_NAME "TWIRL"                        /* the rescue, the crash screen and the backup say this */
#define STORE_MAGIC 0x4C525754u                 /* "TWRL": our own settings, blobs and slots (store.h), never Dinghy's */
#define BACKUP_TAG0 'T'                         /* kit_backup.h: our two letters */
#define BACKUP_TAG1 'W'
#include "platform.c"

/* ---- the song */
#define NTRK 4u                                 /* 0 the drums, 1..3 pitched */
#define NPAT 8u
#define NSTEP 16u
#define MAXN 64u                                /* notes a track in a pattern */
#define CHAIN_MAX 16u
#define NDRUM 6u
#define NSND 5u
#define KEY0 53u                                /* key 0 = F3 */
#define SONG_VER 0x54570001u

typedef struct { uint8_t s, l, n, x; } note_t;  /* step, length in steps, pitch (MIDI) or drum; x: just recorded, the
                                                 * sequencer leaves it out once (it sounded under the finger) */
typedef struct { uint8_t cnt[NTRK]; note_t n[NTRK][MAXN]; } pat_t;
typedef struct {
    uint32_t ver;
    uint8_t tempo, chain_len, snd[NTRK], lvl[NTRK];
    int8_t oct[NTRK];
    uint8_t rsv[2];
    uint8_t chain[CHAIN_MAX];
    pat_t p[NPAT];
} song_t;
static song_t song;
_Static_assert(sizeof(song_t) <= SLOT_MAX, "the song fits a slot");

static const char *const TNAME[NTRK] = {"DRUM", "BASS", "LEAD", "KEYS"};
static const char *const SNAME[NSND] = {"BEEP", "FLUTE", "BUZZ", "BELL", "BASS"};

static int note_find(const pat_t *p, uint32_t t, uint32_t s, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < p->cnt[t]; i++)
        if (p->n[t][i].s == s && p->n[t][i].n == n) return (int)i;
    return -1;
}
static int note_add(pat_t *p, uint32_t t, uint32_t s, uint32_t l, uint32_t n, uint32_t x)
{
    uint32_t c = p->cnt[t];
    note_t q;
    if (c >= MAXN) return -1;
    q.s = (uint8_t)s; q.l = (uint8_t)l; q.n = (uint8_t)n; q.x = (uint8_t)x;
    p->n[t][c] = q;
    p->cnt[t] = (uint8_t)(c + 1u);              /* (the count last: the interrupt never reads a note half written) */
    return (int)c;
}
static void note_del(pat_t *p, uint32_t t, uint32_t i)
{
    uint32_t c = p->cnt[t];
    if (i >= c) return;
    p->n[t][i] = p->n[t][c - 1u];
    p->cnt[t] = (uint8_t)(c - 1u);
}

/* the song a new FM-1 starts with: two patterns, A A B A */
static const uint8_t DEMO[][5] = {              /* pattern, track, step, length, note */
    {0, 0, 0, 1, 0}, {0, 0, 4, 1, 0}, {0, 0, 8, 1, 0}, {0, 0, 12, 1, 0}, {0, 0, 4, 1, 2}, {0, 0, 12, 1, 2},
    {0, 0, 2, 1, 4}, {0, 0, 6, 1, 4}, {0, 0, 10, 1, 4}, {0, 0, 14, 1, 4},
    {0, 1, 0, 4, 36}, {0, 1, 4, 4, 36}, {0, 1, 8, 4, 43}, {0, 1, 12, 4, 41},
    {0, 2, 0, 2, 64}, {0, 2, 2, 2, 67}, {0, 2, 4, 2, 69}, {0, 2, 6, 2, 67}, {0, 2, 8, 2, 64}, {0, 2, 10, 2, 62},
    {0, 2, 12, 4, 60},
    {0, 3, 0, 8, 48}, {0, 3, 0, 8, 52}, {0, 3, 0, 8, 55}, {0, 3, 8, 4, 47}, {0, 3, 8, 4, 50}, {0, 3, 8, 4, 55},
    {0, 3, 12, 4, 48}, {0, 3, 12, 4, 53}, {0, 3, 12, 4, 57},
    {1, 0, 0, 1, 0}, {1, 0, 4, 1, 0}, {1, 0, 8, 1, 0}, {1, 0, 12, 1, 0}, {1, 0, 4, 1, 3}, {1, 0, 12, 1, 3},
    {1, 0, 2, 1, 4}, {1, 0, 6, 1, 4}, {1, 0, 10, 1, 4}, {1, 0, 14, 1, 5}, {1, 0, 15, 1, 1},
    {1, 1, 0, 4, 33}, {1, 1, 4, 4, 33}, {1, 1, 8, 4, 41}, {1, 1, 12, 4, 43},
    {1, 2, 0, 2, 69}, {1, 2, 2, 2, 72}, {1, 2, 4, 2, 69}, {1, 2, 6, 2, 67}, {1, 2, 8, 2, 65}, {1, 2, 10, 2, 69},
    {1, 2, 12, 4, 67},
    {1, 3, 0, 8, 45}, {1, 3, 0, 8, 48}, {1, 3, 0, 8, 52}, {1, 3, 8, 4, 45}, {1, 3, 8, 4, 48}, {1, 3, 8, 4, 53},
    {1, 3, 12, 4, 47}, {1, 3, 12, 4, 50}, {1, 3, 12, 4, 55},
};
static void song_demo(void)
{
    static const uint8_t SND[NTRK] = {0, 4, 0, 3}, LVL[NTRK] = {6, 6, 6, 4}, CHAIN[4] = {0, 0, 1, 0};
    static const int8_t OCT[NTRK] = {0, -2, 0, -1};
    uint32_t i;
    memset(&song, 0, sizeof song);
    song.ver = SONG_VER;
    song.tempo = 100;
    song.chain_len = 4;
    for (i = 0; i < NTRK; i++) { song.snd[i] = SND[i]; song.lvl[i] = LVL[i]; song.oct[i] = OCT[i]; }
    for (i = 0; i < 4u; i++) song.chain[i] = CHAIN[i];
    for (i = 0; i < sizeof DEMO / sizeof DEMO[0]; i++)
        note_add(&song.p[DEMO[i][0]], DEMO[i][1], DEMO[i][2], DEMO[i][3], DEMO[i][4], 0);
}
static int song_ok(void)                        /* what was loaded is a song of ours, whole */
{
    uint32_t i, t, k;
    if (song.ver != SONG_VER || song.tempo < 60u || song.tempo > 200u) return 0;
    if (!song.chain_len || song.chain_len > CHAIN_MAX) return 0;
    for (i = 0; i < CHAIN_MAX; i++)
        if (song.chain[i] >= NPAT) return 0;
    for (t = 0; t < NTRK; t++)
        if (song.snd[t] >= NSND || song.lvl[t] > 8u || song.oct[t] < -3 || song.oct[t] > 2) return 0;
    for (i = 0; i < NPAT; i++)
        for (t = 0; t < NTRK; t++) {
            if (song.p[i].cnt[t] > MAXN) return 0;
            for (k = 0; k < song.p[i].cnt[t]; k++) {
                note_t *q = &song.p[i].n[t][k];
                if (q->s >= NSTEP || !q->l || q->s + q->l > NSTEP) return 0;
                if (t ? (q->n < 12u || q->n > 119u) : q->n >= NDRUM) return 0;
                q->x = 0;
            }
        }
    return 1;
}

/* ---- the sound (all of it runs in the audio interrupt: short, no flash, no screen) */
static int32_t sine(uint32_t ph)                /* a full cycle over 2^32 -> -32767..32767 (a refined parabola, ~0.1 %) */
{
    int32_t x = (int32_t)ph >> 16, ax = x < 0 ? -x : x, y, ay;
    y = (x * (32768 - ax)) >> 13;               /* 4x(1-|x|), Q15 */
    ay = y < 0 ? -y : y;
    y += ((((y * ay) >> 15) - y) * 7373) >> 15; /* + 0.225 (y|y| - y) */
    return y > 32767 ? 32767 : y < -32767 ? -32767 : y;
}
static const uint32_t INC_C9[12] = {            /* MIDI 120..131 (C9..B9); lower octaves shift right */
    815363807u, 863847862u, 915214929u, 969636441u, 1027294024u, 1088380105u,
    1153098554u, 1221665363u, 1294309365u, 1371273005u, 1452813141u, 1539201906u};
#define HZ(f) ((uint32_t)(f) * 97392u)          /* a phase step: f * 2^32 / 44100 */

enum { S_BEEP, S_FLUTE, S_BUZZ, S_BELL, S_BASS };
#define NV 10u                                  /* pitched voices, shared by the tracks */
typedef struct {
    uint32_t ph, ph2, inc, inc2, wait, age;
    int32_t amp, gate, lp, lp2, env, atk, rel;  /* amp glides to gate; env: the bell's FM depth, the buzz's filter */
    uint16_t ticks;                             /* 1/24 quarters until it is let go (0: a key holds it) */
    uint8_t on, snd, note, trk, live, rls;
} voice_t;
static voice_t voice[NV];
static uint32_t v_ages, lfo_ph;
static const int16_t PEAK[NSND] = {3200, 8000, 3600, 6000, 9000};      /* a voice's level: several stay under full scale */
static const uint16_t LVL_Q15[9] = {0, 1783, 4705, 8300, 12416, 16970, 21904, 27181, 32767};   /* (level / 8) ^ 1.4 */

static int32_t trk_gain(uint32_t trk, int32_t peak, uint32_t live)
{
    uint32_t l = song.lvl[trk] > 8u ? 8u : song.lvl[trk];
    if (!l && live) l = 3;                      /* (a muted track is still heard under the fingers) */
    return (peak * (int32_t)LVL_Q15[l]) >> 15;
}
static void voice_release(voice_t *v)
{
    v->rls = 1; v->live = 0; v->ticks = 0;
    if (v->snd != S_BELL) v->gate = 0;          /* (the bell rings out, faster once let go) */
}
static void voice_start(uint32_t trk, uint32_t note, uint32_t wait, uint32_t ticks, uint32_t live)
{
    uint32_t v, pick = 0, best = 0xFFFFFFFFu, snd = song.snd[trk] % NSND;
    int32_t peak = trk_gain(trk, PEAK[snd], live);
    voice_t *p;
    if (peak <= 0) return;
    if (note > 131u) note = 131;
    for (v = 0; v < NV; v++) {                  /* the same note again, else a free voice, else a released one, else the oldest */
        const voice_t *q = &voice[v];
        uint32_t score = !q->on ? 1u : (q->trk == trk && q->note == note) ? 0u
                       : !q->gate ? 2u + (uint32_t)q->amp : 0x40000000u + (q->age & 0x3FFFFFFFu);
        if (score < best) { best = score; pick = v; }
    }
    p = &voice[pick];
    if (!p->on) { p->ph = p->ph2 = 0; p->amp = 0; p->lp = p->lp2 = 0; }
    p->snd = (uint8_t)snd; p->note = (uint8_t)note; p->trk = (uint8_t)trk; p->live = (uint8_t)live; p->rls = 0;
    p->ticks = (uint16_t)ticks; p->wait = wait; p->age = ++v_ages;
    p->inc = INC_C9[note % 12u] >> (10u - note / 12u);
    p->inc2 = p->inc * 3u + (p->inc >> 1);      /* the bell's modulator: 3.5 times the pitch */
    p->gate = peak;
    p->atk = snd == S_FLUTE ? peak / 1500 + 1 : peak / 220 + 1;        /* 35 ms, 5 ms */
    p->rel = snd == S_FLUTE ? peak / 5000 + 1 : snd == S_BELL ? peak / 200 + 1 : peak / 2600 + 1;
    p->env = snd == S_BUZZ ? 12000 : 32767;
    p->on = 1;
}
static void voice_block(voice_t *v)             /* once a block: what moves slowly */
{
    if (v->wait) return;
    if (v->snd == S_BELL) {
        v->env -= (v->env * 11) >> 8;
        if (v->gate) { v->gate -= (v->gate >> (v->rls ? 2 : 5)) + 1; if (v->gate < 0) v->gate = 0; }
    } else if (v->snd == S_BUZZ)
        v->env -= (v->env - 3110) >> 3;         /* the filter closes: 3.2 kHz to 700 Hz */
}
#define ENV() do { if (amp < g) { amp += atk; if (amp > g) amp = g; } \
                   else if (amp > g) { amp -= rel; if (amp < g) amp = g; } } while (0)
#define MIX(s) do { out[2u * i] += (s); out[2u * i + 1u] += (s); } while (0)
static void voice_render(voice_t *v, int32_t *out, uint32_t n)
{
    uint32_t i = 0, ph = v->ph, ph2 = v->ph2, inc = v->inc, inc2 = v->inc2;
    int32_t amp = v->amp, g = v->gate, lp = v->lp, lp2 = v->lp2, atk = v->atk, rel = v->rel, k = v->env, s, x;
    if (v->wait) {                              /* it starts inside this block, or a later one */
        if (v->wait >= n) { v->wait -= n; return; }
        i = v->wait; v->wait = 0;
    }
    switch (v->snd) {
    case S_BEEP:                                /* a square, its edge rounded */
        for (; i < n; i++) {
            ENV(); ph += inc;
            s = ph & 0x80000000u ? -amp : amp;
            lp += ((s - lp) * 9500) >> 15;
            MIX(lp);
        }
        break;
    case S_FLUTE:                               /* a triangle with a slow vibrato */
        inc += (uint32_t)(((int32_t)(inc >> 15) * sine(lfo_ph)) >> 8);
        for (; i < n; i++) {
            ENV(); ph += inc;
            x = (int32_t)ph >> 16; x = (x < 0 ? -x : x) - 16384;
            s = (x * amp) >> 14;
            MIX(s);
        }
        break;
    case S_BUZZ:                                /* a saw through a filter that closes */
        for (; i < n; i++) {
            ENV(); ph += inc;
            s = (((int32_t)ph >> 16) * amp) >> 15;
            lp += ((s - lp) * k) >> 15; lp2 += ((lp - lp2) * k) >> 15;
            MIX(lp2);
        }
        break;
    case S_BELL:                                /* two sines, one bending the other: the first taste of FM */
        for (; i < n; i++) {
            ENV(); ph += inc; ph2 += inc2;
            x = ((sine(ph2) * k) >> 15) * 13107;
            s = (sine(ph + (uint32_t)x) * amp) >> 15;
            MIX(s);
        }
        break;
    default:                                    /* S_BASS: a triangle with a little square, dull */
        for (; i < n; i++) {
            ENV(); ph += inc;
            x = (int32_t)ph >> 16; x = (x < 0 ? -x : x) - 16384;
            s = ((x * amp) >> 14) + (ph & 0x80000000u ? -((amp * 56) >> 8) : (amp * 56) >> 8);
            lp += ((s - lp) * 2900) >> 15;
            MIX(lp);
        }
    }
    v->ph = ph; v->ph2 = ph2; v->amp = amp; v->lp = lp; v->lp2 = lp2;
    if (!amp && !g) v->on = 0;
}

/* the drums: one voice each, made of a swept sine or of filtered noise. Levels and pitches move every 16 frames */
typedef struct { uint32_t ph, inc, inc_end, tph, tinc, t, wait; int32_t a, a2, pk, lp, lp2; uint8_t on; } drum_t;
static drum_t drum[NDRUM];
static uint32_t nz_seed = 0x2545F491u;
static const int16_t DPEAK[NDRUM] = {14000, 9000, 8000, 7500, 4500, 4000};

static void drum_trig(uint32_t d, uint32_t wait, uint32_t live)
{
    drum_t *q = &drum[d % NDRUM];
    int32_t pk = trk_gain(0, DPEAK[d % NDRUM], live);
    if (pk <= 0) return;
    q->t = 0; q->wait = wait; q->ph = q->tph = 0; q->lp = q->lp2 = 0;
    q->pk = pk << 8; q->a = pk << 8; q->a2 = 0;
    switch (d % NDRUM) {
    case 0: q->inc = HZ(165); q->inc_end = HZ(46); break;
    case 1: q->inc = HZ(230); q->inc_end = HZ(115); break;
    case 2: q->a2 = (pk * 140) & ~0xFF; q->tinc = HZ(195); q->inc_end = HZ(140); break;
    default: break;
    }
    q->on = 1;
}
static void drum_render(uint32_t d, int32_t *out, uint32_t n)
{
    drum_t *q = &drum[d];
    uint32_t i = 0;
    int32_t s, nz, x;
    if (q->wait) {
        if (q->wait >= n) { q->wait -= n; return; }
        i = q->wait; q->wait = 0;
    }
    for (; i < n; i++) {
        if (!(q->t++ & 15u)) {                  /* every 16 frames */
            switch (d) {
            case 0: case 1: q->inc -= (q->inc - q->inc_end) >> 6; q->a -= q->a >> 7; break;
            case 2: q->a -= q->a >> 6; q->a2 -= q->a2 >> 5; q->tinc -= (q->tinc - q->inc_end) >> 5; break;
            case 3:                             /* a clap is three quick bursts, then the tail */
                if (q->t == 529u || q->t == 1057u) q->a = q->pk;
                else q->a -= q->a >> (q->t < 1057u ? 4 : 6);
                break;
            case 4: q->a -= q->a >> 4; break;
            default: q->a -= q->a >> 7; break;
            }
            if (q->a < 256 && q->a2 < 256 && (d != 3u || q->t > 1057u)) { q->on = 0; return; }
        }
        if (d < 2u) {
            q->ph += q->inc;
            s = (sine(q->ph) * (q->a >> 8)) >> 15;
        } else {
            nz_seed ^= nz_seed << 13; nz_seed ^= nz_seed >> 17; nz_seed ^= nz_seed << 5;
            nz = (int32_t)nz_seed >> 16;
            if (d == 2u) {                      /* noise around 1.9 kHz, and a short falling tone */
                q->lp += ((nz - q->lp) * 11400) >> 15; q->lp2 += ((nz - q->lp2) * 3950) >> 15;
                q->tph += q->tinc;
                x = (int32_t)q->tph >> 16; x = (x < 0 ? -x : x) - 16384;
                s = (((q->lp - q->lp2) * (q->a >> 8)) >> 14) + ((x * (q->a2 >> 8)) >> 14);
            } else if (d == 3u) {               /* noise around 1.3 kHz */
                q->lp += ((nz - q->lp) * 8815) >> 15; q->lp2 += ((nz - q->lp2) * 3110) >> 15;
                s = ((q->lp - q->lp2) * (q->a >> 8)) >> 14;
            } else {                            /* the hats: only the top of the noise */
                q->lp += ((nz - q->lp) * (d == 4u ? 20680 : 19800)) >> 15;
                s = ((nz - q->lp) * (q->a >> 8)) >> 15;
            }
        }
        MIX(s);
    }
}

/* the main loop asks for live notes here; the interrupt takes them at the start of its block */
enum { EV_ON = 1, EV_OFF, EV_ALL_OFF };
typedef struct { uint8_t type, trk, note, x; } ev_t;
static ev_t ev_q[32];
static volatile uint32_t ev_w, ev_r;
static void ev_put(uint32_t type, uint32_t trk, uint32_t note)
{
    uint32_t w = ev_w;
    if (w - ev_r >= 32u) return;                /* (full: a note is lost, nothing breaks) */
    ev_q[w & 31u].type = (uint8_t)type; ev_q[w & 31u].trk = (uint8_t)trk; ev_q[w & 31u].note = (uint8_t)note;
    ev_w = w + 1u;
}
static void ev_take(void)
{
    uint32_t v;
    while (ev_r != ev_w) {
        ev_t e = ev_q[ev_r & 31u];
        ev_r++;
        if (e.type == EV_ON) {
            if (e.trk >= NTRK) continue;
            if (!e.trk) drum_trig(e.note, 0, 1); else voice_start(e.trk, e.note, 0, 0, 1);
        } else if (e.type == EV_OFF) {
            for (v = 0; v < NV; v++)
                if (voice[v].on && voice[v].live && voice[v].trk == e.trk && voice[v].note == e.note)
                    voice_release(&voice[v]);
        } else {
            for (v = 0; v < NV; v++) { voice[v].gate = 0; voice[v].live = 0; voice[v].ticks = 0; voice[v].rls = 1; }
            for (v = 0; v < NDRUM; v++) drum[v].on = 0;
        }
    }
}

/* the sequencer. The main loop writes what to play, the interrupt writes where it is */
static volatile uint8_t sq_song, sq_slot_req, sq_pat_req;   /* the song or one pattern; where the song starts; the pattern */
static volatile uint8_t sq_step = 0xFF, sq_pat, sq_slot;    /* the step that sounds (0xFF: stopped), its pattern, its slot */
static volatile uint32_t sq_tick;

static void seq_tick(uint32_t tick, uint32_t ofs)           /* 24 times a quarter while the transport runs */
{
    uint32_t v, t, i, step, cnt, slot;
    const pat_t *p;
    for (v = 0; v < NV; v++)                    /* the notes that are over */
        if (voice[v].on && voice[v].ticks && !--voice[v].ticks) voice_release(&voice[v]);
    sq_tick = tick;
    if (tick % 6u) return;
    step = tick / 6u % NSTEP;
    if (!step) {                                /* a bar begins: the next slot of the song, or the pattern on the screen */
        uint32_t len = song.chain_len ? song.chain_len : 1u;
        slot = !tick ? sq_slot_req : sq_slot + 1u;
        if (slot >= len) slot = 0;
        sq_slot = (uint8_t)slot;
        sq_pat = sq_song ? song.chain[slot] % NPAT : sq_pat_req % NPAT;
    }
    sq_step = (uint8_t)step;
    p = &song.p[sq_pat];
    for (t = 0; t < NTRK; t++) {
        if (!song.lvl[t]) continue;
        cnt = p->cnt[t] > MAXN ? MAXN : p->cnt[t];
        for (i = 0; i < cnt; i++) {
            note_t q = p->n[t][i];
            if (q.s != step) continue;
            if (q.x) { song.p[sq_pat].n[t][i].x = 0; continue; }
            if (!t) drum_trig(q.n, ofs, 0); else voice_start(t, q.n, ofs, (uint32_t)q.l * 6u - 1u, 0);
        }
    }
}
#define CLOCK_TICK(tick, ofs) seq_tick(tick, ofs)
#include "kit_clock.h"

static void app_audio(int32_t *out, uint32_t n)
{
    static uint32_t was_run;
    uint32_t v;
    ev_take();
    clock_audio(n);                             /* the transport first: its ticks for this block */
    if (was_run && !clk_run) {                  /* stopped: what the sequencer started ends */
        for (v = 0; v < NV; v++)
            if (voice[v].on && !voice[v].live) voice_release(&voice[v]);
        sq_step = 0xFF;
    }
    was_run = clk_run;
    lfo_ph += 129646000u;                       /* the flute's vibrato: 5.2 Hz (a block is 256 frames) */
    for (v = 0; v < NV; v++)
        if (voice[v].on) { voice_block(&voice[v]); voice_render(&voice[v], out, n); }
    for (v = 0; v < NDRUM; v++)
        if (drum[v].on) drum_render(v, out, n);
}
static int quiet(void)                          /* nothing sounds, not even a release */
{
    uint32_t v;
    for (v = 0; v < NV; v++) if (voice[v].on) return 0;
    for (v = 0; v < NDRUM; v++) if (drum[v].on) return 0;
    return ev_r == ev_w;
}

/* ---- what the player sees and does */
enum { V_TRACKS, V_EDIT, V_SONG };
static struct {
    uint8_t view, trk, pat, cur, slot, len, rec;
    uint8_t top[NTRK], last[NTRK];              /* the editor: the top row's note, the last note played (255: none) */
    uint8_t fit_trk, fit_pat;
} ui = {V_TRACKS, 2, 0, 0, 0, 2, 0, {0, 47, 71, 59}, {255, 255, 255, 255}, 255, 255};
static uint32_t redraw = 1, dirty, t_change, save_req;
static char toast[32];
static uint32_t toast_until;

/* MIDI in plays the selected track (kit_midi.h has taken the channel and the pedal) */
static uint32_t midi_held[4];
static uint8_t midi_trk[128];
static void midi_note(uint32_t on, uint32_t note)
{
    note &= 127u;
    if (on) {
        midi_held[note >> 5] |= 1u << (note & 31u);
        midi_trk[note] = ui.trk;
        ev_put(EV_ON, ui.trk, ui.trk ? note : note % NDRUM);
    } else if (midi_held[note >> 5] >> (note & 31u) & 1u) {
        midi_held[note >> 5] &= ~(1u << (note & 31u));
        ev_put(EV_OFF, midi_trk[note], note);
    }
}
#define MIDI_NOTE(on, note, vel) midi_note(on, note)
#define MIDI_PANIC() ev_put(EV_ALL_OFF, 0, 0)
#include "kit_midi.h"
#include "kit_mirror.h"                         /* FM-1 Mirror: the screen on a computer */
#define BACKUP_STOP() (ev_put(EV_ALL_OFF, 0, 0), clock_stop())
#include "kit_backup.h"                         /* the song to a file on the computer and back */

static int black(uint32_t note) { return (0x54Au >> (note % 12u)) & 1u; }
static char *put(char *p, const char *a) { while (*a) *p++ = *a++; *p = 0; return p; }
static char *put_u(char *p, uint32_t v)
{
    char b[10];
    uint32_t n = 0;
    do { b[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (n) *p++ = b[--n];
    *p = 0;
    return p;
}
static void say(const char *s)                  /* a short word in the middle of the screen, for a moment */
{
    uint32_t i;
    for (i = 0; i < sizeof toast - 1u && s[i]; i++) toast[i] = s[i];
    toast[i] = 0;
    toast_until = fm1_ms + 1300u;
    redraw = 1;
}
static void say_u(const char *a, uint32_t v) { char s[32]; put_u(put(s, a), v); say(s); }
static void say_s(const char *a, const char *b) { char s[40]; put(put(s, a), b); say(s); }
static void edited(void) { dirty = 1; t_change = fm1_ms; redraw = 1; }
static int32_t clampi(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }

/* undo: the pattern that is about to change, and the chain, eight times back */
#define UNDO_N 8u
static struct { uint8_t pat, chain_len, chain[CHAIN_MAX]; pat_t d; } undo_buf[UNDO_N];
static uint32_t undo_cnt, undo_pos;
static void undo_push(uint32_t pat)
{
    uint32_t i, k = undo_pos % UNDO_N;
    undo_buf[k].pat = (uint8_t)pat;
    undo_buf[k].chain_len = song.chain_len;
    for (i = 0; i < CHAIN_MAX; i++) undo_buf[k].chain[i] = song.chain[i];
    undo_buf[k].d = song.p[pat];
    undo_pos++;
    if (undo_cnt < UNDO_N) undo_cnt++;
}
static void undo_pop(void)
{
    uint32_t i, k;
    if (!undo_cnt) { say("NOTHING TO UNDO"); return; }
    undo_pos--; undo_cnt--;
    k = undo_pos % UNDO_N;
    song.p[undo_buf[k].pat] = undo_buf[k].d;
    for (i = 0; i < CHAIN_MAX; i++) song.chain[i] = undo_buf[k].chain[i];
    song.chain_len = undo_buf[k].chain_len;
    if (ui.slot > song.chain_len) ui.slot = song.chain_len;
    ui.fit_pat = 255;
    edited();
    say("UNDONE");
}

/* the editor's window: twelve rows, where the pattern's notes are */
static void fit_window(uint32_t t)
{
    const pat_t *p = &song.p[ui.pat];
    uint32_t i, lo = 255, hi = 0;
    if (!t) return;
    for (i = 0; i < p->cnt[t]; i++) {
        if (p->n[t][i].n < lo) lo = p->n[t][i].n;
        if (p->n[t][i].n > hi) hi = p->n[t][i].n;
    }
    if (lo > hi) ui.top[t] = (uint8_t)clampi(71 + 12 * song.oct[t], 23, 119);
    else ui.top[t] = (uint8_t)clampi(hi - lo <= 11u ? (int32_t)(hi + (11u - (hi - lo)) / 2u) : (int32_t)hi, 23, 119);
}
static void ensure_visible(uint32_t t, uint32_t n)
{
    if (!t) return;
    if (n > ui.top[t]) ui.top[t] = (uint8_t)n;
    else if (n + 11u < ui.top[t]) ui.top[t] = (uint8_t)(n + 11u);
}

/* the keys */
static const uint8_t WIDX[27] = {0, 0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 7, 7, 8, 8, 9, 9, 10, 11, 11, 12, 12, 13, 14, 14, 15};
static uint32_t key_value(uint32_t k)           /* what key k plays on the selected track: a drum, or a note */
{
    if (!ui.trk) return WIDX[k] % NDRUM;
    return (uint32_t)clampi((int32_t)(KEY0 + k) + 12 * song.oct[ui.trk], 12, 119);
}
static struct { uint8_t on, trk, n, rec, rs, rpat; uint32_t t0; } held[27];
static uint32_t nheld, pending_adv;

static void key_down(uint32_t k)
{
    uint32_t t = ui.trk, n = key_value(k);
    int i;
    if (held[k].on) return;
    held[k].on = 1; held[k].trk = (uint8_t)t; held[k].n = (uint8_t)n; held[k].rec = 0;
    nheld++;
    ev_put(EV_ON, t, n);
    ui.last[t] = (uint8_t)n;
    ensure_visible(t, n);
    if (ui.rec && clk_run && sq_step < NSTEP) { /* recording: at the step that sounds now, or the next if it is nearer */
        uint32_t tick = sq_tick, tb = tick % 96u, st = (tb + 3u) / 6u % NSTEP, pat = sq_pat;
        pat_t *p = &song.p[pat];
        undo_push(pat);
        if ((i = note_find(p, t, st, n)) >= 0) note_del(p, t, (uint32_t)i);
        if (note_add(p, t, st, 1, n, tb % 6u >= 3u) < 0) say("PATTERN IS FULL");
        held[k].rec = 1; held[k].rs = (uint8_t)st; held[k].rpat = (uint8_t)pat; held[k].t0 = tick;
        edited();
    } else if (ui.view == V_EDIT) {             /* step by step: at the cursor */
        pat_t *p = &song.p[ui.pat];
        uint32_t l = t ? ui.len : 1u;
        if (l > NSTEP - ui.cur) l = NSTEP - ui.cur;
        undo_push(ui.pat);
        if ((i = note_find(p, t, ui.cur, n)) >= 0) note_del(p, t, (uint32_t)i);
        else if (note_add(p, t, ui.cur, l, n, 0) >= 0) pending_adv = 1;
        else say("PATTERN IS FULL");
        edited();
    }
    redraw = 1;
}
static void key_up(uint32_t k)
{
    if (!held[k].on) return;
    held[k].on = 0;
    nheld--;
    ev_put(EV_OFF, held[k].trk, held[k].n);
    if (held[k].rec && held[k].trk) {           /* a recorded note is as long as the key was held */
        pat_t *p = &song.p[held[k].rpat];
        int i = note_find(p, held[k].trk, held[k].rs, held[k].n);
        if (i >= 0) {
            uint32_t l = (sq_tick - held[k].t0 + 3u) / 6u;
            p->n[held[k].trk][i].l = (uint8_t)clampi((int32_t)l, 1, (int32_t)(NSTEP - held[k].rs));
            edited();
        }
    }
    if (pending_adv && !nheld) {                /* all keys up: the cursor moves on, so a chord lands on one step */
        pending_adv = 0;
        if (ui.view == V_EDIT) ui.cur = (uint8_t)((ui.cur + (ui.trk ? ui.len : 1u)) % NSTEP);
    }
    redraw = 1;
}

/* the buttons */
static void erase_tap(void)
{
    if (ui.view == V_EDIT) {
        pat_t *p = &song.p[ui.pat];
        uint32_t t = ui.trk, i, hit = 0;
        for (i = 0; i < p->cnt[t]; i++)
            if (p->n[t][i].s <= ui.cur && ui.cur < (uint32_t)p->n[t][i].s + p->n[t][i].l) hit = 1;
        if (!hit) { say("NOTHING HERE"); return; }
        undo_push(ui.pat);
        for (i = p->cnt[t]; i-- > 0u;)
            if (p->n[t][i].s <= ui.cur && ui.cur < (uint32_t)p->n[t][i].s + p->n[t][i].l) note_del(p, t, i);
        edited();
    } else if (ui.view == V_SONG) {
        uint32_t i;
        if (ui.slot >= song.chain_len) return;
        if (song.chain_len <= 1u) { say("A SONG NEEDS ONE BAR"); return; }
        undo_push(ui.pat);
        for (i = ui.slot; i + 1u < song.chain_len; i++) song.chain[i] = song.chain[i + 1u];
        song.chain_len--;
        if (ui.slot >= song.chain_len) ui.slot = (uint8_t)(song.chain_len - 1u);
        edited();
    } else say("HOLD ARP TO CLEAR TRACK");
}
static void erase_hold(void)
{
    if (ui.view == V_SONG) return;
    if (!song.p[ui.pat].cnt[ui.trk]) { say("TRACK IS EMPTY"); return; }
    undo_push(ui.pat);
    song.p[ui.pat].cnt[ui.trk] = 0;
    edited();
    say_s("CLEARED ", TNAME[ui.trk]);
}
static void copy_pattern(void)
{
    uint32_t i, t, j = NPAT;
    char s[16] = "COPIED TO A";
    for (i = 1; i < NPAT && j == NPAT; i++) {
        uint32_t c = (ui.pat + i) % NPAT, n = 0;
        for (t = 0; t < NTRK; t++) n += song.p[c].cnt[t];
        if (!n) j = c;
    }
    if (j == NPAT) { say("NO EMPTY PATTERN"); return; }
    undo_push(j);
    song.p[j] = song.p[ui.pat];
    ui.pat = (uint8_t)j;
    s[10] = (char)('A' + j);
    edited();
    say(s);
}
static void octave(int32_t d)
{
    uint32_t t = ui.trk;
    int32_t o;
    char s[16] = "OCTAVE +0";
    if (!t) { say("DRUMS HAVE NO OCTAVE"); return; }
    o = clampi(song.oct[t] + d, -3, 2);
    if (o != song.oct[t]) {
        ui.top[t] = (uint8_t)clampi((int32_t)ui.top[t] + 12 * (o - song.oct[t]), 23, 119);
        song.oct[t] = (int8_t)o;
        edited();
    }
    s[7] = o < 0 ? '-' : '+'; s[8] = (char)('0' + (o < 0 ? -o : o));
    say(s);
}
static void btn_press(uint32_t b)
{
    switch (b) {
    case BTN_HOME: ui.view = V_TRACKS; break;
    case BTN_EDIT: ui.view = V_EDIT; break;
    case BTN_SEQ: ui.view = V_SONG; if (ui.slot > song.chain_len) ui.slot = song.chain_len; break;
    case BTN_PLAY:
        if (clk_run) clock_stop();
        else {
            sq_song = ui.view == V_SONG;
            sq_slot_req = ui.slot < song.chain_len ? ui.slot : (uint8_t)(song.chain_len - 1u);
            sq_pat_req = ui.pat;
            clock_start();
        }
        break;
    case BTN_REC: ui.rec ^= 1u; say(!ui.rec ? "REC OFF" : clk_run ? "REC ON: PLAY THE KEYS" : "REC ON: PRESS PLAY"); break;
    case BTN_SAVE: save_req = 1; if (clk_run || !quiet()) say("SAVES WHEN IT IS QUIET"); break;
    case BTN_SEL: copy_pattern(); break;
    case BTN_FX: undo_pop(); break;
    case BTN_OCT_DOWN: octave(-1); break;
    case BTN_OCT_UP: octave(1); break;
    default: say("NOT USED YET"); break;       /* ENV, LFO, GLO */
    }
    redraw = 1;
}

/* the knobs */
static const uint8_t LENS[5] = {1, 2, 4, 8, 16};
static void enc_turn(uint32_t enc, int32_t d)
{
    uint32_t t = ui.trk, i;
    int32_t v;
    switch (enc) {
    case ENC_SELECT:
        if (ui.view == V_TRACKS) ui.trk = (uint8_t)clampi((int32_t)t + d, 0, 3);
        else if (ui.view == V_EDIT) ui.cur = (uint8_t)(((int32_t)ui.cur + d) & 15);
        else ui.slot = (uint8_t)clampi((int32_t)ui.slot + d, 0, song.chain_len < CHAIN_MAX ? song.chain_len : CHAIN_MAX - 1);
        break;
    case ENC_ALGORITHM:
        if (ui.view != V_SONG) { ui.trk = (uint8_t)clampi((int32_t)t + d, 0, 3); break; }
        /* fall through: in the song it changes the slot, as PRESETS */
    case ENC_PRESETS:
        if (ui.view == V_SONG) {
            undo_push(ui.pat);
            if (ui.slot >= song.chain_len) { if (song.chain_len < CHAIN_MAX) { song.chain[song.chain_len] = ui.pat; song.chain_len++; } }
            else song.chain[ui.slot] = (uint8_t)(((int32_t)song.chain[ui.slot] + d) & 7);
            edited();
        } else if (clk_run && sq_song) say("STOP THE SONG FIRST");
        else ui.pat = (uint8_t)(((int32_t)ui.pat + d) & 7);
        break;
    case ENC_KNOB1:
        for (i = 0; i < 4u && LENS[i] != ui.len; i++) {}
        ui.len = LENS[clampi((int32_t)i + d, 0, 4)];
        if (ui.view == V_EDIT && t) {           /* the notes that start at the cursor follow */
            pat_t *p = &song.p[ui.pat];
            uint32_t any = 0;
            for (i = 0; i < p->cnt[t]; i++) any |= p->n[t][i].s == ui.cur;
            if (any) {
                undo_push(ui.pat);
                for (i = 0; i < p->cnt[t]; i++)
                    if (p->n[t][i].s == ui.cur)
                        p->n[t][i].l = (uint8_t)(ui.len > NSTEP - ui.cur ? NSTEP - ui.cur : ui.len);
                edited();
            }
        }
        say_u("LENGTH ", ui.len);
        break;
    case ENC_KNOB2:
        v = clampi((int32_t)song.tempo + d * 2, 60, 200);
        if (v != song.tempo) { song.tempo = (uint8_t)v; clk_tempo = (uint32_t)v; edited(); }
        say_u("TEMPO ", song.tempo);
        break;
    case ENC_KNOB3:
        if (!t) { say("ONE DRUM KIT FOR NOW"); break; }
        v = ((int32_t)song.snd[t] + d) % (int32_t)NSND;
        song.snd[t] = (uint8_t)(v < 0 ? v + (int32_t)NSND : v);
        edited();
        say_s("SOUND ", SNAME[song.snd[t]]);
        break;
    case ENC_KNOB4: {
        char s[24];
        song.lvl[t] = (uint8_t)clampi((int32_t)song.lvl[t] + d, 0, 8);
        edited();
        put_u(put(put(s, TNAME[t]), " LEVEL "), song.lvl[t]);
        say(s);
        break;
    }
    default: break;
    }
    redraw = 1;
}

/* ---- the screen: a view is drawn whole into the canvas, then sent */
#define T_BG RGB(0, 0, 0)
#define T_LANE RGB(20, 20, 20)
#define T_SEL RGB(38, 38, 38)
#define T_LINE RGB(42, 42, 42)
#define T_BEAT RGB(64, 64, 64)
#define T_FG RGB(242, 242, 242)
#define T_DIM RGB(154, 154, 154)
#define T_REC RGB(255, 92, 92)
#define T_ROWW RGB(28, 28, 28)
#define T_ROWB RGB(12, 12, 12)
#define T_CURW RGB(58, 58, 58)
#define T_CURB RGB(40, 40, 40)
#define T_KEYW RGB(201, 206, 214)
#define T_KEYB RGB(42, 42, 42)
static const uint16_t TCOL[NTRK] = {RGB(245, 179, 53), RGB(79, 163, 255), RGB(255, 95, 162), RGB(151, 117, 250)};
static const uint16_t PCOL[NPAT] = {RGB(255, 107, 107), RGB(255, 169, 77), RGB(255, 212, 59), RGB(105, 219, 124),
                                    RGB(56, 217, 169), RGB(77, 171, 247), RGB(151, 117, 250), RGB(247, 131, 172)};
#define GX 48                                   /* the grid: 16 steps of 12 px from x = 48 */
#define SW 12

static void txt(int32_t x, int32_t y, const char *s, uint16_t c) { cv_text(x, y, &FONT_S, s, c); }
static void txt_r(int32_t xr, int32_t y, const char *s, uint16_t c) { cv_text(xr - text_w(&FONT_S, s), y, &FONT_S, s, c); }
static void box_frame(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c, int32_t t)
{
    cv_rect(x, y, w, t, c); cv_rect(x, y + h - t, w, t, c);
    cv_rect(x, y, t, h, c); cv_rect(x + w - t, y, t, h, c);
}
/* the smallest letters: 3 x 5 dots, for the digits, C and # (z: the size of a dot) */
static void tiny(int32_t x, int32_t y, const char *s, uint16_t c, int32_t z)
{
    static const char CH[] = "0123456789C#";
    static const uint16_t G[12] = {075557, 026227, 071747, 071717, 055711, 074717, 074757, 071111, 075757, 075717,
                                   074447, 057575};   /* five rows of three dots, the top row first (octal) */
    for (; *s; s++, x += 4 * z) {
        uint32_t i, r, k;
        for (i = 0; i < 12u && CH[i] != *s; i++) {}
        if (i == 12u) continue;
        for (r = 0; r < 5u; r++)
            for (k = 0; k < 3u; k++)
                if (G[i] >> (12u - 3u * r + 2u - k) & 1u) cv_rect(x + (int32_t)k * z, y + (int32_t)r * z, z, z, c);
    }
}
/* the drums as pictures of 11 x 11 dots, low to high: kick, tom, snare, clap, closed hat, open hat. Stand-ins,
 * drawn here by hand, until the design's icons arrive: a picture is eleven strings, '#' a dot */
static const char *const DICON[NDRUM][11] = {
    {"...#####...", "..#.....#..", ".#..###..#.", "#..#####..#", "#..#####..#", "#..#####..#",
     ".#..###..#.", "..#.....#..", "...#####...", "..#.....#..", ".##.....##."},
    {"..#######..", ".#.......#.", "#.........#", "###########", "#.........#", "#.........#",
     "#.........#", "#.........#", "#.........#", ".#.......#.", "..#######.."},
    {"#.........#", ".#.......#.", "..#.....#..", "...#...#...", "....#.#....", "..#######..",
     ".#.......#.", ".#.#.#.#.#.", ".#.......#.", ".#.......#.", "..#######.."},
    {"....#.#....", "..#.#.#.#..", "..#.#.#.#..", "..#.#.#.#..", "#.#.#.#.#..", "#.#######..",
     "#.#######..", ".########..", "..#######..", "...#####...", "...#####..."},
    {".....#.....", ".....#.....", "..#######..", "###########", "..#######..", ".....#.....",
     ".....#.....", ".....#.....", ".....#.....", "...#####...", "..#######.."},
    {".....#.....", "..#######..", "###########", "...........", "...........", "###########",
     "..#######..", ".....#.....", ".....#.....", "...#####...", "..#######.."},
};
static void icon(int32_t x, int32_t y, uint32_t d, uint16_t c, int32_t z)   /* z: the size of a dot */
{
    uint32_t r, k;
    for (r = 0; r < 11u; r++)
        for (k = 0; k < 11u; k++)
            if (DICON[d % NDRUM][r][k] == '#') cv_rect(x + (int32_t)k * z, y + (int32_t)r * z, z, z, c);
}
static void pat_box(int32_t x, int32_t y, uint32_t p)
{
    char s[2] = {(char)('A' + p), 0};
    cv_rect(x, y, 32, 32, PCOL[p % NPAT]);
    cv_text(x + 8, y, &FONT_L, s, C_BLACK);
}
static void tempo_r(void) { char s[16]; put_u(put(s, "TEMPO "), song.tempo); txt_r(240, 0, s, T_FG); }
static int playing_here(void) { return clk_run && sq_step < NSTEP && sq_pat == ui.pat; }

static void draw_tracks(void)
{
    const pat_t *q = &song.p[ui.pat];
    char s[32];
    uint32_t t, i, b;
    pat_box(0, 0, ui.pat);
    txt(40, 0, "TRACKS", T_FG);
    if (!clk_run) txt(40, 16, "STOPPED", T_DIM);
    else if (!sq_song) txt(40, 16, "LOOP", T_FG);
    else { put_u(put(put_u(put(s, "SONG "), sq_slot + 1u), "/"), song.chain_len); txt(40, 16, s, T_FG); }
    tempo_r();
    if (ui.rec) { cv_rect(226, 20, 10, 10, T_REC); txt_r(222, 16, "REC", T_REC); }
    for (t = 0; t < NTRK; t++) {
        int32_t y0 = 36 + (int32_t)t * 40, h = 38;
        uint16_t col = song.lvl[t] ? TCOL[t] : T_DIM;
        cv_rect(0, y0, 240, h, t == ui.trk ? T_SEL : T_LANE);
        cv_rect(0, y0, 3, h, TCOL[t]);
        txt(8, y0 + 11, TNAME[t], t == ui.trk ? T_FG : T_DIM);
        for (b = 0; b < 4u; b++) cv_rect(GX + (int32_t)b * 48, y0, 1, h, T_BEAT);
        if (!t) {                               /* the drums: a picture a hit, in three bands (low, middle, high) */
            uint8_t at[NSTEP] = {0};            /* the drums that hit on each step */
            uint32_t st, d;
            for (i = 0; i < q->cnt[0]; i++) at[q->n[0][i].s % NSTEP] |= (uint8_t)(1u << q->n[0][i].n % NDRUM);
            for (st = 0; st < NSTEP; st++) {
                uint32_t used = 0;
                for (d = 0; d < NDRUM; d++) {
                    uint32_t band = d / 2u, k;
                    if (!(at[st] >> d & 1u)) continue;
                    for (k = 0; k < 2u && used >> band & 1u; k++) band = (band + 1u) % 3u;   /* its band is taken: the next */
                    if (used >> band & 1u) { cv_rect(GX + (int32_t)st * SW + 5, y0 + 1, 2, 2, T_FG); continue; }   /* a fourth: a dot */
                    used |= 1u << band;
                    icon(GX + (int32_t)st * SW + 1, y0 + 2 + (2 - (int32_t)band) * 12, d, col, 1);
                }
            }
        } else if (q->cnt[t]) {                 /* a pitched track: each note by its pitch between the lowest and the highest */
            int32_t lo = 255, hi = 0, span, base2;
            for (i = 0; i < q->cnt[t]; i++) {
                if (q->n[t][i].n < lo) lo = q->n[t][i].n;
                if (q->n[t][i].n > hi) hi = q->n[t][i].n;
            }
            span = hi - lo < 7 ? 7 : hi - lo;
            base2 = lo + hi - span;             /* twice the pitch at the lane's bottom */
            for (i = 0; i < q->cnt[t]; i++) {
                int32_t y = y0 + h - 7 - ((2 * q->n[t][i].n - base2) * (h - 10)) / (2 * span);
                cv_rect(GX + q->n[t][i].s * SW + 1, y, q->n[t][i].l * SW - 2, 4, col);
            }
        }
        if (t == ui.trk) box_frame(0, y0, 240, h, C_WHITE, 1);
    }
    if (playing_here()) cv_rect(GX + sq_step * SW, 36, 2, 158, C_WHITE);
    txt(0, 202, "SONG", T_DIM);
    for (i = 0; i < song.chain_len; i++) {
        int32_t x = GX + (int32_t)i * SW;
        s[0] = (char)('A' + song.chain[i]); s[1] = 0;
        cv_rect(x, 201, 11, 18, PCOL[song.chain[i] % NPAT]);
        cv_text(x + 2, 202, &FONT_S, s, C_BLACK);
        if (clk_run && sq_song && sq_slot == i) cv_rect(x, 220, 11, 2, C_WHITE);
    }
    put(put(s, "EDIT OPENS "), TNAME[ui.trk]);
    txt(0, 224, s, T_DIM);
}

static void draw_edit(void)
{
    static const char *const NAME[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    const pat_t *q = &song.p[ui.pat];
    uint32_t t = ui.trk, i, r, b, shown = 255, here = 0;
    int32_t gy = 36, gh = 168, rows = t ? 12 : 6, rh = t ? 14 : 28, top, cx = GX + ui.cur * SW;
    uint16_t col = TCOL[t];
    char s[32], *p;
    if (ui.fit_trk != t || ui.fit_pat != ui.pat) { fit_window(t); ui.fit_trk = (uint8_t)t; ui.fit_pat = ui.pat; }
    top = ui.top[t];
    cv_rect(0, 0, 4, 32, col);
    txt(8, 0, TNAME[t], T_FG);
    txt(8, 16, t ? SNAME[song.snd[t] % NSND] : "KIT", T_DIM);
    pat_box(64, 0, ui.pat);
    for (i = 0; i < q->cnt[t]; i++)             /* the note at the cursor (the highest), else the last one played */
        if (q->n[t][i].s <= ui.cur && ui.cur < (uint32_t)q->n[t][i].s + q->n[t][i].l && (!here || q->n[t][i].n > shown)) {
            shown = q->n[t][i].n; here = 1;
        }
    if (!here) shown = ui.last[t];
    if (shown != 255u) {
        if (!t) icon(216, 5, shown, here ? T_FG : T_DIM, 2);
        else {
            p = put(s, NAME[shown % 12u]);
            *p++ = (char)('0' + shown / 12u - 1u); *p = 0;
            cv_text(240 - text_w(&FONT_L, s), 0, &FONT_L, s, here ? T_FG : T_DIM);
        }
    }
    if (ui.rec) cv_rect(108, 11, 10, 10, T_REC);
    for (r = 0; r < (uint32_t)rows; r++) {
        int32_t y = gy + (int32_t)r * rh;
        if (!t) {
            uint32_t d = 5u - r;
            cv_rect(0, y, 240, rh - 1, r & 1u ? T_ROWB : T_ROWW);
            cv_rect(cx, y, SW, rh - 1, r & 1u ? T_CURB : T_CURW);
            icon(11, y + 2, d, shown == d ? T_FG : T_DIM, 2);   /* the drum of this row, large */
        } else {
            uint32_t n = (uint32_t)top - r;
            int bl = black(n);
            cv_rect(GX, y, 192, rh - 1, bl ? T_ROWB : T_ROWW);
            cv_rect(cx, y, SW, rh - 1, bl ? T_CURB : T_CURW);
            cv_rect(0, y, 44, rh - 1, bl ? T_KEYB : T_KEYW);       /* a small keyboard down the left edge */
            if (n % 12u == 0u) { s[0] = 'C'; s[1] = (char)('0' + n / 12u - 1u); s[2] = 0; tiny(4, y + 2, s, T_KEYB, 2); }
            if (n == shown) cv_rect(40, y, 4, rh - 1, col);
        }
    }
    for (b = 0; b <= 4u; b++) cv_rect(GX + (int32_t)b * 48 - (b == 4u), gy, 1, gh, T_BEAT);
    for (i = 0; i < q->cnt[t]; i++) {
        int32_t x = GX + q->n[t][i].s * SW + 1, n = q->n[t][i].n;
        if (!t) icon(x, gy + (5 - n) * rh + 8, (uint32_t)n, col, 1);
        else if (n > top) cv_rect(x, gy, 10, 2, col);              /* above the window, below it: a mark at the edge */
        else if (n + 11 < top) cv_rect(x, gy + gh - 3, 10, 2, col);
        else {
            int32_t y = gy + (top - n) * rh + 1;
            cv_rect(x, y, q->n[t][i].l * SW - 2, rh - 3, col);
            cv_rect(x, y, 2, rh - 3, T_FG);                        /* where it starts */
        }
    }
    box_frame(cx, gy, SW, gh, C_WHITE, 1);
    if (playing_here()) cv_rect(GX + sq_step * SW, gy, 2, gh, C_WHITE);
    for (b = 0; b < 4u; b++) { s[0] = (char)('1' + b); s[1] = 0; tiny(GX + (int32_t)b * 48 + 3, 208, s, T_DIM, 2); }
    cv_rect(cx + 2, 205, 8, 2, C_WHITE);
    s[0] = (char)('0' + (ui.cur + 1u) / 10u); s[1] = (char)('0' + (ui.cur + 1u) % 10u); s[2] = 0;
    txt_r(GX - 4, 204, s, T_FG);
    if (!t) txt(0, 224, "KEYS ADD HITS", T_DIM);
    else { put(put_u(put(s, "LEN "), ui.len), "  KEYS ADD NOTES"); txt(0, 224, s, T_DIM); }
}

static void draw_song(void)
{
    char s[32];
    uint32_t i, n = song.chain_len;
    cv_text(4, 0, &FONT_L, "SONG", T_FG);
    tempo_r();
    if (clk_run && sq_song) put_u(put(put_u(put(s, "BAR "), sq_slot + 1u), "/"), n);
    else put(put_u(s, n), " BARS");
    txt_r(240, 16, s, T_DIM);
    for (i = 0; i < CHAIN_MAX; i++) {
        int32_t x = 4 + (int32_t)(i % 4u) * 59, y = 38 + (int32_t)(i / 4u) * 46, w = 55, h = 42;
        if (i < n) {
            uint32_t p = song.chain[i] % NPAT;
            s[0] = (char)('A' + p); s[1] = 0;
            cv_rect(x, y, w, h, PCOL[p]);
            cv_text(x + 20, y + 5, &FONT_L, s, C_BLACK);
            put_u(s, i + 1u);
            tiny(x + 3, y + 3, s, C_BLACK, 1);
            if (clk_run && sq_song && sq_slot == i) cv_rect(x + 4, y + h - 6, w - 8, 3, C_BLACK);
        } else if (i == n) {
            box_frame(x, y, w, h, T_BEAT, 1);
            cv_text(x + 20, y + 5, &FONT_L, "+", T_DIM);
        } else box_frame(x, y, w, h, T_LINE, 1);
        if (i == ui.slot) box_frame(x - 2, y - 2, w + 4, h + 4, C_WHITE, 2);
    }
    txt(0, 224, ui.slot >= n ? "PRESETS ADDS A BAR" : "PRESETS CHANGES  ARP CUTS", T_DIM);
}

static uint32_t idle_ok;
static void app_idle(void)                      /* while the screen is sent: MIDI in keeps playing */
{
    if (idle_ok) midi_poll(1);
}
static void render(void)
{
    idle_ok = 1;
    cv_begin(240, 240, T_BG);
    if (ui.view == V_TRACKS) draw_tracks();
    else if (ui.view == V_EDIT) draw_edit();
    else draw_song();
    if ((int32_t)(toast_until - fm1_ms) > 0) {
        int32_t w = text_w(&FONT_S, toast) + 16, x = (240 - w) / 2, y = 106;
        cv_rect(x - 1, y - 1, w + 2, 26, C_WHITE);
        cv_rect(x, y, w, 24, T_BG);
        txt(x + 8, y + 4, toast, C_WHITE);
    }
    cv_blit(0, 0);
    idle_ok = 0;
}

static void leds(void)
{
    static uint32_t beat_seen, beat_t;
    const pat_t *p = &song.p[ui.pat];
    uint32_t k, i, t = ui.trk, glow = 0;
    if (ui.view == V_EDIT)                      /* the keys of the notes at the cursor glow */
        for (i = 0; i < p->cnt[t]; i++) {
            if (!(p->n[t][i].s <= ui.cur && ui.cur < (uint32_t)p->n[t][i].s + p->n[t][i].l)) continue;
            for (k = 0; k < 27u; k++)
                if (key_value(k) == p->n[t][i].n && (t || !black(KEY0 + k))) glow |= 1u << k;
        }
    for (k = 0; k < 27u; k++) {
        fm1_led_key(KEY_LED(k), held[k].on);
        fm1_led_key_glow(KEY_LED(k), glow >> k & 1u);
    }
    fm1_led_key(BTN_HOME, ui.view == V_TRACKS);
    fm1_led_key(BTN_EDIT, ui.view == V_EDIT);
    fm1_led_key(BTN_SEQ, ui.view == V_SONG);
    fm1_led_key(BTN_REC, ui.rec);
    if (clk_ui_beat != beat_seen) { beat_seen = clk_ui_beat; beat_t = fm1_ms; }   /* PLAY: out for a moment on each beat */
    fm1_led_key(BTN_PLAY, clk_run && fm1_ms - beat_t > 90u);
}

static void app_main(void)
{
    static const uint8_t ENCS[7] = {ENC_SELECT, ENC_ALGORITHM, ENC_PRESETS, ENC_KNOB1, ENC_KNOB2, ENC_KNOB3, ENC_KNOB4};
    uint32_t prev = 0, k, sig, drawn = ~0u, arp_down = 0, arp_done = 0, arp_t0 = 0;

    if (slot_load(0, &song, sizeof song) || !song_ok()) song_demo();   /* (a failed load leaves rubbish: start fresh) */
    clk_tempo = song.tempo;

    for (;;) {
        uint32_t keys, down, up, b, rel;
        int32_t e;
        if (mirror_poll()) redraw = 1;          /* FM-1 Mirror opened: everything drawn again */
        if (backup_poll()) { platform_poll(); continue; }   /* a restore from the backup page: nothing else runs */
        platform_poll();
        clock_poll();

        if (clk_run && sq_song && sq_step < NSTEP && ui.pat != sq_pat) { ui.pat = sq_pat; redraw = 1; }   /* the song leads */
        sq_pat_req = ui.pat;

        down = fm1_input_note_edges();          /* (a press shorter than a pass still counts) */
        keys = fm1_in.notes;
        down |= keys & ~prev;
        up = (prev | down) & ~keys;
        prev = keys;
        for (k = 0; k < 27u; k++) {
            if (down >> k & 1u) key_down(k);
            if (up >> k & 1u) key_up(k);
        }

        b = fm1_input_edges(&rel);
        for (k = 0; k < 14u; k++) {
            if (!(b >> k & 1u)) continue;
            if (k == BTN_ARP) { arp_down = 1; arp_done = 0; arp_t0 = fm1_ms; }   /* a tap erases, a hold clears: on the way up */
            else btn_press(k);
        }
        if (arp_down) {
            if (rel >> BTN_ARP & 1u) { arp_down = 0; if (!arp_done) erase_tap(); }
            else if (!arp_done && fm1_ms - arp_t0 > 700u) { arp_done = 1; erase_hold(); }
        }
        for (k = 0; k < 7u; k++)
            if ((e = fm1_enc_take(ENCS[k])) != 0) enc_turn(ENCS[k], e);

        midi_poll(0);
        leds();

        sig = sq_step | (uint32_t)sq_slot << 8 | (uint32_t)clk_run << 16 | (uint32_t)((int32_t)(toast_until - fm1_ms) > 0) << 17;
        if (sig != drawn) redraw = 1;
        if (redraw) { redraw = 0; drawn = sig; render(); }

        if ((dirty || save_req) && quiet() && !clk_run && (save_req || fm1_ms - t_change > 2000u)) {
            int bad = slot_save(0, &song, sizeof song);   /* (an erase stalls the sound and the clock: only when quiet) */
            if (save_req) say(bad ? "COULD NOT SAVE" : "SAVED");
            dirty = save_req = 0;
        }
    }
}
