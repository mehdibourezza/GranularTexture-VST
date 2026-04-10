#include "BlurEffect.h"
#include <cmath>
#include <algorithm>

void BlurEffect::prepare (double sampleRate)
{
    currentSampleRate = sampleRate;

    // Left channel delay: ~80ms, Right channel: ~113ms
    // Different times create stereo width (the echoes "move" between speakers)
    delaySize[0] = static_cast<int> (0.080 * sampleRate);
    delaySize[1] = static_cast<int> (0.113 * sampleRate);

    delaySize[0] = std::min (delaySize[0], MAX_DELAY_SIZE - 1);
    delaySize[1] = std::min (delaySize[1], MAX_DELAY_SIZE - 1);

    // Clear delay buffers
    for (auto& ch : delayBuffer)
        ch.fill (0.0f);

    writePos[0] = 0;
    writePos[1] = 0;

    // Low-pass filter: cuts high frequencies in the feedback path.
    // Cutoff around 3000 Hz — each echo sounds progressively darker.
    // Formula: coefficient = e^(-2 * pi * cutoffHz / sampleRate)
    float cutoffHz = 3000.0f;
    lpCoeff = std::exp (-2.0f * juce::MathConstants<float>::pi * cutoffHz / static_cast<float>(sampleRate));
    lpState[0] = 0.0f;
    lpState[1] = 0.0f;

    // Smooth amount changes over ~10ms
    smoothedAmount = 0.0f;
    amountAlpha = 1.0f - std::exp (-1.0f / (0.01f * static_cast<float>(sampleRate)));
}

void BlurEffect::process (juce::AudioBuffer<float>& buffer, float amount)
{
    if (amount < 0.001f && smoothedAmount < 0.001f)
        return;

    const int numSamples  = buffer.getNumSamples();
    const int numChannels = std::min (buffer.getNumChannels(), 2);

    for (int i = 0; i < numSamples; ++i)
    {
        smoothedAmount += amountAlpha * (amount - smoothedAmount);
        float feedback = smoothedAmount * 0.7f;

        for (int ch = 0; ch < numChannels; ++ch)
        {
            float inputSample = buffer.getSample (ch, i);

            // Read from the delay line (the echo from the past)
            int readPos = writePos[ch] - delaySize[ch];
            if (readPos < 0)
                readPos += MAX_DELAY_SIZE;

            float delayed = delayBuffer[static_cast<size_t>(ch)][static_cast<size_t>(readPos)];

            // Apply low-pass filter to the delayed signal.
            // This makes each echo darker than the last — like a real room
            // where high frequencies get absorbed by walls.
            lpState[ch] = delayed * (1.0f - lpCoeff) + lpState[ch] * lpCoeff;
            delayed = lpState[ch];

            // Write to the delay line: input + filtered feedback
            delayBuffer[static_cast<size_t>(ch)][static_cast<size_t>(writePos[ch])] =
                inputSample + delayed * feedback;

            // Advance write position (circular)
            writePos[ch] = (writePos[ch] + 1) % MAX_DELAY_SIZE;

            // Output: dry input + wet delayed signal
            float output = inputSample + delayed * smoothedAmount;

            buffer.setSample (ch, i, output);
        }
    }
}
