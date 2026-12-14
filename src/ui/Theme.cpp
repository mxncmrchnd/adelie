#include "ui/Theme.h"

Palette Palette::dark() {
    Palette p;
    p.bg         = juce::Colour (0xff13171c);
    p.surface    = juce::Colour (0xff1c2229);
    p.border     = juce::Colour (0xff2e3741);
    p.text       = juce::Colour (0xffeef1f4);
    p.textMuted  = juce::Colour (0xff98a3af);
    p.accent     = juce::Colour (0xfff2d230);
    p.onAccent   = juce::Colour (0xff13171c);
    p.accentAlt  = juce::Colour (0xffe0453a);
    p.headerBg   = juce::Colour (0xff0b0e12);
    p.headerText = juce::Colour (0xffeef1f4);
    p.keyWhite   = juce::Colour (0xffc9d0d7);
    p.keyBlack   = juce::Colour (0xff13171c);
    return p;
}

Palette Palette::light() {
    Palette p;
    p.bg         = juce::Colour (0xfff2f4f6);
    p.surface    = juce::Colour (0xffffffff);
    p.border     = juce::Colour (0xffcfd6dd);
    p.text       = juce::Colour (0xff151a20);
    p.textMuted  = juce::Colour (0xff56616d);
    p.accent     = juce::Colour (0xffe6c214);
    p.onAccent   = juce::Colour (0xff151a20);
    p.accentAlt  = juce::Colour (0xffc8352b);
    p.headerBg   = juce::Colour (0xff1c2229);
    p.headerText = juce::Colour (0xffeef1f4);
    p.keyWhite   = juce::Colour (0xffffffff);
    p.keyBlack   = juce::Colour (0xff1c2229);
    return p;
}

namespace
{
    // Settings file: Adelie/Adelie.settings in the user's application data folder.
    // Opened only when reading or writing, so no file object outlives the plugin.
    juce::PropertiesFile::Options settingsOptions() {
        juce::PropertiesFile::Options options;
        options.applicationName     = "Adelie";
        options.filenameSuffix      = ".settings";
        options.folderName          = "Adelie";
        options.osxLibrarySubFolder = "Application Support";
        return options;
    }
    constexpr const char* lightThemeKey = "lightTheme";

    bool& lightTheme() {
        static bool light = juce::PropertiesFile (settingsOptions()).getBoolValue (lightThemeKey, false);
        return light;
    }
}

const Palette& Theme::colours() {
    static const Palette darkPalette = Palette::dark(), lightPalette = Palette::light();
    return lightTheme() ? lightPalette : darkPalette;
}

bool Theme::isLight() {
    return lightTheme();
}

void Theme::setLight (bool light) {
    lightTheme() = light;
    juce::PropertiesFile settings (settingsOptions());
    settings.setValue (lightThemeKey, light);
    settings.saveIfNeeded();
}
