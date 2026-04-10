#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_dsp/juce_dsp.h>
#include "SignalAnalyzer.h"
#include "GrainEngine.h"
#include "FluxModulator.h"
#include "HarmonicCentroid.h"
#include "BlurEffect.h"
#include "FoldEffect.h"

//==============================================================================
// The main audio processor — this is the plugin's brain.
// The DAW calls processBlock() on the audio thread for every chunk of audio.
// Our job: analyze the input, run the grain engine, mix the result.
//==============================================================================
class GranularTextureProcessor : public juce::AudioProcessor
{
public:
    GranularTextureProcessor();
    ~GranularTextureProcessor() override;

    // Called by the DAW before audio starts flowing.
    // Tells us the sample rate and expected buffer size.
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    // The hot path — called ~1000 times/sec on the audio thread.
    // Must be fast: no memory allocation, no locks, no file I/O.
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    // Editor (UI)
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    // Plugin identity
    const juce::String getName() const override;
    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    // Programs (we don't use these — presets come later)
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    // Save/restore plugin state when the DAW saves a project
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Thread-safe parameter tree — connects UI knobs to audio processing
    juce::AudioProcessorValueTreeState apvts;

    // These are the analysis results, shared with the UI for visualization.
    // std::atomic means the audio thread can write them and the UI thread
    // can read them safely without crashing.
    std::atomic<float> currentDensity   { 0.0f };
    std::atomic<float> currentFlux      { 0.0f };
    std::atomic<float> currentRms       { 0.0f };
    std::atomic<float> currentFluxMod   { 0.0f };
    std::atomic<float> currentCentroid  { 0.0f };

    // Load an audio file for standalone testing.
    // In a DAW, audio comes from the track — this is only for standalone mode.
    void loadAudioFile (const juce::File& file);

private:
    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    SignalAnalyzer   signalAnalyzer;
    GrainEngine      grainEngine;
    FluxModulator    fluxModulator;
    HarmonicCentroid harmonicCentroid;
    BlurEffect       blurEffect;
    FoldEffect       foldEffect;

    // Audio file playback (for standalone testing)
    juce::AudioFormatManager formatManager;
    std::unique_ptr<juce::AudioFormatReaderSource> fileSource;
    juce::AudioTransportSource transportSource;
    bool fileLoaded = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GranularTextureProcessor)
};
