/* SPDX-License-Identifier: GPL-3.0-only */
/* CHRD = CORAL (firmware/src/seq.c coral_key): the keys run CoralFlower's chord engine through the real keyboard and
 * voice code. A root key alone, a chord button plus a root, release ends exactly what the keys started (also when CHRD
 * is changed while held), HOLD keeps the notes after the keys go up, other tracks and CHRD OFF are unchanged.
 * Run by tests/run_tests.sh (needs build/gen from one firmware build). */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static uint32_t ngated(const track_t *t)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++) n += t->v[i].active && t->v[i].gate;
    return n;
}
static void reset(void)
{
    ui_power_on();
    memset(kb_chn, 0, sizeof kb_chn); memset(kb_coral, 0, sizeof kb_coral); memset(mchord, 0, sizeof mchord);
    memset(coral_on, 0, sizeof coral_on); coral_qn = 0; trk[0].p[P_VOIC] = VC_CLOSE; memset(coral_n, 0, sizeof coral_n); coral_ready = 0;
    fm1_in.notes = kb_prev = 0; mo_w = mo_r = 0; usb.config = 1;
    trk[0].p[P_VOICE] = V_POLY; trk[0].p[P_SCALE] = 1; trk[0].p[P_ROOT] = 0;   /* C major, POLY */
    trk[0].p[P_CHRD] = CH_CORAL;
    events_block(CTL);
}
static void keys(uint32_t mask) { fm1_in.notes = mask; events_block(CTL); }
/* CoralFlower Top + Lock: the white keys are roots (lower index 0 = key 0), the black keys the buttons (upper 0 = key 1) */
static int key_of_lower(int i) { int k, n = -1; for (k = 0; k < DEAF_NKEYS; k++) { int ix; if (deaf_key_role(DEAF_ALG_TOP_LOCK, k, &ix) == DEAF_ROLE_ROOT && ++n == i) return k; } return -1; }
static int key_of_button(int b) { int k; for (k = 0; k < DEAF_NKEYS; k++) { int ix; if (deaf_key_role(DEAF_ALG_TOP_LOCK, k, &ix) == DEAF_ROLE_BUTTON && ix == b) return k; } return -1; }

int main(void)
{
    int bad = 0, r = key_of_lower(7), b = key_of_button(1);
    uint32_t n1, n2;
    bad += check("the layout has the keys the test uses", r >= 0 && b >= 0);
    reset();
    {   hfx_evt_t e; uint32_t got = 0;               /* RANGE view: a new chord pings the radar (and a lone root does not) */
        while (hfx_ring_pop(&hfx_ring, &e)) ;
        keys(1u << r);
        while (hfx_ring_pop(&hfx_ring, &e)) got += e.kind == HFX_CHORD;
        bad += check("a lone root key pushes no radar ping", got == 0u);
        keys(0);
        keys((1u << r) | (1u << b));
        while (hfx_ring_pop(&hfx_ring, &e)) got += e.kind == HFX_CHORD;
        bad += check("a chord (button + root) pushes one radar ping", got == 1u);
        {   char nm[16]; coral_chord_label(0, nm);
            bad += check("the chord has a name for the header (and the request is set)", nm[0] && coral_name_req == 1u); }
        keys(0);
    }
    {   uint32_t f;                                  /* HOME > RANGE draws, and leaves cleanly (every look of it) */
        for (f = HV_RANGE; f <= HV_RANGE_OFF; f++) {
            reset();
            ui_home_view = (uint8_t)f; ui.home = 1; ui.force = 1;
            hud_fx_push(HFX_KICK, 100, 0); hud_fx_push(HFX_STEP, 0, 1); hud_fx_push(HFX_CHORD, 0, 7);
            for (n1 = 0; n1 < 40u; n1++) { fm1_ms += 15u; ui_draw(); }
            bad += check("HOME > RANGE: draws 40 frames and takes in its events", hfx_ring_count(&hfx_ring) == 0u && !ui.force);
            ui.home = 0; ui.force = 1; ui_draw(); ui_home_view = 0u;
        }
    }
    {   uint32_t f;                                  /* CORAL HOME: a CORAL track's HOME is CoralFlower's play screen */
        int ok;
        reset();
        ui.home = 1; ui.force = 1; ui_home_view = 0u;
        bad += check("CORAL HOME is on for a CORAL track on HOME", coral_home());
        trk[0].p[P_CHRD] = CH_OFF;
        bad += check("... and off for CHRD OFF", !coral_home());
        trk[0].p[P_CHRD] = CH_CORAL; ui.force = 1;
        for (f = 0; f < 3u; f++) { fm1_ms += 15u; ui_draw(); }
        keys(1u << key_of_button(1) | 1u << key_of_lower(7));
        {   static uint16_t a0[240u * 240u]; uint32_t q, df = 0, hd = 0;
            keys(0); for (f = 0; f < 4u; f++) { fm1_ms += 900u; ui.force = 1; ui_draw(); }
            memcpy(a0, host_screen, sizeof a0);
            keys(1u << key_of_button(1) | 1u << key_of_lower(7));
            for (f = 0; f < 3u; f++) { fm1_ms += 100u; ui.force = 1; ui_draw(); }
            for (q = 76u * 240u; q < 130u * 240u; q++) df += host_screen[q] != a0[q];
            bad += check("CORAL HOME: the bunker zombies react to a chord (the scene changes)", df > 40u);
            keys(0); for (f = 0; f < 4u; f++) { fm1_ms += 900u; ui.force = 1; ui_draw(); }
            memcpy(a0, host_screen, sizeof a0);
            keys(1u << key_of_button(1) | 1u << key_of_lower(7)); fm1_ms += 150u; ui.force = 1; ui_draw();
            { const char *pp = getenv("CORAL_PPM"); if (pp) { FILE *o = fopen(pp, "wb"); uint32_t q; fprintf(o, "P6 240 240 255\n"); for (q = 0; q < 240u * 240u; q++) { uint16_t v = (uint16_t)((host_screen[q] >> 8) | (host_screen[q] << 8)); fputc((v >> 11) * 255 / 31, o); fputc(((v >> 5) & 63) * 255 / 63, o); fputc((v & 31) * 255 / 31, o); } fclose(o); } }
            keys(0); fm1_ms += 900u; ui.force = 1; ui_draw(); memcpy(a0, host_screen, sizeof a0);
            keys(1u << key_of_button(10));           /* the HOLD key goes down: its pill lights while it is pressed */
            ui.force = 1; ui_draw();
            for (q = 0; q < 240u * 240u; q++) hd += host_screen[q] != a0[q];
            bad += check("CORAL HOME: the HOLD button shows on screen while it is pressed", hd > 20u);
            keys(0); }
        keys(0);
        ok = coral_algo_i() == 0u && coral_qnt_ui() == 1u;
        bad += check("CORAL HOME: defaults are Top + Lock, Quantize Basic", ok);
        chord_cfg_c = 1u | 1u << 2;                  /* Top, Full */
        bad += check("CORAL HOME: stored algorithm / quantize read back", coral_algo_i() == 1u && coral_qnt_ui() == 2u);
        keys(1u << key_of_lower(7));
        coral_sync(&trk[0], 0);
        bad += check("CORAL HOME: the engine takes the stored algorithm and quantize", coral[0].cfg.algo == DEAF_ALG_TOP && coral[0].cfg.quantize == DEAF_Q_FULL);
        keys(0);
        chord_cfg_c = 0u; ui.home = 0; ui.force = 1; ui_draw();
    }
    {   deaf_form_t f; uint32_t before, after; persist_t pp;           /* SEL's chord editor: the forms, in the engine and saved */
        reset(); chord_cfg_c = 0u; memset(chord_form_c, 0, sizeof chord_form_c);
        keys(1u << key_of_button(1) | 1u << key_of_lower(7)); before = coral_n[0]; keys(0);
        coral_form_get(1, &f); f.type = DEAF_T_MIN; f.add = DEAF_A_b7 | DEAF_A_9 | DEAF_A_11; coral_form_put(1, &f);
        keys(1u << key_of_button(1) | 1u << key_of_lower(7)); after = coral_n[0];
        bad += check("editor: an edited button plays its new form (more notes)", after > before && coral[0].cfg.top[1].type == DEAF_T_MIN);
        keys(0);
        coral_ed_f = 1; coral_btn_sel = 0;
        keys(1u << key_of_button(3));
        bad += check("editor: a button key picks the button", coral_btn_sel == 3u && coral_sel() == 3u);
        keys(0); coral_ed_f = 0;
        memset(&pp, 0, sizeof pp); settings_export(&pp);
        memset(chord_form_c, 0, sizeof chord_form_c); settings_import(&pp, sizeof pp);
        coral_form_get(1, &f);
        bad += check("editor: the forms are saved and come back", f.type == DEAF_T_MIN && f.add == (DEAF_A_b7 | DEAF_A_9 | DEAF_A_11) && (chord_form_c[1] & 0x8000u));
        pp.favorites.factory[13][6] = 0xFF; pp.favorites.factory[13][7] = 0xFF; settings_import(&pp, sizeof pp);
        bad += check("editor: a stored form it does not know is the default", chord_form_c[1] == 0u);
        memset(chord_form_c, 0, sizeof chord_form_c);
    }
    {   uint32_t g0, g1;                             /* the bass sounds on its own track (CoralFlower's bass synth), the chord on this one */
        reset(); trk[0].p[P_VOIC] = VC_BASS; trk[1].p[P_VOICE] = V_POLY;
        keys(1u << key_of_button(1) | 1u << key_of_lower(7));
        g0 = ngated(&trk[0]); g1 = ngated(&trk[1]);
        bad += check("bass: the chord stays on its track, the bass note is on the bass track", g0 >= 3u && g1 == 1u);
        keys(0);
        bad += check("bass: letting go ends it on both", ngated(&trk[0]) == 0u && ngated(&trk[1]) == 0u);
    }
    reset();                                         /* SCL CHR: the bottom keys are still in a key (C major), as CoralFlower's */
    trk[0].p[P_SCALE] = 0; trk[0].p[P_ROOT] = 0;
    keys(1u << key_of_lower(5));
    bad += check("SCL CHR: the sixth bottom key is D (a scale step above the tonic), not C#", coral_n[0] == 1u && coral_on[0][0] % 12u == 2u);
    keys(0);
    reset();
    keys(1u << r);
    n1 = ngated(&trk[0]);
    bad += check("a root key alone sounds something", n1 >= 1u && coral_n[0] == n1);
    keys(0);
    bad += check("its release ends everything it started", ngated(&trk[0]) == 0u && coral_n[0] == 0u);
    keys(1u << b);
    keys(1u << b | 1u << r);
    n2 = ngated(&trk[0]);
    bad += check("a chord button plus a root sounds a chord (3 or more notes)", n2 >= 3u && coral_n[0] == n2);
    trk[0].p[P_CHRD] = CH_OFF;                       /* the mode changes while the keys are held */
    keys(0);
    bad += check("releasing after CHRD changed leaves nothing hanging", ngated(&trk[0]) == 0u && coral_n[0] == 0u);
    reset();
    trk[0].p[P_CHRD] = CH_OFF;
    keys(1u << r);
    bad += check("CHRD OFF plays exactly one note as before", ngated(&trk[0]) == 1u && coral_n[0] == 0u);
    keys(0);
    bad += check("... and ends it", ngated(&trk[0]) == 0u);
    /* STRU: the first note at once, the rest a gap apart; releasing before they are due cancels them */
    reset();
    trk[0].p[P_VOIC] = VC_STRUP;
    keys(1u << b);
    keys(1u << b | 1u << r);
    n1 = ngated(&trk[0]);
    bad += check("STRU: only the first note at once, the others wait", n1 == 1u && coral_qn >= 2u && coral_n[0] >= 3u);
    for (int i = 0; i < 40 * (int)FS / 1000 / CTL * 8; i++) events_block(CTL);
    n2 = ngated(&trk[0]);
    bad += check("STRU: after the gaps the whole chord sounds", n2 >= 3u && coral_qn == 0u);
    keys(0);
    bad += check("STRU: release ends all of it", ngated(&trk[0]) == 0u);
    reset();
    trk[0].p[P_VOIC] = VC_STRUD;
    keys(1u << b);
    keys(1u << b | 1u << r);
    keys(0);                                           /* let go before the strum finishes */
    for (int i = 0; i < 40 * (int)FS / 1000 / CTL * 8; i++) events_block(CTL);
    bad += check("STRD: a chord released mid-strum leaves nothing sounding or queued", ngated(&trk[0]) == 0u && coral_qn == 0u);
    /* +OCT: the auto-bass under the chord */
    reset();
    trk[0].p[P_VOIC] = VC_BASS;
    keys(1u << b);
    keys(1u << b | 1u << r);
    n1 = 0;
    for (uint32_t i = 0; i < coral_n[0]; i++) n1 += coral_on[0][i] < 56u;
    bad += check("+OCT: a bass note below G3 joins the chord", n1 >= 1u && ngated(&trk[0]) == coral_n[0]);
    keys(0);
    bad += check("+OCT: release ends the bass too", ngated(&trk[0]) == 0u);
    /* recording: the chord goes into one step (at most the 4 notes a step holds) */
    reset();
    trk[0].p[P_CHRD] = CH_CORAL;
    track_t *t0 = &trk[0];
    song.rec = 1; song.playing = 1; t0->seq_idx = 0; t0->seq_pos = 0;
    keys(1u << b);
    keys(1u << b | 1u << r);
    bad += check("recording: the CORAL chord lands in one step (3 or 4 notes)", t0->step[0].n >= 3u && t0->step[0].n <= 4u &&
                 t0->step[0].time == ST_NOTE);
    keys(0);
    song.rec = 0; song.playing = 0;
    /* playback: a recorded chord strums (STRU) and takes a bass (+OCT) as the live keys do */
    reset();
    {   uint32_t p0, i2, g1, g2; step_t *st = &t0->step[3];
        memset(st, 0, sizeof *st);
        st->n = 3; st->note[0] = 60; st->note[1] = 64; st->note[2] = 67; st->time = ST_NOTE; st->vel = 100;
        t0->p[P_SLEN] = 16; t0->p[P_SGATE] = 120; t0->p[P_CHRD] = CH_CORAL; t0->p[P_VOIC] = VC_STRUP;
        p0 = div_samples((uint32_t)t0->p[P_SDIV]);
        seq_step(t0, st, 3, p0, 0);
        g1 = ngated(t0);
        for (i2 = 0; i2 < 120u; i2++) events_block(CTL);        /* 3840 samples: past the strum, inside the gate */
        g2 = ngated(t0);
        bad += check("playback: a recorded chord strums (one note now, all three after the strum)", g1 == 1u && g2 == 3u);
        seq_release(t0);
        for (i2 = 0; i2 < 4u; i2++) events_block(CTL);
        bad += check("playback: letting the step go ends the strummed notes", ngated(t0) == 0u);
        t0->p[P_VOIC] = VC_BASS;
        seq_step(t0, st, 3, p0, 0);
        bad += check("playback: +OCT puts a bass note on the bass track, the chord stays on its own", ngated(t0) == 3u && ngated(&trk[1]) == 1u);
        seq_release(t0);
        for (i2 = 0; i2 < 4u; i2++) events_block(CTL);
        bad += check("playback: letting the step go ends the bass too", ngated(t0) == 0u && ngated(&trk[1]) == 0u);
        seq_release(t0);
    }
    {   persist_t p;                                 /* MENU > CHORD: the values, their saved bytes, an old save, a bad byte */
        chord_strum_c = chord_bassoct_c = 0;
        bad += check("CHORD menu: the defaults are 40 ms and octave 0",
                     menu_get(MI_STRUM) == 2u && menu_get(MI_BASSOCT) == 3u && !strcmp(menu_vname(MI_STRUM, 2), "40 MS") &&
                     chord_strum_ms() == 40u && chord_bass_oct() == 0);
        menu_put(MI_STRUM, 4); menu_put(MI_BASSOCT, 1);
        bad += check("CHORD menu: 80 ms, octave -2", chord_strum_ms() == 80u && chord_bass_oct() == -2 &&
                     menu_get(MI_STRUM) == 4u && menu_get(MI_BASSOCT) == 1u);
        { uint32_t v, ok = 1;
          for (v = 0; v < 6u; v++) { menu_put(MI_STRUM, v); ok &= menu_get(MI_STRUM) == v; }
          for (v = 0; v < 7u; v++) { menu_put(MI_BASSOCT, v); ok &= menu_get(MI_BASSOCT) == v && (uint32_t)(chord_bass_oct() + 3) == v; }
          bad += check("CHORD menu: every value reads back as put", ok); }
        menu_put(MI_STRUM, 0); menu_put(MI_BASSOCT, 6);
        memset(&p, 0, sizeof p); settings_export(&p);
        bad += check("CHORD menu: saved in factory[13][30..31]", p.favorites.factory[13][30] == 1u && p.favorites.factory[13][31] == 6u);
        chord_strum_c = chord_bassoct_c = 0;
        bad += check("CHORD menu: an import brings them back", settings_import(&p, (int)sizeof p) == 1 && chord_strum_ms() == 20u && chord_bass_oct() == 3);
        p.favorites.factory[13][30] = 200; p.favorites.factory[13][31] = 99;
        settings_import(&p, (int)sizeof p);
        bad += check("CHORD menu: a code it does not know is the default", chord_strum_ms() == 40u && chord_bass_oct() == 0);
        { uint32_t e, ok = 1; for (e = 0; e < NENGINES; e++) ok &= ENGINES[e]->npresets <= 240u && (e < 12u || ENGINES[e]->npresets <= 32u);
          bad += check("CHORD menu: no engine's favourites reach the two bytes it uses", ok); }
        chord_strum_c = chord_bassoct_c = 0;
    }
    printf("CORAL mode: %s\n", bad ? "FAILED" : "PASSED");
    return bad != 0;
}
