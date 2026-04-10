#pragma once

#include "PluginProcessor.h"

//==============================================================================
// The plugin's UI window.
// For MVP, this is a simple display with JUCE's auto-generated parameter sliders
// plus an audio file player for testing in standalone mode.
// The custom visual (animated rings, grain scatter) comes in Milestone 6.
//==============================================================================
class GranularTextureEditor : public juce::AudioProcessorEditor,
                               private juce::Timer
{
public:
    explicit GranularTextureEditor (GranularTextureProcessor&);
    ~GranularTextureEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void loadAudioFile();

    GranularTextureProcessor& processor;

    // Auto-generated sliders for all parameters (MVP placeholder)
    juce::GenericAudioProcessorEditor genericEditor;

    // "Load Audio" button for standalone testing
    juce::TextButton loadButton { "Load Audio File" };

    // Cached analysis values for display
    float displayDensity  = 0.0f;
    float displayFlux     = 0.0f;
    float displayRms      = 0.0f;
    float displayFluxMod  = 0.0f;
    float displayCentroid = 0.0f;

    // Name of the currently loaded file (shown in UI)
    juce::String loadedFileName;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GranularTextureEditor)
};
