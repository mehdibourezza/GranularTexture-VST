#include "GrainEngine.h"
#include <cmath>
#include <algorithm>

//==============================================================================
GrainEngine::GrainEngine()
    : rng (std::random_device{}())
{
}

//==============================================================================
void GrainEngine::prepare (double sampleRate, int /*samplesPerBlock*/)
{
    currentSampleRate = sampleRate;

    // Size the ring buffer to hold 2 seconds at the current sample rate
    ringBufferSize = static_cast<int> (2.0 * sampleRate);
    ringBufferSize = std::min (ringBufferSize, MAX_RING_BUFFER_SIZE);

    // Clear the ring buffer
    for (auto& channel : ringBuffer)
        std::fill (channel.begin(), channel.begin() + ringBufferSize, 0.0f);
    writeHead = 0;

    // Deactivate all grains
    for (auto& grain : grains)
        grain.reset();

    // Reset scheduler
    samplesToNextGrain = 0;

    // Precompute the Hann window for the maximum grain size.
    // For shorter grains, we'll step through this table with a larger stride.
    for (int i = 0; i < MAX_GRAIN_LENGTH; ++i)
    {
        float t = static_cast<float> (i) / static_cast<float> (MAX_GRAIN_LENGTH - 1);
        hannWindow[static_cast<size_t>(i)] = 0.5f * (1.0f - std::cos (2.0f * juce::MathConstants<float>::pi * t));
    }
}

//==============================================================================
void GrainEngine::writeToRingBuffer (const juce::AudioBuffer<float>& input)
{
    const int numSamples = input.getNumSamples();
    const int numChannels = std::min (input.getNumChannels(), 2);

    for (int i = 0; i < numSamples; ++i)
    {
        for (int ch = 0; ch < numChannels; ++ch)
            ringBuffer[static_cast<size_t>(ch)][static_cast<size_t>(writeHead)] = input.getSample (ch, i);

        // Advance write head, wrapping around when it reaches the end
        writeHead = (writeHead + 1) % ringBufferSize;
    }
}

//==============================================================================
void GrainEngine::process (juce::AudioBuffer<float>& output, const CVState& cv, int numSamples)
{
    const int numChannels = std::min (output.getNumChannels(), 2);

    for (int i = 0; i < numSamples; ++i)
    {
        // --- Grain scheduling ---
        // Count down until it's time to spawn a new grain.
        samplesToNextGrain--;

        if (samplesToNextGrain <= 0)
        {
            trySpawnGrain (cv);

            // Calculate the interval until the next grain.
            //
            // The core intelligence:
            //   - INVERSE relationship with density: sparse input → more grains
            //   - Presence knob scales the overall grain rate
            //   - Tension biases toward burst behavior on transients
            //   - Flux modulator: during calm sections, slightly more grains fill the gap
            //
            // Base rate: between 5 and 50 grains per second.
            float inverseDensity = 1.0f - cv.density;
            float burstFactor = cv.flux * cv.tension;
            float calmBoost = (1.0f - cv.fluxMod) * 0.15f; // calm sections get more grains

            // Grains per second: sparse input + high presence = up to 50/sec
            // Dense input + low presence = down to 5/sec
            float grainsPerSec = 5.0f + (inverseDensity * cv.presence * 35.0f)
                                      + (burstFactor * 10.0f)
                                      + (calmBoost * 10.0f);
            grainsPerSec = std::clamp (grainsPerSec, 3.0f, 60.0f);

            // Convert to samples between grains
            samplesToNextGrain = static_cast<int> (currentSampleRate / static_cast<double>(grainsPerSec));

            // Add a little randomness (±20%) to avoid mechanical regularity
            float jitter = 0.8f + dist01 (rng) * 0.4f;
            samplesToNextGrain = static_cast<int> (static_cast<float>(samplesToNextGrain) * jitter);
            samplesToNextGrain = std::max (samplesToNextGrain, 64); // minimum gap to avoid CPU overload
        }

        // --- Render all active grains ---
        for (auto& grain : grains)
        {
            if (! grain.active)
                continue;

            // Get the fade envelope for this moment in the grain's life
            float envelope = getGrainEnvelope (grain);

            // Read audio from the ring buffer at the grain's current position
            float readPos = static_cast<float> (grain.startSample) + grain.playbackPos;

            for (int ch = 0; ch < numChannels; ++ch)
            {
                float sample = readFromRingBuffer (ch, readPos);

                // Apply envelope and grain volume
                sample *= envelope * grain.amplitude;

                // Apply stereo panning:
                // Equal-power pan: left = cos(angle), right = sin(angle)
                float panAngle = (grain.pan + 1.0f) * 0.5f; // convert -1..1 to 0..1
                float panGain = (ch == 0)
                    ? std::cos (panAngle * juce::MathConstants<float>::halfPi)
                    : std::sin (panAngle * juce::MathConstants<float>::halfPi);

                output.addSample (ch, i, sample * panGain);
            }

            // Advance the playback position by the pitch ratio.
            // pitchRatio = 1.0 means normal speed.
            // pitchRatio = 2.0 means double speed (one octave up) — the grain
            // reads through the buffer twice as fast, so it sounds higher.
            grain.playbackPos += grain.pitchRatio;

            // Check if the grain has finished playing
            if (grain.playbackPos >= static_cast<float> (grain.lengthSamples))
                grain.reset();
        }
    }
}

//==============================================================================
void GrainEngine::trySpawnGrain (const CVState& cv)
{
    // Find an inactive grain slot
    Grain* slot = nullptr;
    for (auto& grain : grains)
    {
        if (! grain.active)
        {
            slot = &grain;
            break;
        }
    }

    // All 32 slots are in use — skip this spawn
    if (slot == nullptr)
        return;

    // --- Grain size (duration) ---
    // Driven by RMS: loud/sustaining signal → shorter, tighter grains (20-80ms)
    // Quiet signal → longer, atmospheric grains (80-200ms)
    float minGrainMs = 20.0f;
    float maxGrainMs = 200.0f;
    float grainMs = maxGrainMs - (cv.rms * (maxGrainMs - minGrainMs));

    // Add some randomness (±30%)
    grainMs *= (0.7f + dist01 (rng) * 0.6f);
    grainMs = std::clamp (grainMs, minGrainMs, maxGrainMs);

    int grainLength = static_cast<int> (grainMs * 0.001f * currentSampleRate);
    grainLength = std::min (grainLength, MAX_GRAIN_LENGTH);
    grainLength = std::max (grainLength, 64);

    // --- Grain position (where in the ring buffer to read from) ---
    // Start from a position 50-500ms behind the write head.
    // This ensures we're reading audio that's already been recorded,
    // not audio that's currently being written (which would cause glitches).
    int minOffset = static_cast<int> (0.05 * currentSampleRate);  // 50ms behind
    int maxOffset = static_cast<int> (0.5 * currentSampleRate);   // 500ms behind

    // Flux derivative: when the signal is changing fast, scatter the position more
    float positionScatter = cv.flux * 0.5f;
    int offset = minOffset + static_cast<int> ((dist01 (rng) * (1.0f + positionScatter)) * static_cast<float>(maxOffset - minOffset));
    offset = std::clamp (offset, minOffset, maxOffset);

    int startPos = writeHead - offset;
    if (startPos < 0)
        startPos += ringBufferSize;

    // --- Grain pitch ---
    // Base pitch: 1.0 (normal).
    // Flux drives pitch scatter: transients → wider pitch variation (up to ±6 semitones)
    // Low flux → tight pitch (±1 semitone)
    // Harmonic centroid adds a brightness-based offset (bright input → grains shift up)
    float maxSemitones = 1.0f + cv.flux * 5.0f;
    float semitones = (dist01 (rng) * 2.0f - 1.0f) * maxSemitones;
    semitones += cv.pitchOffset; // add centroid-driven pitch shift
    float pitchRatio = std::pow (2.0f, semitones / 12.0f);

    // --- Grain pan (stereo position) ---
    // Driven by density: bright/dense source → wider stereo spread
    float panSpread = 0.2f + cv.density * 0.6f;
    float pan = (dist01 (rng) * 2.0f - 1.0f) * panSpread;

    // --- Grain amplitude ---
    // Presence knob controls overall grain volume.
    // Scaled down so grains sit under the original signal by default.
    float amplitude = 0.3f + cv.presence * 0.5f;

    // When there's a transient (high flux + high tension), boost the grain
    amplitude += cv.flux * cv.tension * 0.2f;
    amplitude = std::min (amplitude, 1.0f);

    // --- Spawn the grain ---
    slot->startSample   = startPos;
    slot->lengthSamples = grainLength;
    slot->pitchRatio    = pitchRatio;
    slot->pan           = pan;
    slot->amplitude     = amplitude;
    slot->playbackPos   = 0.0f;
    slot->active        = true;
}

//==============================================================================
float GrainEngine::readFromRingBuffer (int channel, float position) const
{
    // Wrap position into valid ring buffer range
    int bufSize = ringBufferSize;
    int intPos = static_cast<int> (position) % bufSize;
    if (intPos < 0) intPos += bufSize;

    int nextPos = (intPos + 1) % bufSize;

    // Linear interpolation between the two nearest samples.
    // This is necessary because pitch-shifted grains read at fractional positions.
    // For example, at position 100.3, we take 70% of sample 100 and 30% of sample 101.
    float frac = position - std::floor (position);

    float s0 = ringBuffer[static_cast<size_t>(channel)][static_cast<size_t>(intPos)];
    float s1 = ringBuffer[static_cast<size_t>(channel)][static_cast<size_t>(nextPos)];

    return s0 + frac * (s1 - s0);
}

//==============================================================================
float GrainEngine::getGrainEnvelope (const Grain& grain) const
{
    // Map the grain's current playback position to the precomputed Hann window.
    // The window table has MAX_GRAIN_LENGTH entries, but the grain might be shorter,
    // so we scale the index proportionally.
    float normalizedPos = grain.playbackPos / static_cast<float> (grain.lengthSamples);
    normalizedPos = std::clamp (normalizedPos, 0.0f, 1.0f);

    int windowIndex = static_cast<int> (normalizedPos * static_cast<float> (MAX_GRAIN_LENGTH - 1));
    return hannWindow[static_cast<size_t>(windowIndex)];
}
