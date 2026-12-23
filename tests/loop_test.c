/* SPDX-License-Identifier: GPL-3.0-only */
/* CHORD LOOP (firmware/src/loop.c, ui_input.c loop_tap): REC on a chord track's HOME. From stopped (the count-in) and while
 * playing (the next bar), an external clock; closed early, late, by a full pattern, by STOP; cancelled, empty, undone; other
 * DIVs; what plays afterwards is what was played, chord and bass; other tracks, pages and songs as before.
 * Run by tests/run_tests.sh (needs build/gen from one firmware build). */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static track_t *T;
static int key_of(int role, int n)
{
    int k, ix, c = -1;
    for (k = 0; k < DEAF_NKEYS; k++)
        if (deaf_key_role(DEAF_ALG_TOP_LOCK, k, &ix) == role && (role == DEAF_ROLE_BUTTON ? ix == n : ++c == n)) return k;
    return -1;
}
static uint32_t chord(int root) { return 1u << key_of(DEAF_ROLE_BUTTON, 1) | 1u << key_of(DEAF_ROLE_ROOT, root); }
static void run(uint32_t n)                         /* blocks, and the clock with them */
{
    static uint32_t smp;
    while (n--) { events_block(CTL); smp += CTL * 1000u; fm1_ms += smp / FS; smp %= FS; }
}
static void keys(uint32_t m) { fm1_in.notes = m; run(1); }
static uint32_t sounding(const track_t *t)          /* the notes sounding, one value for the set */
{
    uint32_t i, h = 0;
    for (i = 0; i < NVOICE; i++) if (t->v[i].active && t->v[i].gate) h += 1u + t->v[i].note * t->v[i].note * 257u;
    return h;
}
static void reset(void)
{
    uint32_t i;
    ui_power_on();
    memset(kb_chn, 0, sizeof kb_chn); memset(kb_coral, 0, sizeof kb_coral);
    memset(coral_on, 0, sizeof coral_on); memset(coral_n, 0, sizeof coral_n); memset(coral_bn, 0, sizeof coral_bn);
    memset(coral_sbass, 0, sizeof coral_sbass); coral_qn = 0; coral_ready = 0; chord_cfg_c = 0; chord_bassoct_c = 0;
    memset(chord_form_c, 0, sizeof chord_form_c);
    fm1_in.notes = kb_prev = 0; fm1_in.buttons = 0; mo_w = mo_r = 0; usb.config = 1; lp_st = lp_ev = lp_req = 0;
    song.rec = 0; song.sel = 0; cin_bars = 0; cin_left = 0; transport_req = 0;
    if (song.playing) seq_stop();
    set_engine_of(&trk[1], 0); run(2);
    T = &trk[0];
    for (i = 0; i < NTRK; i++) track_defaults_steps(&trk[i]);
    T->p[P_SCALE] = 1; T->p[P_ROOT] = 0; T->p[P_CHRD] = CH_CORAL; T->p[P_VOIC] = VC_BASS; T->p[P_VOICE] = V_POLY;
    trk[1].p[P_VOICE] = V_POLY; song.octave = 0; song.g[G_BPM] = 120; song.g[G_CLOCK] = 0;
    T->p[P_SDIV] = 2; T->p[P_SLEN] = 16; T->p[P_SSWING] = 0; T->p[P_SGATE] = 100;
    T->step[3].time = ST_NOTE; T->step[3].n = 1; T->step[3].note[0] = 50;    /* an old pattern */
    ui.home = 1; ui_home_view = 0; ui.force = 1; frame();
}
static void rec(void) { press(B_REC); run(1); frame(); }
static void to(uint32_t bar, uint32_t step)         /* until that step of the take (or loop) has just started */
{
    uint32_t g = 0, i = bar * loop_bar(T) + step;
    while ((T->seq_idx != i || T->seq_pos >= CTL) && g++ < 2000000u) run(1);
    if (g >= 2000000u) printf("  never at step %u\n", i);
}
static uint32_t count(void) { uint32_t i, n = 0; for (i = 0; i < NSTEP; i++) n += T->step[i].time == ST_NOTE && T->step[i].n; return n; }
static uint32_t A1, B1, A2, B2, half;
static void play(uint32_t bar, uint32_t step, int root, uint32_t *a, uint32_t *b, uint32_t steps)   /* a chord from there, steps long */
{
    to(bar, step); keys(chord(root)); run(2); *a = sounding(T); *b = sounding(&trk[1]);
    run(steps * 2u * half - half / 2u); keys(0);
}
static int hears(uint32_t bar, uint32_t step, uint32_t a, uint32_t b) { to(bar, step); run(3); return sounding(T) == a && sounding(&trk[1]) == b; }

int main(void)
{
    int bad = 0;
    uint32_t i, n, a;
    reset(); half = div_samples(2) / 2u / CTL;

    rec();                                          /* from stopped, COUNT-IN off: one bar all the same */
    bad += check("stopped: REC on HOME counts in a bar", lp_st == LP_WAIT && cin_left == 4u && !song.playing && song.rec == 1u);
    bad += check(".. the old pattern still there", T->step[3].n == 1u);
    fm1_ms += 50; ui.force = 1; ui_draw();
    n = 0; while (!song.playing && n++ < 100000u) run(1);
    frame();
    bad += check(".. then the take, on an empty pattern of 4 bars", lp_st == LP_REC && T->p[P_SLEN] == 64 && !count() && T->seq_idx == 0u && msg_is("PLAY! [REC] CLOSES IT"));
    bad += check(".. a bar later", n >= 16u * div_samples(2) / CTL - 1u && n <= 16u * div_samples(2) / CTL + 1u);
    play(0, 0, 7, &A1, &B1, 8); play(1, 0, 9, &A2, &B2, 8);
    ui.force = 1; ui_draw();
    to(1, 14); rec();
    bad += check("REC before the bar: records on to it", lp_st == LP_REC && T->p[P_SLEN] == 32 && msg_is("CLOSES ON THE BAR"));
    to(0, 0); frame();
    bad += check(".. then loops, 2 bars, disarmed, playing", !lp_st && !song.rec && song.playing && T->p[P_SLEN] == 32 && msg_is("LOOP 2 BARS"));
    run(3); bad += check(".. its first chord and bass at once", A1 && B1 && sounding(T) == A1 && sounding(&trk[1]) == B1);
    bad += check(".. the second, a bar later", hears(1, 0, A2, B2) && A1 != A2);
    bad += check(".. round again", hears(0, 0, A1, B1));
    fm1_ms += 2000; hold(B_SAVE); run(1);
    bad += check("SAVE held: the pattern from before", T->p[P_SLEN] == 16 && T->step[3].n == 1u && count() == 1u);
    fm1_ms += 2000; hold(B_SAVE); run(1);
    bad += check(".. and again: the loop", T->p[P_SLEN] == 32 && count() == 2u);

    n = (clk_step + 16u - T->seq_idx % 16u) % 16u;
    to(1, 7); rec();                                /* a new take while it plays */
    bad += check("playing: REC waits for the bar, the loop plays on", lp_st == LP_WAIT && msg_is("LOOP: ON THE NEXT BAR") && count() == 2u && !song.rec);
    i = 0; while (lp_st == LP_WAIT && i++ < 100000u) run(1);
    bad += check(".. starts on it, in step with the click", lp_st == LP_REC && clk_step == 0u && T->seq_idx == 0u && T->seq_pos == clk_pos && !count());
    play(0, 0, 9, &A1, &B1, 12); play(1, 0, 7, &A2, &B2, 12);
    to(2, 2); keys(chord(5)); run(2); rec();
    bad += check("REC just after the bar: closed as if it had wrapped there", !lp_st && T->p[P_SLEN] == 32 && T->seq_idx == 2u && !song.rec && msg_is("LOOP 2 BARS"));
    keys(0); run(4);
    bad += check(".. the first chord sounds on from there", sounding(&trk[1]) == B1);
    for (a = 0, i = 32; i < 64; i++) a += T->step[i].n || T->step[i].time != ST_REST;
    bad += check(".. what came after is gone", !a && count() == 2u);
    bad += check(".. still in step with the click", (to(1, 0), clk_step == 0u && T->seq_pos == clk_pos));
    bad += check(".. and round", hears(1, 0, A2, B2) && hears(0, 0, A1, B1));

    rec(); i = 0; while (clk_step != 15u && i++ < 100000u) run(1);   /* early for its first step */
    run(half); keys(chord(7)); i = 0; while (lp_st == LP_WAIT && i++ < 100000u) run(1); run(4); a = sounding(T);
    keys(0);
    bad += check("a chord just before the bar is the loop's first", T->step[0].n >= 3u && count() == 1u && lp_st == LP_REC);
    to(3, 15); run(half + half / 2u); keys(chord(9)); to(0, 0); run(2); frame();
    bad += check("full: closes itself at 4 bars; an early chord leaves its first step", !lp_st && T->p[P_SLEN] == 64 && count() == 1u);
    keys(0); bad += check(".. which plays", (to(0, 0), run(3), sounding(T) == a));

    reset(); rec(); while (!song.playing) run(1); to(0, 2); rec();   /* one bar; a chord held over the wrap */
    bad += check("REC in the first bar: one bar", T->p[P_SLEN] == 16 && lp_st == LP_REC);
    play(0, 4, 7, &A1, &B1, 4); to(0, 12); keys(chord(9)); run(2); A2 = sounding(T); to(0, 0); run(4); frame();
    bad += check("a chord held over the end stays its own steps", !lp_st && lp_bars == 1u && T->step[12].n && T->step[15].time == ST_TIE && T->step[0].time == ST_REST);
    keys(0); run(2); bad += check(".. lets go when the keys do", !sounding(T) && !sounding(&trk[1]));
    bad += check(".. and plays from its step", hears(0, 4, A1, B1) && (to(0, 13), sounding(T) == A2) && (to(0, 1), !sounding(T)));

    reset(); rec(); while (!song.playing) run(1); play(0, 0, 7, &A1, &B1, 4); play(1, 8, 9, &A2, &B2, 4); press(B_PLAY); run(1); frame();
    bad += check("STOP: the loop as far as it got, no chord lost", !lp_st && !song.playing && !song.rec && T->p[P_SLEN] == 32 && count() == 2u && msg_is("LOOP 2 BARS"));
    bad += check(".. nothing hangs", !sounding(T) && !sounding(&trk[1]));
    reset(); rec(); while (!song.playing) run(1); to(1, 3); press(B_PLAY); run(1); frame();
    bad += check("STOP with nothing played: the old pattern back", !lp_st && T->step[3].n == 1u && T->p[P_SLEN] == 16 && msg_is("NOTHING PLAYED"));
    reset(); rec(); run(500); press(B_PLAY); run(1); frame();
    bad += check("PLAY in the count-in: cancelled", !lp_st && !cin_left && !song.rec && T->step[3].n == 1u && msg_is("LOOP CANCELLED"));
    rec(); run(500); rec();
    bad += check("REC in the count-in: the same", !lp_st && !cin_left && !song.rec && !song.playing && T->step[3].n == 1u);
    transport_req = 1; run(1); to(0, 5); rec(); run(10); rec();
    bad += check("REC while it waits for the bar: cancelled, playing on", !lp_st && song.playing && T->step[3].n == 1u && T->p[P_SLEN] == 16);
    seq_stop(); rp_put(RP_COUNTIN, 2); rec(); bad += check("COUNT-IN 2: two bars", cin_left == 8u); rec(); rp_put(RP_COUNTIN, 0);

    reset(); T->p[P_SDIV] = 1; rec(); while (!song.playing) run(1);   /* 1/8: 8 bars */
    bad += check("DIV 1/8: room for 8 bars", T->p[P_SLEN] == 64);
    play(0, 0, 7, &A1, &B1, 2); play(5, 0, 9, &A2, &B2, 2); to(5, 7); rec(); to(0, 0); run(1); frame();
    bad += check(".. closed at 6", !lp_st && T->p[P_SLEN] == 48 && msg_is("LOOP 6 BARS") && clk_step == 0u);
    bad += check(".. plays", hears(5, 0, A2, B2) && hears(0, 0, A1, B1));
    for (n = 0; n < 10u; n++) {                     /* every DIV closes at a whole bar on the click's */
        reset(); T->p[P_SDIV] = (int16_t)n; rec(); while (!song.playing) run(1);
        a = loop_bar(T); play(0, 0, 7, &A1, &B1, 1); if (a > 1u) to(0, a - 1u); rec(); to(0, 0); run(1);
        if (lp_st || (uint32_t)T->p[P_SLEN] != a || a == 0 || (clk_step != 0u && clk_step != 15u)) { printf("  div %u: len %d st %u clk %u\n", n, T->p[P_SLEN], lp_st, clk_step); bad++; }
        seq_stop();
    }
    bad += check("every DIV: a bar on the click's bar", 1);
    reset(); T->p[P_SSWING] = 60; rec(); while (!song.playing) run(1); play(0, 0, 7, &A1, &B1, 4); to(1, 3); rec();
    bad += check("SWING: closed late, still in step", !lp_st && T->seq_idx == 3u && (to(0, 0), clk_step == 0u && T->seq_pos == clk_pos));

    reset(); T->p[P_VOIC] = VC_STRUP; rec(); while (!song.playing) run(1); to(0, 0); keys(chord(7)); run(half); a = sounding(T); keys(0); to(1, 1); rec();
    to(0, 0); run(half); bad += check("a strummed chord comes back whole", a && sounding(T) == a);

    /* an external clock, stopped: its Start */
    reset(); song.g[G_CLOCK] = 1; run(2); rec();
    bad += check("external clock: waits for Start", lp_st == LP_WAIT && !cin_left && msg_is("LOOP: WAITS FOR START"));
    ui.force = 1; ui_draw(); run(50);
    midi_clock_transport(0xFAu, fm1_ms); run(1);
    bad += check(".. and starts with it", lp_st == LP_REC && song.playing && T->p[P_SLEN] == 64);
    seq_stop(); frame(); song.g[G_CLOCK] = 0; run(2);

    /* what stays as it was */
    reset(); chain.running = 1; rec();
    bad += check("a song playing: STOP TO RECORD", !lp_st && msg_is("STOP TO RECORD") && !song.rec && T->step[3].n == 1u); chain.running = 0;
    reset(); song.sel = 2; trk[2].p[P_CHRD] = 0; frame(); rec();
    bad += check("another track's REC: arms, as before", !lp_st && song.rec == 4u && song.playing); seq_stop();
    reset(); go_page(GR_ROLL); rec();
    bad += check("SEQ's REC on the chord track: arms, as before", !lp_st && song.rec == 1u && T->step[3].n == 1u && T->p[P_SLEN] == 16);
    ui.home = 1; frame(); rec(); bad += check(".. and HOME's REC disarms that", !lp_st && !song.rec && T->step[3].n == 1u);
    reset(); rec(); while (!song.playing) run(1); play(0, 0, 7, &A1, &B1, 4); hold(B_SAVE); run(1);
    bad += check("SAVE held in the take: not now", msg_is("CLOSE THE LOOP FIRST") && lp_st == LP_REC && count() == 1u);
    song.sel = 2; trk[2].p[P_CHRD] = 0; frame(); rec(); bad += check("another track armed in the take: the take goes on", lp_st == LP_REC && song.rec == 5u);
    frames(800); rec(); song.sel = 0; go_page(GR_ROLL); to(0, 14); rec(); to(0, 0); run(1);
    bad += check("REC on any page closes it", !lp_st && T->p[P_SLEN] == 16 && !song.rec);
    printf(bad ? "loop: %d FAILED\n" : "loop: all ok\n", bad);
    return bad != 0;
}
