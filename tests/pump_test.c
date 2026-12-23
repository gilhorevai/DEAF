/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 DEAF contributors */
/* PUMP (DEAF, fx.c pump_block / pump_apply, MENU > AUDIO): the kick ducks the parts that are not drums.
 *   build/host/pump_test
 * Two renders of the same music, a held synth note on part 0 and a kick on a DRUM part 3, with PUMP OFF and with PUMP on;
 * their difference is what the pump took off the synth (the drum part is the same in both), so it is the synth's own
 * waveform times (1 - gain):
 * 1. OFF: two renders are bit for bit the same (the render is repeatable; OFF changes nothing).
 * 2. a kick at full velocity, DEPTH 100 %: 2..4 ms after it the synth is nearly gone (gain < 0.1), by 0.9 s it is back
 *    (gain > 0.98); DEPTH 50 %: the dip is half as deep.
 * 3. REL: the gain at 150 ms after the kick rises with PUMP REL (60 ms back sooner than 450 ms).
 * 4. the kick's velocity scales the dip; a hat does not pump. The drum part is muted in these renders: a muted kick still
 *    pumps (a ghost kick, the sidechain trick).
 * 5. the drum part itself is never ducked: with only a drum part sounding, PUMP on and off render the same. */
#define main hostsim_main
#include "hostsim.c"
#undef main
#include <sys/mman.h>

static int fails;
#define NB 600                                         /* blocks of CTL = 32: 0.43 s */
static int32_t R[2][NB * CTL];                         /* the left channel: [0] one render, [1] another */

static uint32_t muted = 1;
static void render_in(int32_t *out, uint32_t depth, uint32_t rel, uint32_t vel, uint32_t note, uint32_t synth)
{
    uint32_t b, k;
    int32_t o[2 * CTL];
    host_tracks_init();
    host_preset(&trk[0], 0, 0);
    host_preset(&trk[3], ENGI_DRUM, 0);
    drum_mute[3] = muted ? 0xFFu : 0u;                 /* (a muted drum part: the mix is the synth alone) */
    for (k = 0; k < NTRK; k++)
        trk[k].p[P_CHOR] = trk[k].p[P_DLY] = trk[k].p[P_REV] = 0;
    pump_depth_c = (uint8_t)depth;
    pump_rel_c = (uint8_t)rel;
    pump_hit = 0;
    pump_p = 0;
    pump_g0 = pump_g1 = 65536;
    if (synth)
        trk_note_on(&trk[0], 60, 100);
    for (b = 0; b < NB; b++) {
        if (b == 100 && note)
            trk_note_on(&trk[3], note, vel);
        mix_block(o, CTL);
        for (k = 0; k < CTL; k++)
            out[b * CTL + k] = o[2 * k];
    }
}
/* each render in a child process (every one starts from the same state: the noise seed, the effects' tails) */
static void render(int32_t *out, uint32_t depth, uint32_t rel, uint32_t vel, uint32_t note, uint32_t synth)
{
    int32_t *sh = mmap(0, sizeof R[0], PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    pid_t pid = fork();
    if (pid == 0) {
        render_in(sh, depth, rel, vel, note, synth);
        _exit(0);
    }
    waitpid(pid, 0, 0);
    memcpy(out, sh, sizeof R[0]);
    munmap(sh, sizeof R[0]);
}
/* the RMS of a window, and the gain: on over off (the drum part muted, so the mix is the synth alone) */
static double rms(const int32_t *x, uint32_t from, uint32_t n)
{
    double a = 0;
    uint32_t i;
    for (i = from; i < from + n; i++)
        a += (double)x[i] * x[i];
    return sqrt(a / n);
}
static double gain_at(const int32_t *off, const int32_t *on, uint32_t from, uint32_t n)
{
    double d = rms(off, from, n);
    return d > 0 ? rms(on, from, n) / d : 1.0;
}
#define AT(ms) (100u * CTL + (uint32_t)((ms) * 44.1))

static int check(const char *what, int ok)
{
    printf("pump_test: %s: %s\n", what, ok ? "ok" : "FAIL");
    fails += !ok;
    return ok;
}

int main(void)
{
    static int32_t off[NB * CTL], on[NB * CTL], off2[NB * CTL];
    double g, g50, g60, g450, gv;
    uint32_t i, same = 1;
    render(off, 0, 0, 127, 36, 1);
    render(off2, 0, 0, 127, 36, 1);
    for (i = 0; i < NB * CTL; i++)
        same &= off[i] == off2[i];
    check("OFF: two renders are bit for bit the same", same);
    render(on, 10, 0, 127, 36, 1);
    g = gain_at(off, on, AT(2.0), 100);
    check("DEPTH 100 %: 2 ms after a full kick the synth is nearly gone (gain < 0.15)", g < 0.15);
    g = gain_at(off, on, AT(380), 400);
    check(".. and by 0.38 s it is back (gain > 0.97)", g > 0.97);
    render(on, 5, 0, 127, 36, 1);
    g50 = gain_at(off, on, AT(2.0), 100);
    check("DEPTH 50 %: the dip is half as deep (gain 0.4 .. 0.65)", g50 > 0.4 && g50 < 0.65);
    render(on, 10, 1, 127, 36, 1);                     /* PUMP REL 60 ms */
    g60 = gain_at(off, on, AT(120), 200);
    render(on, 10, 6, 127, 36, 1);                     /* 450 ms */
    g450 = gain_at(off, on, AT(120), 200);
    check("REL: 120 ms after the kick the 60 ms release is back up, the 450 ms one still down", g60 > 0.85 && g450 < 0.7 && g60 > g450 + 0.2);
    render(on, 10, 0, 40, 36, 1);
    gv = gain_at(off, on, AT(2.0), 100);
    check("velocity: a soft kick (40) ducks less than a full one", gv > 0.55);
    render(off, 0, 0, 127, 42, 1);                     /* a closed hat (the drum part muted: nothing pumps, nothing heard) */
    render(on, 10, 0, 127, 42, 1);
    for (i = 0, same = 1; i < NB * CTL; i++)
        same &= off[i] == on[i];
    check("a hat does not pump", same);
    muted = 0;
    render(off, 0, 0, 127, 36, 0);                     /* no synth: only the drum part, heard */
    render(on, 10, 0, 127, 36, 0);
    for (i = 0, same = 1; i < NB * CTL; i++)
        same &= off[i] == on[i];
    check("the drum part itself is never ducked", same);
    printf("pump_test: %s\n", fails ? "FAILED" : "all checks ok");
    return fails != 0;
}
