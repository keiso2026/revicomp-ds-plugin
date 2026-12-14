# ReviComp DS - Specification v0.1 (draft)

Status: APPROVED by the user on 2026-12-03 ("おすすめのまま進めて" -
proceed as recommended, including all ★ recommendations in section 8:
Aggressive curve in v1.0, name ReviComp DS / code RCDS, stereo link fixed,
Audio HP / Band Emphasis as ON/OFF switches, distortion amount fixed
and following Input). v1.0.0 source implementation started locally on
2026-12-03. The Mac build has NOT started and waits for a separate
user instruction ("ビルドは指示があるまで待って").
Series name: ReviComp.
Date: 2026-12-03

## 1. Basic Information
- Name (proposed): ReviComp DS
- Series: ReviComp (compressor series)
  - Other members: ReviComp 76 (code RC76, 1176 type / FET) and
    ReviComp 2A (code RC2A, LA-2A type / Opto), separate plugins /
    separate side chats
- Type: Versatile compressor effect with switched ratios, an
  opto-style 10:1 mode, Dist 2 / Dist 3 colour and detector shaping.
  This is a behavioural model of that class of hardware, NOT a
  complete circuit clone.
- Vendor: keiso (internal metadata only. GUI shows the plugin name only)
- Manufacturer code: Keis (unchanged) / Plugin code: RCDS (proposed)
- Formats: VST3 / AU / Standalone, JUCE 8.0.10, GitHub Actions
  (macos-15-intel; if that runner fails to start, do not re-queue the
  same runner indefinitely)
- Minimum macOS: Intel 10.13 or later / Apple Silicon 11 or later,
  fixed in both CMakeLists.txt (before project()) and the workflow;
  verified with vtool after the build. An empty/unparseable vtool
  result counts as unverified, not passed.
- Universal binary (do not switch to Intel-only)
- Bundle ID (proposed): com.keiso.revicompds
- Repository (proposed): keiso2026/revicomp-ds-plugin (Public, needed
  for free GitHub Actions builds)
- Version display: small version label in the bottom-right corner of
  the GUI, taken from the project version definition (no hard-coded copy)
- Licence: AGPLv3 from the start (LICENSE file and README licence
  section, same as all other keiso plugins)

## 2. What is modelled
- A single versatile unit that covers a wide range by switching
  Ratio, rather than one fixed character. That versatility is the
  character of this plugin, and the reason it sits alongside -
  not instead of - ReviComp 76 and ReviComp 2A.
- Ratio is switched: 1:1 / 2:1 / 3:1 / 4:1 / 6:1 / 10:1 / 20:1 /
  Crush. The knee softness changes with the selected ratio, as on
  the hardware: low ratios are soft and levelling-like, high ratios
  are harder and more limiting-like, Crush is an extreme, heavily
  over-compressing setting.
- 1:1 is not a bypass: on the hardware it still passes through the
  colouration stage with (almost) no gain reduction. Kept as-is,
  so Dist 2 / Dist 3 colour can be used on its own.
- 10:1 is the Opto mode: attack / release behaviour changes to an
  optical-cell style, and the release becomes two-stage. This is a
  simplified optical behaviour for this mode only; it is NOT the
  full history-dependent optical memory model of ReviComp 2A.
- Attack and Release are continuously variable knobs (unlike the
  switched / fixed behaviour of the 76 and 2A):
  - Attack: approx. 50 us to 50 ms (log)
  - Release: approx. 50 ms to 3.5 s (log); in 10:1 Opto mode the
    tail is longer than the knob position alone suggests
- Input / Output knobs: Input drives the detector / threshold,
  Output is make-up / trim.
- Distortion modes, selectable:
  - OFF: clean compression only
  - Dist 2: even-order harmonics, tube-like warmth
  - Dist 3: odd-order harmonics, tape-like saturation, stronger
    than Dist 2 at the same drive
  The amount follows the input level / drive, as on the hardware;
  there is no separate distortion amount knob in v1.0 (see open
  points).
- Detector-side shaping (the detector is filtered / emphasised;
  the audio path itself is NOT filtered by these switches):
  - Audio HP (detector high-pass): low frequencies are reduced in
    the detector only, so bass / kick does not dominate the gain
    reduction. The audio the user hears keeps its low end.
  - Band Emphasis: mid-high frequencies are emphasised in the
    detector only, so the compressor reacts more readily to
    sibilance, harshness and presence-band energy.
- Aggressive curve (see decision point 1): a switch that changes
  the ratio curve, giving a more aggressive, altered curve,
  especially at 10:1.

## 3. Differences / how the three ReviComp plugins are used
- ReviComp 76 (FET, 1176 type): extremely fast, forward and
  aggressive. First choice for drums, percussive sources and
  in-your-face vocals. Ratio is 4 / 8 / 12 / 20 buttons + ALL.
- ReviComp 2A (Opto, LA-2A type): slow, smooth levelling with a
  history-dependent optical release. First choice for smooth vocal
  and bass levelling. No Attack / Release knobs by design.
- ReviComp DS (this plugin): the all-rounder. One unit that ranges
  from gentle 2:1 levelling, through FET-fast grabbing at high
  ratios, to an Opto-style 10:1, plus selectable Dist 2 / Dist 3
  colour and detector shaping (Audio HP / Band Emphasis).
  First choice when one track needs shaping + colour together,
  for drum bus / parallel crush (Crush + Mix), aggressive bass,
  and de-essing-like control via Band Emphasis.
- Overlap is intentional: DS can approximate the jobs of the other
  two, but 76 remains faster / more aggressive and 2A remains
  smoother / more natural in its optical tail. DS does not replace
  either.

## 4. Signal flow / DSP
```
Audio in
  |
  +-> Detector path (sidechain, internal only):
  |     Audio HP (detector) -> Band Emphasis (detector)
  |     -> Level detector (Attack / Release smoothing;
  |        10:1 = simplified opto-style, two-stage release)
  |     -> Gain reduction computer
  |        (Ratio switch, ratio-dependent knee,
  |         Aggressive curve if ON)
  |
  +-> Audio path:
        Input gain -> Gain reduction -> GR meter
        -> Distortion stage (OFF / Dist 2 / Dist 3,
           2x oversampled - see below)
        -> Mix (dry/wet, default 100 %) -> Output -> Out
```
- Detector: feedforward, internal detector only in v1.0 (no
  external sidechain input; see open points).
- Saturation / distortion: only the distortion stage is 2x
  oversampled (not the whole signal path) to suppress aliasing
  while keeping CPU low, same approach as ReviComp 76 / 2A.
- Stereo: stereo in / stereo out. Stereo link handling is a
  decision point (see below); the draft proposal is linked gain
  reduction, fixed in v1.0, no link switch.
- Sample rates: 44.1 kHz to 192 kHz (coefficients / oversampling
  recomputed per rate).
- Latency: reported honestly if the oversampler adds latency
  (compensated / reported to host, not hidden).
- Denormal protection included.
- ON/OFF: about 40 ms crossfade, DSP keeps running while bypassed
  (common rule for all keiso plugins).
- Parameter smoothing: Input / Output / Mix smoothed over a few ms
  so moving them while playing does not click.

## 5. Parameters
| Parameter | Range | Default | Notes |
|---|---|---|---|
| Input | -24 to +24 dB (proposed) | 0 dB | Drives the detector; higher = deeper compression |
| Attack | 50 us - 50 ms (log) | 10 ms | Continuous knob. In 10:1 Opto mode the effective attack follows the opto-style behaviour |
| Release | 50 ms - 3.5 s (log) | 300 ms | Continuous knob. In 10:1 Opto mode the release is two-stage with a longer tail |
| Ratio | 1:1 / 2:1 / 3:1 / 4:1 / 6:1 / 10:1 / 20:1 / Crush | 4:1 | Stepped knob (8 detents). Knee softness varies by ratio. 10:1 = Opto mode |
| Aggressive | ON / OFF | OFF | Changes the ratio curve (see decision point 1) |
| Dist Mode | OFF / Dist 2 / Dist 3 | OFF | Dist 2 = even-order / tube-like, Dist 3 = odd-order / tape-like |
| Audio HP | ON / OFF | OFF | Detector-only high-pass; audio path is not filtered |
| Band Emphasis | ON / OFF | OFF | Detector-only mid-high emphasis |
| Mix | 0-100 % | 100 % | Lower for parallel compression (Crush etc.) |
| Output | -24 to +24 dB | 0 dB | Make-up / trim |
| ON/OFF | - | ON | 40 ms crossfade |
| GR meter | 0 to -20 dB approx. | - | Gain reduction display, VU-like ballistics |

Not in v1.0 (draft): external sidechain input, stereo link switch,
separate distortion amount knob. Candidates for v1.1, except where
a decision point below changes this.

## 6. Presets (10 or more from v1.0 - standing user rule)
Factory presets, applied only on selection (values are starting
points to be fixed at implementation):
1. Init - Ratio 4:1, Attack 10 ms, Release 300 ms, Dist OFF
2. Gentle Levelling - Ratio 2:1, slow Attack / Release, Dist OFF
3. Vocal Control - Ratio 4:1, medium Attack, Band Emphasis ON
4. Vocal Colour - Ratio 3:1, Dist 2, medium Input
5. Bass Punch - Ratio 6:1, Audio HP ON, Attack lets the pluck through
6. Bass Grit - Ratio 6:1, Dist 3, higher Input
7. Drum Bus Glue - Ratio 4:1, Audio HP ON, slow Attack
8. Drum Crush Parallel - Ratio Crush, fast Attack, Mix approx. 50 %
9. Snare Snap - Ratio 20:1, fast Attack, fast Release
10. Opto Vocal - Ratio 10:1 (Opto), medium Attack / Release
11. Opto Bass - Ratio 10:1 (Opto), Audio HP ON
12. Sibilance Tamer - Ratio 6:1, Band Emphasis ON, fast Attack
13. Tape Smash - Ratio 20:1, Dist 3, Mix approx. 70 %
14. Aggressive 10:1 - Ratio 10:1, Aggressive curve ON, Dist 2

Plus the series-standard features (standing user rule, 2026-12-03):
- User presets: save current settings under a user-given name, shown
  in the same preset menu below a separator as "User: <name>", with
  save / delete. Stored as one JSON file per preset in the user's
  application data folder under keiso/ReviComp DS/User Presets.
  No file IO on the audio thread.
- A/B comparison: two snapshots A and B, edits auto-kept in the
  selected side, one-button toggle, A->B copy button, contents stored
  in the plugin state so they survive DAW project save/load.

## 7. GUI (revised 2026-12-14, user-supplied reference layout)
Window 720x448. Header one row: Preset selector left (plain button
trigger showing the current preset name, editor's own PopupMenu -
re-selecting the shown preset re-applies it), title "ReviComp DS"
centre, A / ">" (28 px) / B and ON toggle right.
- Left panel COMPRESSION: Input knob left (vertically centred),
  Ratio stepped knob centre (tick labels 1:1 / 2:1 / 3:1 / 4:1 /
  6:1 / 10:1 / 20:1 / Crush around the knob, value box below),
  Attack knob top-right, Release knob below Attack.
- Right panel OUTPUT: Mix knob top, Output knob below it (all six
  knobs the same size), vertical GR meter on the right with scale
  labels 0 / -5 / -10 / -15 / -20.
- Bottom row: left panel COLOUR (Dist Off / Dist 2 / Dist 3 buttons
  + Aggressive toggle), right panel DETECTOR (Audio HP and Band
  Emphasis toggles).
- Title: "ReviComp DS" only (no developer name, no hardware
  trademark). Version label small at the bottom-right, from the
  project version definition.
- Layout budget is documented arithmetically at the top of
  Source/PluginEditor.cpp and verified against the UI capture
  (ui-capture.png) at every local check.

## 8. Decision points for the user (with recommendations)
1. Aggressive curve in v1.0?
   ★ Recommended: YES, include in v1.0. It is a signature part of
   this hardware type, it is only a ratio-curve change (no extra
   oversampling or detector path), and leaving it out would make
   preset 14 and the aggressive 10:1 sound unavailable until v1.1.
2. Name and code: "ReviComp DS" / RCDS?
   ★ Recommended: YES, keep both. "DS" follows the 76 / 2A pattern
   (short model hint without using the trademark) and RCDS does not
   clash with RC76 / RC2A.
3. Stereo link handling in v1.0?
   ★ Recommended: linked gain reduction, fixed, no switch in v1.0
   (same as ReviComp 76 / 2A). A link amount / unlinked mode can be
   a v1.1 candidate; adding it now widens the test surface for
   little gain on typical bus / vocal use.
4. Detector shaping range: Audio HP and Band Emphasis as ON/OFF
   switches, or as adjustable frequency / amount knobs?
   ★ Recommended: ON/OFF switches in v1.0, with the detector filter
   frequency / emphasis amount fixed at hardware-like values.
   That matches the hardware (both are switches there), keeps the
   GUI to the size above, and avoids turning DS into an EQ-style
   tweaking exercise. Adjustable versions are a v1.1 candidate.
5. Distortion amount: fixed (follows Input) or a separate amount knob?
   ★ Recommended: fixed, follows Input, in v1.0 (hardware behaviour).
   A separate amount knob decouples colour from compression in a
   way the hardware does not do, and can be reconsidered after the
   DAW check.

Approving this spec as-is means approving the ★ recommendations
above. Any point can be changed individually.

## 9. Confirmed / standing rules applied in this draft
1. Separate plugin per compressor type (user decision, 2026-12-03,
   for 76 / 2A; DS is added as a third, separate plugin).
2. No trademark names in the product name or GUI.
3. Standard features from the start: 12+ presets, user presets,
   A/B comparison with A->B copy, ON/OFF approx. 40 ms crossfade
   with DSP running while bypassed, Mix default 100 %, GR meter,
   small version display from the project definition.
4. Build does NOT start on this draft alone; it starts only after
   the user approves the specification (and, following the pattern
   of ReviComp 2A, the Mac build may still wait for a separate
   instruction).

## 10. Verification before delivery
- Linux local build first (VST3 / Standalone) as a code check only.
- DSP sanity checks: GR increases with Input at each ratio; knee /
  aggression increases from low ratios to 20:1 to Crush; 10:1 shows
  measurably different (two-stage, longer-tail) release from the
  other ratios at the same knob settings; Dist 2 is predominantly
  even-order and Dist 3 predominantly odd-order in a harmonic check;
  Audio HP reduces GR from a low-frequency-only signal but does not
  remove low frequencies from the audio output; Band Emphasis
  increases GR from a presence-band signal; Aggressive curve (if in
  v1.0) measurably changes the ratio curve; bypass is dry-only;
  no divergence / NaN; distortion aliasing check with/without
  oversampling.
- GUI layout budget verified arithmetically before the Mac build.
- Mac build on GitHub Actions; vtool minos reported separately for
  Intel and Apple Silicon. An empty result is reported as
  unverified, not passed.
- Artifact confirmed to contain VST3 and AU before delivery.
- DAW check by the user is still required after delivery; do not call
  the plugin finished before that confirmation.
