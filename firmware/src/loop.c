/* DEAF CHORD LOOP: REC on a chord track's HOME records a loop from nothing, as a looper pedal does (part of seq.c, before
 * seq_enter; the button and the words: ui_input.c loop_tap, loop_poll).
 * REC stopped: a count-in (COUNT-IN's bars, at least one), then the take; REC while playing: from the next bar; on an
 * external clock that is stopped: from its Start. The take starts on an empty pattern of the most whole bars the track's DIV
 * has room for (64 steps, at most 8 bars). REC again closes it on the nearest bar: a tap before the bar records on up to it,
 * a tap after it drops what came since and the loop goes on as if it had wrapped there. A full pattern closes itself, STOP
 * closes it too. Then the track is disarmed and the loop plays. Nothing played: the UI puts the old pattern back. */
#define LP_BARS 8u
enum { LP_OFF, LP_WAIT, LP_REC };
enum { LPQ_START = 1, LPQ_CLOSE, LPQ_CANCEL };
#define LPE_START 1u                                /* what happened, for the UI (bits) */
#define LPE_DONE 2u
#define LPE_EMPTY 4u
#define LPE_CANCEL 8u
static volatile uint8_t lp_req, lp_trk, lp_ev, lp_bars;   /* lp_bars: the finished loop's */
static uint8_t lp_fresh;                            /* its first step has not started yet */

static int loop_early(uint32_t ti)                 /* the half beat before the bar it waits for */
{
    return lp_st == LP_WAIT && ti == lp_trk && song.playing && clk_pos != CLK_START && clk_step >= 14u;
}
static int loop_past(const track_t *t)
{
    return lp_st == LP_REC && t == &trk[lp_trk] && t->seq_idx + 1u >= (uint32_t)t->p[P_SLEN] && t->step[0].n &&
           t->seq_pos < 0x7FFFFFFFu && t->seq_pos > step_samples(t, div_samples((uint32_t)t->p[P_SDIV]), t->seq_idx) / 2u;
}

static uint32_t loop_bar(const track_t *t)          /* steps in a bar at the track's DIV, 0: a step is longer than a bar */
{
    uint32_t d = (uint32_t)t->p[P_SDIV];
    return d < 6u ? 4u * DIV_DEN[d] : d < 8u ? 8u >> (d - 4u) : 0u;
}
static uint32_t loop_max(uint32_t sp)               /* the bars there is room for: 1 2 4 8 */
{
    uint32_t b = LP_BARS;
    while (b * sp > NSTEP)
        b >>= 1;
    return b;
}
static void loop_wipe(track_t *t, uint32_t from)
{
    for (; from < NSTEP; from++) {
        memset(&t->step[from], 0, sizeof t->step[from]);
        t->step[from].time = ST_REST;
    }
}
/* the take ends: disarmed, LEN bars */
static __attribute__((noinline)) void loop_done(track_t *t, uint32_t bars)
{
    uint32_t len = bars * loop_bar(t), i, any = 0;
    lp_st = LP_OFF;
    song.rec &= (uint8_t)~(1u << lp_trk);
    t->rh_n = 0;
    if (len && len <= NSTEP) {
        t->p[P_SLEN] = (int16_t)len;
        loop_wipe(t, len);
    }
    for (i = 0; i < NSTEP; i++)
        any |= t->step[i].n | t->step[i].hit;
    lp_bars = (uint8_t)bars;
    lp_ev |= any ? LPE_DONE : LPE_EMPTY;
}
/* the take starts: with the next step the track plays, its first */
static __attribute__((noinline)) void loop_start(track_t *t)
{
    uint32_t sp = loop_bar(t);
    if (chain.running) {
        lp_st = LP_OFF;
        song.rec &= (uint8_t)~(1u << lp_trk);
        lp_ev |= LPE_CANCEL;
        return;
    }
    if (!sp) {                                      /* DIV 2BAR, 4BAR: no loop to play in; 1/16 */
        t->p[P_SDIV] = 2;
        sp = 16;
    }
    seq_release(t);
    loop_wipe(t, 0);
    t->p[P_SLEN] = (int16_t)(sp * loop_max(sp));
    t->seq_idx = (uint16_t)(t->p[P_SLEN] - 1);
    t->rh_n = t->rskip_n = t->rat_left = 0;
    t->nd_late = t->nd_early = ND_NONE;
    t->nd_fired = 0;
    t->cond_loop = COND_LOOPS - 1u;                 /* (its first pass counts 0) */
    step_record_mask &= (uint8_t)~(1u << lp_trk);
    song.rec |= (uint8_t)(1u << lp_trk);
    lp_fresh = 1;
    lp_st = LP_REC;
    lp_ev |= LPE_START;
}
/* seq_start: a take that waited for the transport */
static void loop_go(void)
{
    if (lp_st == LP_WAIT)
        loop_start(&trk[lp_trk % NTRK]);            /* (seq_pos: seq_start's, step 1 in this block) */
}
/* the transport stops (or starts over): the take ends as far as it got; a take that waits for it is off, but one that
 * waits for an external clock's Start still does */
static __attribute__((noinline)) void loop_stop(void)
{
    track_t *t = &trk[lp_trk % NTRK];
    uint32_t sp = loop_bar(t), len = t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u, i, last = 0, bars;
    if (lp_st == LP_WAIT && (cin_left || song.playing)) {
        lp_st = LP_OFF;
        song.rec &= (uint8_t)~(1u << lp_trk);
        lp_ev |= LPE_CANCEL;
    }
    if (lp_st != LP_REC)
        return;
    sp = sp ? sp : len;
    for (i = 0; i < len; i++)
        if (t->step[i].n || t->step[i].hit)
            last = i;
    bars = lp_fresh ? 1u : (2u * (t->seq_idx % len) + sp) / (2u * sp);
    if (bars < last / sp + 1u)                      /* (nothing played is lost) */
        bars = last / sp + 1u;
    loop_done(t, bars);
}
/* the first of the loop's steps to come starts now (seq_enter, before a held note ties into it): the loop has wrapped */
static __attribute__((noinline)) void loop_enter(track_t *t)
{
    uint32_t sp = loop_bar(t);
    if (!lp_fresh)
        loop_done(t, sp ? (uint32_t)t->p[P_SLEN] / sp : 1u);
    lp_fresh = 0;
}
/* REC again */
static __attribute__((noinline)) void loop_close(track_t *t)
{
    uint32_t sp = loop_bar(t), len = (uint32_t)t->p[P_SLEN], period, idx, bars, i;
    if (!sp || lp_fresh)
        return;
    period = div_samples((uint32_t)t->p[P_SDIV]);
    idx = t->seq_idx;
    i = idx + (t->seq_pos > step_samples(t, period, idx) / 2u);
    bars = (2u * i + sp) / (2u * sp);
    bars = bars ? bars : 1u;
    if (bars * sp > len)
        return;
    if (idx < bars * sp) {                          /* before the bar: up to it (loop_enter) */
        t->p[P_SLEN] = (int16_t)(bars * sp);
        return;
    }
    idx -= bars * sp;                               /* past it: as if it had wrapped there */
    loop_done(t, bars);
    t->seq_idx = (uint16_t)idx;
    t->rskip_n = t->rat_left = 0;
    t->nd_late = t->nd_early = ND_NONE;
    t->nd_fired = 0;
    t->cond_loop = 1;
    for (i = idx; i && t->step[i].time == ST_TIE; i--)
        ;
    if (t->step[i].time == ST_NOTE && t->step[i].n) {   /* the chord that would sound now */
        seq_step(t, &t->step[i], i, period, SEQ_ROLLED);
        if (i < idx)
            seq_step(t, &t->step[idx], idx, period, SEQ_ROLLED);
    } else
        seq_release(t);
}
/* what the UI asked for (events_block, after the transport's own) */
static __attribute__((noinline)) void loop_ask(void)
{
    uint32_t q = lp_req;
    lp_req = 0;
    if (q == LPQ_START && lp_st == LP_OFF && !chain.running && !chain.armed) {
        lp_st = LP_WAIT;
        cin_n[lp_trk] = cin_up[lp_trk] = cin_mark[lp_trk] = 0;
        if (!song.playing && !song.g[G_CLOCK]) {
            step_record_mask &= (uint8_t)~(1u << lp_trk);
            song.rec |= (uint8_t)(1u << lp_trk);    /* (armed: the count-in keeps an early chord) */
            if (!cin_left) {
                cin_begin();
                if (!cin_left)
                    cin_total = cin_left = 4;
            }
        }
    } else if (q == LPQ_CANCEL && lp_st == LP_WAIT) {
        if (cin_left)
            seq_stop();                             /* (loop_stop) */
        else {
            lp_st = LP_OFF;
            lp_ev |= LPE_CANCEL;
        }
    } else if (q == LPQ_CLOSE && lp_st == LP_REC)
        loop_close(&trk[lp_trk % NTRK]);
}
/* while it waits and the transport runs: a bar starts in this block of n samples (as click_tick counts, before it) */
static __attribute__((noinline)) void loop_bar_wait(uint32_t n)
{
    track_t *t = &trk[lp_trk % NTRK];
    uint32_t p = div_samples(2);
    midi_grid_t g = midi_click_grid;
    if (song.g[G_CLOCK])
        n = midi_grid_advance(&g, n, 2u);
    if (clk_pos == CLK_START || clk_step != 15u || clk_pos + n < p)
        return;
    loop_start(t);
    if (lp_st != LP_REC)
        return;
    p -= clk_pos < p ? clk_pos : p;                 /* its last step ends as this bar starts, to the sample */
    n = step_samples(t, div_samples((uint32_t)t->p[P_SDIV]), t->seq_idx);
    t->seq_pos = n > p ? n - p : 0u;
    cin_flush = 1;                                  /* a chord played just before the bar: its first step (cin_record) */
}
