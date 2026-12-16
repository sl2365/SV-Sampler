# Changelog

## v1.20.13 — CMake 4.5.1

- Update the shared CMake executable path to `_Tools/cmake/_4.5.1/bin/cmake.exe` and source build requirements. No DSP or GUI changes.

## v1.20.12 — LFO tempo sync

- Added independent LED-only cutoff and pan LFO sync controls per sample layer, with separate saved free and synced rates, host tempo tracking, and MIDI Learn targets.
- Existing sounds default to free Hz; original phase and delay behaviour retained.

## v1.20.11 — Compiler warning fixes

- Rename the local phase-arrow bounds and centre variables in `drawSample` to eliminate MSVC C4457 and C4456 shadowing warnings. No rendering, parameter or audio behaviour changes.

## v1.20.10 — Always-available boundary MIDI Learn

- Expose START, END, L.START and L.END readouts as MIDI Learn targets on both layers even when no sample is loaded. Retain visible waveform marker learning and the existing LOOP visibility rules. Use the current parameter IDs, normalized CC mapping and per-note boundary validation; no DSP, parameter schema or preset format changes.

## v1.20.9 — Independent LFO phase inversion

- Add four independent normal/inverted phase arrow buttons for layer cutoff and pan LFOs. Save and automate each switch, including MIDI Learn; normal is the default. Invert the existing sine output without additional oscillators or changes to phase timing.
- Append parameters to retain existing IDs and order. Existing saved sounds may omit only the four new phase controls, which restore as normal. No theme schema or pattern changes.

## v1.20.8 — Shared theme and zoom consistency

- Use `.xml` theme files, sorted recursive Themes-folder Load menu, direct associated-file Save with confirmation, and Save As destination selection. Preserve the 21-role XML schema and plugin-owned palette; old `.theme` files can be renamed manually.
- Scale the floating Theme Editor with per-instance GUI zoom; align swatches, preserve the native hex preview at rest and support editable/pasteable RGB hex values.
- Match Template v0.1.41 logo zoom menu geometry and standard font; show current zoom in the heading and tick matching standard choices. Existing MIDI Learn accent and small SYNC LEDs already comply. No Template-only controls or audio changes.

## v1.20.7 — Glide playback highlight

- Draw the existing themed playback outline around the active GLIDE cell in both sequencers, including steps with Glide disabled. Reuse the shared cell geometry; no changes to sequencing, audio parameters or DSP.

## v1.20.6 — Compact bold readouts

- Reduce oversized main-canvas bold text to 10.5 px for rotary/sample values and help, and 10 px for master volume, filenames and sequencer step values/numbers. Match the visual proportions in the SV-Drummer comparison rather than copying its nominal font size. Use shared font constants for matching mouse and MIDI Learn geometry. Preserve popup menus, Theme Editor typography, layout, colours, parameters and DSP.

## v1.20.5 — Logo version alignment

- Right-align the version readout to the fitted visible logo edge and align it with the bottom of the logo, using the transparent lower-right area. Preserve the logo dimensions, zoom hit area and all other header geometry. No DSP or parameter changes.

## v1.20.4 — Interface precision and readability

- Revised header arrangement, separator, logo/version space, sequencer icon and LED groups.
- Matched SV-Drummer popup sizing and bold 12.5 px readouts; enlarged theme list and RGB captions.
- Increased waveform height by 8 px and matched page-to-help-strip clearance; coloured sequencer surrounds.
- Thinner loop cursors, visible and draggable only while LOOP is enabled; retained ROOT/TUNE wheel support.
- No processor, audio parameters, palette roles or DSP changes.

## v1.20.3 — Plugin-controlled themes

- Remove theme palette serialization and restoration from DAW state, including ignoring palette attributes in older saved states. Retain host recall of per-instance zoom and page, plus audio parameters and sample paths. Keep explicit Set as Default, theme files and portable-first settings storage unchanged. No DSP or parameter schema changes.

## v1.20.2 — SV-Sampler identity

- Rename product, CMake targets, output binary and portable data directory to the final SV-Sampler identity. Use `svs1` with manufacturer `sl23` and bundle ID `com.sl23.svsampler`. Existing host projects using the provisional identity will not automatically resolve the renamed instrument. No migration code. Internal state tags, parameters, DSP and GUI code are unchanged.
- README Requirements lists usage requirements only; source-build dependencies remain under Build. Update badge destinations and screenshot references to match the new name. Preserve local Resources and historical changelog entries.

## v1.20.1 — Remove master Power

- Remove the master Power LED, tooltip, hit area, MIDI Learn target and underlying parameter. Preserve native host bypass, master volume, all other controls and existing panel geometry. No legacy parameter adapter. Presets saved with the former Power parameter are not accepted by the strict current preset validator.

## v1.20.0 — Release version

- Promote v0.1.20 to v1.20.0 at the user’s request. Update the CMake/VST3 version and build banner; no functional, DSP, GUI, preset or parameter changes. Historical development versions are unchanged. Windows release build and host verification remain outstanding for this package.

## v0.1.20 — Functional review and timing corrections

- Use double-precision ADSR levels and increments to prevent accumulated rounding errors on long attack, decay and release settings. Keep final sample gain arithmetic in float. At 192 kHz a five-second attack previously reached only 0.986983 at its nominal endpoint; the corrected level is 1.0.
- Schedule sequencer gates against the fractional step grid rather than rounded audio-frame starts. A 100% duration now ends at the next step boundary, without a one-frame accidental overlap; longer gates and Glide retain their intended semantics.
- Reviewed all six playback modes, pitch, trim and loop safety, ADSR, sustain, voice-token release, Glide, sequencer timing and preset/state recall paths. Standalone C++17 tests at 44.1, 48, 96 and 192 kHz: 24 exact mode traversals, 7,200 randomized voices, 768 gate timing cases, 768 Glide/rest cases, 10,000 envelope previews, pitch and sustain checks, WAV loop metadata fixture and MIDI export header/validation checks. ASan/UBSan passed. 1,179,648 channel samples were bit-identical to v0.1.19 at neutral envelope settings without note-off.
- Preset and host-state paths reviewed statically only: ordinary preset loads validate parameters and decode both files before applying; collected presets use relative paths, DAW state uses external absolute paths. Audio-thread transition during a live preset change and full JUCE/Windows round trips remain unverified. No preset schema, routing, GUI, filter, delay or playback-direction changes; Resources excluded. Standalone regression source in tests/FunctionalReview.cpp.

## v0.1.19 — LOOP and SOLO button contrast

- Reuse the shared mode-button background and outline renderer for both layers’ LOOP and SOLO controls. Active LOOP uses its own loop-marker role and active SOLO uses Active controls / solo, with a 19% tint over the inset background. Both states retain Values / header text. Remove the previous solid-fill overpainting; keep layout, hit areas and header button appearance unchanged.
- GUI-only change. Processor, DSP, parameters and palette schema unchanged. Source comparison and ZIP integrity checks passed; Windows build and host visual checks pending. Resources excluded.

## v0.1.18 — Header colour consistency and Theme window stacking

- Use one header-mode renderer for Preset, SEQ, Theme and MIDI Learn, with a common theme-accent glyph, border and tinted active fill. Inactive glyphs share the Values / header text role; MIDI Learn target colours are unchanged. Remove fixed gold header fills.
- Keep the floating Theme Editor always on top while editing. Temporarily release topmost status around sample and share file choosers and overwrite/delete confirmations, restoring after completion or cancellation. Anchor the swatch popup to its list at the clicked screen position. Explicitly clear topmost on close/teardown. Defer sample chooser destruction and loading to a guarded message-thread callback.
- Review saved-reset snapshot capture and MIDI capture before internal/native bypass; no DSP or processor changes. Source and ZIP checks only. Windows compilation, desktop stacking (including other applications), modal cancellation, popup behaviour, saved resets and host shutdown remain unverified. Resources excluded.

## v0.1.17 — Theme colour clipboard and GUI review

- Add a themed Copy/Paste context menu to every theme component row. Keep an editor-local colour clipboard; Paste disabled until Copy, repeatable pastes, no system clipboard or sound-parameter changes. Capture the target role in a lifetime-safe asynchronous callback; refresh the selected picker, swatch list and main interface.
- Match the active SEQ button to the preset browser's shared muted gold fill and theme-accent border/glyph. Restore pointing-hand cursors for sample loading/browsing, loop, playback direction and filenames; suppress the overview drag cursor when no sample is loaded. Correct stale waveform/help text and exclude Glide cell gaps from Glide help.
- Reviewed hit areas, reset gestures, popup styling, floating Theme Editor lifecycle and preset browser source against AGENTS.md. Changes are limited to editor code, version and documentation; processor, parameter schema, DSP and file formats unchanged. Static checks and ZIP integrity verified; Windows compilation, actual pointer behaviour, asynchronous menu interaction, zoom and host shutdown remain unverified. Resources excluded.

## v0.1.16 — Sequencer controls and idle CPU optimisation

- Remove the redundant Glide 0/1 right-click menu; preserve left-click toggle, middle-click reset and other step editing. Add separate GLIDE RAND/RESET buttons (all 32 steps, independently per sequencer); reposition Velocity and Duration groups alongside their lanes. Use shared painted button geometry for drawing, clicks, cursor and help.
- Rename HOST SYNC to SYNC, including its hit area and help. Darken RATE dial bodies using the existing inset theme role; use the control-label theme colour for the full dial track. No additional panels or palette-schema changes.
- Skip reading the 164-parameter pattern snapshot on stopped-sequencer blocks without MIDI, while retaining host transport handling and refreshing before MIDI or active processing. Cache the latest held MIDI key index; rescan the 2,048 slots only when the most recently held key is removed (including channel clear). Preserve last-note priority, timing and gate/Glide behaviour.
- Standalone C++17 baseline comparison at 44.1, 48, 96 and 192 kHz: 200,000 blocks, 204,767,032 frames and 332,387 matching trace events, including random pattern edits, rests, overlapping gates, Glide, repeated keys, channel clears, idle/resume and resets. 53,128 idle pattern refreshes skipped in the simulated block scheduler. Warning-enabled compile and ASan/UBSan passed. Processor integration and GUI geometry checked statically; Windows compilation, PHI interaction and full-plugin CPU measurements unverified.
- No changes to sample/voice/filter/delay DSP, sound parameters, presets or theme formats. Resources excluded.

## v0.1.15 — Shared delay CPU optimisation

- Cache the sample-rate-dependent delay smoothing coefficient in prepare; replace four per-frame circular-buffer modulo calculations with two shared wrapped stereo indices. Preserve fractional interpolation, feedback, automation smoothing, history validity, reset and bypass arithmetic. No new allocation or state schema.
- Standalone C++17 regression: 62,233,674 bit-exact channel comparisons versus v0.1.14 at 44.1, 48, 96 and 192 kHz, including minimum/maximum delay, multiple ring wraps, randomized automation, feedback, silence, bypass and reset. ASan/UBSan and warning-enabled compile passed.
- Isolated Linux GCC -O3 delay benchmark (median of five alternating runs, four million frames each) measured approximately 50–52% less elapsed processing time at 48 and 192 kHz with static and changing delay times. This is not an end-to-end VST3 CPU measurement.
- GUI, parameters, processor routing and other DSP unchanged. Windows JUCE build, listening and host CPU testing remain unverified. Resources excluded.

## v0.1.14 — Sample removal and empty-layer optimisation

- Fix C4458 by renaming the local resize constrainer variable.
- Add a compact theme-coloured X beside each SOLO button, disabled for an already empty layer; unload the selected sample or clear a missing-file reference without deleting files. Reuse the existing sample mailbox and waveform refresh, reset SOLO, retain all other sound settings and pattern data.
- Skip empty-layer control updates, MIDI dispatch, voice rendering and melodic sequencing using the audio-thread sample view. Empty-layer SOLO cannot mute the remaining sample. Existing shared delay tails remain intact. New key press required after loading into an empty layer.
- Standalone voice reset/reload and sequencer tests, static wiring and archive checks; Windows compilation, host GUI, preset round-trip and measured CPU remain unverified. Resources excluded.

## v0.1.13 — Two-pane preset browser, Favourites and resizing

- Two scrollable panes with an indented folder hierarchy and separate preset list, persistent browser during auditioning, natural sorting, Refresh and Favourites. Exclude collected sample folders and symbolic-link directories from the hierarchy.
- Template-style list glyph replaces PRE; left-click opens/closes the browser, right-click accesses the preset menu. Preserve existing save/load, collection and Copy/Paste/Delete confirmation paths.
- Favourite stars and Add/Remove button; store relative paths in Settings/Favourites.xml, with removal after confirmed preset deletion. Header arrows follow visible list while open.
- JUCE bottom-right resize grip, fixed aspect ratio and 75–300% limits, instance zoom persistence and existing logo zoom menu. No DSP, sound parameter or file schema changes.
- Static source, archive and geometry checks only; Windows compilation, host resize behaviour, preset dialogs and large-library performance remain unverified. Resources excluded.

## v0.1.12 — Waveform ADSR overlays, master controls and MIDI Learn

- Live root-pitch ADSR previews on both waveforms with independent theme colours, trim/zoom and mirrored Reverse direction.
- Automatable master volume (-60 to +12 dB, 0 dB Init), smoothed final output, and instrument power switch.
- Processor-owned absolute MIDI CC mapping, independent Settings persistence, custom-drawn Learn outlines and CC badges on both pages; capture before internal/native bypass.
- No legacy parameter, preset or theme conversion code. Existing voice, sequencer, filter and delay engines unchanged.
- Standalone envelope geometry and source archive checks performed; Windows compilation, DAW interaction, MIDI routing, persistence, audio and shutdown tests pending.

## v0.1.11 — Six-pixel panel spacing and portable sound presets

- Move filter/output panels upward 14 px; retain six-pixel vertical, horizontal and outer margins, with a separate delay raised 8 px. Waveforms and window size unchanged. Drawing, knob/LED hit geometry and tooltip routing updated together.
- Add scrollable category/preset list, header arrows, PRE Load/Save/Save As/Save As with Samples/Init, and Copy/Paste/Delete context menu. Explicit confirmation for overwrites and Trash/Recycle Bin deletion.
- Save current audio parameter tree and both sample references, excluding all theme/interface settings. Optional original-format sample copies use unique adjacent folders and relative paths. Decode both samples before applying a preset. Use temporary XML replacement; retain older collections on overwrite or deletion. No previous schema adapters.
- Audio engines unchanged; decoder refactored to allow validation before publication. Source and archive checks only; Windows build, GUI, file dialogs and actual preset round-trip remain unverified. Resources excluded.

## v0.1.10 — Floating Theme Editor, LFOs and stereo send delay

- Theme Editor opens centred over the main GUI as a separate desktop window. Retain its 590 × 420 layout, live swatch list, colour picker and file operations; drag outside the editor. Explicitly detach on close/teardown.
- Independent cutoff and pan sine LFOs per layer (0.01–20 Hz, 0–100% depth; zero-depth defaults); filter modulation spans up to four octaves. Existing controls and automation/reset gestures extended to the new parameters.
- Shared stereo send delay with independent post-output sends, smoothed free time (1–8000 ms) or host-synced straight/triplet divisions, feedback 0–85% and additive wet MIX. Default off. Preallocated delay storage; no audio-thread allocations.
- Standalone C++17 DSP tests and ASan/UBSan passed at 44.1, 48, 96 and 192 kHz, including 983,040 neutral playback comparisons, modulation, stereo impulse timing/feedback and delay reset. Windows JUCE compilation, desktop window/dialog interactions, in-host audio and CPU measurements remain unverified.

## v0.1.9 — Shareable themes, shaped sample panels and pattern files

- Drag the Theme Editor title strip within the editor; retain the existing colour list and picker. Load, Save and Save As for complete palette-only `.theme` files. Two independent layer-shaped surrounds enclose filter/output sections while preserving a 6 px gap to the shared delay, unchanged waveform height and window size.
- Both PATTERN menus support Copy, Paste, Load, Save, Save As and Save As MIDI. Native `.pattern` files contain all 32 steps, rate, sync, length and Glide, independent of ON and sample settings. Validate whole files before loading. Named saves confirm overwrite after normalising extensions; temporary-file replacement, safe async callbacks and cancellation. Theme/pattern file associations are instance-local.
- Standard single-track MIDI export at 960 PPQ, reference 120 BPM, layer ROOT, active steps, velocity and gate timing. Discrete MIDI notes omit sampler-specific Glide; overlapping equal pitches use separate channels.
- No DSP or sequencing-engine changes and no legacy adaptation. Standalone MIDI timing/range checks and archive validation; Windows build, dialog behaviour and GUI/host testing remain unverified. Resources excluded.

## v0.1.8 — Glide, expanded rates and theme component list

- Per-step saved/automatable Glide in both sequencers. A held linked gate transfers its exact voice token into the adjacent sounding step and slides pitch and velocity without restarting playback or ADSR. Short gates, rests, or inactive/stolen voices break the link. Preserve ordinary overlapping gates when not linked.
- Sixteen ordered straight/triplet rates from 1/64T to two bars, default 1/8; no development-version rate migration. Zero semitone/octave cells use drawn dots; Glide uses a vector arrow. Paint velocity across steps, interpolating skipped columns in a fast drag. ROOT and TUNE support stepped wheel changes on visible text.
- Theme Editor replaces component dropdown with scrollable 17-row swatch/name list on the left, retains existing picker/reset/default operations on the right. Palette remains independent of audio. Main window dimensions and Resources unchanged.
- Standalone C++17 ASan/UBSan tests passed for linked gates, short gates, rests, 200% gate transfer, independent clocks, all 16 divisions and directional voice pitch ramps at 44.1/48/96/192 kHz. 1,572,864 sample-exact non-glide comparisons against v0.1.7 passed. Windows JUCE compilation, actual GUI interactions and in-host listening remain unverified.

## v0.1.7 — Second melodic sequencer and precise control hit areas

- Both 32-step sequencers now operate independently, with distinct parameter IDs, rate, sync, length, velocity, duration, semitone, octave, playheads, reset/randomise and saved reset values. Existing Sequence 1 IDs are unchanged.
- The sequencers use separate key states and gate-token queues and route only to their own sample player. Each disabled sequencer restores direct MIDI routing to its own layer.
- Restrict custom-drawn dials to the visible rotary circle, heading and value; LED groups to the LED-to-label span; sample boundary/pitch fields to visible text; waveform markers to their painted strokes and triangle handles. Apply the same geometry to mouse cursor, click, wheel and help checks. Restrict the sequencer length control to its visible track/thumb. Existing valid drags retain capture. No layout or theme changes.
- Document the visible-only hit rule in AGENTS.md. Preserve the existing DSP and melodic sequencer engine. Glide, pattern files and MIDI export remain pending.

## v0.1.6 — Main layout and first melodic sequencer

- Correct MSVC C4457 by removing the shadowing `b` variable in the filter drawing code. Arrange bottom panels FILTER 1, OUTPUT 1, DELAY, FILTER 2, OUTPUT 2 on one row, with 6 px gaps. Both waveform panels gain 65 px vertically (132 to 197 px), without changing the 926 × 550 window. Updated markers, readouts, overview, drag/drop, knob, LED, numeric entry and help hit regions to match. Delay is a placeholder until its DSP stage.
- First internal melodic sequencer: 1–32 steps, seven rate divisions (1/32–two 4/4 bars), host tempo sync or fixed 120 BPM free clock, 0–100% velocity with rests, 1–200% duration with true overlapping gates, ±11 semitones and ±3 octaves. Key-triggered phase and last-held-key priority; release all gates on last note-off, host transport stop in sync mode, or bypass. Per-note gate tokens prevent identical-pitch or stale sample-replacement note-offs releasing the wrong voice. Sequence 2 remains a visual placeholder; Sample 2 still plays direct MIDI. No glide, pattern file operations, external MIDI output, PPQ phase-lock or sequencer sustain pedal yet.
- Saved/automatable sequence parameters, interactive length and rate, step bar editing, semitone/octave selection menus, lane randomise/reset, reset all, active step highlighting and dimmed inactive steps. No additional theme roles or artwork changes. Rate and length factory/saved resets and lane-bar reset gestures.
- Standalone C++17 tests at 44.1/48/96/192 kHz passed under ASan/UBSan: gate timing, overlapping same-pitch release, rests, pitch offsets, key priority, clock divisions, stale-token rejection, previous ADSR/filter/pan/volume controls and 1,048,576 extreme render frames. 1,638,400 sample-exact comparisons against v0.1.5 across playback modes, envelopes, filter and output. Static panel/hit geometry, source version and archive integrity checks passed. Full Windows JUCE/VST3 compilation, GUI fit in a host, actual MIDI/DAW timing, state restoration, listening and CPU measurements remain unverified. Resources excluded.

## v0.1.5 — Sample positions, marker contrast and layer controls

- START, END, L.START and L.END display integer source-sample positions rather than percentages. Right-click numeric entry for boundaries/crossfade and new dials; Enter commits, Escape/focus loss cancels. Existing normalized host parameters, region conventions, snapping and automation retained; single-frame precision on very long files remains limited by float normalization.
- Separate darker amber/teal loop marker and LOOP button colours, contrasting marker strokes, independent sample boundary and playback cursor roles (17 theme roles total). Existing palette keys retained.
- Per-voice linear ADSR (0–5 seconds, sustain 0–100%); default 0/100/100%/5 ms. Envelope settings captured at note-on; independent sustain pedal and release.
- Per-layer two-pole stereo TPT SVF with mutually exclusive LP/HP/BP and deselect-to-bypass; cutoff 20 Hz–20 kHz and resonance 0–100%. Live stereo balance and volume -60 to +12 dB, smoothed gain transitions. Fixed-size stack scratch buffers, cached coefficients, idle skip, no realtime allocation. Nine saved/automatable parameters per layer; drag, wheel, reset and numeric entry.
- Standalone C++17 ASan/UBSan tests passed: ADSR timing, sustain/release, silent sustain, pan/volume, filter response and channel isolation at 44.1/48/96/192 kHz, 1,048,576 extreme render frames. Previous playback regression passed 1,638,400 exact forward-playback comparisons and 1,536,000 randomized directional frames; embedded-loop fixtures passed. Windows JUCE/VST3 compilation, actual GUI, host automation, listening and CPU measurements remain unverified. Resources excluded.

## v0.1.4 — Loop editing and playback directions

- Independent saved/automatable LOOP, Forward/Bounce/Reverse, L.START, L.END and XFADE parameters. All six direction/loop combinations, note-gated looping, per-voice settings, bounded wrap/reflection at arbitrary pitch increments, 0–100 ms forward/reverse overlap crossfade capped for short loops. Bounce uses continuous reflection. Existing forward non-looping audio is unchanged.
- Layer-coloured LOOP button and separate loop handles remain visible at overlapping sample boundaries. Drag/readout/wheel editing, zero-crossing snapping, resets and help strip integration. Existing layout, theme and sequencer scaffolds retained.
- Detect standard WAV smpl and AIFF/AIFC INST/MARK sustain loops off the audio thread; first valid supported loop, inclusive endpoints converted to exclusive playback bounds. Auto-enable and set direction on manual load; preserve DAW state on restore. Other metadata formats and finite repeat counts are not supported.
- Standalone C++17 ASan/UBSan tests passed: all direction trajectories, wrap crossfade positioning, sustain/release, embedded-loop fixtures, 1,638,400 exact v0.1.3 sample comparisons and 1,536,000 randomized directional render frames across 44.1/48/96/192 kHz. Windows JUCE/VST3 compilation, actual file decoding/metadata integration, GUI, listening, host automation/state and measured CPU remain unverified. Resources excluded.

## v0.1.3 — Non-destructive waveform editing

- Independent START/END parameters and draggable waveform markers/readouts, wheel nudges, factory/last-state resets and host-state recall. Valid nonempty regions are captured at note-on; existing voices continue unchanged. No source file modification; interpolation cannot read outside the selected region. Short trimmed-boundary tapers, unchanged untrimmed audio.
- Cursor-anchored waveform zoom, overview scrolling, independent snap settings and right-click Fit selected region/Reset waveform zoom. Bounded zero-crossing search with Shift override, left-channel reference for stereo. Precomputed 8192-bin overview with real-sample detail at high zoom; immutable shared UI audio snapshots, no extra sample copy, no realtime shared-pointer operations or allocations.
- Retain existing GUI geometry, theme roles, two-page navigation, sample loading and sequencer scaffolds. No loop/reverse/bounce processing yet. Resources excluded.
- Standalone C++17 tests: 1,966,080 sample-exact comparisons with v0.1.2, trimmed-boundary playback, interpolation, overlapping regions, invalid/tiny regions, snapping and viewport invariants at 44.1/48/96/192 kHz; existing voice regression and ASan/UBSan checks passed. Windows JUCE/VST3 compilation, host automation, state recall, actual GUI interactions, listening and performance remain unverified.

## v0.1.2 — Dual sample playback

- Two independent 16-voice pitched stereo sample engines with linear interpolation, MIDI note timing, velocity, sustain, short fixed release/end taper and voice stealing. Both layers receive MIDI; independent ROOT, TUNE and SOLO are host parameters.
- Adapt SV-Drummer file decoding, codec flags and min/max waveform generation; LOAD, drag/drop, file browsing, filename folder navigation, actual waveform and latest-voice playhead. Decode off the audio callback with a 128 MiB per-layer decoded limit; no allocation or lock in voice rendering; pointer mailbox retires samples off-thread.
- DAW state stores sample paths and parameters; missing files display a warning. Portable collection, looping, waveform editing, envelope/filter/output controls and sequencers remain later stages. Existing theme and page layout retained. Resources excluded.
- Standalone voice engine tests and archive checks; Windows JUCE compilation and DAW audio/GUI/host-state tests pending.

## v0.1.1 — Build fix

- Explicitly qualify the waveform cursor colour role as `samplerTheme::cursor` to avoid a name collision with the private JUCE Component cursor member (MSVC C2248/C2664). No GUI, colour palette, DSP or behaviour changes.
- Windows compilation and host testing remain pending.

## v0.1.0 — Instrument and theme foundation

- New stereo Windows x64 VST3 instrument project; provisional Sampler identity (`smp1`, `com.sl23.sampler`, manufacturer `sl23`). No legacy Template distortion or filter processing included.
- Template-derived charcoal styling, header, rotary geometry, vector MIDI icon, compact radio helper and stepped dropdown handling.
- Fixed-size SAMPLE and SEQUENCERS pages: two simultaneous sample layouts; two vertically stacked and column-aligned 32-step melodic grid layouts. The page icon switches pages without changing window dimensions.
- Theme settings panel with 14 semantic colour roles, live preview, individual/all factory reset, explicit default save and instance-specific DAW state; settings stored separately from future sound presets.
- Logo zoom menu (75–300%); current size/page saved in DAW state, explicit default size for new instances. Transparent PNG logo and optional JPEG placeholder included for the initial package only.
- Stage 1 is intentionally silent. Sample loading, DSP, sequencer playback/editing, MIDI Learn mappings, preset browser and audio controls are not yet implemented; painted controls are visual scaffolds, not active parameters. Artwork background display deferred while the component-colour editor is established.
- Validation: standalone C++17 palette test, source/build consistency, layout arithmetic, artwork and archive checks. Windows JUCE 9.0.4 compilation, host display, settings persistence in host and normal host shutdown are not yet verified.
