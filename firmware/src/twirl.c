/* SPDX-License-Identifier: GPL-3.0-only */
/* Twirl: a friendly tracker for the M-VAVE FM-1. Copyright (C) 2026 euskali.
 * The name Twirl and its mark: additional terms under section 7 of the GPL, in LICENSING.md.
 * On Dinghy's platform (zvenson; Felucca: Leo Kuroshita; SLOOP: isod89), see LICENSING.md. The way this file polls,
 * talks to the audio interrupt and saves only when nothing sounds is Dinghy's dinghy.c.
 *
 * What it does is what prototype/index.html does (docs/TWIRL-DESIGN.md), and it looks as its design system has it
 * (design/, twirl_art.h):
 *
 *   5 tracks   DRUM, BASS, LEAD, KEYS, PAD; 8 patterns A..H of 16 steps; a song of up to 16 patterns in a row
 *   HOME       the tracks: time left to right, a lane a track, the notes drawn by their pitch
 *   EDIT       the selected track as piano-roll blocks: a key puts a note at the cursor (again: takes it away), the
 *              cursor moves on when the keys are let go
 *   SEQ        the song: PRESETS changes a slot, or adds one on the +; KNOB 3 its swing, KNOB 4 its scale
 *   PLAY       loops the pattern; from the song, plays the chain          REC   while it plays, the keys record
 *              (PLAY with REC on: a bar is counted in first, and a click keeps the beat while it records)
 *   ARP        erases at the cursor, held: the whole track                SEL   copies the pattern to the next empty one
 *   FX         undo                                                       SAVE  saves (and by itself, when it is quiet)
 *   SELECT     moves (lane, step, slot)   ALGORITHM  the track   PRESETS  the pattern   OCT- OCT+  the track's octave
 *   KNOB 1-4   note length, tempo, sound, track level
 *   ENV        the selected track's sound, to shape: KNOB 1-4 are how it starts, how long it rings, how bright it
 *              is and how much it wobbles; PRESETS picks another sound; LFO makes the wobble a siren's (and back)
 *   LFO        the songs, eight of them, a tile each; again: the one under the cursor is opened (a + : a new one).
 *              ARP held there erases a song, FX there brings the last one erased back, SEL there copies one
 *   GLO        the lessons: things to try one after the other, the hint line says each and its button blinks (the
 *              first one by itself until it has been finished once). Under them, PLAY ALONG: notes fall onto a
 *              keyboard and she plays them as they land, her song or an old tune
 *   ARP held while switching on, through the opening screen: back to new (the demo song alone, the first lesson)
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
#define NTRK 5u                                 /* 0 the drums, 1..4 pitched */
#define NPAT 8u
#define NSTEP 16u                               /* steps a bar (a pattern is 1, 2 or 4 bars: pat_steps) */
#define MAXBAR 4u
#define MAXSTEP (NSTEP * MAXBAR)
#define MAXN 64u                                /* notes a track in a pattern */
#define CHAIN_MAX 16u
#define NDRUM 10u                              /* kick, tom, snare, clap, hat, open hat; low tom, high tom, crash, ride */
#define NSND 25u
#define MY0 40u                                 /* the sounds kept, MY 1..8, are 40..47 in song.snd: room for more
                                                 * sounds before them without moving them again (from version 7) */
#define KEY0 53u                                /* key 0 = F3 */
#define SONG_VER 0x54570007u                    /* (2: a shape a track; 3: a wave and a slide a track; 4: six tracks,
                                                 * a pattern of 1, 2 or 4 bars; 5: BOT, so MY 1..8 are 23..30; 6: five
                                                 * tracks again, BELL gone, so each lane on the tracks is roomier; 7:
                                                 * SIREN, and MY 1..8 are MY0..: laid out as 6) */
#define SONG_VER6 0x54570006u
#define SONG_VER5 0x54570005u
#define SONG_VER4 0x54570004u
#define SONG_VER3 0x54570003u
#define SONG_VER2 0x54570002u

typedef struct { uint8_t s, l, n, x; } note_t;  /* step, length in steps, pitch (MIDI) or drum; x: X_REC just recorded,
                                                 * the sequencer leaves it out once (it sounded under the finger); X_LOUD
                                                 * an accent (kept with the song) */
#define X_REC 1u
#define X_LOUD 2u
typedef struct { uint8_t cnt[NTRK]; note_t n[NTRK][MAXN]; } pat_t;
typedef struct {
    uint32_t ver;
    uint8_t tempo, chain_len, snd[NTRK], lvl[NTRK];
    int8_t oct[NTRK];
    uint8_t scale, swing;                       /* the song's scale (SCALE: 0, all notes); its swing (0: none, up to
                                                 * SWING_MAX: the ticks the in-between steps come late). Both bytes were
                                                 * spare, so songs kept before have 0 here */
    uint8_t shp[NTRK][4];                       /* a pitched track's sound, shaped: how fast a note starts, how long it
                                                 * rings, how bright it is, how much it wobbles; each 0..8 */
    uint8_t chain[CHAIN_MAX];
    uint8_t bars[NPAT];                         /* each pattern's bars: 1, 2 or 4 (long patterns, from version 4) */
    pat_t p[NPAT];
    uint8_t wav[NTRK], sld[NTRK];               /* a pitched track's wave and slide (WAVE, SLIDE) */
    uint8_t pic, rsv[2];                        /* the song's picture on the songs' screen (SPIC; 0: none, its number).
                                                 * These three bytes were the struct's padding, so the layout is version
                                                 * 7's and songs kept before have 0 here */
} song_t;
static song_t song;
static uint32_t pat_steps(uint32_t i) { uint32_t b = song.bars[i % NPAT]; return (b == 2u || b == 4u ? b : 1u) * NSTEP; }

/* songs kept before version 4: four tracks, every pattern a bar; version 2 is version 3 but for its last 8 bytes */
#define NTRK3 4u
typedef struct { uint8_t cnt[NTRK3]; note_t n[NTRK3][MAXN]; } pat3_t;
typedef struct {
    uint32_t ver;
    uint8_t tempo, chain_len, snd[NTRK3], lvl[NTRK3];
    int8_t oct[NTRK3];
    uint8_t scale, swing, shp[NTRK3][4], chain[CHAIN_MAX];
    pat3_t p[NPAT];
    uint8_t wav[NTRK3], sld[NTRK3];
} song3_t;
/* songs of version 4 and 5: six tracks (BELL the sixth), laid out as song_t but for that */
#define NTRK5 6u
typedef struct { uint8_t cnt[NTRK5]; note_t n[NTRK5][MAXN]; } pat5_t;
typedef struct {
    uint32_t ver;
    uint8_t tempo, chain_len, snd[NTRK5], lvl[NTRK5];
    int8_t oct[NTRK5];
    uint8_t scale, swing, shp[NTRK5][4], chain[CHAIN_MAX], bars[NPAT];
    pat5_t p[NPAT];
    uint8_t wav[NTRK5], sld[NTRK5];
} song5_t;
static union { song3_t o3; song5_t o5; } old_song __attribute__((section(".pool")));   /* (one read, to be made a song of now) */

/* scales: on the song's screen KNOB 4 picks the song's scale. With one, a key not in it plays the scale's note just
 * below it, so whatever is played fits; the keys in it glow, and the editor's rows in it are the lighter ones. All of
 * them on C. A scale is its notes as bits, C the lowest */
static const struct { const char *name; uint16_t pcs; } SCALE[] = {
    {"ALL", 0xFFF},                             /* every note: as ever */
    {"HAPPY", 0x295},                           /* C D E G A: the major pentatonic */
    {"SAD", 0x4A9},                             /* C Eb F G Bb: the minor pentatonic */
    {"SPOOKY", 0x5B3},                          /* C Db E F G Ab Bb: the Phrygian dominant */
};
#define NSCALE (sizeof SCALE / sizeof SCALE[0])
#define SWING_MAX 3u                            /* swing: KNOB 3 on the song's screen. The second eighth of a beat comes
                                                 * 2 ticks of its 12 late (1: a little, 58 %), 4 (2: a shuffle, 67 %,
                                                 * triplets) or 6 (3: a hard one, 75 %): swing_late */
static uint32_t scale_in(uint32_t n) { return SCALE[song.scale % NSCALE].pcs >> (n % 12u) & 1u; }
static uint32_t scale_snap(uint32_t n) { while (!scale_in(n)) n--; return n; }   /* (C is in every one) */

_Static_assert(sizeof(song_t) <= SLOT_MAX, "the song fits a slot");
_Static_assert(sizeof(song_t) == 10360u, "a song is laid out as version 7 (the picture was padding)");

/* a song's picture, picked with KNOB 1 on the songs' screen while it is the open one: shown on its tile in place of
 * its big number */
static const char *const SPIC[] = {"NO PICTURE", "STAR", "HEART", "MOON", "FLOWER", "CAT", "UFO", "ROBOT", "SEAL",
                                   "BEE", "GAME", "ZAP", "NOTE"};   /* (their icons: SPIC_ICON, by draw_songs) */
#define NSPIC (sizeof SPIC / sizeof SPIC[0])

/* More than one song: one a slot (store.h has NSLOT of them), one of them open and worked on in `song`. What is not
 * a song's own is in the settings: which one is open, and the lessons gone through to their end (a bit each) */
#define NSONG NSLOT
#define SET_VER 0x54570101u
#define PREF_LONG 1u                            /* prefs.rsv[0]: long patterns (OCT- and OCT+ together): KNOB 1 on the
                                                 * song's screen gives a pattern 1, 2 or 4 bars */
typedef struct { uint32_t ver; uint8_t cur, learnt, rsv[2]; } set_t;
static set_t prefs = {SET_VER, 0, 0, {0, 0}};
static struct { uint8_t used, len, pic, chain[CHAIN_MAX]; } shelf[NSONG];    /* each saved song as the songs' screen shows it */
static song_t spare __attribute__((section(".pool")));  /* a second song: one read to be looked at, and the one erased
                                                         * last (FX on the songs' screen brings it back) */
static uint8_t gone_ok, gone_slot, set_dirty;

static const char *const TNAME[NTRK] = {"DRUM", "BASS", "LEAD", "KEYS", "PAD"};
/* The sounds. There are five ways of making one (the engines, further down), and a wave is one of them with a turn to
 * it (var) and a level. A sound is a wave, a slide, and the place its four shapes start from: so a new sound is a line
 * here, and costs no time. A track's own sound is kept in the song as its wave, its slide and its shape (song.wav,
 * song.sld, song.shp), and song.snd is only where it came from: one of these, or one saved (MY 1..8, further down).
 *   var, by engine:  BEEP  the part of the cycle the pulse is up, in 1/256 (0: half, a square)
 *                    BUZZ  not 0: a second saw beside the first, a little sharp
 *                    BELL  the second sine's pitch, in halves of the first's (7: 3.5 times); + FM_HELD: it does not
 *                          die away by itself, it is held as the others are
 *                    TAB   which table wave (TABW, further down: MUTE, REED, AAH, CLAV)
 *   a slide: a pitch that slides into the note. bend is where it starts, in 1/256 of the note's pitch above it (768:
 *            two octaves up; -128: an octave down); it gets there by 1/2^glide of what is left a block */
enum { S_BEEP, S_FLUTE, S_BUZZ, S_BELL, S_BASS, S_VOX, S_SYNC, S_TAB };
enum { SH_START, SH_RING, SH_BRIGHT, SH_WOBBLE };
#define FM_HELD 128u
typedef struct { const char *name; uint8_t eng, var; int16_t peak; } wave_t;
enum { WV_SQUARE, WV_PULSE, WV_THIN, WV_SOFT, WV_SAW, WV_SAWS, WV_BELL, WV_GLASS, WV_WOOD, WV_PLUCK, WV_ORGAN, WV_BASS, WV_VOX, WV_SYNC, WV_MUTE, WV_REED, WV_AAH, WV_CLAV };
static const wave_t WAVE[] = {                  /* (SELECT picks one on the sound's screen, in this order) */
    {"SQUARE", S_BEEP,  0,           3200},     /* a square, its edge rounded */
    {"PULSE",  S_BEEP,  64,          3000},     /* a quarter pulse: an old game console */
    {"THIN",   S_BEEP,  32,          3600},     /* an eighth pulse: through the nose */
    {"SOFT",   S_FLUTE, 0,           8000},     /* a triangle, some square in it when bright: a flute */
    {"SAW",    S_BUZZ,  0,           3600},     /* a saw through a filter that closes */
    {"SAWS",   S_BUZZ,  1,           5000},     /* two saws a little apart: they beat against each other */
    {"BELL",   S_BELL,  7,           6000},     /* two sines out of tune with each other, ringing on */
    {"GLASS",  S_BELL,  14,          5000},     /* the second 7 times up: glassy, high */
    {"WOOD",   S_BELL,  8,           7000},     /* 4 times up: a bar of wood struck */
    {"PLUCK",  S_BELL,  2,           6000},     /* the same pitch twice: bright as it is plucked, then plain */
    {"ORGAN",  S_BELL,  2 | FM_HELD, 5000},     /* the same, held: an organ's pipes */
    {"BASS",   S_BASS,  0,           9000},     /* a dull triangle with a little square */
    {"VOX",    S_VOX,   2,           5200},     /* a saw with a little breath in it, through a voice's resonances: a
                                                 * vowel (BRIGHT picks it, OO to EE) */
    {"SYNC",   S_SYNC,  0,           3000},     /* a saw made to start again with every cycle of the note while its own
                                                 * pitch sweeps up and settles (oscillator sync), with a square under
                                                 * it, through a fuzz pedal: a robot's guitar */
    {"MUTE",   S_TAB,   0,          10500},     /* a trumpet with a straight mute: drawn from its overtones, as measured
                                                 * (tools/tab_waves.py); round as a note starts, then its nasal OH */
    {"REED",   S_TAB,   1,           9200},     /* a saxophone, the same way: a breath, then its reed */
    {"AAH",    S_TAB,   2,          12500},     /* a ghostly AH, the same way: three of it, a little apart, and air */
    {"CLAV",   S_TAB,   3,          10000},     /* a clavinet, the same way: a string struck near its end, bright and
                                                 * hollow as it is struck, its top dying away, the note itself slowly */
};
#define NWAVE (sizeof WAVE / sizeof WAVE[0])
static const char WPIC[][65] = {   /* (tools/wave_pics.py) */
    "dddddddddddddddd0000000000000000dddddddddddddddd0000000000000000",   /* SQUARE */
    "dddddddd000000000000000000000000dddddddd000000000000000000000000",   /* PULSE */
    "dddd0000000000000000000000000000dddd0000000000000000000000000000",   /* THIN */
    "012344567899abcddcba998765443210012344567899abcddcba998765443210",   /* SOFT */
    "01112233344555667788899aaabbcccd01112233344555667788899aaabbcccd",   /* SAW */
    "23344555667788899aa44556677788993344556667788899a44555667778899a",   /* SAWS */
    "9cddca9adc9679bcb8300001210269985447bdcbcdddda521246741034310014",   /* BELL */
    "bc85bddbcb8cdb349a20152120028512bc85bddbcb8cdb349a20152120028512",   /* GLASS */
    "9cdca89cc98acdc941013541145310149cdca89cc98acdc94101354114531014",   /* WOOD */
    "8acdddcba988777766665543210001358acdddcba98877776666554321000135",   /* PLUCK */
    "79bcdddccbaa9877665433211000124679bcdddccbaa98776654332110001246",   /* ORGAN */
    "34456677899abbcda99877665443221034456677899abbcda998776654432210",   /* BASS */
    "8abba99889aaa98765433344433344568abba99889aaa9876543334443334456",   /* VOX */
    "34679abcccdd345712245689b001112334679abcccdd345712245689b0011123",   /* SYNC */
    "8767777777666677776757748b6236888767777777666677776757748b623688",   /* MUTE */
    "8899888777777777766667645642357788998887777777777666676456423577",   /* REED */
    "8888887777777676675756746742357888888877777776766757567467423578",   /* AAH */
    "8998888877777777666666655543346889988888777777776666666555433468",   /* CLAV */
};
typedef char wpic_count_ok[sizeof WPIC / sizeof WPIC[0] == NWAVE ? 1 : -1];
typedef struct { int16_t bend; uint8_t glide, siren; } slide_t;
static const slide_t SLIDE[] = {                /* none; from two octaves up, down at once; from an octave down, up at
                                                 * once; down slowly; up slowly; a scoop: from a half step under, up in
                                                 * about 40 ms (as a voice finds its note). Then the six again with the
                                                 * siren: WOBBLE slow and wide (LFO on the sound's screen) */
    {0, 0, 0}, {768, 3, 0}, {-128, 4, 0}, {768, 6, 0}, {-128, 5, 0}, {-15, 2, 0},
    {0, 0, 1}, {768, 3, 1}, {-128, 4, 1}, {768, 6, 1}, {-128, 5, 1}, {-15, 2, 1},
};
#define NSLIDE (sizeof SLIDE / sizeof SLIDE[0])
#define NSLIDE1 (NSLIDE / 2u)                   /* (the slides themselves; + NSLIDE1: with the siren) */
typedef char siren_ok[NSLIDE1 == 6u ? 1 : -1];   /* (SIREN, below, is on 6) */
#define SIREN_INC 24932000u                     /* the siren's wobble: once a second (a block is 256 frames) */
typedef struct { const char *name; uint8_t wave, slide, shp[4]; } sound_t;
static const sound_t SOUND[] = {
    /*                               start ring bright wobble */
    {"BEEP",  WV_SQUARE, 0, {2, 2, 4, 0}},      /* the square as it comes */
    {"FLUTE", WV_SOFT,   0, {4, 3, 4, 4}},      /* a triangle that starts softly and wobbles a little */
    {"BUZZ",  WV_SAW,    0, {2, 2, 4, 0}},      /* the saw as it comes */
    {"BELL",  WV_BELL,   0, {2, 4, 4, 0}},      /* the bell as it comes */
    {"BASS",  WV_BASS,   0, {2, 2, 4, 0}},      /* the bass as it comes */
    {"GAME",  WV_PULSE,  0, {0, 1, 7, 0}},      /* sharp and bright */
    {"HONK",  WV_THIN,   0, {2, 2, 6, 0}},
    {"MOON",  WV_SOFT,   0, {6, 6, 2, 4}},      /* the flute slow, dull and long: for chords held under a tune */
    {"UFO",   WV_SOFT,   0, {5, 5, 4, 7}},      /* the flute with a wobble half a note wide */
    {"HORN",  WV_SAW,    0, {4, 3, 6, 3}},      /* the saw blown: a slower start, the filter left more open */
    {"BEES",  WV_SAWS,   0, {3, 4, 5, 0}},
    {"STAR",  WV_GLASS,  0, {0, 6, 3, 0}},
    {"XYLO",  WV_WOOD,   0, {0, 2, 5, 0}},      /* and gone at once */
    {"HARP",  WV_PLUCK,  0, {0, 6, 6, 0}},
    {"PIPES", WV_ORGAN,  0, {2, 3, 5, 0}},
    {"TUBA",  WV_BASS,   0, {4, 3, 6, 0}},      /* the bass blown: a slower start, brighter */
    {"ZAP",   WV_PULSE,  1, {0, 1, 7, 0}},      /* from two octaves up, down at once: a ray gun */
    {"JUMP",  WV_SQUARE, 2, {0, 1, 5, 0}},      /* from an octave down, up at once: a jump in a game */
    {"BOMB",  WV_SOFT,   3, {0, 3, 4, 0}},      /* from two octaves up, falling slowly: a whistle coming down */
    {"SLIDE", WV_SOFT,   4, {2, 3, 4, 3}},      /* from an octave down, rising slowly: a slide whistle */
    {"SEAL",  WV_AAH,    5, {3, 2, 4, 2}},      /* the ghostly AH, each note scooped up into from a half step under:
                                                 * the "ah ah ah" line of a mid-80s dance hit (measured in the record,
                                                 * 2026-12-14) */
    {"SAX",   WV_REED,   0, {2, 3, 4, 0}},      /* the saxophone: the e-sax riff of early-90s Swedish pop (its own
                                                 * overtones in the record, measured the same way) */
    {"BOT",   WV_SYNC,   0, {1, 2, 4, 0}},      /* the sync saw, quick in: the fuzzy, talking synth riff of mid-2000s
                                                 * French robot rock (built from how that kind of patch is made:
                                                 * oscillator sync swept by an envelope, then distortion, 2026-12-14) */
    {"SIREN", WV_SOFT,   6, {1, 4, 6, 7}},      /* the flute, its pitch going up and down a quarter, once a second (6:
                                                 * no slide, the siren's wobble) */
    {"CLAV",  WV_CLAV,   0, {0, 1, 6, 0}},      /* the clavinet, struck and let go at once: the funky keyboard of early-
                                                 * 70s soul (its overtones measured in an Emulator II clavinet, over a
                                                 * pickup's comb, 2026-12-15) */
};
typedef char sound_count_ok[sizeof SOUND / sizeof SOUND[0] == NSND ? 1 : -1];

/* Sounds kept (SAVE on the sound's screen): MY 1..8, in a blob of their own, so every song can have them. PRESETS
 * goes through the twenty above and then these. A song keeps its own copy of a track's sound, so one kept sound
 * changed or erased later does not change a song: the song only stops calling it by that name */
#define NMY 8u
#define MY_VER 0x54575301u
typedef struct { uint8_t used, wave, slide, shp[4]; } mine_t;
typedef struct { uint32_t ver; mine_t s[NMY]; } mysnd_t;
static mysnd_t mysnd = {MY_VER, {{0}}};
static uint8_t mysnd_dirty;
static int snd_listed(uint32_t i)               /* in PRESETS' list: the twenty, and the kept ones */
{
    return i < NSND || (i >= MY0 && i < MY0 + NMY && mysnd.s[i - MY0].used);
}
static void snd_pick(uint32_t t, uint32_t i)    /* a sound chosen: its wave, its slide, its own shape */
{
    uint32_t k;
    if (!snd_listed(i)) i = 0;
    song.snd[t] = (uint8_t)i;
    if (i < NSND) { song.wav[t] = SOUND[i].wave; song.sld[t] = SOUND[i].slide; for (k = 0; k < 4u; k++) song.shp[t][k] = SOUND[i].shp[k]; }
    else {
        const mine_t *m = &mysnd.s[i - MY0];
        song.wav[t] = m->wave; song.sld[t] = m->slide; for (k = 0; k < 4u; k++) song.shp[t][k] = m->shp[k];
    }
}
static uint32_t snd_next(uint32_t i, int32_t d) /* PRESETS' list, d on from i (round: from the last to the first) */
{
    uint32_t n = MY0 + NMY, k;
    for (; d; d += d > 0 ? -1 : 1)
        for (k = 0; k < n; k++) { i = d > 0 ? (i + 1u) % n : (i + n - 1u) % n; if (snd_listed(i)) break; }
    return i;
}
static const char *snd_name(uint32_t t)         /* what a track's sound is called: where it came from, if its wave and
                                                 * slide are still that one's (a shape turned does not change a name);
                                                 * else NEW */
{
    static char my[8] = "MY 1";
    uint32_t i = song.snd[t];
    if (i < NSND) return song.wav[t] == SOUND[i].wave && song.sld[t] == SOUND[i].slide ? SOUND[i].name : "NEW";
    if (i >= MY0 && i < MY0 + NMY && mysnd.s[i - MY0].used && song.wav[t] == mysnd.s[i - MY0].wave && song.sld[t] == mysnd.s[i - MY0].slide) {
        my[3] = (char)('1' + (i - MY0));
        return my;
    }
    return "NEW";
}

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
static void song_init(song_t *g)                /* a song with nothing in it: one bar, of pattern A */
{
    static const uint8_t SND[NTRK] = {0, 4, 0, 3, 7}, LVL[NTRK] = {6, 6, 6, 4, 4};   /* PAD: MOON */
    static const int8_t OCT[NTRK] = {0, -2, 0, -1, -1};
    uint32_t i, k;
    memset(g, 0, sizeof *g);
    g->ver = SONG_VER;
    g->tempo = 100;
    g->chain_len = 1;
    for (i = 0; i < NTRK; i++) {
        g->lvl[i] = LVL[i]; g->oct[i] = OCT[i]; g->snd[i] = SND[i];
        g->wav[i] = SOUND[SND[i]].wave; g->sld[i] = SOUND[SND[i]].slide;
        for (k = 0; k < 4u; k++) g->shp[i][k] = SOUND[SND[i]].shp[k];
    }
    for (i = 0; i < NPAT; i++) g->bars[i] = 1;
}
static void song_new(void) { song_init(&song); }
static void song_demo(void)
{
    static const uint8_t CHAIN[4] = {0, 0, 1, 0};
    uint32_t i;
    song_new();
    song.chain_len = 4;
    for (i = 0; i < 4u; i++) song.chain[i] = CHAIN[i];
    for (i = 0; i < sizeof DEMO / sizeof DEMO[0]; i++)
        note_add(&song.p[DEMO[i][0]], DEMO[i][1], DEMO[i][2], DEMO[i][3], DEMO[i][4], 0);
}
static int song_ok(song_t *g)                   /* what was loaded is a song of ours, whole */
{
    uint32_t i, t, k;
    if (g->tempo < 60u || g->tempo > 200u) return 0;
    if (g->pic >= NSPIC) g->pic = 0;            /* (a picture we don't have: none) */
    if (!g->chain_len || g->chain_len > CHAIN_MAX) return 0;
    for (i = 0; i < CHAIN_MAX; i++)
        if (g->chain[i] >= NPAT) return 0;
    for (i = 0; i < NPAT; i++)
        if (g->bars[i] != 1u && g->bars[i] != 2u && g->bars[i] != 4u) return 0;
    for (t = 0; t < NTRK; t++)
        if (g->scale >= NSCALE || g->swing > SWING_MAX || (g->snd[t] >= NSND && (g->snd[t] < MY0 || g->snd[t] >= MY0 + NMY)) || g->wav[t] >= NWAVE || g->sld[t] >= NSLIDE || g->lvl[t] > 8u || g->oct[t] < -3 || g->oct[t] > 2) return 0;
    for (t = 0; t < NTRK; t++)
        for (i = 0; i < 4u; i++)
            if (g->shp[t][i] > 8u) return 0;
    for (i = 0; i < NPAT; i++)
        for (t = 0; t < NTRK; t++) {
            if (g->p[i].cnt[t] > MAXN) return 0;
            for (k = 0; k < g->p[i].cnt[t]; k++) {
                note_t *q = &g->p[i].n[t][k];
                if (q->s >= g->bars[i] * NSTEP || !q->l || q->s + q->l > g->bars[i] * NSTEP) return 0;
                if (t ? (q->n < 12u || q->n > 119u) : q->n >= NDRUM) return 0;
                q->x &= X_LOUD;                 /* (songs before accents had only X_REC here, never kept) */
            }
        }
    return 1;
}
static uint8_t my_now(uint32_t i, uint32_t my0)  /* a sound kept, MY 1..8, from where a song kept before had them */
{
    return (uint8_t)(i >= my0 && i < my0 + NMY ? MY0 + (i - my0) : i);
}
static int song_read(uint32_t j, song_t *g)    /* a slot's song, whole: 0. One kept before is made a song of now:
                                                 * version 6 has MY 1..8 at 23..30; version 4 or 5 (six tracks) loses
                                                 * BELL, the sixth; version 3 (four tracks, a bar a pattern; version 2:
                                                 * also before waves, given its sounds' own wave and slide) gets PAD
                                                 * empty, as a new song has it */
{
    uint32_t t, i, k;
    song3_t *o = &old_song.o3;
    song5_t *v = &old_song.o5;
    if (!slot_load(j, g, sizeof *g)) {
        if (g->scale >= NSCALE) g->scale = 0;
        if (g->swing > SWING_MAX) g->swing = 0;
        if (g->ver == SONG_VER6) {              /* (laid out as now; kept before SIREN) */
            for (t = 0; t < NTRK; t++) g->snd[t] = my_now(g->snd[t], 23u);
            g->ver = SONG_VER;
        }
        return g->ver == SONG_VER && song_ok(g) ? 0 : -1;
    }
    if (!slot_load(j, v, sizeof *v)) {           /* six tracks: all but BELL, as they were */
        if (v->ver != SONG_VER5 && v->ver != SONG_VER4) return -1;
        if (v->ver == SONG_VER4)                 /* (kept when MY 1..8 were 22..29) */
            for (t = 0; t < NTRK5; t++) if (v->snd[t] >= 22u && v->snd[t] < 22u + NMY) v->snd[t]++;
        song_init(g);
        g->tempo = v->tempo; g->chain_len = v->chain_len; g->scale = v->scale >= NSCALE ? 0 : v->scale;
        for (t = 0; t < NTRK; t++) {
            g->snd[t] = my_now(v->snd[t], 23u); g->lvl[t] = v->lvl[t]; g->oct[t] = v->oct[t]; g->wav[t] = v->wav[t]; g->sld[t] = v->sld[t];
            for (k = 0; k < 4u; k++) g->shp[t][k] = v->shp[t][k];
        }
        for (i = 0; i < CHAIN_MAX; i++) g->chain[i] = v->chain[i];
        for (i = 0; i < NPAT; i++) {
            g->bars[i] = v->bars[i];
            for (t = 0; t < NTRK; t++) {
                g->p[i].cnt[t] = v->p[i].cnt[t] > MAXN ? MAXN : v->p[i].cnt[t];
                for (k = 0; k < g->p[i].cnt[t]; k++) g->p[i].n[t][k] = v->p[i].n[t][k];
            }
        }
        g->ver = SONG_VER;
        return song_ok(g) ? 0 : -1;
    }
    if (!slot_load(j, o, sizeof *o)) { if (o->ver != SONG_VER3) return -1; }
    else {
        if (slot_load(j, o, __builtin_offsetof(song3_t, wav)) || o->ver != SONG_VER2) return -1;
        o->scale = 0;
        for (t = 0; t < NTRK3; t++) {
            if (o->snd[t] >= 20u) return -1;    /* (then twenty sounds, no MY ones) */
            o->wav[t] = SOUND[o->snd[t]].wave; o->sld[t] = SOUND[o->snd[t]].slide;
        }
    }
    song_init(g);                               /* (the new tracks as a new song has them) */
    g->tempo = o->tempo; g->chain_len = o->chain_len; g->scale = o->scale >= NSCALE ? 0 : o->scale;
    for (t = 0; t < NTRK3; t++) {
        g->snd[t] = my_now(o->snd[t], 20u);     /* (MY 1..8 were 20..27) */ g->lvl[t] = o->lvl[t]; g->oct[t] = o->oct[t]; g->wav[t] = o->wav[t]; g->sld[t] = o->sld[t];
        for (k = 0; k < 4u; k++) g->shp[t][k] = o->shp[t][k];
    }
    for (i = 0; i < CHAIN_MAX; i++) g->chain[i] = o->chain[i];
    for (i = 0; i < NPAT; i++) {
        g->bars[i] = 1;
        for (t = 0; t < NTRK; t++) g->p[i].cnt[t] = 0;
        for (t = 0; t < NTRK3; t++) {
            g->p[i].cnt[t] = o->p[i].cnt[t] > MAXN ? MAXN : o->p[i].cnt[t];
            for (k = 0; k < g->p[i].cnt[t]; k++) g->p[i].n[t][k] = o->p[i].n[t][k];
        }
    }
    g->ver = SONG_VER;
    return song_ok(g) ? 0 : -1;
}
static void shelf_put(uint32_t i, const song_t *g)
{
    shelf[i].used = 1; shelf[i].len = g->chain_len; shelf[i].pic = g->pic;
    memcpy(shelf[i].chain, g->chain, CHAIN_MAX);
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

#define NV 24u                                  /* room for this many pitched voices; nv_use of them are played */
#define NV_USE 16u                              /* the pitched voices the tracks share: 16 of PIPES and the drums timed at
                                                 * about 1.9 ms of the 5.8 a block has (10 of them: 1.25 ms, on the FM-1) */
typedef struct {
    uint32_t ph, ph2, inc, inc2, wait, age, ea; /* ea: the part of a step of the level not yet taken (Q16) */
    int32_t amp, gate, lp, lp2, env, atk, rel;  /* amp glides to gate by atk, rel (Q16 a frame); env: the bell's FM
                                                 * depth, the buzz's filter */
    int32_t tone, tone2;                        /* how bright, as each sound takes it (voice_start) */
    int32_t bp, bp2, bp3, lp3;                  /* the voice's resonances (S_VOX): their filters' states */
    uint16_t ticks;                             /* 1/24 quarters until it is let go (0: a key holds it) */
    int32_t bq;                                 /* the slide: how far the pitch still is from the note, in 1/256 of it */
    uint8_t on, snd, var, note, trk, live, rls, wob, ring, bk;  /* snd: the engine; var: the sound's turn of it; bk: the slide's speed */
    uint8_t tb;                                 /* S_TAB: which octave's tables */
    uint32_t ph3;                               /* S_TAB's choir: its third copy's phase */
    uint32_t lph;                               /* the siren: its own wobble's phase, from the note's start */
    uint8_t siren;                              /* the wobble is the siren's: slow and wide */
} voice_t;
static voice_t voice[NV];
static uint32_t nv_use = NV_USE;
static uint32_t v_ages, lfo_ph;
static const uint16_t LVL_Q15[9] = {0, 4370, 5827, 7770, 10362, 13818, 18426, 24572, 32767};   /* 2.5 dB a step down
                                                 * from 8; 0: muted (the sequencer leaves the track out, the keys too) */
/* the shape, 0..8, as numbers. START and RING: the frames the level takes to rise and to fall (1 ms .. 0.6 s, 10 ms ..
 * 4 s). BRIGHT, as each sound takes it: the beep's and the bass's filter; the flute's filter below the middle and a
 * little square above it; where the buzz's filter starts and ends; how far the bell's second sine bends the first.
 * In the middle (4) every sound is as it always was */
static const uint16_t ATK_N[9] = {44, 88, 220, 530, 1500, 3500, 7000, 14000, 28000};
static const uint32_t REL_N[9] = {440, 1100, 2600, 5000, 11000, 22000, 44100, 88200, 176400};
static const uint16_t BR_BEEP[9] = {1200, 2200, 3800, 6000, 9500, 14000, 20000, 26000, 32767};
static const uint16_t BR_BASS[9] = {700, 1100, 1600, 2200, 2900, 4200, 6500, 10000, 16000};
static const uint16_t BR_FLUTE[9] = {2500, 4500, 8000, 14000, 32767, 32767, 32767, 32767, 32767};
static const uint16_t BR_BUZZ_HI[9] = {3000, 4500, 6500, 9000, 12000, 16000, 21000, 27000, 32767};
static const uint16_t BR_BUZZ_LO[9] = {700, 1000, 1500, 2200, 3110, 4500, 6500, 9500, 14000};
static const uint16_t BR_BELL[9] = {1500, 3500, 6000, 9500, 13107, 18000, 24000, 30000, 36000};
static const uint16_t BR_SYNC_HI[9] = {420, 500, 580, 670, 760, 860, 980, 1120, 1300};   /* the sync saw's pitch, at the
                                                 * top of its sweep and where it settles, in 1/256 of the note's */
static const uint16_t BR_SYNC_LO[9] = {300, 340, 390, 440, 500, 570, 650, 740, 850};
/* the table waves (S_TAB): a cycle of 256 points for each octave and two timbres, how a note starts and how it goes on
 * (tools/tab_waves.py draws them from measured overtone levels). The voice fades from the first to the second as the
 * note starts (by 1/2^up of what is left a block) and back as it is let go (1/2^down), with some breath (noise) while
 * it is in the first. BRIGHT: a filter, open from 7 up. A choir (ens): the second timbre read twice, the second 7 cents
 * sharp of the first, so the two beat slowly, and air (noise from 2.5 to 9 kHz) all along */
#include "twirl_tabs.h"
typedef struct { const int16_t (*t)[TAB_NB][TAB_N + 1]; uint8_t up, down, ens, fall; int16_t breath, air; } tabw_t;
static const tabw_t TABW[] = {                  /* (fall: not 0, a held note dies away by itself, by 1/2^fall a block) */
    {TAB_MUTE, 2, 2, 0, 0, 1200, 0},            /* MUTE: open in about 30 ms, the top first to go as it dies */
    {TAB_REED, 1, 3, 0, 0, 5000, 0},            /* REED: in about 12 ms, with a breath */
    {TAB_AAH,  2, 3, 1, 0, 2500, 2200},         /* AAH: a ghostly AH, in about 25 ms, airy all along */
    {TAB_CLAV, 4, 8, 0, 8, 1500, 0},            /* CLAV: struck (a click), its top gone in about 0.1 s and staying
                                                 * gone as it is let go; the note itself falling by half in a second */
};
static const uint16_t BR_TAB[9] = {2600, 4200, 6500, 9500, 14000, 19000, 25000, 32767, 32767};

#define LOUD 2u                                 /* (with live: a note with an accent, half as loud again) */
static int32_t trk_gain(uint32_t trk, int32_t peak, uint32_t live)
{
    uint32_t l = song.lvl[trk] > 8u ? 8u : song.lvl[trk];
    int32_t g;
    if (!l && (live & 1u)) l = 3;               /* (a muted track is still heard under the fingers) */
    g = (peak * (int32_t)LVL_Q15[l]) >> 15;
    return live & LOUD ? g + (g >> 1) : g;
}
static int fm_rings(const voice_t *v) { return v->snd == S_BELL && !(v->var & FM_HELD); }   /* it dies away by itself */
static uint32_t voice_inc2(const voice_t *v, uint32_t inc)      /* the second wave's step, from the first's */
{
    if (v->snd == S_BELL) return (inc >> 1) * (v->var & 127u);  /* the bell's second sine */
    return inc + (inc >> 7);                    /* the buzz's second saw: 13 cents sharp */
}
static void voice_release(voice_t *v)
{
    v->rls = 1; v->live = 0; v->ticks = 0;
    if (!fm_rings(v)) v->gate = 0;              /* (a bell rings out, faster once let go) */
}
static void voice_start(uint32_t trk, uint32_t note, uint32_t wait, uint32_t ticks, uint32_t live)
{
    const wave_t *sd = &WAVE[song.wav[trk] % NWAVE];
    const slide_t *sl = &SLIDE[song.sld[trk] % NSLIDE];
    uint32_t v, pick = 0, best = 0xFFFFFFFFu, snd = sd->eng;
    uint32_t st = song.shp[trk][SH_START], rg = song.shp[trk][SH_RING], br = song.shp[trk][SH_BRIGHT], wb = song.shp[trk][SH_WOBBLE];
    int32_t peak = trk_gain(trk, sd->peak, live);   /* (a voice's level: several stay under full scale) */
    voice_t *p;
    if (peak <= 0) return;
    if (note > 131u) note = 131;
    if (st > 8u) st = 8;
    if (rg > 8u) rg = 8;
    if (br > 8u) br = 8;
    if (wb > 8u) wb = 8;
    for (v = 0; v < nv_use; v++) {              /* the same note again, else a free voice, else a released one, else the oldest */
        const voice_t *q = &voice[v];
        uint32_t score = !q->on ? 1u : (q->trk == trk && q->note == note) ? 0u
                       : !q->gate ? 2u + (uint32_t)q->amp : 0x40000000u + (q->age & 0x3FFFFFFFu);
        if (score < best) { best = score; pick = v; }
    }
    p = &voice[pick];
    if (!p->on) { p->ph = p->ph2 = 0; p->amp = 0; p->lp = p->lp2 = 0; }
    p->snd = (uint8_t)snd; p->var = sd->var; p->note = (uint8_t)note; p->trk = (uint8_t)trk; p->live = (uint8_t)(live & 1u); p->rls = 0;
    p->ticks = (uint16_t)ticks; p->wait = wait; p->age = ++v_ages; p->ea = 0;
    p->inc = INC_C9[note % 12u] >> (10u - note / 12u);
    p->inc2 = voice_inc2(p, p->inc);
    p->gate = peak;
    p->atk = (int32_t)(((uint32_t)peak << 16) / ATK_N[st]) + 1;         /* (peak is under 15 bits: it fits) */
    p->rel = (int32_t)(((uint32_t)peak << 16) / (fm_rings(p) ? 200u : REL_N[rg])) + 1;     /* (a bell's level follows its gate) */
    p->ring = (uint8_t)rg;
    p->wob = (uint8_t)wb;
    p->bq = sl->bend; p->bk = sl->glide;
    p->siren = sl->siren; p->lph = 0;
    p->tone2 = 0;
    switch (snd) {
    case S_BEEP: p->tone = BR_BEEP[br]; break;
    case S_FLUTE: p->tone = BR_FLUTE[br]; p->tone2 = br > 4u ? (int32_t)(br - 4u) * 20 : 0; break;   /* (the square in it, of 256) */
    case S_BUZZ: p->tone = BR_BUZZ_LO[br]; p->env = BR_BUZZ_HI[br]; break;
    case S_VOX: {                               /* a vowel's two resonances (Hz: OO 300/870, OH 430/820, AW 570/840,
                                                 * UH 640/1190, AH 730/1090, A 660/1720, EH 530/1840, AY 400/2100, EE
                                                 * 270/2290), as 2 sin(pi f / 44100) in Q15 */
        static const int16_t F1[9] = {1400, 2007, 2660, 2987, 3407, 3080, 2474, 1867, 1260};
        static const int16_t F2[9] = {4059, 3826, 3919, 5549, 5084, 8010, 8566, 9768, 10644};
        p->tone = F1[br]; p->tone2 = F2[br];
        if (!p->on) p->bp = p->bp2 = p->bp3 = p->lp3 = 0;
        break;
    }
    case S_BELL:                                /* (the second sine starts in step with the first: a sound whose
                                                 * second is a whole number of times the first is the same every time) */
        p->tone = BR_BELL[br]; p->env = 32767; p->ph2 = (p->ph >> 1) * (sd->var & 127u); break;
    case S_SYNC:                                /* the sweep: from the note's own pitch up to HI, then down to LO */
        p->tone = BR_SYNC_HI[br]; p->tone2 = BR_SYNC_LO[br]; p->env = 256; p->bp = 0; break;
    case S_TAB: {                               /* the octave's tables; back to how a note starts (a note played again
                                                 * over one still sounding: most of the way, so it speaks again) */
        uint32_t o = note / 12u;
        p->var = (uint8_t)(sd->var % (sizeof TABW / sizeof TABW[0]));
        p->tb = (uint8_t)(o < TAB_O0 + 1u ? 0u : o - TAB_O0 - 1u >= TAB_NB ? TAB_NB - 1u : o - TAB_O0 - 1u);
        p->tone = BR_TAB[br]; p->tone2 = TABW[p->var].breath;
        if (!p->on) { p->env = p->lp3 = 0; p->bp = p->bp2 = 0; p->bp3 = 0x40000000; p->ph3 = 0xA0000000u; }
        else { p->env >>= 3; if (p->lp3 < 0 || p->lp3 > 32767) p->lp3 = p->env; }
        break;
    }
    default: p->tone = BR_BASS[br]; break;
    }
    p->on = 1;
}
static void voice_block(voice_t *v)             /* once a block: what moves slowly */
{
    static const uint8_t BELL_SH[9] = {2, 3, 3, 4, 5, 5, 6, 6, 7};      /* the bell's ring: its level falls by 1/2^n a block */
    if (v->wait) return;
    if (v->siren) v->lph += SIREN_INC;
    if (v->bq) v->bq -= (v->bq >> v->bk) + (v->bq > 0);    /* the slide: a part of what is left, and always at least 1 */
    if (v->snd == S_BELL) {
        uint32_t sh = BELL_SH[v->ring];
        if (v->var & FM_HELD) return;           /* (held: nothing falls by itself) */
        v->env -= (v->env * 11) >> 8;
        if (v->gate) { v->gate -= (v->gate >> (v->rls ? (sh > 4u ? sh - 3u : 1u) : sh)) + 1; if (v->gate < 0) v->gate = 0; }
    } else if (v->snd == S_BUZZ)
        v->env -= (v->env - v->tone) >> 3;      /* the filter closes (as it comes: 3.2 kHz to 700 Hz) */
    else if (v->snd == S_TAB) {                 /* the table wave's timbre: to how it goes on, or back as it is let go */
        const tabw_t *w = &TABW[v->var];
        if (!v->rls) v->env += ((32767 - v->env) >> w->up) + 1;
        else v->env -= v->env >> w->down;
        if (v->env > 32767) v->env = 32767;
        if (w->fall && !v->rls && v->gate > 1) v->gate -= (v->gate >> w->fall) + 1;
    }
    else if (v->snd == S_SYNC) {                /* the sync saw's sweep: up in about 50 ms, settling over 0.2 s */
        if (!v->bp) { v->env += ((v->tone - v->env) >> 2) + 1; if (v->env >= v->tone - 8) v->bp = 1; }
        else v->env -= (v->env - v->tone2) >> 5;
    }
}
#define ENV() do { if (amp < g) { ea += (uint32_t)atk; amp += (int32_t)(ea >> 16); ea &= 0xFFFFu; if (amp > g) amp = g; } \
                   else if (amp > g) { ea += (uint32_t)rel; amp -= (int32_t)(ea >> 16); ea &= 0xFFFFu; if (amp < g) amp = g; } } while (0)
#define MIX(s) do { out[2u * i] += (s); out[2u * i + 1u] += (s); } while (0)
#define SYNC_SQ 16384
#define SYNC_DRIVE 384
#define SYNC_LP 12000
static void voice_render(voice_t *v, int32_t *out, uint32_t n)
{
    uint32_t i = 0, ph = v->ph, ph2 = v->ph2, inc = v->inc, inc2 = v->inc2, ea = v->ea;
    int32_t amp = v->amp, g = v->gate, lp = v->lp, lp2 = v->lp2, atk = v->atk, rel = v->rel, k = v->env, tone = v->tone, s, x;
    if (v->wait) {                              /* it starts inside this block, or a later one */
        if (v->wait >= n) { v->wait -= n; return; }
        i = v->wait; v->wait = 0;
    }
    if (v->bq) {                                /* the slide: the pitch off the note by what is left, for this block */
        inc += (inc >> 8) * (uint32_t)v->bq;    /* (unsigned: a slide from below wraps to a subtraction) */
        inc2 = voice_inc2(v, inc);
    }
    if (v->wob) {                               /* the wobble: the pitch up and down, 5.2 times a second, for this block;
                                                 * the siren's once a second, from the note's start, eight times as wide
                                                 * (at 7, SIREN's: a quarter of the pitch either way) */
        if (v->siren) inc += (uint32_t)(((int32_t)(inc >> 15) * sine(v->lph)) >> (9u - v->wob));
        else inc += (uint32_t)(((int32_t)(inc >> 15) * sine(lfo_ph)) >> (12u - v->wob));   /* (4, the flute's own: 7 cents) */
        inc2 = voice_inc2(v, inc);
    }
    switch (v->snd) {
    case S_BEEP:                                /* a square, its edge rounded; or a narrower pulse */
        if (!v->var) {
            for (; i < n; i++) {
                ENV(); ph += inc;
                s = ph & 0x80000000u ? -amp : amp;
                lp += ((s - lp) * tone) >> 15;
                MIX(lp);
            }
        } else {
            uint32_t pw = (uint32_t)v->var << 24;
            x = 256 - 2 * (int32_t)v->var;      /* (what a narrow pulse is off its middle by, taken out: no thump) */
            for (; i < n; i++) {
                ENV(); ph += inc;
                s = (ph < pw ? amp : -amp) + ((amp * x) >> 8);
                lp += ((s - lp) * tone) >> 15;
                MIX(lp);
            }
        }
        break;
    case S_FLUTE:                               /* a triangle; duller through a filter, brighter with some square in it */
        x = v->tone2;
        if (tone >= 32767 && !x) {              /* as it comes: the triangle alone */
            for (; i < n; i++) {
                ENV(); ph += inc;
                s = (int32_t)ph >> 16; s = (s < 0 ? -s : s) - 16384;
                s = (s * amp) >> 14;
                MIX(s);
            }
        } else {
            for (; i < n; i++) {
                ENV(); ph += inc;
                s = (int32_t)ph >> 16; s = (s < 0 ? -s : s) - 16384;
                s = ((s * amp) >> 14) + (ph & 0x80000000u ? -((amp * x) >> 8) : (amp * x) >> 8);
                lp += ((s - lp) * tone) >> 15;
                MIX(lp);
            }
        }
        break;
    case S_BUZZ:                                /* a saw through a filter that closes; or two saws a little apart */
        if (!v->var) {
            for (; i < n; i++) {
                ENV(); ph += inc;
                s = (((int32_t)ph >> 16) * amp) >> 15;
                lp += ((s - lp) * k) >> 15; lp2 += ((lp - lp2) * k) >> 15;
                MIX(lp2);
            }
        } else {
            for (; i < n; i++) {
                ENV(); ph += inc; ph2 += inc2;
                s = ((((int32_t)ph >> 16) + ((int32_t)ph2 >> 16)) * amp) >> 16;
                lp += ((s - lp) * k) >> 15; lp2 += ((lp - lp2) * k) >> 15;
                MIX(lp2);
            }
        }
        break;
    case S_BELL:                                /* two sines, one bending the other: the first taste of FM */
        for (; i < n; i++) {
            ENV(); ph += inc; ph2 += inc2;
            x = ((sine(ph2) * k) >> 15) * tone;
            s = (sine(ph + (uint32_t)x) * amp) >> 15;
            MIX(s);
        }
        break;
    case S_VOX:                                 /* a saw, with some breath (noise) in it, through a vowel's three
                                                 * resonances (a state-variable filter each): its first two by BRIGHT,
                                                 * the third (2600 Hz, the voice's presence) always */
        {
            int32_t bp = v->bp, bp2 = v->bp2, bp3 = v->bp3, lp3 = v->lp3, f2 = v->tone2, hp, br = (int32_t)(v->var & 7u);
            uint32_t nz = ph2 ? ph2 : 0x9E3779B9u;   /* (ph2: the breath's own noise, unused otherwise here) */
            for (; i < n; i++) {
                ENV(); ph += inc;
                nz ^= nz << 13; nz ^= nz >> 17; nz ^= nz << 5;
                s = (((((int32_t)ph >> 16) * (16 - br)) >> 4) + (((int32_t)nz >> 16) * br >> 3)) * amp >> 15;
                lp += (tone * bp) >> 15; hp = s - lp - ((bp * 6554) >> 15); bp += (tone * hp) >> 15;
                lp2 += (f2 * bp2) >> 15; hp = s - lp2 - ((bp2 * 6554) >> 15); bp2 += (f2 * hp) >> 15;
                lp3 += (12052 * bp3) >> 15; hp = s - lp3 - ((bp3 * 9830) >> 15); bp3 += (12052 * hp) >> 15;
                MIX((bp * 4 + bp2 * 3 + bp3) >> 4);
            }
            v->bp = bp; v->bp2 = bp2; v->bp3 = bp3; v->lp3 = lp3; ph2 = nz;
        }
        break;
    case S_SYNC:                                /* a saw, started again at every cycle of the note (its phase is the
                                                 * note's times the sweep: the multiply wraps it round), and a square at
                                                 * the note under it; then a fuzz (a soft clip: 3x/2 - x^3/2) and a
                                                 * filter at 5 kHz to take the edge off */
        for (; i < n; i++) {
            ENV(); ph += inc;
            ph2 = (ph >> 8) * (uint32_t)k;
            x = ((int32_t)ph2 >> 16) + (ph & 0x80000000u ? -SYNC_SQ : SYNC_SQ);
            x = (x * SYNC_DRIVE) >> 8;
            x = x > 32767 ? 32767 : x < -32767 ? -32767 : x;
            x = (x * ((98304 - ((x * x) >> 15)) >> 1)) >> 15;
            lp += ((x - lp) * SYNC_LP) >> 15; lp2 += ((lp - lp2) * SYNC_LP) >> 15;
            s = (lp2 * amp) >> 15;
            MIX(s);
        }
        break;
    case S_TAB:                                 /* two tables, each read between its points, one faded into the other
                                                 * (m, moved along the block to where voice_block put it), the breath
                                                 * while it is the first, then a filter */
        {
            const int16_t *ta = TABW[v->var].t[0][v->tb], *tb = TABW[v->var].t[1][v->tb];
            int32_t m = v->lp3, dm = n > i ? (k - m) / (int32_t)(n - i) : 0, nl = v->tone2, a, b;
            uint32_t nz = ph2 ? ph2 : 0x9E3779B9u, j, f;
            if (TABW[v->var].ens) {             /* a choir: the second timbre three times, one at the note, one 7
                                                 * cents sharp (left), one 7 cents flat (right), and air (n1 - n2:
                                                 * noise between two filters, 2.5 and 9 kHz) */
                uint32_t q = (uint32_t)v->bp3, iq = inc + (inc >> 8), q2 = v->ph3, iq2 = inc - (inc >> 8);
                int32_t n1 = v->bp, n2 = v->bp2, air = TABW[v->var].air, b1, b2, sr, on = m >= 32700 && k >= 32700;
                for (; i < n; i++) {           /* (on: all the second timbre, this block: the first not read) */
                    ENV(); ph += inc; q += iq; q2 += iq2; m += dm;
                    j = ph >> 24; f = (ph >> 10) & 0x3FFFu;
                    b = tb[j] + (((tb[j + 1] - tb[j]) * (int32_t)f) >> 14);
                    if (on) a = 0;
                    else a = ta[j] + (((ta[j + 1] - ta[j]) * (int32_t)f) >> 14);
                    b1 = (b + tb[(q + 0x800000u) >> 24]) >> 1; b2 = (b + tb[(q2 + 0x800000u) >> 24]) >> 1;   /* (the two
                                                 * apart: the nearest point, half under the air) */
                    if (!on) { b1 = a + (((b1 - a) * (m >> 1)) >> 14); b2 = a + (((b2 - a) * (m >> 1)) >> 14); }
                    nz ^= nz << 13; nz ^= nz >> 17; nz ^= nz << 5;
                    n1 += ((((int32_t)nz >> 17) - n1) * 24000) >> 15; n2 += ((n1 - n2) * 10000) >> 15;
                    x = ((n1 - n2) * (air + (((32767 - m) * nl) >> 15))) >> 14;
                    s = ((b1 + x) * amp) >> 15; sr = ((b2 + x) * amp) >> 15;
                    lp += ((s - lp) * tone) >> 15; lp2 += ((sr - lp2) * tone) >> 15;
                    out[2u * i] += lp; out[2u * i + 1u] += lp2;
                }
                v->bp = n1; v->bp2 = n2; v->bp3 = (int32_t)q; v->ph3 = q2;
            }
            for (; i < n; i++) {
                ENV(); ph += inc; m += dm;
                j = ph >> 24; f = (ph >> 10) & 0x3FFFu;
                a = ta[j] + (((ta[j + 1] - ta[j]) * (int32_t)f) >> 14);
                b = tb[j] + (((tb[j + 1] - tb[j]) * (int32_t)f) >> 14);
                s = a + (((b - a) * (m >> 1)) >> 14);
                nz ^= nz << 13; nz ^= nz >> 17; nz ^= nz << 5;
                s += (((int32_t)nz >> 17) * (((32767 - m) * nl) >> 15)) >> 15;
                s = (s * amp) >> 15;
                lp += ((s - lp) * tone) >> 15;
                MIX(lp);
            }
            v->lp3 = k; ph2 = nz;
        }
        break;
    default:                                    /* S_BASS: a triangle with a little square, dull */
        for (; i < n; i++) {
            ENV(); ph += inc;
            x = (int32_t)ph >> 16; x = (x < 0 ? -x : x) - 16384;
            s = ((x * amp) >> 14) + (ph & 0x80000000u ? -((amp * 56) >> 8) : (amp * 56) >> 8);
            lp += ((s - lp) * tone) >> 15;
            MIX(lp);
        }
    }
    v->ph = ph; v->ph2 = ph2; v->amp = amp; v->lp = lp; v->lp2 = lp2; v->ea = ea;
    if (!amp && !g) v->on = 0;
}

/* the drums: one voice each, made of a swept sine or of filtered noise. Levels and pitches move every 16 frames */
typedef struct { uint32_t ph, inc, inc_end, tph, tinc, t, wait; int32_t a, a2, pk, lp, lp2; uint8_t on; } drum_t;
static drum_t drum[NDRUM];
static uint32_t nz_seed = 0x2545F491u;
static const int16_t DPEAK[NDRUM] = {14000, 9000, 8000, 7500, 4500, 4000, 10000, 8000, 3600, 3400};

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
    case 6: q->inc = HZ(150); q->inc_end = HZ(75); break;      /* the low tom */
    case 7: q->inc = HZ(330); q->inc_end = HZ(170); break;     /* the high tom */
    case 9: q->a2 = (pk * 90) & ~0xFF; q->tinc = HZ(3200); break;   /* the ride: its ping */
    default: break;
    }
    q->on = 1;
}
static void drum_render(uint32_t d, int32_t *out, uint32_t n)
{
    drum_t *q = &drum[d];
    uint32_t i = 0, tom = d < 2u || d == 6u || d == 7u;
    int32_t s, nz, x;
    if (q->wait) {
        if (q->wait >= n) { q->wait -= n; return; }
        i = q->wait; q->wait = 0;
    }
    for (; i < n; i++) {
        if (!(q->t++ & 15u)) {                  /* every 16 frames */
            switch (d) {
            case 0: case 1: case 6: case 7: q->inc -= (q->inc - q->inc_end) >> 6; q->a -= q->a >> (d == 6u ? 8 : 7); break;
            case 2: q->a -= q->a >> 6; q->a2 -= q->a2 >> 5; q->tinc -= (q->tinc - q->inc_end) >> 5; break;
            case 3:                             /* a clap is three quick bursts, then the tail */
                if (q->t == 529u || q->t == 1057u) q->a = q->pk;
                else q->a -= q->a >> (q->t < 1057u ? 4 : 6);
                break;
            case 4: q->a -= q->a >> 4; break;
            case 8: q->a -= q->a >> 11; break;  /* the crash: about two seconds */
            case 9: q->a -= q->a >> 9; q->a2 -= q->a2 >> 7; break;   /* the ride: half a second, its ping shorter */
            default: q->a -= q->a >> 7; break;
            }
            if (q->a < 256 && q->a2 < 256 && (d != 3u || q->t > 1057u)) { q->on = 0; return; }
        }
        if (tom) {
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
            } else if (d == 8u) {               /* the crash: the noise from about 3 kHz up, washy */
                q->lp += ((nz - q->lp) * 14000) >> 15;
                s = ((nz - q->lp) * (q->a >> 8)) >> 15;
            } else if (d == 9u) {               /* the ride: the very top of the noise, and a ping (two squares a
                                                 * little apart, as a cymbal's bell) */
                q->lp += ((nz - q->lp) * 22000) >> 15;
                q->tph += q->tinc; q->ph += q->tinc + (q->tinc >> 3);
                x = ((q->tph & 0x80000000u) ? -8192 : 8192) + ((q->ph & 0x80000000u) ? -8192 : 8192);
                s = (((nz - q->lp) * (q->a >> 8)) >> 15) + ((x * (q->a2 >> 8)) >> 15);
            } else {                            /* the hats: only the top of the noise */
                q->lp += ((nz - q->lp) * (d == 4u ? 20680 : 19800)) >> 15;
                s = ((nz - q->lp) * (q->a >> 8)) >> 15;
            }
        }
        MIX(s);
    }
}

/* the click: a tick on each beat while it records, the first of a bar higher; and a bar of them before the pattern
 * starts, when PLAY is pressed with REC on (the count-in) */
static struct { uint32_t ph, inc, wait; int32_t a; } click;
static void click_trig(uint32_t first, uint32_t wait)
{
    click.ph = 0; click.inc = first ? HZ(1760) : HZ(1320); click.wait = wait; click.a = 5000 << 8;
}
static void click_render(int32_t *out, uint32_t n)
{
    uint32_t i = 0;
    int32_t s;
    if (click.wait) {
        if (click.wait >= n) { click.wait -= n; return; }
        i = click.wait; click.wait = 0;
    }
    for (; i < n; i++) {
        click.ph += click.inc;
        s = (sine(click.ph) * (click.a >> 8)) >> 15;
        click.a -= click.a >> 8;                /* gone in some 50 ms */
        MIX(s);
    }
    if (click.a < 256) click.a = 0;
}

/* the main loop asks for live notes here; the interrupt takes them at the start of its block */
enum { EV_ON = 1, EV_OFF, EV_ALL_OFF, EV_HUSH };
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
        } else if (e.type == EV_ALL_OFF) {
            for (v = 0; v < NV; v++) { voice[v].gate = 0; voice[v].live = 0; voice[v].ticks = 0; voice[v].rls = 1; }
            for (v = 0; v < NDRUM; v++) drum[v].on = 0;
        } else {                                /* EV_HUSH: silent at once, no ringing out (the flash is about to be written) */
            for (v = 0; v < NV; v++) voice[v].on = 0;
            for (v = 0; v < NDRUM; v++) drum[v].on = 0;
            click.a = 0;
        }
    }
}

/* play along: notes fall onto a keyboard drawn at the bottom of the screen, and she plays each as it lands, in time
 * with the music. From the lessons' screen (GLO, its last row): YOUR SONG (the open song: her LEAD falls, or KEYS or
 * BASS when LEAD has nothing; the other tracks play) or one of five old tunes (with a beat on the drums). PLAY starts
 * it after a bar counted in, PLAY again stops it; a note is caught within GM_WIN ticks of where it lands (about a fifth
 * of a second: the keys must go all the way down). At the end, the notes caught of how many, and a word for it.
 * The notes of the tune (gm_note, in ticks from its start) are written by the main loop before it starts; the
 * interrupt only plays the rest of the music (gm_tick) and says where it is (gm_now) */
#define GM_MAX 512u
#define GM_WIN 8                                /* ticks either side of a note's place that still catch it */
#define GM_LEAD 96u                             /* a bar counted in */
typedef struct { uint16_t s; uint8_t l, n, k, st; } gnote_t;   /* start, length (ticks), pitch, key, 0 to come / 1
                                                 * caught / 2 missed */
static gnote_t gm_note[GM_MAX] __attribute__((section(".pool")));
typedef struct { const char *name; uint8_t bpm; uint16_t kick, snare, hat; const uint8_t *nt; uint16_t n; } tune_t;
/* the tunes, all old enough to be anyone's: a pitch and its length in steps (four to a beat), C4 = 60 */
static const uint8_t T_TWINKLE[] = {60,4, 60,4, 67,4, 67,4, 69,4, 69,4, 67,8, 65,4, 65,4, 64,4, 64,4, 62,4, 62,4, 60,8,
    67,4, 67,4, 65,4, 65,4, 64,4, 64,4, 62,8, 67,4, 67,4, 65,4, 65,4, 64,4, 64,4, 62,8,
    60,4, 60,4, 67,4, 67,4, 69,4, 69,4, 67,8, 65,4, 65,4, 64,4, 64,4, 62,4, 62,4, 60,8};
static const uint8_t T_ODE[] = {64,4, 64,4, 65,4, 67,4, 67,4, 65,4, 64,4, 62,4, 60,4, 60,4, 62,4, 64,4, 64,6, 62,2, 62,8,
    64,4, 64,4, 65,4, 67,4, 67,4, 65,4, 64,4, 62,4, 60,4, 60,4, 62,4, 64,4, 62,6, 60,2, 60,8};
static const uint8_t T_JINGLE[] = {64,4, 64,4, 64,8, 64,4, 64,4, 64,8, 64,4, 67,4, 60,6, 62,2, 64,16,
    65,4, 65,4, 65,6, 65,2, 65,4, 64,4, 64,4, 64,2, 64,2, 64,4, 62,4, 62,4, 64,4, 62,8, 67,8,
    64,4, 64,4, 64,8, 64,4, 64,4, 64,8, 64,4, 67,4, 60,6, 62,2, 64,16,
    65,4, 65,4, 65,4, 65,4, 65,4, 64,4, 64,4, 64,2, 64,2, 67,4, 67,4, 65,4, 62,4, 60,16};
static const uint8_t T_MARY[] = {64,4, 62,4, 60,4, 62,4, 64,4, 64,4, 64,8, 62,4, 62,4, 62,8, 64,4, 67,4, 67,8,
    64,4, 62,4, 60,4, 62,4, 64,4, 64,4, 64,4, 64,4, 62,4, 62,4, 64,4, 62,4, 60,16};
static const uint8_t T_FRERE[] = {60,4, 62,4, 64,4, 60,4, 60,4, 62,4, 64,4, 60,4, 64,4, 65,4, 67,8, 64,4, 65,4, 67,8,
    67,2, 69,2, 67,2, 65,2, 64,4, 60,4, 67,2, 69,2, 67,2, 65,2, 64,4, 60,4, 60,4, 55,4, 60,8, 60,4, 55,4, 60,8};
#define TUNE_N(a) (uint16_t)(sizeof a / 2u)
#define NTUNE 6u                                /* (0: YOUR SONG) */
static const tune_t TUNE[NTUNE] = {             /* a beat: kick, snare and hat, a bit a step of each bar */
    {"YOUR SONG", 0, 0, 0, 0, 0, 0},
    {"TWINKLE", 90, 0x0101, 0x1010, 0x5555, T_TWINKLE, TUNE_N(T_TWINKLE)},
    {"ODE TO JOY", 100, 0x0101, 0x7575, 0, T_ODE, TUNE_N(T_ODE)},
    {"JINGLE BELLS", 110, 0x1111, 0x1010, 0x4444, T_JINGLE, TUNE_N(T_JINGLE)},
    {"MARY'S LAMB", 100, 0x0481, 0x1010, 0x5555, T_MARY, TUNE_N(T_MARY)},
    {"FRERE JACQUES", 100, 0x0501, 0x1010, 0x5555, T_FRERE, TUNE_N(T_FRERE)},
};
static volatile uint8_t gm_run, gm_go, gm_over, gm_beat;   /* it runs; its tick 0 has come; it is over; the count's beat */
static volatile int32_t gm_now = -(int32_t)GM_LEAD;        /* where it is, in ticks from the tune's start */
static uint8_t gm_tune, gm_trk = 2, gm_bpm[NTUNE];
static uint32_t gm_n, gm_len;                   /* its notes; its length in ticks */
static uint16_t gm_at[CHAIN_MAX];               /* YOUR SONG: the step each slot of the chain starts on (past the end:
                                                 * 0xFFFF) */

static void gm_tick(uint32_t tick, uint32_t ofs)   /* (the interrupt) the rest of the music, and where it is */
{
    int32_t t = (int32_t)tick - (int32_t)GM_LEAD;
    uint32_t step, st, i, tr, cnt;
    gm_now = t;
    if (t < 0) { gm_beat = (uint8_t)(tick / 24u + 1u); if (!(tick % 24u)) click_trig(!tick, ofs); return; }
    gm_beat = 0;
    if (t >= (int32_t)gm_len + 48) { gm_over = 1; return; }
    if (t % 6 || t >= (int32_t)gm_len) return;
    step = (uint32_t)t / 6u; st = step % NSTEP;
    if (!gm_tune) {                             /* her song, once through: every track but the one that falls */
        const pat_t *p;
        uint32_t b = 0;
        while (b + 1u < CHAIN_MAX && step >= gm_at[b + 1u]) b++;   /* (the slot it is in, by where each starts) */
        p = &song.p[song.chain[b] % NPAT];
        st = step - gm_at[b];
        for (tr = 0; tr < NTRK; tr++) {
            if (tr == gm_trk || !song.lvl[tr]) continue;
            cnt = p->cnt[tr] > MAXN ? MAXN : p->cnt[tr];
            for (i = 0; i < cnt; i++) {
                note_t q = p->n[tr][i];
                if (q.s != st) continue;
                if (!tr) drum_trig(q.n, ofs, q.x & X_LOUD); else voice_start(tr, q.n, ofs, (uint32_t)q.l * 6u - 1u, q.x & X_LOUD);
            }
        }
    } else if (song.lvl[0]) {                   /* a tune: its beat */
        const tune_t *u = &TUNE[gm_tune];
        if (u->kick >> st & 1u) drum_trig(0, ofs, 0);
        if (u->snare >> st & 1u) drum_trig(2, ofs, 0);
        if (u->hat >> st & 1u) drum_trig(4, ofs, 0);
    }
}

/* the sequencer. The main loop writes what to play, the interrupt writes where it is */
static volatile uint8_t sq_song, sq_slot_req, sq_pat_req;   /* the song or one pattern; where the song starts; the pattern */
static volatile uint8_t sq_step = 0xFF, sq_pat, sq_slot;    /* the step that sounds (0xFF: stopped), its pattern, its slot */
static volatile uint32_t sq_tick;
/* the count-in: the ticks asked for at the next start; the ticks it lasts this time; the beat it is on (1..4, 0: it
 * is not counting); the ticks left of it. And the click: on while REC is */
static volatile uint8_t sq_lead_req, sq_lead, sq_beat, sq_left, sq_click;

static void seq_notes(uint32_t step, uint32_t ofs, uint32_t late)   /* the notes of the step that sounds; late: the
                                                 * ticks it was put off by (swing), taken off its length */
{
    uint32_t t, i, cnt;
    const pat_t *p = &song.p[sq_pat];
    for (t = 0; t < NTRK; t++) {
        if (!song.lvl[t]) continue;
        cnt = p->cnt[t] > MAXN ? MAXN : p->cnt[t];
        for (i = 0; i < cnt; i++) {
            note_t q = p->n[t][i];
            if (q.s != step) continue;
            if (q.x & X_REC) { song.p[sq_pat].n[t][i].x = (uint8_t)(q.x & ~X_REC); continue; }
            if (!t) drum_trig(q.n, ofs, q.x & X_LOUD);
            else voice_start(t, q.n, ofs, (uint32_t)q.l * 6u - 1u - (late < q.l * 6u - 2u ? late : 0u), q.x & X_LOUD);
        }
    }
}
static uint8_t sq_due = 0xFF, sq_due_t;          /* swing: a step put off, and the pattern's tick it sounds on */
static uint32_t swing_late(uint32_t step)       /* swing: the ticks a step comes late. The second eighth of each beat
                                                 * (step 3 of 1..4) by twice the swing, the sixteenths either side of it
                                                 * by the swing: so eighths swing, and sixteenths still fall in order */
{
    uint32_t sw = song.swing > SWING_MAX ? SWING_MAX : song.swing;
    return step & 1u ? sw : (step & 3u) == 2u ? 2u * sw : 0u;
}
static void seq_tick(uint32_t tick, uint32_t ofs)           /* 24 times a quarter while the transport runs */
{
    uint32_t v, step, slot, late;
    for (v = 0; v < NV; v++)                    /* the notes that are over */
        if (voice[v].on && voice[v].ticks && !--voice[v].ticks) voice_release(&voice[v]);
    if (gm_run) {                               /* playing along: its own music, from its own tick 0 */
        if (!tick) gm_go = 1;
        if (gm_go) gm_tick(tick, ofs);
        return;
    }
    if (!tick) { sq_lead = sq_lead_req; sq_lead_req = 0; sq_due = 0xFF; }
    if (sq_click && !(tick % 24u)) click_trig(!(tick % 96u), ofs);
    if (tick < sq_lead) { sq_beat = (uint8_t)(tick / 24u + 1u); sq_left = (uint8_t)(sq_lead - tick); return; }
    tick -= sq_lead;                            /* (the pattern's own ticks, from where it starts) */
    sq_beat = 0; sq_left = 0;
    sq_tick = tick;
    if (sq_due != 0xFF && (tick % 96u) == sq_due_t) {   /* a step put off by the swing: now (never past its bar's end) */
        seq_notes(sq_due, ofs, swing_late(sq_due));
        sq_due = 0xFF;
    }
    if (tick % 6u) return;
    step = !tick ? 0u : sq_step + 1u;           /* (the step in the pattern: a pattern is 1, 2 or 4 bars) */
    if (tick && step >= pat_steps(sq_pat)) step = 0;
    if (!step) {                                /* a pattern begins: the next slot of the song, or the pattern on the screen */
        uint32_t len = song.chain_len ? song.chain_len : 1u;
        slot = !tick ? sq_slot_req : sq_slot + 1u;
        if (slot >= len) slot = 0;
        sq_slot = (uint8_t)slot;
        sq_pat = sq_song ? song.chain[slot] % NPAT : sq_pat_req % NPAT;
    }
    sq_step = (uint8_t)step;
    if (!(late = swing_late(step))) seq_notes(step, ofs, 0);
    else { sq_due = (uint8_t)step; sq_due_t = (uint8_t)((tick + late) % 96u); }
}
#define CLOCK_TICK(tick, ofs) seq_tick(tick, ofs)
#include "kit_clock.h"

/* how long the sound takes to work out, for the voice test: the interrupt adds up each block's time and keeps the
 * longest; the main loop reads them and asks for the longest to start again (au_reset) */
#ifdef DINGHY_HOST
#include <time.h>
static uint32_t au_now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint32_t)(t.tv_sec * 24000000u + t.tv_nsec / 42u); }
#else
#define au_now fm1_ticks
#endif
#define AU_TICKS_PER_US 24u
static volatile uint32_t au_sum, au_blocks, au_max, au_over, au_reset;
static void app_audio(int32_t *out, uint32_t n)
{
    static uint32_t was_run;
    uint32_t v, t0 = au_now(), dt;
    ev_take();
    clock_audio(n);                             /* the transport first: its ticks for this block */
    if (was_run && !clk_run) {                  /* stopped: what the sequencer started ends */
        for (v = 0; v < NV; v++)
            if (voice[v].on && !voice[v].live) voice_release(&voice[v]);
        sq_step = 0xFF; sq_beat = 0; sq_left = 0;
    }
    was_run = clk_run;
    lfo_ph += 129646000u;                       /* the wobble: 5.2 Hz (a block is 256 frames) */
    for (v = 0; v < NV; v++)
        if (voice[v].on) { voice_block(&voice[v]); voice_render(&voice[v], out, n); }
    for (v = 0; v < NDRUM; v++)
        if (drum[v].on) drum_render(v, out, n);
    if (click.a) click_render(out, n);
    dt = au_now() - t0;
    if (au_reset) { au_reset = 0; au_max = 0; }
    au_sum += dt; au_blocks++;
    if (dt > au_max) au_max = dt;
    if (dt * 441u > n * 240000u) au_over++;     /* longer than the block lasts (n / 44100 s): the sound broke up */
}
static int quiet(void)                          /* nothing sounds, not even a release */
{
    uint32_t v;
    for (v = 0; v < NV; v++) if (voice[v].on) return 0;
    for (v = 0; v < NDRUM; v++) if (drum[v].on) return 0;
    return !click.a && ev_r == ev_w;
}

/* ---- what the player sees and does */
enum { V_TRACKS, V_EDIT, V_SONG, V_LESSONS, V_SOUND, V_SONGS, V_GAME };
static struct {
    uint8_t view, trk, pat, cur, slot, len, rec;
    uint8_t top[NTRK], last[NTRK];              /* the editor: the top row's note, the last note played (255: none) */
    uint8_t fit_trk, fit_pat;
    uint8_t lsn, sng;                           /* the lessons, the songs: the one under the cursor */
    uint8_t chord[NTRK];                        /* the editor, a pitched track: what a key puts in (CHORD; 0: a note) */
    uint8_t stay;                               /* the editor: the cursor stays where it is after a key (EDIT again),
                                                 * and a new key there takes the place of what was there (to try notes) */
    uint8_t gm;                                 /* play along: the tune under the cursor (0: YOUR SONG) */
} ui = {V_TRACKS, 2, 0, 0, 0, 2, 0, {0, 47, 71, 59, 59}, {255, 255, 255, 255, 255}, 255, 255, 0, 0};
static uint32_t redraw = 1, dirty, t_change, save_req;
static char toast[32];                          /* the result in a word or two, over the middle, for about a second */
static uint32_t toast_until, toast_kind, boot_on = 1;   /* boot_on: the opening screen is still up */
enum { TK_OK, TK_INFO, TK_WARN, TK_DANGER };    /* done (green), a value (white), a warning (amber), erased (red) */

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
static void say(const char *s, uint32_t kind)
{
    uint32_t i;
    for (i = 0; i < sizeof toast - 1u && s[i]; i++) toast[i] = s[i];
    toast[i] = 0;
    toast_kind = kind;
    toast_until = fm1_ms + 1200u;
    redraw = 1;
}
static void say_u(const char *a, uint32_t v) { char s[32]; put_u(put(s, a), v); say(s, TK_INFO); }
static void say_s(const char *a, const char *b, uint32_t kind) { char s[40]; put(put(s, a), b); say(s, kind); }
static void edited(void)
{
    dirty = 1; t_change = fm1_ms; redraw = 1;
    if (gone_ok && gone_slot == prefs.cur) gone_ok = 0;     /* (something new is where the erased song was: it stays gone) */
}
/* What writes the flash at once (another song opened, one erased or brought back, back to new) is a job: asked for
 * here, with everything made silent, and done by the main loop on the pass when it is */
enum { JOB_NONE, JOB_OPEN, JOB_ERASE, JOB_BACK, JOB_COPY, JOB_LIKE_NEW };
static uint8_t job, job_slot, job_to;           /* (job_to: where a copy goes) */
static void job_ask(uint32_t what, uint32_t slot)
{
    job = (uint8_t)what; job_slot = (uint8_t)slot;
    if (clk_run) clock_stop();
    ev_put(EV_HUSH, 0, 0);
}
static int32_t clampi(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }

/* the lessons: each a row of small things to do, one after the other. The hint line says the next, its button
 * blinks (for the keys, the ones meant glow), and a bar above the hint shows how far she is. Nothing is locked: every
 * control works as ever, and a lesson only watches for the thing it asked for. GLO shows the lessons, GLO again
 * starts the one under the cursor, and GLO while one runs ends it. The first one starts with the FM-1 until it has
 * been gone through to its end once (prefs.learnt, a bit a lesson, kept in the settings).
 * A step is done by something she does (lesson_did, from where it happens), or by how things then stand
 * (lesson_state, looked at on every pass) */
enum { LE_PLAY, LE_STOP, LE_TRACK, LE_EDIT, LE_NOTE, LE_MOVE, LE_UNDO, LE_HOME, LE_SONG, LE_PLAYSONG, LE_COPY, LE_BAR,
       LE_KEY, LE_SOUND, LE_SHAPE,              /* on the sound's screen: a key played, a sound picked, a knob turned */
       LE_SHAPE_END = LE_SHAPE + 3,             /* (LE_SHAPE + which of the four) */
       LE_RECNOTE,                              /* a key was recorded */
       LE_WAVE, LE_KEEP,                        /* on the sound's screen: a wave picked; the sound kept (SAVE) */
       LE_TAKE,                                 /* a take kept (SAVE, asked KEEP IT) */
       LE_NEWSONG, LE_OPENED,                   /* from the songs' screen: a new song made; a kept one opened */
       LE_BEAT,                                 /* a ready-made beat put in (KNOB 4 on the drums) */
       LE_TUNE,                                 /* four keys played into LEAD (LE_NOTE, counted) */
       LS_DRUMS,                                /* from here on: how things stand. The drums are open in the editor; */
       LS_KICKS, LS_SNARES, LS_HATS,            /* a kick on every beat; a snare on 2 and on 4; four hats; */
       LS_EDITOPEN, LS_PLUS,                    /* the editor is open; the song's cursor is on the +; */
       LS_SOUNDOPEN,                            /* the sound's screen is open; */
       LS_RECON, LS_RECOFF,                     /* REC is on; REC is off; */
       LS_SONGSOPEN, LS_FREE, LS_OTHER,         /* the songs' screen open; its cursor on a free place; on another song; */
       LS_BASS, LS_BASS4,                       /* the bass open in the editor; a bass note on 1 2 3 4; */
       LS_HAPPY, LS_LEAD };                     /* the HAPPY scale; LEAD picked */
#define L_NOBTN 255u                            /* a step done with a knob: nothing to light */
#define L_KEYS 254u                             /* a step done on the keys: they all glow */
#define L_DRUMKEYS 240u                         /* + a drum: the keys that play that drum glow */
#define L_ANYVIEW 255u
typedef struct { const char *ctl, *words; uint8_t btn, view, ev; } lstep_t;
static const lstep_t L_FIRST[] = {              /* what the controls are: ten of them, once each */
    {"PLAY", " STARTS IT", BTN_PLAY, L_ANYVIEW, LE_PLAY},
    {"PLAY", " STOPS IT", BTN_PLAY, L_ANYVIEW, LE_STOP},
    {"SELECT", " PICKS A TRACK", L_NOBTN, V_TRACKS, LE_TRACK},
    {"EDIT", " OPENS IT", BTN_EDIT, L_ANYVIEW, LE_EDIT},
    {"KEYS", " ADD NOTES", L_KEYS, V_EDIT, LE_NOTE},
    {"SELECT", " MOVES ALONG", L_NOBTN, V_EDIT, LE_MOVE},
    {"FX", " TAKES IT BACK", BTN_FX, L_ANYVIEW, LE_UNDO},
    {"HOME", " GOES BACK", BTN_HOME, L_ANYVIEW, LE_HOME},
    {"SEQ", " SHOWS THE SONG", BTN_SEQ, L_ANYVIEW, LE_SONG},
    {"PLAY", " PLAYS THE SONG", BTN_PLAY, V_SONG, LE_PLAYSONG},
};
static const lstep_t L_BEAT[] = {               /* a beat from nothing, in an empty pattern: kick, snare, hats, and
                                                 * a listen after each, to hear what each one adds */
    {"EDIT", " OPENS THE DRUMS", BTN_EDIT, L_ANYVIEW, LS_DRUMS},
    {"KICK", " ON 1 2 3 4", L_DRUMKEYS + 0u, V_EDIT, LS_KICKS},
    {"PLAY", " HEARS THE KICK", BTN_PLAY, L_ANYVIEW, LE_PLAY},
    {"PLAY", " STOPS IT", BTN_PLAY, L_ANYVIEW, LE_STOP},
    {"SNARE", " ON 2 AND 4", L_DRUMKEYS + 2u, V_EDIT, LS_SNARES},
    {"PLAY", " HEARS THE SNARE", BTN_PLAY, L_ANYVIEW, LE_PLAY},
    {"PLAY", " STOPS IT", BTN_PLAY, L_ANYVIEW, LE_STOP},
    {"HAT", " IN BETWEEN", L_DRUMKEYS + 4u, V_EDIT, LS_HATS},
    {"PLAY", " HEARS THE BEAT", BTN_PLAY, L_ANYVIEW, LE_PLAY},
    {"PLAY", " STOPS IT", BTN_PLAY, L_ANYVIEW, LE_STOP},
};
static const lstep_t L_SONG[] = {               /* a song is parts in a row: hear it, copy a part, change it, add it */
    {"SEQ", " SHOWS THE SONG", BTN_SEQ, L_ANYVIEW, LE_SONG},
    {"PLAY", " PLAYS THE SONG", BTN_PLAY, V_SONG, LE_PLAYSONG},
    {"PLAY", " STOPS IT", BTN_PLAY, L_ANYVIEW, LE_STOP},
    {"HOME", " GOES BACK", BTN_HOME, L_ANYVIEW, LE_HOME},
    {"SEL", " COPIES A PART", BTN_SEL, L_ANYVIEW, LE_COPY},
    {"EDIT", " OPENS THE COPY", BTN_EDIT, L_ANYVIEW, LS_EDITOPEN},
    {"KEYS", " CHANGE IT", L_KEYS, V_EDIT, LE_NOTE},
    {"SEQ", " SHOWS THE SONG", BTN_SEQ, L_ANYVIEW, LE_SONG},
    {"SELECT", " GOES TO THE +", L_NOBTN, V_SONG, LS_PLUS},
    {"PRESETS", " ADDS IT", L_NOBTN, V_SONG, LE_BAR},
    {"PLAY", " PLAYS THE SONG", BTN_PLAY, V_SONG, LE_PLAYSONG},
};
static const lstep_t L_SOUND[] = {              /* a sound, shaped: pick one, then the four knobs, one at a time, and
                                                 * a key after each to hear what it did */
    {"ENV", " OPENS THE SOUND", BTN_ENV, L_ANYVIEW, LS_SOUNDOPEN},
    {"KEYS", " PLAY IT", L_KEYS, V_SOUND, LE_KEY},
    {"PRESETS", " PICKS ONE", L_NOBTN, V_SOUND, LE_SOUND},
    {"SELECT", " PICKS A WAVE", L_NOBTN, V_SOUND, LE_WAVE},
    {"KEYS", " PLAY IT", L_KEYS, V_SOUND, LE_KEY},
    {"KNOB 1", " IS THE START", L_NOBTN, V_SOUND, LE_SHAPE + SH_START},
    {"KEYS", " PLAY IT", L_KEYS, V_SOUND, LE_KEY},
    {"KNOB 2", " IS THE RING", L_NOBTN, V_SOUND, LE_SHAPE + SH_RING},
    {"KEYS", " PLAY IT", L_KEYS, V_SOUND, LE_KEY},
    {"KNOB 3", " IS HOW BRIGHT", L_NOBTN, V_SOUND, LE_SHAPE + SH_BRIGHT},
    {"KEYS", " PLAY IT", L_KEYS, V_SOUND, LE_KEY},
    {"KNOB 4", " IS THE WOBBLE", L_NOBTN, V_SOUND, LE_SHAPE + SH_WOBBLE},
    {"KEYS", " PLAY IT", L_KEYS, V_SOUND, LE_KEY},
    {"SAVE", " KEEPS IT", BTN_SAVE, V_SOUND, LE_KEEP},
};
static const lstep_t L_REC[] = {                /* recording: REC, PLAY counts in, the keys along with it, and back */
    {"REC", " IS FOR RECORDING", BTN_REC, L_ANYVIEW, LS_RECON},
    {"PLAY", " COUNTS YOU IN", BTN_PLAY, L_ANYVIEW, LE_PLAY},
    {"KEYS", " PLAY ALONG", L_KEYS, L_ANYVIEW, LE_RECNOTE},
    {"PLAY", " STOPS IT", BTN_PLAY, L_ANYVIEW, LE_STOP},
    {"SAVE", " KEEPS IT", BTN_SAVE, L_ANYVIEW, LE_TAKE},
    {"REC", " SWITCHES IT OFF", BTN_REC, L_ANYVIEW, LS_RECOFF},
    {"PLAY", " PLAYS IT BACK", BTN_PLAY, L_ANYVIEW, LE_PLAY},
    {"PLAY", " STOPS IT", BTN_PLAY, L_ANYVIEW, LE_STOP},
};
static const lstep_t L_MINE[] = {               /* the songs' screen: a new song, then back to the one before */
    {"LFO", " SHOWS YOUR SONGS", BTN_LFO, L_ANYVIEW, LS_SONGSOPEN},
    {"SELECT", " TO A SPACE", L_NOBTN, V_SONGS, LS_FREE},
    {"LFO", " MAKES A NEW ONE", BTN_LFO, V_SONGS, LE_NEWSONG},
    {"KEYS", " ADD NOTES", L_KEYS, V_EDIT, LE_NOTE},
    {"LFO", " SHOWS YOUR SONGS", BTN_LFO, L_ANYVIEW, LS_SONGSOPEN},
    {"SELECT", " TO THE OLD ONE", L_NOBTN, V_SONGS, LS_OTHER},
    {"LFO", " OPENS IT", BTN_LFO, V_SONGS, LE_OPENED},
    {"PLAY", " STARTS IT", BTN_PLAY, L_ANYVIEW, LE_PLAY},
    {"PLAY", " STOPS IT", BTN_PLAY, L_ANYVIEW, LE_STOP},
};
static const lstep_t L_BASS[] = {               /* a beat ready-made, and a bass line under it, a note a beat */
    {"EDIT", " OPENS THE DRUMS", BTN_EDIT, L_ANYVIEW, LS_DRUMS},
    {"KNOB 4", " PICKS A BEAT", L_NOBTN, V_EDIT, LE_BEAT},
    {"PLAY", " HEARS THE BEAT", BTN_PLAY, L_ANYVIEW, LE_PLAY},
    {"PLAY", " STOPS IT", BTN_PLAY, L_ANYVIEW, LE_STOP},
    {"ALGORITHM", " TO BASS", L_NOBTN, V_EDIT, LS_BASS},
    {"KEYS", " ON 1 2 3 4", L_KEYS, V_EDIT, LS_BASS4},
    {"PLAY", " HEARS THEM BOTH", BTN_PLAY, L_ANYVIEW, LE_PLAY},
    {"PLAY", " STOPS IT", BTN_PLAY, L_ANYVIEW, LE_STOP},
};
static const lstep_t L_TUNE[] = {               /* a tune over the beat and the bass, in notes that go together */
    {"SEQ", " SHOWS THE SONG", BTN_SEQ, L_ANYVIEW, LE_SONG},
    {"KNOB 4", " PICKS HAPPY", L_NOBTN, V_SONG, LS_HAPPY},
    {"HOME", " GOES BACK", BTN_HOME, L_ANYVIEW, LE_HOME},
    {"SELECT", " PICKS LEAD", L_NOBTN, V_TRACKS, LS_LEAD},
    {"KEYS", " ADD A TUNE", L_KEYS, V_EDIT, LE_TUNE},
    {"PLAY", " HEARS IT ALL", BTN_PLAY, L_ANYVIEW, LE_PLAY},
    {"PLAY", " STOPS IT", BTN_PLAY, L_ANYVIEW, LE_STOP},
    {"SAVE", " KEEPS IT", BTN_SAVE, L_ANYVIEW, LE_TAKE},
};
#define NLESSON 8u                              /* (a bit each in prefs.learnt: eight at most) */
static const struct { const char *name; const lstep_t *step; uint8_t n; } LESSONS[NLESSON] = {
    {"FIRST STEPS", L_FIRST, sizeof L_FIRST / sizeof L_FIRST[0]},
    {"MAKE A BEAT", L_BEAT, sizeof L_BEAT / sizeof L_BEAT[0]},
    {"MAKE A SONG", L_SONG, sizeof L_SONG / sizeof L_SONG[0]},
    {"MAKE A SOUND", L_SOUND, sizeof L_SOUND / sizeof L_SOUND[0]},
    {"RECORD A TUNE", L_REC, sizeof L_REC / sizeof L_REC[0]},
    {"MY SONGS", L_MINE, sizeof L_MINE / sizeof L_MINE[0]},
    {"BASS AND BEAT", L_BASS, sizeof L_BASS / sizeof L_BASS[0]},
    {"A TUNE ON TOP", L_TUNE, sizeof L_TUNE / sizeof L_TUNE[0]},
};
static uint8_t lesson_on, lesson_which, lesson_step, lesson_after;   /* (lesson_after: 1 + the lesson to start once a new
                                                                       * song is open) */
static uint8_t lesson_cnt;                      /* A TUNE ON TOP: the keys played into LEAD so far */
static int place_free(uint32_t i) { return !shelf[i].used && i != prefs.cur; }
static int pat_empty(uint32_t i) { return !(song.p[i].cnt[0] | song.p[i].cnt[1] | song.p[i].cnt[2] | song.p[i].cnt[3]); }
static void lesson_start(uint32_t which)
{
    uint32_t i, j = NPAT;
    if (which >= NLESSON) return;
    ui.stay = 0;                                /* (the lessons count on the cursor moving on) */
    if (which == 5u) {                          /* MY SONGS: a free place for the new one; the open one is kept first */
        for (i = 0; i < NSONG && !place_free(i); i++) {}
        if (i == NSONG) { say("NO FREE PLACE", TK_WARN); return; }
        dirty = 1;
    }
    if (which == 1u || which == 2u || which == 6u) {   /* a beat is made in an empty pattern, a part is copied into one */
        for (i = which == 2u; i < NPAT && j == NPAT; i++)
            if (pat_empty((ui.pat + i) % NPAT)) j = (ui.pat + i) % NPAT;
        if (j == NPAT || (which == 2u && song.chain_len >= CHAIN_MAX)) {   /* no room in this song: a new one, in a free place */
            for (i = 1; i < NSONG && shelf[(prefs.cur + i) % NSONG].used; i++) {}
            if (i < NSONG) { lesson_after = (uint8_t)(which + 1u); job_ask(JOB_OPEN, (prefs.cur + i) % NSONG); return; }
            say(j == NPAT ? "NO EMPTY PATTERN" : "THE SONG IS FULL", TK_WARN);
            return;
        }
    }
    if (clk_run) clock_stop();
    if (which == 1u || which == 6u) { ui.pat = (uint8_t)j; ui.trk = 0; ui.cur = 0; }   /* MAKE A BEAT: that pattern, the drums, step 1 */
    if (which == 6u) ui.len = 4;                /* BASS AND BEAT: a note a beat, and the cursor on to the next beat */
    if (which == 7u)                            /* A TUNE ON TOP: a pattern with a beat or a bass in it and no tune yet,
                                                 * if there is one (as BASS AND BEAT leaves it) */
        for (i = 0; i < NPAT; i++) {
            const pat_t *p = &song.p[(ui.pat + i) % NPAT];
            if (!p->cnt[2] && (p->cnt[0] || p->cnt[1])) { ui.pat = (uint8_t)((ui.pat + i) % NPAT); break; }
        }
    lesson_cnt = 0;
    if (which == 3u && !ui.trk) ui.trk = 2;     /* MAKE A SOUND: a track with a sound to shape */
    ui.view = V_TRACKS;
    lesson_which = (uint8_t)which;
    lesson_step = 0;
    lesson_on = 1;
    redraw = 1;
}
static void lesson_next(void)                   /* this step is done: the next, or the lesson is over */
{
    if (++lesson_step >= LESSONS[lesson_which].n) {
        lesson_on = 0;
        if (!(prefs.learnt >> lesson_which & 1u)) { prefs.learnt |= (uint8_t)(1u << lesson_which); set_dirty = 1; }
        say("WELL DONE", TK_OK);
    }
    redraw = 1;
}
static void lesson_did(uint32_t what)           /* she did this: if it is what the lesson asked for, on to the next */
{
    uint32_t ev;
    if (!lesson_on) return;
    ev = LESSONS[lesson_which].step[lesson_step].ev;
    if (ev == LE_TUNE && what == LE_NOTE && ui.trk == 2u && ++lesson_cnt >= 4u) { lesson_cnt = 0; lesson_next(); return; }
    if (ev == what || (ev == LE_PLAY && what == LE_PLAYSONG)) lesson_next();   /* (the song started is music started, too) */
}
static uint32_t lesson_boxes(uint32_t *drum);
static int lesson_state(uint32_t ev)            /* how things stand, for the steps that are done by that */
{
    const pat_t *p = &song.p[ui.pat];
    uint32_t i, n = 0;
    switch (ev) {
    case LS_DRUMS: return ui.view == V_EDIT && !ui.trk;
    case LS_KICKS: return note_find(p, 0, 0, 0) >= 0 && note_find(p, 0, 4, 0) >= 0 && note_find(p, 0, 8, 0) >= 0 && note_find(p, 0, 12, 0) >= 0;
    case LS_SNARES: return note_find(p, 0, 4, 2) >= 0 && note_find(p, 0, 12, 2) >= 0;
    case LS_HATS: for (i = 0; i < p->cnt[0]; i++) n += p->n[0][i].n == 4u; return n >= 4u;
    case LS_EDITOPEN: return ui.view == V_EDIT;
    case LS_PLUS: return ui.view == V_SONG && ui.slot == song.chain_len;
    case LS_SOUNDOPEN: return ui.view == V_SOUND;
    case LS_RECON: return ui.rec != 0u;
    case LS_RECOFF: return !ui.rec;
    case LS_SONGSOPEN: return ui.view == V_SONGS;
    case LS_FREE: return ui.view == V_SONGS && place_free(ui.sng);
    case LS_OTHER: return ui.view == V_SONGS && shelf[ui.sng].used && ui.sng != prefs.cur;
    case LS_BASS: return ui.view == V_EDIT && ui.trk == 1u;
    case LS_BASS4: return lesson_boxes(&i) == 0u && p->cnt[1] != 0u;
    case LS_HAPPY: return song.scale == 1u;
    case LS_LEAD: return ui.trk == 2u;
    default: return 0;
    }
}
static void lesson_poll(void)                   /* every pass */
{
    uint32_t ev;
    if (!lesson_on) return;
    ev = LESSONS[lesson_which].step[lesson_step].ev;
    if (ev >= LS_DRUMS && lesson_state(ev)) lesson_next();
}
static uint32_t lesson_boxes(uint32_t *drum)    /* MAKE A BEAT, on the drums: the steps where the drum asked for still
                                                 * goes (a bit a step), drawn as empty boxes in its row. BASS AND BEAT,
                                                 * on the bass: the beats with no note starting on them yet (*drum 255:
                                                 * boxes the height of the grid) */
{
    static const uint16_t AT[3] = {0x1111u, 0x1010u, 0x4444u};   /* kick on 1 2 3 4, snare on 2 and 4, hats between */
    static const uint8_t DR[3] = {0, 2, 4};
    const pat_t *p = &song.p[ui.pat];
    uint32_t ev, k, m, s, i;
    if (!lesson_on) return 0;
    ev = LESSONS[lesson_which].step[lesson_step].ev;
    if (ev == LS_BASS4) {                       /* (looked at from anywhere: whether it is done) */
        *drum = 255; m = 0x1111u;
        for (i = 0; i < p->cnt[1]; i++) if (p->n[1][i].s < NSTEP) m &= ~(1u << p->n[1][i].s);
        return m;
    }
    if (ui.view != V_EDIT || ui.trk) return 0;
    if (ev < LS_KICKS || ev > LS_HATS) return 0;
    k = ev - LS_KICKS; *drum = DR[k]; m = AT[k];
    for (s = 0; s < NSTEP; s++)
        if ((m >> s & 1u) && note_find(p, 0, s, DR[k]) >= 0) m &= ~(1u << s);
    return m;
}
static uint32_t lesson_ask(const char **ctl, const char **words)   /* what it asks for now -> what to light: a button, L_KEYS,
                                                                    * L_DRUMKEYS + a drum, or L_NOBTN */
{
    const lstep_t *q = &LESSONS[lesson_which].step[lesson_step];
    uint32_t drums = q->ev == LS_DRUMS || (q->btn >= L_DRUMKEYS && q->btn < L_DRUMKEYS + NDRUM);
    if (q->view != L_ANYVIEW && q->view != ui.view) {       /* not on the screen where the step is done: first the way there */
        if (q->view == V_TRACKS) { *ctl = "HOME"; *words = " GOES BACK"; return BTN_HOME; }
        if (q->view == V_EDIT) { *ctl = "EDIT"; *words = " OPENS IT"; return BTN_EDIT; }
        if (q->view == V_SOUND) { *ctl = "ENV"; *words = " OPENS THE SOUND"; return BTN_ENV; }
        if (q->view == V_SONGS && ui.view == V_SOUND) { *ctl = "HOME"; *words = " GOES BACK"; return BTN_HOME; }   /* (LFO is the siren there) */
        if (q->view == V_SONGS) { *ctl = "LFO"; *words = " SHOWS YOUR SONGS"; return BTN_LFO; }
        if (q->view == V_EDIT && q->ev == LS_BASS && ui.view == V_TRACKS && ui.trk == 1u) { *ctl = "EDIT"; *words = " OPENS IT"; return BTN_EDIT; }
        *ctl = "SEQ"; *words = " SHOWS THE SONG"; return BTN_SEQ;
    }
    if (drums && ui.trk && ui.view == V_EDIT) { *ctl = "ALGORITHM"; *words = " TO DRUM"; return L_NOBTN; }   /* another track is open */
    if ((q->ev == LS_BASS4 || q->ev == LE_TUNE) && ui.view == V_EDIT && ui.trk != (q->ev == LS_BASS4 ? 1u : 2u)) {
        *ctl = "ALGORITHM"; *words = q->ev == LS_BASS4 ? " TO BASS" : " TO LEAD"; return L_NOBTN;
    }
    if (q->ev == LS_LEAD && ui.view == V_EDIT) { *ctl = "ALGORITHM"; *words = " TO LEAD"; return L_NOBTN; }
    if (q->ev == LS_BASS4 && ui.view == V_EDIT) {   /* the cursor not on a box: move */
        uint32_t d, m = lesson_boxes(&d);
        if (m && !(m >> ui.cur & 1u)) { *ctl = "SELECT"; *words = " TO A BOX"; return L_NOBTN; }
    }
    if (q->ev == LE_NEWSONG && !place_free(ui.sng)) { *ctl = "SELECT"; *words = " TO A SPACE"; return L_NOBTN; }
    if (q->ev == LE_OPENED && !(shelf[ui.sng].used && ui.sng != prefs.cur)) { *ctl = "SELECT"; *words = " TO THE OLD ONE"; return L_NOBTN; }
    if (q->btn >= L_DRUMKEYS && q->btn < L_DRUMKEYS + NDRUM && ui.view == V_EDIT) {   /* the cursor not on a box: move */
        uint32_t d, m = lesson_boxes(&d);
        if (m && !(m >> ui.cur & 1u)) { *ctl = "SELECT"; *words = " TO A BOX"; return L_NOBTN; }
    }
    if (q->ev == LE_RECNOTE && !ui.rec) { *ctl = "REC"; *words = " IS FOR RECORDING"; return BTN_REC; }   /* (keys record only so) */
    if (q->ev == LE_RECNOTE && !clk_run) { *ctl = "PLAY"; *words = " COUNTS YOU IN"; return BTN_PLAY; }
    *ctl = q->ctl;
    *words = q == &L_FIRST[4] && !ui.trk ? " ADD HITS" : q->words;   /* (KEYS ADD NOTES, on the drums) */
    return q->btn;
}

static uint8_t take_mask, take_n, take_ask, take_in;   /* a take (below) */
static void take_clear(void) { take_mask = take_n = take_ask = 0; }

/* undo: the pattern that is about to change, and the chain, eight times back */
#define UNDO_N 8u
static struct { uint8_t pat, chain_len, chain[CHAIN_MAX], bars; pat_t d; } undo_buf[UNDO_N];
static uint32_t undo_cnt, undo_pos;
static void undo_push(uint32_t pat)
{
    uint32_t i, k = undo_pos % UNDO_N;
    if (take_mask && !take_in) take_clear();    /* (anything else changed meanwhile: the take is kept as it is) */
    undo_buf[k].pat = (uint8_t)pat;
    undo_buf[k].chain_len = song.chain_len;
    for (i = 0; i < CHAIN_MAX; i++) undo_buf[k].chain[i] = song.chain[i];
    undo_buf[k].d = song.p[pat];
    undo_buf[k].bars = song.bars[pat];
    undo_pos++;
    if (undo_cnt < UNDO_N) undo_cnt++;
}
static void undo_back(void)                     /* the last change, taken back (quietly) */
{
    uint32_t i, k;
    undo_pos--; undo_cnt--;
    k = undo_pos % UNDO_N;
    song.p[undo_buf[k].pat] = undo_buf[k].d;
    song.bars[undo_buf[k].pat] = undo_buf[k].bars;
    for (i = 0; i < CHAIN_MAX; i++) song.chain[i] = undo_buf[k].chain[i];
    song.chain_len = undo_buf[k].chain_len;
    if (ui.slot > song.chain_len) ui.slot = song.chain_len;
    ui.fit_pat = 255;
    edited();
}
static void undo_pop(void)
{
    if (!undo_cnt) { say("NOTHING TO UNDO", TK_WARN); lesson_did(LE_UNDO); return; }   /* (FX was shown all the same) */
    undo_back();
    say("UNDONE", TK_OK);
    lesson_did(LE_UNDO);
}

/* a take: what one go of recording put in (from REC with PLAY until either stops). Each pattern it touches goes on the
 * undo list once, as it was, not once a note; when it ends, KEEP IT asks: SAVE keeps it, FX throws all of it away
 * (TRY AGAIN), anything else keeps it too. Kept, FX can still take it back, a pattern at a time */
static void take_touch(uint32_t pat)            /* a key is recorded into pat */
{
    if (take_mask >> pat & 1u) return;
    take_in = 1; undo_push(pat); take_in = 0;
    take_mask |= (uint8_t)(1u << pat); take_n++;
}
static void take_keep(void) { take_clear(); say("KEPT", TK_OK); lesson_did(LE_TAKE); }
static void take_toss(void)
{
    while (take_n && undo_cnt) { undo_back(); take_n--; }
    take_clear();
    say("TRY AGAIN", TK_INFO);
    if (lesson_on && LESSONS[lesson_which].step == L_REC && lesson_step > 1u) lesson_step = 1;   /* (RECORD A TUNE:
                                                 * back to its count-in, to have another go) */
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

/* chords: in the editor, on a pitched track, KNOB 4 turns a key into a chord on its note (the note at the bottom). Named
 * for how they feel; a chord is just its notes, side by side on one step */
static const struct { const char *name; uint8_t n, iv[4]; } CHORD[] = {
    {"NOTES", 1, {0}},                          /* (a key, a note: as ever) */
    {"HAPPY", 3, {0, 4, 7}},                    /* major */
    {"SAD", 3, {0, 3, 7}},                      /* minor */
    {"POWER", 3, {0, 7, 12}},                   /* the root, its fifth, its octave */
    {"DREAMY", 4, {0, 4, 7, 11}},               /* major seventh */
    {"SPOOKY", 3, {0, 3, 6}},                   /* diminished */
};
#define NCHORD (sizeof CHORD / sizeof CHORD[0])
static uint32_t chord_now(uint32_t t) { return ui.view == V_EDIT && t ? ui.chord[t] % NCHORD : 0u; }
static uint32_t chord_n(uint32_t ch, uint32_t root, uint32_t j)   /* its j-th note (in the song's scale), or 255 past
                                                 * the top */
{
    uint32_t n = root + CHORD[ch].iv[j];
    return n > 127u ? 255u : scale_snap(n);
}

/* beats: in the editor, on the drums, KNOB 4 puts a ready-made beat in this pattern's drums, one after another as it
 * turns (it plays on while they change: turn and listen). The drums as they were are kept as YOUR BEAT, back at the
 * start of the list, and go on the undo list once, so FX brings them back too. Anything else done ends the looking, and
 * what is there stays. A beat is a mask of steps per drum (bit i: step i+1): kick, tom, snare, clap, hat, open hat,
 * low tom, high tom, crash, ride */
static const struct { const char *name; uint16_t m[NDRUM]; } BEATS[] = {
    {"YOUR", {0}},                              /* (the drums as they were) */
    {"ROCK", {0x0501, 0, 0x1010, 0, 0x5555, 0}},
    {"DISCO", {0x1111, 0, 0, 0x1010, 0, 0x4444}},
    {"FUNK", {0x0409, 0, 0x1010, 0, 0xBFFF, 0x4000}},
    {"BOOM", {0x0481, 0, 0x1010, 0, 0x5555, 0}},  /* (boom bap) */
    {"ROBOT", {0x0441, 0x0808, 0, 0x1010, 0x5555, 0}},
    {"MARCH", {0x0101, 0, 0x7575, 0, 0, 0}},
    {"FILL", {0x0101, 0x4000, 0x0010, 0, 0x0555, 0, 0x8000, 0x3000, 0x0001, 0}},   /* a crash, then the toms down */
};
#define NBEAT (sizeof BEATS / sizeof BEATS[0])
static uint8_t beat_on, beat_i, beat_n;         /* looking through them; which; how many hits were there before */
static note_t beat_was[MAXN];
static void beat_end(void) { beat_on = 0; beat_i = 0; }
static void beat_put(uint32_t b)                /* beat b (0: the drums as they were) into this pattern's drums */
{
    pat_t *p = &song.p[ui.pat];
    uint32_t d, i;
    p->cnt[0] = 0;                              /* (the count first: the interrupt never reads a note half written) */
    if (!b) { for (i = 0; i < beat_n; i++) p->n[0][i] = beat_was[i]; p->cnt[0] = beat_n; return; }
    for (d = 0; d < NDRUM; d++)                 /* (in every bar of a long pattern) */
        for (i = 0; i < pat_steps(ui.pat); i++)
            if (BEATS[b].m[d] >> (i % NSTEP) & 1u) note_add(p, 0, i, 1, d, 0);
}

/* the keys */
static const uint8_t WIDX[27] = {0, 0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 7, 7, 8, 8, 9, 9, 10, 11, 11, 12, 12, 13, 14, 14, 15};
static uint32_t key_value(uint32_t k)           /* what key k plays on the selected track: a drum, or a note */
{
    if (!ui.trk) return WIDX[k] % NDRUM;
    return scale_snap((uint32_t)clampi((int32_t)(KEY0 + k) + 12 * song.oct[ui.trk], 12, 119));   /* (in the scale) */
}
static struct { uint8_t on, trk, n, ch, rec, rs, rpat, ld; uint32_t t0, tdn; } held[27];   /* (ch: the chord it put in;
                                                 * ld: 1 put in at the editor's cursor, an accent if held on, 2 it has one) */
#define HOLD_LOUD 450u                          /* a key held this long in the editor: the notes it put in are LOUD */
static uint32_t nheld, pending_adv;

/* play along (the music and the tunes: further up, beside the sequencer) */
static uint16_t gm_hits, gm_streak, gm_first, gm_got[NTUNE], gm_of[NTUNE];   /* caught so far; in a row; the first
                                                 * still to come; the last go at each tune (gm_of 0: none yet) */
static uint8_t gm_judge;                        /* the last word over the notes: 1 GOOD, 2 MISS */
static uint32_t gm_judge_t, gm_flash[2];        /* when it was said; the keys that caught a note just now, and when */
static uint32_t gm_key_note(uint32_t k)         /* what key k plays while playing along */
{
    if (!gm_tune) return scale_snap((uint32_t)clampi((int32_t)(KEY0 + k) + 12 * song.oct[gm_trk], 12, 119));
    return KEY0 + k;
}
static uint32_t gm_tempo(uint32_t i) { return i ? gm_bpm[i] : song.tempo; }
static int gm_build(uint32_t which)             /* the notes that will fall, in order: -> how many */
{
    uint32_t i, j, b, n = 0, k;
    gm_tune = (uint8_t)which;
    if (!which) {                               /* her song: LEAD, else KEYS, BASS, PAD (the first with notes) */
        static const uint8_t PICK[4] = {2, 3, 1, 4};
        uint32_t c, len = song.chain_len ? song.chain_len : 1u;
        for (c = 0; c < 4u && !n; c++) {
            uint32_t at = 0;
            gm_trk = PICK[c];
            for (b = 0; b < len && n < GM_MAX; b++) {
                const pat_t *p = &song.p[song.chain[b] % NPAT];
                for (i = 0; i < p->cnt[gm_trk] && i < MAXN && n < GM_MAX; i++) {
                    gm_note[n].s = (uint16_t)(at * 6u + p->n[gm_trk][i].s * 6u);
                    gm_note[n].l = (uint8_t)(p->n[gm_trk][i].l * 6u);
                    gm_note[n].n = p->n[gm_trk][i].n;
                    n++;
                }
                at += pat_steps(song.chain[b]);
            }
        }
        for (b = 0, i = 0; b < CHAIN_MAX; b++) { gm_at[b] = (uint16_t)(b < len ? i : 0xFFFFu); if (b < len) i += pat_steps(song.chain[b]); }
        gm_len = i * 6u;
    } else {
        const tune_t *u = &TUNE[which];
        uint32_t at = 0;
        gm_trk = 2;
        for (i = 0; i < u->n; i++) {
            if (u->nt[2u * i]) { gm_note[n].s = (uint16_t)(at * 6u); gm_note[n].l = (uint8_t)(u->nt[2u * i + 1u] * 6u); gm_note[n].n = u->nt[2u * i]; n++; }
            at += u->nt[2u * i + 1u];
        }
        gm_len = (at + NSTEP - 1u) / NSTEP * 96u;   /* (to the end of its last bar) */
    }
    for (i = 1; i < n; i++) {                   /* in order of where they land (a pattern's notes are in any order) */
        gnote_t x = gm_note[i];
        for (j = i; j > 0u && gm_note[j - 1u].s > x.s; j--) gm_note[j] = gm_note[j - 1u];
        gm_note[j] = x;
    }
    for (i = 0; i < n; i++) {                   /* each its key: the one that plays it, else the same note an octave
                                                 * or more nearer the middle */
        uint32_t m = gm_note[i].n, lo = gm_key_note(0), hi = gm_key_note(26);
        while (m < lo) m += 12u;
        while (m > hi) m -= 12u;
        for (k = 0; k < 26u && gm_key_note(k) != m; k++) {}
        gm_note[i].k = (uint8_t)k; gm_note[i].n = (uint8_t)gm_key_note(k); gm_note[i].st = 0;
    }
    gm_n = n;
    return (int)n;
}
static void gm_start(void)
{
    if (!gm_build(ui.gm)) { say(ui.gm ? "NO NOTES" : "NO TUNE IN IT", TK_WARN); return; }
    lesson_on = 0;
    gm_hits = gm_streak = gm_first = 0; gm_judge = 0; gm_flash[0] = 0;
    gm_go = 0; gm_over = 0; gm_beat = 1; gm_now = -(int32_t)GM_LEAD;
    clk_tempo = gm_tempo(ui.gm);
    toast_until = fm1_ms;
    gm_run = 1;
    clock_start();
}
static void gm_stop(uint32_t done)             /* stopped, or over: its score, and a word for it */
{
    uint32_t pct;
    gm_run = 0; gm_go = 0; gm_beat = 0;
    clock_stop();
    clk_tempo = song.tempo;
    if (!done) return;
    gm_got[gm_tune] = gm_hits; gm_of[gm_tune] = (uint16_t)gm_n;
    pct = gm_n ? gm_hits * 100u / gm_n : 0u;
    say(pct >= 90u ? "SUPER!" : pct >= 60u ? "GREAT" : pct >= 30u ? "GOOD" : "KEEP GOING", pct >= 30u ? TK_OK : TK_INFO);
}
static void gm_key_down(uint32_t k)             /* a key while playing along: it sounds, and catches the note it is
                                                 * nearest in time to, if one of its own is near enough */
{
    uint32_t n = gm_key_note(k), i, best = GM_MAX;
    int32_t now = gm_now, d, bd = GM_WIN + 1;
    held[k].on = 1; held[k].trk = gm_trk; held[k].n = (uint8_t)n; held[k].ch = 255; held[k].rec = 0;   /* (255: the note as it is, no chord) */
    nheld++;
    ev_put(EV_ON, gm_trk, n);
    redraw = 1;
    if (!gm_run || !gm_go) return;
    for (i = gm_first; i < gm_n && (int32_t)gm_note[i].s <= now + GM_WIN; i++) {
        if (gm_note[i].st || gm_note[i].n != n) continue;
        d = (int32_t)gm_note[i].s - now;
        if (d < 0) d = -d;
        if (d < bd) { bd = d; best = i; }
    }
    if (best == GM_MAX) return;
    gm_note[best].st = 1;
    gm_hits++; gm_streak++;
    gm_judge = 1; gm_judge_t = fm1_ms;
    gm_flash[0] |= 1u << k; gm_flash[1] = fm1_ms;
}
static void gm_poll(void)                       /* every pass: the notes gone by uncaught; the end */
{
    int32_t now = gm_now;
    if (!gm_run) return;
    if (gm_over || (gm_go && !clk_run)) { gm_stop(gm_over); redraw = 1; return; }
    while (gm_first < gm_n && (gm_note[gm_first].st || (int32_t)gm_note[gm_first].s + GM_WIN < now)) {
        if (!gm_note[gm_first].st) { gm_note[gm_first].st = 2; gm_streak = 0; gm_judge = 2; gm_judge_t = fm1_ms; }
        gm_first++;
    }
    if (gm_flash[0] && fm1_ms - gm_flash[1] > 150u) gm_flash[0] = 0;
}

static int rec_put(pat_t *p, uint32_t t, uint32_t st, uint32_t ch, uint32_t root, uint32_t late)   /* a key recorded,
                                                 * its chord with it: one step long for now (the key's release sets it) */
{
    uint32_t j, n;
    int i;
    for (j = 0; j < CHORD[ch].n; j++)
        if ((n = chord_n(ch, root, j)) != 255u && (i = note_find(p, t, st, n)) >= 0) note_del(p, t, (uint32_t)i);
    for (j = 0; j < CHORD[ch].n; j++)
        if ((n = chord_n(ch, root, j)) != 255u && note_add(p, t, st, 1, n, late) < 0) { say("PATTERN IS FULL", TK_WARN); return -1; }
    return 0;
}
static void key_down(uint32_t k)
{
    uint32_t t = ui.trk, n = key_value(k), ch = chord_now(t), j, m;
    int i;
    if (held[k].on) return;
    if (ui.view == V_GAME) { gm_key_down(k); return; }   /* playing along */
    if (take_ask) take_clear();                 /* (playing on: the take is kept) */
    beat_end();
    if (!song.lvl[t]) { char s[16]; put(put(s, TNAME[t]), " IS MUTED"); say(s, TK_WARN); }   /* (the notes still go in) */
    held[k].on = 1; held[k].trk = (uint8_t)t; held[k].n = (uint8_t)n; held[k].ch = (uint8_t)ch; held[k].rec = 0; held[k].ld = 0;
    nheld++;
    for (j = 0; j < CHORD[ch].n && song.lvl[t]; j++) if ((m = chord_n(ch, n, j)) != 255u) ev_put(EV_ON, t, m);
    ui.last[t] = (uint8_t)n;
    ensure_visible(t, n);
    if (ui.view == V_SOUND) lesson_did(LE_KEY);
    if (ui.rec && clk_run && sq_step < MAXSTEP) {   /* recording: at the step that sounds now, or the next if it is nearer */
        uint32_t tick = sq_tick, tb = tick % 6u, pat = sq_pat, st = (sq_step + (tb >= 3u)) % pat_steps(pat);
        take_touch(pat);
        rec_put(&song.p[pat], t, st, ch, n, tb >= 3u);
        held[k].rec = 1; held[k].rs = (uint8_t)st; held[k].rpat = (uint8_t)pat; held[k].t0 = tick;
        edited();
        lesson_did(LE_RECNOTE);
    } else if (ui.rec && clk_run) {             /* it still counts in: the keys only sound; but one a moment early
                                                 * (half a step) is the first step's */
        if (sq_left && sq_left <= 3u) {
            uint32_t pat = sq_song ? song.chain[sq_slot_req < song.chain_len ? sq_slot_req : 0u] % NPAT : ui.pat;
            take_touch(pat);
            rec_put(&song.p[pat], t, 0, ch, n, 1);
            held[k].rec = 1; held[k].rs = 0; held[k].rpat = (uint8_t)pat; held[k].t0 = 0;
            edited();
            lesson_did(LE_RECNOTE);
        }
    } else if (ui.view == V_EDIT) {             /* step by step: at the cursor (a chord: all its notes) */
        pat_t *p = &song.p[ui.pat];
        uint32_t l = t ? ui.len : 1u, need = 0, ps = pat_steps(ui.pat);
        if (l > ps - ui.cur) l = ps - ui.cur;
        undo_push(ui.pat);
        if (note_find(p, t, ui.cur, n) >= 0) {  /* there: taken away (a chord, all of it) */
            for (j = 0; j < CHORD[ch].n; j++)
                if ((m = chord_n(ch, n, j)) != 255u && (i = note_find(p, t, ui.cur, m)) >= 0) note_del(p, t, (uint32_t)i);
            lesson_did(LE_NOTE);                /* (taken away counts too) */
        } else {
            if (ui.stay && t && nheld == 1u)    /* staying, on a pitched track, the first key down: it takes the
                                                 * place of what starts here (keys held together still add) */
                for (i = (int)p->cnt[t] - 1; i >= 0; i--) if (p->n[t][i].s == ui.cur) note_del(p, t, (uint32_t)i);
            for (j = 0; j < CHORD[ch].n; j++) need += (m = chord_n(ch, n, j)) != 255u && note_find(p, t, ui.cur, m) < 0;
            if (p->cnt[t] + need > MAXN) say("PATTERN IS FULL", TK_WARN);
            else {
                for (j = 0; j < CHORD[ch].n; j++)
                    if ((m = chord_n(ch, n, j)) != 255u && note_find(p, t, ui.cur, m) < 0) note_add(p, t, ui.cur, l, m, 0);
                held[k].ld = 1; held[k].tdn = fm1_ms; held[k].rs = ui.cur; held[k].rpat = ui.pat;   /* (held on: LOUD) */
                pending_adv = 1; lesson_did(LE_NOTE);
            }
        }
        edited();
    }
    redraw = 1;
}
static void keys_poll(void)                     /* every pass: a key held on in the editor makes what it put in LOUD */
{
    uint32_t k, j, m;
    for (k = 0; k < 27u; k++) {
        pat_t *p = &song.p[held[k].rpat % NPAT];
        uint32_t ch = held[k].ch, t = held[k].trk;
        if (!held[k].on || held[k].ld != 1u || fm1_ms - held[k].tdn < HOLD_LOUD) continue;
        held[k].ld = 2;
        for (j = 0; j < CHORD[ch].n; j++) {
            int i = (m = chord_n(ch, held[k].n, j)) != 255u ? note_find(p, t, held[k].rs, m) : -1;
            if (i >= 0) p->n[t][i].x |= X_LOUD;
        }
        say("LOUD", TK_INFO);
        edited();
        redraw = 1;
    }
}
static void key_up(uint32_t k)
{
    uint32_t j, m, ch = held[k].ch;
    if (!held[k].on) return;
    held[k].on = 0;
    nheld--;
    if (ch == 255u) { ev_put(EV_OFF, held[k].trk, held[k].n); redraw = 1; return; }   /* (played along) */
    for (j = 0; j < CHORD[ch].n; j++) if ((m = chord_n(ch, held[k].n, j)) != 255u) ev_put(EV_OFF, held[k].trk, m);
    if (held[k].rec && held[k].trk) {           /* a recorded note (a chord) is as long as the key was held */
        pat_t *p = &song.p[held[k].rpat];
        uint32_t l = (sq_tick - held[k].t0 + 3u) / 6u;
        for (j = 0; j < CHORD[ch].n; j++) {
            int i = (m = chord_n(ch, held[k].n, j)) != 255u ? note_find(p, held[k].trk, held[k].rs, m) : -1;
            if (i >= 0) { p->n[held[k].trk][i].l = (uint8_t)clampi((int32_t)l, 1, (int32_t)(pat_steps(held[k].rpat) - held[k].rs)); edited(); }
        }
    }
    if (pending_adv && !nheld) {                /* all keys up: the cursor moves on, so a chord lands on one step; at
                                                 * the last step it stays (it does not go round to the first) */
        pending_adv = 0;
        if (ui.view == V_EDIT && !ui.stay) ui.cur = (uint8_t)clampi((int32_t)ui.cur + (int32_t)(ui.trk ? ui.len : 1u), 0, (int32_t)pat_steps(ui.pat) - 1);
    }
    redraw = 1;
}

/* the buttons */
static int snd_mine(uint32_t t)                 /* a track's sound is one kept, and called so: which (0..7), else -1 */
{
    uint32_t i = song.snd[t];
    return t && i >= MY0 && snd_name(t)[0] == 'M' ? (int)(i - MY0) : -1;
}
static void sound_keep(uint32_t t)              /* SAVE on the sound's screen: kept as one of MY 1..8 (in its own place
                                                 * again, if it is one of them), so any song can have it */
{
    char s[24];
    uint32_t n, k;
    int m = snd_mine(t);
    if (m >= 0) n = (uint32_t)m;
    else if (song.snd[t] >= MY0 && song.snd[t] < MY0 + NMY && !mysnd.s[song.snd[t] - MY0].used) n = song.snd[t] - MY0;
    else for (n = 0; n < NMY && mysnd.s[n].used; n++) {}
    lesson_did(LE_KEEP);
    if (n >= NMY) { say("ERASE ONE FIRST", TK_WARN); return; }   /* (all eight kept: ARP held erases one) */
    mysnd.s[n].used = 1; mysnd.s[n].wave = song.wav[t]; mysnd.s[n].slide = song.sld[t];
    for (k = 0; k < 4u; k++) mysnd.s[n].shp[k] = song.shp[t][k];
    song.snd[t] = (uint8_t)(MY0 + n);
    mysnd_dirty = 1;
    edited();
    if (m >= 0) put(put_u(put(s, "MY "), n + 1u), " SAVED");
    else put_u(put(s, "SAVED AS MY "), n + 1u);
    say(s, TK_OK);
}
static void erase_tap(void)
{
    if (ui.view == V_SOUND) { if (snd_mine(ui.trk) >= 0) say("HOLD ARP TO ERASE", TK_INFO); return; }
    if (ui.view == V_LESSONS || ui.view == V_GAME) return;   /* (nothing to erase among the lessons, or the tunes) */
    if (ui.view == V_SONGS) { say("HOLD ARP TO ERASE", TK_INFO); return; }
    if (ui.view == V_EDIT) {
        pat_t *p = &song.p[ui.pat];
        uint32_t t = ui.trk, i, hit = 0;
        for (i = 0; i < p->cnt[t]; i++)
            if (p->n[t][i].s <= ui.cur && ui.cur < (uint32_t)p->n[t][i].s + p->n[t][i].l) hit = 1;
        if (!hit) { say("NOTHING HERE", TK_WARN); return; }
        undo_push(ui.pat);
        for (i = p->cnt[t]; i-- > 0u;)
            if (p->n[t][i].s <= ui.cur && ui.cur < (uint32_t)p->n[t][i].s + p->n[t][i].l) note_del(p, t, i);
        edited();
    } else if (ui.view == V_SONG) {
        uint32_t i;
        if (ui.slot >= song.chain_len) return;
        if (song.chain_len <= 1u) { say("KEEP ONE BAR", TK_WARN); return; }
        undo_push(ui.pat);
        for (i = ui.slot; i + 1u < song.chain_len; i++) song.chain[i] = song.chain[i + 1u];
        song.chain_len--;
        if (ui.slot >= song.chain_len) ui.slot = (uint8_t)(song.chain_len - 1u);
        edited();
    } else say("HOLD ARP TO CLEAR", TK_INFO);
}
static void erase_hold(void)
{
    if (ui.view == V_SONGS) {                   /* the song under the cursor (FX brings it back) */
        if (!shelf[ui.sng].used && !(ui.sng == prefs.cur && dirty)) say("NOTHING HERE", TK_WARN);
        else job_ask(JOB_ERASE, ui.sng);
        return;
    }
    if (ui.view == V_SOUND) {                   /* a kept sound, no longer kept (the track keeps sounding so: NEW) */
        int m = snd_mine(ui.trk);
        char s[24];
        if (m < 0) return;
        mysnd.s[m].used = 0; mysnd_dirty = 1;
        put(put_u(put(s, "MY "), (uint32_t)m + 1u), " ERASED");
        say(s, TK_DANGER);
        return;
    }
    if (ui.view == V_SONG || ui.view == V_LESSONS || ui.view == V_GAME) return;
    if (!song.p[ui.pat].cnt[ui.trk]) { say("TRACK IS EMPTY", TK_WARN); return; }
    undo_push(ui.pat);
    song.p[ui.pat].cnt[ui.trk] = 0;
    edited();
    say_s("CLEARED ", TNAME[ui.trk], TK_DANGER);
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
    if (j == NPAT) { say("NO EMPTY PATTERN", TK_WARN); return; }
    undo_push(j);
    song.p[j] = song.p[ui.pat];
    song.bars[j] = song.bars[ui.pat];
    ui.pat = (uint8_t)j;
    s[10] = (char)('A' + j);
    edited();
    say(s, TK_OK);
    lesson_did(LE_COPY);
}
static void octave(int32_t d)
{
    uint32_t t = ui.trk;
    int32_t o;
    char s[16] = "OCTAVE +0";
    if (!t) { say("NO OCTAVE HERE", TK_WARN); return; }
    o = clampi(song.oct[t] + d, -3, 2);
    if (o != song.oct[t]) {
        ui.top[t] = (uint8_t)clampi((int32_t)ui.top[t] + 12 * (o - song.oct[t]), 23, 119);
        song.oct[t] = (int8_t)o;
        edited();
    }
    s[7] = o < 0 ? '-' : '+'; s[8] = (char)('0' + (o < 0 ? -o : o));
    say(s, TK_INFO);
}
static void btn_press(uint32_t b)
{
    beat_end();
    if (take_ask) {                             /* KEEP IT: SAVE yes, FX no, anything else yes */
        if (b == BTN_SAVE) { take_keep(); return; }
        if (b == BTN_FX) { take_toss(); return; }
        take_clear();
    }
    if (b == BTN_FX && take_mask) take_clear(); /* (FX while it records: the take so far is kept, and FX undoes as ever) */
    if (ui.view == V_GAME) {                    /* playing along: PLAY starts and stops it, GLO goes back to the lessons;
                                                 * what changes the song unseen does nothing here; anything else ends it */
        if (b == BTN_PLAY) {
            if (gm_run) gm_stop(0);
            else { if (clk_run) clock_stop(); gm_start(); }
            redraw = 1;
            return;
        }
        if (b == BTN_SEL || b == BTN_FX || b == BTN_REC || b == BTN_OCT_DOWN || b == BTN_OCT_UP) return;
        if (gm_run) gm_stop(0);
        if (b == BTN_GLO) { ui.view = V_LESSONS; ui.lsn = NLESSON; redraw = 1; return; }
    }
    switch (b) {
    case BTN_HOME: ui.view = V_TRACKS; lesson_did(LE_HOME); break;
    case BTN_EDIT:                              /* from the song: the bar under the cursor is the pattern opened */
        if (ui.view == V_SONG && ui.slot < song.chain_len && !(clk_run && sq_song)) ui.pat = song.chain[ui.slot] % NPAT;
        if (ui.view == V_EDIT) {                /* again, in the editor: the cursor stays put, or moves on again */
            ui.stay ^= 1u; say(ui.stay ? "CURSOR STAYS" : "CURSOR MOVES ON", TK_INFO);
        }
        ui.view = V_EDIT; lesson_did(LE_EDIT); break;
    case BTN_SEQ: ui.view = V_SONG; if (ui.slot > song.chain_len) ui.slot = song.chain_len; lesson_did(LE_SONG); break;
    case BTN_PLAY:
        if (clk_run) { clock_stop(); lesson_did(LE_STOP); }
        else {
            sq_song = ui.view == V_SONG;
            sq_slot_req = ui.slot < song.chain_len ? ui.slot : (uint8_t)(song.chain_len - 1u);
            sq_pat_req = ui.pat;
            sq_lead_req = ui.rec && !clk_ext() ? 96u : 0u;    /* REC is on: a bar is counted in (not under a master's clock) */
            if (sq_lead_req) toast_until = fm1_ms;          /* (the count's tile has the middle to itself) */
            sq_tick = 0;
            clock_start();
            lesson_did(sq_song ? LE_PLAYSONG : LE_PLAY);
        }
        break;
    case BTN_GLO:                               /* the lessons; again: the one under the cursor; while one runs: enough */
        if (lesson_on) { lesson_on = 0; say("LESSON OFF", TK_INFO); }
        else if (ui.view == V_LESSONS && ui.lsn >= NLESSON) ui.view = V_GAME;   /* the last row: playing along */
        else if (ui.view == V_LESSONS) { lesson_start(ui.lsn); if (lesson_on) say(LESSONS[ui.lsn].name, TK_INFO); }   /* (its name: it began) */
        else {
            ui.view = V_LESSONS;
            for (ui.lsn = 0; ui.lsn < NLESSON - 1u && (prefs.learnt >> ui.lsn & 1u); ui.lsn++) {}   /* the first not yet done */
        }
        break;
    case BTN_REC: ui.rec ^= 1u; break;         /* (the red disc and the hint line say it) */
    case BTN_SAVE:
        if (ui.view == V_SOUND && ui.trk) { sound_keep(ui.trk); break; }   /* on the sound's screen: the sound, kept */
        save_req = 1; if (clk_run || !quiet()) say("SAVES WHEN QUIET", TK_INFO);
        lesson_did(LE_TAKE);                    /* (RECORD A TUNE's SAVE KEEPS IT, the take kept already some other way) */
        break;
    case BTN_SEL:                               /* a copy: of the pattern; on the songs' screen, of the song under the
                                                 * cursor, into the next free place */
        if (ui.view != V_SONGS) copy_pattern();
        else if (!shelf[ui.sng].used && ui.sng != prefs.cur) say("NOTHING HERE", TK_WARN);
        else {
            uint32_t i, j = NSONG;
            for (i = 1; i < NSONG && j == NSONG; i++)
                if (!shelf[(ui.sng + i) % NSONG].used && (ui.sng + i) % NSONG != prefs.cur) j = (ui.sng + i) % NSONG;
            if (j == NSONG) say("NO FREE PLACE", TK_WARN);
            else { job_to = (uint8_t)j; job_ask(JOB_COPY, ui.sng); }
        }
        break;
    case BTN_FX:
        if (ui.view != V_SONGS) undo_pop();
        else if (gone_ok) job_ask(JOB_BACK, 0);
        else say("NOTHING TO UNDO", TK_WARN);
        break;
    case BTN_LFO:                               /* the songs; again: the one under the cursor is opened. On the sound's
                                                 * screen: the wobble, quick or the siren's (slow and wide) */
        if (ui.view == V_SOUND && ui.trk) {
            uint32_t t = ui.trk, sl = song.sld[t] % NSLIDE;
            song.sld[t] = (uint8_t)(sl >= NSLIDE1 ? sl - NSLIDE1 : sl + NSLIDE1);
            edited();
            say(song.sld[t] >= NSLIDE1 ? "SIREN WOBBLE" : "QUICK WOBBLE", TK_INFO);
            break;
        }
        if (ui.view != V_SONGS) { ui.view = V_SONGS; ui.sng = prefs.cur; }
        else if (ui.sng == prefs.cur) ui.view = V_TRACKS;
        else job_ask(JOB_OPEN, ui.sng);
        break;
    case BTN_OCT_DOWN: octave(-1); break;
    case BTN_OCT_UP: octave(1); break;
    case BTN_ENV:                               /* the selected track's sound, to shape; again: back to the tracks */
        if (ui.view == V_SOUND) ui.view = V_TRACKS;
        else if (!ui.trk) say("NOT FOR THE DRUMS", TK_WARN);
        else ui.view = V_SOUND;
        break;
    default: say("NOT USED YET", TK_INFO); break;
    }
    redraw = 1;
}

/* the knobs */
static const uint8_t LENS[5] = {1, 2, 4, 8, 16};
static void enc_turn(uint32_t enc, int32_t d)
{
    if (take_ask) take_clear();                 /* (a knob turned: the take is kept) */
    uint32_t t = ui.trk, i;
    int32_t v;
    if (!(enc == ENC_KNOB4 && ui.view == V_EDIT && !t)) beat_end();   /* (anything but looking through beats) */
    if (ui.view == V_GAME && (enc == ENC_SELECT || enc == ENC_ALGORITHM || enc == ENC_PRESETS || (enc == ENC_KNOB2 && ui.gm))) {
        /* playing along: SELECT and ALGORITHM pick a tune (not while one plays); KNOB 2 is a tune's tempo (YOUR SONG's
         * is the song's, as ever) */
        if (enc == ENC_KNOB2) {
            v = clampi((int32_t)gm_bpm[ui.gm] + d * 2, 60, 200);
            gm_bpm[ui.gm] = (uint8_t)v;
            if (gm_run && gm_tune == ui.gm) clk_tempo = (uint32_t)v;
            say_u("TEMPO ", (uint32_t)v);
        } else if (enc != ENC_PRESETS && !gm_run) ui.gm = (uint8_t)clampi((int32_t)ui.gm + d, 0, (int32_t)NTUNE - 1);
        redraw = 1;
        return;
    }
    if (ui.view == V_SONGS && (enc == ENC_SELECT || enc == ENC_ALGORITHM || enc == ENC_PRESETS || enc == ENC_KNOB1)) {
        /* the songs' screen: SELECT along, ALGORITHM up and down, KNOB 1 the open song's picture; PRESETS has nothing
         * to do here */
        if (enc == ENC_KNOB1) {
            if (ui.sng != prefs.cur) say(shelf[ui.sng].used ? "OPEN IT FIRST" : "MAKE IT FIRST", TK_WARN);
            else {
                v = clampi((int32_t)song.pic + d, 0, (int32_t)NSPIC - 1);
                if (v != song.pic) { song.pic = (uint8_t)v; edited(); }
                say(SPIC[song.pic], TK_INFO);
            }
        }
        else if (enc == ENC_SELECT) ui.sng = (uint8_t)clampi((int32_t)ui.sng + d, 0, (int32_t)NSONG - 1);
        else if (enc == ENC_ALGORITHM && (v = (int32_t)ui.sng + 4 * d) >= 0 && v < (int32_t)NSONG) ui.sng = (uint8_t)v;
        redraw = 1;
        return;
    }
    if (ui.view == V_SOUND && t) {              /* the sound's screen: the four knobs shape it, PRESETS picks another */
        int32_t k = enc == ENC_KNOB1 ? SH_START : enc == ENC_KNOB2 ? SH_RING : enc == ENC_KNOB3 ? SH_BRIGHT : enc == ENC_KNOB4 ? SH_WOBBLE : -1;
        if (k >= 0) {
            v = clampi((int32_t)song.shp[t][k] + d, 0, 8);
            if (v != song.shp[t][k]) { song.shp[t][k] = (uint8_t)v; edited(); lesson_did(LE_SHAPE + (uint32_t)k); }
            redraw = 1;
            return;
        }
        if (enc == ENC_PRESETS) {
            snd_pick(t, snd_next(song.snd[t], d));
            edited();
            lesson_did(LE_SOUND);
            return;
        }
        if (enc == ENC_SELECT) {                /* the wave: the shape stays as it is */
            v = clampi((int32_t)song.wav[t] + d, 0, (int32_t)NWAVE - 1);
            if (v != song.wav[t]) { song.wav[t] = (uint8_t)v; edited(); lesson_did(LE_WAVE); }
            redraw = 1;
            return;
        }
    }
    switch (enc) {
    case ENC_SELECT:
        if (ui.view == V_TRACKS) { ui.trk = (uint8_t)clampi((int32_t)t + d, 0, (int32_t)NTRK - 1); if (ui.trk != t) lesson_did(LE_TRACK); }
        else if (ui.view == V_EDIT) { ui.cur = (uint8_t)clampi((int32_t)ui.cur + d, 0, (int32_t)pat_steps(ui.pat) - 1); lesson_did(LE_MOVE); }   /* (no going
                                                 * round; a long pattern: on into its next bar) */
        else if (ui.view == V_LESSONS) ui.lsn = (uint8_t)clampi((int32_t)ui.lsn + d, 0, (int32_t)NLESSON);   /* (and the
                                                 * row under them: playing along) */
        else if (ui.view == V_SONG) ui.slot = (uint8_t)clampi((int32_t)ui.slot + d, 0, song.chain_len < CHAIN_MAX ? song.chain_len : CHAIN_MAX - 1);
        break;
    case ENC_ALGORITHM:
        if (ui.view == V_LESSONS) {             /* the lessons are a column: up and down it, as SELECT */
            ui.lsn = (uint8_t)clampi((int32_t)ui.lsn + d, 0, (int32_t)NLESSON);
            break;
        }
        if (ui.view != V_SONG) {
            ui.trk = (uint8_t)clampi((int32_t)t + d, ui.view == V_SOUND, (int32_t)NTRK - 1);   /* (the drums have no sound to shape) */
            if (ui.view == V_TRACKS && ui.trk != t) lesson_did(LE_TRACK);
            break;
        }
        /* fall through: in the song it changes the slot, as PRESETS */
    case ENC_PRESETS:
        if (ui.view == V_LESSONS || ui.view == V_GAME) break;        /* (nothing to change among the lessons: not the pattern, unseen) */
        if (ui.view == V_SONG) {
            undo_push(ui.pat);
            if (ui.slot >= song.chain_len) { if (song.chain_len < CHAIN_MAX) { song.chain[song.chain_len] = ui.pat; song.chain_len++; lesson_did(LE_BAR); } }
            else song.chain[ui.slot] = (uint8_t)(((int32_t)song.chain[ui.slot] + d) & 7);
            edited();
        } else if (clk_run && sq_song) say("STOP THE SONG", TK_WARN);
        else ui.pat = (uint8_t)(((int32_t)ui.pat + d) & 7);
        break;
    case ENC_KNOB1:
        if (ui.view == V_SONG && (prefs.rsv[0] & PREF_LONG)) {   /* long patterns on: the bars of the pattern under the
                                                 * cursor, 1, 2 or 4 (fewer: what was past the end is taken away; FX
                                                 * brings it back) */
            static const uint8_t NB[3] = {1, 2, 4};
            uint32_t pt = ui.slot < song.chain_len ? song.chain[ui.slot] % NPAT : ui.pat, b0 = song.bars[pt], tr;
            char s[16] = "A: 1 BAR";
            for (i = 0; i < 2u && NB[i] != b0; i++) {}
            v = NB[clampi((int32_t)i + d, 0, 2)];
            if ((uint32_t)v != b0) {
                pat_t *p = &song.p[pt];
                undo_push(pt);
                song.bars[pt] = (uint8_t)v;
                for (tr = 0; tr < NTRK; tr++)
                    for (i = p->cnt[tr]; i-- > 0u;) {
                        if (p->n[tr][i].s >= (uint32_t)v * NSTEP) note_del(p, tr, i);
                        else if (p->n[tr][i].s + p->n[tr][i].l > (uint32_t)v * NSTEP) p->n[tr][i].l = (uint8_t)((uint32_t)v * NSTEP - p->n[tr][i].s);
                    }
                edited();
            }
            s[0] = (char)('A' + pt); s[3] = (char)('0' + song.bars[pt]);
            if (song.bars[pt] > 1u) put(s + 4, " BARS");
            say(s, TK_INFO);
            break;
        }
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
                        p->n[t][i].l = (uint8_t)(ui.len > pat_steps(ui.pat) - ui.cur ? pat_steps(ui.pat) - ui.cur : ui.len);
                edited();
            }
        }
        say_u("LENGTH ", ui.len);
        break;
    case ENC_KNOB2:
        v = clampi((int32_t)song.tempo + d * 2, 60, 200);
        if (v != song.tempo) { song.tempo = (uint8_t)v; if (!gm_run || !gm_tune) clk_tempo = (uint32_t)v; edited(); }
        say_u("TEMPO ", song.tempo);
        break;
    case ENC_KNOB3:
        if (ui.view == V_SONG) {                /* on the song's screen: its swing */
            static const char *const SW[SWING_MAX + 1u] = {"NO SWING", "SWING 1", "SWING 2", "SWING 3"};
            v = clampi((int32_t)song.swing + d, 0, (int32_t)SWING_MAX);
            if ((uint32_t)v != song.swing) { song.swing = (uint8_t)v; edited(); }
            say(SW[song.swing], TK_INFO);
            break;
        }
        if (!t) { say("ONE KIT FOR NOW", TK_WARN); break; }
        snd_pick(t, snd_next(song.snd[t], d));
        edited();
        say_s("SOUND ", snd_name(t), TK_INFO);
        break;
    case ENC_KNOB4: {
        char s[24];
        if (ui.view == V_SONG) {                /* on the song's screen: the song's scale */
            uint32_t v = (uint32_t)clampi((int32_t)(song.scale % NSCALE) + d, 0, (int32_t)NSCALE - 1);
            if (v != song.scale) { song.scale = (uint8_t)v; edited(); }
            say_s(SCALE[song.scale].name, " NOTES", TK_INFO);
            break;
        }
        if (ui.view == V_EDIT && !t) {          /* in the editor, the drums: a ready-made beat */
            v = clampi((int32_t)beat_i + d, 0, (int32_t)NBEAT - 1);
            if ((uint32_t)v != beat_i) {
                if (!beat_on) {                 /* the first turn: what was there, kept (and on the undo list) */
                    const pat_t *p = &song.p[ui.pat];
                    undo_push(ui.pat);
                    beat_n = p->cnt[0];
                    for (i = 0; i < beat_n; i++) beat_was[i] = p->n[0][i];
                    beat_on = 1;
                }
                beat_i = (uint8_t)v;
                beat_put(beat_i);
                edited();
                if (beat_i) lesson_did(LE_BEAT);
            }
            say_s(BEATS[beat_i].name, " BEAT", TK_INFO);
            break;
        }
        if (ui.view == V_EDIT && t) {           /* in the editor, a pitched track: what a key puts in, a note or a chord */
            ui.chord[t] = (uint8_t)clampi((int32_t)(ui.chord[t] % NCHORD) + d, 0, (int32_t)NCHORD - 1);
            if (ui.chord[t]) say_s(CHORD[ui.chord[t]].name, " CHORDS", TK_INFO); else say("SINGLE NOTES", TK_INFO);
            break;
        }
        song.lvl[t] = (uint8_t)clampi((int32_t)song.lvl[t] + d, 0, 8);
        edited();
        if (song.lvl[t]) put_u(put(put(s, TNAME[t]), " LEVEL "), song.lvl[t]);
        else put(put(s, TNAME[t]), " MUTED");
        say(s, TK_INFO);
        break;
    }
    default: break;
    }
    redraw = 1;
}

/* ---- the screen: a view is drawn whole into the canvas, then sent. Twirl's look is its design system's (design/):
 * 16 colours, three bitmap faces, icons, the mark, all in twirl_art.h; only filled rectangles and one-ink bitmaps are
 * drawn, no curve, nothing blended. prototype/index.html draws the same, call for call, and tests/look_test.py holds
 * the two together dot for dot */
#include "twirl_art.h"
static const uint8_t TCOL[NTRK] = {K_LILAC, K_SKY, K_PINK, K_AQUA, K_GRAPE};   /* a track: a bar, its notes, its
                                                 * name (PAD grape: green and red mean the music and recording) */
static const uint8_t PCOL[NPAT] = {K_PINK, K_COBALT, K_AQUA, K_BERRY, K_LILAC, K_TEAL, K_SKY, K_GRAPE};   /* a pattern: a tile */
static const uint8_t DICON[NDRUM] = {IC_KICK, IC_TOM_MID, IC_SNARE, IC_CLAP, IC_HAT, IC_HAT_OPEN, IC_TOM_LOW, IC_TOM_HIGH, IC_CRASH, IC_RIDE};
static const char *const DNAME[NDRUM] = {"KICK", "TOM", "SNARE", "CLAP", "HAT", "OPEN", "LO TOM", "HI TOM", "CRASH", "RIDE"};
static const uint8_t DROW[NDRUM] = {9, 7, 5, 4, 3, 2, 8, 6, 1, 0};   /* the editor: each drum's row, from the top (the
                                                 * cymbals high, the toms by their pitch, the kick at the bottom) */
static const uint8_t DBAND[NDRUM] = {0, 0, 1, 1, 2, 2, 0, 0, 2, 2};  /* the tracks: each drum's band (low, middle, high) */
static int32_t line_x(uint32_t s) { return 63 + 11 * (int32_t)s; }      /* a step: a line slot of one dot ... */
static int32_t step_x(uint32_t s) { return 64 + 11 * (int32_t)s; }      /* ... then a block of ten */

static void g_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t k) { cv_rect(x, y, w, h, TW_PAL[k]); }
static void g_block(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t k, int32_t step)   /* corners stepped 0, 1 or 2 dots */
{
    if (!step || w <= 2 * step || h <= 2 * step) { g_rect(x, y, w, h, k); return; }
    if (step == 1) { g_rect(x + 1, y, w - 2, h, k); g_rect(x, y + 1, w, h - 2, k); return; }
    g_rect(x + 2, y, w - 4, h, k); g_rect(x + 1, y + 1, w - 2, h - 2, k); g_rect(x, y + 2, w, h - 4, k);
}
static void g_frame(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t k, int32_t t, int32_t step)   /* step 1: no corner dots */
{
    g_rect(x + step, y, w - 2 * step, t, k); g_rect(x + step, y + h - t, w - 2 * step, t, k);
    g_rect(x, y + step, t, h - 2 * step, k); g_rect(x + w - t, y + step, t, h - 2 * step, k);
}
static void g_bits(int32_t x, int32_t y, const uint8_t *b, uint32_t w, uint32_t h, uint32_t k)   /* a bitmap in one ink */
{
    uint32_t r, i, bpr = (w + 7u) >> 3;
    uint16_t c = TW_PAL[k];
    for (r = 0; r < h; r++, b += bpr)
        for (i = 0; i < w; i++)
            if (b[i >> 3] & (0x80u >> (i & 7u))) cv_pset(x + (int32_t)i, y + (int32_t)r, c);
}
static const tw_glyph_t *g_glyph(const tw_face_t *f, char ch)
{
    uint32_t i;
    for (i = 0; f->chars[i]; i++)
        if (f->chars[i] == ch) return &f->g[i];
    return 0;                                   /* (a space, or a letter the face has not: its space) */
}
static int32_t g_text_w(const tw_face_t *f, const char *s)
{
    int32_t w = 0, last = 0;
    for (; *s; s++) {
        const tw_glyph_t *g = g_glyph(f, *s);
        if (g) { w += g->adv; last = 1; } else { w += f->space; last = 0; }
    }
    return last ? w - f->gap : w;
}
static int32_t g_text(const tw_face_t *f, int32_t x, int32_t y, const char *s, uint32_t k)   /* x, y: the line's top left; -> the pen */
{
    for (; *s; s++) {
        const tw_glyph_t *g = g_glyph(f, *s);
        if (!g) { x += f->space; continue; }
        g_bits(x, y + g->top, f->bits + g->ofs, g->w, g->h, k);
        x += g->adv;
    }
    return x;
}
static int32_t g_text_r(const tw_face_t *f, int32_t xr, int32_t y, const char *s, uint32_t k) { return g_text(f, xr - g_text_w(f, s), y, s, k); }
static int32_t g_text_c(const tw_face_t *f, int32_t xc, int32_t y, const char *s, uint32_t k) { return g_text(f, xc - (g_text_w(f, s) >> 1), y, s, k); }

static void pat_tile(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t p, uint32_t label)   /* label: the slot's number, 0 none */
{
    const tw_face_t *f = h >= 32 ? &TW_DISPLAY : &TW_SMALL;
    uint32_t c = PCOL[p % NPAT], ink = c >= K_COBALT ? K_TEXT : K_GROUND;   /* the deep four carry a light letter */
    char s[12] = {(char)('A' + p % NPAT), 0};              /* (put_u writes the slot number here too) */
    g_block(x, y, w, h, c, h >= 32 ? 2 : 1);
    g_text(f, x + ((w - g_text_w(f, s)) >> 1), y + ((h - f->line) >> 1), s, ink);
    if (label) { put_u(s, label); g_text(&TW_TINY, x + 3, y + 3, s, ink); }
}
static void note_block(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t k) { g_block(x, y, w, h, k, w >= 6 && h >= 6); }
static void d_cursor(int32_t x, int32_t y, int32_t w, int32_t h)        /* white is you */
{
    g_frame(x, y, w, h, K_TEXT, 2, 1);
    g_rect(x, y, 1, 1, K_GROUND); g_rect(x + w - 1, y, 1, 1, K_GROUND);
    g_rect(x, y + h - 1, 1, 1, K_GROUND); g_rect(x + w - 1, y + h - 1, 1, 1, K_GROUND);
}
static void d_step_cursor(uint32_t step, int32_t y, int32_t h, uint32_t len)   /* round the column; a foot as long as the next note */
{
    int32_t x = line_x(step);
    if (len < 1u) len = 1;
    if (len > NSTEP - step) len = NSTEP - step;
    g_rect(x, y - 1, 1, h + 2, K_TEXT); g_rect(x + 11, y - 1, 1, h + 2, K_TEXT);
    g_rect(x, y - 1, 12, 1, K_TEXT); g_rect(x, y + h, 12, 1, K_TEXT);
    g_rect(x + 1, y + h + 2, 11 * (int32_t)len - 1, 3, K_TEXT);
}
static void d_playhead(uint32_t step, int32_t y, int32_t h, uint32_t rec)   /* green is the music; red while it records */
{
    int32_t x = line_x(step);
    g_rect(x - 2, y - 4, 6, 3, rec ? K_RECORD : K_PLAY);
    g_rect(x, y - 1, 2, h + 2, rec ? K_RECORD : K_PLAY);
}
static void d_rec(int32_t x, int32_t y)         /* shapes, not words: a red disc, a green triangle, a grey square */
{
    static const uint8_t DISC[16] = {6, 10, 12, 14, 14, 16, 16, 16, 16, 16, 16, 14, 14, 12, 10, 6};
    int32_t r;
    for (r = 0; r < 16; r++) g_rect(x + ((16 - DISC[r]) >> 1), y + r, DISC[r], 1, K_RECORD);
}
static void d_transport(uint32_t rec)
{
    int32_t i;
    if (rec) d_rec(184, 8);
    if (!clk_run) { g_block(214, 6, 20, 20, K_TEXT_2, 2); return; }
    for (i = 0; i < 20; i++) {
        int32_t hh = 24 - 2 * (i * 12 / 20);
        g_rect(214 + i, 4 + ((24 - hh) >> 1), 1, hh, K_PLAY);
    }
}
static uint32_t page_of(void)                   /* a long pattern: the bar shown (the cursor's; the tracks follow the
                                                 * music while this pattern plays) */
{
    if (ui.cur >= pat_steps(ui.pat)) ui.cur = (uint8_t)(pat_steps(ui.pat) - 1u);
    if (ui.view == V_TRACKS && clk_run && sq_step < MAXSTEP && sq_pat == ui.pat) return sq_step / NSTEP;
    return ui.cur / NSTEP;
}
static int playing_here(void) { return clk_run && sq_step < MAXSTEP && sq_pat == ui.pat && sq_step / NSTEP == page_of(); }

static void d_hint(const char *a, uint32_t ka, const char *b)   /* one line: the control in a, what it does in b */
{
    g_text(&TW_SMALL, g_text(&TW_SMALL, 4, 224, a, ka), 224, b, K_TEXT_2);
}
static void draw_hint(void)
{
    const pat_t *q = &song.p[ui.pat];
    char s[24];
    if (ui.view == V_GAME) {
        if (!gm_run) d_hint("PLAY", K_TEXT, " STARTS IT");
        else if (gm_beat) d_hint("GET READY", K_TEXT, "");
        else d_hint("KEYS", K_TEXT, " PLAY ALONG");
        return;
    }
    if (lesson_on) {                            /* the lesson says what is next, and how far along she is: a piece
                                                 * a step across the screen, green done, white now, grey to come */
        const char *a, *b;
        int32_t n = LESSONS[lesson_which].n, w = (238 - 2 * (n - 1)) / n, x = 1 + (238 - n * w - 2 * (n - 1)) / 2, i;
        lesson_ask(&a, &b);
        d_hint(a, K_TEXT, b);
        for (i = 0; i < n; i++)
            g_rect(x + (w + 2) * i, 222, w, 2, i < lesson_step ? K_PLAY : i == lesson_step ? K_TEXT : K_OUTLINE);
        return;
    }
    if (ui.view == V_LESSONS) { d_hint("GLO", K_TEXT, ui.lsn >= NLESSON ? " OPENS IT" : " STARTS IT"); return; }
    if (ui.view == V_SOUND) { d_hint("KNOBS", K_TEXT, " SHAPE IT"); return; }
    if (ui.view == V_SONGS) {
        d_hint("LFO", K_TEXT, ui.sng == prefs.cur ? " GOES BACK" : shelf[ui.sng].used ? " OPENS IT" : " MAKES A NEW ONE");
        return;
    }
    if (take_ask) d_hint("SAVE", K_TEXT, " KEEPS IT");   /* (FX throws it away: on the tile) */
    else if (ui.rec) d_hint("REC", K_RECORD, !clk_run ? " PRESS PLAY" : sq_beat ? " GET READY" : " PLAY THE KEYS");
    else if (ui.view == V_EDIT) d_hint("KEYS", K_TEXT, !ui.trk ? " ADD HITS" : chord_now(ui.trk) ? " ADD CHORDS" : " ADD NOTES");
    else if (ui.view == V_SONG) d_hint("PRESETS", K_TEXT, ui.slot >= song.chain_len ? " ADDS A BAR" : " CHANGES IT");
    else if (!(q->cnt[0] | q->cnt[1] | q->cnt[2] | q->cnt[3])) d_hint("EDIT", K_TEXT, " TO ADD NOTES");
    else { put(put(s, " OPENS "), TNAME[ui.trk]); d_hint("EDIT", K_TEXT, s); }
}
static void d_tile(const char *s, uint32_t kind) /* a solid tile over the middle, a moat of two dots of ground round it */
{
    static const uint8_t TKCOL[4] = {K_PLAY, K_TEXT, K_WARN, K_RECORD};
    const tw_face_t *f = g_text_w(&TW_DISPLAY, s) <= 204 ? &TW_DISPLAY : &TW_SMALL;
    int32_t w = g_text_w(f, s) + 24, h = f == &TW_DISPLAY ? 48 : 32, x = (240 - w) >> 1, y = (240 - h) >> 1;
    g_block(x - 2, y - 2, w + 4, h + 4, K_GROUND, 2);
    g_block(x, y, w, h, TKCOL[kind & 3u], 2);
    g_text(f, x + 12, y + ((h - f->line) >> 1), s, K_GROUND);
}
static void d_toast(void) { d_tile(toast, toast_kind); }
static void d_take(void)                        /* KEEP IT, asked when a take ends: a white tile, SAVE YES  FX NO under */
{
    int32_t w = g_text_w(&TW_DISPLAY, "KEEP IT"), w2 = g_text_w(&TW_SMALL, "SAVE YES  FX NO"), x, y = 89;
    if (w2 > w) w = w2;
    w += 24; x = (240 - w) >> 1;
    g_block(x - 2, y - 2, w + 4, 66, K_GROUND, 2);
    g_block(x, y, w, 62, K_TEXT, 2);
    g_text_c(&TW_DISPLAY, 120, y + 6, "KEEP IT", K_GROUND);
    g_text_c(&TW_SMALL, 120, y + 40, "SAVE YES  FX NO", K_GROUND);
}
static void d_count(void)                       /* the count-in: its beat, on a red tile */
{
    char s[2] = {(char)('0' + sq_beat), 0};
    d_tile(s, TK_DANGER);
}

static void d_lane(int32_t y, int32_t h, uint32_t t, const pat_t *q, uint32_t pg)   /* h: 38 the drums, 28 the others;
                                                 * pg: the bar of a long pattern that is shown */
{
    uint32_t i, col = song.lvl[t] ? TCOL[t] : K_TEXT_2;                 /* a track turned right down: its notes in grey */
    uint32_t s0 = pg * NSTEP;
    g_rect(0, y, 240, h, K_SURFACE);
    g_rect(0, y, 6, h, song.lvl[t] ? TCOL[t] : K_OUTLINE);   /* (muted: its colour bar too) */
    g_text(&TW_SMALL, 10, y + (h - 16) / 2, TNAME[t], t == ui.trk ? K_TEXT : K_TEXT_2);
    for (i = 0; i <= 4u; i++) g_rect(line_x(4u * i), y, 1, h, K_OUTLINE);
    if (!t) {                                   /* the drums: a picture a hit, in three bands (kick and tom low, snare
                                                 * and clap, the hats high) */
        uint16_t at[NSTEP] = {0};               /* the drums that hit on each step */
        uint32_t st, d;
        for (i = 0; i < q->cnt[0]; i++)
            if (q->n[0][i].s >= s0 && q->n[0][i].s < s0 + NSTEP) at[q->n[0][i].s - s0] |= (uint16_t)(1u << q->n[0][i].n % NDRUM);
        for (st = 0; st < NSTEP; st++) {
            uint32_t used = 0;
            for (d = 0; d < NDRUM; d++) {
                uint32_t band = DBAND[d], k;
                if (!(at[st] >> d & 1u)) continue;
                for (k = 0; k < 2u && used >> band & 1u; k++) band = (band + 1u) % 3u;   /* its band is taken: the next */
                if (used >> band & 1u) { g_rect(line_x(st) + 5, y + 1, 2, 2, K_TEXT); continue; }   /* a fourth: a dot */
                used |= 1u << band;
                g_bits(line_x(st), y + 1 + (2 - (int32_t)band) * 12, TW_DRUM11[d], 11, 11, col);
            }
        }
    } else if (q->cnt[t]) {                     /* a pitched track: each note by its pitch between the lowest and the
                                                 * highest (of the whole pattern), from the lane's foot up */
        int32_t lo = 255, hi = 0, span, base2, r = h - 10;
        for (i = 0; i < q->cnt[t]; i++) {
            if (q->n[t][i].n < lo) lo = q->n[t][i].n;
            if (q->n[t][i].n > hi) hi = q->n[t][i].n;
        }
        span = hi - lo < 7 ? 7 : hi - lo;
        base2 = lo + hi - span;                 /* twice the pitch at the lane's bottom */
        for (i = 0; i < q->cnt[t]; i++) {
            int32_t ns = (int32_t)q->n[t][i].s - (int32_t)s0, ne = ns + q->n[t][i].l;
            if (ne <= 0 || ns >= (int32_t)NSTEP) continue;   /* (not in this bar) */
            if (ns < 0) ns = 0;
            if (ne > (int32_t)NSTEP) ne = NSTEP;
            note_block(step_x((uint32_t)ns), y + h - 7 - ((2 * q->n[t][i].n - base2) * r + span - 1) / (2 * span),
                       (ne - ns) * 11 - 1, 4, col);
        }
    }
    if (t == ui.trk) d_cursor(0, y, 240, h);
}
static void d_bars(int32_t x, int32_t y, int32_t w)   /* a long pattern: a piece a bar under its tile, white the one shown */
{
    uint32_t n = pat_steps(ui.pat) / NSTEP, i, pg = page_of();
    int32_t pw;
    if (n < 2u) return;
    pw = (w - 2 * ((int32_t)n - 1)) / (int32_t)n;
    for (i = 0; i < n; i++) g_rect(x + (pw + 2) * (int32_t)i, y, pw, 2, i == pg ? K_TEXT : K_OUTLINE);
}
static void draw_tracks(void)
{
    char s[16];
    uint32_t t, i, pg = page_of();
    int32_t y;
    pat_tile(0, 0, 40, 32, ui.pat, 0);
    d_bars(0, 33, 40);
    put_u(s, song.tempo);
    g_text(&TW_TINY, g_text(&TW_DISPLAY, 48, 0, s, K_TEXT), 21, "BPM", K_TEXT_2);
    d_transport(ui.rec);
    for (t = 0, y = 36; t < NTRK; t++) {        /* the drums 38 high, the others 28: five fit */
        int32_t h = t ? 28 : 38;
        d_lane(y, h, t, &song.p[ui.pat], pg);
        y += h + 2;
    }
    if (playing_here()) d_playhead(sq_step % NSTEP, 36, 158, ui.rec);
    for (i = 0; i < song.chain_len; i++) {      /* the song along the bottom, a small tile a bar */
        pat_tile(15 * (int32_t)i, 198, 14, 20, song.chain[i], 0);
        if (clk_run && sq_song && sq_slot == i) g_rect(15 * (int32_t)i + 1, 220, 12, 2, K_PLAY);
    }
}

static void draw_edit(void)
{
    static const char *const NAME[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    const pat_t *q = &song.p[ui.pat];
    uint32_t t = ui.trk, i, r, shown = 255, here = 0, col = TCOL[t], ch, s0 = page_of() * NSTEP, c16;
    int32_t gy = 36, gh = 168, rows = t ? 12 : (int32_t)NDRUM, rh = t ? 14 : 16, top;
    char s[16], *p;
    if (ui.fit_trk != t || ui.fit_pat != ui.pat) { fit_window(t); ui.fit_trk = (uint8_t)t; ui.fit_pat = ui.pat; }
    top = ui.top[t];
    g_rect(0, 0, 6, 32, col);
    g_text(&TW_SMALL, 10, 0, TNAME[t], K_TEXT);
    if (!t && beat_i) g_text(&TW_SMALL, 10, 16, BEATS[beat_i].name, col);   /* (a beat put in: its name) */
    else g_text(&TW_SMALL, 10, 16, t ? snd_name(t) : "KIT", K_TEXT_2);
    pat_tile(67, 0, 40, 32, ui.pat, 0);
    d_bars(67, 33, 40);
    if (ui.rec) d_rec(113, 8);
    c16 = ui.cur - s0;                          /* (the cursor in the bar shown) */
    ch = chord_now(t);
    for (i = 0; i < q->cnt[t]; i++)             /* the note at the cursor (the highest; with chords, the lowest: the
                                                 * chord's own), else the last one played */
        if (q->n[t][i].s <= ui.cur && ui.cur < (uint32_t)q->n[t][i].s + q->n[t][i].l
            && (!here || (ch ? q->n[t][i].n < shown : q->n[t][i].n > shown))) {
            shown = q->n[t][i].n; here = 1;
        }
    if (!here) shown = ui.last[t];
    if (shown != 255u) {
        if (!t) {                               /* a drum: its name, its picture to the left of it */
            int32_t xr = 238 - g_text_w(&TW_SMALL, DNAME[shown % NDRUM]);
            g_text(&TW_SMALL, xr, 8, DNAME[shown % NDRUM], here ? K_TEXT : K_TEXT_2);
            g_bits(xr - 28, 4, TW_ICON[DICON[shown % NDRUM]], 24, 24, col);
        } else {
            p = put(s, NAME[shown % 12u]);
            *p++ = (char)('0' + shown / 12u - 1u); *p = 0;
            if (ch) g_text_r(&TW_SMALL, 238, 0, s, here ? K_TEXT : K_TEXT_2);   /* with chords: the note, small, */
            else g_text_r(&TW_DISPLAY, 238, 0, s, here ? K_TEXT : K_TEXT_2);
        }
    }
    if (ch) g_text_r(&TW_SMALL, 238, 16, CHORD[ch].name, col);   /* and the chord under it, in the track's colour */
    for (r = 0; r < (uint32_t)rows; r++) {
        int32_t y = gy + (int32_t)r * rh;
        if (!t) {                               /* a row a drum, the low ones at the bottom: its small picture, then
                                                 * its name */
            uint32_t d = 0, c;
            while (d + 1u < NDRUM && DROW[d] != r) d++;
            c = shown == d ? K_TEXT : K_TEXT_2;
            if (!(r & 1u)) g_rect(64, y, 175, rh - 1, K_SURFACE);
            g_bits(2, y + 2, TW_DRUM11[d], 11, 11, c);
            g_text(&TW_TINY, 17, y + 4, DNAME[d], c);
        } else if (song.scale ? scale_in((uint32_t)top - r) : !black((uint32_t)top - r)) g_rect(64, y, 175, rh - 1, K_SURFACE);   /* (the
                                                 * white keys' rows, or the scale's) */
    }
    if (t) {                                    /* a small keyboard down the left edge */
        g_rect(0, gy, 60, gh - 1, K_TEXT_2);
        for (r = 0; r < (uint32_t)rows; r++) {
            int32_t y = gy + (int32_t)r * rh;
            uint32_t n = (uint32_t)top - r;
            int bl = black(n);
            if (bl) { g_rect(0, y, 36, rh - 1, K_GROUND); g_rect(36, y + 6, 24, 1, K_GROUND); }
            else if (r > 0u && !black(n + 1u)) g_rect(0, y - 1, 60, 1, K_GROUND);   /* E and F, B and C: a line between */
            for (i = 0; i < CHORD[ch].n; i++)   /* the note shown lit; with chords, the chord's notes on it */
                if (shown != 255u && n == chord_n(ch, shown, i)) g_rect(0, y, bl ? 36 : 60, rh - 1, col);
            if (n % 12u == 0u) { s[0] = 'C'; s[1] = (char)('0' + n / 12u - 1u); s[2] = 0; g_text(&TW_TINY, 46, y + 3, s, K_GROUND); }
        }
    }
    g_rect(step_x(c16), gy, 10, gh - 1, K_OUTLINE);
    for (i = 0; i <= 4u; i++) g_rect(line_x(4u * i), gy, 1, gh - 1, K_OUTLINE);
    if (t <= 1u && !s0 && ui.view == V_EDIT) {  /* MAKE A BEAT: where the hits go, as empty boxes; BASS AND BEAT:
                                                 * the beats with no bass note yet, a box the height of the grid */
        uint32_t d = 0, m = lesson_boxes(&d);
        for (i = 0; i < NSTEP; i++)
            if (!(m >> i & 1u)) continue;
            else if (!t && d < NDRUM) g_frame(step_x(i), gy + (int32_t)DROW[d] * rh + 2, 10, rh - 4, col, 1, 0);
            else if (t && d == 255u) g_frame(step_x(i), gy + 1, 10, gh - 3, col, 1, 0);
    }
    for (i = 0; i < q->cnt[t]; i++) {           /* (the notes of the bar shown; one from the bar before, cut at its edge) */
        int32_t ns = (int32_t)q->n[t][i].s - (int32_t)s0, ne = ns + q->n[t][i].l, x, n = q->n[t][i].n;
        if (ne <= 0 || ns >= (int32_t)NSTEP) continue;
        if (ns < 0) ns = 0;
        if (ne > (int32_t)NSTEP) ne = NSTEP;
        x = step_x((uint32_t)ns);
        if (!t) note_block(x, gy + (int32_t)DROW[n % NDRUM] * rh + 2, 10, rh - 4, col);
        else if (n > top) g_rect(x, gy, 10, 2, col);               /* above the window, below it: a mark at the edge */
        else if (n + 11 < top) g_rect(x, gy + gh - 3, 10, 2, col);
        else note_block(x, gy + (top - n) * rh, (ne - ns) * 11 - 1, rh - 1, col);
        if ((q->n[t][i].x & X_LOUD) && ns == (int32_t)q->n[t][i].s - (int32_t)s0 && (!t || (n <= top && n + 11 >= top)))   /* LOUD: a
                                                 * stroke cut into its first step, as an accent mark */
            g_rect(x + 4, (t ? gy + (top - n) * rh : gy + (int32_t)DROW[n % NDRUM] * rh + 2) + 3, 2, (t ? rh - 1 : rh - 4) - 6, K_GROUND);
    }
    d_step_cursor(c16, gy, gh - 1, t ? (ui.len > pat_steps(ui.pat) - ui.cur ? pat_steps(ui.pat) - ui.cur : ui.len) : 1u);
    if (playing_here()) d_playhead(sq_step % NSTEP, gy, gh - 1, ui.rec);
    for (i = 0; i < 4u; i++) { s[0] = (char)('1' + i); s[1] = 0; g_text(&TW_TINY, step_x(4u * i) + 2, 211, s, K_TEXT_2); }
    s[0] = (char)('0' + (c16 + 1u) / 10u); s[1] = (char)('0' + (c16 + 1u) % 10u); s[2] = 0;   /* (the step in its bar) */
    g_text_r(&TW_SMALL, 58, 206, s, K_TEXT);
    if (ui.stay) g_text(&TW_TINY, 2, 211, "STAY", K_TEXT);   /* the cursor stays put (EDIT again) */
}

static void draw_song(void)
{
    char s[24];
    uint32_t i, n = song.chain_len;
    g_text(&TW_DISPLAY, 0, 0, "SONG", K_TEXT);
    put(put_u(s, song.tempo), " BPM");
    g_text_r(&TW_SMALL, 202, 0, s, K_TEXT);
    if (clk_run && sq_song) {                   /* the bar that plays, of how many */
        put_u(put(put_u(s, sq_slot + 1u), "/"), n);
        g_text_r(&TW_TINY, 202 - g_text_w(&TW_SMALL, s) - 3, 23, "BAR", K_TEXT_2);
        g_text_r(&TW_SMALL, 202, 16, s, K_TEXT);
    } else if (song.swing) {                    /* (the swing: only heard, so it is said here; the scale shows in the
                                                 * editor and on the keys) */
        put_u(put(s, "SWING "), song.swing); g_text_r(&TW_SMALL, 202, 16, s, K_TEXT);
    } else if (song.scale) g_text_r(&TW_SMALL, 202, 16, SCALE[song.scale % NSCALE].name, K_TEXT);   /* (the scale; the
                                                 * bars are there to count) */
    else {                                      /* (its bars: a long pattern counts as two or four) */
        uint32_t nb = 0;
        for (i = 0; i < n; i++) nb += pat_steps(song.chain[i]) / NSTEP;
        put(put_u(s, nb), nb == 1u ? " BAR" : " BARS"); g_text_r(&TW_SMALL, 202, 16, s, K_TEXT_2);
    }
    d_transport(0);
    for (i = 0; i < CHAIN_MAX; i++) {
        int32_t x = 2 + (int32_t)(i % 4u) * 60, y = 36 + (int32_t)(i / 4u) * 46;
        if (i < n) {
            pat_tile(x, y, 56, 40, song.chain[i], i + 1u);
            if (song.bars[song.chain[i] % NPAT] > 1u) {   /* a long pattern: X2 or X4 at the top right */
                char b[3] = {'X', (char)('0' + song.bars[song.chain[i] % NPAT]), 0};
                g_text_r(&TW_TINY, x + 53, y + 3, b, PCOL[song.chain[i] % NPAT] >= K_COBALT ? K_TEXT : K_GROUND);
            }
            if (clk_run && sq_song && sq_slot == i) g_rect(x + 8, y + 42, 40, 3, K_PLAY);
        } else if (i == n) {                    /* the first free slot: a bar can be added here */
            g_frame(x, y, 56, 40, K_TEXT_2, 1, 1);
            g_text_c(&TW_DISPLAY, x + 28, y + 4, "+", i == ui.slot ? K_TEXT : K_TEXT_2);
        } else g_frame(x, y, 56, 40, K_OUTLINE, 1, 1);
        if (i == ui.slot) d_cursor(x - 2, y - 2, 60, 44);
    }
}

static void draw_songs(void)                    /* the songs, a tile each: its number, and its bars as small blocks in
                                                 * their patterns' colours; a + where there is none yet */
{
    static const uint8_t SPIC_ICON[NSPIC] = {0, IC_STAR, IC_HEART, IC_MOON, IC_FLOWER, IC_CAT, IC_UFO, IC_BOT, IC_SEAL,
                                             IC_BEES, IC_GAME, IC_ZAP, IC_LEAD};
    uint32_t i, k;
    char s[2] = {0, 0};
    g_text(&TW_DISPLAY, 0, 0, "SONGS", K_TEXT);
    for (i = 0; i < NSONG; i++) {
        int32_t x = 2 + (int32_t)(i % 4u) * 60, y = 36 + (int32_t)(i / 4u) * 92;
        uint32_t open = i == prefs.cur, n = open ? song.chain_len : shelf[i].len, pic = open ? song.pic : shelf[i].pic;
        const uint8_t *c = open ? song.chain : shelf[i].chain;
        s[0] = (char)('1' + i);
        if (open || shelf[i].used) {
            g_block(x, y, 56, 86, K_SURFACE, 2);
            if (open) g_block(x + 4, y + 4, 48, 32, K_TEXT, 2);     /* white is you: the one that is open */
            if (pic % NSPIC) {                  /* its picture, and its number small at the top left */
                g_bits(x + 16, y + 8, TW_ICON[SPIC_ICON[pic % NSPIC]], 24, 24, open ? K_GROUND : K_TEXT_2);
                g_text(&TW_TINY, x + 7, y + 7, s, open ? K_GROUND : K_TEXT_2);
            } else g_text_c(&TW_DISPLAY, x + 28, y + 4, s, open ? K_GROUND : K_TEXT_2);
            for (k = 0; k < n && k < CHAIN_MAX; k++)
                g_rect(x + 5 + (int32_t)(k % 4u) * 12, y + 42 + (int32_t)(k / 4u) * 10, 10, 8, PCOL[c[k] % NPAT]);
        } else {
            g_frame(x, y, 56, 86, K_OUTLINE, 1, 1);
            g_text(&TW_TINY, x + 4, y + 4, s, K_TEXT_2);
            g_text_c(&TW_DISPLAY, x + 28, y + 27, "+", i == ui.sng ? K_TEXT : K_TEXT_2);
        }
        if (i == ui.sng) d_cursor(x - 2, y - 2, 60, 90);
    }
}

static void draw_lessons(void)                  /* the lessons, a row each as a track has: a green bar and DONE once
                                                 * it has been gone through */
{
    uint32_t i;
    g_text(&TW_DISPLAY, 0, 0, "LESSONS", K_TEXT);
    for (i = 0; i <= NLESSON; i++) {            /* (rows of 18 on a pitch of 20: nine fit above the hint line; the last
                                                 * is playing along) */
        int32_t y = 34 + 20 * (int32_t)i;
        uint32_t done = i < NLESSON && (prefs.learnt >> i & 1u);
        g_rect(0, y, 240, 18, K_SURFACE);
        g_rect(0, y, 6, 18, i == NLESSON ? K_PINK : done ? K_PLAY : K_OUTLINE);
        g_text(&TW_SMALL, 10, y + 1, i < NLESSON ? LESSONS[i].name : "PLAY ALONG", i == ui.lsn ? K_TEXT : K_TEXT_2);
        if (done) g_text_r(&TW_SMALL, 232, y + 1, "DONE", K_PLAY);
        if (i == ui.lsn) d_cursor(0, y, 240, 18);
    }
}

/* playing along: the tunes, a row each (the last go at each: caught of how many); and while one plays, the notes
 * falling onto the keyboard, the FM-1's own 27 keys across the bottom (a white key 14 dots of every 15) */
#define GM_TOP 34
#define GM_HIT 184                              /* where a note lands: the line over the keys */
static void gm_key_x(uint32_t k, int32_t *x, int32_t *w)
{
    if (black(KEY0 + k)) { *x = 15 * (int32_t)WIDX[k] + 10; *w = 9; }
    else { *x = 15 * (int32_t)WIDX[k]; *w = 14; }
}
static uint32_t gm_soon(void)                   /* the keys of the notes landing within a beat: they glow */
{
    uint32_t i, m = 0;
    int32_t now = gm_now, d;
    for (i = gm_first; i < gm_n; i++) {
        d = (int32_t)gm_note[i].s - now;
        if (d > 24) break;
        if (!gm_note[i].st && d >= -GM_WIN) m |= 1u << gm_note[i].k;
    }
    return m;
}
static void draw_game(void)
{
    char s[16];
    uint32_t i, k, soon, col = TCOL[gm_trk];
    int32_t now = gm_now, x, w, xr;
    if (!gm_run) {                              /* the tunes */
        g_text(&TW_DISPLAY, 0, 0, "TUNES", K_TEXT);
        for (i = 0; i < NTUNE; i++) {
            int32_t y = 36 + 31 * (int32_t)i;
            g_rect(0, y, 240, 29, K_SURFACE);
            g_rect(0, y, 6, 29, gm_of[i] ? K_PLAY : K_OUTLINE);
            g_text(&TW_SMALL, 10, y + 6, TUNE[i].name, i == ui.gm ? K_TEXT : K_TEXT_2);
            if (gm_of[i]) { put_u(put(put_u(s, gm_got[i]), "/"), gm_of[i]); g_text_r(&TW_SMALL, 232, y + 6, s, K_PLAY); }
            if (i == ui.gm) d_cursor(0, y, 240, 29);
        }
        return;
    }
    g_rect(0, 0, 6, 32, col);                   /* the tune, how many in a row; how many caught (the count's beat, first) */
    g_text(&TW_SMALL, 10, 0, TUNE[gm_tune].name, K_TEXT);
    if (gm_streak >= 2u) { put_u(put(s, "IN A ROW "), gm_streak); g_text(&TW_SMALL, 10, 16, s, K_TEXT_2); }
    if (gm_beat) { s[0] = (char)('0' + gm_beat); s[1] = 0; g_text_r(&TW_DISPLAY, 238, 0, s, K_RECORD); }
    else {
        put_u(s, gm_hits);
        xr = 238 - g_text_w(&TW_DISPLAY, s);
        g_text(&TW_DISPLAY, xr, 0, s, K_TEXT);
        g_text_r(&TW_TINY, xr - 4, 21, "CAUGHT", K_TEXT_2);
    }
    g_rect(0, GM_TOP, 240, GM_HIT - GM_TOP, K_SURFACE);
    for (k = 0; k < 27u; k++)                   /* a line at each C */
        if ((KEY0 + k) % 12u == 0u) g_rect(15 * (int32_t)WIDX[k] - 1, GM_TOP, 1, GM_HIT - GM_TOP, K_OUTLINE);
    for (i = 0; i < gm_n; i++) {                /* the notes: a dot and a half a tick, so a bar above the line is all
                                                 * there is to see; caught ones are gone, missed ones grey */
        int32_t d = (int32_t)gm_note[i].s - now, yb, h, top, bot;
        if (d > 96) break;
        if (gm_note[i].st == 1u) continue;
        yb = GM_HIT - ((d * 25) >> 4);
        h = ((int32_t)gm_note[i].l * 25) >> 4;
        if (h < 4) h = 4;
        top = yb - h + 1 < GM_TOP ? GM_TOP : yb - h + 1;      /* (a dot of ground between one and the next) */
        bot = yb > GM_HIT ? GM_HIT : yb;
        if (bot <= top) continue;
        gm_key_x(gm_note[i].k, &x, &w);
        note_block(x, top, w, bot - top, gm_note[i].st ? K_OUTLINE : col);
    }
    g_rect(0, GM_HIT, 240, 2, K_TEXT);
    soon = gm_soon();
    for (k = 0; k < 27u; k++) {                 /* the keys: white ones first, the black over them */
        uint32_t c;
        if (black(KEY0 + k)) continue;
        c = gm_flash[0] >> k & 1u ? K_PLAY : held[k].on ? K_TEXT : soon >> k & 1u ? col : K_TEXT_2;
        gm_key_x(k, &x, &w);
        g_rect(x, 187, w, 33, c);
    }
    for (k = 0; k < 27u; k++) {
        uint32_t c;
        if (!black(KEY0 + k)) continue;
        c = gm_flash[0] >> k & 1u ? K_PLAY : held[k].on ? K_TEXT : soon >> k & 1u ? col : K_GROUND;
        gm_key_x(k, &x, &w);
        g_rect(x, 187, w, 20, c);
    }
    if (gm_judge) g_text_c(&TW_SMALL, 120, GM_TOP + 4, gm_judge == 1u ? "GOOD" : "MISS", gm_judge == 1u ? K_PLAY : K_RECORD);
}

static void draw_sound(void)                    /* a track's sound: its name and picture, and its four shapes as four
                                                 * columns of eight pieces, one a knob, filled from the bottom */
{
    static const uint8_t SICON[8] = {IC_BEEP, IC_FLUTE, IC_BUZZ, IC_BELL, IC_BASS, IC_FLUTE, IC_BUZZ, IC_FLUTE};   /* (a
                                                 * sound has its engine's picture; the voice and the table waves, the
                                                 * flute's: breath; the sync saw, the buzz's. One for each engine) */
    static const uint8_t PICON[NSND] = {IC_BEEP, IC_FLUTE, IC_BUZZ, IC_BELL, IC_BASS, IC_GAME, IC_HONK, IC_MOON, IC_UFO,
                                        IC_HORN, IC_BEES, IC_STAR, IC_XYLO, IC_HARP, IC_PIPES, IC_TUBA, IC_ZAP, IC_JUMP,
                                        IC_BOMB, IC_SLIDE, IC_SEAL, IC_SAX, IC_BOT, IC_SIREN,
                                        IC_CLAV};   /* (and a preset its own,
                                                 * while it is still called by its name) */
    static const char *const SHNAME[4] = {"START", "RING", "BRIGHT", "WOBBLE"};
    uint32_t t = ui.trk ? ui.trk : 1u, c, i, ic = SICON[WAVE[song.wav[t] % NWAVE].eng];
    const char *nm = snd_name(t);
    int32_t xr = 238 - g_text_w(&TW_DISPLAY, nm);
    char s[2] = {0, 0};
    g_rect(0, 0, 6, 32, TCOL[t]);
    g_text(&TW_SMALL, 10, 0, TNAME[t], K_TEXT);
    g_text(&TW_SMALL, 10, 16, "SOUND", K_TEXT_2);
    g_text(&TW_DISPLAY, xr, 0, nm, K_TEXT);
    if (song.snd[t] < NSND && nm == SOUND[song.snd[t]].name) ic = PICON[song.snd[t]];
    g_bits(xr - 28, 4, TW_ICON[ic], 24, 24, TCOL[t]);
    for (c = 0; c < 4u; c++) {
        int32_t xc = 30 + 60 * (int32_t)c;
        for (i = 0; i < 8u; i++)
            g_block(xc - 18, 40 + 16 * (7 - (int32_t)i), 36, 14, i < song.shp[t][c] ? TCOL[t] : K_OUTLINE, 1);
        g_text_c(&TW_TINY, xc, 172, c == SH_WOBBLE && song.sld[t] % NSLIDE >= NSLIDE1 ? "SIREN" : SHNAME[c], K_TEXT_2);   /* (LFO) */
        s[0] = (char)('1' + c);
        g_text_c(&TW_SMALL, xc, 184, s, K_TEXT);
    }
    g_text(&TW_SMALL, g_text(&TW_SMALL, 10, 203, "WAVE", K_TEXT_2) + 6, 203, WAVE[song.wav[t] % NWAVE].name, K_TEXT);   /* (SELECT) */
    {                                           /* and its shape, two cycles of it, at the right of that line */
        const char *w = WPIC[song.wav[t] % NWAVE];
        int32_t x, y, py = 0, a, b;
        for (x = 0; x < 64; x++) {
            y = 217 - (w[x] <= '9' ? w[x] - '0' : w[x] - 'a' + 10);
            a = x ? (py < y ? py : y) : y; b = x ? (py > y ? py : y) : y;   /* (joined to the column before) */
            g_rect(166 + x, a, 1, b - a + 1, TCOL[t]);
            py = y;
        }
    }
}

static void draw_boot(void)                     /* the mark, the name, the four tracks' pictures */
{
    uint32_t i;
    g_bits(88, 44, TW_MARK64[0], 64, 64, K_PLAY);
    g_bits(88, 44, TW_MARK64[1], 64, 64, K_TEXT);
    g_text_c(&TW_DISPLAY, 120, 122, "TWIRL", K_TEXT);
    for (i = 0; i < 4u; i++) g_bits(54 + 36 * (int32_t)i, 168, TW_ICON[IC_DRUM + i], 24, 24, TCOL[i]);   /* (the first four
                                                 * tracks: the design's pictures) */
    g_text_c(&TW_TINY, 120, 224, "MUSTACHEOS", K_TEXT_2);
}

static uint32_t idle_ok;
static void app_idle(void)                      /* while the screen is sent: MIDI in keeps playing */
{
    if (idle_ok) midi_poll(1);
}
static void render(void)
{
    idle_ok = 1;
    cv_begin(240, 240, TW_PAL[K_GROUND]);
    if (boot_on) draw_boot();
    else {
        if (ui.view == V_TRACKS) draw_tracks();
        else if (ui.view == V_EDIT) draw_edit();
        else if (ui.view == V_SONG) draw_song();
        else if (ui.view == V_LESSONS) draw_lessons();
        else if (ui.view == V_SOUND) draw_sound();
        else if (ui.view == V_GAME) draw_game();
        else draw_songs();
        draw_hint();
        if (ui.rec && clk_run) g_frame(0, 0, 240, 240, K_RECORD, 2, 0);   /* recording: a red border round it all */
        if (take_ask) d_take();
        if ((int32_t)(toast_until - fm1_ms) > 0) d_toast();
        if (sq_beat) d_count();
    }
    cv_blit(0, 0);
    idle_ok = 0;
}

static void leds(void)
{
    static uint32_t beat_seen, beat_t;
    const pat_t *p = &song.p[ui.pat];
    uint32_t k, i, t = ui.trk, glow = 0;
    if (song.scale && t) {                      /* a scale: its keys glow */
        for (k = 0; k < 27u; k++) if (scale_in(KEY0 + k)) glow |= 1u << k;
    } else if (ui.view == V_EDIT)               /* the keys of the notes at the cursor glow */
        for (i = 0; i < p->cnt[t]; i++) {
            if (!(p->n[t][i].s <= ui.cur && ui.cur < (uint32_t)p->n[t][i].s + p->n[t][i].l)) continue;
            for (k = 0; k < 27u; k++)
                if (key_value(k) == p->n[t][i].n && (t || !black(KEY0 + k))) glow |= 1u << k;
        }
    if (ui.view == V_GAME) glow = gm_run ? gm_soon() : 0u;   /* playing along: the keys of the notes about to land */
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
    fm1_led_key(BTN_GLO, lesson_on || ui.view == V_LESSONS || ui.view == V_GAME);
    fm1_led_key(BTN_ENV, ui.view == V_SOUND);
    fm1_led_key(BTN_LFO, ui.view == V_SONGS || (ui.view == V_SOUND && ui.trk && song.sld[ui.trk] % NSLIDE >= NSLIDE1));   /* (the siren) */
    if (lesson_on) {                            /* a lesson: the button it asks for blinks; for the keys, they glow: all
                                                 * of them, or the white ones that play the drum it asks for */
        const char *a, *b;
        uint32_t btn = lesson_ask(&a, &b), on = fm1_ms / 300u & 1u;
        if (btn == L_KEYS) { for (k = 0; k < 27u; k++) fm1_led_key_glow(KEY_LED(k), on || (glow >> k & 1u)); }
        else if (btn >= L_DRUMKEYS && btn < L_DRUMKEYS + NDRUM) {
            for (k = 0; k < 27u; k++)
                if (!black(KEY0 + k) && WIDX[k] % NDRUM == btn - L_DRUMKEYS) fm1_led_key_glow(KEY_LED(k), on || (glow >> k & 1u));
        } else if (btn != L_NOBTN) fm1_led_key(btn, (int)on);
    }
}

static void song_opened(void)                   /* another song is in `song`: nothing of the last one is left over */
{
    uint32_t t;
    clk_tempo = song.tempo;
    undo_cnt = undo_pos = 0;
    take_clear();
    ui.pat = 0; ui.cur = 0; ui.slot = 0;
    for (t = 0; t < NTRK; t++) ui.last[t] = 255;
    ui.fit_trk = ui.fit_pat = 255;
    dirty = save_req = 0;
    lesson_on = 0;
    redraw = 1;
}
static void slot_wipe(uint32_t i)               /* (a save of another length reads as nothing saved) */
{
    uint32_t none = 0;
    slot_save(i, &none, sizeof none);
    shelf[i].used = 0;
}
static int song_store(void)                     /* the open song into its slot */
{
    int bad = slot_save(prefs.cur, &song, sizeof song);
    if (!bad) { shelf_put(prefs.cur, &song); if (gone_ok && gone_slot == prefs.cur) gone_ok = 0; }
    dirty = 0;
    return bad;
}
static void job_do(void)                        /* (all is silent: the flash may be written) */
{
    uint32_t j = job_slot, i;
    char s[24];
    switch (job) {
    case JOB_OPEN:                              /* another song: the open one is kept first, if anything was done to it */
        {
            uint32_t mine = lesson_on && LESSONS[lesson_which].step == L_MINE, got;   /* (MY SONGS goes on in the next) */
            if (dirty || save_req) song_store();
            got = shelf[j].used && !song_read(j, &song);
            if (got) { put_u(put(s, "SONG "), j + 1u); say(s, TK_INFO); }
            else { shelf[j].used = 0; song_new(); say("NEW SONG", TK_OK); }
            prefs.cur = (uint8_t)j;
            settings_save(&prefs, sizeof prefs); set_dirty = 0;
            song_opened();
            ui.view = V_TRACKS;
            if (mine) { lesson_on = 1; lesson_did(got ? LE_OPENED : LE_NEWSONG); }
        }
        if (lesson_after) {                     /* a lesson that needed a new song: it starts now */
            i = lesson_after - 1u; lesson_after = 0;
            lesson_start(i);
            if (lesson_on) say(LESSONS[i].name, TK_INFO);
        }
        break;
    case JOB_ERASE:                             /* it goes to the spare first, as it stands */
        if (j == prefs.cur) spare = song;
        else if (song_read(j, &spare)) { shelf[j].used = 0; gone_ok = 0; say("NOTHING HERE", TK_WARN); break; }
        gone_slot = (uint8_t)j; gone_ok = 1;
        if (shelf[j].used) slot_wipe(j);
        if (j == prefs.cur) { song_new(); song_opened(); }
        put(put_u(put(s, "SONG "), j + 1u), " ERASED"); say(s, TK_DANGER);
        break;
    case JOB_BACK:                              /* the spare back where it was */
        j = gone_slot;
        if (slot_save(j, &spare, sizeof spare)) { say("COULD NOT SAVE", TK_WARN); break; }
        shelf_put(j, &spare);
        if (j == prefs.cur) { song = spare; song_opened(); }
        gone_ok = 0;
        put(put_u(put(s, "SONG "), j + 1u), " IS BACK"); say(s, TK_OK);
        break;
    case JOB_COPY:                              /* as it stands, into the free place; the cursor goes with it */
        if (j == prefs.cur) i = (uint32_t)slot_save(job_to, &song, sizeof song);
        else {
            gone_ok = 0;                        /* (the spare is needed: the song erased last cannot come back now) */
            if (song_read(j, &spare)) { shelf[j].used = 0; say("NOTHING HERE", TK_WARN); break; }
            i = (uint32_t)slot_save(job_to, &spare, sizeof spare);
        }
        if (i) { say("COULD NOT SAVE", TK_WARN); break; }
        shelf_put(job_to, j == prefs.cur ? &song : &spare);
        if (gone_ok && gone_slot == job_to) gone_ok = 0;
        ui.sng = job_to;
        put_u(put(s, "COPIED TO "), job_to + 1u); say(s, TK_OK);
        break;
    default:                                    /* JOB_LIKE_NEW: as on the first day: the demo song alone, nothing
                                                 * learnt, the first lesson */
        for (i = 0; i < NSONG; i++) if (shelf[i].used) slot_wipe(i);
        gone_ok = 0;
        prefs.cur = 0; prefs.learnt = 0;
        settings_save(&prefs, sizeof prefs); set_dirty = 0;
        memset(mysnd.s, 0, sizeof mysnd.s); mysnd_dirty = 0; blob_save(0, &mysnd, sizeof mysnd);   /* (no sounds kept) */
        song_demo();
        song_opened();
        ui.trk = 2; ui.len = 2; ui.rec = 0; ui.lsn = 0; ui.sng = 0;
        dirty = 1; t_change = fm1_ms;           /* (the demo song is kept, once it has been quiet a while) */
        lesson_start(0);
        say("LIKE NEW", TK_DANGER);
        break;
    }
    job = JOB_NONE;
}

/* ---- the voice test: FX held while switching on. How many voices the chip works out at once before the sound breaks
 * up: KNOB 1 how many (0..NV, held as one chord on LEAD and struck again every two seconds), KNOB 2 which of the
 * sounds, PLAY all six drums on every eighth note as well. The screen says how much of the time it has the sound
 * takes: NOW (the last quarter second on the whole), MOST (its longest block) and WORST since the last change, out of
 * 100; at 100 a block is late and is heard as a crackle (BROKE UP counts them). Nothing is saved; switch off to
 * leave. (The time after app_audio, the MASTER knob and the USB audio, is not counted: a few in 100 more) */
static uint32_t au_pct(uint32_t t) { return t * 441u / (HALF_FRAMES * 240u); }   /* ticks of a block -> of 100 */
static uint32_t vt_ink(uint32_t pc) { return pc < 50u ? K_PLAY : pc < 90u ? K_WARN : K_RECORD; }
static void vt_meter(int32_t y, const char *what, uint32_t pc)
{
    char s[16];
    uint32_t w = pc > 100u ? 200u : pc * 2u;
    g_text(&TW_SMALL, 20, y, what, K_TEXT_2);
    put(put_u(s, pc), "/100");
    g_text_r(&TW_SMALL, 220, y, s, vt_ink(pc));
    g_rect(20, y + 20, 200, 10, K_SURFACE);
    g_rect(20, y + 20, (int32_t)w, 10, vt_ink(pc));
    g_rect(119, y + 17, 2, 16, K_TEXT_2);      /* the half: what the sound should stay under */
}
static void vt_draw(uint32_t n, uint32_t snd, uint32_t drums, uint32_t avg, uint32_t peak, uint32_t worst, uint32_t broke)
{
    char s[24];
    cv_begin(240, 240, TW_PAL[K_GROUND]);
    g_text_c(&TW_SMALL, 120, 6, "VOICE TEST", K_TEXT_2);
    put_u(s, n);
    g_text_c(&TW_DISPLAY, 120, 26, s, K_TEXT);
    put(put(s, SOUND[snd].name), drums ? " + DRUMS" : "");
    g_text_c(&TW_SMALL, 120, 62, s, K_PLAY);
    vt_meter(88, "NOW", au_pct(avg));
    vt_meter(126, "MOST", au_pct(peak));
    vt_meter(164, "WORST", au_pct(worst));
    put_u(put(s, "BROKE UP "), broke);
    g_text_c(&TW_SMALL, 120, 202, s, broke ? K_RECORD : K_TEXT_2);
    g_text_c(&TW_TINY, 120, 226, "K1 VOICES  K2 SOUND  PLAY DRUMS", K_TEXT_2);
    cv_blit(0, 0);
}
static void voice_test(void)
{
    static const uint8_t OTHER[5] = {ENC_SELECT, ENC_ALGORITHM, ENC_PRESETS, ENC_KNOB3, ENC_KNOB4};
    uint32_t n = NV_USE, snd = 14, drums = 0, want = 1, k, b, rel, d;   /* (14: PIPES, the dearest when it was counted) */
    uint32_t t_hit = fm1_ms, t_chord = fm1_ms, t_read = fm1_ms, sum0 = au_sum, blk0 = au_blocks, over0 = au_over;
    uint32_t avg = 0, peak = 0, worst = 0;
    int32_t e;
    ev_put(EV_HUSH, 0, 0);
    song_new();                                 /* (in memory only: nothing here is ever saved) */
    song.lvl[0] = 4; song.lvl[1] = 2;           /* quiet enough that 24 voices and the drums do not clip */
    nv_use = NV;
    for (k = 0; k < 27u; k++) { fm1_led_key(KEY_LED(k), 0); fm1_led_key_glow(KEY_LED(k), 0); }
    fm1_led_key(BTN_HOME, 0); fm1_led_key(BTN_EDIT, 0); fm1_led_key(BTN_SEQ, 0); fm1_led_key(BTN_REC, 0);
    fm1_led_key(BTN_GLO, 0); fm1_led_key(BTN_ENV, 0); fm1_led_key(BTN_LFO, 0);
    for (;;) {
        platform_poll();                        /* (the installer still finds it: an update can be sent from here) */
        b = fm1_input_edges(&rel);
        (void)fm1_input_note_edges();
        if (b >> BTN_PLAY & 1u) { drums ^= 1u; worst = 0; over0 = au_over; t_chord = fm1_ms; }
        if ((e = fm1_enc_take(ENC_KNOB1)) != 0) {
            int32_t m = (int32_t)n + e;
            n = m < 0 ? 0u : m > (int32_t)NV ? NV : (uint32_t)m;
            want = 1;
        }
        if ((e = fm1_enc_take(ENC_KNOB2)) != 0) { snd = (uint32_t)((int32_t)snd + NSND + e % (int32_t)NSND) % NSND; want = 1; }
        for (k = 0; k < 5u; k++) (void)fm1_enc_take(OTHER[k]);
        fm1_led_key(BTN_PLAY, (int)drums);
        if (want && ev_r == ev_w) {             /* the chord again, of n voices of the sound */
            want = 0;
            ev_put(EV_HUSH, 0, 0);
            song.snd[1] = (uint8_t)snd; song.wav[1] = SOUND[snd].wave; song.sld[1] = SOUND[snd].slide;
            for (k = 0; k < 4u; k++) song.shp[1][k] = SOUND[snd].shp[k];
            for (k = 0; k < n; k++) ev_put(EV_ON, 1, 36u + 2u * k);
            t_chord = fm1_ms; worst = 0; over0 = au_over;
        } else if (fm1_ms - t_chord >= 2000u && ev_w - ev_r + n <= 32u) {   /* struck again: a bell has rung out by now */
            for (k = 0; k < n; k++) ev_put(EV_ON, 1, 36u + 2u * k);
            t_chord = fm1_ms;
        }
        if (drums && fm1_ms - t_hit >= 250u) {   /* eighth notes at 120 */
            t_hit = fm1_ms;
            for (d = 0; d < NDRUM; d++) ev_put(EV_ON, 0, d);
        } else if (!drums) t_hit = fm1_ms;
        if (fm1_ms - t_read >= 250u) {          /* a reading, four times a second */
            uint32_t blk = au_blocks - blk0;
            t_read = fm1_ms;
            avg = blk ? (au_sum - sum0) / blk : 0u;
            peak = au_max; au_reset = 1;
            sum0 = au_sum; blk0 = au_blocks;
            if (peak > worst) worst = peak;
            vt_draw(n, snd, drums, avg, peak, worst, au_over - over0);
        }
    }
}

static void app_main(void)
{
    static const uint8_t ENCS[7] = {ENC_SELECT, ENC_ALGORITHM, ENC_PRESETS, ENC_KNOB1, ENC_KNOB2, ENC_KNOB3, ENC_KNOB4};
    uint32_t prev = 0, k, sig, drawn = ~0u, gm_drawn = 0, arp_down = 0, arp_done = 0, arp_t0 = 0, boot_t0 = fm1_ms;
    uint32_t wipe = 1;                          /* ARP held from switching on through the opening screen: back to new */
    uint32_t vt_arm = 1;                        /* FX held from switching on for a second: the voice test */

    uint32_t any = 0;

    if (blob_load(0, &mysnd, sizeof mysnd) || mysnd.ver != MY_VER) { memset(&mysnd, 0, sizeof mysnd); mysnd.ver = MY_VER; }
    for (k = 0; k < NMY; k++)                   /* (the sounds kept: one that is not whole is not there) */
        if (mysnd.s[k].used && (mysnd.s[k].wave >= NWAVE || mysnd.s[k].slide >= NSLIDE || mysnd.s[k].shp[0] > 8u
            || mysnd.s[k].shp[1] > 8u || mysnd.s[k].shp[2] > 8u || mysnd.s[k].shp[3] > 8u)) mysnd.s[k].used = 0;
    if (settings_load(&prefs, sizeof prefs) || prefs.ver != SET_VER || prefs.cur >= NSONG) {
        prefs.ver = SET_VER; prefs.cur = 0; prefs.learnt = 0; prefs.rsv[0] = prefs.rsv[1] = 0;
    }
    for (k = 0; k < NSONG; k++)                 /* what is in each slot, for the songs' screen */
        if (!song_read(k, &spare)) { shelf_put(k, &spare); any = 1; }
    if (shelf[prefs.cur].used && !song_read(prefs.cur, &song)) {}
    else if (!any) { song_demo(); dirty = 1; t_change = fm1_ms; }   /* the first day: the demo song, and it is kept */
    else { shelf[prefs.cur].used = 0; song_new(); }                 /* (the open one was erased, or is broken) */
    if (!(prefs.learnt & 1u)) lesson_start(0);  /* until the first lesson has been finished once, it starts with the FM-1 */
    clk_tempo = song.tempo;
    for (k = 1; k < NTUNE; k++) gm_bpm[k] = TUNE[k].bpm;

    for (;;) {
        uint32_t keys, down, up, b, rel;
        int32_t e;
        if (mirror_poll()) redraw = 1;          /* FM-1 Mirror opened: everything drawn again */
        if (backup_poll()) { platform_poll(); continue; }   /* a restore from the backup page: nothing else runs */
        platform_poll();
        clock_poll();

        if (clk_run && sq_song && sq_step < MAXSTEP && ui.pat != sq_pat) { ui.pat = sq_pat; redraw = 1; }   /* the song leads */
        sq_pat_req = ui.pat;
        sq_click = ui.rec;

        down = fm1_input_note_edges();          /* (a press shorter than a pass still counts) */
        keys = fm1_in.notes;
        down |= keys & ~prev;
        up = (prev | down) & ~keys;
        prev = keys;
        if (down || fm1_ms - boot_t0 >= 1500u) boot_on = 0;   /* the opening screen: a moment, or until something is touched */
        if (job) down = 0;
        for (k = 0; k < 27u; k++) {
            if (down >> k & 1u) key_down(k);
            if (up >> k & 1u) key_up(k);
        }

        b = fm1_input_edges(&rel);
        {                                       /* OCT- and OCT+ together: long patterns, on or off. The first of the
                                                 * two moved the octave; the second moves it back */
            const uint32_t OCTS = 1u << BTN_OCT_DOWN | 1u << BTN_OCT_UP;
            if ((b & OCTS) && (fm1_in.buttons & OCTS) == OCTS && !job) {
                if ((b & OCTS) != OCTS) octave(b >> BTN_OCT_UP & 1u ? 1 : -1);
                b &= ~OCTS;
                prefs.rsv[0] ^= PREF_LONG; set_dirty = 1;
                say(prefs.rsv[0] & PREF_LONG ? "LONG PATTERNS ON" : "LONG PATTERNS OFF", TK_INFO);
                boot_on = 0;
            }
        }
        if (wipe) {                             /* ARP down within half a second of switching on and never let go until
                                                 * the opening screen ends: everything as new. Until then ARP does nothing else */
            uint32_t held = fm1_in.buttons >> BTN_ARP & 1u, t = fm1_ms - boot_t0;
            b &= ~(1u << BTN_ARP);
            if (!held && t > 500u) wipe = 0;
            else if (held && t >= 1500u) { wipe = 0; boot_on = 0; job_ask(JOB_LIKE_NEW, 0); }
        }
        if (vt_arm) {                           /* FX down within half a second of switching on and held a second: the
                                                 * voice test, until switched off */
            uint32_t held = fm1_in.buttons >> BTN_FX & 1u, t = fm1_ms - boot_t0;
            b &= ~(1u << BTN_FX);               /* (until then FX does nothing else) */
            if (!held && t > 500u) vt_arm = 0;
            else if (held && t >= 1000u) voice_test();
        }
        if (job) b = 0;                         /* (a job waits for silence, a moment: nothing new is started meanwhile) */
        if (b) boot_on = 0;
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
            if ((e = fm1_enc_take(ENCS[k])) != 0 && !job) { boot_on = 0; enc_turn(ENCS[k], e); }

        midi_poll(0);
        if (take_mask && !take_ask && !(ui.rec && clk_run)) { take_ask = 1; redraw = 1; }   /* a take ended: KEEP IT */
        lesson_poll();
        keys_poll();
        gm_poll();
        leds();

        sig = sq_step | (uint32_t)sq_slot << 8 | (uint32_t)clk_run << 16 | (uint32_t)((int32_t)(toast_until - fm1_ms) > 0) << 17 |
              boot_on << 18 | (uint32_t)sq_beat << 19;
        if (sig != drawn) redraw = 1;
        if (gm_run || gm_judge) {               /* playing along: the notes fall a dot or two a tick (every other tick
                                                 * drawn); the word over them goes after a moment */
            uint32_t f = (uint32_t)(gm_now >> 1) ^ (uint32_t)gm_beat << 24 ^ (gm_flash[0] ? 1u << 30 : 0u);
            if (gm_judge && fm1_ms - gm_judge_t > 500u) { gm_judge = 0; redraw = 1; }
            if (f != gm_drawn) { gm_drawn = f; redraw = 1; }
        }
        if (redraw) { redraw = 0; drawn = sig; render(); }

        /* the flash: an erase stalls the sound and the clock, so only when it is quiet */
        if (job) { if (quiet() && !clk_run) job_do(); }
        else if ((dirty || save_req) && quiet() && !clk_run && (save_req || fm1_ms - t_change > 2000u)) {
            int bad = song_store();
            if (save_req) say(bad ? "COULD NOT SAVE" : "SAVED", bad ? TK_WARN : TK_OK);
            save_req = 0;
        }
        if (set_dirty && !job && quiet() && !clk_run) { settings_save(&prefs, sizeof prefs); set_dirty = 0; }
        if (mysnd_dirty && !job && quiet() && !clk_run) {   /* the sounds kept */
            if (blob_save(0, &mysnd, sizeof mysnd)) say("COULD NOT SAVE", TK_WARN);
            mysnd_dirty = 0;
        }
    }
}
