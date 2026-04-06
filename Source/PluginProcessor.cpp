#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
GranularTextureProcessor::GranularTextureProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout())
{
}

GranularTextureProcessor::~GranularTextureProcessor() {}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout
GranularTextureProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // --- The 5 Shape Mode controls ---

    // Presence: how aggressively the texture fills the complementary space.
    // 0 = subtle background layer, 100 = dominant texture.
    params.push_back (std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "presence", 1 },
        "Presence",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f),
        50.0f));

    // Tension: biases how the flux (rate of spectral change) modulates grains.
    // 0 = smooth, continuous texture. 100 = sparse bursts on transients.
    params.push_back (std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "tension", 1 },
        "Tension",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f),
        50.0f));

    // Pitch Root: locks the grain pitch to a musical key.
    // 0-11 maps to C, C#, D, ... B. -1 means "follow the signal" (no lock).
    params.push_back (std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID { "pitchRoot", 1 },
        "Pitch Root",
        -1, 11, -1));

    // Blur: post-grain reverb/delay amount.
    // 0 = dry grains, 100 = washed-out ambient tail.
    params.push_back (std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "blur", 1 },
        "Blur",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f),
        0.0f));

    // Fold: wavefolder distortion on grain output.
    // 0 = clean, 100 = heavy harmonic saturation.
    params.push_back (std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "fold", 1 },
        "Fold",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f),
        0.0f));

    // Dry/Wet mix
    params.push_back (std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "dryWet", 1 },
        "Dry/Wet",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f),
        50.0f));

    return { params.begin(), params.end() };
}

//==============================================================================
void GranularTextureProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    signalAnalyzer.prepare (sampleRate);
    grainEngine.prepare (sampleRate, samplesPerBlock);
}

void GranularTextureProcessor::releaseResources() {}

//==============================================================================
void GranularTextureProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                              juce::MidiBuffer& /*midi*/)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples  = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    // We work in stereo. If mono input, clear extra channels.
    for (int ch = numChannels; ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    // --- Step 1: Feed input audio to the signal analyzer ---
    // The analyzer looks at the frequency content, how fast it's changing,
    // and how loud the signal is. It outputs three numbers between 0 and 1.
    signalAnalyzer.process (buffer);

    // Publish analysis results for the UI (thread-safe)
    currentDensity.store (signalAnalyzer.getDensity(), std::memory_order_relaxed);
    currentFlux.store    (signalAnalyzer.getFlux(),    std::memory_order_relaxed);
    currentRms.store     (signalAnalyzer.getRms(),     std::memory_order_relaxed);

    // --- Step 2: Read user parameters ---
    const float presence = apvts.getRawParameterValue ("presence")->load();
    const float tension  = apvts.getRawParameterValue ("tension")->load();
    const float dryWet   = apvts.getRawParameterValue ("dryWet")->load() / 100.0f;

    // --- Step 3: Map analysis results to grain engine parameters ---
    // This is the core intelligence: the texture adapts to what's playing.
    GrainEngine::CVState cv;
    cv.density = signalAnalyzer.getDensity();
    cv.flux    = signalAnalyzer.getFlux();
    cv.rms     = signalAnalyzer.getRms();
    cv.presence = presence / 100.0f;
    cv.tension  = tension / 100.0f;

    // --- Step 4: Run the grain engine ---
    // It reads from its internal ring buffer (which records the input),
    // spawns grains based on the CV state, and writes the grain output
    // into a separate buffer.
    grainEngine.writeToRingBuffer (buffer);

    // Create a temporary buffer for the grain output
    juce::AudioBuffer<float> grainBuffer (numChannels, numSamples);
    grainBuffer.clear();

    grainEngine.process (grainBuffer, cv, numSamples);

    // --- Step 5: Mix dry (original) and wet (grain texture) ---
    for (int ch = 0; ch < numChannels; ++ch)
    {
        const float* dry = buffer.getReadPointer (ch);
        const float* wet = grainBuffer.getReadPointer (ch);
        float* out = buffer.getWritePointer (ch);

        for (int i = 0; i < numSamples; ++i)
            out[i] = dry[i] * (1.0f - dryWet) + wet[i] * dryWet;
    }
}

//==============================================================================
juce::AudioProcessorEditor* GranularTextureProcessor::createEditor()
{
    // For MVP: use JUCE's built-in generic editor that auto-creates
    // sliders for all parameters. We'll build a custom UI later.
    return new GranularTextureEditor (*this);
}

bool GranularTextureProcessor::hasEditor() const { return true; }

const juce::String GranularTextureProcessor::getName() const { return JucePlugin_Name; }
bool GranularTextureProcessor::acceptsMidi() const { return false; }
bool GranularTextureProcessor::producesMidi() const { return false; }
bool GranularTextureProcessor::isMidiEffect() const { return false; }
double GranularTextureProcessor::getTailLengthSeconds() const { return 0.0; }

int GranularTextureProcessor::getNumPrograms() { return 1; }
int GranularTextureProcessor::getCurrentProgram() { return 0; }
void GranularTextureProcessor::setCurrentProgram (int) {}
const juce::String GranularTextureProcessor::getProgramName (int) { return {}; }
void GranularTextureProcessor::changeProgramName (int, const juce::String&) {}

//==============================================================================
void GranularTextureProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // Save all parameter values so the DAW can restore them
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void GranularTextureProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // Restore parameter values when the DAW loads a saved project
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
// This creates the plugin instance — JUCE requires this function.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GranularTextureProcessor();
}
