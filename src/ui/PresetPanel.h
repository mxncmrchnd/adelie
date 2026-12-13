#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "presets/PresetManager.h"
#include <optional>

// Preset bar: previous / name (opens the preset menu) / next, then Init and Save.
class PresetPanel : public juce::Component,
                    private juce::ChangeListener {
    public:
        explicit PresetPanel (PresetManager& manager);
        ~PresetPanel() override;
        void paint (juce::Graphics& g) override;
        void resized() override;

    private:
        void changeListenerCallback (juce::ChangeBroadcaster*) override;
        void updateName();
        void showPresetMenu();
        void askNameAndSave();
        void save (const juce::String& name, bool confirmed);
        // Dialog shown inside the editor. The first button returns 1 (Return key), the second 0 (Escape).
        // `textField` adds a text box with that initial text; `onResult` gets the button and the text.
        void openDialog (const juce::String& title, const juce::String& message,
                         const juce::StringArray& buttons, std::optional<juce::String> textField,
                         std::function<void (int, juce::String)> onResult);

        PresetManager& presets;
        juce::TextButton previousButton { "<" }, nextButton { ">" }, nameButton;
        juce::TextButton initButton, saveButton;
        std::unique_ptr<juce::AlertWindow> dialog;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PresetPanel)
};
