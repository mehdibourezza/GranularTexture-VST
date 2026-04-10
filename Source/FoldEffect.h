#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

//==============================================================================
// FoldEffect — wavefolder distortion applied to the grain output.
//
// A wavefolder "folds" the audio waveform back on itself when it exceeds
// a threshold, creating new harmonics. Think of it like crumpling a piece
// of paper: the more you push, the more folds you get.
//
// At low settings: subtle warmth and extra harmonics.
// At high settings: aggressive, metallic, buzzy character.
//
// Formula: output = sin(pi * input * drive)
// Where drive ranges from 1.0 (gentle) to 4.0 (aggressive).
//==============================================================================
class FoldEffect
{
public:
    FoldEffect() = default;

    void prepare (double sampleRate);

    // Process a stereo buffer in place.
    // amount: 0.0 (bypass) to 1.0 (maximum fold)
    void process (juce::AudioBuffer<float>& buffer, float amount);

private:
    double currentSampleRate = 44100.0;

    // Smoothed drive value to prevent clicks when the knob moves
    float smoothedDrive = 1.0f;
    float driveAlpha = 0.0f;
};
