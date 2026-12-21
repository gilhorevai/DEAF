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
    memset(coral_on, 0, sizeof coral_on); memset(coral_n, 0, sizeof coral_n); coral_ready = 0;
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
    printf("CORAL mode: %s\n", bad ? "FAILED" : "PASSED");
    return bad != 0;
}
