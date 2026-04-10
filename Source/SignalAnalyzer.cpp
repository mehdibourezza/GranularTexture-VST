#include "SignalAnalyzer.h"
#include <cmath>
#include <algorithm>

//==============================================================================
SignalAnalyzer::SignalAnalyzer()
    : fft (fftOrder)
{
}

//==============================================================================
void SignalAnalyzer::prepare (double sampleRate)
{
    currentSampleRate = sampleRate;

    // Reset accumulation
    accumBuffer.fill (0.0f);
    accumCount = 0;

    // Reset FFT data
    fftData.fill (0.0f);
    prevMagnitudes.fill (0.0f);
    currMagnitudes.fill (0.0f);

    // Reset outputs
    rawDensity = 0.0f;
    rawFlux    = 0.0f;
    smoothedDensity = 0.0f;
    smoothedFlux    = 0.0f;
    smoothedRms     = 0.0f;

    // Precompute the Hann window.
    // This is a bell-shaped curve that smoothly fades the audio at both ends
    // of the 1024-sample chunk, preventing harsh edge artifacts in the FFT.
    for (int i = 0; i < fftSize; ++i)
    {
        float t = static_cast<float> (i) / static_cast<float> (fftSize - 1);
        windowFunction[static_cast<size_t>(i)] = 0.5f * (1.0f - std::cos (2.0f * juce::MathConstants<float>::pi * t));
    }

    // Compute smoothing coefficients from time constants.
    // Formula: alpha = 1 - e^(-1 / (timeInSeconds * sampleRate / fftSize))
    // The division by fftSize is because we update once per FFT frame, not once per sample.
    auto computeAlpha = [&] (float timeMs)
    {
        float timeInFrames = (timeMs * 0.001f * static_cast<float>(sampleRate)) / static_cast<float>(fftSize);
        return 1.0f - std::exp (-1.0f / std::max (timeInFrames, 0.001f));
    };

    densityAlpha = computeAlpha (80.0f);   // 80ms — reacts to phrases, not individual notes
    fluxAlpha    = computeAlpha (10.0f);   // 10ms — catches transients quickly

    // RMS follower: attacks fast (5ms) so it catches the start of a hit,
    // releases slowly (200ms) so it doesn't drop between beats.
    rmsFollower.prepare ({ sampleRate, static_cast<juce::uint32>(fftSize), 1 });
    rmsFollower.setAttackTime  (5.0f);
    rmsFollower.setReleaseTime (200.0f);
    rmsFollower.setLevelCalculationType (juce::dsp::BallisticsFilterLevelCalculationType::RMS);
}

//==============================================================================
void SignalAnalyzer::process (const juce::AudioBuffer<float>& buffer)
{
    newFrameReady = false;

    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    for (int i = 0; i < numSamples; ++i)
    {
        // Mix all channels to mono for analysis.
        // We don't need stereo information for the control signals.
        float monoSample = 0.0f;
        for (int ch = 0; ch < numChannels; ++ch)
            monoSample += buffer.getSample (ch, i);
        monoSample /= static_cast<float> (std::max (numChannels, 1));

        // Feed into the RMS follower (updates every sample)
        smoothedRms = rmsFollower.processSample (0, std::abs (monoSample));
        // Clamp to 0-1 range (RMS of typical audio is usually well below 1.0)
        smoothedRms = std::min (smoothedRms * 3.0f, 1.0f);

        // Accumulate samples for FFT
        accumBuffer[static_cast<size_t>(accumCount)] = monoSample;
        accumCount++;

        // When we have 1024 samples, run the frequency analysis
        if (accumCount >= fftSize)
        {
            analyzeFrame();
            accumCount = 0;
            newFrameReady = true;
        }
    }
}

//==============================================================================
void SignalAnalyzer::analyzeFrame()
{
    // Copy accumulated audio into FFT working memory and apply the Hann window
    for (int i = 0; i < fftSize; ++i)
        fftData[static_cast<size_t>(i)] = accumBuffer[static_cast<size_t>(i)] * windowFunction[static_cast<size_t>(i)];

    // Zero the second half (JUCE's FFT uses the full 2*N array)
    for (int i = fftSize; i < fftSize * 2; ++i)
        fftData[static_cast<size_t>(i)] = 0.0f;

    // Run the FFT — transforms time-domain audio into frequency-domain spectrum
    fft.performFrequencyOnlyForwardTransform (fftData.data());

    // Extract magnitudes (how loud each frequency band is)
    for (int i = 0; i < numBins; ++i)
        currMagnitudes[static_cast<size_t>(i)] = fftData[static_cast<size_t>(i)];

    // --- Compute Spectral Density ---
    // Sum energy in the mid/high range (roughly 500Hz to 8kHz)
    // and compare it to total energy. High ratio = harmonically rich signal.
    float hzPerBin = static_cast<float> (currentSampleRate) / static_cast<float> (fftSize);
    int lowBin  = static_cast<int> (500.0f / hzPerBin);
    int highBin = static_cast<int> (8000.0f / hzPerBin);
    highBin = std::min (highBin, numBins - 1);

    float midHighEnergy = 0.0f;
    float totalEnergy   = 0.0f;

    for (int i = 0; i < numBins; ++i)
    {
        float mag = currMagnitudes[static_cast<size_t>(i)];
        float energy = mag * mag;
        totalEnergy += energy;

        if (i >= lowBin && i <= highBin)
            midHighEnergy += energy;
    }

    // Guard against division by zero (silence produces totalEnergy ≈ 0)
    if (totalEnergy > 1e-10f)
        rawDensity = midHighEnergy / totalEnergy;
    else
        rawDensity = 0.0f;

    // --- Compute Spectral Flux ---
    // Compare current spectrum to previous spectrum.
    // Only count increases (half-rectified) — this makes it sensitive to
    // new energy appearing (like a drum hit) but not to energy disappearing.
    float flux = 0.0f;
    for (int i = 0; i < numBins; ++i)
    {
        float diff = currMagnitudes[static_cast<size_t>(i)] - prevMagnitudes[static_cast<size_t>(i)];
        if (diff > 0.0f)
            flux += diff;
    }

    // Normalize flux to 0-1 range.
    // The divisor is empirical — adjusted so typical audio produces values in a useful range.
    rawFlux = std::min (flux / (static_cast<float>(numBins) * 0.01f), 1.0f);

    // Save current magnitudes for the next frame's flux comparison
    std::copy (currMagnitudes.begin(), currMagnitudes.end(), prevMagnitudes.begin());

    // --- Smooth the outputs ---
    // Instead of jumping to the new value instantly, slide toward it.
    // This prevents the grain engine from reacting to every micro-fluctuation.
    smoothedDensity = smoothValue (smoothedDensity, rawDensity, densityAlpha);
    smoothedFlux    = smoothValue (smoothedFlux,    rawFlux,    fluxAlpha);
}

//==============================================================================
float SignalAnalyzer::smoothValue (float current, float target, float alpha)
{
    // One-pole IIR filter: output slides toward target at a rate controlled by alpha.
    // alpha = 1.0 means instant (no smoothing), alpha = 0.0 means frozen (never changes).
    return current + alpha * (target - current);
}
