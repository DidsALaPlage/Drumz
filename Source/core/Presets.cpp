#include "Presets.h"

#include "BinaryData.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace drumz
{
namespace
{
bool toFloat (const juce::var& value, float& result)
{
    if (! (value.isDouble() || value.isInt() || value.isInt64()))
        return false;

    const auto number = static_cast<double> (value);
    if (! std::isfinite (number))
        return false;

    result = static_cast<float> (number);
    return true;
}

int findChoiceIndex (const ParamSpec& spec, const juce::var& value, bool& ok)
{
    ok = false;

    if (value.isString())
    {
        const auto label = value.toString().trim();
        for (size_t i = 0; i < spec.choices.size(); ++i)
        {
            if (label.equalsIgnoreCase (spec.choices[i]))
            {
                ok = true;
                return static_cast<int> (i);
            }
        }
    }

    float numeric = 0.0f;
    if (toFloat (value, numeric) && std::abs (numeric - std::round (numeric)) < 0.001f)
    {
        const auto index = static_cast<int> (std::round (numeric));
        if (juce::isPositiveAndBelow (index, static_cast<int> (spec.choices.size())))
        {
            ok = true;
            return index;
        }
    }

    return 0;
}

juce::var makePresetVar (const juce::String& name, const juce::String& description, const ParamSnapshot& params)
{
    juce::DynamicObject::Ptr root = new juce::DynamicObject();
    root->setProperty ("format", "drumz-preset-v1");
    root->setProperty ("name", name);
    root->setProperty ("category", "User");
    root->setProperty ("description", description);

    juce::DynamicObject::Ptr parameterObject = new juce::DynamicObject();
    for (const auto& spec : paramSpecs())
        parameterObject->setProperty (juce::Identifier (spec.key),
                                      static_cast<double> (params[static_cast<size_t> (spec.id)]));

    root->setProperty ("params", juce::var (parameterObject.get()));
    return juce::var (root.get());
}
} // namespace

juce::File PresetLibrary::getAppDataDirectory()
{
    // Useful for portable installs and for keeping experiments out of the normal
    // application-data folder: set DRUMZ_DATA_DIR to any writable directory.
    if (const auto* custom = std::getenv ("DRUMZ_DATA_DIR"))
        if (custom[0] != '\0')
            return juce::File (juce::String::fromUTF8 (custom));

    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Drumz");
}

juce::File PresetLibrary::getDefaultUserDirectory()
{
    return getAppDataDirectory().getChildFile ("Presets");
}

juce::String PresetLibrary::sanitiseFilename (const juce::String& text)
{
    auto trimmed = text.trim();
    juce::String out;

    for (auto c : trimmed)
    {
        const auto code = static_cast<juce::juce_wchar> (c);
        const bool invalid = code < 32 || code == '<' || code == '>' || code == ':' || code == '"' || code == '/'
                             || code == '\\' || code == '|' || code == '?' || code == '*';
        out << (invalid ? juce::juce_wchar ('_') : c);
    }

    out = out.trimEnd();
    while (out.endsWithChar ('.') || out.endsWithChar (' '))
        out = out.dropLastCharacters (1);

    if (out.length() > 96)
        out = out.substring (0, 96).trimEnd();

    if (out.isEmpty())
        out = "Preset";

    static const char* reserved[] = { "CON", "PRN", "AUX", "NUL", "COM1", "COM2", "COM3", "COM4", "COM5", "COM6",
                                      "COM7", "COM8", "COM9", "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6",
                                      "LPT7", "LPT8", "LPT9" };
    for (auto* name : reserved)
        if (out.equalsIgnoreCase (name))
            out = "_" + out;

    return out;
}

PresetLibrary::PresetLibrary (juce::File userDirectory)
    : userDir (std::move (userDirectory))
{
}

bool PresetLibrary::readPreset (const juce::var& value, bool factory, const juce::File& sourceFile, Preset& result,
                                juce::String& error) const
{
    auto* object = value.getDynamicObject();
    if (object == nullptr)
    {
        error = "Preset is not a JSON object.";
        return false;
    }

    result = Preset {};
    result.factory = factory;
    result.file = sourceFile;
    result.params = makeDefaultSnapshot();

    result.name = object->getProperty ("name").toString().trim();
    if (result.name.isEmpty())
    {
        error = "Preset has no name.";
        return false;
    }

    const auto category = object->getProperty ("category").toString().trim();
    if (factory && category.isEmpty())
    {
        error = result.name + ": factory preset has no category.";
        return false;
    }

    result.category = factory ? category : "User";
    result.description = object->getProperty ("description").toString().trim();

    const auto paramsValue = object->getProperty ("params");
    auto* paramsObject = paramsValue.getDynamicObject();
    if (paramsObject == nullptr)
    {
        error = result.name + ": missing params object.";
        return false;
    }

    for (const auto& property : paramsObject->getProperties())
    {
        const auto key = property.name.toString();
        const auto id = paramIdFromKey (key);
        if (id == ParamId::Count)
        {
            error = result.name + ": unknown parameter '" + key + "'.";
            return false;
        }

        const auto& spec = specFor (id);
        const auto index = static_cast<size_t> (id);

        if (spec.control == ParamControl::Choice)
        {
            bool ok = false;
            const auto choice = findChoiceIndex (spec, property.value, ok);
            if (! ok)
            {
                error = result.name + ": invalid choice for '" + key + "'.";
                return false;
            }
            result.params[index] = static_cast<float> (choice);
            continue;
        }

        float number = 0.0f;
        if (! toFloat (property.value, number))
        {
            error = result.name + ": parameter '" + key + "' is not numeric.";
            return false;
        }

        if (number < spec.minValue - 0.0001f || number > spec.maxValue + 0.0001f)
        {
            error = result.name + ": parameter '" + key + "' is outside its range.";
            return false;
        }

        result.params[index] = clampParam (spec, number);
    }

    return true;
}

bool PresetLibrary::loadFactory (juce::String& error)
{
    const auto* data = reinterpret_cast<const char*> (BinaryData::factory_presets_json);
    const auto text = juce::String::fromUTF8 (data, BinaryData::factory_presets_jsonSize);
    const auto parsed = juce::JSON::parse (text);
    auto* root = parsed.getDynamicObject();

    if (root == nullptr)
    {
        error = "Factory bank is not valid JSON.";
        return false;
    }

    const auto presetsValue = root->getProperty ("presets");
    auto* array = presetsValue.getArray();
    if (array == nullptr)
    {
        error = "Factory bank has no presets array.";
        return false;
    }

    for (const auto& item : *array)
    {
        Preset preset;
        if (! readPreset (item, true, {}, preset, error))
        {
            jassertfalse;
            return false;
        }

        entries.push_back (std::move (preset));
    }

    return ! entries.empty();
}

void PresetLibrary::loadUserPresets()
{
    userDir.createDirectory();
    auto files = userDir.findChildFiles (juce::File::findFiles, false, "*.json");
    files.sort();

    auto firstUser = entries.size();
    for (const auto& file : files)
    {
        const auto text = file.loadFileAsString();
        const auto parsed = juce::JSON::parse (text);
        Preset preset;
        juce::String error;

        if (! readPreset (parsed, false, file, preset, error))
        {
            lastError = "Skipped " + file.getFileName() + ": " + error;
            continue;
        }

        entries.push_back (std::move (preset));
    }

    if (entries.size() > firstUser)
    {
        std::stable_sort (entries.begin() + static_cast<std::ptrdiff_t> (firstUser), entries.end(),
                          [] (const Preset& a, const Preset& b)
                          {
                              const auto cmp = a.name.compareIgnoreCase (b.name);
                              return cmp != 0 ? cmp < 0 : a.name < b.name;
                          });
    }
}

bool PresetLibrary::reload()
{
    entries.clear();
    lastError.clear();

    juce::String error;
    if (! loadFactory (error))
    {
        lastError = error;
        entries.clear();
        return false;
    }

    loadUserPresets();
    return true;
}

int PresetLibrary::findPreset (const juce::String& name, bool factory) const noexcept
{
    for (size_t i = 0; i < entries.size(); ++i)
        if (entries[i].factory == factory && entries[i].name.equalsIgnoreCase (name))
            return static_cast<int> (i);
    return -1;
}

int PresetLibrary::findFirstPreset (const juce::String& name) const noexcept
{
    for (size_t i = 0; i < entries.size(); ++i)
        if (entries[i].name.equalsIgnoreCase (name))
            return static_cast<int> (i);
    return -1;
}

bool PresetLibrary::userPresetFileExists (const juce::String& name) const
{
    for (const auto& preset : entries)
        if (! preset.factory && preset.name.equalsIgnoreCase (name))
            return true;

    return userDir.getChildFile (sanitiseFilename (name) + ".json").existsAsFile();
}

bool PresetLibrary::writeUserPreset (const juce::String& rawName, const juce::String& description,
                                     const ParamSnapshot& params, bool overwriteExisting, juce::String* error)
{
    const auto name = rawName.trim();
    if (name.isEmpty())
    {
        if (error != nullptr)
            *error = "Give the preset a name.";
        return false;
    }

    userDir.createDirectory();

    juce::File targetFile;
    for (const auto& preset : entries)
    {
        if (! preset.factory && preset.name.equalsIgnoreCase (name))
        {
            targetFile = preset.file;
            break;
        }
    }

    if (targetFile == juce::File())
        targetFile = userDir.getChildFile (sanitiseFilename (name) + ".json");

    if (userPresetFileExists (name) && ! overwriteExisting)
    {
        if (error != nullptr)
            *error = "A user preset named '" + name + "' already exists.";
        return false;
    }

    const auto json = juce::JSON::toString (makePresetVar (name, description, sanitizeSnapshot (params)), true);
    if (! targetFile.replaceWithText (json))
    {
        if (error != nullptr)
            *error = "Could not write " + targetFile.getFullPathName();
        return false;
    }

    if (! reload())
    {
        if (error != nullptr)
            *error = lastError;
        return false;
    }

    return true;
}

bool PresetLibrary::deleteUserPreset (int index, juce::String* error)
{
    if (! juce::isPositiveAndBelow (index, static_cast<int> (entries.size())))
    {
        if (error != nullptr)
            *error = "No such preset.";
        return false;
    }

    const auto& preset = entries[static_cast<size_t> (index)];
    if (preset.factory)
    {
        if (error != nullptr)
            *error = "Factory presets cannot be deleted.";
        return false;
    }

    if (! preset.file.deleteFile())
    {
        if (error != nullptr)
            *error = "Could not delete " + preset.file.getFileName();
        return false;
    }

    return reload();
}

void PresetLibrary::revealUserDirectory() const
{
    userDir.createDirectory();
    userDir.revealToUser();
}
} // namespace drumz
