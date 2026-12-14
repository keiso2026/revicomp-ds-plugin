# ReviComp DS - Progress

Date: 2026-12-14
Status: v1.0.0 Mac build succeeded on GitHub Actions on
2026-12-14 (Run #1, see "Mac build" section at the end).
GUI layout revised 2026-12-14 (see below).
Repository: https://github.com/keiso2026/revicomp-ds-plugin
DAW check by the user is still pending.

## What was implemented (per approved SPEC v0.1, all ★ decisions)
- Name ReviComp DS, code RCDS, vendor keiso, manufacturer Keis,
  bundle com.keiso.revicompds, JUCE 8.0.10, formats VST3/AU/Standalone,
  AGPLv3, universal binary setting for macOS (deployment target 10.13
  fixed before project() in CMakeLists.txt and in the GitHub Actions
  workflow file, which was created locally only and NOT run).
- DSP (Source/CompDSDSP.h):
  - Ratio 1/2/3/4/6/10/20/Crush switched, ratio-dependent knee
    (18 dB at 2:1 down to 3 dB at Crush), Crush threshold 6 dB lower.
  - Aggressive curve in v1.0: effective ratio x1.5, knee x0.6,
    threshold -4 dB - a measurable curve change.
  - 10:1 = simplified opto-style: attack blended towards ~10 ms,
    two-stage release (fast branch at knob release + slow branch at
    3x release + 0.4 s). No history/memory state - deliberately
    distinct from ReviComp 2A's optical memory model.
  - Attack 50 us - 50 ms (log-skewed range, ms parameter),
    Release 50 ms - 3.5 s (log-skewed), Input / Output -24..+24 dB.
  - Dist OFF / Dist 2 (asymmetric, even-order) / Dist 3 (symmetric
    tanh, odd-order); amount fixed, following Input; only the
    distortion stage runs through a 2x oversampler in the processor
    (identity when Off, so latency is constant).
  - Detector-only Audio HP (one-pole HP ~120 Hz on the detector
    signal) and Band Emphasis (presence band added to the detector
    signal), both ON/OFF switches; the audio path is never filtered.
  - Stereo GR linked (fixed, no switch), Mix default 100%,
    ON/OFF ~40 ms crossfade with DSP running while bypassed,
    VU-like GR meter value exposed to the editor.
- 14 factory presets as listed in SPEC section 6 (incl. Aggressive
  10:1), user presets ("User: <name>", save/delete, one JSON
  file per preset, message-thread file IO only), A/B comparison
  with A->B copy, persisted in the DAW state.
- GUI: originally 720x500 (see the 2026-12-04 capture below);
  replaced 2026-12-14 by the panel layout described at the end of
  this file. Title "ReviComp DS" only, version label bottom-right
  from ProjectInfo::versionString.

## Local verification (Linux, 2026-12-03)
- Configure: cmake -B build -DCMAKE_BUILD_TYPE=Release
  -DREVICOMPDS_BUILD_TESTS=ON, JUCE 8.0.10 reused from the sibling
  projects' local FetchContent source
  (/home/hatch/workspace/vst-simple-exciter/build/_deps/juce-src);
  local X11 headers under ~/workspace/x11-headers were needed for
  juceaide, as with the sibling projects.
- Build: succeeded (exit 0). Artefacts:
  build/ReviCompDS_artefacts/Release/VST3/ReviComp DS.vst3,
  build/ReviCompDS_artefacts/Release/Standalone/ReviComp DS,
  test binary build/ReviCompDSTest_artefacts/Release/ReviCompDSTest.
  (First attempt with full parallelism was OOM-killed by the
  compiler; the successful build used --parallel 2.)
- Tests: 42 checks, 0 failures - ALL TESTS PASSED (test.log).
  Measured highlights:
  - Pure GR grows with detector level at every ratio >= 2:1 and
    grows monotonically with ratio; 1:1 gives exactly 0 dB GR.
  - Crush -21.78 dB vs 20:1 -15.20 dB GR at 0 dB detector.
  - Aggressive curve at 4:1: -13.33 dB vs -9.00 dB GR (curve change).
  - Opto tail: envelope 0.391 vs 0.170 (normal) 0.5 s after a burst
    at identical Attack/Release settings.
  - Harmonics: Dist 2 H2=0.0498 vs H3~0.0000; Dist 3 H3=0.1061 vs
    H2~0.0000 (predominantly even / odd as specified).
  - Audio HP: detector mean |50 Hz| 0.243 vs 0.637 raw; processor
    50 Hz GR -7.17 dB (HP on) vs -15.06 dB (off); audio path at 1:1
    unfiltered (RMS 0.6359 vs dry 0.6364).
  - Band Emphasis: 6 kHz GR -8.13 dB (on) vs -6.86 dB (off).
  - Processor GR vs Input: -15.76 dB at +12 dB vs -6.76 dB at 0 dB.
  - 1:1 + Dist 3: GR 0.00 dB with measurable colour (peak 0.510 vs
    0.79 clean driven sine). Bypass RMS 0.3516 vs dry 0.3536.
  - Preset application, user preset file round-trip, A/B slots and
    A->B copy (incl. state save/load) all passed.
- Not measured / not claimed: distortion aliasing with vs without
  oversampling was not separately measured in this suite (the
  processor always runs the distortion stage oversampled); macOS
  minos is unverified because no Mac build has been run.

## UI capture (2026-12-04)
- A UI screenshot was taken on 2026-12-04 for the user's UI check:
  ui-capture.png in this folder, 720x500 px PNG (39,088 bytes).
- Method: harness-only snapshot program (Test/SnapshotMain.cpp,
  standalone project in snapshot/, main plugin build untouched)
  built against the plugin sources, run under xvfb-run. It creates
  the editor peerless (hosting it in a DocumentWindow under Xvfb
  died with an X BadAtom error), pumps the message loop for
  800 ms, then renders via createComponentSnapshot +
  juce::PNGImageFormat. No DSP or shipped GUI source was changed.
- Verified by opening the PNG: title, preset box ("Init"), A/B +
  copy buttons, ON toggle, all four main knobs with value boxes,
  Ratio label + 8 ratio buttons (4:1 highlighted), Aggressive toggle,
  Dist Off/2/3 buttons, Mix knob, Detector toggles (Audio HP /
  Band Emphasis), GR bar + "0.0 dB", and the "v1.0.0" version label
  all render; nothing is clipped. Notes: the A->B copy button's
  arrow glyph renders very small / dotted-looking in this Linux
  font environment, the Mix knob is smaller than the top-row knobs
  (by the layout in PluginEditor.cpp), and there is spare empty
  space at the bottom as per the layout budget above.

## 2026-12-14 - New GUI layout + pending fixes folded in

User supplied a reference layout image on 2026-12-14 and asked for
that layout. Implemented locally (v1.0.0 kept, never shipped, no
version bump):

- Window 720x448 (was 720x500). Header one row: Preset selector
  left, title centre, A / ">" (28 px, ASCII) / B + ON toggle right.
- COMPRESSION panel: Input knob left (vertically centred), Ratio
  stepped knob centre (8 detents, tick labels 1:1 / 2:1 / 3:1 /
  4:1 / 6:1 / 10:1 / 20:1 / Crush around the knob, selected tick
  highlighted, value label below), Attack top-right, Release
  below Attack. Ratio parameter ID / choice order / values
  unchanged, so presets, state and automation keep working; knob
  and parameter sync both ways (timer mirror, no feedback loop).
- OUTPUT panel: Mix knob top, Output knob below (all six knobs the
  same size), vertical GR meter right with 0 / -5 / -10 / -15 / -20
  scale, updated from the processor GR on the editor timer.
- Bottom row: COLOUR panel (Dist Off / Dist 2 / Dist 3 buttons +
  Aggressive toggle), DETECTOR panel (Audio HP / Band Emphasis).
  Version label small bottom-right from ProjectInfo::versionString.
  Arithmetic layout budget is at the top of Source/PluginEditor.cpp.
- Preset re-selection fix ported (was pending since 2026-12-10):
  plain PresetMenuButton trigger -> openPresetMenu() with the
  editor's own PopupMenu + processor requestPresetReapply()
  honoured by the apply poll (template pattern; no ComboBox
  showPopup() override). User preset save/delete stay in the menu.
- Generic-name cleanup (was pending since 2026-12-13): GUI /
  parameter display names now Crush (top ratio step) and
  Aggressive / "Aggressive Curve" (curve toggle), preset renamed
  "Aggressive 10:1"; parameter IDs and choice order unchanged
  (the curve parameter's ID string is kept for state
  compatibility). README.md, SPEC.md (incl. GUI section rewritten
  to the new layout), PROGRESS.md, CMakeLists.txt DESCRIPTION and
  source/test comments cleaned: grep for the old hardware /
  mode names over the upload-target files returns zero hits.
  (layout-proposals/ mockups are not upload targets and still show
  the old labels.)
- Local verification (Linux, 2026-12-14): build succeeded
  (VST3 / Standalone / test, --parallel 2, JUCE reused from the
  sibling _deps). Tests: 53 checks, 0 failures - the original 42
  DSP checks with measured values unchanged (Crush -21.78 dB vs
  20:1 -15.20 dB; Aggressive -13.33 vs -9.00 dB at 4:1; opto tail
  0.391 vs 0.170; Dist 2 H2=0.0498, Dist 3 H3=0.1061; Audio HP
  50 Hz GR -7.17 vs -15.06 dB; Band Emphasis -8.13 vs -6.86 dB)
  plus 11 editor-sequence checks: menu select applies a preset,
  preset button shows it, edited value survives a process block,
  reselecting the same preset restores its values, menu opens
  repeatedly (2nd/3rd opens select), dismissing the menu changes
  nothing, Ratio knob drives the parameter, external ratio change
  mirrors onto the knob.
- UI capture re-rendered: ui-capture.png, 720x448 px, checked by
  opening it: panels, tick labels clear of the Ratio label and
  value label (an initial overlap of the 1:1 / Crush ticks with
  the value box was found in the first capture and fixed by
  moving the value into its own label below the ticks), GR scale,
  bottom panels, ">" button legible, version label present, no
  clipping, no large empty area. The GR meter shows empty in the
  capture because no audio is running in the harness (GR = 0);
  its fill is driven by the same timer value as before.

## Mac build (2026-12-14, user instruction "ビルドして")
- Repository keiso2026/revicomp-ds-plugin created (Public) and the
  14 upload-target files pushed to main via the signed-in browser.
  The README Automator folder-action section rode with this first
  upload.
- GitHub Actions "Build macOS plugin" Run #1 succeeded:
  https://github.com/keiso2026/revicomp-ds-plugin/actions/runs/49283742791
- Artifact: ReviCompDS-macOS, 12.6 MB.
- vtool minos, all three binaries (VST3 / Standalone / AU):
  Intel (x86_64) 10.13 / Apple Silicon (arm64) 11.0. No empty or
  unparseable values.
- This documentation update rides with a follow-up push; the run
  that produces the delivered artifact is verified the same way.
- DAW check by the user - still required.
- Distortion aliasing with vs without oversampling still not
  separately measured.
