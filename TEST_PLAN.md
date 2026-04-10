# Test Plan — GranularTexture Plugin

## How to Test

Run the standalone app:
```
build\GranularTexture_artefacts\Release\Standalone\GranularTexture.exe
```
Click **"Load Audio File"** and pick a WAV or MP3. The plugin will loop it and process it in real time.

Use audio files with variety: a drum loop, a sustained pad/chord, a vocal, and a full mix. These cover different signal profiles the analyzer must handle.

---

## Phase 1 — Does It Make Sound?

These are pass/fail sanity checks. If any of these fail, there's a fundamental bug.

### Test 1.1: Audio passes through (dry signal)
- Load an audio file
- Set **Dry/Wet to 0** (fully dry)
- **Expected:** You hear the original file, unchanged
- **Failure sign:** Silence, distortion, or volume change

### Test 1.2: Grain output is audible (wet signal)
- Set **Dry/Wet to 100** (fully wet)
- Set **Presence to 50**
- **Expected:** You hear a granular texture — fragments of the input, scattered and overlapping
- **Failure sign:** Silence (grain engine not producing output), or just the dry signal again

### Test 1.3: Mix works
- Set **Dry/Wet to 50**
- **Expected:** You hear both the original file and the grain texture blended together
- **Failure sign:** Only one or the other

### Test 1.4: No clicks or pops
- Listen carefully at all Dry/Wet settings
- **Expected:** Smooth sound, no sudden clicks
- **Failure signs:** Periodic clicks (grain windowing bug), random pops (buffer overrun), crackle (CPU overload)

---

## Phase 2 — Does the Analysis Work?

Watch the 5 colored bars at the top of the UI while audio plays.

### Test 2.1: RMS bar (gold) follows volume
- Play a file with quiet and loud sections
- **Expected:** The gold bar rises during loud parts, falls during quiet parts
- **Failure sign:** Bar stays flat, or doesn't react at all

### Test 2.2: Flux bar (coral) catches transients
- Play a drum loop
- **Expected:** The coral bar spikes on each drum hit, then drops between hits
- **Failure sign:** Bar stays flat, or stays permanently high

### Test 2.3: Density bar (teal) reflects harmonic richness
- Compare: play a solo instrument (low density expected) vs a full mix (high density expected)
- **Expected:** Teal bar is lower for solo material, higher for dense mixes
- **Failure sign:** Bar doesn't change between different audio types

### Test 2.4: Flux Mod bar (purple) shows slow energy arc
- Play a file that has a build-up (e.g., a track that goes from quiet intro to loud chorus)
- **Expected:** Purple bar rises slowly during busy sections, falls during calm sections
- **Failure sign:** Bar mirrors the fast flux exactly (not smoothed enough), or doesn't move

### Test 2.5: Centroid bar (blue) tracks brightness
- Compare: play a bass-heavy sound vs a bright cymbal/hi-hat loop
- **Expected:** Blue bar is lower (left) for dark sounds, higher (right) for bright sounds
- **Failure sign:** Bar doesn't shift between dark and bright material

---

## Phase 3 — Does the Intelligence Work?

This is the core differentiator. The texture should adapt to the input.

### Test 3.1: Sparse input produces more grains
- Play a sparse signal (solo voice, single piano note with space between notes)
- Set Dry/Wet to 100, Presence to 70
- **Expected:** You hear a lot of grain activity filling the gaps between notes
- Now play a dense signal (full mix, distorted guitar, busy drum pattern)
- **Expected:** Grain activity reduces — the texture backs off because the source is already filling the space
- **Failure sign:** Same amount of grains regardless of input density

### Test 3.2: Transients trigger grain bursts
- Play a drum loop
- Set Tension to 80
- **Expected:** You hear a burst of grains on each drum hit (like a splash of texture)
- Set Tension to 10
- **Expected:** Grains are more continuous and smooth, less reactive to individual hits
- **Failure sign:** No difference between high and low Tension

### Test 3.3: Loud sustain produces tight grains
- Play a sustained chord or pad
- **Expected:** Grains are short and tight (the texture feels "dense" and close)
- Play a quiet, sparse passage
- **Expected:** Grains become longer and more atmospheric (the texture feels "open")
- **Failure sign:** All grains sound the same length regardless of input volume

### Test 3.4: Pitch follows brightness
- Play a dark bass sound
- **Expected:** Grain pitches tend lower
- Play a bright cymbal or synth lead
- **Expected:** Grain pitches tend higher
- **Failure sign:** Grain pitch doesn't change with input brightness

---

## Phase 4 — Do the Effects Work?

### Test 4.1: Fold (wavefolder)
- Set Dry/Wet to 100, Fold to 0
- **Expected:** Clean grain output
- Slowly increase Fold to 100
- **Expected:** Grains become increasingly distorted/crunchy with added harmonics
- **Failure sign:** No change, or sudden harshness (no smooth transition)

### Test 4.2: Blur (delay/reverb)
- Set Dry/Wet to 100, Blur to 0
- **Expected:** Dry grain output (individual grains audible)
- Slowly increase Blur to 100
- **Expected:** Grains smear into a washy, reverberant cloud. Echoes with darkening repeats.
- **Failure sign:** No change, or feedback runaway (infinite screeching echo)

### Test 4.3: Effects combined
- Set Fold to 40, Blur to 60
- **Expected:** Grains have harmonic richness from the fold, then get blurred into a cloud
- **Failure sign:** One effect cancels the other, or audio becomes unusable

---

## Phase 5 — Edge Cases and Stability

### Test 5.1: Silence handling
- Load a file, then stop it (or load a silent file)
- **Expected:** Plugin produces silence — no stuck grains, no noise floor, no NaN explosion
- **Failure sign:** Noise, clicks, or audio artifacts during silence

### Test 5.2: Long running stability
- Let the plugin run for 5+ minutes
- **Expected:** No gradual volume increase, no memory leak symptoms (check Task Manager), no degradation
- **Failure sign:** Sound gets louder over time (feedback accumulation), app memory grows continuously

### Test 5.3: Parameter extremes
- Set all parameters to 0, then all to 100
- **Expected:** Plugin doesn't crash at any extreme. Sound may be unusual but not broken.
- **Failure sign:** Crash, NaN audio (very loud click then silence), or freeze

### Test 5.4: Presence at 0 (bypass-like)
- Set Presence to 0, Dry/Wet to 100
- **Expected:** Very quiet or silent grain output (the texture is "not present")
- **Failure sign:** Full-volume grains despite Presence being at minimum

---

## Phase 6 — DAW Compatibility (after standalone testing passes)

These require a DAW. Test in whichever DAW you have (FL Studio, Ableton, Reaper, etc.)

### Test 6.1: VST3 loads without crash
- Copy `GranularTexture.vst3` to your VST3 folder (`C:\Program Files\Common Files\VST3\`)
- Open your DAW, scan plugins, insert GranularTexture on a track
- **Expected:** Plugin loads, UI appears

### Test 6.2: Audio routing works
- Play audio through the track with the plugin inserted
- **Expected:** Same behavior as standalone — analysis bars react, grains are audible

### Test 6.3: Parameter automation
- Automate the Presence knob in your DAW (draw an automation curve)
- **Expected:** Grain density changes smoothly as the automation plays

### Test 6.4: Save/load session
- Save your DAW project with the plugin inserted and parameters set
- Close and reopen the project
- **Expected:** All parameter values are restored exactly

---

## Bug Reporting Format

When you find a bug, note:
1. **What you did** (which audio file, which parameter settings)
2. **What you expected**
3. **What actually happened** (silence, click, wrong behavior, crash)
4. **Is it reproducible?** (does it happen every time, or randomly?)
