#pragma once

#include "PluginProcessor.h"

//==============================================================================
// The plugin's UI window.
// For MVP, this is a simple display with JUCE's auto-generated parameter sliders.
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

    GranularTextureProcessor& processor;

    // Auto-generated sliders for all parameters (MVP placeholder)
    juce::GenericAudioProcessorEditor genericEditor;

    // Cached analysis values for display
    float displayDensity = 0.0f;
    float displayFlux    = 0.0f;
    float displayRms     = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GranularTextureEditor)
};
