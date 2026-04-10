cmake_minimum_required(VERSION 3.22)
project(GranularTexture VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Download JUCE 8 automatically from GitHub
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

# Define the plugin target
juce_add_plugin(GranularTexture
    COMPANY_NAME             "MehdiBourezza"
    PLUGIN_MANUFACTURER_CODE Mbzz
    PLUGIN_CODE              GrTx
    FORMATS                  VST3 Standalone        # VST3 + Standalone for testing
    PRODUCT_NAME             "GranularTexture"
    IS_SYNTH                 FALSE                   # This is an FX, not a synth
    NEEDS_MIDI_INPUT         FALSE
    NEEDS_MIDI_OUTPUT        FALSE
    IS_MIDI_EFFECT           FALSE
    COPY_PLUGIN_AFTER_BUILD  FALSE                   # We'll copy manually to avoid permission issues
)

# Source files
target_sources(GranularTexture
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/SignalAnalyzer.cpp
        Source/GrainEngine.cpp
        Source/FluxModulator.cpp
        Source/HarmonicCentroid.cpp
        Source/BlurEffect.cpp
        Source/FoldEffect.cpp
)

# JUCE modules we need
target_link_libraries(GranularTexture
    PRIVATE
        juce::juce_audio_basics
        juce::juce_audio_devices
        juce::juce_audio_formats
        juce::juce_audio_plugin_client
        juce::juce_audio_processors
        juce::juce_audio_utils
        juce::juce_core
        juce::juce_dsp
        juce::juce_graphics
        juce::juce_gui_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# Preprocessor definitions required by JUCE
target_compile_definitions(GranularTexture
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
)
