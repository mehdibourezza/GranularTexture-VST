#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <array>

//==============================================================================
// SignalAnalyzer — the plugin's "brain".
//
// It listens to the incoming audio and extracts three numbers (0.0 to 1.0):
//
//   1. Density — how harmonically rich is the sound right now?
//      Think of it like: a solo flute = low density, a full orchestra = high density.
//      Technically, it measures how much energy is spread across mid/high frequencies.
//
//   2. Flux — how fast is the sound changing?
//      A steady pad = low flux. A drum hit = sudden spike in flux.
//      Technically, it compares the frequency snapshot of the current moment
//      to the previous moment and measures how different they are.
//
//   3. RMS — how loud is the signal right now?
//      This is the simplest one: it tracks the volume with a fast attack
//      and slow release, like a compressor's level detector.
//
// These three numbers drive the grain engine. They update every time
// we accumulate enough audio samples to run the frequency analysis (1024 samples).
//==============================================================================
class SignalAnalyzer
{
public:
    SignalAnalyzer();

    // Called once when the DAW sets up audio. Resets all internal state.
    void prepare (double sampleRate);

    // Called every audio block. Feeds samples into the accumulation buffer
    // and runs the analysis whenever we have enough samples.
    void process (const juce::AudioBuffer<float>& buffer);

    // Read the latest analysis results (thread-safe for audio thread use)
    float getDensity() const { return smoothedDensity; }
    float getFlux()    const { return smoothedFlux; }
    float getRms()     const { return smoothedRms; }

    // Returns true if a new FFT frame was analyzed during the last process() call.
    // Used by the processor to know when to feed the centroid tracker.
    bool hasNewFrame() const { return newFrameReady; }

    // Access the current magnitude spectrum (for HarmonicCentroid).
    // Only valid when hasNewFrame() is true.
    const float* getMagnitudes() const { return currMagnitudes.data(); }
    int getNumBins() const { return numBins; }

private:
    // Run the frequency analysis on the accumulated 1024 samples
    void analyzeFrame();

    // Smooth a value toward a target using a one-pole filter.
    // This prevents sudden jumps in the control signals.
    // Think of it like: the value "slides" toward the target instead of jumping.
    static float smoothValue (float current, float target, float alpha);

    double currentSampleRate = 44100.0;

    // --- FFT (Fast Fourier Transform) ---
    // FFT breaks a chunk of audio into its frequency components.
    // Like a prism splits white light into a rainbow, FFT splits sound
    // into a spectrum showing how much energy is at each frequency.
    //
    // We use order 10, which means 2^10 = 1024 samples per analysis frame.
    // This gives us 513 frequency "bins" (buckets), each covering ~43 Hz at 44.1kHz.
    static constexpr int fftOrder = 10;
    static constexpr int fftSize  = 1 << fftOrder;  // 1024
    static constexpr int numBins  = fftSize / 2 + 1; // 513

    juce::dsp::FFT fft;

    // Accumulation buffer: collects input samples until we have 1024.
    // The DAW sends us audio in variable-size chunks (64, 128, 512...),
    // but the FFT needs exactly 1024 samples. So we collect them here.
    std::array<float, fftSize> accumBuffer {};
    int accumCount = 0;

    // FFT working memory (needs to be 2x fftSize for JUCE's FFT)
    std::array<float, fftSize * 2> fftData {};

    // Hann window — applied to the audio before FFT to reduce artifacts.
    // Without windowing, the FFT would see sharp "cuts" at the edges of
    // the 1024-sample chunk, which create false frequency spikes.
    std::array<float, fftSize> windowFunction {};

    // Previous frame's frequency magnitudes — used to compute flux
    // by comparing "what the spectrum looks like now" vs "what it looked like before"
    std::array<float, numBins> prevMagnitudes {};
    std::array<float, numBins> currMagnitudes {};

    // Flag: set to true when analyzeFrame() runs, reset at start of process()
    bool newFrameReady = false;

    // Raw analysis values (before smoothing)
    float rawDensity = 0.0f;
    float rawFlux    = 0.0f;

    // Smoothed analysis values (what we actually output)
    float smoothedDensity = 0.0f;
    float smoothedFlux    = 0.0f;
    float smoothedRms     = 0.0f;

    // Smoothing speeds: how fast each value reacts to changes.
    // Higher alpha = faster response. Lower = smoother but slower.
    // These are computed from time constants in prepare().
    float densityAlpha = 0.0f;  // ~80ms — density changes slowly
    float fluxAlpha    = 0.0f;  // ~10ms — flux needs to catch transients fast
    float rmsAlpha     = 0.0f;  // ~5ms attack (handled by BallisticsFilter)

    // RMS envelope follower — a JUCE built-in that tracks volume
    // with configurable attack (how fast it reacts to louder sounds)
    // and release (how fast it fades when the sound gets quieter).
    juce::dsp::BallisticsFilter<float> rmsFollower;
};
