#pragma once

//==============================================================================
// FluxModulator — tracks the "energy narrative" of the audio over time.
//
// While the raw flux value from SignalAnalyzer reacts fast (catches individual
// drum hits), the FluxModulator looks at the bigger picture: is the music
// in a busy section or a calm one?
//
// It works by averaging the flux over the last ~2 seconds. During a busy
// drum loop, this average climbs. During a quiet pad, it settles down.
//
// This slow-moving signal can modulate grain parameters to make the texture
// evolve with the music's energy arc, not just react to individual events.
//==============================================================================
class FluxModulator
{
public:
    FluxModulator() = default;

    void prepare (double sampleRate);

    // Feed a new flux value (called once per FFT frame, roughly every 23ms)
    void pushFlux (float fluxValue);

    // Get the slow-moving average (0.0 to 1.0)
    float getModulation() const { return smoothedAverage; }

private:
    float smoothedAverage = 0.0f;

    // Smoothing coefficient — controls how slow the modulation moves.
    // Computed from a ~2 second time constant.
    float alpha = 0.0f;
};
