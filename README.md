# Drumz — Percussion Lab

**A native desktop percussion synthesizer for strange one-shot sounds.**  
Built for making kits for the Roland TR-8S, SP-404 and other hardware samplers.  
Deep synthesis, a small CC0 sampled transient layer, live auditioning, no browser.

![Drumz screenshot](docs/screenshot.png)

Drumz is a C++/JUCE standalone instrument for making **sample kits from scratch**. It skips the
sample-pack library and gives you one deliberately broad synthesis voice: start with a body, a
chirp, a bell, a creature, a machine or some digital debris, shape it live while it rings, and
render it to a sampler-ready WAV.

It is designed around the way hardware drum machines and samplers actually work. Dial in a sound,
hit **+ ADD CURRENT**, repeat until the kit is full, then use **EXPORT LIST...** to render the whole
queue to one folder in a single pass. Samples are trimmed automatically, loudness-matched, given
unique filenames (optionally under a generated base name), and exported as plain WAVs. Need 11
sounds for a TR-8S kit? Queue 11 and export. Want a fuller bank for the SP-404? Keep adding — the
list has no fixed limit.

The sequencer is only there to audition sounds. The kit is the point.

> **Built entirely with DeepSeek.** Drumz is a completely vibe-coded project: DeepSeek generated the
> application code, factory presets and documentation under human direction, while the project
> author provided the requirements, feedback and testing. DeepSeek is not affiliated with this
> project and has not endorsed it.

---

## Quick start

1. Get a build: download the latest Windows x64 files from the
   [Releases page](https://github.com/DidsALaPlage/Drumz/releases/latest), grab the
   `Drumz-Windows-x64` artifact from **Actions**, or build from source (see
   [Building from source](#building-from-source)). Then run `Drumz.exe`.
2. Click **TRIGGER** or press **`T`**. Turn a knob and keep listening: **AUTO AUDITION** fires a
   fresh hit once you pause.
3. Pick a different sound in the **LIBRARY**, or use **MUTATE** / **RANDOM** to explore.
4. Choose a format in **EXPORT**. Press **+ ADD CURRENT** to collect sounds in the export list, then
   **EXPORT LIST...** to render the whole list in one folder. **EXPORT WAV** saves just the current
   sound, and **EXPORT ALL** renders the entire saved library.

The audition sequencer is only for listening and tweaking. A single hit is what gets exported.

---

## What is in the app

### A deliberately wide voice

There are **47 voice parameters**: 40 knobs, 3 full-width sliders and 4 selectors. Every one of them
is live: if a hit is still ringing, moving a control reshapes it in real time. Auto Audition then
re-fires the complete envelope after your hand settles for about 115 ms.

| Section | Controls | What it does |
|---|---|---|
| **SOURCE** | Wave selector; Pitch; Pitch Env; Sweep Time; Pulse Width; Partial Ratio/Mix; FM Ratio, Amount, Feedback, Decay; Ring Amount/Ratio; Noise; Noise Tone; Fold | Five carrier waves (sine, triangle, saw, square, pulse), a second inharmonic sine partial, two-operator phase-modulation FM with operator feedback, ring modulation, tilted noise and a wavefolder. |
| **FILTER + COMB** | Filter mode; Cutoff; Resonance; Env Amount/Decay; Comb Tune, Feedback, Mix | A two-pole state-variable filter (low-pass, band-pass, high-pass, notch) followed by a tuned feedback comb for tubes, bodies, wires and metallic reinforcement. |
| **AMP + SHAPE** | Attack; Hold; Decay; Level; Drive; Crush; Rate Reduce | A one-shot A-H-D amplitude envelope, then tanh saturation, bit-depth reduction down to 2 bits, and sample-and-hold rate reduction up to 64x. |
| **TRANSIENT** | Type; Level; Tune; Decay | A short CC0-sampled attack added after the synth's filter, amp and shape stages, so it stays audible even when the procedural voice is heavily filtered, folded or crushed. Choose clap, clave, woodblock, slapstick, anvil, brake drum, shaker, tambourine, bongo, darbuka or guiro. `OFF` leaves the voice fully procedural. |
| **MOTION** | LFO target; LFO Rate/Depth | A sine LFO can move pitch, cutoff, fold amount, amplitude (tremolo) or pan (autopan). |
| **SPACE** | Delay Time, Feedback, Mix, Mod; Reverb Size, Damping, Pre-Delay, Mix; Width | A stereo cross-fed modulated delay, then a pre-delayed reverb and mid/side width control. |

Every section header also has its own small **RAND** and **MUTATE** buttons. They operate only on
that section: for example, **RAND** in MOTION changes the LFO target, rate and depth without touching
the oscillator or the amp, while **MUTATE** in SPACE nudges a few delay/reverb/width values and
leaves the rest of the patch alone. The top-level **RANDOM** and **MUTATE** buttons still work on the
whole voice.

The voice renders through:

```
carrier + partial + FM + ring + noise
   -> wavefolder -> state-variable filter -> feedback comb
   -> amplitude envelope -> drive -> bit crush -> rate reduce
   + sampled transient (parallel attack layer)
   -> stereo delay -> pre-delayed reverb -> width -> level -> soft clip
```

The sequencer and the app are **not** emulating an 808. The factory bank is intentionally skewed
towards odd, textured, unusable-in-the-best-way sounds.

### Auto Audition

`AUTO AUDITION` is on by default. It turns playing with the synth into a feedback loop:

- While a sound rings, changes to the knobs are applied to the active voice immediately.
- After you stop changing controls for about 115 ms (plus a brief loudness analysis), Drumz fires a
  fresh hit so you can hear the whole envelope again.
- Retriggers are rate-limited to avoid machine-gunning while you drag.
- It is suppressed while the audition sequencer is playing. Press `A` or use the switch to disable it.

### Loudness matching

Different patches naturally have very different crest factors: a dense, squashed body and a single
clicking transient can share the same peak amplitude and still feel worlds apart. That is normal
for a sound-design instrument, so Drumz gives you two matching layers rather than hiding the
difference inside the patch:

- **LOUDNESS MATCH** (in the audition strip, on by default) applies a **monitor-only trim** so
  patches audition at a similar perceived level. The trim is derived with a K-weighted loudness
  analysis, targets −18 LUFS, and is updated a moment after you stop editing. It never changes the
  exported WAV or the saved parameters. Turn it off to hear raw levels.
- **EXPORT → NORMALIZE: LOUD** (the default) applies a K-weighted, gated integrated-loudness match
  in the style of ITU-R BS.1770, targeting **−18 LUFS** with a **−1 dBFS sample-peak ceiling**.
  `PEAK` gives the older peak-only behaviour; `OFF` writes raw levels.

Loudness matching cannot raise a high-crest patch past its peak ceiling without squashing its
transients, and Drumz deliberately does not add a limiter during export. Those few patches simply
stay at their peak-normalised loudness. Measured across the factory bank, peak-only normalisation
spreads the perceived level over about **13.8 LU**; LOUD mode brings that to about **4.7 LU**, with
31 of 32 factory sounds landing within 0.5 LU of the −18 LUFS target. The peak-limited factory
sound is *Mercury Drip*. The normalized level mode is printed under the format
summary in the EXPORT card (for example `LEVEL LOUDNESS -18 LUFS`).

### Presets

- **32 factory patches** in eight families: **Creature, Machine, Liquid, Mineral, Signal, Phantom,
  Percussive, Hybrid**. The Hybrid patches combine the synth voice with the sampled transient
  layer.
- **MUTATE** nudges a handful of parameters for a nearby variation.
- **RANDOM** builds a complete playable patch, biased towards unusual timbres.
- **INIT** returns to a neutral starting patch.
- **UNDO** (or `Ctrl+Z`) steps back through edits and randomizations.
- **SAVE / SAVE AS / DELETE** manage your own patches. Factory patches are read-only; saving one
  asks for a name and creates a user copy.
- The **FOLDER** button opens the folder containing user presets.

User presets and settings live in `%APPDATA%\Drumz` by default:

```
%APPDATA%\Drumz\
  settings.json          last patch, current parameters, tempo, pattern, export preferences, export list
  Presets\
    My Sound.json        one readable JSON file per user preset
```

The factory bank is embedded in the executable; the full parameter schema is in
`Source/core/Params.cpp` and the factory bank is `resources/factory_presets.json`. User presets are
ordinary JSON and can be copied, backed up or edited by hand.

For a portable install, set `DRUMZ_DATA_DIR` to any writable folder before launching. Presets and
settings then go there instead of `%APPDATA%\Drumz`.

### Audition sequencer

The strip under the header is a 16-step listener, not a production sequencer.

- Click steps to toggle them. Click the round button (or press `Space`) to play/stop.
- Tempo is 40–220 BPM. The monitor slider changes only what you hear; it does not affect exports.
- Stop (square button or `Esc`) also fades out any ringing voices.
- Trigger hits (`T`) are polyphonic and let tails overlap, including while the pattern is running.

### Export for a sampler

The **EXPORT** panel renders with the same voice code that plays live.

- **Formats:** 44.1 / 48 / 88.2 / 96 kHz; 16-bit or 24-bit PCM; 32-bit float; mono or stereo.
- **Length is automatic.** Each rendered one-shot is cut once its trailing audio falls below −50 dB
  relative to its loudest peak, with 20 ms of padding and an 8 ms cosine fade. A 12-second safety cap
  catches runaway feedback; ordinary sounds finish in under a few seconds and long ambient patches
  can run to about 9 seconds. There is no length slider to set by hand.
- **Normalize:** `OFF` / `PEAK` / `LOUD`. `PEAK` scales the peak to −1 dBFS. `LOUD` (the default)
  matches K-weighted, gated integrated loudness toward −18 LUFS while keeping sample peaks at or
  below −1 dBFS. If reaching the target would require limiting a very peaky sound, `LOUD` leaves it
  at its peak-normalised level instead of squashing the transient.
- **+ ADD CURRENT** pushes a snapshot of the current sound — including unsaved edits — into the
  **EXPORT LIST**. Add as many as you like; the list has no fixed limit. **REMOVE** deletes the
  selected row and **CLEAR** empties the list. The list is saved with your settings, so it survives
  a restart.
- **BASE NAME → RANDOM** generates a short, readable prefix such as `amber-fox`. When set, every
  file from **EXPORT LIST...** uses it: `amber-fox.wav`, `amber-fox 2.wav`, `amber-fox 3.wav`, and so
  on. Press **RANDOM** again for another, or **X** to clear it. With no base name, files use each
  queued sound's name instead. The chosen base name is saved with your settings.
- **EXPORT LIST...** asks for one folder and renders every queued sound with the current format
  settings. Without a base name, files use the sound's name and duplicate names get `Name 2.wav`,
  `Name 3.wav`, and so on. With a base name, all files in the batch share that prefix and increment
  from there.
- **EXPORT WAV** opens a native save dialog for the current sound. The suggested filename is advanced
  automatically: if `Mud Golem.wav` already exists in the folder, the dialog proposes
  `Mud Golem 2.wav`, then `Mud Golem 3.wav`, and so on. Changing the name by hand still lets you
  overwrite a file if you confirm it in the native dialog.
- **EXPORT ALL** asks for a folder and renders every factory and user preset with the current format
  settings. Files are named `Category - Preset Name.wav`; collisions get the same numeric suffix
  (`Category - Preset Name 2.wav`) instead of overwriting.
- Export All renders the saved library. The export list is the place for unsaved variations and for
  hand-picking a smaller kit; queue those with **+ ADD CURRENT** before exporting.

WAV writing is atomic: Drumz renders into a temporary file and replaces the target only after the
whole file is written, so overwriting an existing export with a shorter sound cannot leave a stale
tail behind.

### Live monitor and extras

- The **SIGNAL MONITOR** shows the latest live output samples and the current output rate.
- The output chain is soft-clipped at the voice and soft-limited at the engine stage so extreme
  combinations remain bounded. Export normalizes afterwards when requested.
- Settings, including tempo, pattern, Auto Audition state, monitor level, export choices and the
  export list, are restored on the next launch.
- The app uses a single native window. The title bar is the Windows title bar, not a decorative
  HTML frame.

---

## Keyboard shortcuts

| Key | Action |
|---|---|
| `Space` | Start/stop the audition pattern |
| `Esc` | Stop the pattern and fade out ringing voices |
| `T` | Trigger a single hit |
| `A` | Toggle Auto Audition |
| `Ctrl+Z` | Undo the last sound edit |
| `Ctrl+S` | Save the current patch (user presets save immediately; factory patches prompt for a name) |

Knob and slider gestures are recorded for undo. Double-click a knob or slider to return that
parameter to its neutral default. Every control has a tooltip.

---

## Some starting points

- **Screaming / torn:** SAW or PULSE, moderate FM Amount, raise FM Feedback, lower Cutoff, add
  Resonance and Drive. Short Sweep Time turns it into a shout.
- **Wet creature:** low Pitch, non-integer Ring Ratio, BANDPASS filter, Comb Mix up, moderate
  Resonance. The built-in *Wet Goblin* and *Mud Golem* are in this territory.
- **Glass / metal:** high sine or triangle, a non-integer FM Ratio, a high Ring Ratio, short Amp
  Decay, and a high Comb Tune. Try *Glass Fang* or *Tin Tooth*.
- **Broken digital:** Crush and Rate Reduce around 40–70, a very short Amp Decay, FM Amount high,
  and a short modulated delay tap. *Tape Guillotine* and *Mica Splinter* start there.
- **Ghost space:** long Attack/Hold/Decay, Noise, comb, a large Reverb, Pre-Delay and Width.
  *Hollow Choir* and *Breath Room* are long and quiet by design; normalize brings them up.
- **Squelch:** band-pass + high resonance + comb feedback with the filter envelope sweeping down or
  up. Negative Env Amount and negative Pitch Env are both allowed.
- **Hybrid attacks:** load a **TRANSIENT** and keep **DECAY** short for a dry click, tune it up for
  glassy snaps or down for wooden thuds, then bury it in the filter and comb. The four Hybrid factory
  patches — *Clap Golem, Clave Bell, Shaker Pidgin, Anvil Choir* — are a starting point.

Every control tooltip explains the parameters in context.

---

## Building from source

### Requirements

- Windows 10/11 (the checked-in build is a Windows x64 build; the JUCE/CMake source is portable in
  principle)
- Visual Studio 2022 Build Tools or Visual Studio with the **Desktop development with C++** workload
- JUCE 7.x source checkout (the build was made against **JUCE 7.0.5**)
- CMake 3.22 or newer

JUCE is not vendored into this repository. Clone the tested JUCE version first, either into
`C:\JUCE` or into a `JUCE` folder inside this checkout (which is git-ignored):

```powershell
git clone --branch 7.0.5 --depth 1 https://github.com/juce-framework/JUCE.git JUCE
```

The easiest build route is the repository helper, which finds CMake and JUCE automatically. Use
the `.cmd` wrapper so it also works when PowerShell script execution is restricted:

```powershell
.\build.cmd                 # build tests and the app
.\build.cmd -RunTests       # build tests and run them
.\build.cmd -TestsOnly      # only build/run the core tests
```

If your execution policy allows local scripts, `.\build.ps1` works directly. It has the same
switches.

By default it looks for JUCE in `.\JUCE`, `C:\JUCE`, `%USERPROFILE%\JUCE`, `/usr/share/juce` and
`/opt/JUCE`, then copies the finished app to `dist\Drumz.exe`. Use `-JucePath <folder>` or set
`JUCE_DIR` if your checkout lives elsewhere.

Manual CMake equivalent:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DDRUMZ_JUCE_PATH="$PWD/JUCE"
cmake --build build --config Release --target DrumzTests --parallel
cmake --build build --config Release --target Drumz --parallel
.\build\Release\DrumzTests.exe
```

A GitHub Actions workflow (`.github/workflows/build.yml`) checks out JUCE 7.0.5, builds the app,
runs the test suite and uploads `Drumz.exe` as an artifact on every push and pull request.

### Tests

`DrumzTests.exe` is a console test harness using the same DSP/export code as the app. It covers:

- parameter-table integrity, ranges, normalization and formatting
- loading and validating all 32 factory presets
- rendering every factory preset to 24-bit WAV and checking its duration, peak, RMS and finiteness
- 16/24/32-bit, float, mono/stereo, 44.1/48/96 kHz export paths
- the K-weighted loudness meter, loudness-normalised exports, the −1 dBFS ceiling and the measured
  spread reduction across the factory bank
- the live audition trim scaling the engine output
- embedded transient bank decoding, normalisation, OFF-bypass and all eleven transient types
- transient audibility under extreme filter/amp/shape settings, low level/short decay, bright high-pitched patches and random-patch section mutation
- immediate preview triggers using exact target settings, plus transient RAND/MUTATE staying active
- per-section randomize and mutate isolation across all six sections
- automatic filename incrementing for single exports and duplicate-free batch naming
- export-list rendering for twelve sounds with the same name producing twelve separate files
- readable random base-name generation and base-name-driven list filenames
- automatic tail trimming and the 12-second safety cap
- the overwrite/truncation regression for existing WAV files
- user preset save, overwrite, reload, malformed-file tolerance and delete
- extreme-parameter stability
- live engine transport, polyphonic trigger, preview trigger and stop fade
- the randomizer and mutator across many seeds

The current suite passes **1240 / 1240** checks. A quick DSP benchmark (not part of the normal test
run) is available:

```powershell
.\build\Release\DrumzTests.exe --bench
```

It renders a 4-second reverb/delay voice several times and reports real-time multiple on the
machine; the development machine measured comfortably above real time.

### Screenshot / development flags

The GUI has a small hidden utility for documentation and batch smoke tests:

```powershell
dist\Drumz.exe --screenshot docs\screenshot.png --with-sound
```

`--screenshot` renders the component tree to a PNG and exits. Without `--with-sound` it does not trigger a
voice. These modes do not write your normal settings or presets; the user preset library is still
read so the screenshot shows what you would actually see.

### Source map

```
Source/core/
  Params.*       parameter definitions, validation, formatting and lock-free store
  Voice.*        the complete per-voice signal chain
  Engine.*       polyphonic performance engine, sequencer timing, smoothing, audition trim
  Export.*       trim, fade, peak/loudness normalization, K-weighted loudness meter, batch helpers
  WavWriter.*    16/24/32-bit PCM and 32-bit float RIFF/WAVE writer with atomic replace
  Presets.*      embedded factory bank, user JSON library, path and filename handling
  Randomizer.*   full-patch and per-section random / mutate generators
  Transients.*   embedded CC0 transient bank and WAV decoding

Source/ui/
  App.*          JUCEApplication, main window and screenshot utility
  MainComponent.* state, audio callback, keyboard, transport, preset use, export flow
  Widgets.*      knobs, sliders, segmented selectors, switches, icon buttons, step grid, scope
  ParamCard.*    grouped parameter layout
  LibraryPanel.* searchable preset browser
  Panels.*       scope and export cards (including the export list)
  DialogOverlay.* in-window naming and confirmation dialogs
  LookAndFeel.*, Theme.h  visual language

resources/
  factory_presets.json, icon.png, icon-small.png
  transients/    CC0 transient WAVs, LICENSE-CC0.txt and PROVENANCE.md

Tests/TestMain.cpp
docs/screenshot.png
build.ps1, build.cmd
.github/workflows/build.yml
LICENSE
```

---

## Contributing

Issues and pull requests are welcome. Run `.\build.cmd -RunTests` before opening a pull request;
if you change synthesis or export behaviour, add or update a check in `Tests/TestMain.cpp`.

## License

Copyright (C) 2026 DidsALaPlage.

Drumz is free software: you can redistribute it and/or modify it under the terms of the **GNU
General Public License, version 3** (`GPL-3.0-only`). See [LICENSE](LICENSE) for the full text.
It is distributed in the hope that it will be useful, but without any warranty.

Drumz depends on **JUCE 7.0.5**, which is not vendored into this repository and is licensed
separately by Raw Material Software. JUCE 7 offers its own tiered licenses and a GPLv3 option; if
you build or redistribute Drumz binaries, make sure you comply with JUCE's license terms as well.
The CMake build sets `JUCE_DISPLAY_SPLASH_SCREEN=0`; change it to `1` if your JUCE licence requires
the splash screen.

The embedded transient samples in `resources/transients/` come from the **Versilian Community
Sample Library (VCSL)** and are released under **CC0 1.0**. Source paths, upstream commit and
modifications are recorded in [PROVENANCE.md](resources/transients/PROVENANCE.md), with the CC0
text in [LICENSE-CC0.txt](resources/transients/LICENSE-CC0.txt). CC0 is GPLv3-compatible and does
not add restrictions to the rest of the project.

---

## Notes and current limits

- This is a **standalone instrument**, not a VST3/AU/CLAP plug-in. WAV export fills the sampler role;
  a plug-in wrapper would be a natural next step.
- Audio output uses the **system default device**. There is no in-app device picker yet; choose the
  device in Windows sound settings.
- MIDI input, pattern chaining and swing are not implemented. The sequencer is intended as an
  audition tool.
- The prebuilt app is currently Windows x64 only. The CMake/JUCE source is portable in principle,
  but only the Windows build is tested by the CI workflow.
