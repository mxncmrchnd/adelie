cmake_minimum_required(VERSION 3.22)

project(Adelie VERSION 0.0.1)

set(JUCE_DIR "D:/JUCE" CACHE PATH "Path to JUCE")
add_subdirectory(${JUCE_DIR} JUCE)

set(VST3_COPY_DIR "D:/VST3")

juce_add_plugin(Adelie
    VERSION 0.0.1
    COMPANY_NAME "Maxence Marchand"
    BUNDLE_ID "com.maxencemarchand.adelie"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Adel
    PLUGIN_CODE Ad31
    FORMATS VST3 Standalone
    PRODUCT_NAME "Adelie")

target_sources(Adelie
    PRIVATE
        src/PluginEditor.cpp
        src/PluginProcessor.cpp)

target_compile_definitions(Adelie
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(Adelie
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
