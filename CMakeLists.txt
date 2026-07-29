cmake_minimum_required(VERSION 3.22)

project(Adelie VERSION 1.0.0)

include(FetchContent)
FetchContent_Declare(
    juce
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.8
)
FetchContent_MakeAvailable(juce)

set(VST3_COPY_DIR "D:/VST3")

juce_add_plugin(Adelie
    VERSION 1.0.0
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

if(WIN32)
    set_target_properties(Adelie PROPERTIES
        JUCE_VST3_CAN_RESIZE_HOST_WINDOW FALSE
        JUCE_WIN_PER_MONITOR_DPI_AWARE FALSE
    )
endif()

juce_add_binary_data(AdelieAssets
    HEADER_NAME BinaryData.h
    NAMESPACE BinaryData
    SOURCES
        assets/logo.png
        assets/ManropeRegular.ttf)

target_compile_options(AdelieAssets PRIVATE $<TARGET_PROPERTY:Adelie,COMPILE_OPTIONS>)
target_include_directories(AdelieAssets PRIVATE $<TARGET_PROPERTY:Adelie,INCLUDE_DIRECTORIES>)

target_sources(Adelie
    PRIVATE
        src/PluginEditor.cpp
        src/PluginProcessor.cpp)

target_compile_definitions(Adelie
    PRIVATE
        JUCE_WIN_PER_MONITOR_DPI_AWARE=0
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
