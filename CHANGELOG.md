# Changelog

## Unreleased

New:

- FEEL keeps a fresh start's tracks: T1 the chord sound (CORAL stays on), T2 the bass, T3 the drums, T4 a lead; the bass and the drums bring their pattern. (It put the drums on T1 and so replaced the chord track.)
- New frame: the panel is on top and the four knob cards sit under it (as the knobs sit under the screen), the footer below. The header shows the swing next to the tempo (the bar number while playing).
- ROOMS: hold HOME and turn SELECT to walk DECK, GRID (KEYS on a melodic track), SOUND and MIX. HOME's own taps are as before.
- Every knob card wears a bar on its left edge (the theme colour, the accent while the knob turns), on every screen and in LARGE.
- The mixer marks the selected strip with a theme bar on its top edge.
- The piano roll shades its beats alternately, as the drum grid does.
- The drum grid draws each beat as a pad bank: a rounded panel under its four steps, so the bar and the backbeat read at a glance.
- HUMANIZE and CHOKE (MENU > DEAF). HUMANIZE 10..100 % loosens the steps: each plays late by up to 1/8 of a step (never early, so the beat stays) and a little off in velocity. CHOKE: HATS (as before: a closed hat cuts the open one), OFF, or HATS+SNR (a clap and a snare cut each other off). Both are saved with the settings, not in a project, so no saved project changes and older settings load as OFF / HATS.
- Chord loop from HOME. On a chord track's HOME, press REC and play: stopped, it counts one bar in first; playing, it starts on the next bar. Press REC again and the loop closes on the nearest bar and plays on, up to 4 bars on 1/16 steps or 8 on 1/8. PLAY (stop) closes it too. A new loop replaces the track's pattern; hold SAVE to get the old one back.
- Drum REPEAT: on a DRUM track, hold ARP with a drum key, or tap ARP to keep it on, and the held drums repeat in time. A knob turned meanwhile picks the rate: 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32, 1/32T or 1/64. Straight rates follow the swing. Recording keeps them: a rate finer than the track's step becomes a ratchet for that drum only, the other drums of the step stay single; triplets that do not fit the steps go to the nearest one. Holding ARP alone opens the ARP page, as a tap did. The on/off and the rate are not saved. A project that holds such a ratchet opens in older DEAF versions, where the whole step repeats.
- 27 sounds for hip-hop, added after the factory ones so saved projects keep theirs:
  - ANALOG: 808 BASS, 808 GLIDE, 808 DIRT, 808 SHORT, BOOM BASS, REESE, DUST PAD, DUST KEYS, SOUL STR, SOUL BRASS, WEST LEAD, TRAP PLUCK.
  - FM6: DUSTY EP, NEO EP, TRAP BELL, DARK BELL, HORN STAB, WARM PAD, SOFT MALLET, SOUL GTR.
  - WHEEL: SOUL ORGAN, DARK ORGAN.
  - DRUM: 808 KIT, DUST KIT, DRILL KIT, PHONK KIT, SOUL KIT.
- Real kicks: the BOOM kit's kick is now a recording, and the DRUM engine's KICK knob has four of them on every kit, CLEAN, BUZZ, DAMP and OLD (after PUNCH and ROUND, which are as before; KICK 0 and 1 on a model kit still play the kit's own). They are Karoryfer Samples' acoustic kicks (CC0, via the Stargate DAW sample pack; credits in assets/kicks-cc0/CREDITS.txt), cut to 0.26 to 0.4 s and kept as 8-bit mu-law at 22.05 kHz, 29 KB of flash in all (app 560.5 KB of 581.5 KB). TUNE retunes them, DECAY is a slow fade (long by design), TONE darkens below 64 and lifts the highs above, SNAP drives them harder (64 and below: clean). The firmware's output differs from the source recording by -18 to -22 dB (the mu-law and the interpolation), tests/drum_test.c checks it. Before this the BOOM kick was synthesised (a hard-clipped near-square wave that sounded like a fuzz bass, then a clean sampler-style synth): measured against LinnDrum, MRK-2 and TR-505 kicks and a studio kick, none was close enough to a real one.
- Three drum kits built for hip-hop, TRAP, BOOM and TRAP2 (KIT values 12, 13 and 14, after PERC; older firmware plays them as the last kit it knows). TRAP: a 46 Hz 808 sub kick with a long tail and enough harmonics for the small speaker, a cracking snare, a clap, ticking hats. BOOM: a punchy, gritty 71 Hz kick with a hard click, driven harmonics and a short body, a body-heavy snare, a dry clap, soft noisy hats, a ride on BELL. TRAP2: a tighter 808, a short rimshot snare, a big clap. Both TRAP kits carry a second snare (SNR 2) on the toms' keys, so it can be tuned across them, and a second clap (CLAP2) on the rim's key. The TRAP, BOOMBAP, 808, DUST, DRILL, PHONK and SOUL kit presets now play them, so those seven presets sound different; TRAP2 KIT is a new preset after SOUL KIT.
- FEEL (MENU > FEEL: BOOM BAP, LO-FI, TRAP, DRILL): OCT+ asks, then one move sets the tempo, the swing (MPC percent), PUMP and a sound with its pattern on T1..T4 (drums and bass bring their pattern). Only sets what could be set by hand; no format change. The MENU has a seventh tab, FEEL.
- A fresh device opens on the drums: track 3 is a TRAP KIT with its beat and selected (the keys are its pads), 140 BPM; the chords stay on track 1 with the 808 bass on track 2, one track select away. MENU > FEEL lists TRAP first, then BOOM BAP, LO-FI, DRILL.
- The zombies' window (36 x 20 px in the header, where the track number is left and the transport centred) now shows on the DECK too, not only on the DRUM grid; HOME > RANGE is the full-screen range.
- 16 LEVELS (MENU > DEAF, the old CHORD tab, renamed): pick a lane (KICK .. BELL) and every key of a DRUM track plays it, 27 levels of volume, soft on the left to hard on the right. OFF by default. Saved with the settings.
- HOME DECK (the new default home, MENU > DISPLAY > HOME): the session as four pads, one a track: number, sound, its 16 steps as bars with the playing step lit, MUTE dimmed, the selected pad filled; one line over them: tempo, MPC swing percent, PUMP. A CHRD CORAL track still shows the chord screen. The scope is now HOME value SCOPE (stored 6); an old save with the scope (0) shows the DECK.
- PUMP (MENU > AUDIO > PUMP, PUMP REL): the kick ducks everything that is not a drum, the chords, bass and leads, like a sidechain compressor in a hip-hop mix. PUMP is OFF, then 10 to 100 %; PUMP REL is how fast they come back, 60 to 450 ms (150 ms by default). Harder kicks duck more. A muted kick lane still pumps (a ghost kick). OFF changes nothing. Saved with the settings, not in the project.
- MENU > CHORD > VOICING: FULL or SHELL (root, third and seventh of a seventh or larger chord). Saved with the settings.

Fixed:

- A new device played only one note of a chord, because its first sound was a one-voice bass. It now starts with DUSTY EP on the chord track and 808 BASS on the bass track, and CORAL chords sound whole on a mono sound too.
- Chords of five or six notes lost the wrong notes when recorded. A step holds four: the root and the bass note's degree now always stay.
- The bass of a recorded chord followed its lowest note. It now plays the note the keys played, also with inversions.
- The bass of some recorded chords played an octave off.
- Turning the knobs of the chord screens no longer writes to flash at every click; the settings are saved once you stop.

## v1.0-beta2

The package identity is now `FM-1_4710`, unique on The Firmware Hub (the first beta used `FM-1_966`, which another firmware already had). Nothing else changed. Update by installing `deaf-1.0-beta2.fwsc` the same way as before.

## v1.0-beta

First public beta of DEAF for the M-VAVE FM-1, built on Felucca 1.8.5. Tested by the author on one FM-1. Back up first and flash at your own risk.

- CORAL chord mode as the home screen, with the CoralFlower chord engine: chord-type buttons on the top keys, 16 roots on the bottom keys, a HOLD button that lights while pressed, strum, bass under the chord, quantize, key, scale and glide.
- SEL opens the chord editor (type, add, inversion, bass). SELECT picks the bass sound, PRESETS the chord sound, ALGORITHM the chord algorithm.
- Recorded chords play back with their bass on the bass track.
- Hip-hop DRUM kits and patterns.
- BUNKER interface with zombies that move to the beat and drop as chords play. The RANGE view is the full zombie lane.
- Panel labels match the printed FM-1 (SEL).
- Everything else from Felucca 1.8.5 is unchanged.
