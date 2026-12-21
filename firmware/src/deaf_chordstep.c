/* SPDX-License-Identifier: GPL-3.0-only
 * DEAF: the CHORD track's step encoding and the chord a step is built from (deaf_chordstep.h). Built on CoralFlower's
 * theory (deaf_theory.c, from CoralFlower by FicusFicusov / ChoralRoot by Quixotic7, GPL-3.0-only). */
#include "deaf_chordstep.h"

static int deafcs_pc(int v) { return ((v % 12) + 12) % 12; }

static const struct { uint8_t type; uint16_t add; uint8_t dia; char name[4]; } DEAF_CT_TAB[DEAF_NCT] = {
    [DEAF_CT_DIA] = {DEAF_T_NONE, 0, 3, "DIA"},
    [DEAF_CT_DIA7] = {DEAF_T_NONE, 0, 4, "DI7"},
    [DEAF_CT_MAJ] = {DEAF_T_MAJ, 0, 0, "maj"},
    [DEAF_CT_MIN] = {DEAF_T_MIN, 0, 0, "min"},
    [DEAF_CT_DOM7] = {DEAF_T_MAJ, DEAF_A_b7, 0, "7"},
    [DEAF_CT_SUS2] = {DEAF_T_SUS2, 0, 0, "su2"},
    [DEAF_CT_SUS4] = {DEAF_T_SUS4, 0, 0, "su4"},
    [DEAF_CT_MAJ6] = {DEAF_T_MAJ, DEAF_A_6, 0, "6"},
    [DEAF_CT_ADD9] = {DEAF_T_MAJ, DEAF_A_9, 0, "ad9"},
    [DEAF_CT_MAJ7] = {DEAF_T_MAJ, DEAF_A_7, 0, "M7"},
    [DEAF_CT_MIN7] = {DEAF_T_MIN, DEAF_A_b7, 0, "m7"},
    [DEAF_CT_MIN6] = {DEAF_T_MIN, DEAF_A_6, 0, "m6"},
    [DEAF_CT_MAJ9] = {DEAF_T_MAJ, DEAF_A_7 | DEAF_A_9, 0, "M9"},
    [DEAF_CT_MIN9] = {DEAF_T_MIN, DEAF_A_b7 | DEAF_A_9, 0, "m9"},
    [DEAF_CT_DIM] = {DEAF_T_DIM, 0, 0, "dim"},
    [DEAF_CT_AUG] = {DEAF_T_AUG, 0, 0, "aug"},
    [DEAF_CT_POWER] = {DEAF_T_POWER, 0, 0, "5"},
};

deaf_form_t deaf_cs_type_form(int type, int *dia)
{
    deaf_form_t f = {DEAF_T_MAJ, 0, 0, 0};
    if (type >= 0 && type < DEAF_NCT) {
        f.type = DEAF_CT_TAB[type].type;
        f.add = DEAF_CT_TAB[type].add;
    }
    if (dia)
        *dia = type >= 0 && type < DEAF_NCT ? DEAF_CT_TAB[type].dia : 0;
    return f;
}

const char *deaf_cs_type_name(int type) { return type >= 0 && type < DEAF_NCT ? DEAF_CT_TAB[type].name : "?"; }

/* what a tone gives up first when a chord has more than 4: lower ranks go first; the root never */
static int deafcs_rank(int iv)
{
    switch (deafcs_pc(iv)) {
    case 0: return 99;     /* the root */
    case 7: return 0;      /* the perfect fifth */
    case 2: return 2;      /* the 9th (an added 2nd) */
    case 5: return 3;      /* the 11th (an added 4th) */
    default: return 4;     /* the 3rd, the 7th, the 6th / 13th, altered tones: kept longest */
    }
}

int deaf_cs_reduce(const uint8_t *notes, int n, int root_pc, uint8_t out[DEAF_CS_NOTES])
{
    uint8_t v[DEAF_MAX_NOTES], keep[DEAF_MAX_NOTES];
    int i, j, m = 0, left, k = 0;
    if (!notes || n <= 0)
        return 0;
    for (i = 0; i < n && m < DEAF_MAX_NOTES; i++)       /* (copied first: out may be notes) */
        v[m++] = notes[i];
    for (i = 0; i < m; i++)
        keep[i] = 1;
    left = m;
    if (left > DEAF_CS_NOTES)                            /* 1. the fifth (every copy of it) */
        for (i = m - 1; i >= 0 && left > DEAF_CS_NOTES; i--)
            if (deafcs_pc(v[i] - root_pc) == 7) {
                keep[i] = 0;
                left--;
            }
    for (i = m - 1; i > 0 && left > DEAF_CS_NOTES; i--) /* 2. a pitch class already lower down (the upper copy) */
        if (keep[i])
            for (j = 0; j < i; j++)
                if (keep[j] && deafcs_pc(v[j]) == deafcs_pc(v[i])) {
                    keep[i] = 0;
                    left--;
                    break;
                }
    while (left > DEAF_CS_NOTES) {                       /* 3. the 9th, the 11th, then the highest */
        int at = -1, r = 100;
        for (i = m - 1; i >= 0; i--)
            if (keep[i] && deafcs_rank(v[i] - root_pc) < r) {
                r = deafcs_rank(v[i] - root_pc);
                at = i;
            }
        if (at < 0 || r >= 99)                           /* (only roots left: drop the highest) */
            for (at = m - 1; at > 0 && !keep[at]; at--)
                ;
        keep[at] = 0;
        left--;
    }
    for (i = 0; i < m; i++)
        if (keep[i])
            out[k++] = v[i];
    return k;
}

/* ------------------------------------------------------------- shell voicings --- */
static int deafcs_lift(int iv, int above)   /* the lowest iv + 12k that is over `above` */
{
    while (iv <= above)
        iv += 12;
    return iv;
}

/* the offsets (from the root) of a shell, low to high, written to off[3]; form 0 = A, 1 = B. Returns how many */
static int deafcs_shell_offsets(uint32_t mask, int form, int rootless, int off[3])
{
    uint32_t pcm = (mask | (mask >> 12)) & 0xFFFu;
    int t = -1, sv = -1, e = -1, n = 0, i, j;
    if (pcm & (1u << 4)) t = 4;                          /* the 3rd (or the sus tone) */
    else if (pcm & (1u << 3)) t = 3;
    else if (pcm & (1u << 5)) t = 5;
    else if (pcm & (1u << 2)) t = 2;
    if (pcm & (1u << 11)) sv = 11;                       /* the 7th, else the colour tone */
    else if (pcm & (1u << 10)) sv = 10;
    else if (pcm & (1u << 9)) sv = 9;
    else if (t != 2 && (pcm & (1u << 2))) sv = 2;        /* an added 9th */
    else if (pcm & (1u << 7)) sv = 7;
    else if (pcm & (1u << 6)) sv = 6;
    else if (pcm & (1u << 8)) sv = 8;
    if (rootless) {
        if ((t == 3 || t == 4) && sv != 2)
            e = 2;                                       /* the 9th */
        if (e < 0 || e == sv) {
            e = (pcm & (1u << 7)) ? 7 : (pcm & (1u << 6)) ? 6 : (pcm & (1u << 8)) ? 8 : -1;
            if (e == sv)
                e = -1;
        }
    }
    if (t < 0 && sv < 0)
        return 0;
    if (form == 0) {                                     /* A: [R] 3 7 [9]: each tone over the one before */
        int seq[4], m = 0, prev = -1;
        if (!rootless) seq[m++] = 0;
        if (t >= 0) seq[m++] = t;
        if (sv >= 0) seq[m++] = sv;
        if (rootless && e >= 0) seq[m++] = e;
        for (i = 0; i < m; i++) {
            prev = i == 0 ? seq[0] : deafcs_lift(seq[i], prev);
            off[n++] = prev;
        }
    } else {                                             /* B: [R] 7 3 (and the 9th), the 7th at the bottom */
        int hi[2], h = 0, base = sv >= 0 ? sv : t;
        if (base < 5 && t >= 0 && sv >= 0)               /* (a 9th goes over the octave) */
            base += 12;
        if (!rootless) off[n++] = 0;
        off[n++] = base;
        if (sv >= 0 && t >= 0) hi[h++] = t;
        if (rootless && e >= 0) hi[h++] = e;
        for (i = 0; i < h; i++)
            hi[i] = deafcs_lift(hi[i], base);
        for (i = 0; i < h; i++)                          /* (2 values: order them) */
            for (j = i + 1; j < h; j++)
                if (hi[j] < hi[i]) { int x = hi[i]; hi[i] = hi[j]; hi[j] = x; }
        for (i = 0; i < h; i++)
            off[n++] = hi[i];
    }
    return n;
}

/* a shell placed on root note rn inside the keys register; returns the count, *rn_out the root's note */
static int deafcs_shell_place(int rn, const int *off, int n, int hi, uint8_t *out, int *rn_out)
{
    int i, lo = DEAF_CS_SHELL_LO;
    while (rn + off[0] < lo && rn + off[n - 1] + 12 <= 127)
        rn += 12;
    while (rn + off[n - 1] > hi && rn + off[0] - 12 >= lo)
        rn -= 12;
    while (rn + off[n - 1] > 127)
        rn -= 12;
    while (rn + off[0] < 0)
        rn += 12;
    for (i = 0; i < n; i++)
        out[i] = (uint8_t)(rn + off[i]);
    *rn_out = rn;
    return n;
}

static int deafcs_move(const uint8_t *a, int na, const uint8_t *p, int np)   /* semitones moved, pair by pair */
{
    int i, d = 0;
    for (i = 0; i < na && i < np; i++)
        d += a[i] > p[i] ? a[i] - p[i] : p[i] - a[i];
    return d + 12 * (na > np ? na - np : np - na);       /* (a missing partner costs an octave) */
}

static int deafcs_shell(int rn, uint32_t mask, int mode, const uint8_t *prev, int n_prev, int hi, uint8_t out[3],
                        int *rn_out)
{
    int off[3], n, rootless = (mode & DEAF_SH_ROOTLESS) != 0, form = (mode & 3) == DEAF_SH_B;
    if ((mode & 3) == DEAF_SH_AUTO && prev && n_prev > 0) {
        uint8_t a[3], b[3];
        int na, nb, ra, rb, offa[3], offb[3], mna, mnb;
        mna = deafcs_shell_offsets(mask, 0, rootless, offa);
        mnb = deafcs_shell_offsets(mask, 1, rootless, offb);
        if (mna <= 0)
            return 0;
        na = deafcs_shell_place(rn, offa, mna, hi, a, &ra);
        nb = deafcs_shell_place(rn, offb, mnb, hi, b, &rb);
        form = deafcs_move(b, nb, prev, n_prev) < deafcs_move(a, na, prev, n_prev);
    }
    n = deafcs_shell_offsets(mask, form, rootless, off);
    if (n <= 0)
        return 0;
    return deafcs_shell_place(rn, off, n, hi, out, rn_out);
}

int deaf_cs_build(const deaf_chord_spec_t *s, const uint8_t *prev, int n_prev, uint8_t out[DEAF_CS_NOTES],
                  int *root_pc, int *root_note)
{
    uint8_t v[12];
    int dia, rpc, rn, n, i, inv;
    uint32_t mask, rmask = 0;
    deaf_form_t f;
    if (!s || s->scale >= DEAF_NSCALES || s->tonic > 11 || s->type >= DEAF_NCT)
        return 0;
    rn = 12 * (s->octave + 1) + s->tonic + deaf_scale_step(s->scale, s->degree);
    rpc = deafcs_pc(rn);
    f = deaf_cs_type_form(s->type, &dia);
    mask = dia ? deaf_diatonic_mask(s->scale, s->tonic, rpc, dia) : deaf_form_mask(&f);
    while (rn > 127 - 23)                                /* the chord (up to two octaves) inside MIDI */
        rn -= 12;
    while (rn < 0)
        rn += 12;
    for (i = 12; i < 24; i++)                            /* a pitch class twice (a 6-tone scale's stacked 7th lands on
                                                          * the octave): once, so the 4 slots hold 4 tones */
        if (((mask >> i) & 1u) && ((mask >> (i - 12)) & 1u))
            mask &= ~(1u << i);
    if (s->shell && (s->shell & 3) && s->shell <= (DEAF_SH_ROOTLESS | DEAF_SH_AUTO)) {   /* a shell voicing */
        int hi = s->reg_hi ? s->reg_hi : DEAF_CS_REG_HI;
        n = deafcs_shell(rn, mask, s->shell, prev, n_prev, hi, out, &rn);
        if (n && root_pc)
            *root_pc = rpc;
        if (n && root_note)
            *root_note = rn;
        return n;
    }
    n = deaf_voice(rn, mask, 0, v);                      /* root position, then the cut, then the inversion */
    n = deaf_cs_reduce(v, n, rpc, v);
    for (i = 0; i < n; i++)
        rmask |= 1u << (v[i] - rn);
    inv = s->inv;
    if (inv == DEAF_CS_INV_AUTO) {
        inv = deaf_auto_inversion(rn, rmask, prev, n_prev);
        if (inv >= n) {                                  /* (n..2n-1: that inversion with the root an octave down) */
            inv -= n;
            if (rn >= 12)
                rn -= 12;
        }
    } else if (inv < 0 || inv > 3) {
        inv = 0;
    }
    n = deaf_voice(rn, rmask, inv, v);
    {   /* the register: a high degree folds the WHOLE chord down an octave (per chord, not per root: the chord keeps
         * its shape and the voice leading, and no note jumps alone) while its top is over reg_hi */
        int hi = s->reg_hi ? s->reg_hi : DEAF_CS_REG_HI;
        while (n > 0 && v[n - 1] > hi && v[0] >= 12 && rn >= 12) {
            for (i = 0; i < n; i++)
                v[i] = (uint8_t)(v[i] - 12);
            rn -= 12;
        }
    }
    for (i = 0; i < n; i++)
        out[i] = v[i];
    if (root_pc)
        *root_pc = rpc;
    if (root_note)
        *root_note = rn;
    return n;
}

int deaf_cs_from_spec(const deaf_chord_spec_t *s, const uint8_t *prev, int n_prev, int bass_deg, int strum, int follow,
                      deaf_chord_step_t *st)
{
    int rpc = -1, i, n = deaf_cs_build(s, prev, n_prev, st->note, &rpc, 0), bpc = -1;
    for (i = n; i < DEAF_CS_NOTES; i++)
        st->note[i] = 0;
    st->n = (uint8_t)n;
    if (n && bass_deg >= 0) {                            /* the bass degree counted on the full chord, as the keys do */
        int dia;
        deaf_form_t f = deaf_cs_type_form(s->type, &dia);
        uint32_t mask = dia ? deaf_diatonic_mask(s->scale, s->tonic, rpc, dia) : deaf_form_mask(&f);
        bpc = deaf_bass_pc(rpc, mask, bass_deg);
    }
    st->acc = n ? deaf_cs_acc(bpc, strum, follow) : 0u;
    if (n && s->shell && (s->shell & 3) && s->shell <= (DEAF_SH_ROOTLESS | DEAF_SH_AUTO))
        st->acc |= DEAF_CS_SHELL;
    return n;
}

int deaf_cs_from_out(const deaf_chord_out_t *o, int bass, int strum, int follow, deaf_chord_step_t *st)
{
    int i, n = 0;
    if (o->sounding && o->n)
        n = deaf_cs_reduce(o->note, o->n, o->root_pc, st->note);
    for (i = n; i < DEAF_CS_NOTES; i++)
        st->note[i] = 0;
    st->n = (uint8_t)n;
    st->acc = n ? deaf_cs_acc(bass && !o->single ? o->bass_pc : -1, strum, follow) : 0u;
    return n;
}

/* one note of a FOLLOW KEY step (see deaf_cs_follow_key) */
static int deafcs_follow_note(int note, int d, int old_tonic, int old_scale, int new_tonic, int new_scale)
{
    int idx = deaf_scale_index(old_scale, deafcs_pc(note - old_tonic));
    if (idx >= 0 && deaf_scale_size(old_scale) == deaf_scale_size(new_scale))
        return note + d + deaf_scale_step(new_scale, idx) - deaf_scale_step(old_scale, idx);
    return deaf_snap(new_scale, new_tonic, note + d, 0);
}

int deaf_cs_follow_key(deaf_chord_step_t *st, int old_tonic, int old_scale, int new_tonic, int new_scale)
{
    uint8_t v[DEAF_CS_NOTES];
    int d, i, j, k = 0, n = st->n > DEAF_CS_NOTES ? DEAF_CS_NOTES : st->n, b, changed;
    if (!deaf_cs_follow(st->acc) || !n || new_scale < 0 || new_scale >= DEAF_NSCALES || old_scale < 0 ||
        old_scale >= DEAF_NSCALES)
        return 0;
    old_tonic = deafcs_pc(old_tonic);
    new_tonic = deafcs_pc(new_tonic);
    d = deafcs_pc(new_tonic - old_tonic);
    if (d > 5)
        d -= 12;                                         /* the nearest way: -6..+5 */
    for (i = 0; i < n; i++) {
        int x = deafcs_follow_note(st->note[i], d, old_tonic, old_scale, new_tonic, new_scale);
        while (x > 127)
            x -= 12;
        while (x < 0)
            x += 12;
        for (j = k - 1; j >= 0 && v[j] > x; j--)         /* low to high, repeats dropped */
            ;
        if (j >= 0 && v[j] == x)
            continue;
        for (j = k - 1; j >= 0 && v[j] > x; j--)
            v[j + 1] = v[j];
        v[j + 1] = (uint8_t)x;
        k++;
    }
    changed = k != n;
    for (i = 0; i < DEAF_CS_NOTES; i++) {
        uint8_t nv = i < k ? v[i] : 0u;
        changed |= i < n && st->note[i] != nv;
        st->note[i] = nv;
    }
    st->n = (uint8_t)k;
    b = deaf_cs_bass_pc(st->acc);
    if (b >= 0) {
        int nb = deafcs_pc(deafcs_follow_note(60 + b, d, old_tonic, old_scale, new_tonic, new_scale));
        changed |= nb != b;
        st->acc = (uint8_t)((st->acc & ~DEAF_CS_BASS) | (uint32_t)(nb + 1));
    }
    return changed;
}
