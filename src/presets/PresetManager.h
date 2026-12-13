#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

class AdelieAudioProcessor;

// Presets: the Init patch, factory presets (XML files from presets/factory, embedded in the plugin)
// and user presets (XML files in Documents/Adelie/Presets).
// A preset file is <AdeliePreset name stateVersion> with one <PARAM id value/> per parameter.
// Missing parameters take their default value, so factory presets only list what they change.
// The master volume is never stored in a preset and is kept on load.
// Loading and saving run on the message thread. Host program changes are moved there.
class PresetManager : public juce::ChangeBroadcaster,
                      private juce::AsyncUpdater {
    public:
        enum class Source { init, factory, user };
        struct Preset {
            juce::String name;
            juce::File   file;          // user presets
            int          resource = -1; // factory presets: index in BinaryData::namedResourceList
        };

        explicit PresetManager (AdelieAudioProcessor& owner);
        ~PresetManager() override;

        static juce::File userFolder();
        const std::vector<Preset>& getFactoryPresets() const { return factoryPresets; }
        const std::vector<Preset>& getUserPresets() const    { return userPresets; }
        void refreshUserPresets(); // rescans the user folder

        void loadInit();
        bool loadFactory (int index);
        bool loadUser (int index);
        void loadNext();
        void loadPrevious();
        // Saves the current sound as a user preset (overwrites a preset of the same name)
        bool saveUser (const juce::String& name);
        juce::File userPresetFile (const juce::String& name) const;

        // The current preset, stored in the plugin state (so host projects remember it)
        juce::String getCurrentName() const;
        Source getCurrentSource() const;

        // Host programs: 0 = Init, then the factory presets
        int getNumPrograms() const { return 1 + (int) factoryPresets.size(); }
        int getCurrentProgram() const { return currentProgram.load(); } // any thread
        juce::String getProgramName (int program) const;
        void setCurrentProgram (int program); // any thread

        void stateRestored(); // after the host loads a state

    private:
        void handleAsyncUpdate() override;
        void loadProgram (int program);
        bool apply (const juce::XmlElement& xml, const juce::String& name, Source source);
        int  currentPosition() const; // in the order Init, factory, user
        void presetChanged();         // updates currentProgram and tells the UI

        AdelieAudioProcessor& processor;
        std::vector<Preset> factoryPresets, userPresets;
        std::atomic<int> pendingProgram { -1 };
        std::atomic<int> currentProgram { 0 }; // the host may ask from the audio thread
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PresetManager)
};
