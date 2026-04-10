#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>

//==============================================================================
// BlurEffect — a stereo delay with feedback and a low-pass filter.
//
// This is the MVP version of "Blur". The final version will be a shimmer
// reverb (feedback delay network with pitch shifters), but that's complex.
// For now, this simple delay+feedback creates a nice "wash" effect on the
// grain output that blurs the individual grains into a cloud.
//
// How it works:
//   1. The grain output goes into a delay line (a buffer that plays back
//      audio after a short delay, like an echo).
//   2. The delayed output is fed back into the input (with some volume loss),
//      creating multiple repeating echoes.
//   3. A low-pass filter in the feedback path makes each echo darker than
//      the last, so it fades naturally instead of ringing forever.
//   4. Left and right channels have slightly different delay times,
//      creating stereo width.
//==============================================================================
class BlurEffect
{
public:
    BlurEffect() = default;

    void prepare (double sampleRate);

    // Process a stereo buffer in place.
    // amount: 0.0 (bypass) to 1.0 (heavy blur)
    void process (juce::AudioBuffer<float>& buffer, float amount);

private:
    double currentSampleRate = 44100.0;

    // Delay lines — one per channel
    // Max delay: 500ms at 192kHz = 96000 samples
    static constexpr int MAX_DELAY_SIZE = 96000;
    std::array<std::array<float, MAX_DELAY_SIZE>, 2> delayBuffer {};
    int delaySize[2] = { 0, 0 };  // actual delay lengths (different for L/R)
    int writePos[2]  = { 0, 0 };

    // One-pole low-pass filter state for each channel (smooths the feedback)
    float lpState[2] = { 0.0f, 0.0f };
    float lpCoeff = 0.0f;  // filter cutoff coefficient

    // Smoothed amount to prevent clicks
    float smoothedAmount = 0.0f;
    float amountAlpha = 0.0f;
};
