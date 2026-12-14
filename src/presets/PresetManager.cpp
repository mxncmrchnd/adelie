#include "presets/PresetManager.h"
#include "PluginProcessor.h"
#include <BinaryData.h>

namespace
{
    constexpr const char* presetTag      = "AdeliePreset";
    constexpr const char* fileExtension  = ".xml";
    // properties of the plugin state
    const juce::Identifier presetNameProperty   { "presetName" };
    const juce::Identifier presetSourceProperty { "presetSource" };

    // Factory presets renamed after a release: { old name, new name }. Append only.
    const std::pair<const char*, const char*> renamedFactoryPresets[] = {
        { "Supersaw", "Chords - Supersaw" },
    };

    // Output settings: not saved in presets, and kept as they are when one is loaded
    const char* const outputSettings[] = { ParamIDs::masterVol, ParamIDs::outputClip };
    bool isOutputSetting (const juce::String& id) {
        for (const auto* setting : outputSettings)
            if (id == setting)
                return true;
        return false;
    }

    const char* sourceName (PresetManager::Source source) {
        switch (source) {
            case PresetManager::Source::factory: return "factory";
            case PresetManager::Source::user:    return "user";
            default:                             return "init";
        }
    }

    std::unique_ptr<juce::XmlElement> parseResource (int resource) {
        int size = 0;
        const char* data = BinaryData::getNamedResource (BinaryData::namedResourceList[resource], size);
        if (data == nullptr)
            return nullptr;
        return juce::parseXML (juce::String::fromUTF8 (data, size));
    }
}

PresetManager::PresetManager (AdelieAudioProcessor& owner) : processor (owner) {
    // Factory presets: every embedded .xml, in file name order (the files start with a number)
    std::vector<std::pair<juce::String, Preset>> found;
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i) {
        const juce::String fileName (BinaryData::originalFilenames[i]);
        if (!fileName.endsWithIgnoreCase (fileExtension))
            continue;
        const auto xml = parseResource (i);
        if (xml == nullptr || !xml->hasTagName (presetTag))
            continue;
        Preset preset;
        preset.name     = xml->getStringAttribute ("name", fileName.upToLastOccurrenceOf (".", false, false));
        preset.resource = i;
        found.emplace_back (fileName, preset);
    }
    std::sort (found.begin(), found.end(), [] (const auto& a, const auto& b) { return a.first < b.first; });
    for (auto& entry : found)
        factoryPresets.push_back (entry.second);
    refreshUserPresets();
}

PresetManager::~PresetManager() {
    cancelPendingUpdate();
}

juce::File PresetManager::userFolder() {
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
               .getChildFile ("Adelie").getChildFile ("Presets");
}

void PresetManager::refreshUserPresets() {
    userPresets.clear();
    auto files = userFolder().findChildFiles (juce::File::findFiles, false, juce::String ("*") + fileExtension);
    files.sort(); // alphabetical, case-insensitive
    for (const auto& file : files) {
        Preset preset;
        preset.name = file.getFileNameWithoutExtension();
        preset.file = file;
        userPresets.push_back (preset);
    }
}

juce::File PresetManager::userPresetFile (const juce::String& name) const {
    return userFolder().getChildFile (juce::File::createLegalFileName (name.trim()) + fileExtension);
}

void PresetManager::loadInit() {
    apply (juce::XmlElement (presetTag), "Init", Source::init);
}

bool PresetManager::loadFactory (int index) {
    if (!juce::isPositiveAndBelow (index, (int) factoryPresets.size()))
        return false;
    const auto& preset = factoryPresets[(size_t) index];
    const auto xml = parseResource (preset.resource);
    return xml != nullptr && apply (*xml, preset.name, Source::factory);
}

bool PresetManager::loadUser (int index) {
    if (!juce::isPositiveAndBelow (index, (int) userPresets.size()))
        return false;
    const auto& preset = userPresets[(size_t) index];
    const auto xml = juce::parseXML (preset.file);
    return xml != nullptr && apply (*xml, preset.name, Source::user);
}

// Builds a full plugin state from the preset and loads it. The output settings keep their current values.
bool PresetManager::apply (const juce::XmlElement& xml, const juce::String& name, Source source) {
    if (!xml.hasTagName (presetTag))
        return false;
    juce::ValueTree state (processor.apvts.state.getType());
    for (const auto* param : xml.getChildWithTagNameIterator ("PARAM")) {
        const auto id = param->getStringAttribute ("id");
        if (id.isEmpty() || isOutputSetting (id))
            continue;
        juce::ValueTree child ("PARAM");
        child.setProperty ("id", id, nullptr);
        child.setProperty ("value", param->getDoubleAttribute ("value"), nullptr);
        state.appendChild (child, nullptr);
    }
    for (const auto* id : outputSettings)
        if (const auto* value = processor.apvts.getRawParameterValue (id)) {
            juce::ValueTree child ("PARAM");
            child.setProperty ("id", id, nullptr);
            child.setProperty ("value", value->load(), nullptr);
            state.appendChild (child, nullptr);
        }
    state.setProperty (presetNameProperty,   name, nullptr);
    state.setProperty (presetSourceProperty, sourceName (source), nullptr);
    processor.loadState (state, xml.getIntAttribute ("stateVersion", Params::currentStateVersion));
    presetChanged();
    return true;
}

bool PresetManager::saveUser (const juce::String& name) {
    const auto trimmed = name.trim();
    if (trimmed.isEmpty())
        return false;
    const auto file = userPresetFile (trimmed);
    if (!file.getParentDirectory().createDirectory())
        return false;
    juce::XmlElement xml (presetTag);
    xml.setAttribute ("name", file.getFileNameWithoutExtension());
    xml.setAttribute ("stateVersion", Params::currentStateVersion);
    const auto state = processor.apvts.copyState();
    for (const auto& child : state) {
        const auto id = child.getProperty ("id").toString();
        if (!child.hasType ("PARAM") || id.isEmpty() || isOutputSetting (id))
            continue;
        auto* param = xml.createNewChildElement ("PARAM");
        param->setAttribute ("id", id);
        param->setAttribute ("value", (double) child.getProperty ("value"));
    }
    if (!xml.writeTo (file))
        return false;
    processor.apvts.state.setProperty (presetNameProperty,   file.getFileNameWithoutExtension(), nullptr);
    processor.apvts.state.setProperty (presetSourceProperty, sourceName (Source::user), nullptr);
    refreshUserPresets();
    presetChanged();
    return true;
}

juce::String PresetManager::getCurrentName() const {
    return processor.apvts.state.getProperty (presetNameProperty, "Init").toString();
}

PresetManager::Source PresetManager::getCurrentSource() const {
    const auto source = processor.apvts.state.getProperty (presetSourceProperty).toString();
    if (source == sourceName (Source::factory)) return Source::factory;
    if (source == sourceName (Source::user))    return Source::user;
    return Source::init;
}

// Position in the list Init, factory..., user... (Init when the current preset isn't found)
int PresetManager::currentPosition() const {
    const auto name = getCurrentName();
    const auto& list = getCurrentSource() == Source::factory ? factoryPresets : userPresets;
    const int offset = getCurrentSource() == Source::factory ? 1 : 1 + (int) factoryPresets.size();
    if (getCurrentSource() == Source::init)
        return 0;
    for (size_t i = 0; i < list.size(); ++i)
        if (list[i].name == name)
            return offset + (int) i;
    return 0;
}

void PresetManager::loadNext() {
    refreshUserPresets();
    const int count = 1 + (int) (factoryPresets.size() + userPresets.size());
    const int next = (currentPosition() + 1) % count;
    if (next == 0)                                 loadInit();
    else if (next <= (int) factoryPresets.size())  loadFactory (next - 1);
    else                                           loadUser (next - 1 - (int) factoryPresets.size());
}

void PresetManager::loadPrevious() {
    refreshUserPresets();
    const int count = 1 + (int) (factoryPresets.size() + userPresets.size());
    const int previous = (currentPosition() + count - 1) % count;
    if (previous == 0)                                 loadInit();
    else if (previous <= (int) factoryPresets.size())  loadFactory (previous - 1);
    else                                               loadUser (previous - 1 - (int) factoryPresets.size());
}

// May run on the host's thread (stateRestored): reads only the state and the factory list,
// which never changes after construction. User presets aren't programs: they report Init.
void PresetManager::presetChanged() {
    int program = 0;
    if (getCurrentSource() == Source::factory) {
        const auto name = getCurrentName();
        for (size_t i = 0; i < factoryPresets.size(); ++i)
            if (factoryPresets[i].name == name)
                program = 1 + (int) i;
    }
    currentProgram = program;
    sendChangeMessage();
}

void PresetManager::stateRestored() {
    // A project saved with a factory preset that was renamed since: show the preset's new name
    if (getCurrentSource() == Source::factory) {
        const auto name = getCurrentName();
        for (const auto& [oldName, newName] : renamedFactoryPresets)
            if (name == oldName)
                processor.apvts.state.setProperty (presetNameProperty, newName, nullptr);
    }
    presetChanged();
}

juce::String PresetManager::getProgramName (int program) const {
    if (program == 0)
        return "Init";
    if (juce::isPositiveAndBelow (program - 1, (int) factoryPresets.size()))
        return factoryPresets[(size_t) (program - 1)].name;
    return {};
}

void PresetManager::setCurrentProgram (int program) {
    if (!juce::isPositiveAndBelow (program, getNumPrograms()))
        return;
    if (juce::MessageManager::existsAndIsCurrentThread()) {
        loadProgram (program);
    } else {
        pendingProgram = program;
        triggerAsyncUpdate();
    }
}

void PresetManager::handleAsyncUpdate() {
    const int program = pendingProgram.exchange (-1);
    if (program >= 0)
        loadProgram (program);
}

void PresetManager::loadProgram (int program) {
    if (program == 0)
        loadInit();
    else
        loadFactory (program - 1);
}
