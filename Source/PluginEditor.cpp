#include "PluginEditor.h"

//==============================================================================
GranularTextureEditor::GranularTextureEditor (GranularTextureProcessor& p)
    : AudioProcessorEditor (&p),
      processor (p),
      genericEditor (p)
{
    // Show the auto-generated parameter sliders at the bottom
    addAndMakeVisible (genericEditor);

    // Plugin window size
    setSize (500, 500);

    // Repaint 30 times per second to animate the analysis display
    startTimerHz (30);
}

GranularTextureEditor::~GranularTextureEditor()
{
    stopTimer();
}

//==============================================================================
void GranularTextureEditor::paint (juce::Graphics& g)
{
    // Dark background
    g.fillAll (juce::Colour (0xff1a1a2e));

    auto area = getLocalBounds().removeFromTop (200).reduced (20);

    // Title
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (20.0f));
    g.drawText ("GranularTexture", area.removeFromTop (30), juce::Justification::centredLeft);

    g.setFont (juce::FontOptions (12.0f));
    g.setColour (juce::Colour (0xff888899));
    g.drawText ("Signal-Aware Granular Texture Engine", area.removeFromTop (20),
                juce::Justification::centredLeft);

    area.removeFromTop (10);

    // Draw three horizontal bars showing the analysis values in real time.
    // These are the "brain" of the plugin — the three signals that drive everything.
    auto barHeight = 20;
    auto barArea = area.removeFromTop (barHeight);

    auto drawBar = [&] (const juce::String& label, float value, juce::Colour colour)
    {
        g.setColour (juce::Colour (0xff333344));
        g.fillRoundedRectangle (barArea.toFloat(), 4.0f);

        auto filled = barArea.toFloat();
        filled.setWidth (filled.getWidth() * value);
        g.setColour (colour);
        g.fillRoundedRectangle (filled, 4.0f);

        g.setColour (juce::Colours::white);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (label + ": " + juce::String (value, 2),
                    barArea.reduced (8, 0), juce::Justification::centredLeft);

        barArea = area.removeFromTop (barHeight + 6);
    };

    drawBar ("Density", displayDensity, juce::Colour (0xff4ecdc4));  // teal
    drawBar ("Flux",    displayFlux,    juce::Colour (0xffff6b6b));  // coral
    drawBar ("RMS",     displayRms,     juce::Colour (0xfff7dc6f));  // gold
}

//==============================================================================
void GranularTextureEditor::resized()
{
    auto area = getLocalBounds();
    area.removeFromTop (200); // top area reserved for our custom display
    genericEditor.setBounds (area);
}

//==============================================================================
void GranularTextureEditor::timerCallback()
{
    // Read the latest analysis values from the audio thread (thread-safe)
    displayDensity = processor.currentDensity.load (std::memory_order_relaxed);
    displayFlux    = processor.currentFlux.load    (std::memory_order_relaxed);
    displayRms     = processor.currentRms.load     (std::memory_order_relaxed);

    repaint();
}
