/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* FELUCCA: one compilation unit (the HAL is header-only). Each file uses what the files above it
 * define, so the order matters. */

/* ---------------------------------------------------- build options --- */
/* build.py: FELUCCA_<NAME>=0 / 1 in the environment overrides these. Elsewhere: FELUCCA_SLICE, FELUCCA_FM4
 * (core.h: the SLICE engine, the DIGITAL engine), FELUCCA_ICONS (icons.c, the parameter icons; on by default),
 * FELUCCA_OTA_RAMONLY (ota.c). */
#ifndef FELUCCA_FLASH
#define FELUCCA_FLASH 1          /* flash driver + storage.c: settings, projects, user presets */
#endif
#ifndef FELUCCA_OTA
#define FELUCCA_OTA 1            /* M-UPGRADE update entry and the editor SysEx; needs FELUCCA_FLASH */
#endif
#ifndef FELUCCA_OTA_DRYRUN
#define FELUCCA_OTA_DRYRUN 0     /* 1 = stage, ask "success", then undo: no record, no reset */
#endif
#ifndef FELUCCA_CDC
#define FELUCCA_CDC 1            /* USB CDC-ACM serial console */
#endif
#ifndef FELUCCA_UAC
#define FELUCCA_UAC 1            /* USB audio input: the master output, 16-bit stereo 44.1 kHz (usb.c) */
#endif
#ifndef FELUCCA_UAC_AS_FIRST
#define FELUCCA_UAC_AS_FIRST 1   /* bsp/chip/usb.c (off there by default): the audio streaming interface first in the AC
                                  * collection, as since 1.5.1 (#67: macOS) */
#endif
#ifndef FELUCCA_UAC_MIDI_LAST
#define FELUCCA_UAC_MIDI_LAST 1  /* bsp/chip/usb.c (off there by default): the audio streaming interface right after the
                                  * audio control one and MIDI last, the collection in that order (#67: macOS 13 .. 15 show
                                  * no audio device while MIDI is interface 1, whatever the collection's order; MIDI stays
                                  * in the collection for Linux). It replaces FELUCCA_UAC_AS_FIRST. 0: 1.5.1 .. 1.8's layout */
#endif
#ifndef FELUCCA_UAC_TONE
#define FELUCCA_UAC_TONE 0       /* bench: the USB input sends test triangles instead of the music */
#endif
#ifndef FELUCCA_UART
#define FELUCCA_UART 1           /* TRS MIDI IN on UART1 / PH8 */
#endif
#ifndef FELUCCA_ID
#define FELUCCA_ID "FM-1_900"    /* package identity (build.py: the .fwsc marker string) */
#endif
#ifndef FELUCCA_CPU2
#define FELUCCA_CPU2 1           /* 1 (1.6.1): the second core is built in and renders some parts when MENU > SYSTEM >
                                  * 2ND CORE is ON (BETA; OFF by default: one core, as 1.6; bsp/chip/fm1_cpu1.h, fx.c
                                  * mix_block). 0 (FELUCCA_CPU2=0 build.py): none of it (no core 1 stack, waiting loop,
                                  * buffers or menu row). (The same default: core.h) */
#endif
#define FM1_CPU1 FELUCCA_CPU2      /* felucca-bsp chip/fm1_cpu1.h: the second core is built in (fm1_irq.h hands its
                                    * faults to it); every reset holds it first either way (chip/fm1_sys.h) */
#define FM1_CPU1_FALLBACK 1        /* a misread, a fault or a late job: core 1 retired, one core until power-off (and
                                    * main.c turns 2ND CORE off), not a restart: as Felucca's own second core did */
#define FM1_CRASH_CTX_N 1u         /* chip/fm1_irq.h: the registers of the last crash only (80 B of .noinit; four would
                                    * not fit beside the project slots) */
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "v0.1.0" /* shown in the menu, the console and the editor; build.py --release X.Y */
#endif
#if FELUCCA_OTA && !FELUCCA_FLASH
#error "FELUCCA_OTA needs FELUCCA_FLASH"
#endif
#if defined FELUCCA_USB_SAMPLE && FELUCCA_USB_SAMPLE
#error "FELUCCA_USB_SAMPLE: PIGEON's USB sampler is not ported to felucca-bsp 1.8.5 yet (docs/DEAF-PHASE1.md)"
#endif

/* ------------------------------------------------------------- HAL --- */
#include <stdint.h>
#include "ko_layout.h"           /* (hal/, from PIGEON) the sampler's flash layout; FELUCCA_KO_STORAGE's default */
#if FELUCCA_KO_STORAGE
/* felucca-bsp's flash policy for the sampler layout (PIGEON patched fm1_flash.h for it; 1.8.5's BSP has the hooks):
 * the plain (unencrypted) window from the bank's appended tail up, and the writable regions: Felucca's store, the
 * globals, the autosave, XDATA1 (the bank's top part, the FM6 voice bank), the OTA staging, and the bank's two lower
 * parts. Not the app's last sectors below KO_APP_HI (the boot marker) nor cfg_tool's sector at 0x92000 */
#define FL_APP_END KO_GROW_LO
#define FM1_FLASH_WRITE_REGIONS(X) \
    X(FL_DATA_LO, FL_DATA_HI) X(FL_GLOB_LO, FL_GLOB_HI) X(FL_AUTO_LO, FL_AUTO_HI) \
    X(FL_XDATA1_LO, FL_XDATA1_HI) X(FL_OTA_LO, FL_OTA_HI) \
    X(KO_GROW_LO, KO_EXTRA_HI) X(KO_APP_HI, KO_APP_DATA_HI)
#endif
#include "fm1_time.h"
#include "fm1_sys.h"
#include "fm1_irq.h"
#include "fm1_guard.h"
#if FELUCCA_CPU2
#include "fm1_cpu1.h"
#define C1_ON() fm1_cpu1_on                  /* fx.c mix_block: a second core is answering */
#define C1_RUN(fn, arg) fm1_cpu1_run(fn, arg)
static __attribute__((noinline)) int c1_wait(void) { return fm1_cpu1_wait(); }   /* out of line: its retirement
                                                 * path (chip/fm1_cpu1.h fm1_cpu1_retire) stays out of the audio ISR */
#define C1_WAIT() c1_wait()
#endif
#include "keytouch.h"        /* 1.8 AFTERTOUCH: the scan's hooks (MPL-2.0, from fm1-base), before fm1_input.h */
#include "fm1_input.h"
#include "fm1_timer.h"
#include "fm1_audio.h"
#include "fm1_adc.h"
#include "fm1_lcd_hw.h"
#include "felucca_tables.h"      /* generated by build.py (tools/gen_tables.py) */

/* ----------------------------------------------------- base, display --- */
#include "../bsp/chip/libc.c"
#include "lcd.c"
#include "gfx.c"
#include "hud.c"                /* DEAF: the BUNKER HUD chrome (panels, rivets, hazard, gauges, logo) */
#include "hud_fx.c"             /* DEAF: the RANGE FX (event ring, effect pool, dirty-rect drawing; not wired yet) */
#include "deaf_theory.c"         /* DEAF chord core (docs/DEAF-CHORDS.md): pure logic, not called by the sequencer yet */
#include "deaf_chord.c"
#include "deaf_strum.c"
#include "deaf_bass.c"
#include "deaf_chordstep.c"

/* ----------------------------------------------------------- sound --- */
#include "core.h"
#include "engines.c"             /* dsp.c, the eng_*.c files, the factory patterns */
#include "params.c"
#include "mod.c"               /* the modulation matrix, used by voice.c and fx.c */
#include "voice.c"
#include "slicer.c"              /* per-track SLICER insert, used by fx.c */
#include "fx.c"

/* ------------------------------------------------- MIDI, sequencer --- */
#ifndef PIGEON_READER
#define PIGEON_READER FELUCCA_SAMPLER_ONLY      /* (PIGEON) the screen reader's announcements over SysEx (pigeon_reader.c) */
#endif
#if PIGEON_READER
#define SXQ 128u                                /* (PIGEON) a whole 240-character announcement without waiting */
#endif
#include "../bsp/chip/usb.c"
#if FELUCCA_KO && !FELUCCA_USB_SAMPLE
/* DEAF phase 1: PIGEON's USB sampler (recording the computer's audio) needs its EP4 OUT stream in felucca-bsp usb.c,
 * not ported: 1.8.5's BSP has its own USB audio output (FELUCCA_UAC_OUT) to build it on (docs/DEAF-PHASE1.md). The
 * sampler's ring is here with nothing feeding it: usb_sample.alt stays 0, the page says SELECT USB AUDIO OUT */
#include "usb_sample_rx.h"
static int usb_sample_hw_begin(void) { return usb_sample_begin(); }
#endif
#if FELUCCA_UART
#include "midi_uart.c"
#endif
#include "song_chain.c"
#include "seq.c"
#include "audio.c"

/* -------------------------------------------------------------- UI --- */
#include "panel.c"
#include "ui.c"
#include "menu_items.c"          /* MENU's rows and settings (ui_menu.c, editor_menu.c) */
#include "icons.c"               /* parameter icons (FELUCCA_ICONS), used by ui_draw.c */
#include "ui_graph.c"
#include "ui_draw.c"
#include "ui_menu.c"
#include "ui_input.c"
#include "ui_layer.c"              /* the quick layers (FX GLO SCL EDIT REC held; SEQ TOOLS: ui_tools.c) */

/* --------------------------------------------- storage, update, editor --- */
#if FELUCCA_FLASH
#if FELUCCA_USB_SAMPLE
#include "usb_sample_flash.h"
#define FL_PROGRAM_POLL() usb_sample_flash_poll()
#endif
#include "fm1_flash.h"
#include "storage_hw.c"
#include "storage.c"
#endif
#include "upreset.c"             /* user presets (RAM mirror; flash with FELUCCA_FLASH) */
#include "project.c"
#if FELUCCA_OTA
#include "ota.c"                 /* felucca-bsp chip/ota.c, DEAF-patched: build/bsp/chip (tools/bsp_patch.py) */
#include "ota_hw.c"
#include "editor.c"              /* web editor SysEx (needs the OTA SysEx plumbing) */
#endif
#if FELUCCA_CDC
#include "console.c"
#endif
#include "keytouch.c"           /* 1.8 AFTERTOUCH: the keys' pressure (MPL-2.0, from fm1-base) */
#if PIGEON_READER
static int ann_wire_send(const uint8_t *p,uint32_t n)
{
    if(!usb.config || usb.suspended || SXQ-(so_w-so_r)<(n+2u)/3u)return -1;
    int rc=ota_wire_send(p,n);if(!rc)pr_wire_sent++;return rc;
}
#include "pigeon_reader.c"
#endif
#include "master.c"              /* the MASTER pot (#137: read before the audio starts) */
#if FELUCCA_KO_STORAGE                   /* (PIGEON: with FELUCCA_USB_SAMPLE; the bank's tools need them without it) */
#if FELUCCA_KO_MAINT
#include "ko_reclaim.c"
#endif
#include "ko_usb_sample.c"
#if FELUCCA_KO_MAINT
#include "ko_collect.c"
#endif
#endif
#include "main.c"
