#include "PluginEditor.h"

//==============================================================================
GranularTextureEditor::GranularTextureEditor (GranularTextureProcessor& p)
    : AudioProcessorEditor (&p),
      processor (p),
      genericEditor (p)
{
    // Show the auto-generated parameter sliders
    addAndMakeVisible (genericEditor);

    // Load Audio button — lets you test with a WAV/MP3 in standalone mode
    addAndMakeVisible (loadButton);
    loadButton.onClick = [this] { loadAudioFile(); };

    // Plugin window size
    setSize (520, 600);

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

    auto area = getLocalBounds().removeFromTop (240).reduced (20);

    // Title
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (20.0f));
    g.drawText ("GranularTexture", area.removeFromTop (30), juce::Justification::centredLeft);

    g.setFont (juce::FontOptions (12.0f));
    g.setColour (juce::Colour (0xff888899));
    g.drawText ("Signal-Aware Granular Texture Engine", area.removeFromTop (20),
                juce::Justification::centredLeft);

    // Show loaded file name
    if (loadedFileName.isNotEmpty())
    {
        g.setColour (juce::Colour (0xff66cc99));
        g.drawText ("Playing: " + loadedFileName, area.removeFromTop (18),
                    juce::Justification::centredLeft);
    }

    area.removeFromTop (8);

    // Draw five horizontal bars showing all analysis values in real time.
    auto barHeight = 18;
    auto barArea = area.removeFromTop (barHeight);

    auto drawBar = [&] (const juce::String& label, float value, juce::Colour colour)
    {
        g.setColour (juce::Colour (0xff333344));
        g.fillRoundedRectangle (barArea.toFloat(), 4.0f);

        auto filled = barArea.toFloat();
        filled.setWidth (filled.getWidth() * std::clamp (value, 0.0f, 1.0f));
        g.setColour (colour);
        g.fillRoundedRectangle (filled, 4.0f);

        g.setColour (juce::Colours::white);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (label + ": " + juce::String (value, 2),
                    barArea.reduced (8, 0), juce::Justification::centredLeft);

        barArea = area.removeFromTop (barHeight + 5);
    };

    drawBar ("Density",      displayDensity,  juce::Colour (0xff4ecdc4));  // teal
    drawBar ("Flux",         displayFlux,     juce::Colour (0xffff6b6b));  // coral
    drawBar ("RMS",          displayRms,      juce::Colour (0xfff7dc6f));  // gold
    drawBar ("Flux Mod",     displayFluxMod,  juce::Colour (0xffbb86fc));  // purple
    drawBar ("Centroid",     (displayCentroid + 4.0f) / 8.0f, // map ±4 semitones to 0-1
                             juce::Colour (0xff64b5f6));  // blue
}

//==============================================================================
void GranularTextureEditor::resized()
{
    auto area = getLocalBounds();
    area.removeFromTop (240); // top area reserved for our custom display

    // Load button at the top of the controls area
    loadButton.setBounds (area.removeFromTop (30).reduced (20, 2));

    // Parameter sliders fill the rest
    genericEditor.setBounds (area);
}

//==============================================================================
void GranularTextureEditor::timerCallback()
{
    // Read the latest analysis values from the audio thread (thread-safe)
    displayDensity  = processor.currentDensity.load  (std::memory_order_relaxed);
    displayFlux     = processor.currentFlux.load     (std::memory_order_relaxed);
    displayRms      = processor.currentRms.load      (std::memory_order_relaxed);
    displayFluxMod  = processor.currentFluxMod.load  (std::memory_order_relaxed);
    displayCentroid = processor.currentCentroid.load  (std::memory_order_relaxed);

    repaint();
}

//==============================================================================
void GranularTextureEditor::loadAudioFile()
{
    // Open a file browser to pick an audio file
    auto chooser = std::make_shared<juce::FileChooser>(
        "Select an audio file to process",
        juce::File{},
        "*.wav;*.mp3;*.aiff;*.flac;*.ogg");

    chooser->launchAsync (juce::FileBrowserComponent::openMode
                        | juce::FileBrowserComponent::canSelectFiles,
        [this, chooser] (const juce::FileChooser& fc)
        {
            auto file = fc.getResult();
            if (file == juce::File{})
                return;

            loadedFileName = file.getFileName();

            // Tell the processor to load and play this file through the plugin.
            // The processor will handle the actual audio playback.
            processor.loadAudioFile (file);
        });
}
