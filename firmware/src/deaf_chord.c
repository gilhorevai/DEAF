/* SPDX-License-Identifier: GPL-3.0-only
 * CoralFlower: the chord input model (deaf_chord.h).
 * DEAF port: from CoralFlower 8.0.2 by FicusFicusov (cf_chord.c), a fork of ChoralRoot FM-1 by Quixotic7, both
 * GPL-3.0-only. Code unchanged except the cf_ / CF_ / cfc_ prefixes, renamed deaf_ / DEAF_ / deafc_ so the
 * symbols cannot meet Felucca's in its single-unit build. DEAF is GPL-3.0-only. */
#include "deaf_chord.h"

static const uint8_t IS_UPPER_PC[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};

int deaf_key_is_upper(int key) { return key >= 0 && key < DEAF_NKEYS && IS_UPPER_PC[(53 + key) % 12]; }

static int deafc_upper_index(int key)
{
    int k, n = 0;
    for (k = 0; k < key; k++)
        n += deaf_key_is_upper(k);
    return n;
}
static int deafc_lower_index(int key) { return key - deafc_upper_index(key); }

int deaf_key_role(int algo, int key, int *index)
{
    int up, idx;
    if (key < 0 || key >= DEAF_NKEYS)
        return DEAF_ROLE_NONE;
    up = deaf_key_is_upper(key);
    idx = up ? deafc_upper_index(key) : deafc_lower_index(key);
    if (algo == DEAF_ALG_TOP || algo == DEAF_ALG_TOP_LOCK) {
        if (index)
            *index = idx;
        return up ? DEAF_ROLE_BUTTON : DEAF_ROLE_ROOT;
    }
    if (up && idx < 3) {
        if (index)
            *index = idx;
        return DEAF_ROLE_BUTTON;
    }
    if (!up && idx < 4) {
        if (index)
            *index = 3 + idx;
        return DEAF_ROLE_BUTTON;
    }
    if (index)
        *index = key;
    return DEAF_ROLE_ROOT;
}

static int deafc_is_lock(int algo) { return algo == DEAF_ALG_TOP_LOCK || algo == DEAF_ALG_SIDE_LOCK; }
static int deafc_is_top(int algo) { return algo == DEAF_ALG_TOP || algo == DEAF_ALG_TOP_LOCK; }
static int deafc_clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

int deaf_key_root_note(const deaf_chord_cfg_t *cfg, int key)
{
    int idx, n;
    if (key >= DEAF_KEY_EXT && key < DEAF_KEY_EXT + 128) {   /* a root from outside: where the FM-1's key of that name
                                                          * sounds (its octave too), snapped as a piano key */
        n = key - DEAF_KEY_EXT;
        if (cfg->quantize != DEAF_Q_OFF)
            n = deaf_snap(cfg->scale, cfg->tonic, n, !IS_UPPER_PC[n % 12]);
        return deafc_clampi(n + 12 * (cfg->octave + DEAF_OCT_BASE), 0, 127);
    }
    if (deaf_key_role(cfg->algo, key, &idx) != DEAF_ROLE_ROOT)
        return -1;
    if (deafc_is_top(cfg->algo)) {
        /* the lower keys: the tonic on the fifth key, one semitone (Quantize Off) or one scale step a key */
        if (cfg->quantize == DEAF_Q_OFF) {
            n = 60 + (idx - 4);
        } else {
            int tonic_note = 60 + cfg->tonic - (cfg->tonic > 6 ? 12 : 0);
            n = tonic_note + deaf_scale_step(cfg->scale, idx - 4);
        }
    } else {
        /* a piano: the key's own pitch, snapped into the scale (white keys up, black keys down on a tie) */
        n = 53 + key;
        if (cfg->quantize != DEAF_Q_OFF)
            n = deaf_snap(cfg->scale, cfg->tonic, n, !deaf_key_is_upper(key));
    }
    return deafc_clampi(n + 12 * (cfg->octave + DEAF_OCT_BASE), 0, 127);
}

static const deaf_form_t OFF_FORM = {DEAF_T_NONE, DEAF_OFF_ADD, 0, 0};

const deaf_form_t *deaf_button_form(const deaf_chord_cfg_t *cfg, int btn)
{
    if (deafc_is_top(cfg->algo))
        return &cfg->top[btn >= 0 && btn < DEAF_TOP_NBTN ? btn : 0];
    return &cfg->side[btn >= 0 && btn < DEAF_SIDE_NBTN ? btn : 0];
}

/* Off is a form, not a place: the Top button that holds it is HOLD (since 0.5; it played single notes before),
 * wherever it is (the default puts it on the last upper key; a settings record from before keeps it on the first) */
int deaf_is_off(const deaf_chord_cfg_t *cfg, int btn)
{
    return deafc_is_top(cfg->algo) && btn >= 0 && btn < DEAF_TOP_NBTN && cfg->top[btn].add == DEAF_OFF_ADD;
}

static uint16_t deafc_off_mask(const deaf_chord_cfg_t *cfg)
{
    uint16_t m = 0;
    int b;
    for (b = 0; b < DEAF_TOP_NBTN; b++)
        if (deaf_is_off(cfg, b))
            m |= (uint16_t)(1u << b);
    return m;
}

void deaf_chord_defaults(deaf_chord_cfg_t *cfg)
{
    /* the upper keys in their groups of 3 2 3 2 1: M6 M7 M9 | s2 s4 | m6 m7 m9 | M m | Off (the owner's order) */
    static const deaf_form_t TOP[DEAF_TOP_NBTN] = {
        {DEAF_T_MAJ, DEAF_A_6, 0, 0}, {DEAF_T_MAJ, DEAF_A_7, 0, 0}, {DEAF_T_MAJ, DEAF_A_9, 0, 0},
        {DEAF_T_SUS2, 0, 0, 0}, {DEAF_T_SUS4, 0, 0, 0},
        {DEAF_T_MIN, DEAF_A_6, 0, 0}, {DEAF_T_MIN, DEAF_A_b7, 0, 0}, {DEAF_T_MIN, DEAF_A_9, 0, 0},
        {DEAF_T_MAJ, 0, 0, 0}, {DEAF_T_MIN, 0, 0, 0},
        {DEAF_T_NONE, DEAF_OFF_ADD, 0, 0},
    };
    static const deaf_form_t SIDE[DEAF_SIDE_NBTN] = {
        {DEAF_T_MAJ, 0, 0, 0}, {DEAF_T_MIN, 0, 0, 0}, {DEAF_T_DIM, 0, 0, 0},
        {DEAF_T_SUS2, 0, 0, 0}, {DEAF_T_SUS4, 0, 0, 0}, {DEAF_T_NONE, DEAF_A_b7, 0, 0}, {DEAF_T_NONE, DEAF_A_9, 0, 0},
    };
    int i;
    cfg->algo = DEAF_ALG_TOP_LOCK;                 /* (the first on the ALGORITHM knob: cf_ui.c) */
    cfg->quantize = DEAF_Q_BASIC;                  /* (a chord button plays its own type on any root; the owner, 2026-10-21:
                                                  * "квантайз я бы на бейсик поставил всё же по-умолчанию", after Full
                                                  * since 2026-10-18) */
    cfg->tonic = 0;
    cfg->scale = DEAF_SC_MAJOR;
    cfg->octave = 0;
    for (i = 0; i < DEAF_TOP_NBTN; i++)
        cfg->top[i] = TOP[i];
    for (i = 0; i < DEAF_SIDE_NBTN; i++)
        cfg->side[i] = SIDE[i];
}

/* ------------------------------------------------------------------- merge --- */
static int deafc_is_typed(int t) { return t == DEAF_T_MAJ || t == DEAF_T_MIN || t == DEAF_T_DIM || t == DEAF_T_AUG || t == DEAF_T_POWER; }

deaf_form_t deaf_merge_forms(const deaf_form_t *forms, int n)
{
    deaf_form_t r = {DEAF_TYPE_DEFAULT, 0, 0, 0};
    int count[DEAF_NTYPES], last[DEAF_NTYPES], i, win = -1, sus2 = 0, sus4 = 0, src = -1;
    for (i = 0; i < DEAF_NTYPES; i++) {
        count[i] = 0;
        last[i] = -1;
    }
    for (i = 0; i < n; i++) {
        int t = forms[i].type;
        if (t < DEAF_NTYPES) {
            count[t]++;
            last[t] = i;
        }
    }
    /* the type held most wins; on a tie the one pressed last */
    for (i = 0; i < DEAF_NTYPES; i++)
        if (deafc_is_typed(i) && count[i] &&
            (win < 0 || count[i] > count[win] || (count[i] == count[win] && last[i] > last[win])))
            win = i;
    for (i = 0; i < n; i++) {
        int t = forms[i].type;
        if (win >= 0 && deafc_is_typed(t) && t != win)
            continue;                         /* incompatible with the winners: left out */
        if (t == DEAF_T_SUS2)
            sus2 = 1;
        if (t == DEAF_T_SUS4)
            sus4 = 1;
        r.add |= forms[i].add;
        /* inversion and bass degree: from the last typed (or sus) form pressed, else the last one */
        if (t != DEAF_T_NONE || src < 0 || forms[src].type == DEAF_T_NONE)
            src = i;
    }
    if (win >= 0) {
        r.type = (uint8_t)win;
        if (sus2)
            r.add |= DEAF_A_2;                  /* a sus with a third: an added 2nd / 4th (Madd4, m(add2)) */
        if (sus4)
            r.add |= DEAF_A_4;
    } else if (sus2 && sus4) {
        r.type = DEAF_T_SUS2;
        r.add |= DEAF_A_4;
    } else if (sus2) {
        r.type = DEAF_T_SUS2;
    } else if (sus4) {
        r.type = DEAF_T_SUS4;
    }
    if (src >= 0) {
        r.inv = forms[src].inv;
        r.bass = forms[src].bass;
    }
    return r;
}

/* ------------------------------------------------------------------- state --- */
void deaf_chord_init(deaf_chord_t *c, const deaf_chord_cfg_t *cfg)
{
    uint8_t *p = (uint8_t *)c;
    unsigned i;
    for (i = 0; i < sizeof(*c); i++)
        p[i] = 0;
    c->cfg = *cfg;
    c->out.bass_pc = -1;
}

void deaf_chord_reset(deaf_chord_t *c)
{
    c->held = c->gesture = c->locked = 0;
    c->toggle = 0;
    c->nroots = 0;
    c->hold = 0;
}

static uint16_t deafc_effective(const deaf_chord_t *c)
{
    if (!deafc_is_lock(c->cfg.algo))
        return c->held;
    return c->held ? c->gesture : c->locked;
}

static void deafc_sort_u8(uint8_t *a, int n)
{
    int i, j;
    for (i = 1; i < n; i++) {
        uint8_t v = a[i];
        for (j = i - 1; j >= 0 && a[j] > v; j--)
            a[j + 1] = a[j];
        a[j + 1] = v;
    }
}

/* the lit buttons are the ones in the chord: a major button and a minor one never join (the type held most wins, on a
 * tie the last pressed: deaf_merge_forms), a sus or a single degree joins either; one left out goes dark */
static uint16_t deafc_used(const deaf_chord_t *c, uint16_t eff, int nb)
{
    deaf_form_t held[DEAF_TOP_NBTN], f;
    int order[DEAF_TOP_NBTN], nh = 0, b, i, j;
    uint16_t used = 0;
    for (b = 0; b < nb; b++)
        if ((eff >> b) & 1u)
            order[nh++] = b;
    for (i = 1; i < nh; i++) {
        int v = order[i];
        for (j = i - 1; j >= 0 && c->stamp[order[j]] > c->stamp[v]; j--)
            order[j + 1] = order[j];
        order[j + 1] = v;
    }
    for (i = 0; i < nh; i++)
        held[i] = *deaf_button_form(&c->cfg, order[i]);
    f = deaf_merge_forms(held, nh);
    for (i = 0; i < nh; i++)
        if (!deafc_is_typed(held[i].type) || held[i].type == f.type)
            used |= (uint16_t)(1u << order[i]);
    return used;
}

static int deafc_any_down(const deaf_chord_t *c)  /* a root key physically down */
{
    int i;
    for (i = 0; i < c->nroots; i++)
        if (c->root_down[i])
            return 1;
    return 0;
}

static int deafc_resolve(deaf_chord_t *c)
{
    deaf_chord_out_t o = c->out, *old = &c->out;
    const deaf_chord_cfg_t *g = &c->cfg;
    uint16_t eff = deafc_effective(c), use, off;
    int i, nb = deafc_is_top(g->algo) ? DEAF_TOP_NBTN : DEAF_SIDE_NBTN, changed;
    /* the lights show the buttons; the notes come from `play`, which follows them except while kept (deafc_root takes
     * them) */
    if (!(c->keep && c->nroots && !c->bare && (!c->hold || deafc_any_down(c))))
        c->play = eff;                            /* (HOLD with no key down: a type tapped changes the held chord) */
    use = c->play;
    off = deafc_is_top(g->algo) ? deafc_off_mask(g) : 0u;
    /* single notes: Off held, or no chord button at all (the owner's rule, 2026-10-15: keys alone play notes, as many
     * as are held; a chord sounds only while a chord button is down, or latched in Lock) */
    o.single = (uint8_t)((use & off) != 0 || use == 0);
    o.buttons = (eff & off) ? eff : deafc_used(c, eff, nb);
    o.sounding = c->nroots > 0;
    o.hold = c->hold;
    if (!o.sounding) {
        o.n = 0;
    } else if (o.single) {
        int k = 0, j;
        for (i = 0; i < c->nroots && k < DEAF_MAX_NOTES; i++) {
            int nt = deaf_key_root_note(g, c->root_key[i]);
            for (j = 0; j < k && o.note[j] != nt; j++)
                ;
            if (nt >= 0 && j == k)
                o.note[k++] = (uint8_t)nt;
        }
        deafc_sort_u8(o.note, k);
        o.n = (uint8_t)k;
        o.root_note = (uint8_t)deaf_key_root_note(g, c->root_key[c->nroots - 1]);
        o.root_pc = (uint8_t)(o.root_note % 12);
        o.mask = 1u;
        o.type = DEAF_T_NONE;
        o.bass_pc = (int8_t)o.root_pc;
        o.inv = 0;
        o.form = OFF_FORM;
    } else {
        deaf_form_t held[DEAF_TOP_NBTN], f;
        int order[DEAF_TOP_NBTN], nh = 0, b, j, base, inv;
        uint32_t mask;
        /* the buttons in press order, oldest first */
        for (b = 0; b < nb; b++)
            if ((use >> b) & 1u)
                order[nh++] = b;
        for (i = 1; i < nh; i++) {
            int v = order[i];
            for (j = i - 1; j >= 0 && c->stamp[order[j]] > c->stamp[v]; j--)
                order[j + 1] = order[j];
            order[j + 1] = v;
        }
        for (i = 0; i < nh; i++)
            held[i] = *deaf_button_form(g, order[i]);
        f = deaf_merge_forms(held, nh);
        o.root_note = (uint8_t)deaf_key_root_note(g, c->root_key[c->nroots - 1]);
        o.root_pc = (uint8_t)(o.root_note % 12);
        if (f.type == DEAF_TYPE_DEFAULT) {
            mask = g->quantize == DEAF_Q_OFF ? deaf_form_mask(&(deaf_form_t){DEAF_T_MAJ, 0, 0, 0})
                                           : deaf_diatonic_mask(g->scale, g->tonic, o.root_pc, 3);
            {
                deaf_form_t only_adds = {DEAF_T_NONE, f.add, 0, 0};
                mask |= deaf_form_mask(&only_adds);
            }
        } else {
            mask = deaf_form_mask(&f);
        }
        if (g->quantize == DEAF_Q_FULL || (g->quantize == DEAF_Q_BASIC && f.type == DEAF_TYPE_DEFAULT && f.add))
            mask = deaf_mask_snap(mask, o.root_pc, g->scale, g->tonic);
        base = o.root_note;
        inv = f.inv < 0 ? 0 : f.inv;
        if (f.inv == DEAF_INV_AUTO) {
            int a = deaf_auto_inversion(o.root_note, mask, c->prev, c->prev_n), nt;
            int8_t t[12];
            nt = deaf_mask_tones(mask, t);
            if (a >= nt) {
                base -= 12;
                inv = a - nt;
            } else {
                inv = a;
            }
        }
        o.n = (uint8_t)deaf_voice(base, mask, inv, o.note);
        o.mask = mask;
        o.type = (uint8_t)deaf_mask_type(mask);
        o.inv = (uint8_t)inv;
        o.bass_pc = (int8_t)deaf_bass_pc(o.root_pc, mask, f.bass);
        o.form = f;
    }
    changed = o.sounding != old->sounding || o.single != old->single || o.n != old->n ||
              o.bass_pc != old->bass_pc || o.buttons != old->buttons || o.hold != old->hold;
    for (i = 0; !changed && i < o.n; i++)
        changed = o.note[i] != old->note[i];
    if (changed)
        o.serial = old->serial + 1u;
    c->out = o;
    if (o.sounding && !o.single && o.n) {
        c->prev_n = o.n;
        for (i = 0; i < o.n; i++)
            c->prev[i] = o.note[i];
    }
    return changed;
}

void deaf_chord_config(deaf_chord_t *c, const deaf_chord_cfg_t *cfg)
{
    if (cfg->algo != c->cfg.algo) {
        c->held = c->gesture = c->locked = 0;
        c->toggle = 0;
        c->nroots = 0;
        c->hold = 0;                              /* (Side has no HOLD key: nothing held over) */
    }
    c->cfg = *cfg;
    deafc_resolve(c);
}

static void deafc_button(deaf_chord_t *c, int btn, int down)
{
    uint16_t bit = (uint16_t)(1u << btn);
    if (down) {
        if (deafc_is_lock(c->cfg.algo)) {
            if (!c->held) {                   /* a new press: it replaces the latch */
                c->toggle = (uint8_t)(c->locked == bit);
                c->gesture = bit;
            } else {
                c->gesture |= bit;
                c->toggle = 0;
            }
        }
        c->held |= bit;
        c->stamp[btn] = ++c->clock;
    } else {
        c->held &= (uint16_t)~bit;
        if (deafc_is_lock(c->cfg.algo) && !c->held) {
            c->locked = c->toggle ? 0 : c->gesture;
            c->gesture = 0;
            c->toggle = 0;
        }
    }
}

/* HOLD tapped: on, or off (the roots kept only by it go; the keys still down stay) */
static void deafc_hold(deaf_chord_t *c)
{
    int i, k = 0;
    c->hold = (uint8_t)!c->hold;
    if (c->hold)
        return;
    for (i = 0; i < c->nroots; i++)
        if (c->root_down[i]) {
            c->root_key[k] = c->root_key[i];
            c->root_down[k++] = 1;
        }
    c->nroots = (uint8_t)k;
}

static void deafc_root(deaf_chord_t *c, int key, int down)
{
    int i, k = 0;
    if (!down && c->hold) {                       /* (HOLD: the root stays, no longer down) */
        for (i = 0; i < c->nroots; i++)
            if (c->root_key[i] == key)
                c->root_down[i] = 0;
        return;
    }
    if (down && c->hold && !deafc_any_down(c))
        c->nroots = 0;                            /* (HOLD: a press with no key down replaces what it held) */
    for (i = 0; i < c->nroots; i++)
        if (c->root_key[i] != key) {
            c->root_down[k] = c->root_down[i];
            c->root_key[k++] = c->root_key[i];
        }
    c->nroots = (uint8_t)k;
    if (down) {
        if (c->nroots >= DEAF_MAX_ROOTS) {
            for (i = 1; i < c->nroots; i++) {
                c->root_key[i - 1] = c->root_key[i];
                c->root_down[i - 1] = c->root_down[i];
            }
            c->nroots--;
        }
        c->root_down[c->nroots] = 1;
        c->root_key[c->nroots++] = (uint8_t)key;
        c->play = deafc_effective(c);           /* (a root down: the chord takes the latch as it is now) */
        c->bare = !c->play;                   /* (no button with it: the buttons pressed now apply at once) */
    }
}

int deaf_chord_key(deaf_chord_t *c, int key, int down)
{
    int idx, role = deaf_key_role(c->cfg.algo, key, &idx);
    if (key >= DEAF_KEY_EXT && key < DEAF_KEY_EXT + 128) {
        deafc_root(c, key, down);                   /* (a root from outside: NOTES IN Roots) */
        return deafc_resolve(c);
    }
    if (role == DEAF_ROLE_BUTTON && deaf_is_off(&c->cfg, idx)) {
        if (down)
            deafc_hold(c);                          /* (HOLD: a tap; never a chord button, nor in the latch) */
    } else if (role == DEAF_ROLE_BUTTON)
        deafc_button(c, idx, down);
    else if (role == DEAF_ROLE_ROOT)
        deafc_root(c, key, down);
    else
        return 0;
    return deafc_resolve(c);
}
