/* SPDX-License-Identifier: GPL-3.0-only */
/* Product identity only: storage, protocol and update IDs stay compatible. (From PIGEON; DEAF names itself in every
 * profile: the sampler is DEAF's, built on Felucca and PIGEON, see CREDITS.md) */
#define FW_DISPLAY_NAME "DEAF"
#define FW_DISPLAY_TITLE "DEAF"
#define FW_DISPLAY_VERSION FELUCCA_VERSION
#if FELUCCA_SAMPLER_ONLY
#define FW_DISPLAY_DESCRIPTION "Beat sampler"
#else
#define FW_DISPLAY_DESCRIPTION "Multi-engine synthesizer"
#endif
