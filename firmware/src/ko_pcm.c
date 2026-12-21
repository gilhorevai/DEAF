/* SPDX-License-Identifier: GPL-3.0-only */
/* The sampler's song PCM, from PIGEON (The Shrimp Blimp and contributors, GPL-3.0-only).
 *
 * DEAF: samples are IMA ADPCM only. PIGEON decoded MP3 song banks here (libmad, one cooperative decoder and eight
 * double-buffered voice caches); DEAF dropped MP3 and the decoder, so a bank is never "compressed" (ko_compressed is
 * 0, the engines read the ADPCM through slc_fill as every other sample) and what is left are the names the rest of
 * the sampler still calls, with nothing to do. Saves libmad and its tables (flash) and the caches (ko_pcm_second,
 * ko_mp3_input in .pool; the ENG_MEM part PIGEON's caches needed). */
#define KO_PCM_VOICES (NVOICE*(1u+FELUCCA_KO_DUAL))
#define KO_PCM_N 576u                                   /* (the frame of PIGEON's MP3 banks: eng_slice's unused paths) */
#define KO_PCM_TAIL 192u
typedef struct { int16_t tail[NVOICE][KO_PCM_TAIL]; } ko_pcm_first_t;
static struct {
    volatile uint32_t frame[2], want, bridge_pos, epoch;   /* (read only by eng_slice's compressed paths: never taken) */
} ko_pcm[KO_PCM_VOICES];
static uint32_t ko_pcm_underruns, ko_pcm_errors, ko_pcm_reused;   /* (MAINT's counters: stay 0) */
/* Passive wall-time diagnostics (MAINT); includes time spent in audio interrupts. */
#ifndef KO_DIAG_NOW
#ifdef FM1_TICKS_PER_US
#define KO_DIAG_NOW() fm1_ticks()
#define KO_DIAG_US(ticks) ((ticks)/FM1_TICKS_PER_US)
#else
#define KO_DIAG_NOW() 0u                                /* (DSP-only host harnesses have no HAL clock) */
#define KO_DIAG_US(ticks) (ticks)
#endif
#endif
static struct {
    uint32_t decode_calls, decode_us, decode_max_us, poll_gap_max_us, draw_max_us;
    uint32_t attacks, attack_max_us;
} ko_diag;
static uint32_t ko_diag_attack_tick[KO_PCM_VOICES];
static void ko_diag_max(uint32_t *max, uint32_t us) { if (us>*max) *max=us; }
static void ko_diag_reset(void)
{
    memset(&ko_diag,0,sizeof ko_diag);
    ko_pcm_underruns=ko_pcm_errors=ko_pcm_reused=0;
}
static track_t *ko_pcm_track(uint32_t v) { return &trk[v>=NVOICE ? 2 : 0]; }
static const ko_bank_hdr_t *ko_pcm_bank(uint32_t v) { return v>=NVOICE ? &ko_bank_second : &ko_bank; }
static const ko_table_t *ko_pcm_table(uint32_t v) {
    ko_state_t *state=ko_track_state(ko_pcm_track(v));return &state->table[state->current];
}
static inline int ko_compressed(const slc_src_t *s) { (void)s; return 0; }   /* (IMA ADPCM only) */
static void ko_pcm_reset(void) {}
static inline int32_t ko_pcm_next(uint32_t pos, uint32_t voice) { (void)pos; (void)voice; return 0; }
static void ko_scratch_poll(void);
static void ko_pcm_poll(void) { ko_scratch_poll(); }
