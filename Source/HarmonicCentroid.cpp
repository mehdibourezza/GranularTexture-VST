#include "HarmonicCentroid.h"
#include <cmath>
#include <algorithm>

void HarmonicCentroid::prepare (double sampleRate)
{
    currentSampleRate = sampleRate;
    fftSize = 1024;

    smoothedCentroidHz  = 1000.0f;  // start at a neutral "middle" frequency
    smoothedPitchOffset = 0.0f;

    // Smooth over ~100ms (responds to phrases, not individual notes)
    float framesPerSecond = static_cast<float> (sampleRate) / static_cast<float> (fftSize);
    float timeInFrames = 0.1f * framesPerSecond;
    alpha = 1.0f - std::exp (-1.0f / std::max (timeInFrames, 1.0f));
}

void HarmonicCentroid::process (const float* magnitudes, int numBins)
{
    // Spectral centroid = weighted average of frequencies,
    // where the weight is how loud each frequency is.
    //
    // Think of it like finding the "balance point" of the spectrum.
    float weightedSum = 0.0f;
    float magnitudeSum = 0.0f;
    float hzPerBin = static_cast<float> (currentSampleRate) / static_cast<float> (fftSize);

    for (int i = 1; i < numBins; ++i) // skip bin 0 (DC offset, not useful)
    {
        float frequency = static_cast<float> (i) * hzPerBin;
        float magnitude = magnitudes[i];

        weightedSum  += frequency * magnitude;
        magnitudeSum += magnitude;
    }

    // Guard against silence (avoid division by zero)
    if (magnitudeSum < 1e-10f)
        return; // keep previous value

    float centroidHz = weightedSum / magnitudeSum;

    // Smooth the centroid frequency
    smoothedCentroidHz += alpha * (centroidHz - smoothedCentroidHz);

    // Convert to a pitch offset in semitones.
    // We define a "neutral" centroid at 1000 Hz. If the centroid is above that,
    // the pitch offset is positive (grains shift up). Below = negative.
    //
    // The formula: semitones = 12 * log2(frequency / reference)
    // So 2000 Hz vs 1000 Hz = 12 semitones (one octave)
    float referencHz = 1000.0f;
    float rawOffset = 12.0f * std::log2 (std::max (smoothedCentroidHz, 20.0f) / referencHz);

    // Clamp to ±12 semitones and scale down — we want subtle influence, not wild swings
    rawOffset = std::clamp (rawOffset, -12.0f, 12.0f);
    rawOffset *= 0.3f; // scale factor: at most ±3.6 semitones of actual shift

    smoothedPitchOffset += alpha * (rawOffset - smoothedPitchOffset);
}
