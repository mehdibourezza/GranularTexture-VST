#pragma once

//==============================================================================
// A single grain — a tiny fragment of audio, typically 20-200ms long.
//
// Think of it like a short sample that plays from the ring buffer.
// Each grain has its own pitch, volume, stereo position, and duration.
// When active, it reads audio from the ring buffer and plays it back
// with a smooth fade-in/fade-out shape (the Hann window) to avoid clicks.
//
// Grains are "set at birth" — once spawned, their parameters don't change.
// This keeps the audio thread simple and click-free.
//==============================================================================
struct Grain
{
    // Where in the ring buffer this grain starts reading from (sample index)
    int startSample = 0;

    // How many samples long this grain is
    int lengthSamples = 0;

    // Playback speed: 1.0 = normal pitch, 2.0 = one octave up, 0.5 = one octave down
    float pitchRatio = 1.0f;

    // Stereo position: -1.0 = hard left, 0.0 = center, 1.0 = hard right
    float pan = 0.0f;

    // Volume of this grain (0.0 to 1.0)
    float amplitude = 1.0f;

    // Current read position — advances by pitchRatio each sample.
    // It's a float (not int) because pitch shifting requires reading
    // between sample positions (interpolation).
    float playbackPos = 0.0f;

    // Is this grain currently playing?
    bool active = false;

    // Reset this grain slot so it can be reused
    void reset()
    {
        active = false;
        playbackPos = 0.0f;
    }
};
