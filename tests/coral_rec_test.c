/* SPDX-License-Identifier: GPL-3.0-only */
/* CHRD = CORAL into the sequencer (firmware/src/seq.c rec_chord, coral_enc / coral_dec, coral_step_bass): a chord played on
 * the keys is recorded whole into one step, keeps its root and bass degree in the four notes a step has, and plays back with
 * the bass note the keys had. Every button form x inversion x bass degree x root key x octave; steps recorded before (rising
 * notes) keep their bass under the lowest note; the first start's sounds; VOICING SHELL; STEP REC; the settings knobs.
 * Run by tests/run_tests.sh (needs build/gen from one firmware build). */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static void reset(void)
{
    uint32_t i;
    ui_power_on();
    memset(kb_chn, 0, sizeof kb_chn); memset(kb_coral, 0, sizeof kb_coral); memset(mchord, 0, sizeof mchord);
    memset(coral_on, 0, sizeof coral_on); memset(coral_n, 0, sizeof coral_n); memset(coral_bn, 0, sizeof coral_bn);
    memset(coral_sbass, 0, sizeof coral_sbass); coral_qn = 0; coral_ready = 0; chord_cfg_c = 0; chord_bassoct_c = 0;
    memset(chord_form_c, 0, sizeof chord_form_c);
    fm1_in.notes = kb_prev = 0; mo_w = mo_r = 0; usb.config = 1;
    set_engine_of(&trk[1], 0);
    for (i = 0; i < 2u; i++) events_block(CTL);
    trk[0].p[P_SCALE] = 1; trk[0].p[P_ROOT] = 0; trk[0].p[P_CHRD] = CH_CORAL; trk[0].p[P_VOIC] = VC_BASS;
    trk[1].p[P_VOICE] = V_POLY;
    song.octave = 0;
    for (i = 0; i < NSTEP; i++) { step_clear(&trk[0].step[i]); trk[0].step[i].time = ST_REST; }
}
static void keys(uint32_t mask) { fm1_in.notes = mask; events_block(CTL); }
static int key_of(int role, int n)
{
    int k, ix, c = -1;
    for (k = 0; k < DEAF_NKEYS; k++)
        if (deaf_key_role(DEAF_ALG_TOP_LOCK, k, &ix) == role && (role == DEAF_ROLE_BUTTON ? ix == n : ++c == n))
            return k;
    return -1;
}
static uint32_t sounding(const track_t *t, uint8_t *out)        /* the notes sounding, low to high */
{
    uint32_t i, j, n = 0;
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active && t->v[i].gate) {
            for (j = n++; j && out[j - 1u] > t->v[i].note; j--) out[j] = out[j - 1u];
            out[j] = t->v[i].note;
        }
    return n;
}
static void run_to(uint32_t idx)                              /* blocks until step idx has just started */
{
    uint32_t g = 0;
    while ((trk[0].seq_idx != idx || trk[0].seq_pos > CTL * 2u) && g++ < 400000u) events_block(CTL);
}
/* play the chord live at step 2, let go, and hear step 2 again a pass later. 0 = the same bass and no lost tone */
static int once(uint32_t mask, int verbose)
{
    uint8_t lb[8], pb[8], lc[8], pc[8];
    uint32_t nlb, npb, nlc, npc, i, j;
    int32_t bpc, rpc;
    memset(coral_sbass, 0, sizeof coral_sbass);
    song.rec = 1; seq_start(); run_to(2);
    keys(mask); keys(mask);
    nlb = sounding(&trk[1], lb); nlc = sounding(&trk[0], lc); bpc = coral[0].out.bass_pc; rpc = coral[0].out.root_pc;
    for (i = 0; i < 40u; i++) events_block(CTL);
    keys(0);
    for (i = 0; i < 20u; i++) events_block(CTL);
    song.rec = 0;
    run_to(2); events_block(CTL);
    npb = sounding(&trk[1], pb); npc = sounding(&trk[0], pc);
    seq_stop(); events_block(CTL);
    if (nlb != 1u || npb != 1u || lb[0] != pb[0]) {
        if (verbose) printf("  bass: live %u (%u), played back %u (%u); step n %u: %u %u %u %u\n", lb[0], nlb, pb[0], npb,
               trk[0].step[2].n, trk[0].step[2].note[0], trk[0].step[2].note[1], trk[0].step[2].note[2], trk[0].step[2].note[3]);
        return 1;
    }
    if (npc != (nlc < 4u ? nlc : 4u)) { if (verbose) printf("  %u notes live, %u played back\n", nlc, npc); return 1; }
    for (i = 0; i < npc; i++) {                               /* nothing the keys did not play .. */
        for (j = 0; j < nlc && lc[j] != pc[i]; j++) ;
        if (j == nlc) { if (verbose) printf("  note %u was not played\n", pc[i]); return 1; }
    }
    for (i = 0; i < npc && (int32_t)pc[i] % 12 != rpc; i++) ;
    for (j = 0; j < npc && (int32_t)pc[j] % 12 != bpc; j++) ;
    if (i == npc || j == npc) { if (verbose) printf("  the root or the bass degree is missing\n"); return 1; }
    return 0;
}

int main(void)
{
    int bad = 0;
    {   uint32_t b, r, inv, bass, n = 0, miss = 0;             /* every chord the keys can ask for */
        for (b = 0; b < DEAF_TOP_NBTN; b++) {
            if (b == 10u) continue;                            /* (HOLD) */
            for (inv = 0; inv < 5u; inv++)
                for (bass = 0; bass < 4u; bass++) {
                    deaf_form_t f;
                    reset(); coral_boot();
                    coral_form_get(b, &f); f.inv = (int8_t)((int32_t)inv - 1); f.bass = (uint8_t)bass; coral_form_put(b, &f);
                    for (r = 0; r < 14u; r += 3u) {
                        int kr = key_of(DEAF_ROLE_ROOT, (int)r), kb = key_of(DEAF_ROLE_BUTTON, (int)b);
                        if (kr < 0 || kb < 0) continue;
                        step_clear(&trk[0].step[2]); trk[0].step[2].time = ST_REST;
                        n++;
                        miss += (uint32_t)once(1u << kr | 1u << kb, miss < 4u);
                    }
                }
        }
        printf("coral rec: %u chords played, recorded and played back\n", n);
        bad += check("every button, inversion, bass degree and root: the recorded chord has the bass the keys had, its root, no new note", n > 500u && !miss);
    }
    {   uint32_t a, r, miss = 0, n = 0; int o;                  /* the big chords, at every octave and BASS OCT */
        static const uint16_t ADD[4] = {DEAF_A_b7 | DEAF_A_9 | DEAF_A_13, DEAF_A_7 | DEAF_A_9, DEAF_A_b7 | DEAF_A_9 | DEAF_A_11, DEAF_A_6 | DEAF_A_9};
        for (o = -2; o <= 2; o++)
            for (a = 0; a < 4u; a++) {
                deaf_form_t f;
                reset(); coral_boot(); song.octave = (int8_t)o; chord_bassoct_c = (uint8_t)(a % 4u);
                coral_form_get(1, &f); f.type = a & 1u ? DEAF_T_MAJ : DEAF_T_MIN; f.add = ADD[a]; f.bass = (uint8_t)a; coral_form_put(1, &f);
                for (r = 0; r < 14u; r++) {
                    int kr = key_of(DEAF_ROLE_ROOT, (int)r);
                    if (kr < 0) continue;
                    step_clear(&trk[0].step[2]); trk[0].step[2].time = ST_REST;
                    n++; miss += (uint32_t)once(1u << kr | 1u << key_of(DEAF_ROLE_BUTTON, 1), miss < 4u);
                }
            }
        bad += check("five and six note chords, octaves -2..+2, BASS OCT 0..-3: the same", n > 200u && !miss);
    }
    {   uint8_t g[8]; uint32_t n;                              /* a pattern of before: rising notes, the bass under the lowest */
        step_t *s;
        reset(); s = &trk[0].step[2]; s->time = ST_NOTE; s->n = 4; s->note[0] = 60; s->note[1] = 64; s->note[2] = 67; s->note[3] = 71;
        bad += check("a step of rising notes says nothing about its bass", coral_dec(s) == -1);
        seq_start(); run_to(2); events_block(CTL);
        n = sounding(&trk[1], g);
        bad += check(".. its bass is the lowest note's, an octave or two down", n == 1u && g[0] % 12u == 0u && g[0] < 60u);
        seq_stop(); events_block(CTL);
        s->n = 3; s->note[3] = 0;
        bad += check("a triad of before: the same", coral_dec(s) == -1);
        s->n = 1; seq_start(); run_to(2); events_block(CTL);
        bad += check("a single note has no bass (the keys give it none)", sounding(&trk[1], g) == 0u);
        seq_stop(); events_block(CTL);
    }
    {   int k1 = key_of(DEAF_ROLE_ROOT, 7), k2 = key_of(DEAF_ROLE_ROOT, 9), b = key_of(DEAF_ROLE_BUTTON, 1);
        uint32_t i;                                            /* one chord into the next with no gap: they share notes */
        reset(); song.rec = 1; seq_start(); run_to(2);
        keys(1u << b | 1u << k1); run_to(4); keys(1u << b | 1u << k1 | 1u << k2); i = coral_n[0];
        run_to(6); keys(0); run_to(7);
        bad += check("legato: the second chord's step holds all of it, not only the new notes", trk[0].step[2].n >= 3u &&
                     trk[0].step[4].time == ST_NOTE && trk[0].step[4].n == (i < 4u ? i : 4u) && trk[0].step[3].time == ST_TIE && trk[0].step[5].time == ST_TIE);
        seq_stop(); song.rec = 0; keys(0);
    }
    {   uint8_t g[8]; uint32_t n; char nm[16];                 /* a fresh device */
        ui_power_on(); chord_cfg_c = 0; autosave_boot(1);
        for (n = 0; n < 400u; n++) { int32_t o[2 * CTL]; memset(o, 0, sizeof o); events_block(CTL); mix_block(o, CTL); }
        sound_name(&trk[0], nm);
        bad += check("first start: chords on track 1, on a sound for chords", trk[0].p[P_CHRD] == CH_CORAL && str_eq(nm, "DUSTY EP") && trk[0].engine == ENGI_FM6);
        sound_name(&trk[1], nm);
        bad += check("first start: the bass track has the 808", str_eq(nm, "808 BASS") && trk[1].engine == 0u);
        sound_name(&trk[2], nm);
        bad += check("first start: DEAF opens on the drums: track 3 TRAP KIT with its beat, selected, 140 BPM", str_eq(nm, "TRAP KIT") && trk[2].engine == ENGI_DRUM && !seq_is_empty(&trk[2]) && song.sel == 2u && song.g[G_BPM] == 140);
        song.sel = 0;                                           /* (the chords are track 1: SELECT it) */
        keys(1u << key_of(DEAF_ROLE_BUTTON, 1) | 1u << key_of(DEAF_ROLE_ROOT, 7));
        bad += check("first start: a chord sounds all its notes, and one bass note", sounding(&trk[0], g) >= 3u && sounding(&trk[1], g) == 1u);
        keys(0);
        set_engine_of(&trk[0], 0); apply_preset_to(&trk[0], 4);   /* ANALOG ACID, a legato sound */
        for (n = 0; n < 400u; n++) { int32_t o[2 * CTL]; memset(o, 0, sizeof o); events_block(CTL); mix_block(o, CTL); }
        keys(1u << key_of(DEAF_ROLE_BUTTON, 1) | 1u << key_of(DEAF_ROLE_ROOT, 7));
        bad += check("a mono sound plays the whole chord too", trk[0].p[P_VOICE] == V_LEGATO && sounding(&trk[0], g) >= 3u);
        keys(0);
    }
    {   persist_t pp; uint8_t g[8]; uint32_t full, n;           /* MENU > CHORD VOICING */
        deaf_form_t f;
        reset(); coral_form_get(1, &f); f.type = DEAF_T_MIN; f.add = DEAF_A_b7 | DEAF_A_9; coral_form_put(1, &f);
        keys(1u << key_of(DEAF_ROLE_BUTTON, 1) | 1u << key_of(DEAF_ROLE_ROOT, 7)); full = sounding(&trk[0], g); keys(0);
        menu_put(MI_VOICING, 1);
        keys(1u << key_of(DEAF_ROLE_BUTTON, 1) | 1u << key_of(DEAF_ROLE_ROOT, 7)); n = sounding(&trk[0], g);
        bad += check("VOICING SHELL: a minor ninth is its root, third and seventh", full == 5u && n == 3u && (g[1] - g[0]) % 12 != 7 && (g[2] - g[0]) % 12 != 7);
        n = sounding(&trk[1], g); keys(0);
        bad += check(".. over the same bass, and every note ends", n == 1u && !sounding(&trk[0], g) && !sounding(&trk[1], g));
        memset(&pp, 0, sizeof pp); settings_export(&pp); chord_cfg_c = 0; settings_import(&pp, sizeof pp);
        bad += check(".. saved with the settings", menu_get(MI_VOICING) == 1u);
        step_clear(&trk[0].step[2]); trk[0].step[2].time = ST_REST;
        bad += check(".. recorded and played back as played", !once(1u << key_of(DEAF_ROLE_BUTTON, 1) | 1u << key_of(DEAF_ROLE_ROOT, 7), 1));
        menu_put(MI_VOICING, 0);
    }
    {   persist_t pp; uint32_t i, j, late = 0, lo = 255u, hi = 0, same = 0, n = 0, maxl = 0, ph = 0xFFu; /* DEAF HUMANIZE, CHOKE, 16 LEVELS: rows, saved, behaviour */
        reset();
        menu_put(MI_HUMAN, 4); menu_put(MI_CHOKE, 2); menu_put(MI_LEVELS, 3);
        memset(&pp, 0, sizeof pp); settings_export(&pp); human_c = choke_c = levels_c = 0; settings_import(&pp, sizeof pp);
        bad += check("HUMANIZE 40 %, CHOKE HATS+SNR, 16 LEVELS CLAP: saved with the settings", menu_get(MI_HUMAN) == 4u && menu_get(MI_CHOKE) == 2u && menu_get(MI_LEVELS) == 3u);
        memset(&pp, 0, sizeof pp); settings_export(&pp); pp.favorites.factory[12][30] = 0; settings_import(&pp, sizeof pp);
        bad += check(".. older settings: OFF, HATS", menu_get(MI_HUMAN) == 0u && menu_get(MI_CHOKE) == 0u);
        menu_put(MI_LEVELS, 0);
        for (i = 0; i < 2000u; i++) { uint32_t v; human_c = 0; if (human_vel(100) != 100u) same++; human_c = 10; v = human_vel(100); n += v; if (v < lo) lo = v; if (v > hi) hi = v; }
        human_c = 0;
        bad += check("HUMANIZE velocity: OFF keeps it exactly; 100 % moves it within 70 .. 127 and around 100 (never 0)", !same && lo >= 70u && hi <= 127u && lo < 80u && hi > 120u && n / 2000u > 90u && n / 2000u < 110u);
        for (i = 0; i < NSTEP; i++) { step_clear(&trk[1].step[i]); trk[1].step[i].time = ST_NOTE; trk[1].step[i].n = 1; trk[1].step[i].note[0] = 48; trk[1].step[i].vel = 100; }
        trk[1].p[P_SLEN] = 16; trk[1].p[P_SQNT] = 1; song.g[G_BPM] = 120; song.g[G_SWING] = 0;
        for (j = 0; j < 2u; j++) {                         /* OFF: no step is late; 100 %: some are, none by more than 1/4 of a step */
            human_c = j ? 10u : 0u;
            song.rec = 0; seq_start();
            for (i = 0; i < 6000u; i++) {
                events_block(CTL);
                if (trk[1].seq_idx != ph) { ph = trk[1].seq_idx; if (trk[1].nd_late != ND_NONE) { late++; if (trk[1].nd_late > maxl) maxl = trk[1].nd_late; } }
            }
            seq_stop();
            if (!j) { bad += check("HUMANIZE OFF: every step plays on its start", late == 0u); late = 0; ph = 0xFFu; }
        }
        human_c = 0;
        bad += check("HUMANIZE 100 %: steps play late (some), never by more than 1/4 of a step, never early", late > 10u && maxl > 1u && maxl < 44100u * 60u / 480u / 4u);
        song.sel = 0; set_engine_of(&trk[2], ENGI_DRUM); apply_preset_to(&trk[2], 0);
        for (j = 0; j < 2u; j++) {                         /* CHOKE: a clap after a snare */
            drum_lane_t *K;
            choke_c = j ? 2u : 0u;
            { int32_t mo[2 * CTL]; input_on(&trk[2], 38, 110); for (i = 0; i < 4u; i++) mix_block(mo, CTL); }
            input_on(&trk[2], 39, 110);
            K = drum_kit_of(&trk[2]);
            if (!j) bad += check("CHOKE HATS: a clap leaves the snare ringing", K[DV_SNARE].v.choke == 0u);
            else bad += check("CHOKE HATS+SNR: a clap cuts the snare off", K[DV_SNARE].v.choke == 1u);
            for (i = 0; i < 400u; i++) events_block(CTL);
        }
        choke_c = 0;
    }
    {   persist_t pp;                                          /* MENU > AUDIO PUMP, PUMP REL: saved with the settings */
        menu_put(MI_PUMP, 7); menu_put(MI_PUMPREL, 4);
        memset(&pp, 0, sizeof pp); settings_export(&pp); pump_depth_c = 0; pump_rel_c = 0; settings_import(&pp, sizeof pp);
        bad += check("PUMP 70 %, REL 320 ms: saved with the settings", menu_get(MI_PUMP) == 7u && menu_get(MI_PUMPREL) == 4u);
        memset(&pp, 0, sizeof pp); settings_export(&pp); pp.favorites.factory[13][26] = pp.favorites.factory[13][27] = 0; settings_import(&pp, sizeof pp);
        bad += check(".. older settings: OFF, 150 ms", menu_get(MI_PUMP) == 0u && menu_get(MI_PUMPREL) == 2u);
    }
    {   uint32_t i, a = 1u << key_of(DEAF_ROLE_BUTTON, 1) | 1u << key_of(DEAF_ROLE_ROOT, 7);   /* STEP REC on SEQ > STEP */
        const step_t *s = &trk[0].step[0];
        static project_store_t st; static project_t q;
        reset(); go_title("STEP"); song.seq_mode = 1; song.rec = 1; ui.cursor = 0; ui.entry_open = 0;
        host_notes = fm1_in.notes = a; frame(); events_block(CTL); frame();
        bad += check("STEP REC: the keys' chord goes into the cursor step whole, its button's key writes nothing", s->n >= 3u && s->time == ST_NOTE &&
                     coral_dec(s) >= 0 && s->n == (coral_n[0] < 4u ? coral_n[0] : 4u) && ui.cursor == 0u);
        for (i = 0; i < s->n; i++) { uint32_t j; for (j = 0; j < coral_n[0] && coral_on[0][j] != s->note[i]; j++) ; if (j == coral_n[0]) break; }
        bad += check(".. only notes that sound", i == s->n);
        fm1_in.notes = 0; frame(); events_block(CTL); frame();
        bad += check(".. letting go moves on one step", ui.cursor == 1u && s->n >= 3u);
        project_capture(&q);
        bad += check("a project keeps how the chord was played", proj_pack(&st, &q) && (memset(&q, 0, sizeof q), proj_import(&q, &st, sizeof st)) &&
                     !memcmp(q.t[0].step[0].note, s->note, 4u) && q.t[0].step[0].n == s->n && coral_dec(&q.t[0].step[0]) == coral_dec(s));
    }
    {   uint32_t i;                                      /* CORAL HOME's knobs: the settings, once the hand is off */
        reset(); ui.home = 1; ui.force = 1; ui_home_view = 0; frame(); set_later.on = 0;
        turn(EN_K1, 1);
        for (i = 0; i < 6u; i++) { turn(EN_K1, i & 1u ? 1 : -1); }
        bad += check("QUANTIZE turned on HOME: no save per detent, one to come", set_later.on);
        set_later.on = 0; turn(EN_ALGO, 1);
        bad += check("ALGORITHM: the same", set_later.on);
        set_later.on = 0; coral_ed_f = 1; turn(EN_K1, 1);
        bad += check("the chord editor's knobs: the same", set_later.on);
        coral_ed_f = 0; set_later.on = 0; turn(EN_K2, 1);
        bad += check("KEY belongs to the project: no settings save at all", !set_later.on);
    }
    printf(bad ? "coral rec: %d FAILED\n" : "coral rec: all ok\n", bad);
    return bad != 0;
}
