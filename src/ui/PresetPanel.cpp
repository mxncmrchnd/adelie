#include "ui/PresetPanel.h"
#include "ui/Style.h"

namespace
{
    // preset menu item IDs
    constexpr int initItem       = 1;
    constexpr int saveItem       = 2;
    constexpr int openFolderItem = 3;
    constexpr int factoryItems   = 1000; // + index
    constexpr int userItems      = 2000; // + index
}

PresetPanel::PresetPanel (PresetManager& manager) : presets (manager) {
    Style::rateButton (previousButton, "<");
    Style::rateButton (nextButton,     ">");
    Style::rateButton (nameButton,     {});
    Style::rateButton (initButton,     "INIT");
    Style::rateButton (saveButton,     "SAVE");
    nameButton.setColour (juce::TextButton::textColourOffId, Style::grey());
    previousButton.setTooltip ("Previous preset");
    nextButton.setTooltip ("Next preset");
    nameButton.setTooltip ("Choose a preset");
    initButton.setTooltip ("Load the Init patch (default settings)");
    saveButton.setTooltip ("Save the current sound as a user preset");
    previousButton.onClick = [this] { presets.loadPrevious(); };
    nextButton.onClick     = [this] { presets.loadNext(); };
    nameButton.onClick     = [this] { showPresetMenu(); };
    initButton.onClick     = [this] { presets.loadInit(); };
    saveButton.onClick     = [this] { askNameAndSave(); };
    for (auto* button : { &previousButton, &nameButton, &nextButton, &initButton, &saveButton })
        addAndMakeVisible (button);
    presets.addChangeListener (this);
    updateName();
}

PresetPanel::~PresetPanel() {
    presets.removeChangeListener (this);
}

void PresetPanel::changeListenerCallback (juce::ChangeBroadcaster*) {
    updateName();
}

void PresetPanel::updateName() {
    nameButton.setButtonText (presets.getCurrentName());
}

void PresetPanel::paint (juce::Graphics& g) {
    Style::titledPanel (g, getLocalBounds(), "PRESETS");
}

void PresetPanel::resized() {
    constexpr int gap = 6;
    auto area = getLocalBounds().reduced (10);
    area.removeFromTop (Style::panelTitleHeight - 10);
    auto browseRow = area.removeFromTop (26);
    previousButton.setBounds (browseRow.removeFromLeft (26));
    nextButton.setBounds (browseRow.removeFromRight (26));
    browseRow.reduce (gap, 0);
    nameButton.setBounds (browseRow);
    area.removeFromTop (gap);
    auto actionRow = area.removeFromTop (24);
    initButton.setBounds (actionRow.removeFromLeft ((actionRow.getWidth() - gap) / 2));
    actionRow.removeFromLeft (gap);
    saveButton.setBounds (actionRow);
}

void PresetPanel::showPresetMenu() {
    presets.refreshUserPresets(); // shows files added to the folder by hand
    const auto current = presets.getCurrentName();
    const auto source  = presets.getCurrentSource();
    juce::PopupMenu menu;
    menu.addItem (initItem, "Init", true, source == PresetManager::Source::init);
    menu.addSectionHeader ("Factory");
    const auto& factory = presets.getFactoryPresets();
    for (size_t i = 0; i < factory.size(); ++i)
        menu.addItem (factoryItems + (int) i, factory[i].name, true,
                      source == PresetManager::Source::factory && factory[i].name == current);
    menu.addSectionHeader ("User");
    const auto& user = presets.getUserPresets();
    if (user.empty())
        menu.addItem (-1, "(none saved yet)", false);
    for (size_t i = 0; i < user.size(); ++i)
        menu.addItem (userItems + (int) i, user[i].name, true,
                      source == PresetManager::Source::user && user[i].name == current);
    menu.addSeparator();
    menu.addItem (saveItem, "Save as...");
    menu.addItem (openFolderItem, "Open user preset folder");

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&nameButton),
                        [safeThis = juce::Component::SafePointer<PresetPanel> (this)] (int result) {
        if (safeThis == nullptr || result <= 0)
            return;
        auto& manager = safeThis->presets;
        if (result == initItem) {
            manager.loadInit();
        } else if (result == saveItem) {
            safeThis->askNameAndSave();
        } else if (result == openFolderItem) {
            const auto folder = PresetManager::userFolder();
            folder.createDirectory();
            folder.startAsProcess();
        } else if (result >= userItems) {
            manager.loadUser (result - userItems);
        } else if (result >= factoryItems) {
            manager.loadFactory (result - factoryItems);
        }
    });
}

void PresetPanel::askNameAndSave() {
    // a user preset keeps its name as the default; factory presets and Init start empty
    const auto initialName = presets.getCurrentSource() == PresetManager::Source::user
                                 ? presets.getCurrentName() : juce::String();
    openDialog ("Save preset", "Preset name:", { "Save", "Cancel" }, initialName,
                [this] (int result, juce::String name) {
        if (result == 1 && name.trim().isNotEmpty())
            save (name, false);
    });
}

void PresetPanel::save (const juce::String& name, bool confirmed) {
    const auto file = presets.userPresetFile (name);
    if (!confirmed && file.existsAsFile()) {
        openDialog ("Save preset", "A user preset named \"" + file.getFileNameWithoutExtension()
                                       + "\" already exists. Replace it?",
                    { "Replace", "Cancel" }, std::nullopt,
                    [this, name] (int result, juce::String) {
            if (result == 1)
                save (name, true);
        });
        return;
    }
    if (!presets.saveUser (name))
        openDialog ("Save preset", "Could not write " + file.getFullPathName(), { "OK" }, std::nullopt,
                    [] (int, juce::String) {});
}

void PresetPanel::openDialog (const juce::String& title, const juce::String& message,
                              const juce::StringArray& buttons, std::optional<juce::String> textField,
                              std::function<void (int, juce::String)> onResult) {
    dialog = std::make_unique<juce::AlertWindow> (title, message, juce::MessageBoxIconType::NoIcon);
    if (textField.has_value())
        dialog->addTextEditor ("text", *textField);
    for (int i = 0; i < buttons.size(); ++i)
        dialog->addButton (buttons[i], i == 0 ? 1 : 0,
                           i == 0 ? juce::KeyPress (juce::KeyPress::returnKey)
                                  : juce::KeyPress (juce::KeyPress::escapeKey));
    // shown inside the editor rather than as a separate window, which some hosts handle badly
    auto* editor = getTopLevelComponent();
    editor->addAndMakeVisible (*dialog);
    dialog->setCentrePosition (editor->getLocalBounds().getCentre());
    dialog->enterModalState (true, juce::ModalCallbackFunction::create (
        [safeThis = juce::Component::SafePointer<PresetPanel> (this), onResult] (int result) {
            if (safeThis == nullptr || safeThis->dialog == nullptr)
                return;
            const auto text = safeThis->dialog->getTextEditorContents ("text");
            safeThis->dialog->setVisible (false);
            // run after the modal callback returns: onResult may open another dialog (replacing this one)
            juce::MessageManager::callAsync ([safeThis, onResult, result, text] {
                if (safeThis != nullptr)
                    onResult (result, text);
            });
        }), false);
    if (auto* textEditor = dialog->getTextEditor ("text"))
        textEditor->grabKeyboardFocus();
}
