# Architecture Document — GranularTexture Plugin

**Version:** 0.1.0  
**Last updated:** April 2026

---

## Table of Contents

1. [System Overview](#1-system-overview)
2. [Signal Flow](#2-signal-flow)
3. [Component Breakdown](#3-component-breakdown)
4. [Threading Model](#4-threading-model)
5. [Data Structures](#5-data-structures)
6. [Parameter System](#6-parameter-system)
7. [File Structure](#7-file-structure)
8. [Build System](#8-build-system)
9. [Key Design Decisions](#9-key-design-decisions)
10. [Known Technical Debt](#10-known-technical-debt)
11. [Future Architecture (Milestones 6-7)](#11-future-architecture-milestones-6-7)

---

## 1. System Overview

GranularTexture is a real-time audio FX plugin that processes incoming audio through a signal-aware granular synthesis engine. It follows the standard audio plugin architecture:

- **Host** (DAW or standalone wrapper) calls `processBlock()` on the **audio thread** for each buffer of audio samples
- **UI thread** (message thread) handles user interaction and display
- Communication between threads is done through **lock-free atomic variables** and JUCE's thread-safe parameter system

The plugin is built on **JUCE 8**, compiled as VST3 (Windows/Mac) and Standalone (for testing).

### High-Level Block Diagram

```
┌─────────────────────────────────────────────────────────────────┐
│                        DAW / Host                                │
│                                                                  │
│   Audio Track ──► [ GranularTexture Plugin ] ──► Channel Out     │
│                                                                  │
└─────────────────────────────────────────────────────────────────┘
                            │
                            ▼
┌─────────────────────────────────────────────────────────────────┐
│                  GranularTextureProcessor                         │
│                                                                  │
│  ┌──────────────┐   ┌──────────────┐   ┌──────────────────┐     │
│  │ Signal       │   │ Grain        │   │ Effects Chain     │     │
│  │ Analyzer     │──►│ Engine       │──►│ (Fold → Blur)     │     │
│  │              │   │              │   │                   │     │
│  │ • FFT        │   │ • Ring Buffer│   │ • Wavefolder      │     │
│  │ • Density    │   │ • Grain Pool │   │ • Delay+Feedback  │     │
│  │ • Flux       │   │ • Scheduler  │   │                   │     │
│  │ • RMS        │   │              │   │                   │     │
│  └──────┬───────┘   └──────────────┘   └────────┬──────────┘     │
│         │                                        │               │
│  ┌──────▼───────┐                         ┌──────▼──────────┐    │
│  │ Modulators   │                         │ Dry/Wet Mix     │    │
│  │              │                         │                 │    │
│  │ • FluxMod    │                         │ dry*(1-w)+wet*w │    │
│  │ • Centroid   │                         │                 │    │
│  └──────────────┘                         └─────────────────┘    │
│                                                                  │
│  ┌──────────────────────────────────────────────────────────┐    │
│  │ APVTS (Parameter Tree)                                    │    │
│  │ Presence | Tension | PitchRoot | Blur | Fold | DryWet     │    │
│  └──────────────────────────────────────────────────────────┘    │
│                                                                  │
└─────────────────────────────────────────────────────────────────┘
                            │
                   std::atomic<float>
                            │
                            ▼
┌─────────────────────────────────────────────────────────────────┐
│                  GranularTextureEditor (UI)                       │
│                                                                  │
│  ┌───────────────────────────────┐  ┌────────────────────────┐   │
│  │ Analysis Display              │  │ Parameter Sliders      │   │
│  │ (5 animated bars)             │  │ (GenericAudioProcessor │   │
│  │                               │  │  Editor — MVP)         │   │
│  │ Density ████████░░░░          │  │                        │   │
│  │ Flux    ███░░░░░░░░           │  │ Presence:  [====----]  │   │
│  │ RMS     ██████░░░░░           │  │ Tension:   [====----]  │   │
│  │ FluxMod ████░░░░░░░           │  │ ...                    │   │
│  │ Centroid█████░░░░░░           │  │                        │   │
│  └───────────────────────────────┘  └────────────────────────┘   │
│                                                                  │
│  ┌───────────────────────────────┐                               │
│  │ [Load Audio File] button      │  (standalone testing only)    │
│  └───────────────────────────────┘                               │
│                                                                  │
└─────────────────────────────────────────────────────────────────┘
```

---

## 2. Signal Flow

This section traces the exact path of audio through the plugin, sample by sample.

### 2.1 processBlock() — The Main Loop

Called by the host approximately 44100/512 ≈ 86 times per second (at 44.1 kHz, buffer size 512). Every call processes one buffer of audio.

```
processBlock(buffer, numSamples):

    ① If audio file is loaded (standalone testing):
       │  Read next numSamples from the file into buffer
       │  (replaces silence with file audio)
       ▼

    ② SignalAnalyzer.process(buffer)
       │  ├── For each sample: accumulate into FFT buffer, run RMS follower
       │  └── When 1024 samples accumulated:
       │       ├── Apply Hann window
       │       ├── Run FFT
       │       ├── Compute spectral density (energy ratio 500-8000 Hz)
       │       ├── Compute spectral flux (half-rectified frame difference)
       │       ├── Smooth density and flux with IIR filters
       │       └── Set newFrameReady = true
       ▼

    ③ If new FFT frame is ready:
       │  ├── FluxModulator.pushFlux(flux)      — update 2-second average
       │  └── HarmonicCentroid.process(magnitudes) — update brightness tracker
       ▼

    ④ Publish analysis values to UI via std::atomic<float>
       │  (currentDensity, currentFlux, currentRms, currentFluxMod, currentCentroid)
       ▼

    ⑤ Read user parameters from APVTS
       │  (presence, tension, blur, fold, dryWet)
       ▼

    ⑥ Build CVState from analysis + user params + modulation
       │  cv.density, cv.flux, cv.rms, cv.presence, cv.tension,
       │  cv.fluxMod, cv.pitchOffset
       ▼

    ⑦ GrainEngine.writeToRingBuffer(buffer)
       │  Copy input audio into the circular ring buffer
       ▼

    ⑧ GrainEngine.process(grainBuffer, cv, numSamples)
       │  For each sample:
       │    ├── Decrement scheduler counter
       │    ├── If counter reaches 0: trySpawnGrain(cv)
       │    │    ├── Find inactive grain slot
       │    │    ├── Compute grain params from CV (size, pitch, pan, amp)
       │    │    └── Activate grain
       │    └── For each active grain:
       │         ├── Read from ring buffer (linear interpolation)
       │         ├── Apply Hann envelope
       │         ├── Apply equal-power panning
       │         ├── Add to grainBuffer
       │         └── Advance playback position; deactivate if finished
       ▼

    ⑨ FoldEffect.process(grainBuffer, fold)
       │  Apply wavefolder: sin(π * sample * drive)
       ▼

    ⑩ BlurEffect.process(grainBuffer, blur)
       │  Apply feedback delay with LP filter
       ▼

    ⑪ Mix: output[i] = dry[i] * (1-dryWet) + grainBuffer[i] * dryWet
```

### 2.2 Latency

The plugin introduces **analysis latency** but not **audio latency**:
- The dry signal passes through with zero delay
- The grain engine reads from the ring buffer 50-500 ms behind the write head, so grain textures are inherently delayed relative to the input. This is perceptually acceptable for a texture layer (it's not on the transient path).

---

## 3. Component Breakdown

### 3.1 SignalAnalyzer

**File:** `Source/SignalAnalyzer.h/.cpp`  
**Responsibility:** Extract continuous control signals from the input audio  
**Owns:** FFT engine, accumulation buffer, Hann window, magnitude buffers, RMS follower  
**Does NOT own:** Modulation sources (those are separate components)

**Key internal state:**
- `accumBuffer[1024]` — collects input samples until we have enough for an FFT
- `accumCount` — how many samples collected so far
- `currMagnitudes[513]` — latest frequency spectrum
- `prevMagnitudes[513]` — previous spectrum (for flux computation)
- `smoothedDensity`, `smoothedFlux`, `smoothedRms` — output control signals

**Update rate:** RMS updates every sample. Density and flux update every 1024 samples (~43 Hz at 44.1 kHz).

### 3.2 GrainEngine

**File:** `Source/GrainEngine.h/.cpp`, `Source/Grain.h`  
**Responsibility:** Record audio, spawn grains, render grain output  
**Owns:** Ring buffer (stereo), grain pool (32 slots), Hann window table, random number generator, scheduler state

**Key internal state:**
- `ringBuffer[2][384000]` — stereo circular buffer (2s at max sample rate)
- `writeHead` — current write position
- `grains[32]` — fixed pool of grain structs
- `samplesToNextGrain` — scheduler countdown
- `hannWindow[22050]` — precomputed grain envelope

**Grain lifecycle:**
1. **Spawn:** Scheduler triggers → find inactive slot → set parameters from CV → `active = true`
2. **Render:** Read ring buffer at `startSample + playbackPos` → apply window → apply pan → add to output → advance `playbackPos` by `pitchRatio`
3. **Death:** When `playbackPos >= lengthSamples` → `active = false`

**Immutability principle:** Grain parameters are set at spawn and never modified during playback. Only `playbackPos` and `active` change. This eliminates the need for per-grain parameter smoothing.

### 3.3 FluxModulator

**File:** `Source/FluxModulator.h/.cpp`  
**Responsibility:** Track the slow energy arc of the music (busy vs calm)  
**Owns:** Smoothed average, smoothing coefficient  

**Update rate:** Once per FFT frame. Output is a single float in [0, 1].

**Interface:**
- `prepare(sampleRate)` — compute smoothing coefficient for 2-second time constant
- `pushFlux(float)` — feed new flux value
- `getModulation()` — read the slow-moving average

### 3.4 HarmonicCentroid

**File:** `Source/HarmonicCentroid.h/.cpp`  
**Responsibility:** Track the brightness of the input and convert to a pitch offset  
**Owns:** Smoothed centroid frequency, smoothed pitch offset

**Update rate:** Once per FFT frame. Output is a float in semitones.

**Interface:**
- `prepare(sampleRate)` — reset state, compute smoothing coefficient
- `process(magnitudes, numBins)` — compute spectral centroid from FFT data
- `getPitchOffset()` — read the pitch offset in semitones

### 3.5 FoldEffect

**File:** `Source/FoldEffect.h/.cpp`  
**Responsibility:** Apply wavefolder distortion to the grain output  
**Owns:** Smoothed drive value

**Processing:** Per-sample `sin(π * sample * drive)` with dry/wet blend.

### 3.6 BlurEffect

**File:** `Source/BlurEffect.h/.cpp`  
**Responsibility:** Apply stereo delay with filtered feedback to the grain output  
**Owns:** Delay buffers (2 channels), low-pass filter state, write positions

**Processing:** Per-sample delay read/write with LP-filtered feedback. Left and right channels have different delay times (80ms / 113ms) for stereo width.

### 3.7 GranularTextureProcessor

**File:** `Source/PluginProcessor.h/.cpp`  
**Responsibility:** Orchestrate all components; implements the JUCE AudioProcessor interface  
**Owns:** All DSP components (analyzer, engine, modulators, effects), parameter tree, file playback transport

**This is the only class the DAW interacts with.** All other components are internal.

### 3.8 GranularTextureEditor

**File:** `Source/PluginEditor.h/.cpp`  
**Responsibility:** Plugin UI — displays analysis bars and parameter controls  
**Owns:** Generic editor (auto-generated sliders), load button, display state

**Update rate:** Repaints at 30 Hz via a timer. Reads analysis values from atomic variables.

---

## 4. Threading Model

Audio plugins have two threads with strict rules:

### Audio Thread
- **Runs:** `processBlock()` and everything it calls
- **Deadline:** Must complete within `bufferSize / sampleRate` seconds (~11.6 ms at 512/44100)
- **Forbidden:** Memory allocation (`new`, `malloc`, `std::vector::push_back`), locks (`std::mutex`), file I/O, system calls, anything that can block
- **Why:** A missed deadline causes an audible glitch (click, dropout). The audio thread has real-time priority — if it blocks, the user hears it immediately.

### Message Thread (UI Thread)
- **Runs:** `paint()`, `resized()`, `timerCallback()`, button callbacks
- **Constraints:** No strict deadline, but should stay responsive (<16 ms per frame at 60 fps)
- **Can do:** Memory allocation, file I/O, UI updates

### Thread Communication

```
Audio Thread                          Message Thread
─────────────                         ──────────────
processBlock() {                      timerCallback() {
  // compute density                    float d = currentDensity.load(relaxed);
  currentDensity.store(d, relaxed);     float f = currentFlux.load(relaxed);
  // ...                                // update UI bars
}                                     }

APVTS parameter:                      APVTS parameter:
  auto* p = getRawParameterValue(id);    // Slider movement triggers
  float v = p->load();                   // APVTS to update the atomic
  // use v in DSP                        // value that the audio thread reads
```

**Why `std::memory_order_relaxed`?** The analysis values (density, flux, RMS) are single floats written by one thread and read by another. We don't need ordering guarantees between different variables — a slightly stale value on the UI is imperceptible. Relaxed ordering avoids the cost of memory barriers.

**Why `AudioProcessorValueTreeState` (APVTS)?** It wraps `std::atomic<float>` for each parameter, provides undo/redo, host automation, and state save/restore. It's JUCE's standard solution for thread-safe parameter management.

---

## 5. Data Structures

### 5.1 Grain

```cpp
struct Grain {
    int   startSample;     // ring buffer read position (set at spawn, immutable)
    int   lengthSamples;   // grain duration (set at spawn, immutable)
    float pitchRatio;      // playback speed, 1.0 = normal (set at spawn, immutable)
    float pan;             // stereo position, -1 to +1 (set at spawn, immutable)
    float amplitude;       // grain volume, 0 to 1 (set at spawn, immutable)
    float playbackPos;     // current read offset (MUTABLE, advances each sample)
    bool  active;          // is this slot in use? (MUTABLE)
};
```

**Size:** 28 bytes per grain. 32 grains = 896 bytes total.

### 5.2 CVState

```cpp
struct CVState {
    float density;       // 0-1: spectral density from analyzer
    float flux;          // 0-1: spectral flux from analyzer
    float rms;           // 0-1: RMS envelope from analyzer
    float presence;      // 0-1: user's Presence knob
    float tension;       // 0-1: user's Tension knob
    float fluxMod;       // 0-1: slow energy arc from FluxModulator
    float pitchOffset;   // semitones: brightness-based pitch shift from HarmonicCentroid
};
```

**Size:** 28 bytes. Created on the stack each processBlock call, no allocation.

### 5.3 Memory Layout

All large buffers are statically sized at compile time (using `std::array`) or sized to the maximum possible sample rate at construction time. This guarantees:
- **Zero heap allocations on the audio thread**
- **No fragmentation over time**
- **Predictable memory footprint** (~3.9 MB total)

```
Component            Memory        Allocation
─────────            ──────        ──────────
Ring buffer          3.07 MB       Static (max 192 kHz)
Delay buffers        750 KB        Static (max 192 kHz)
Grain Hann window    86 KB         Static (max grain size)
FFT Hann window      4 KB          Static (1024 points)
FFT buffers          12 KB         Static (1024 points)
Grain pool           896 B         Static (32 grains)
───────────────────────────────────────────
Total                ~3.9 MB
```

---

## 6. Parameter System

### 6.1 User-Facing Parameters

| ID | Name | Type | Range | Default | Description |
|---|---|---|---|---|---|
| `presence` | Presence | Float | 0–100 | 50 | Texture aggressiveness |
| `tension` | Tension | Float | 0–100 | 50 | Burst vs smooth behavior |
| `pitchRoot` | Pitch Root | Int | -1–11 | -1 | Key lock (-1 = follow signal) |
| `blur` | Blur | Float | 0–100 | 0 | Post-grain delay/reverb |
| `fold` | Fold | Float | 0–100 | 0 | Wavefolder distortion |
| `dryWet` | Dry/Wet | Float | 0–100 | 50 | Mix balance |

### 6.2 Internal Control Signals (not user-facing)

| Signal | Source | Range | Update rate |
|---|---|---|---|
| `densityCV` | SignalAnalyzer | 0–1 | ~43 Hz |
| `fluxCV` | SignalAnalyzer | 0–1 | ~43 Hz |
| `rmsCV` | SignalAnalyzer | 0–1 | per sample |
| `fluxMod` | FluxModulator | 0–1 | ~43 Hz |
| `pitchOffset` | HarmonicCentroid | ±3.6 semitones | ~43 Hz |

### 6.3 State Persistence

When the host saves a session, `getStateInformation()` serializes the APVTS parameter tree to XML. When loading, `setStateInformation()` restores it. Internal analysis state (FFT buffers, ring buffer contents) is **not** saved — it rebuilds naturally as audio flows through the plugin.

---

## 7. File Structure

```
GranularTexture/
├── CMakeLists.txt                 ← Build configuration, JUCE fetched via FetchContent
├── .gitignore
├── .gitattributes
├── README.md
├── TEST_PLAN.md
│
├── Source/
│   ├── PluginProcessor.h/.cpp     ← Main orchestrator (AudioProcessor subclass)
│   ├── PluginEditor.h/.cpp        ← UI (analysis bars + parameter sliders)
│   │
│   ├── SignalAnalyzer.h/.cpp      ← FFT, spectral density, spectral flux, RMS
│   ├── GrainEngine.h/.cpp         ← Ring buffer, grain pool, scheduler, rendering
│   ├── Grain.h                    ← Grain struct definition
│   │
│   ├── FluxModulator.h/.cpp       ← Slow flux average (2s time constant)
│   ├── HarmonicCentroid.h/.cpp    ← Spectral centroid → pitch offset
│   │
│   ├── FoldEffect.h/.cpp          ← Wavefolder distortion
│   └── BlurEffect.h/.cpp          ← Stereo delay with filtered feedback
│
├── docs/
│   ├── MATHEMATICAL_STUDY.md      ← Formal mathematical foundations
│   └── ARCHITECTURE.md            ← This document
│
├── Resources/
│   └── Presets/                   ← Factory presets (future)
│
└── Tests/                         ← Unit tests (future)
```

### Dependency Graph

```
PluginProcessor
    ├── SignalAnalyzer
    ├── GrainEngine
    │      └── Grain
    ├── FluxModulator
    ├── HarmonicCentroid
    ├── FoldEffect
    ├── BlurEffect
    └── PluginEditor (creates)

PluginEditor
    └── PluginProcessor (reference, reads atomics + APVTS)
```

**No circular dependencies.** The processor owns all DSP components. The editor holds a reference to the processor (never owns it). DSP components do not know about each other — the processor is the sole orchestrator.

---

## 8. Build System

### 8.1 CMake Configuration

The project uses CMake with JUCE fetched via `FetchContent`:

```cmake
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    TRUE
)
```

This means:
- **No manual JUCE installation required** — CMake downloads it automatically on first build
- **Reproducible builds** — pinned to JUCE 8.0.4
- **Cross-platform** — same CMakeLists.txt works on Windows and macOS

### 8.2 Build Targets

| Target | Format | Platform | Purpose |
|---|---|---|---|
| `GranularTexture_VST3` | VST3 | Windows, macOS | DAW plugin |
| `GranularTexture_Standalone` | Executable | Windows, macOS | Testing without a DAW |

### 8.3 Build Commands

```bash
# Configure (first time — downloads JUCE, takes ~90s)
cmake -B build -G "Visual Studio 18 2026"

# Build
cmake --build build --config Release

# Output locations
build/GranularTexture_artefacts/Release/Standalone/GranularTexture.exe
build/GranularTexture_artefacts/Release/VST3/GranularTexture.vst3
```

### 8.4 JUCE Modules Used

| Module | Why |
|---|---|
| `juce_audio_basics` | Audio buffer types, MIDI basics |
| `juce_audio_devices` | Audio I/O, AudioTransportSource |
| `juce_audio_formats` | WAV/MP3/FLAC file reading |
| `juce_audio_plugin_client` | VST3/AU/Standalone wrappers |
| `juce_audio_processors` | AudioProcessor base class, APVTS |
| `juce_audio_utils` | Audio utilities |
| `juce_core` | Strings, files, memory, threading primitives |
| `juce_dsp` | FFT, BallisticsFilter |
| `juce_graphics` | 2D rendering for UI |
| `juce_gui_basics` | UI components (buttons, sliders, editors) |

---

## 9. Key Design Decisions

### Decision 1: FX plugin, not a synth

The plugin processes live audio input (like a reverb or delay), not MIDI. This means:
- It sits on a DAW channel strip as an insert effect
- No MIDI input needed — the "intelligence" comes from analyzing the audio itself
- Differentiates from competitors like Grainferno which require loading samples

### Decision 2: Immutable grains

Grain parameters (pitch, pan, length, amplitude) are fixed at spawn and never modified during playback. Only the read position advances.

**Why:** Modulating active grains requires per-grain parameter smoothing (32 grains × N parameters × smoothing state). This adds CPU cost and code complexity for marginal sonic benefit. The "intelligence" manifests in *how the next grain is spawned*, not in *how current grains behave*.

### Decision 3: No FFT overlap

Standard spectral analysis uses 50% overlap. We use 0% (each frame is independent).

**Why:** Our control signals are smoothed with IIR filters (10-80ms time constants). The frame rate without overlap (~43 Hz) already exceeds the Nyquist rate for these smoothed signals. Overlapping doubles FFT CPU cost for no audible benefit.

### Decision 4: Static memory allocation

All large buffers are allocated at construction for the maximum supported sample rate (192 kHz).

**Why:** Audio thread must never allocate memory. Some DAW hosts call `prepareToPlay()` on the audio thread, so even "prepare-time" allocation is risky. Static allocation wastes ~1.5 MB at 44.1 kHz but guarantees zero allocations during processing.

### Decision 5: MVP Blur instead of shimmer reverb

The report specifies a feedback delay network with pitch shifters. We implement a simple stereo delay with LP-filtered feedback.

**Why:** A shimmer FDN is a complex sub-project (pitch shifters in feedback loops, 4 interleaved delay lines, Hadamard matrix mixing). It doesn't validate the core differentiator (signal intelligence). Simple delay+feedback creates a usable "wash" effect for testing.

### Decision 6: Audio file player in processor

The file playback transport lives in `PluginProcessor`, not in the editor.

**Why:** Audio playback must happen on the audio thread (inside `processBlock`). The editor runs on the UI thread. The editor triggers `loadAudioFile()` which sets up the transport source, but the actual audio reading happens in `processBlock` where it can directly mix into the buffer.

---

## 10. Known Technical Debt

| Debt | Why it's acceptable now | Breaks when | Migration path |
|---|---|---|---|
| **No SIMD optimization** | 32 grains × 7 ops = ~10 MFLOPS, well within CPU budget | Grain count > 64, or per-grain filtering added | Use `juce::FloatVectorOperations` or SSE intrinsics |
| **Single FFT size (1024)** | Good enough at 44.1-96 kHz | Need sub-50 Hz resolution at 192 kHz (unlikely) | Scale FFT size with sample rate |
| **No preset system** | DAW saves/restores params via APVTS | Commercial release — producers expect presets | Add XML preset files via BinaryData |
| **Hann window only** | Standard grain window, no clicks | Users want different grain "shapes" | Precompute multiple window types |
| **No sidechain input** | Plugin analyzes its own input | Want to texture one signal driven by another's analysis | Add optional JUCE sidechain bus |
| **MVP Blur effect** | Validates the signal flow, sounds decent | Comparison with competitor reverb quality | Replace with FDN shimmer reverb |
| **Linear interpolation for pitch shift** | Acceptable for ±6 semitones | Wider pitch ranges cause audible aliasing | Upgrade to Hermite or sinc interpolation |
| **Flux normalization is empirical** | Works for typical music material | Unusual audio (very quiet, very dense) may saturate or underflow | Add auto-calibration or user trim |

---

## 11. Future Architecture (Milestones 6-7)

### Milestone 6: Custom UI

The current UI (generic sliders + analysis bars) will be replaced with:

**Listen Mode** — zero visible controls. The plugin auto-adapts. The display shows:
- Three animated rings (density, flux, RMS) that pulse with the analysis
- Scattered dots representing active grains (spawn/die animation)
- Dark background with glowing elements (oscilloscope aesthetic)

**Shape Mode** — reveals the 5 controls (Presence, Tension, Pitch Root, Blur, Fold)

**Implementation:** Custom JUCE `Component` with `paint()` override using `juce::Graphics`. Timer-driven repaint at 30-60 Hz. Analysis values read from the existing atomic variables — no architectural changes needed to the DSP side.

### Milestone 7: Presets + Polish

- 30 factory presets stored as XML in `Resources/Presets/`
- Embedded via JUCE `BinaryData` (compiled into the plugin binary)
- Preset browser in the UI (dropdown or scrollable list)
- CPU profiling pass — target <5% of one core at 44.1 kHz
- DAW compatibility testing (Ableton, FL Studio, Reaper, Logic)

### Future: Shimmer Reverb (Blur v2)

Replace the simple delay+feedback with a proper feedback delay network:
- 4 interleaved delay lines with prime-number lengths
- Hadamard mixing matrix at the feedback junction
- Pitch shifter (+1 or +2 semitones) in 2 of the 4 feedback paths
- This creates the classic "shimmer" bloom effect

This is a standalone sub-project that can be developed and tested independently, then swapped in for the current BlurEffect.
