# GranularTexture

A signal-aware granular texture VST3/AU plugin built with JUCE 8.

## What it does

GranularTexture is an audio FX plugin that analyzes your incoming audio in real time and generates a **complementary** granular texture layer. Unlike conventional granular plugins that treat audio as a dumb stream, this one listens and adapts:

- **Sparse input** → the engine spawns more grains to fill the space
- **Dense input** → fewer grains, so it doesn't compete with the source
- **Transient detected** → a burst of grains with wider pitch variation
- **Sustaining note** → tight, warm grain cloud

The result: a texture that always fits, always adapts, never sounds like a preset.

## Signal Analysis

Three real-time analysis signals drive the grain engine:

| Signal | What it measures | How it drives grains |
|---|---|---|
| **Spectral Density** | How harmonically rich the input is | Inverse: sparse source → more grains |
| **Spectral Flux** | How fast the spectrum is changing | Transients → pitch scatter + burst |
| **RMS Envelope** | How loud the signal is | Loud/sustain → shorter, tighter grains |

Two additional modulation sources:
- **Flux Modulator**: slow-moving energy arc (busy section vs calm section)
- **Harmonic Centroid**: brightness tracker → shifts grain pitch up or down

## Controls

| Control | What it does |
|---|---|
| **Presence** | How aggressively the texture fills the complementary space |
| **Tension** | Smooth continuous texture (0) vs transient-reactive bursts (100) |
| **Pitch Root** | Lock grain pitch to a musical key |
| **Blur** | Post-grain delay/reverb amount |
| **Fold** | Wavefolder distortion on grain output |
| **Dry/Wet** | Balance between original and textured signal |

## Build

**Requirements:**
- Visual Studio 2022+ with "Desktop development with C++" workload
- CMake 3.22+

JUCE 8 is fetched automatically during the build — no manual installation needed.

```bash
cmake -B build -G "Visual Studio 18 2026"
cmake --build build --config Release
```

**Output:**
- Standalone: `build/GranularTexture_artefacts/Release/Standalone/GranularTexture.exe`
- VST3: `build/GranularTexture_artefacts/Release/VST3/GranularTexture.vst3`

## Project Status

- [x] Grain engine (ring buffer, 32-grain pool, Hann window, pitch shift)
- [x] Signal analyzer (FFT spectral density, spectral flux, RMS envelope)
- [x] CV-to-grain wiring (the core intelligence)
- [x] Modulation sources (flux modulator, harmonic centroid tracker)
- [x] Effects chain (wavefolder, delay/reverb)
- [x] Audio file loader for standalone testing
- [ ] Custom UI (animated visual with signal rings and grain scatter)
- [ ] Factory presets
- [ ] CPU profiling and optimization
- [ ] DAW compatibility testing

## Architecture

```
Input Audio
    │
    ├──► Signal Analyzer ──► Density, Flux, RMS (control signals)
    │                   ├──► Flux Modulator (slow energy arc)
    │                   └──► Harmonic Centroid (brightness → pitch)
    │
    ├──► Ring Buffer (records last 2s of input)
    │
    └──► Grain Engine ◄── control signals drive grain parameters
              │
              ▼
         Grain Cloud
              │
         Effects Chain (Fold → Blur)
              │
         Dry/Wet Mix ──► Output
```

## Tech Stack

- **JUCE 8** — audio plugin framework (C++)
- **CMake** — build system
- **Target formats:** VST3 (Windows/Mac), AU (Mac), Standalone

## License

All rights reserved. This is a proprietary project.
