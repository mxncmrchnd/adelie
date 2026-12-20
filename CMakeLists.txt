cmake_minimum_required(VERSION 3.22)

project(Adelie VERSION 2.1.0)

# JUCE: use a local checkout if JUCE_DIR is given (cmake -B build -DJUCE_DIR=path/to/JUCE),
# otherwise download it.
set(JUCE_DIR "" CACHE PATH "Local JUCE checkout (leave empty to download JUCE automatically)")

if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(
        juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.12
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(juce)
endif()

set(ADELIE_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND ADELIE_FORMATS AU)
endif()

set(VST3_COPY_DIR "D:/VST3")

juce_add_plugin(Adelie
    VERSION 2.1.0
    COMPANY_NAME "Maxence Marchand"
    BUNDLE_ID "com.maxencemarchand.adelie"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Adel
    PLUGIN_CODE Ad31
    FORMATS ${ADELIE_FORMATS}
    PRODUCT_NAME "Adelie")

# Factory presets: every XML file in presets/factory, embedded in the plugin (listed in file name order).
# CONFIGURE_DEPENDS: adding or removing a preset file is picked up at the next build.
file(GLOB ADELIE_FACTORY_PRESETS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/presets/factory/*.xml)

juce_add_binary_data(AdelieAssets
    HEADER_NAME BinaryData.h
    NAMESPACE BinaryData
    SOURCES
        assets/logo.png
        assets/fonts/InterRegular.ttf
        assets/fonts/InterSemiBold.ttf
        assets/fonts/InterBold.ttf
        ${ADELIE_FACTORY_PRESETS})

target_compile_options(AdelieAssets PRIVATE $<TARGET_PROPERTY:Adelie,COMPILE_OPTIONS>)
target_include_directories(AdelieAssets PRIVATE $<TARGET_PROPERTY:Adelie,INCLUDE_DIRECTORIES>)

target_sources(Adelie
    PRIVATE
        src/PluginEditor.cpp
        src/PluginProcessor.cpp
        src/Parameters.cpp
        src/dsp/AdelieSynth.cpp
        src/dsp/Arpeggiator.cpp
        src/dsp/FdnReverb.cpp
        src/dsp/FxChain.cpp
        src/dsp/ModMatrix.cpp
        src/dsp/Oscillator.cpp
        src/dsp/StereoCompressor.cpp
        src/dsp/SynthVoice.cpp
        src/dsp/VoiceFilter.cpp
        src/presets/PresetManager.cpp
        src/ui/AdelieLookAndFeel.cpp
        src/ui/AnalogTab.cpp
        src/ui/ArpTab.cpp
        src/ui/Controls.cpp
        src/ui/EffectsPanel.cpp
        src/ui/EnvelopeTab.cpp
        src/ui/FilterTab.cpp
        src/ui/LfoTab.cpp
        src/ui/MainView.cpp
        src/ui/MidiTab.cpp
        src/ui/OscillatorTab.cpp
        src/ui/PresetPanel.cpp
        src/ui/ScopePanel.cpp
        src/ui/Style.cpp
        src/ui/Theme.cpp
        src/ui/VoiceTab.cpp
        src/ui/WaveButton.cpp)

# lets files include "Parameters.h", "dsp/...", "ui/..." from any folder
target_include_directories(Adelie PRIVATE src)

target_compile_definitions(Adelie
    PRIVATE
        JUCE_DIRECT2D=0
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(Adelie
    PRIVATE
        AdelieAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
