#include "FluxModulator.h"
#include <cmath>
#include <algorithm>

void FluxModulator::prepare (double sampleRate)
{
    smoothedAverage = 0.0f;

    // We get called once per FFT frame (every 1024 samples).
    // At 44100 Hz, that's about 43 times per second.
    // We want a 2-second time constant, so:
    //   framesPerSecond = sampleRate / 1024
    //   timeInFrames = 2.0 * framesPerSecond
    //   alpha = 1 - e^(-1 / timeInFrames)
    float framesPerSecond = static_cast<float> (sampleRate) / 1024.0f;
    float timeInFrames = 2.0f * framesPerSecond;
    alpha = 1.0f - std::exp (-1.0f / std::max (timeInFrames, 1.0f));
}

void FluxModulator::pushFlux (float fluxValue)
{
    // Slide slowly toward the new flux value
    smoothedAverage += alpha * (fluxValue - smoothedAverage);
}
