#pragma once

//==============================================================================
// HarmonicCentroid — tracks the "brightness" of the audio.
//
// The spectral centroid is the "center of gravity" of the frequency spectrum.
// Imagine the spectrum as a seesaw: if most energy is in the high frequencies
// (bright sound like a cymbal), the centroid is high. If most energy is in the
// low frequencies (dark sound like a bass), the centroid is low.
//
// Formula: centroid = sum(frequency * magnitude) / sum(magnitude)
//
// We use this to influence grain pitch: when the input is bright, grains
// pitch slightly higher to complement it. When dark, grains pitch lower.
// The output is normalized to a range of -12 to +12 semitones.
//==============================================================================
class HarmonicCentroid
{
public:
    HarmonicCentroid() = default;

    void prepare (double sampleRate);

    // Feed the current FFT magnitude spectrum.
    // magnitudes: array of frequency bin magnitudes
    // numBins: number of bins (typically 513 for a 1024-point FFT)
    void process (const float* magnitudes, int numBins);

    // Get the centroid as a pitch offset in semitones (-12 to +12)
    float getPitchOffset() const { return smoothedPitchOffset; }

    // Get the raw centroid frequency in Hz
    float getCentroidHz() const { return smoothedCentroidHz; }

private:
    double currentSampleRate = 44100.0;
    int    fftSize = 1024;

    float smoothedCentroidHz   = 0.0f;
    float smoothedPitchOffset  = 0.0f;
    float alpha = 0.0f;  // smoothing speed
};
