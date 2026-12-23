/* DEAF REPEAT: hold a drum key and it plays again and again in time, as NOTE REPEAT does on an MPC (part of seq.c, before
 * keyboard_block). On a DRUM track: ARP held with a drum key, or a tap of ARP to keep it on (ui_input.c); a knob turned
 * meanwhile picks the rate. Nothing here is saved.
 * The hits fall on the bar's grid (the metronome's: clk_step, clk_pos; the count-in's; stopped, from the first key), the
 * straight rates swung as the track's steps are. A key that goes down in the first quarter of a grid slot plays at once, a
 * later one waits for the next slot; a tap let go before it still plays once.
 * Recording: a rate finer than the track's DIV becomes the step's RATCH for this lane alone (core.h step_rat_lanes), so
 * 1/32 hats go into a 1/16 pattern and the kick on the same step stays single; the others are recorded as played */
#define RPT_NRATE 8u
static const uint8_t RPT_BAR[RPT_NRATE] = {4, 8, 12, 16, 24, 32, 48, 64};   /* hits a bar: 1/4 1/8 8T 1/16 16T 1/32 32T 1/64 */
static volatile uint8_t rpt_on, rpt_mom;            /* kept on by a tap; ARP is down on a DRUM track (both from the UI) */
static volatile uint8_t rpt_rate = 3;               /* RPT_BAR's place */
static volatile uint32_t rpt_held;                  /* bit per key: it repeats */
static uint32_t rpt_pend, rpt_free, rpt_last = ~0u;   /* keys still to play their first; the stopped clock; the slot played */
static uint8_t rpt_was, rpt_rate_was;
static uint8_t rpt_seq[NTRK], rpt_seq1[NTRK];       /* the lanes the sequencer played in this block, in the one before */

static int rpt_takes(const track_t *t)
{
    return drum_track(t) && !t->p[P_AMODE] && t->p[P_CHRD] != CH_CORAL;
}

/* the live hit of a repeat into the pattern: n hits a bar */
static __attribute__((noinline)) void rpt_rec(track_t *t, uint32_t note, uint32_t n)
{
    uint32_t d = (uint32_t)t->p[P_SDIV] % 10u, su = d < 6u ? 48u / DIV_DEN[d] : 48u << (d - 5u), r = 192u / n;
    uint32_t h = su % r ? 1u : su / r, l = drum_lane(note), len, cur, j, idx, m;
    step_t *s;
    if (h < 2u) {
        rec_note(t, note, kb_vel);
        return;
    }
    len = t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u;
    cur = step_samples(t, div_samples((uint32_t)t->p[P_SDIV]), t->seq_idx);
    j = t->seq_pos >= cur ? h : (t->seq_pos * h + cur / 2u) / cur;
    if (j && j < h)
        return;                                     /* inside the step: the ratchet its first hit set plays it */
    idx = (t->seq_idx + (j ? 1u : 0u)) % len;
    rec_note(t, note, kb_vel);
    s = &t->step[idx];
    if (note != DRUM_LANE_NOTE[l] || s->n > 1u)
        return;
    m = step_ratchet(s) > 1u ? step_rat_lanes(s) : 0u;
    step_set_ratchet(s, h);
    step_rat_set(s, m | 1u << l);
}

static __attribute__((noinline)) void rpt_fire(uint32_t k, uint32_t n)
{
    track_t *t = &trk[kb_trk[k] % NTRK];
    uint32_t note = kb_note[k], l = drum_lane(note), ti = trk_index(t);
    if (note == KB_SILENT || !rpt_takes(t))
        return;
    if (kb_chn[k])
        key_off(k, t);
    if (note != DRUM_LANE_NOTE[l] || !(((uint32_t)(rpt_seq[ti] | rpt_seq1[ti]) >> l) & 1u)) {   /* (the pattern has just played it) */
        in_norec = 1;
        key_on(k, t);
        in_norec = 0;
    }
    if (cin_left)
        cin_keep(t, note, kb_vel);
    if (rec_on(t))
        rpt_rec(t, note, n);
    if (!((rpt_held >> k) & 1u))
        key_off(k, t);
}

/* where the bar is, in samples of a straight bar: the swung steps of track t pulled straight (not for a triplet rate) */
static uint32_t rpt_straight(const track_t *t, uint32_t pos)
{
    uint32_t d = (uint32_t)t->p[P_SDIV], q, a, x;
    if (d < 1u || d > 3u || !track_swing(t))
        return pos;
    q = div_samples(d);
    a = swing_step_len(t, q, 0);
    x = pos % (2u * q);
    return pos - x + (x < a ? x * q / a : q + (x - a) * q / (2u * q - a));
}

/* each block, after the sequencer and the metronome moved n samples on */
static __attribute__((noinline)) void rpt_tick(uint32_t n)
{
    uint32_t act = rpt_on | rpt_mom, rate = rpt_rate % RPT_NRATE, hits = RPT_BAR[rate], p = div_samples(2);
    uint32_t bar = 16u * p, pos, at, slot, k, fire = 0;
    if (act && !rpt_was)                            /* it goes on with a drum key down: that one repeats from here */
        for (k = 0; k < 27u; k++)
            if ((kb_prev >> k) & 1u && !((kb_layer >> k) & 1u) && kb_chn[k] && !kb_coral[k] && rpt_takes(&trk[kb_trk[k] % NTRK]))
                rpt_held |= 1u << k;
    rpt_was = (uint8_t)act;
    if (!act)
        rpt_held = rpt_pend = 0;                    /* (a key still down ends as any other) */
    if (!(rpt_held | rpt_pend)) {
        rpt_last = ~0u;
        rpt_free = 0;
    } else {
        if (cin_left)
            pos = ((uint32_t)(cin_total - cin_left) & 3u) * click_beat_len() + cin_pos;
        else if (song.playing && clk_pos != CLK_START)
            pos = clk_step * p + clk_pos;
        else {
            pos = rpt_free;
            rpt_free = (rpt_free + n) % bar;
        }
        if (!(hits & (hits - 1u)))
            pos = rpt_straight(&trk[kb_trk[__builtin_ctz(rpt_held | rpt_pend)] % NTRK], pos);
        at = pos * hits;
        slot = at / bar;
        if (rpt_last != ~0u && rate == rpt_rate_was && slot != rpt_last)
            fire = rpt_held | rpt_pend;
        else if ((at - slot * bar) * 4u < bar)
            fire = rpt_pend;
        rpt_last = slot;
        rpt_pend &= ~fire;
        for (k = 0; fire; k++, fire >>= 1)
            if (fire & 1u)
                rpt_fire(k, hits);
    }
    rpt_rate_was = (uint8_t)rate;
    for (k = 0; k < NTRK; k++) {
        rpt_seq1[k] = rpt_seq[k];
        rpt_seq[k] = 0;
    }
}
