/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Keyboard, scale, arpeggiator, sequencer and transport.
 * Everything here runs in the audio ISR, once per CTL-sample block, and
 * ends in trk_note_on / trk_note_off: engines never see where a note came from.
 * Four tracks, one transport: every track's pattern loops on its own LEN / DIV /
 * SWING / GATE (polymeter). The keys play the selected track; MIDI IN by MENU > MIDI > MIDI IN (G_ROUTE):
 * CH1-4 (0) channels 1..4 play parts 1..4, channels 5..16 are ignored (midi_control.c midi_event); SEL (1)
 * every channel the selected track; 1.2: CH5-8, CH9-12, CH13-16 as CH1-4 on those four channels (midi_base). Their CC1 (mod wheel), CC11 (expression) and channel aftertouch go to
 * the same track's modulation matrix (mod.c; the selected track: the one selected then).
 * A note into an armed track (song.rec) while
 * the transport runs is recorded into its pattern, quantised to its (swung) steps, with its
 * held length as TIE steps (rec_note, rec_hold, rec_release). With the ARP on, the notes the arp
 * plays are recorded, not the keys held (what plays back is what was heard). A key or MIDI note plays a
 * chord when the track's CHRD is on (chord.c): its notes go through the same input as so many keys. */
static const uint16_t SCALE_MASK[] = {
    0xFFF,                                   /* CHR */
    (1 << 0) | (1 << 2) | (1 << 4) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 11),   /* MAJ */
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 10),   /* MIN */
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 10),   /* DOR */
    (1 << 0) | (1 << 2) | (1 << 4) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 10),   /* MIX */
    (1 << 0) | (1 << 2) | (1 << 4) | (1 << 7) | (1 << 9),                          /* PEN */
    (1 << 0) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 10),                         /* MPEN */
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 11),   /* HARM */
    (1 << 0) | (1 << 1) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 10),   /* PHRY */
    (1 << 0) | (1 << 2) | (1 << 4) | (1 << 6) | (1 << 7) | (1 << 9) | (1 << 11),   /* LYD */
    (1 << 0) | (1 << 1) | (1 << 3) | (1 << 5) | (1 << 6) | (1 << 8) | (1 << 10),   /* LOC */
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 11),   /* MEL (ascending) */
    (1 << 0) | (1 << 3) | (1 << 5) | (1 << 6) | (1 << 7) | (1 << 10),              /* BLUES (minor) */
    (1 << 0) | (1 << 2) | (1 << 4) | (1 << 6) | (1 << 8) | (1 << 10),              /* WHOLE */
    (1 << 0) | (1 << 1) | (1 << 3) | (1 << 4) | (1 << 6) | (1 << 7) | (1 << 9) | (1 << 10), /* DIMHW */
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 6) | (1 << 8) | (1 << 9) | (1 << 11), /* DIMWH */
};

#define KB_SILENT 255u
static uint32_t kb_prev;
static volatile uint8_t kb_boot_hold;    /* #137: set from power-on to the end of the splash (main.c): the keys sound nothing,
                                          * and one held across its end stays silent until it is let go and pressed again */
static uint8_t kb_note[27], kb_trk[27];  /* per key: the note it started and on which track */
static uint8_t in_key;                   /* the key (+ 1) whose notes go into input_on now (key_on), 0: none (MIDI IN) */
static uint8_t kb_vel = 100;             /* 1.5.6 (#84): the keys' velocity (MENU > SELECT VEL, ui_input.c sel_play) */
/* #191: where each track's held[i] came from, so the arp maps it again as it plays (arp_list: TRN, ROOT, SCALE, QNT as
 * they are now). held_key: the key + 1 (bits 0..4) and the octave buttons then + 3 (bits 5..7); 0: not a key's own
 * mapping (MIDI IN, the DRUM grid, an engine's own key map), held[i] plays as it is. held_dt: held[i] above the key's
 * note (a CHRD chord's other notes). Out of track_t: its size stays as the audio ISR's trk[] indexing wants it */
static uint8_t held_key[NTRK][16];
static int8_t held_dt[NTRK][16];
static volatile uint8_t kb_asleep;       /* MENU > SCREEN OFF (ui.c): the screen dark or waking, a key pressed now only
                                          * wakes it (silent, no layer, its release nothing) */
static uint8_t last_note = 60;
static volatile uint8_t transport_req;   /* 1 start, 2 stop, 3 restart (from the UI) */
static volatile uint8_t step_record_mask; /* transient per-track STEP REC; never live-write at the playhead */
static volatile uint8_t panic_req;       /* bit per track: release every sounding note (preset / engine change) */
static volatile uint8_t clock_lost;      /* 1.8: an external clock (G_CLOCK 1 USB, 2 TRS) stopped coming: the play
                                          * stopped (the UI says so) */
static volatile uint8_t midi_hint;       /* MIDI IN played track n - 1, which is not the selected one (the UI says so) */
static volatile uint8_t midi_seen;       /* 1.5.5 (#208): bit per track, a MIDI IN note-on played it since the UI last
                                          * looked (ui_input.c midi_follow: the track's light, AUTO SELECT;
                                          * ui.c scr_input: MENU > MIDI > SCREEN WAKE +MIDI) */

static uint32_t trk_index(const track_t *t) { return (uint32_t)(t - trk); }

/* MENU > MIDI > MIDI IN (G_ROUTE, up to 1.1.5 GLO > SYSTEM ROUT): the first channel (0..15) of the block of four that
 * plays tracks 1..4, -1 with SEL, -2 with TRACK (each track its own: song.mch). Stored
 * 0 CH1-4, 1 SEL, then (1.2, Discussion #143) 2 CH5-8, 3 CH9-12, 4 CH13-16, (1.5.5, #202) 5 TRACK */
static int32_t midi_base(void)
{
    uint32_t r = (uint32_t)song.g[G_ROUTE];
    return r == ROUTE_SEL ? -1 : r == ROUTE_TRACK ? -2 : r ? (int32_t)(r - 1u) * 4 : 0;
}
/* MIDI channel 0..15 of track i (keys -> MIDI out): its channel in ROUT's block (SEL, CH1-4: 1..4); TRACK its own (OMNI,
 * OFF: as CH1-4) */
static uint32_t trk_midi_ch(uint32_t i)
{
    int32_t b = midi_base();
    if (b == -2)
        return mch_get(i) < 16u ? mch_get(i) : i % NTRK;
    return (b > 0 ? (uint32_t)b : 0u) + i % NTRK;
}

static int drum_track(const track_t *t) { return ENGINES[eng_idx(t->eng_req)] == &ENG_DRUM; }

/* the 27 keys from F: black or white, and the key's place among the keys of its colour (white 0..15, black
 * 0..10). The DRUM grid: white keys are steps, black keys 1..8 lanes, 9 ACC, 10 / 11 the page */
static int key_black(uint32_t k) { return (int)((0x54Au >> ((k + 5u) % 12u)) & 1u); }
static uint32_t key_place(uint32_t k)
{
    uint32_t i, n = 0;
    for (i = 0; i < k; i++)
        n += (uint32_t)(key_black(i) == key_black(k));
    return n;
}
enum { GK_ACC = NLANE, GK_PGDN, GK_PGUP };       /* black keys 9..11 on the grid */
/* the DRUM grid: key k's lane note (black keys 1..8), KB_SILENT for the rest. Out of line (1.5): called from the audio
 * ISR's key loop only on a key change; inlined there, its % 12 and key_place's loop sat in the ISR's static cost
 * (tests/target_budget.py) for a path that runs once per key press */
static __attribute__((noinline)) uint8_t grid_key_note(uint32_t k)
{
    return key_black(k) && key_place(k) < NLANE ? DRUM_LANE_NOTE[key_place(k)] : KB_SILENT;
}
/* GLO > SONG (song.grid 3): key k's slot, the white keys A3 B3 C4 D4 (white places 2..5: keys 4 6 7 9 from F) A..D; -1 = a
 * key that plays. A table, not key_place (a loop); the audio ISR's key loop reads SONG_KEYS, the same keys */
#define SONG_KEYS (1u << 4 | 1u << 6 | 1u << 7 | 1u << 9)
static int32_t song_key(uint32_t k)
{
    static const int8_t S[10] = {-1, -1, -1, -1, 0, -1, 1, 2, -1, 3};
    return k < 10u ? S[k] : -1;
}

static uint32_t scale_mask(const track_t *t)
{
    return SCALE_MASK[clamp(t->p[P_SCALE], 0, sizeof SCALE_MASK / sizeof SCALE_MASK[0] - 1)];
}

/* note n moved down onto the track's scale (ROOT, SCALE): QNT SNAP's keys and QNT SEQ's sequenced notes */
static int32_t scale_snap(const track_t *t, int32_t n)
{
    uint32_t mask = scale_mask(t), guard = 12;
    while (guard-- && !((mask >> (uint32_t)((n - t->p[P_ROOT] + 120) % 12)) & 1u))
        n--;
    return n;
}

enum { QN_OFF, QN_SNAP, QN_WHITE, QN_SEQ, QN_SEQT };   /* P_QUANT (SEQ+T, 1.5.6 #218: appended; older firmware loads SEQ) */

/* the engine's own key map (DRUM's GM map, slices) for key k, -1 none */
static int32_t kb_engine(const track_t *t, uint32_t k)
{
    const engine_t *e = ENGINES[eng_idx(t->eng_req)];   /* (the engine it switches to) */
    return e->keys ? e->keys(t, k) : -1;
}

/* key k's note with the octave buttons at oct: QNT, ROOT, SCALE, TRN (KB_SILENT: a black key under WHITE). The keys
 * (kb_map) and the arp's latched keys (arp_list, #191: as the keys play now, the octave they were pressed in) */
static uint32_t kb_pitch(const track_t *t, uint32_t k, int32_t oct)
{
    static const int8_t DEGREE[12] = {0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6};
    int32_t n = 53 + (int32_t)k;
    if (t->p[P_QUANT] == QN_SNAP || t->p[P_QUANT] >= QN_SEQ)   /* SNAP (and SEQ, SEQ+T): every key, rounded down */
        return (uint32_t)clamp(scale_snap(t, n + 12 * oct + t->p[P_TRANS]), 0, 127);
    if (t->p[P_QUANT] == QN_WHITE) {                    /* WHITE: white keys walk the scale, black keys are silent */
        uint32_t mask = scale_mask(t), i;
        int32_t count = 0, degree = DEGREE[n % 12], wo;
        if (degree < 0)
            return KB_SILENT;
        /* C4 is the root. Walk scale degrees on successive white keys, including
         * below C4; scales with 5, 6, 8 or 12 notes still have no duplicated degrees. */
        degree += (n / 12 - 5) * 7;
        for (i = 0; i < 12u; i++)
            count += (mask >> i) & 1u;
        wo = degree / count;
        degree %= count;
        if (degree < 0) {
            degree += count;
            wo--;
        }
        for (i = 0; i < 12u; i++)
            if ((mask >> i) & 1u) {
                if (!degree)
                    break;
                degree--;
            }
        n = 60 + t->p[P_ROOT] + 12 * wo + (int32_t)i;
    }
    return (uint32_t)clamp(n + 12 * oct + t->p[P_TRANS], 0, 127);
}

static uint32_t kb_map(const track_t *t, uint32_t k)
{
    int32_t n = kb_engine(t, k);
    return n >= 0 ? (uint32_t)n : kb_pitch(t, k, song.octave);
}

#include "chord.c"
#include "hud_fx.h"                /* DEAF: hud_fx_push, the RANGE animations' event ring (the writer side only) */

/* ------------------------------------------------------------- arp --- */
static void arp_add(track_t *t, uint32_t note)
{
    uint32_t i, k = in_key - 1u;
    if (t->p[P_AHOLD] && t->arp_phys == 0u)
        t->nheld = 0;                               /* new chord replaces the latched one */
    t->arp_phys++;                                  /* every key-down: arp_remove counts every key-up */
    for (i = 0; i < t->nheld; i++)
        if (t->held[i] == note)
            return;                                 /* repeated note-on: not a new note */
    if (t->nheld < 16u) {
        /* #191: a key the track's scale keyboard maps (not the DRUM grid, not an engine's own map) is kept as that
         * key, so TRN, ROOT, SCALE and QNT reach the notes the arp holds (arp_list); the octave stays the one it was
         * pressed in. Anything else (MIDI IN) plays as it came, as before */
        uint8_t *hk = held_key[trk_index(t)];
        hk[t->nheld] = in_key && song.grid != 1u && kb_engine(t, k) < 0
                           ? (uint8_t)(in_key | (uint32_t)(song.octave + 3) << 5) : 0u;
        held_dt[trk_index(t)][t->nheld] = (int8_t)(hk[t->nheld] ? (int32_t)note - kb_note[k] : 0);
        t->held[t->nheld++] = (uint8_t)note;
    }
    if (t->nheld == 1u) {
        t->arp_pos = 0xFFFFFFF;                     /* fire on this block */
        t->arp_idx = 0xFFFFFFFFu;
    }
}

static void arp_remove(track_t *t, uint32_t note)
{
    uint32_t i, k = 0;
    uint8_t *hk = held_key[trk_index(t)];
    int8_t *dt = held_dt[trk_index(t)];
    if (t->arp_phys)
        t->arp_phys--;
    if (t->p[P_AHOLD])
        return;
    for (i = 0; i < t->nheld; i++)
        if (t->held[i] != note) {
            hk[k] = hk[i];
            dt[k] = dt[i];
            t->held[k++] = t->held[i];
        }
    t->nheld = (uint8_t)k;
}

static void rec_note(track_t *t, uint32_t note, uint32_t vel);
static void rec_release(track_t *t, uint32_t note);
static int rec_on(const track_t *t) { return (((song.rec & ~step_record_mask) >> trk_index(t)) & 1u) && song.playing && !chain.running; }

#include "motion.c"

/* the ARP's modes (P_AMODE). Append-only: a stored value keeps its meaning. ORD (1.2, it played as UP before) plays
 * the held notes in the order they were pressed, whatever ARP 2's ORD switch says (that switch orders the list of the
 * other modes). 1.2 (Discussion #95), over the note list (the held notes low to high, or as played,
 * across OCT octaves), C E G held: DNUP G E C E; UP+8 C E G C' (the first note again an octave above the top);
 * CONV C G E (outside in); DIVG E G C (inside out); PINKY C G E G (the top note between the others); THUMB
 * C E C G (the bottom one); WALK a random step up or down the list (bouncing off its ends); CHORD all the held
 * notes together (the first 4), an octave higher each step through OCT */
enum { AM_OFF, AM_UP, AM_DN, AM_UPDN, AM_RND, AM_ORD, AM_REPEAT, AM_DNUP, AM_UP8, AM_CONV, AM_DIVG, AM_PINKY,
       AM_THUMB, AM_WALK, AM_CHORD };

/* External clock advances exact quarter notes; sequencer/ARP periods are whole
 * samples. Carry the fractional difference instead of accumulating floor()
 * error each step. Separate carries retain polymeter and each ARP rate. */
#define MIDI_CLOCK_GRID 24000u                    /* fixed units per quarter, divisible by every DIV denominator */
typedef struct { uint32_t remainder; } midi_grid_t;
static midi_grid_t midi_seq_grid[NTRK], midi_arp_grid[NPART], midi_click_grid, midi_beat_grid;
static __attribute__((noinline)) void midi_grid_reset(void)
{
    memset(midi_seq_grid, 0, sizeof midi_seq_grid);
    memset(midi_arp_grid, 0, sizeof midi_arp_grid);
    memset(&midi_click_grid, 0, sizeof midi_click_grid);
    memset(&midi_beat_grid, 0, sizeof midi_beat_grid);
}
static __attribute__((noinline)) uint32_t midi_grid_advance(midi_grid_t *g, uint32_t n, uint32_t div)
{
    uint32_t quarter = beat_samples();
    if (div < 6u) quarter = (quarter / DIV_DEN[div]) * DIV_DEN[div];
    /* n <= GRID/2 and quarter <= 66150: numerator fits uint32_t. */
    uint32_t numerator = n * quarter + g->remainder;
    uint32_t samples = numerator / MIDI_CLOCK_GRID;
    g->remainder = numerator % MIDI_CLOCK_GRID;
    return samples;
}
static __attribute__((noinline)) uint32_t midi_seq_preview(const track_t *t, uint32_t n)
{
    midi_grid_t copy = midi_seq_grid[trk_index(t)];
    return midi_grid_advance(&copy, n, (uint32_t)t->p[P_SDIV]);
}

static void arp_forget(track_t *t)               /* (its notes ended otherwise: trk_all_off) */
{
    t->arp_note = t->arp_ch[0] = t->arp_ch[1] = t->arp_ch[2] = 0;
}

/* CHORD's notes. Not inlined: they run once an arp step, and kept out of the audio ISR's loop over the tracks
 * (tests/target_budget.py) */
static __attribute__((noinline)) void arp_chord_off(track_t *t, int rec)   /* the other notes end */
{
    uint32_t i;
    for (i = 0; i < 3u; i++)
        if (t->arp_ch[i]) {
            if (rec)
                rec_release(t, t->arp_ch[i]);
            trk_note_off(t, t->arp_ch[i]);
            t->arp_ch[i] = 0;
        }
}

static __attribute__((noinline)) void arp_chord(track_t *t, const uint32_t *list, uint32_t n)
{
    uint32_t i, nt, top = 0, o = t->arp_idx % (uint32_t)(t->p[P_AOCT] > 0 ? t->p[P_AOCT] : 1);
    if (n > 4u)
        n = 4u;
    for (i = 0; i < n; i++) {                       /* the held notes (sorted or as played), o octaves up */
        nt = (uint32_t)clamp((int32_t)list[i] + 12 * (int32_t)o, 0, 127);
        if (nt == 127u && top++)
            continue;                               /* (notes clamped onto the top one: once) */
        if (!t->arp_note)
            t->arp_note = (uint8_t)nt;
        else
            t->arp_ch[i - 1u] = (uint8_t)nt;
        if (rec_on(t))
            rec_note(t, nt, 100);
        trk_note_on(t, nt, 100);
    }
}

static void arp_silence(track_t *t)              /* the sounding arp note(s) end */
{
    if (t->arp_ch[0] | t->arp_ch[1] | t->arp_ch[2])
        arp_chord_off(t, 0);
    trk_note_off(t, t->arp_note);
    t->arp_note = 0;
}

static void arp_off(track_t *t)                  /* the sounding arp note(s) end (a recorded one too) */
{
    if (t->arp_ch[0] | t->arp_ch[1] | t->arp_ch[2])
        arp_chord_off(t, rec_on(t));
    trk_note_off(t, t->arp_note);
    if (rec_on(t))
        rec_release(t, t->arp_note);
    t->arp_note = 0;
}

/* the place in the note list (len notes) the step arp_idx plays (not inlined, as arp_chord); UP+8 adds its note */
static __attribute__((noinline)) uint32_t arp_pick(track_t *t, uint32_t *list, uint32_t len)
{
    uint32_t i = t->arp_idx, m = (uint32_t)t->p[P_AMODE], cyc, k, w;
    if (m == AM_UP8 && len < 64u)                   /* UP+8: the first note again over the top */
        list[len++] = (uint32_t)clamp((int32_t)list[0] + 12 * t->p[P_AOCT], 0, 127);
    cyc = len > 1u ? 2u * len - 2u : 1u;
    k = i % cyc;
    switch (m) {
    case AM_DN:
        return len - 1u - i % len;
    case AM_UPDN:
        return k < len ? k : cyc - k;
    case AM_DNUP:
        return k < len ? len - 1u - k : k - (len - 1u);
    case AM_RND:
        return rng() % len;
    case AM_CONV:
    case AM_DIVG:
        k = i % len;
        if (m == AM_DIVG)
            k = len - 1u - k;
        return (k & 1u) ? len - 1u - k / 2u : k / 2u;
    case AM_PINKY:
        return len < 2u ? 0u : (k & 1u) ? len - 1u : k / 2u;
    case AM_THUMB:
        return len < 2u ? 0u : (k & 1u) ? 1u + k / 2u : 0u;
    case AM_WALK:
        w = t->arp_walk;
        if (!i)
            w = 0;                                  /* (from the bottom) */
        else if (w >= len)
            w = len - 1u;                           /* (notes let go) */
        else if (len > 1u)
            w = !w ? 1u : w == len - 1u ? w - 1u : (rng() >> 7) & 1u ? w + 1u : w - 1u;
        t->arp_walk = (uint8_t)w;
        return w;
    default:
        return i % len;
    }
}

/* n: samples the arp advances by (the external clock's while it runs, 0 stopped); gate_n: samples its
 * gate counts down by (real time when the external transport stops: a tapped or latched note still ends) */
static volatile uint32_t beat_pos, beat_n;      /* samples into the beat, the beat of the bar (0..3) */

/* the metronome (click.c) and the count-in (1.1, Discussion #131). The click follows the song tempo's quarter notes
 * (BPM, or the external clock's 24 pulses), 4 to the bar, the first accented, whatever a track's DIV or SWING: a beat is
 * four 1/16 steps as the sequencer counts them (click_beat_len: 4 x div_samples(1/16), which may be a few samples
 * shorter than beat_samples, so the click never drifts from the 1/16 tracks it is recorded against). clk_pos and
 * clk_step count the 1/16 steps as seq_tick counts a 1/16 track's (and midi_clock_pulse rescales clk_pos with them when
 * an external clock's tempo moves): CLK_START at seq_start clicks the first beat in the block step 0 starts in, and
 * beat k in the block a 1/16 track's step 4k starts in (every 4th step; step 0 of 16, the bar's first, accented).
 * The count-in: with MENU > COUNT-IN on, PLAY from stop with a track armed (REC while stopped starts PLAY too) on
 * the internal clock counts cin_total beats first (1 or 2 bars, clicked whatever CLICK is), then
 * starts the sequencer at step 1 exactly that many beats later (song.playing stays 0 until then: nothing plays or
 * records; the keys sound). A note into an armed track in the count-in's last eighth (the second half of its last
 * beat) is recorded onto step 1 when it starts (cin_keep, cin_flush), held on or let go as it was. An external clock
 * never counts in (its Start starts). STOP (seq_stop) cancels it. */
#define CLK_START 0xFFFFFFFFu
static uint32_t clk_pos = CLK_START, clk_step;  /* samples into the 1/16 step, the step of the bar (0..15) */
static volatile uint8_t cin_left, cin_total;    /* the count-in's beats still to come (0: none), of how many */
static volatile uint32_t cin_pos;               /* samples into its beat playing */
static uint8_t cin_flush;                       /* the count-in ended in this block: record what was kept */
static uint8_t cin_mark[NTRK];                  /* DEAF: what is kept is a CORAL chord: its mark (rec_chord), 0 single notes */
static uint8_t cin_note[NTRK][4], cin_vel[NTRK][4], cin_n[NTRK], cin_up[NTRK];   /* kept notes; cin_up bit k: let go */
static int seq_counting(void) { return cin_left != 0u; }
static volatile uint8_t lp_st;                  /* DEAF CHORD LOOP (loop.c): off, waiting for its bar, recording */
static int loop_early(uint32_t ti);             /* .. a chord now is just early for its first step */
static int loop_past(const track_t *t);         /* .. or past its end, over a first step that has one */
static void loop_go(void);
static void loop_stop(void);
static void loop_ask(void);
static uint32_t click_beat_len(void) { return 4u * div_samples(2); }   /* DIV 2: 1/16 */
static int click_wanted(void)                  /* CLICK REC: while a track is armed (not in a song: no recording) */
{
    return click_mode == CLICK_ON || (click_mode == CLICK_REC && song.rec && !chain.running);
}
/* the arp's note list (list, its length returned; 0: nothing to play): the held notes (sorted or as played) over OCT
 * octaves, *cnt of them. #191: the notes as they play now, a key's mapped again through kb_pitch (TRN, ROOT, SCALE,
 * QNT now, the octave it was pressed in; a chord's note as far above it), the rest (MIDI IN) as they came; each once
 * (two keys may meet on one note now), a key silent now (a black key, QNT WHITE since) left out. With nothing changed
 * since the keys were pressed, exactly the list of held[] as before */
static uint32_t arp_list(const track_t *t, uint32_t *list, uint32_t *cnt)
{
    uint32_t i, j, n = 0, x, s, last = 0, len = 0, o;
    const uint8_t *hk = held_key[trk_index(t)];
    const int8_t *dt = held_dt[trk_index(t)];
    for (i = 0; i < t->nheld; i++) {
        x = t->held[i];
        if ((s = hk[i]) != 0u) {
            x = kb_pitch(t, (s & 31u) - 1u, (int32_t)(s >> 5) - 3);
            if (x == KB_SILENT)
                continue;
            x = (uint32_t)clamp((int32_t)x + dt[i], 0, 127);
        }
        last = x;
        for (j = 0; j < n && list[j] != x; j++)
            ;
        if (j == n)
            list[n++] = x;
    }
    *cnt = n;
    if (!t->p[P_AORDER] && t->p[P_AMODE] != AM_ORD)   /* (ORD: as pressed, held[] keeps that order) */
        for (i = 1; i < n; i++)
            for (j = i; j > 0 && list[j - 1] > list[j]; j--) {
                x = list[j];
                list[j] = list[j - 1];
                list[j - 1] = x;
            }
    for (o = 0; o < (uint32_t)t->p[P_AOCT]; o++)
        for (i = 0; i < n && len < 64u; i++)
            list[len++] = clamp((int32_t)list[i] + 12 * (int32_t)o, 0, 127);
    if (n && t->p[P_AMODE] == AM_REPEAT) { list[0] = last; len = 1; } /* REPEAT: last played note, no octave traversal */
    return len;
}

/* an arp step starts (period: its length): the next note of the list. Not inlined: once a step, kept out of the audio
 * ISR's loop over the tracks (tests/target_budget.py) */
static __attribute__((noinline)) void arp_fire(track_t *t, uint32_t period)
{
    uint32_t cnt, list[64], len, j;
    if (!(len = arp_list(t, list, &cnt))) {        /* (every key silent now: QNT WHITE's black keys) */
        if (t->arp_note)
            arp_off(t);
        return;
    }
    t->arp_idx++;
    j = t->p[P_AMODE] == AM_CHORD ? 0u : arp_pick(t, list, len);
    if (t->arp_note)
        arp_off(t);
    if ((uint32_t)(rng() & 127u) <= (uint32_t)t->p[P_APROB]) {
        t->arp_off = period * (uint32_t)t->p[P_AGATE] / 128u;
        if (t->p[P_AMODE] == AM_CHORD) {            /* CHORD: the first 4 notes, an octave up each step */
            arp_chord(t, list, cnt);
            return;
        }
        t->arp_note = (uint8_t)list[j];
        if (rec_on(t))
            rec_note(t, t->arp_note, 100);           /* recording: what the arp plays */
        trk_note_on(t, t->arp_note, 100);
    }
}

static __attribute__((noinline)) void arp_external_due(track_t *t, uint32_t period, int32_t sw)
{
    uint32_t duration = period + (uint32_t)((t->arp_idx & 1u) ? sw : -sw);
    while (t->arp_pos >= duration) {
        t->arp_pos -= duration;
        arp_fire(t, period);
        duration = period + (uint32_t)((t->arp_idx & 1u) ? sw : -sw);
    }
    if (t->arp_note) {
        if (t->arp_off <= t->arp_pos) arp_off(t);
        else t->arp_off -= t->arp_pos;
    }
}

static void arp_step(track_t *t, uint32_t n, uint32_t gate_n)
{
    uint32_t period;
    int32_t sw;
    if (t->arp_note) {
        if (t->arp_off <= gate_n)
            arp_off(t);
        else
            t->arp_off -= gate_n;
    }
    if (!t->p[P_AMODE] || !t->nheld) {
        if (!t->nheld && t->arp_note)
            arp_off(t);
        return;
    }
    period = div_samples((uint32_t)t->p[P_ARATE]);
    sw = t->p[P_ASWING] * (int32_t)period / 250;
    t->arp_pos += n;
    if (t->arp_pos < period + (uint32_t)((t->arp_idx & 1u) ? sw : -sw) && t->arp_pos != 0xFFFFFFF + n)
        return;
    if (song.g[G_CLOCK] && t->arp_pos != 0xFFFFFFFu + n) {
        arp_external_due(t, period, sw);
        return;
    }
    if (song.g[G_CLOCK]) midi_arp_grid[trk_index(t)].remainder = 0;
    t->arp_pos = 0;
    arp_fire(t, period);
}

static void arp_tick(track_t *t, uint32_t n) { arp_step(t, n, n); }

/* -------------------------------------------------------- note input --- */
/* the length of step idx in samples: SWING (the track's + the global, at most 100) makes the even steps longer
 * and the odd ones shorter, so every odd step starts late */
static uint32_t step_samples(const track_t *t, uint32_t period, uint32_t idx)
{
    return swing_step_len(t, period, idx);   /* core.h: own + global, at most 100 */
}

/* NUDGE (1.2, #162): a note `off` samples from the start of the step it goes into, in 1/NUDGE_DIV of the step (period),
 * rounded (step_set_nudge keeps -8..+7): the first note of a fresh step sets it; QUANTIZE (P_SQNT) decides whether it
 * plays (not inlined: its divide stays out of the audio ISR's loops) */
static __attribute__((noinline)) int32_t rec_nudge(int32_t off, uint32_t period)
{
    return (off * NUDGE_DIV + (off < 0 ? -(int32_t)period / 2 : (int32_t)period / 2)) / (int32_t)(period ? period : 1u);
}

/* live recording: the note goes into the nearest step, as swung (the one playing, or
 * the next one when it is past the middle of the playing one). Overdub: a step that
 * holds notes gets this one added (a chord of up to 4; when full, the last note is
 * replaced); MONO / LEGATO / UNISON parts keep one note per step, as step entry does.
 * Held on (synth parts): each further step the sequencer enters while the note is
 * held becomes a TIE (rec_hold), up to the pattern length; a release before the middle
 * of the last one puts that step back (rec_release), so a short note stays one step.
 * A note recorded into another step ends the hold before (the step model ties the
 * notes of one step only). */
static void rec_note(track_t *t, uint32_t note, uint32_t vel)
{
    uint32_t len = t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u, idx = t->seq_idx % len, k;
    uint32_t period = div_samples((uint32_t)t->p[P_SDIV]), cur = step_samples(t, period, t->seq_idx);
    uint32_t next = t->seq_pos > cur / 2u, sounds;
    int32_t off = rec_nudge(t->seq_pos >= cur ? 0 : next ? -(int32_t)(cur - t->seq_pos) : (int32_t)t->seq_pos, period);
    step_t *s;
    if (next)
        idx = (idx + 1u) % len;
    s = &t->step[idx];
    /* the step's notes play later in this pass (it is the next one, not played early yet, or the one playing whose
     * nudge has not come yet): what sounds now must not play again there (rskip) */
    sounds = next ? t->nd_fired != idx + 1u : t->nd_late != ND_NONE;
    if (drum_track(t)) {                            /* DRUM: into the grid, no holds (hits) */
        uint32_t l = drum_lane(note);
        if (s->time != ST_NOTE || (!s->n && !s->hit)) {
            s->n = s->hit = s->acc = 0;
            s->flags = 0;
            s->vel = 0;
            step_set_nudge(s, off);
        }
        s->time = ST_NOTE;
        if (note == DRUM_LANE_NOTE[l]) {            /* a lane's note: its hit */
            s->hit |= (uint8_t)(1u << l);
            if (vel > 110)
                s->acc |= (uint8_t)(1u << l);
        } else {                                    /* another GM drum (a low tom, a crash): a note */
            for (k = 0; k < s->n && s->note[k] != note; k++)
                ;
            if (k == s->n) {
                if (s->n < 4u)
                    s->n++;
                s->note[s->n - 1u] = (uint8_t)note;
            }
            if (vel > 110)
                s->flags |= SF_ACCENT;
        }
        if (vel > s->vel)
            s->vel = (uint8_t)vel;
        t->seq_active = 1;
        if (sounds) {
            if (t->rskip_idx != idx)
                t->rskip_n = 0;
            t->rskip_idx = (uint8_t)idx;
            if (t->rskip_n < NLANE)
                t->rskip[t->rskip_n++] = (uint8_t)note;
        }
        return;
    }
    if (s->time != ST_NOTE || !s->n || trk_vmode(t) != V_POLY) {
        s->n = 0;                                   /* a fresh step */
        s->flags = 0;
        s->vel = 0;
        step_set_nudge(s, off);
    }
    for (k = 0; k < s->n && s->note[k] != note; k++)
        ;
    if (k == s->n) {
        if (s->n < 4u)
            s->n++;
        s->note[s->n - 1u] = (uint8_t)note;
    }
    s->time = ST_NOTE;
    if (vel > 110)
        s->flags |= SF_ACCENT;
    if (vel > s->vel)
        s->vel = (uint8_t)vel;
    t->seq_active = 1;
    if (sounds) {                                   /* it sounds now: the step must not trigger it again */
        if (t->rskip_idx != idx)
            t->rskip_n = 0;
        t->rskip_idx = (uint8_t)idx;
        if (t->rskip_n < 4u)
            t->rskip[t->rskip_n++] = (uint8_t)note;
    }
    if (!t->rh_n || t->rh_start != idx) {           /* a new hold (one in another step ends) */
        t->rh_n = 0;
        t->rh_start = (uint8_t)idx;
        t->rh_ties = 0;
    }
    for (k = 0; k < t->rh_n && t->rh_note[k] != note; k++)
        ;
    if (k == t->rh_n && t->rh_n < 4u)
        t->rh_note[t->rh_n++] = (uint8_t)note;      /* a chord: held until its last key is up */
}

/* the sequencer enters step idx (before playing it): a recorded note still held ties into it */
static void rec_hold(track_t *t, uint32_t idx, uint32_t len)
{
    step_t *s;
    uint32_t k;
    if (!t->rh_n)
        return;
    if (!(((song.rec & ~step_record_mask) >> trk_index(t)) & 1u) || t->rh_ties + 1u >= len) {
        t->rh_n = 0;                                /* disarmed, or the whole pattern is this note */
        return;
    }
    if (idx == t->rh_start)
        return;                                     /* (recorded ahead into the step now starting) */
    s = &t->step[idx];
    t->rh_bak = *s;
    t->rh_last = (uint8_t)idx;
    t->rh_ties++;
    for (k = 0; k < 4u; k++)
        s->note[k] = 0;
    s->n = 0;
    s->time = ST_TIE;
    s->flags = 0;
    s->vel = 0;
    s->hit = s->acc = 0;
}

/* a key of a recorded note is up: the hold ends with the last one */
static void rec_release(track_t *t, uint32_t note)
{
    uint32_t i, k = 0;
    for (i = 0; i < t->rh_n; i++)
        if (t->rh_note[i] != note)
            t->rh_note[k++] = t->rh_note[i];
    if (k == t->rh_n || (t->rh_n = (uint8_t)k))
        return;                                     /* not one of them, or others still held */
    if (t->rh_ties && t->seq_idx == t->rh_last &&
        t->seq_pos < step_samples(t, div_samples((uint32_t)t->p[P_SDIV]), t->seq_idx) / 2u)
        t->step[t->rh_last] = t->rh_bak;            /* released early in it: not held into this step */
}

/* DEAF: a whole CORAL chord goes into one step. A step has room for four notes, so the chord comes reduced (coral_enc:
 * the root and the bass degree always stay) and in an order that says where its bass sounds (coral_dec); mark goes into
 * the fourth slot of a step of fewer notes. It takes the place of what the step held: a chord played over a chord is the
 * new one, and one chord turning into the next keeps the notes they share */
static __attribute__((noinline)) void rec_chord(track_t *t, const uint8_t *nt, uint32_t n, uint32_t mark, uint32_t vel)
{
    uint32_t len = t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u, idx = t->seq_idx % len, i;
    step_t *s;
    if (t->seq_pos > step_samples(t, div_samples((uint32_t)t->p[P_SDIV]), t->seq_idx) / 2u)
        idx = (idx + 1u) % len;                     /* (the step rec_note takes) */
    s = &t->step[idx];
    s->n = 0;
    if (t->rskip_idx == idx)
        t->rskip_n = 0;
    t->rh_n = 0;
    for (i = 0; i < n; i++)
        rec_note(t, nt[i], vel);
    if (n && n < 4u)
        s->note[3] = (uint8_t)mark;
}

/* a note into armed track t in the count-in's last eighth: kept for step 1 (cin_flush); once each, 4 per track */
static __attribute__((noinline)) void cin_keep(track_t *t, uint32_t note, uint32_t vel)
{
    uint32_t i = trk_index(t), k;
    if (t->p[P_AMODE] || (!loop_early(i) && (cin_left != 1u || cin_pos < click_beat_len() / 2u || !(((song.rec & ~step_record_mask) >> i) & 1u))))
        return;
    for (k = 0; k < cin_n[i] && cin_note[i][k] != note; k++)
        ;
    if (k == cin_n[i]) {
        if (k == 4u)
            return;
        cin_n[i]++;
    }
    cin_note[i][k] = (uint8_t)note;
    cin_vel[i][k] = (uint8_t)vel;
    cin_up[i] &= (uint8_t)~(1u << k);
}

static uint8_t in_norec;                           /* DEAF: a note of a CORAL chord, recorded whole already (rec_chord) */
static void input_on(track_t *t, uint32_t note, uint32_t vel)
{
    last_note = (uint8_t)note;
    if ((cin_left || loop_early(trk_index(t))) && !in_norec)
        cin_keep(t, note, vel);
    if (rec_on(t) && !t->p[P_AMODE] && !in_norec && !loop_past(t))               /* (ARP on: arp_tick records its notes) */
        rec_note(t, note, vel);
    if (t->p[P_AMODE])
        arp_add(t, note);
    else
        trk_note_on(t, note, vel);
}

static int midi_note_held(const track_t *t, uint32_t note);
static int midi_local_held(const track_t *t, uint32_t note);
static void input_off(track_t *t, uint32_t note)
{
    if (midi_note_held(t, note))
        return;
    if (cin_left || loop_early(trk_index(t))) {     /* a kept note let go before step 1: recorded, then let go */
        uint32_t i = trk_index(t), k;
        for (k = 0; k < cin_n[i]; k++)
            if (cin_note[i][k] == note)
                cin_up[i] |= (uint8_t)(1u << k);
    }
    rec_release(t, note);
    arp_remove(t, note);                            /* both: the note may have started in the */
    trk_note_off(t, note);                          /* other mode (ARP switched while held) */
}

/* the effect of key k in the FX layer (PF_N none): the white keys F3 .. G5 the map's (perf_map: the settings,
 * ui_layer.c; by default 1.1.5's ten, FLANGER, PHASER, REV / ECHO THROW), black keys 1..4 the track mutes */
static uint32_t perf_key(uint32_t k)
{
    uint32_t p = key_place(k);
    return !key_black(k) ? (p < PF_KEYS ? perf_map[p] : PF_N) : p < NTRK ? PF_M1 + p : PF_N;
}

/* a key of the FX layer down (FX held) / up: the effect it holds. kb_fx: the one it took (+ 1, 0 none), so a key
 * remapped while held lets go of what it holds; an effect two keys hold ends with the last of them. noinline: out
 * of keyboard_block's loop (the audio ISR) */
static uint8_t kb_fx[27];
static __attribute__((noinline)) void perf_key_press(uint32_t k, int down)
{
    uint32_t e, j;
    if (down) {
        e = perf_key(k);
        kb_fx[k] = (uint8_t)(e + 1u);
        perf_press(e, 1);
        return;
    }
    if (!kb_fx[k])
        return;
    e = kb_fx[k] - 1u;
    kb_fx[k] = 0;
    for (j = 0; j < 27u; j++)
        if (kb_fx[j] == e + 1u)
            return;
    perf_press(e, 0);
}

/* the map changed (ui_layer.c: PRESETS with a key held, EDIT, a settings load): a white key held takes its new
 * effect at once (the old one let go); FX LATCH: a latched effect of the key's becomes the new one */
static __attribute__((noinline)) void perf_key_remap(void)
{
    uint32_t k, e, o;
    perf_remap = 0;
    for (k = 0; k < 27u; k++) {
        if (!kb_fx[k] || key_black(k) || (o = kb_fx[k] - 1u) == (e = perf_key(k)))
            continue;
        if (!perf_latch_on) {
            perf_key_press(k, 0);
            perf_key_press(k, 1);
            continue;
        }
        if (o < PF_N && ((perf_held >> o) & 1u))      /* (a hold begun before FX LATCH went on: let go of it) */
            perf_key_press(k, 0);
        kb_fx[k] = (uint8_t)(e + 1u);
        if (o < PF_N && ((perf_latched >> o) & 1u)) {
            perf_latched &= ~PF_BIT(o);
            if (e < PF_N) {
                perf_latched |= PF_BIT(e);
                perf_ord[e] = ++perf_seq;
            }
        }
    }
}

/* DEAF CHORD mode: CHRD = CORAL runs CoralFlower's chord engine (deaf_chord.c, docs/DEAF-CHORDS.md). The keys are
 * CoralFlower's Top + Lock layout: the white keys are the scale-degree roots, the black keys pick the chord type and
 * held buttons combine (black key 0 is HOLD). deaf_chord_key() resolves what the hands ask for; the notes that
 * start or end are the difference between that chord and what already sounds, sent through input_on / input_off
 * like so many keys. KEY and SCALE follow the track's ROOT and SCALE. */
static deaf_chord_t coral[NTRK];
static uint8_t coral_on[NTRK][DEAF_MAX_NOTES + 2u], coral_n[NTRK];   /* the notes this track's CORAL keys started */
static uint8_t coral_bon[NTRK][2], coral_bn[NTRK];                  /* the bass notes this track's CORAL keys started, on its bass track */
static uint8_t coral_sbass[NTRK];                                    /* a playing step's bass note (+1) on the bass track */
static uint8_t coral_ready, kb_coral[27];                      /* per key: it went down as a CORAL key */
static const uint8_t CORAL_SCALE[16] = {                        /* Felucca SCALE_MASK order -> DEAF_SC_* */
    DEAF_SC_CHROMATIC, DEAF_SC_MAJOR, DEAF_SC_MINOR, DEAF_SC_DORIAN, DEAF_SC_MIXOLYDIAN, DEAF_SC_MAJ_PENT,
    DEAF_SC_MIN_PENT, DEAF_SC_HARM_MINOR, DEAF_SC_PHRYGIAN, DEAF_SC_LYDIAN, DEAF_SC_LOCRIAN, DEAF_SC_MEL_MINOR,
    DEAF_SC_BLUES, DEAF_SC_WHOLE, DEAF_SC_DIM_HW, DEAF_SC_DIM_WH };
/* the name of the chord track ti sounds (main loop), "" when none: "Am7", "C/E" */
static void coral_chord_label(uint32_t ti, char out[16])
{
    deaf_spell_t sp;
    out[0] = 0;
    if (ti >= NTRK || !coral[ti].out.sounding || coral[ti].out.single)
        return;
    deaf_key_spell(coral[ti].cfg.tonic, coral[ti].cfg.scale, &sp);
    deaf_chord_name(coral[ti].out.root_pc, coral[ti].out.mask, coral[ti].out.bass_pc, &sp, out);
}
/* MENU > CHORD (menu_items.c MI_STRUM / MI_BASSOCT): STRUM = the gap between a strum's notes, BASS OCT = the bass
 * note's octave. Saved in two bytes no engine uses (favorites.factory[13][30..31], settings_persist.c); 0 = the
 * defaults of before (40 ms, octave 0), so an old setting reads as it always did */
static const uint8_t CHORD_STRUM_MS[6] = {40, 20, 30, 60, 80, 120};      /* by the stored code (0 = the default) */
static uint32_t chord_strum_ms(void) { return CHORD_STRUM_MS[chord_strum_c < 6u ? chord_strum_c : 0u]; }
static int32_t chord_bass_oct(void)                                      /* stored 0, -1, -2, -3, +1, +2, +3 */
{
    uint32_t c = chord_bassoct_c < 7u ? chord_bassoct_c : 0u;
    return c < 4u ? -(int32_t)c : (int32_t)c - 3;
}
/* MENU > CHORD VOICING: SHELL plays a chord of four or more tones as its root, third and seventh (deafcs_shell), the piano
 * hand under a hip-hop loop: room for the bass and the melody. Triads stay whole. A spare bit of chord_cfg_c */
#define CHORD_SHELL 0x40u
static uint32_t chord_shell(void) { return (chord_cfg_c & CHORD_SHELL) != 0u; }
/* CORAL HOME's two settings (chord_cfg_c): the chord algorithm in CoralFlower's order (Top+Lock, Top, Side+Lock, Side) and
 * the quantize (Off / Basic / Full). 0 stored = Top+Lock, Basic, as CoralFlower starts */
static const uint8_t CORAL_ALGO[4] = {DEAF_ALG_TOP_LOCK, DEAF_ALG_TOP, DEAF_ALG_SIDE_LOCK, DEAF_ALG_SIDE};
static const uint8_t CORAL_QNT[3] = {DEAF_Q_BASIC, DEAF_Q_FULL, DEAF_Q_OFF};
static uint32_t coral_algo_i(void) { return chord_cfg_c & 3u; }                  /* 0..3 */
static uint32_t coral_qnt_ui(void)                                               /* 0 OFF, 1 BASIC, 2 FULL */
{
    uint32_t s = (chord_cfg_c >> 2) & 3u;
    return s == 0u ? 1u : s == 1u ? 2u : 0u;
}
static deaf_chord_cfg_t coral_def;                                                /* CoralFlower's own forms */
static void coral_boot(void)
{
    uint32_t i;
    if (coral_ready)
        return;
    deaf_chord_defaults(&coral_def);
    for (i = 0; i < NTRK; i++)
        deaf_chord_init(&coral[i], &coral_def);
    coral_ready = 1;
}
static void coral_form_get(uint32_t b, deaf_form_t *f)                           /* button b (0..17): the saved form, or CoralFlower's */
{
    uint32_t v = chord_form_c[b % 18u];
    if (b < DEAF_TOP_NBTN)
        *f = coral_def.top[b];
    else
        *f = coral_def.side[b - DEAF_TOP_NBTN];
    if (v & 0x8000u) {
        f->type = (uint8_t)(v & 7u);
        f->add = DEAF_ADDS[((v >> 3) & 31u) % DEAF_NADDS];
        f->inv = (int8_t)(((v >> 8) & 7u) > 4u ? 0 : (int32_t)((v >> 8) & 7u) - 1);
        f->bass = (uint8_t)((v >> 11) & 3u);
    }
}
static void coral_form_put(uint32_t b, const deaf_form_t *f)
{
    int ai = deaf_adds_index(f->add);
    chord_form_c[b % 18u] = (uint16_t)(0x8000u | (f->type & 7u) | (uint32_t)(ai < 0 ? 0 : ai) << 3 |
                                       (uint32_t)(f->inv + 1) << 8 | (uint32_t)(f->bass & 3u) << 11);
}
/* the engine's configuration for track t: the stored algorithm / quantize, its KEY and SCALE, OCT, the edited forms */
static void coral_cfg_of(const track_t *t, deaf_chord_cfg_t *cfg)
{
    uint32_t sc = (uint32_t)clamp(t->p[P_SCALE], 0, 15), i;
    coral_boot();
    *cfg = coral_def;
    cfg->algo = CORAL_ALGO[coral_algo_i()];
    cfg->quantize = CORAL_QNT[((chord_cfg_c >> 2) & 3u) % 3u];
    cfg->tonic = (uint8_t)(((uint32_t)t->p[P_ROOT] % 12u + 12u) % 12u);
    cfg->scale = sc ? CORAL_SCALE[sc] : DEAF_SC_MAJOR;            /* CoralFlower's bottom keys are always in a key: SCL CHR plays MAJOR */
    cfg->octave = (int8_t)clamp(song.octave, -3, 3);
    for (i = 0; i < DEAF_TOP_NBTN; i++)
        if (!deaf_is_off(&coral_def, (int)i))
            coral_form_get(i, &cfg->top[i]);
    for (i = 0; i < DEAF_SIDE_NBTN; i++)
        coral_form_get(DEAF_TOP_NBTN + i, &cfg->side[i]);
}
static int coral_form_same(const deaf_form_t *a, const deaf_form_t *b)
{
    return a->type == b->type && a->add == b->add && a->inv == b->inv && a->bass == b->bass;
}
/* the bass sound of CORAL track ti: another track (CoralFlower has a bass synth beside the chord one); SELECT turns its preset */
static uint32_t coral_bass_trk(uint32_t ti) { return ti ? 0u : 1u; }
static uint32_t coral_sel(void)                                  /* the editor's button, as the algorithm has it (never HOLD) */
{
    uint32_t b = coral_btn_sel, top = coral_algo_i() < 2u, i;
    deaf_chord_cfg_t d = coral_def;
    coral_boot();
    if (top) {
        d = coral_def;
        if (b >= DEAF_TOP_NBTN || deaf_is_off(&d, (int)b))
            for (b = 0, i = 0; i < DEAF_TOP_NBTN; i++)
                if (!deaf_is_off(&d, (int)i)) {
                    b = i;
                    break;
                }
        return b;
    }
    return b >= DEAF_TOP_NBTN && b < DEAF_TOP_NBTN + DEAF_SIDE_NBTN ? b : DEAF_TOP_NBTN;
}
static void coral_sync(track_t *t, uint32_t ti)                  /* KEY / SCALE / OCT / forms of the track into the engine */
{
    deaf_chord_cfg_t cfg;
    uint32_t i, diff;
    coral_cfg_of(t, &cfg);
    diff = cfg.tonic != coral[ti].cfg.tonic || cfg.scale != coral[ti].cfg.scale || cfg.algo != coral[ti].cfg.algo ||
           cfg.quantize != coral[ti].cfg.quantize || cfg.octave != coral[ti].cfg.octave;
    for (i = 0; i < DEAF_TOP_NBTN; i++)
        diff |= !coral_form_same(&cfg.top[i], &coral[ti].cfg.top[i]);
    for (i = 0; i < DEAF_SIDE_NBTN; i++)
        diff |= !coral_form_same(&cfg.side[i], &coral[ti].cfg.side[i]);
    if (diff)
        deaf_chord_config(&coral[ti], &cfg);
}
/* strummed notes wait here until their time (samples), then start: events_block */
#define CORAL_Q 24u
static struct { uint32_t due; uint8_t ti, note, vel, key; } coral_q[CORAL_Q];
static uint8_t coral_qn;
static volatile uint8_t coral_name_req;                          /* a new chord: the track + 1 (ui_draw shows its name) */
#define CORAL_NOREC 0x40u                                        /* with the key: the note's chord is recorded already */
static void coral_start(track_t *t, uint32_t k, uint32_t note, uint32_t vel)
{
    uint32_t mc = trk_midi_ch(trk_index(t));
    in_key = (uint8_t)((k & (CORAL_NOREC - 1u)) + 1u);
    in_norec = (k & CORAL_NOREC) != 0u;
    input_on(t, note, vel);
    in_key = in_norec = 0;
    midi_out_event(0x09u | (0x90u | mc) << 8 | note << 16 | vel << 24);
}
#define CORAL_SEQ 0xFFu                                          /* coral_q key: a note of a playing step (seq_step) */
static void coral_seq_start(track_t *t, uint32_t note, uint32_t vel)
{
    uint32_t i;
    for (i = 0; i < t->seq_n; i++)                               /* only while the step still holds it (not let go) */
        if (t->seq_notes[i] == note) {
            trk_note_on(t, note, vel);
            return;
        }
}
static void coral_q_run(uint32_t n)                              /* a block of n samples passed */
{
    uint32_t i = 0;
    while (i < coral_qn) {
        if (coral_q[i].due <= n) {
            if (coral_q[i].key == CORAL_SEQ)
                coral_seq_start(&trk[coral_q[i].ti % NTRK], coral_q[i].note, coral_q[i].vel);
            else
                coral_start(&trk[coral_q[i].ti % NTRK], coral_q[i].key, coral_q[i].note, coral_q[i].vel);
            coral_q[i] = coral_q[--coral_qn];
        } else {
            coral_q[i].due -= n;
            i++;
        }
    }
}
/* how a step keeps a CORAL chord. Its four notes are the chord's (deaf_cs_reduce: the root stays, the fifth and the doubles
 * go first; the bass degree stays too). The first is the one the bass doubles, and the order of the others, or the
 * fourth slot of a step of three (CS_MARK + code), says how many octaves under it the bass was played. Rising and
 * falling orders are never used: such a step (recorded before, drawn by hand) has its bass under its lowest note */
#define CS_MARK 0x78u
static const uint8_t CS_ORDER[4][3] = {{1, 0, 2}, {0, 2, 1}, {1, 2, 0}, {2, 0, 1}};   /* by the code: 0..3 octaves down */
static __attribute__((noinline)) uint32_t coral_enc(const deaf_chord_out_t *o, uint8_t nt[4], uint8_t *mark)
{
    uint32_t n = (uint32_t)deaf_cs_reduce(o->note, o->n, o->root_pc, nt), i, j, at = 4u, code;
    uint8_t v[4];
    int32_t b;
    *mark = CS_MARK + 1u;
    if (!n || o->bass_pc < 0)
        return n;
    for (i = 0; i < n && at == 4u; i++)
        if (nt[i] % 12u == (uint32_t)o->bass_pc)
            at = i;
    if (at == 4u) {                                              /* the bass degree was cut: back in, for the highest that is
                                                                  * not the root */
        for (j = 0; j < o->n && o->note[j] % 12u != (uint32_t)o->bass_pc; j++)
            ;
        if (j == o->n)
            return n;
        for (at = n - 1u; at && nt[at] % 12u == o->root_pc; at--)
            ;
        nt[at] = o->note[j];
    }
    b = (int32_t)o->root_note - 12;                              /* (deaf_bass_calc, before BASS OCT and its zone) */
    b += (((int32_t)o->bass_pc - (b % 12 + 12) % 12 + 18) % 12) - 6;
    code = (uint32_t)clamp(((int32_t)nt[at] - b) / 12, 0, 3);
    *mark = (uint8_t)(CS_MARK + code);
    v[0] = nt[at];
    for (i = 0, j = 1; i < n; i++)
        if (i != at) {                                           /* the others, low to high */
            uint32_t p = j++;
            for (; p > 1u && v[p - 1u] > nt[i]; p--)
                v[p] = v[p - 1u];
            v[p] = nt[i];
        }
    for (i = 0; i < n; i++)
        nt[i] = !i || n < 4u ? v[i] : v[1u + CS_ORDER[code][i - 1u]];
    return n;
}
/* .. the octaves the bass sounds under note 0 of step s, -1: it does not say */
static __attribute__((noinline)) int32_t coral_dec(const step_t *s)
{
    uint32_t c;
    if (s->n < 4u)
        return s->n && s->note[3] >= CS_MARK && s->note[3] < CS_MARK + 4u ? (int32_t)(s->note[3] - CS_MARK) : -1;
    for (c = 0; c < 4u; c++) {
        const uint8_t *o = CS_ORDER[c];
        uint8_t r[3];
        r[o[0]] = s->note[1]; r[o[1]] = s->note[2]; r[o[2]] = s->note[3];
        if (r[0] < r[1] && r[1] < r[2])
            return (int32_t)c;
    }
    return -1;
}
/* the bass note of a playing step (its notes as they sound: nn, mn of them), the one the keys had */
static __attribute__((noinline)) int32_t coral_step_bass(const step_t *s, const uint8_t *nn, uint32_t mn)
{
    deaf_bass_cfg_t bc;
    uint8_t bn[2];
    int32_t c = coral_dec(s), b = nn[0];
    uint32_t i;
    if (c < 0)
        for (i = 1, c = 1; i < mn; i++)
            b = nn[i] < b ? nn[i] : b;
    b = clamp(b - 12 * c + 12, 0, 127);
    deaf_bass_defaults(&bc);
    bc.oct = (int8_t)chord_bass_oct();
    return deaf_bass_calc(b, b % 12, &bc, bn) ? bn[0] : -1;
}
/* the chord track t sounds now goes into its pattern, or waits for step 1 while the count-in's last eighth runs */
static __attribute__((noinline)) void coral_rec(track_t *t, uint32_t ti, const deaf_chord_out_t *o, uint32_t vel)
{
    uint8_t nt[4], mark;
    uint32_t n = coral_enc(o, nt, &mark), i;
    if (cin_left || loop_early(ti)) {
        cin_n[ti] = cin_up[ti] = 0;
        for (i = 0; i < n; i++)
            cin_keep(t, nt[i], vel);
        cin_mark[ti] = mark;
    } else if (rec_on(t) && !loop_past(t))
        rec_chord(t, nt, n, mark, vel);
}

/* the chord track ti's keys ask for, as VOICING plays it: the closest shell to what sounds, near the root as played */
static __attribute__((noinline)) void coral_voiced(uint32_t ti, deaf_chord_out_t *o)
{
    int8_t tones[12];
    uint8_t sh[4];
    int n, rn;
    *o = coral[ti].out;
    if (!chord_shell() || !o->sounding || o->single || deaf_mask_tones(o->mask, tones) < 4)
        return;
    n = deafcs_shell(o->root_note, o->mask, DEAF_SH_AUTO, coral_on[ti], coral_n[ti], 127, sh, &rn);
    if (n <= 0)
        return;
    o->n = (uint8_t)n;
    memcpy(o->note, sh, (uint32_t)n);
}

/* a CORAL key went down / up: start and end exactly the notes the chord gained and lost. VOIC: +OCT adds the
 * auto-bass (deaf_bass_of, zone E1..G3), STRU / STRD strum the notes that start (deaf_strum_plan, 40 ms apart) */
static void coral_key(uint32_t k, track_t *t, int down)
{
    uint32_t ti = trk_index(t) % NTRK, i, j, mc = trk_midi_ch(ti), vel = kb_vel, voic = (uint32_t)t->p[P_VOIC], kr;
    deaf_chord_out_t co;
    uint8_t now[DEAF_MAX_NOTES + 2u], add[DEAF_MAX_NOTES + 2u], nn = 0, na = 0, bnow[2], nbs = 0;
    coral_boot();
    coral_sync(t, ti);
    if (down && coral_ed_f) {                                    /* the editor: a chord button's key picks it */
        int ix;
        if (deaf_key_role(coral[ti].cfg.algo, (int)k, &ix) == DEAF_ROLE_BUTTON && !deaf_is_off(&coral[ti].cfg, ix))
            coral_btn_sel = (uint8_t)(deafc_is_top(coral[ti].cfg.algo) ? ix : DEAF_TOP_NBTN + ix);
    }
    if (deaf_chord_key(&coral[ti], (int)k, down) && down && coral[ti].out.sounding && !coral[ti].out.single)
    {
        hud_fx_push(HFX_CHORD, 0, (uint32_t)coral[ti].out.root_pc % 12u);     /* DEAF: the RANGE view's radar ping */
        coral_name_req = (uint8_t)(ti + 1u);
    }
    coral_voiced(ti, &co);
    if (co.sounding) {
        for (i = 0; i < co.n && nn < DEAF_MAX_NOTES; i++)
            now[nn++] = co.note[i];
    }
    if (coral[ti].out.sounding && voic == VC_BASS && !coral[ti].out.single) {   /* the bass under the chord: on the bass track */
        deaf_bass_cfg_t bc;
        uint8_t bn[2];
        int q;
        deaf_bass_defaults(&bc);
        bc.oct = (int8_t)chord_bass_oct();
        nbs = (uint8_t)deaf_bass_of(&coral[ti].out, &bc, bn);
        for (q = 0; q < nbs && q < 2; q++)
            bnow[q] = bn[q];
    }
    {   track_t *tb = &trk[coral_bass_trk(ti)];                  /* the bass notes ended / new */
        uint32_t mb = trk_midi_ch(coral_bass_trk(ti));
        for (i = 0; i < coral_bn[ti]; i++) {
            for (j = 0; j < nbs && bnow[j] != coral_bon[ti][i]; j++) {}
            if (j == nbs) {
                input_off(tb, coral_bon[ti][i]);
                midi_out_event(0x08u | (0x80u | mb) << 8 | (uint32_t)coral_bon[ti][i] << 16);
            }
        }
        for (j = 0; j < nbs; j++) {
            for (i = 0; i < coral_bn[ti] && coral_bon[ti][i] != bnow[j]; i++) {}
            if (i == coral_bn[ti])
                coral_start(tb, k, bnow[j], vel);
        }
        for (i = 0; i < nbs; i++)
            coral_bon[ti][i] = bnow[i];
        coral_bn[ti] = nbs;
    }
    for (i = 0; i < coral_n[ti]; i++) {                         /* ended */
        for (j = 0; j < nn && now[j] != coral_on[ti][i]; j++) {}
        if (j == nn) {
            for (j = 0; j < coral_qn && !(coral_q[j].ti == ti && coral_q[j].note == coral_on[ti][i]); j++) {}
            if (j < coral_qn) {                                 /* it never started: just forget it */
                coral_q[j] = coral_q[--coral_qn];
            } else {
                input_off(t, coral_on[ti][i]);
                midi_out_event(0x08u | (0x80u | mc) << 8 | (uint32_t)coral_on[ti][i] << 16);
            }
        }
    }
    for (j = 0; j < nn; j++) {                                  /* the notes that are new */
        for (i = 0; i < coral_n[ti] && coral_on[ti][i] != now[j]; i++) {}
        if (i == coral_n[ti])
            add[na++] = now[j];
    }
    kr = k;
    {   int ix;                                                  /* a button let go while its root is still down: what sounds then is
                                                                  * the hand leaving the chord, not a new one: not recorded */
        uint32_t left = !down && deaf_key_role(coral[ti].cfg.algo, (int)k, &ix) != DEAF_ROLE_ROOT;
        if (na && !t->p[P_AMODE] && (left || !co.single)) {      /* a chord is recorded whole, before its notes start */
            if (!left)
                coral_rec(t, ti, &co, vel);
            kr |= CORAL_NOREC;
        }
    }
    if ((voic == VC_STRUP || voic == VC_STRUD) && na > 1u) {
        deaf_strum_t sp;
        uint32_t gap = deaf_strum_gap(chord_strum_ms(), (uint32_t)FS);
        deaf_strum_plan(&sp, add, (int)na, voic == VC_STRUP ? DEAF_STRUM_UP : DEAF_STRUM_DOWN, 1, 0, gap, 0);
        for (i = 0; i < sp.n; i++) {
            if (sp.at[i] == 0u || coral_qn >= CORAL_Q) {
                coral_start(t, kr, sp.note[i], vel);
            } else {
                coral_q[coral_qn].due = sp.at[i];
                coral_q[coral_qn].ti = (uint8_t)ti;
                coral_q[coral_qn].note = sp.note[i];
                coral_q[coral_qn].vel = (uint8_t)vel;
                coral_q[coral_qn].key = (uint8_t)kr;
                coral_qn++;
            }
        }
    } else {
        for (i = 0; i < na; i++)
            coral_start(t, kr, add[i], vel);
    }
    for (i = 0; i < nn; i++)
        coral_on[ti][i] = now[i];
    coral_n[ti] = nn;
    last_note = nn ? now[0] : last_note;
}

/* key k plays kb_note[k] on track t: its chord (chord.c; the note alone with CHRD OFF). A note another key
 * holds already sounds: it is not started again (nor sent to MIDI OUT); the key keeps its notes */
static void key_on(uint32_t k, track_t *t)
{
    if (t->p[P_CHRD] == CH_CORAL) {                 /* DEAF: CoralFlower's chord engine owns this key */
        kb_chn[k] = 0;
        kb_coral[k] = 1;
        coral_key(k, t, 1);
        return;
    }
    uint32_t n, i, mc = trk_midi_ch(trk_index(t)), vel = kb_vel;
    if (levels_c && levels_c < 9u && drum_track(t)) {   /* DEAF 16 LEVELS: every key is the one lane, softer to the left, harder to the right */
        kb_note[k] = DRUM_LANE_NOTE[levels_c - 1u];
        vel = 10u + k * 117u / 26u;
        if (vel > 127u)
            vel = 127u;
    }
    n = chord_build(t, kb_note[k], kb_chord[k]);
    kb_chn[k] = 0;
    in_key = (uint8_t)(k + 1u);                     /* (the arp keeps the key: arp_add) */
    for (i = 0; i < n; i++) {
        uint32_t x = kb_chord[k][i];
        if (midi_local_held(t, x))
            continue;
        input_on(t, x, vel);
        midi_out_event(0x09u | (0x90u | mc) << 8 | x << 16 | vel << 24);
    }
    in_key = 0;
    kb_chn[k] = (uint8_t)n;
    last_note = kb_note[k];                         /* (step entry, the SAMPLE zone: the key's note) */
}

/* key k is up: the notes it started end, but those another key still holds */
static void key_off(uint32_t k, track_t *t)
{
    if (kb_coral[k]) {                              /* it went down as a CORAL key: the engine ends what it started */
        kb_coral[k] = 0;
        coral_key(k, t, 0);
        return;
    }
    uint32_t n = kb_chn[k], i, mc = trk_midi_ch(trk_index(t));
    kb_chn[k] = 0;
    for (i = 0; i < n; i++) {
        uint32_t x = kb_chord[k][i];
        if (midi_local_held(t, x))
            continue;
        input_off(t, x);
        midi_out_event(0x08u | (0x80u | mc) << 8 | x << 16);
    }
}

#ifdef FM1_INPUT_LAT
/* the press latency stats (bsp/boards/fm1/fm1_input.h fm1_in_stat, console `inp`): from the first scan that saw
 * key k closed to its note-on here, and to the note's first sample leaving the DMA (kb_out_tick:
 * audio.c, the TIMER4 tick at which the block being rendered starts to play) */
static uint32_t kb_out_tick;
static __attribute__((noinline)) void kb_lat(uint32_t k)
{
    uint32_t t0 = fm1_in.note_t0[k], d = fm1_ticks() - t0, o = kb_out_tick - t0;
    fm1_in_stat.kb_n++;
    fm1_in_stat.kb_sum += d;
    fm1_in_stat.dac_sum += o;
    if (d > fm1_in_stat.kb_max)
        fm1_in_stat.kb_max = d;
    if (o > fm1_in_stat.dac_max)
        fm1_in_stat.dac_max = o;
}
#endif

#include "repeat.c"                                /* DEAF: hold a drum key to repeat it (key_on, key_off above) */

static void keyboard_block(void)
{
    uint32_t cur = fm1_in.notes, ch, k;
    uint32_t lay, fx, mute;
    ch = cur ^ kb_prev;                          /* keys also sound while entering steps */
    if (perf_remap)
        perf_key_remap();
    if (!ch)
        return;
    if (kb_boot_hold) {                           /* #137: under the splash; their release is silent too */
        for (k = 0; k < 27u; k++)
            if ((ch & cur) >> k & 1u)
                kb_note[k] = KB_SILENT;
        kb_prev = cur;
        return;
    }
    lay = (fm1_in.buttons & kb_mask) || kb_lock;  /* (#83: kb_lock, a layer locked open with no button held) */
    fx = (fm1_in.buttons & perf_mask) || (kb_lock & 2u);
    mute = song.grid == 2u ? ~0u : song.grid == 3u ? SONG_KEYS : 0u;   /* the keys that never sound here */
    for (k = 0; k < 27u; k++) {
        if (!((ch >> k) & 1u))
            continue;
        if ((cur >> k) & 1u) {                    /* the selected track; the key-up goes to the same one */
            kb_trk[k] = song.sel;
            if (kb_asleep) {                      /* (SCREEN OFF: the wake press is swallowed) */
                kb_note[k] = KB_SILENT;
                continue;
            }
            if (lay) {                            /* a layer's button held (or locked): the key is the layer's */
                kb_note[k] = KB_SILENT;           /* (ui_layer.c), with FX an effect (perform.c) */
                kb_layer |= 1u << k;
                if (fx)
                    perf_key_press(k, 1);
                continue;
            }
            if ((mute >> k) & 1u)                 /* NAME (ui_name.c): every key types, none sounds; SONG: A..D */
                kb_note[k] = KB_SILENT;
            else if (song.grid == 1u)             /* the DRUM grid: a lane key plays its lane, the rest are the UI's */
                kb_note[k] = grid_key_note(k);
            else
                kb_note[k] = (uint8_t)kb_map(&trk[kb_trk[k]], k);
            if (kb_note[k] == KB_SILENT)
                continue;
            if ((rpt_on | rpt_mom) && rpt_takes(&trk[kb_trk[k]])) {   /* DEAF REPEAT: rpt_tick plays it, in this block or in time */
                kb_chn[k] = 0;
                rpt_held |= 1u << k;
                rpt_pend |= 1u << k;
                continue;
            }
            key_on(k, &trk[kb_trk[k]]);
#ifdef FM1_INPUT_LAT
            kb_lat(k);
#endif
        } else {
            if ((kb_layer >> k) & 1u) {
                kb_layer &= ~(1u << k);
                perf_key_press(k, 0);
                continue;
            }
            if (kb_note[k] == KB_SILENT)
                continue;
            rpt_held &= ~(1u << k);
            key_off(k, &trk[kb_trk[k] % NTRK]);
        }
    }
    kb_prev = cur;
}

/* 1.8 AFTERTOUCH: each key's pressure (kt_p, 0..127 by its track's SENS; keytouch.c writes it from the main loop and
 * bumps kt_seq; the host builds: always 0) to its track's AT, the most of the keys playing it, and to MIDI OUT as
 * channel pressure, on a change. A track no key presses stays as MIDI IN left it. noinline: out of the audio ISR's
 * loop, and nothing to do until kt_seq moves */
#define KT_KEYS 20u              /* the keys on the analog rows, F3 .. C5 (the top seven: none) */
static volatile uint8_t kt_p[KT_KEYS], kt_seq;
static uint8_t kt_done, kt_at[NTRK];
static __attribute__((noinline)) void kt_block(void)
{
    uint8_t m[NTRK] = {0};
    uint32_t k, i;
    kt_done = kt_seq;
    for (k = 0; k < KT_KEYS; k++)
        if (kb_chn[k] && kb_trk[k] < NTRK && kt_p[k] > m[kb_trk[k]])
            m[kb_trk[k]] = kt_p[k];
    for (i = 0; i < NTRK; i++)
        if (m[i] != kt_at[i]) {
            kt_at[i] = m[i];
            trk[i].at = m[i];
            midi_out_event(0x0Du | (0xD0u | trk_midi_ch(i)) << 8 | (uint32_t)m[i] << 16);
        }
}

/* -------------------------------------------------------- sequencer --- */
static void seq_start(void)
{
    uint32_t i;
    if (lp_st == 2u)
        loop_stop();                               /* DEAF CHORD LOOP: started over */
    midi_grid_reset();
    motion_begin();
    chain_start();
    for (i = 0; i < NTRK; i++) {                   /* every track from its step 0, together */
        track_t *t = &trk[i];
        t->seq_idx = (uint16_t)(t->p[P_SLEN] - 1);
        t->seq_pos = 0x7FFFFFFF;                   /* step 0 fires on the first block */
        t->rskip_n = 0;
        t->rh_n = 0;
        t->rat_left = 0;
        t->nd_late = t->nd_early = ND_NONE;
        t->nd_fired = 0;
        if (t->p[P_LTRIG] && t->p[P_LSYNC])        /* LFO 2 FREE + SYNC: in time with the bars from PLAY */
            t->lfo_ph = (uint32_t)t->p[P_LPHASE] << 25;
    }
    song.tick = 0;
    beat_pos = 0; beat_n = 0;                      /* the ARP LED's beat from the top too */
    clk_pos = CLK_START;                           /* the metronome's first beat with step 0 */
    song.playing = 1;
    loop_go();                                     /* DEAF CHORD LOOP: a take that waited for this */
    slicer_start();                                /* slicer.c: its step 0 with the sequencer's */
    perf_start();                                  /* perform.c: its 1/16 grid too */
}

static uint32_t coral_bass_trk(uint32_t ti);
static void seq_release(track_t *t)
{
    uint32_t i, ti = trk_index(t) % NTRK;
    if (coral_sbass[ti]) {                          /* DEAF: the step's bass note, on the bass track */
        trk_note_off(&trk[coral_bass_trk(ti)], (uint32_t)coral_sbass[ti] - 1u);
        coral_sbass[ti] = 0;
    }
    for (i = 0; i < t->seq_n; i++)
        trk_note_off(t, t->seq_notes[i]);
    t->seq_n = 0;
    t->seq_hold = 0;
    t->slide_glide = 0;                             /* live MONO / LEG keys must not glide after it */
}

static void seq_stop(void)
{
    uint32_t i;
    if (lp_st)
        loop_stop();                               /* DEAF CHORD LOOP: as far as it got */
    song.playing = 0;
    cin_left = 0;                                  /* (a count-in: cancelled, nothing recorded) */
    cin_flush = 0;
    memset(cin_n, 0, sizeof cin_n);
    memset(cin_mark, 0, sizeof cin_mark);
    if (song.g[G_CLOCK])                           /* external clock: the arp stops with the transport, */
        for (i = 0; i < NPART; i++)                /* its sounding note too (HOLD keeps the latched chord) */
            if (trk[i].arp_note)
                arp_off(&trk[i]);
    for (i = 0; i < NTRK; i++) {
        seq_release(&trk[i]);
        trk[i].rh_n = 0;                           /* a recorded note held over the stop: as far as it got */
        trk[i].rat_left = 0;
        trk[i].nd_late = trk[i].nd_early = ND_NONE;   /* (a nudged step not played yet: not after the stop) */
        trk[i].nd_fired = 0;
    }
    chain_stop();
    motion_end();
}

/* play one step: TIE extends, REST releases, NOTE (re)triggers its notes, then its lane hits (their GM
 * notes, DRUM_LANE_NOTE; an accented hit at 127); a SLIDE on the previous step makes this one legato with a
 * glide (acid style). skip: bit k = note k, bit 8 + l = the hit of lane l already sounds from live
 * recording (not triggered, not released here); SEQ_REP: a RATCH repeat (seq_ratchet).
 * RATCH x2..x4 (core.h step_ratchet): a NOTE step plays all of it again in equal parts of its swung length, each
 * part retriggered with GATE of the part; the chance is rolled once for the whole step (a failed roll: no part),
 * a slide into it glides into the first part only, and it never slides or ties out (its last part ends at its
 * gate). x1, what every older pattern holds, is the step exactly as before. */
/* 1.5.5 (#209): a step's CONDITION (core.h step_cond). a:b plays on loop a of every b of its track: cond_loop counts the
 * passes through the track's LEN, 0 the first (seq_tick: each wrap to step 1 adds one, modulo COND_LOOPS, a multiple
 * of 2, 3 and 4). It starts at 0 on PLAY (and RESTART) and on every SONG section (each section's pattern from its
 * first loop: 4:4 plays on a section's 4th repeat); a pattern loaded or LEN changed while playing keeps counting. Each
 * track counts its own LEN. A step played early by its NUDGE (step 1 at the end of the loop before) is the next
 * loop's. FILL / !FILL: seq_fill, set by the UI while GLO + E4 is held (ui_layer.c). Read where the chance is rolled
 * (seq_play): a step whose condition fails plays as a failed roll (nothing, none of its locks). Every step with no
 * condition (every older pattern) plays as before, its roll untouched */
#define COND_LOOPS 12u
static volatile uint8_t seq_fill;
static const uint8_t COND_A[9] = {1, 2, 1, 2, 3, 1, 2, 3, 4}, COND_B[9] = {2, 2, 3, 3, 3, 4, 4, 4, 4};
static __attribute__((noinline)) int seq_cond_miss(const track_t *t, const step_t *s, uint32_t idx)
{
    uint32_t c = step_cond(s), loop;
    if (c >= COND_FILL)
        return (c == COND_FILL) != (seq_fill != 0u);
    if (!c)
        return 0;
    loop = t->cond_loop + (idx < t->seq_idx);       /* (an early play of step 1: the next loop's) */
    return loop % COND_B[c - 1u] != COND_A[c - 1u] - 1u;
}
/* the step does not play: its condition fails, or its chance's roll */
static int seq_miss(const track_t *t, const step_t *s, uint32_t idx)
{
    if (s->probability >= COND_FIRST)
        return seq_cond_miss(t, s, idx);
    return step_chance(s) < 100u && rng() % 100u >= step_chance(s);
}
#define SEQ_REP (1u << 16)
#define SEQ_ROLLED (1u << 17)   /* seq_tick rolled the chance already (before the step's parameter locks): it passed */
#define SEQ_MISS (1u << 18)     /* .. it failed: nothing plays */
/* the RANGE view's shot per DRUM lane: KICK SNARE CLAP HAT HAT(open) TOM RIM PERC */
static const uint8_t HFX_LANE_KIND[NLANE] = {HFX_KICK, HFX_SNARE, HFX_CLAP, HFX_HAT, HFX_HAT, HFX_PERC, HFX_PERC, HFX_PERC};
/* DEAF HUMANIZE: a velocity a little off, up to 3 x the setting either way (30 at 100 %), 1..127 */
static uint32_t human_vel(uint32_t v)
{
    int32_t d;
    if (!human_c)
        return v;
    d = (int32_t)(rng() % (6u * human_c + 1u)) - (int32_t)(3u * human_c);
    d += (int32_t)v;
    return (uint32_t)(d < 1 ? 1 : d > 127 ? 127 : d);
}
static __attribute__((noinline)) void seq_step(track_t *t, const step_t *s, uint32_t idx, uint32_t period, uint32_t skip)
{
    uint32_t i, j, gate = period * (uint32_t)t->p[P_SGATE] / 128u;
    uint32_t vel = (s->flags & SF_ACCENT) ? 127u : (s->vel ? s->vel : 96u);
    uint32_t slide_in = t->seq_hold && t->seq_n && !(skip & SEQ_REP);
    uint32_t len = t->p[P_SLEN] ? (uint32_t)t->p[P_SLEN] : 1u;
    uint32_t next_tie = seq_steps(t)[(idx + 1u) % len].time == ST_TIE;
    uint32_t hits = step_ratchet(s);
    uint8_t nn[4 + NLANE], vv[4 + NLANE];           /* the notes it plays: its notes, then its hits */
    uint32_t m = 0, sk = 0, sm = 0, mn, mh, rl = 0xFFu;
    /* QNT SEQ: the step's notes (not the lane hits) snap to the scale as they play; never on a drum kit, the slices
     * or another engine that maps the keys itself. SEQ+T (#218): moved by TRN first, as the keys are. seq_notes keeps
     * the notes that sound: their note-offs match */
    const engine_t *e = ENGINES[eng_idx(t->eng_req)];
    uint32_t qseq = t->p[P_QUANT] >= QN_SEQ && !(e->keys && e->keys(t, 0) >= 0);
    int32_t qtrn = qseq && t->p[P_QUANT] == QN_SEQT ? t->p[P_TRANS] : 0;
    if (!(skip & SEQ_REP)) {
        t->rat_left = 0;
        if (t == &trk[0])                           /* DEAF: one step tick for the RANGE view's crosshair */
            hud_fx_push(HFX_STEP, 0, idx & 15u);
        if ((skip & SEQ_MISS) || (!(skip & SEQ_ROLLED) && seq_miss(t, s, idx))) {
            seq_release(t);
            return;
        }
    }
    if (s->time == ST_TIE) {
        if (t->seq_n) {
            t->seq_off = gate + period / 2u;
            t->seq_hold = (s->flags & SF_SLIDE) != 0 || next_tie;   /* chains hold at any GATE / swing */
        }
        return;
    }
    if (s->time == ST_REST || (!s->n && !s->hit)) {
        seq_release(t);
        return;
    }
    if (hits > 1u) {                                /* RATCH: the gate of a part, no slide or tie out */
        gate = step_samples(t, period, idx) / hits * (uint32_t)t->p[P_SGATE] / 128u;
        if (!(skip & SEQ_REP))
            t->rat_left = (uint8_t)(hits - 1u);
    }
    if ((skip & SEQ_REP) && s->hit)
        rl = step_rat_lanes(s);                     /* DEAF: the lanes this RATCH repeats (all but for a recorded REPEAT) */
    for (i = 0; i < s->n && i < 4u && rl == 0xFFu; i++) {
        uint32_t x = s->note[i];
        if (qseq) {                                 /* QNT SEQ: onto the scale now; two notes snapping */
            x = (uint32_t)clamp(scale_snap(t, (int32_t)x + qtrn), 0, 127);   /* together play once */
            for (j = 0; j < m && nn[j] != x; j++)
                ;
            if (j < m)
                continue;
        }
        nn[m] = (uint8_t)x;
        vv[m] = (uint8_t)human_vel(vel);
        sk |= ((skip >> i) & 1u) << m;
        m++;
    }
    mn = m;
    for (i = 0; i < NLANE; i++)
        if (((s->hit & rl) >> i) & 1u) {
            nn[m] = DRUM_LANE_NOTE[i];
            vv[m] = (uint8_t)human_vel((s->acc >> i) & 1u ? 127u : vel);
            sk |= ((skip >> (8u + i)) & 1u) << m;
            m++;
        }
    int32_t sbass = -1;
    mh = m;
    if (t->p[P_CHRD] == CH_CORAL && t->p[P_VOIC] == VC_BASS && mn > 1u && m < 4u + NLANE) {   /* DEAF: a recorded chord, +OCT: its bass */
        if ((sk & ((1u << mn) - 1u)) != (1u << mn) - 1u)        /* (all of it still sounds from the keys: so does its bass) */
            sbass = coral_step_bass(s, nn, mn);                 /* (the bass track plays it, after the release below) */
    }
    t->slide_glide = (uint8_t)slide_in;
    if (!slide_in)
        seq_release(t);
    if (sbass >= 0) {
        uint32_t ti2 = trk_index(t) % NTRK;
        if (coral_sbass[ti2])
            trk_note_off(&trk[coral_bass_trk(ti2)], (uint32_t)coral_sbass[ti2] - 1u);
        trk_note_on(&trk[coral_bass_trk(ti2)], (uint32_t)sbass, vv[0]);
        coral_sbass[ti2] = (uint8_t)(sbass + 1);
    }
    if (!slide_in && mn > 1u && t->p[P_CHRD] == CH_CORAL && (t->p[P_VOIC] == VC_STRUP || t->p[P_VOIC] == VC_STRUD)) {
        deaf_strum_t sp;                                        /* DEAF: a recorded chord strums as the keys do (STRU / STRD) */
        uint32_t gap = deaf_strum_gap(chord_strum_ms(), (uint32_t)FS), ti = trk_index(t) % NTRK;
        uint8_t cn[4];
        for (i = 0; i < mn && i < 4u; i++)
            cn[i] = nn[i];
        deaf_strum_plan(&sp, cn, (int)(mn < 4u ? mn : 4u), t->p[P_VOIC] == VC_STRUP ? DEAF_STRUM_UP : DEAF_STRUM_DOWN, 1, 0, gap, gate);
        for (i = 0; i < sp.n; i++) {
            uint32_t j2;
            for (j2 = 0; j2 < mn && nn[j2] != sp.note[i]; j2++)
                ;
            if (j2 < mn && (sp.at[i] == 0u || coral_qn >= CORAL_Q)) {
                trk_note_on(t, sp.note[i], vv[j2]);
            } else if (j2 < mn) {
                coral_q[coral_qn].due = sp.at[i];
                coral_q[coral_qn].ti = (uint8_t)ti;
                coral_q[coral_qn].note = sp.note[i];
                coral_q[coral_qn].vel = vv[j2];
                coral_q[coral_qn].key = CORAL_SEQ;
                coral_qn++;
            }
        }
        sm = (1u << mn) - 1u;                                   /* (the chord's notes started above: later ones from coral_q) */
    }
    for (i = 0; i < m; i++)
        if (!((sk >> i) & 1u) && !((sm >> i) & 1u)) {
            trk_note_on(t, nn[i], vv[i]);
            if ((i >= mn && i < mh) || (drum_track(t) && i < mh))           /* DEAF: the RANGE view's shots (a lane hit, or any note of a DRUM track) */
                hud_fx_push(HFX_LANE_KIND[drum_lane(nn[i])], vv[i], idx & 15u);
            if (i >= mn && i < mh)
                rpt_seq[trk_index(t) % NTRK] |= (uint8_t)(1u << drum_lane(nn[i]));   /* DEAF REPEAT: played, not twice */
        }
    if (slide_in)                                   /* release what is not held over */
        for (i = 0; i < t->seq_n; i++) {
            for (j = 0; j < m && nn[j] != t->seq_notes[i]; j++)
                ;
            if (j == m)
                trk_note_off(t, t->seq_notes[i]);
        }
    t->seq_n = 0;
    for (i = 0; i < m; i++)
        if (!((sk >> i) & 1u))
            t->seq_notes[t->seq_n++] = nn[i];
    t->seq_off = gate;
    t->seq_hold = hits == 1u && ((s->flags & SF_SLIDE) != 0 || next_tie);   /* next step a TIE: keep the notes to it */
}

/* MENU > CONTROL > STEP PREVIEW (1.2, Discussion #169): the UI asks for a step of a track to sound once (aud_req: step
 * << 8 | track + 1; ui_input.c cursor_move); with the transport stopped it plays here as the sequencer would play it,
 * through the track's sound: its notes or hits, accent, QNT SEQ (not its chance, ratchet repeats or locks), for a 1/16
 * at the track's GATE (seq_tick lets it go, stopped too). A SLIDE or TIE after it does not hold it. Nothing is recorded:
 * the step is only read */
static volatile uint16_t aud_req;
static __attribute__((noinline)) void seq_audition(void)
{
    uint32_t r = aud_req, i = (r & 0xFFu) - 1u, idx = r >> 8;
    track_t *t;
    uint16_t at;
    aud_req = 0;
    if (song.playing || cin_left || i >= NTRK || idx >= NSTEP)
        return;
    t = &trk[i];
    at = t->seq_idx;
    t->seq_idx = (uint16_t)idx;
    seq_step(t, &t->step[idx], idx, div_samples(2), SEQ_ROLLED);
    t->seq_idx = at;
    t->seq_hold = 0;
    t->rat_left = 0;
}

/* RATCH: the next part of the playing step once the sequencer is that far into it (seq_step played the first).
 * The step is read again: an edit to fewer parts (or another source in a song) ends the repeats */
static __attribute__((noinline)) void seq_ratchet(track_t *t, uint32_t period)
{
    const step_t *s = &seq_steps(t)[t->seq_idx];
    uint32_t hits = step_ratchet(s);
    if (t->rat_left >= hits) {
        t->rat_left = 0;
        return;
    }
    if (t->seq_pos < (hits - t->rat_left) * (step_samples(t, period, t->seq_idx) / hits))
        return;
    t->rat_left--;
    seq_step(t, s, t->seq_idx, period, SEQ_REP);
}

/* the nudge of step s in 1/NUDGE_DIV of the step (NUDGE, core.h) when it plays off its start: the track's QUANTIZE OFF,
 * a NOTE step that plays something, x1 (a ratcheted step's parts divide the step: on its start); else 0 */
static int32_t seq_nudge(const track_t *t, const step_t *s)
{
    if (t->p[P_SQNT] || s->time != ST_NOTE || (!s->n && !s->hit) || step_ratchet(s) != 1u)
        return 0;
    return step_nudge(s);
}

/* 1.5.6 (#213): the matrix's TIME on step idx: how late it plays (samples, 0: on time). A NOTE step that plays
 * something, x1 (a ratcheted step's parts divide the step, as NUDGE); its VEL and first note are the sources' VEL
 * and KEY (mod.c mod_time). Not inlined: once a step, off the audio ISR's loop */
static __attribute__((noinline)) uint32_t seq_time(track_t *t, uint32_t idx, uint32_t period)
{
    const step_t *s = &seq_steps(t)[idx];
    uint32_t vel = (s->flags & SF_ACCENT) ? 127u : (s->vel ? s->vel : 96u);
    if (s->time != ST_NOTE || (!s->n && !s->hit) || step_ratchet(s) != 1u)
        return 0;
    vel = mod_time(t, s->n ? s->note[0] : DRUM_LANE_NOTE[__builtin_ctz(s->hit) & (NLANE - 1u)], vel, period);
    if (human_c)                                    /* DEAF HUMANIZE: late by up to 1/8 of a step at 100 %, never early: the step's own time stays the beat */
        vel += rng() % (period * human_c / 80u + 1u);
    return vel;
}

/* the automation a track plays: its slot's while a song plays (song_chain.c lanes; 0: a silent lane, none) */
static const motion_store_t *chain_motion(const track_t *t)
{
    uint32_t s = chain.lane[trk_index(t)];
    return !chain.running ? &motion : s < 4u ? &chain.source[s].motion : 0;
}

/* step idx plays: its chance (the one roll, as seq_step made it: a step that does not play applies no lock), the
 * automation and the locks before the notes (so a note-on reads them: eng_drum's KIT, ..), the notes live recording
 * already sounds left out (rskip), then its notes. On its start, or (NUDGE) at its start + its nudge */
static __attribute__((noinline)) void seq_play(track_t *t, uint32_t idx, uint32_t period)
{
    const step_t *s = &seq_steps(t)[idx];
    const motion_store_t *m = chain_motion(t);
    uint32_t skip = SEQ_ROLLED, i, k;
    if (seq_miss(t, s, idx))
        skip = SEQ_MISS;
    if (m)
        motion_step(t, idx, m, skip == SEQ_ROLLED);
    if (t->rskip_n && t->rskip_idx == idx) {
        for (k = 0; k < t->rskip_n; k++) {
            for (i = 0; i < s->n; i++)
                if (s->note[i] == t->rskip[k])
                    skip |= 1u << i;
            for (i = 0; i < NLANE; i++)
                if (((s->hit >> i) & 1u) && DRUM_LANE_NOTE[i] == t->rskip[k])
                    skip |= 1u << (8u + i);
        }
        t->rskip_n = 0;
    }
    seq_step(t, s, idx, period, skip);
}

/* QUANTIZE ON: step seq_idx plays on its start, or (1.5.6, #213) late by the matrix's TIME (not inlined, as seq_play) */
static __attribute__((noinline)) void seq_play_on(track_t *t, uint32_t period)
{
    uint32_t h = seq_time(t, t->seq_idx, period);
    if (h)
        t->nd_late = h + 1u;
    else
        seq_play(t, t->seq_idx, period);
}

/* NUDGE (1.2, #162; QUANTIZE OFF): a step plays at its start + nudge x DIV / 16. When a step starts its own late play
 * (nd_late) and the next step's early one (nd_early: that much before the end of this one) are latched; an early
 * play marks the step (nd_fired), whose start then plays nothing. A late play falls before the next start (at most
 * 7/16 of the step, the shortest swung step is 0.6 of it); an early one never before the late one of the step before.
 * Not across the end of a song row's pattern (the next row's pattern is not there yet): such a step plays on its
 * start. QUANTIZE ON (the default), or every nudge 0 (every older pattern): each step plays on its start, as before.
 * seq_nd_due: before step seq_idx's end is checked, the latched plays due by now (seq_pos): this step's late one, then
 * the next step's early one (not inlined: off the audio ISR's loop, and only called with one latched) */
static __attribute__((noinline)) void seq_nd_due(track_t *t, uint32_t period, uint32_t len, uint32_t cur_len, uint32_t n)
{
    if (t->nd_late != ND_NONE && (t->seq_pos >= t->nd_late - 1u || t->seq_pos >= cur_len)) {
        t->nd_late = ND_NONE;                       /* (also when a shorter DIV / LEN left it past the end) */
        seq_play(t, t->seq_idx, period);
    }
    if (t->nd_early != ND_NONE && t->seq_pos >= t->nd_early - 1u && t->seq_pos != 0x7FFFFFFFu + n) {
        uint32_t nx = (t->seq_idx + 1u) % len;
        t->nd_early = ND_NONE;
        t->nd_fired = (uint8_t)(nx + 1u);
        seq_play(t, nx, period);
    }
}

/* NUDGE: step seq_idx has started: it plays now (or played early: nd_fired), or its late play is latched; and the
 * next step's early play (not inlined, as seq_nd_due) */
static __attribute__((noinline)) void seq_nd_start(track_t *t, uint32_t period, uint32_t len)
{
    uint32_t nx = (t->seq_idx + 1u) % len;
    int32_t d;
    t->nd_early = ND_NONE;
    if (t->nd_fired == t->seq_idx + 1u) {
        ;                                           /* (it played early) */
    } else {                                        /* late by its NUDGE and (1.5.6) the matrix's TIME */
        uint32_t h = seq_time(t, t->seq_idx, period);
        d = seq_nudge(t, &seq_steps(t)[t->seq_idx]);
        if (d > 0 || h)
            t->nd_late = (uint32_t)(d > 0 ? d : 0) * period / NUDGE_DIV + h + 1u;
        else
            seq_play(t, t->seq_idx, period);
    }
    t->nd_fired = 0;
    if ((!chain.running || nx) && (d = seq_nudge(t, &seq_steps(t)[nx])) < 0) {
        uint32_t at = step_samples(t, period, t->seq_idx), back = (uint32_t)-d * period / NUDGE_DIV;
        at = (at > back ? at - back : 0u) + 1u;
        t->nd_early = at < t->nd_late ? t->nd_late : at;   /* (never before this step's own late play) */
    }
}

static void cin_begin(void);
#include "loop.c"                                   /* DEAF CHORD LOOP */

/* step seq_idx starts (seq_tick; top: PLAY's or a SONG section's first): a loop's first counts it (seq_cond_miss), a
 * recorded note held ties into it (not inlined: once a step, off the audio ISR's loop) */
static __attribute__((noinline)) void seq_enter(track_t *t, uint32_t top, uint32_t len)
{
    if (!t->seq_idx)
        t->cond_loop = (uint8_t)(top || t->cond_loop + 1u >= COND_LOOPS ? 0u : t->cond_loop + 1u);
    if (lp_st == LP_REC && !t->seq_idx && t == &trk[lp_trk])
        loop_enter(t);                             /* DEAF CHORD LOOP: its first step, or it wraps */
    rec_hold(t, t->seq_idx, len);
}

static void seq_tick(track_t *t, uint32_t n)
{
    uint32_t period, len, top;
    if (song.g[G_CLOCK])
        n = midi_grid_advance(&midi_seq_grid[trk_index(t)], n, (uint32_t)t->p[P_SDIV]);
    if (t->seq_n && !t->seq_hold) {
        if (t->seq_off <= n)
            seq_release(t);
        else
            t->seq_off -= n;
    }
    if (!song.playing)
        return;
    period = div_samples((uint32_t)t->p[P_SDIV]);
    len = (uint32_t)t->p[P_SLEN];
    len = len ? len : 1u;
    t->seq_pos += n;
    for (;;) {
        uint32_t cur_len = step_samples(t, period, t->seq_idx);
        if (t->nd_late | t->nd_early)
            seq_nd_due(t, period, len, cur_len, n);
        if (t->seq_pos < cur_len && t->seq_pos != 0x7FFFFFFFu + n)
            break;
        top = t->seq_pos >= 0x7FFFFFFFu;            /* (PLAY, a SONG section: its first step) */
        t->seq_pos = top ? (chain.running ? chain.carry : 0u) : t->seq_pos - cur_len;
        t->seq_idx = (uint16_t)((t->seq_idx + 1u) % len);
        seq_enter(t, top, len);
        if (t->p[P_SQNT] && !t->nd_fired)
            seq_play_on(t, period);                 /* QUANTIZE ON: every step on its start, as before 1.2 */
        else
            seq_nd_start(t, period, len);
    }
    if (t->rat_left)
        seq_ratchet(t, period);
}

/* MIDI in: the track a channel plays (0..15): G_ROUTE CH1-4 (0) channels 1..4 their parts (5..16 never get
 * here: midi_event drops them), SEL (1) every channel the selected track; CH5-8 .. CH13-16 (2..4) as CH1-4 on
 * their four channels (midi_base); TRACK (5, 1.5.5) the first track set to the channel, else the first set to OMNI, else
 * none (dropped as a channel outside a block) */
static uint8_t midi_route;                 /* the G_ROUTE events_block last saw (a change to a block: midi_route_block;
                                            * MIDI_ROUTE_AGAIN: TRACK's channels changed, the same again) */
#define MIDI_ROUTE_AGAIN 0xFFu
static int32_t midi_slot(uint32_t ch)      /* the track channel ch plays, -1 none (and with SEL) */
{
    int32_t b = midi_base(), omni = -1;
    uint32_t i;
    if (b != -2)
        return b >= 0 && ch - (uint32_t)b < NPART ? (int32_t)(ch - (uint32_t)b) : -1;
    for (i = 0; i < NPART; i++) {
        uint32_t c = mch_get(i);
        if (c == ch)
            return (int32_t)i;
        if (c == MCH_OMNI && omni < 0)
            omni = (int32_t)i;
    }
    return omni;
}
static int midi_in_block(uint32_t ch) { return midi_slot(ch) >= 0; }   /* ch is heard by a track (never with SEL) */
static track_t *midi_track(uint32_t ch)
{
    int32_t k = midi_slot(ch);
    return k >= 0 ? &trk[k] : TSEL;
}

#include "midi_control.c"
#include "midi_clock.c"

/* the count-in: its first beat now (accented) */
static __attribute__((noinline)) void cin_begin(void)
{
    cin_total = cin_left = (uint8_t)(4u * cin_bars);
    cin_pos = 0;
    memset(cin_n, 0, sizeof cin_n);
    memset(cin_mark, 0, sizeof cin_mark);
    click_req = 2;
}
/* n samples on: a beat ends; the last one starts the sequencer (in this block, before seq_tick: step 0 with it) */
static __attribute__((noinline)) void cin_block(uint32_t n)
{
    uint32_t b = click_beat_len();
    cin_pos += n;
    if (cin_pos < b)
        return;
    cin_pos -= b;
    cin_pos = cin_pos < b ? cin_pos : 0u;
    if (--cin_left) {
        click_req = (uint8_t)((cin_total - cin_left) % 4u ? 1u : 2u);
        return;
    }
    seq_start();
    cin_flush = 1;
}
/* the count-in's kept notes onto step 1, which has just started (events_block, after seq_tick): as if played now */
static __attribute__((noinline)) void cin_record(void)
{
    uint32_t i, k;
    cin_flush = 0;
    for (i = 0; i < NTRK; i++) {
        track_t *t = &trk[i];
        if (rec_on(t)) {
            if (cin_mark[i] && cin_n[i])
                rec_chord(t, cin_note[i], cin_n[i], cin_mark[i], cin_vel[i][0]);
            for (k = 0; k < cin_n[i]; k++) {
                if (!cin_mark[i])
                    rec_note(t, cin_note[i][k], cin_vel[i][k]);
                if ((cin_up[i] >> k) & 1u)
                    rec_release(t, cin_note[i][k]);
            }
        }
        cin_n[i] = cin_mark[i] = 0;
    }
}
/* the metronome's beat: adv samples on while the transport runs (click.c sounds it in this block) */
static void click_tick(uint32_t adv)
{
    if (song.g[G_CLOCK]) adv = midi_grid_advance(&midi_click_grid, adv, 2u);
    uint32_t p = div_samples(2), beat = 0;
    if (clk_pos == CLK_START) {
        clk_pos = 0;
        clk_step = 0;
        beat = 2;
    } else {
        clk_pos += adv;
        while (clk_pos >= p) {                      /* (as seq_tick: the remainder kept) */
            clk_pos -= p;
            clk_step = (clk_step + 1u) & 15u;
            if (!(clk_step & 3u))
                beat = clk_step ? 1u : 2u;
        }
    }
    if (beat && click_wanted())
        click_req = (uint8_t)beat;
}
/* the beat of the bar the click is on (0..3: 0 the accented first), -1 stopped: the count-in's, else the playing
 * transport's (clk_step, internal or external clock). It moves in the block a beat clicks in (the header's metronome,
 * ui_draw.c, swings on it; CLICK OFF it moves all the same) */
static int32_t click_beat_now(void)
{
    if (cin_left)
        return (int32_t)((uint32_t)(cin_total - cin_left) % 4u);
    if (!song.playing)
        return -1;
    return clk_pos == CLK_START ? 0 : (int32_t)(clk_step >> 2);
}

/* everything that happens between two rendered blocks */
static void events_block(uint32_t n)
{
    uint32_t i, pr, seq_n = n;
    if (coral_qn)
        coral_q_run(n);                             /* DEAF: strummed CORAL notes that are due */
    uint32_t clock_mode = (uint32_t)song.g[G_CLOCK];
    if (midi_clock.mode != clock_mode) {
        seq_stop();
        memset(&midi_clock, 0, sizeof midi_clock);
        midi_clock.mode = (uint8_t)clock_mode;
        midi_beat_samples = 0;
    }
    if (cin_left && !clock_mode)
        cin_block(n);
    if (transport_req == 1u) {
        if (clock_mode)
            midi_clock_transport(0xFAu, fm1_ms);
        else if (cin_left)
            ;                                       /* counting in already (the UI's PLAY stops it: seq_counting) */
        else if (cin_bars && (song.rec & ~step_record_mask) && !song.playing && !chain.armed)
            cin_begin();                            /* recording from stop: the count-in first */
        else
            seq_start();
        transport_req = 0;
    } else if (transport_req == 2u) {
        seq_stop();
        transport_req = 0;
    } else if (transport_req == 3u) {                 /* GLO + PLAY: from the top without stopping (INT clock) */
        if (!clock_mode) {
            seq_stop();
            seq_start();
        }
        transport_req = 0;
    }
    if (lp_req)
        loop_ask();                                   /* DEAF CHORD LOOP: REC on HOME */
    if (midi_route != (uint8_t)song.g[G_ROUTE]) {     /* ROUT changed: a block lets go of the other channels */
        midi_route = (uint8_t)song.g[G_ROUTE];
        if (midi_route != ROUTE_SEL)
            midi_route_block();
    }
    pr = panic_req;
    panic_req = 0;
    if (midi_in_overflow) {                            /* a lost note-off must never leave a held note */
        mi_r = mi_w;
        memset(midi_sel_on, 0, sizeof midi_sel_on);
        memset(midi_ch, 0, sizeof midi_ch);
        memset(midi_owners, 0, sizeof midi_owners);
        memset(mchord, 0, sizeof mchord);
        midi_hint = 0;
        for (i = 0; i < NTRK; i++) {
            trk[i].rh_n = trk[i].rskip_n = 0;
            trk[i].seq_n = trk[i].seq_hold = trk[i].slide_glide = trk[i].rat_left = 0;
        }
        pr |= (1u << NTRK) - 1u;
        RING_PUBLISH();
        midi_in_overflow = 0;
    }
    for (i = 0; i < NTRK; i++) {
        track_t *t = &trk[i];
        if ((pr >> i) & 1u) {
            midi_forget_track(i);
            trk_all_off(t);
            t->nheld = 0;
            t->arp_phys = 0;
            arp_forget(t);
        }
        engine_block(t);                              /* engine switch: fade, then switch (voice.c) */
        /* ARP turned off, or HOLD released with no key down: drop the latched chord */
        if ((t->armp && !t->p[P_AMODE]) || (t->aholdp && !t->p[P_AHOLD] && !t->arp_phys)) {
            t->nheld = 0;
            if (!t->p[P_AMODE])
                t->arp_phys = 0;
            if (t->arp_note)
                arp_silence(t);
        }
        t->armp = t->p[P_AMODE];
        t->aholdp = t->p[P_AHOLD];
    }
    keyboard_block();
    if (kt_seq != kt_done)
        kt_block();
    while (mi_r != mi_w) {                            /* USB-MIDI (and TRS) in */
        uint32_t at = mi_r % MQ, pkt = midi_in_q[at], status = (pkt >> 8) & 0xFFu;
        uint32_t st = status & 0xF0u, ch = status & 0x0Fu;
        uint32_t d1 = (pkt >> 16) & 0x7Fu, d2 = (pkt >> 24) & 0x7Fu;
        uint32_t source = midi_in_source[at] ? midi_in_source[at] : 1u, ms = midi_in_ms[at];
        mi_r++;
        if (status >= 0xF8u) {
            if (clock_mode == source) {
                if (status == 0xF8u)
                    midi_clock_pulse(ms);
                else
                    midi_clock_transport(status, ms);
            }
        } else
            midi_event(st, ch, d1, d2);
    }
    if (clock_mode) {
        seq_n = 0;
        if (song.playing) {
            uint32_t last = midi_clock.have_pulse ? midi_clock.last_ms : midi_clock.start_ms;
            if (fm1_ms - last > 500u) {
                seq_stop();                         /* cable loss must not leave a running held note */
                midi_clock.tempo_valid = 0;
                clock_lost = (uint8_t)clock_mode;
            } else
                seq_n = midi_clock_advance(fm1_ms);
        }
    }
    if (aud_req)
        seq_audition();                               /* (STEP PREVIEW: a step sounds, stopped) */
    chain_tick(clock_mode && chain.running ? midi_seq_preview(&trk[chain.clk], seq_n) : seq_n);
    if (lp_st == LP_WAIT && song.playing)
        loop_bar_wait(seq_n);
    for (i = 0; i < NTRK; i++)
        seq_tick(&trk[i], seq_n);
    if (cin_flush)
        cin_record();
    if (song.playing)
        click_tick(seq_n);
    rpt_tick(n);
    for (i = 0; i < NPART; i++) {
        uint32_t arp_n = clock_mode ? midi_grid_advance(&midi_arp_grid[i], seq_n, (uint32_t)trk[i].p[P_ARATE]) : n;
        arp_step(&trk[i], arp_n, clock_mode && song.playing ? arp_n : n);
    }
    beat_pos += clock_mode ? midi_grid_advance(&midi_beat_grid, seq_n, 0u) : n; /* ARP LED beat */
    if (beat_pos >= beat_samples()) {
        beat_pos -= beat_samples();
        beat_pos = beat_pos < beat_samples() ? beat_pos : 0u;
        beat_n = (beat_n + 1u) & 3u;
    }
    if (song.playing)
        song.tick++;
}
