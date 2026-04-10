#include "FoldEffect.h"
#include <cmath>

void FoldEffect::prepare (double sampleRate)
{
    currentSampleRate = sampleRate;
    smoothedDrive = 1.0f;

    // Smooth drive changes over ~5ms to avoid clicks
    driveAlpha = 1.0f - std::exp (-1.0f / (0.005f * static_cast<float>(sampleRate)));
}

void FoldEffect::process (juce::AudioBuffer<float>& buffer, float amount)
{
    // amount = 0 means bypass
    if (amount < 0.001f)
        return;

    // Map amount (0-1) to drive (1.0-4.0)
    float targetDrive = 1.0f + amount * 3.0f;

    const int numChannels = buffer.getNumChannels();
    const int numSamples  = buffer.getNumSamples();
    const float pi = juce::MathConstants<float>::pi;

    for (int i = 0; i < numSamples; ++i)
    {
        // Smooth the drive value to prevent clicks when turning the knob
        smoothedDrive += driveAlpha * (targetDrive - smoothedDrive);

        for (int ch = 0; ch < numChannels; ++ch)
        {
            float sample = buffer.getSample (ch, i);

            // The wavefold formula: sin(pi * sample * drive)
            // This "wraps" the waveform, creating harmonics.
            float folded = std::sin (pi * sample * smoothedDrive);

            // Blend between dry and folded based on amount
            // This keeps low Fold settings subtle
            float output = sample * (1.0f - amount) + folded * amount;

            buffer.setSample (ch, i, output);
        }
    }
}
