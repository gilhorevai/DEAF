/* SPDX-License-Identifier: GPL-3.0-only */
/* REPEAT (firmware/src/repeat.c): a drum key held plays again and again in time. Every rate, stopped and playing, straight
 * and swung; a late press, an early one, a tap between two slots; ARP held and ARP tapped, a key already down; the rate
 * turned; recording (its own lane's ratchet, nothing doubled in the next pass, projects); other tracks as before.
 * Run by tests/run_tests.sh (needs build/gen from one firmware build). */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static track_t *D;
static uint32_t KK, KS, KH;                        /* the keys of the kick, the snare, the closed hat */
static uint32_t key_note(uint32_t note)
{
    uint32_t k;
    for (k = 0; k < 27u; k++) if (kb_map(D, k) == note) return k;
    return 27u;
}
static void reset(void)
{
    uint32_t i;
    ui_power_on();
    memset(kb_chn, 0, sizeof kb_chn);
    fm1_in.notes = kb_prev = 0; mo_w = mo_r = 0; usb.config = 1;
    rpt_on = rpt_mom = 0; rpt_rate = 3; rpt_held = rpt_pend = 0; host_pressed = host_notes = 0; fm1_in.buttons = 0;
    for (i = 0; i < NTRK; i++) { track_defaults_steps(&trk[i]); trk[i].p[P_CHRD] = 0; trk[i].p[P_AMODE] = 0; }
    D = &trk[2]; song.sel = 2; song.rec = 0; cin_bars = 0;
    for (i = 0; i < NENGINES && ENGINES[i] != &ENG_DRUM; i++) ;
    set_engine_of(D, i); apply_preset_to(D, 0);
    for (i = 0; i < 400u; i++) { int32_t o[2 * CTL]; memset(o, 0, sizeof o); events_block(CTL); mix_block(o, CTL); }
    D->p[P_SLEN] = 16; D->p[P_SDIV] = 2; D->p[P_SSWING] = 0; song.g[G_SWING] = 0; song.g[G_BPM] = 120;
    KK = key_note(DRUM_LANE_NOTE[0]); KS = key_note(DRUM_LANE_NOTE[1]); KH = key_note(DRUM_LANE_NOTE[3]);
}
static void keys(uint32_t m) { host_notes |= m & ~fm1_in.notes; fm1_in.notes = m; }
/* blocks: the drum hits in them, and when */
static uint32_t HAT[256], NH;
static uint32_t run(uint32_t blocks)
{
    uint32_t b;
    NH = 0;
    for (b = 0; b < blocks; b++) {
        uint32_t v = vage;
        events_block(CTL);
        for (; v < vage; v++) { if (NH < 256u) HAT[NH] = b * CTL; NH++; }
    }
    return NH;
}
static uint32_t bars(uint32_t n) { return n * 16u * div_samples(2) / CTL; }
static void to_step(uint32_t s)                      /* blocks until step s has just started */
{
    uint32_t g = 0;
    do events_block(CTL); while ((D->seq_idx != s || D->seq_pos >= CTL) && g++ < 100000u);
}
static int even(uint32_t gap)                       /* the hits gap samples apart, to a block or so */
{
    uint32_t i;
    for (i = 1; i < NH && i < 256u; i++) {
        int32_t d = (int32_t)(HAT[i] - HAT[0]) - (int32_t)(i * gap);
        if (d < -(int32_t)CTL - (int32_t)i || d > (int32_t)CTL + (int32_t)i) { printf("  hit %u at %u, off by %d\n", i, HAT[i] - HAT[0], (int)d); return 0; }
    }
    return 1;
}

int main(void)
{
    int bad = 0;
    uint32_t r, i, n, ok, bar;
    reset(); bar = 16u * div_samples(2);
    bad += check("the kit's keys", KK < 27u && KS < 27u && KH < 27u && rpt_takes(D));
    keys(1u << KH); n = run(bars(1)); keys(0); run(4);
    bad += check("off: a held drum key plays once", n == 1u);
    for (ok = 1, r = 0; r < RPT_NRATE; r++) {
        reset(); rpt_on = 1; rpt_rate = (uint8_t)r;
        keys(1u << KH); n = run(bars(1) - 2u);
        ok &= n == RPT_BAR[r] && HAT[0] == 0u && even(bar / RPT_BAR[r]);
        if (!ok) printf("  rate %u: %u hits\n", r, n);
        keys(0); run(4); ok &= run(bars(1)) == 0u;
    }
    bad += check("stopped: at once, then every rate's hits in a bar, evenly, and none after the key", ok);
    for (ok = 1, r = 0; r < RPT_NRATE; r++) {
        reset(); rpt_on = 1; rpt_rate = (uint8_t)r; seq_start(); events_block(CTL); to_step(15);
        keys(1u << KH); to_step(0); n = run(bars(1) - 2u);
        ok &= even(bar / RPT_BAR[r]) && n >= RPT_BAR[r] - 1u && n <= RPT_BAR[r];
        if (!ok) printf("  rate %u: %u hits\n", r, n);
        keys(0); seq_stop();
    }
    bad += check("playing: on the bar's grid", ok);
    reset(); rpt_on = 1; seq_start(); events_block(CTL); to_step(4);
    n = div_samples(2) / CTL; run(n / 6u); keys(1u << KH);
    bad += check("a little late: at once", run(1) == 1u);
    bad += check(".. and the next on the grid, not doubled", run(n - n / 6u - 4u) == 0u && run(6) == 1u);
    keys(0); run(2); to_step(8); run(n / 2u); keys(1u << KH); i = run(n / 4u); keys(0); i += run(n / 8u);
    bad += check("a tap between two slots waits ..", i == 0u);
    bad += check(".. and plays once on the next, let go or not", run(n) == 1u && run(2u * n) == 0u && !kb_chn[KH]);
    seq_stop();
    reset(); rpt_on = 1; D->p[P_SSWING] = 100; seq_start(); events_block(CTL); to_step(15); keys(1u << KH); to_step(0);
    run(2u * n - 2u);
    bad += check("SWING: 1/16 hits on the swung steps", NH == 1u && HAT[0] + 2u * CTL >= step_samples(D, div_samples(2), 0) - CTL && HAT[0] <= step_samples(D, div_samples(2), 0));
    rpt_rate = 4; to_step(0); run(bars(1) - 2u);
    bad += check(".. a triplet rate stays even", NH >= 23u && even(bar / 24u));
    seq_stop();
    reset(); rpt_on = 1; keys(1u << KH | 1u << KK); n = run(bars(1) - 2u);
    bad += check("two keys: both", n == 32u);

    /* the buttons */
    reset(); song.playing = 0; ui.home = 1; frame();
    press(B_ARP); bad += check("a tap of ARP: on, and says so", rpt_on && ui.home && msg_is("REPEAT 1/16"));
    keys(1u << KH); events_block(CTL); frame(); turn(EN_K1, 1); events_block(CTL);
    bad += check("a knob with the key down: the rate, not the page", rpt_rate == 4u && msg_is("REPEAT 16T"));
    for (i = 0; i < 12u; i++) turn(EN_K2, i < 6u ? 1 : -3);
    bad += check(".. inside its list", rpt_rate == 1u);
    keys(0); events_block(CTL); frame(); turn(EN_K1, 1);
    bad += check(".. with no key down the knob is the page's", rpt_rate == 1u);
    press(B_ARP); bad += check("a tap again: off", !rpt_on && msg_is("REPEAT OFF"));
    rpt_rate = 3; btn_down(B_ARP); frame(); events_block(CTL); keys(1u << KH); events_block(CTL); frame();
    n = run(bars(1) - 2u); frames(600);
    bad += check("ARP held with a key: repeats", n >= 15u && rpt_mom);
    btn_up(B_ARP); frame(); events_block(CTL); n = run(bars(1));
    bad += check(".. until ARP is let go, which opens no page and leaves it off", !n && ui.home && !rpt_on && !rpt_mom);
    keys(0); events_block(CTL); frame();
    bad += check(".. and nothing hangs", !kb_chn[KH] && !rpt_held);
    keys(1u << KH); events_block(CTL); frame(); btn_down(B_ARP); frame(); n = run(bars(1) - 2u); btn_up(B_ARP); frame(); keys(0); run(2);
    bad += check("the key first, then ARP: the same", n >= 15u && !rpt_on && ui.home);
    btn_down(B_ARP); frames(600); btn_up(B_ARP); frame();
    bad += check("ARP held alone: the ARP page", !ui.home && FAM_BTN[cur_fam()] == B_ARP && !rpt_on);
    ui.home = 1; song.sel = 0; frame(); press(B_ARP);
    bad += check("a synth track: ARP opens its page", !ui.home && FAM_BTN[cur_fam()] == B_ARP && !rpt_on);
    rpt_on = 1; ui.home = 1; frame(); keys(1u << 5); n = run(bars(1)); keys(0); run(2);
    bad += check(".. and its keys play once", n <= 2u);

    /* recording */
    reset(); rpt_on = 1; song.rec = 4; seq_start(); events_block(CTL); to_step(15); run(2); keys(1u << KH); to_step(0); run(bars(1) - 6u); keys(0); run(40); song.rec = 0;
    for (ok = 1, i = 0; i < 16u; i++) ok &= D->step[i].hit == 8u && step_ratchet(&D->step[i]) == 1u;
    bad += check("REC at 1/16: a hat on every step", ok);
    seq_stop(); track_defaults_steps(D);
    D->step[0].time = D->step[8].time = ST_NOTE; D->step[0].hit = D->step[8].hit = 1;
    rpt_rate = 5; song.rec = 4; seq_start(); events_block(CTL); to_step(4); to_step(15); run(n = div_samples(2) * 3u / 4u / CTL + 4u); keys(1u << KH); run(20); to_step(0);
    n = run(bars(1) - 4u);
    bad += check("REC at 1/32: 31 hats after step 1, one kick", n == 32u);
    to_step(0); n = run(bars(1) - 4u);
    bad += check(".. in the second pass too: nothing doubled", n == 32u);
    keys(0); run(4); song.rec = 0; to_step(0); n = run(bars(1) - 4u);
    bad += check(".. played back: the same, the kicks single", n == 32u);
    for (ok = 1, i = 0; i < 16u; i++) ok &= (D->step[i].hit & 8u) && step_ratchet(&D->step[i]) == 2u && step_rat_lanes(&D->step[i]) == 8u;
    bad += check(".. each step x2 for the hat alone", ok);
    {   static project_store_t st; static project_t q; step_t s = D->step[0];
        project_capture(&q);
        bad += check("a project keeps it", proj_pack(&st, &q) && (memset(&q, 0, sizeof q), proj_import(&q, &st, sizeof st)) && !memcmp(&q.t[2].step[0], &s, sizeof s));
    }
    grid_hit(D, 0, 1, 1);
    bad += check("a hit added on the grid stays single", D->step[0].hit == 0x0Bu && step_rat_lanes(&D->step[0]) == 8u);
    grid_hit(D, 0, 0, 0); grid_acc(D, 0, 3, 1);
    bad += check(".. taking one off, an accent: the same", D->step[0].hit == 0x0Au && step_rat_lanes(&D->step[0]) == 8u);
    ev_sput(&D->step[0], EVK_RATCH, 3);
    bad += check("RATCH set by hand: the whole step", step_ratchet(&D->step[0]) == 3u && step_rat_lanes(&D->step[0]) == 0xFFu);
    ev_sput(&D->step[1], EVK_RATCH, 1);
    bad += check(".. x1: one hit", step_ratchet(&D->step[1]) == 1u && D->step[1].hit == 8u);
    seq_stop(); cin_bars = 1; track_defaults_steps(D); rpt_rate = 3; song.rec = 4; transport_req = 1; events_block(CTL); keys(1u << KH);
    n = run(bars(1) - 2u); bad += check("COUNT-IN: it repeats over the beats", n == 16u);
    run(8); to_step(1); run(20); keys(0); run(4); song.rec = 0; seq_stop();
    bad += check(".. and step 1 gets its hat once", D->step[0].hit == 8u && step_ratchet(&D->step[0]) == 1u && D->step[1].hit == 8u);
    printf(bad ? "repeat: %d FAILED\n" : "repeat: all ok\n", bad);
    return bad != 0;
}
