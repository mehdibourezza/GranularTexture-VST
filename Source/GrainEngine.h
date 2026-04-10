#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <random>
#include "Grain.h"

//==============================================================================
// GrainEngine — the plugin's "body".
//
// It does two things:
//   1. Records incoming audio into a ring buffer (a circular tape loop
//      that continuously overwrites the oldest audio with the newest).
//   2. Spawns and plays back "grains" — tiny slices of that recorded audio,
//      each with its own pitch, position, and volume.
//
// The magic: grain parameters are driven by the SignalAnalyzer's control signals.
// When the input is sparse, the engine spawns MORE grains to fill the space.
// When the input is dense, fewer grains. When there's a transient (drum hit),
// the engine fires a burst of grains with wider pitch variation.
//==============================================================================
class GrainEngine
{
public:
    // CVState holds the three analysis values plus the user's knob settings.
    // "CV" stands for Control Voltage — borrowed from modular synthesizers,
    // where one module sends a voltage to control another module's behavior.
    struct CVState
    {
        float density     = 0.0f;   // 0-1: how harmonically rich the input is
        float flux        = 0.0f;   // 0-1: how fast the input is changing
        float rms         = 0.0f;   // 0-1: how loud the input is
        float presence    = 0.5f;   // 0-1: user's Presence knob (texture aggressiveness)
        float tension     = 0.5f;   // 0-1: user's Tension knob (burst vs smooth)
        float fluxMod     = 0.0f;   // 0-1: slow energy arc from FluxModulator
        float pitchOffset = 0.0f;   // semitones: brightness-based pitch shift from HarmonicCentroid
    };

    GrainEngine();

    // Called once when the DAW sets up audio
    void prepare (double sampleRate, int samplesPerBlock);

    // Write incoming audio to the ring buffer (called before process)
    void writeToRingBuffer (const juce::AudioBuffer<float>& input);

    // Generate grain output based on the current analysis state
    void process (juce::AudioBuffer<float>& output, const CVState& cv, int numSamples);

private:
    // Try to spawn a new grain using the current CV state
    void trySpawnGrain (const CVState& cv);

    // Read a sample from the ring buffer with linear interpolation.
    // Interpolation is needed because pitch-shifted grains read at fractional
    // positions (e.g., position 100.3), and we need to estimate the value
    // between two actual samples.
    float readFromRingBuffer (int channel, float position) const;

    // Apply the Hann window envelope to a grain's amplitude.
    // This creates the smooth fade-in/fade-out shape.
    float getGrainEnvelope (const Grain& grain) const;

    double currentSampleRate = 44100.0;

    // --- Ring buffer ---
    // A circular recording of the last ~2 seconds of input audio.
    // The write head moves forward continuously, and when it reaches the end
    // it wraps back to the beginning, overwriting the oldest audio.
    static constexpr int MAX_RING_BUFFER_SIZE = 2 * 192000; // 2 seconds at max sample rate
    std::array<std::array<float, MAX_RING_BUFFER_SIZE>, 2> ringBuffer {}; // stereo
    int ringBufferSize = 88200;  // actual usable size (set in prepare)
    int writeHead = 0;

    // --- Grain pool ---
    // A fixed array of 32 grain "slots". When we spawn a grain, we find an
    // inactive slot and fill it. When a grain finishes playing, its slot
    // becomes available again.
    static constexpr int MAX_GRAINS = 32;
    std::array<Grain, MAX_GRAINS> grains {};

    // --- Grain scheduling ---
    // The scheduler counts down samples until it's time to spawn the next grain.
    // The countdown interval is driven by the CV state (sparse input = shorter interval = more grains).
    int samplesToNextGrain = 0;

    // --- Precomputed Hann window ---
    // Computing cos() for every sample of every grain is wasteful.
    // We precompute the window shape once and look it up by index.
    static constexpr int MAX_GRAIN_LENGTH = 22050; // ~500ms at 44.1kHz
    std::array<float, MAX_GRAIN_LENGTH> hannWindow {};

    // --- Random number generator ---
    // Used to add controlled randomness to grain parameters
    // (slight pitch variation, position scatter, pan spread).
    std::mt19937 rng;
    std::uniform_real_distribution<float> dist01 { 0.0f, 1.0f };
};
