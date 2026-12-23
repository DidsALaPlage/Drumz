#pragma once

#include "Params.h"

#include <juce_core/juce_core.h>

#include <vector>

namespace drumz
{
struct Preset
{
    juce::String name;
    juce::String category;
    juce::String description;
    bool factory = true;
    juce::File file;             // valid for user presets
    ParamSnapshot params {};
};

/**
    Loads the embedded factory bank and the user's JSON presets from disk.
    Presets are stored as human-readable JSON and can be edited outside the app.
*/
class PresetLibrary
{
public:
    explicit PresetLibrary (juce::File userDirectory = getDefaultUserDirectory());

    bool reload();
    const std::vector<Preset>& presets() const noexcept { return entries; }
    const juce::String& getLastError() const noexcept { return lastError; }

    int findPreset (const juce::String& name, bool factory) const noexcept;
    int findFirstPreset (const juce::String& name) const noexcept;

    bool userPresetFileExists (const juce::String& name) const;
    bool writeUserPreset (const juce::String& name,
                          const juce::String& description,
                          const ParamSnapshot& params,
                          bool overwriteExisting,
                          juce::String* error = nullptr);
    bool deleteUserPreset (int index, juce::String* error = nullptr);

    const juce::File& getUserDirectory() const noexcept { return userDir; }
    void revealUserDirectory() const;

    static juce::File getDefaultUserDirectory();
    static juce::File getAppDataDirectory();
    static juce::String sanitiseFilename (const juce::String& text);

private:
    bool readPreset (const juce::var& value, bool factory, const juce::File& sourceFile, Preset& result,
                     juce::String& error) const;
    bool loadFactory (juce::String& error);
    void loadUserPresets();

    juce::File userDir;
    std::vector<Preset> entries;
    juce::String lastError;
};
} // namespace drumz
