#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace drumz::theme
{
inline const juce::Colour background { 0xff0b0d0a };
inline const juce::Colour backgroundLow { 0xff080a08 };
inline const juce::Colour panel { 0xff141812 };
inline const juce::Colour panelHigh { 0xff1b2018 };
inline const juce::Colour panelDeep { 0xff0e110c };
inline const juce::Colour line { 0xff293026 };
inline const juce::Colour lineSoft { 0xff1e241b };
inline const juce::Colour text { 0xffeef1e7 };
inline const juce::Colour muted { 0xff8b9384 };
inline const juce::Colour dim { 0xff5d6658 };
inline const juce::Colour ink { 0xff0d100b };

inline const juce::Colour accent { 0xffff7a3d };
inline const juce::Colour source { 0xffff7a3d };
inline const juce::Colour filter { 0xfff2c14e };
inline const juce::Colour amp { 0xffc8f15a };
inline const juce::Colour motion { 0xff4fd6c8 };
inline const juce::Colour space { 0xffa78bfa };
inline const juce::Colour pink { 0xffff5d8f };
inline const juce::Colour danger { 0xffff5d6c };

inline juce::Font uiFont (float height, bool bold = false)
{
    return juce::Font ("Segoe UI", height, bold ? juce::Font::bold : juce::Font::plain);
}

inline juce::Font displayFont (float height, bool bold = true)
{
    return juce::Font ("Bahnschrift", height, bold ? juce::Font::bold : juce::Font::plain);
}

inline juce::Font monoFont (float height, bool bold = false)
{
    return juce::Font ("Cascadia Mono", height, bold ? juce::Font::bold : juce::Font::plain);
}

inline void drawPanel (juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour border = line, float radius = 14.0f)
{
    juce::ColourGradient gradient (panelHigh, bounds.getCentreX(), bounds.getY(),
                                   panel, bounds.getCentreX(), bounds.getBottom(), false);
    g.setGradientFill (gradient);
    g.fillRoundedRectangle (bounds, radius);

    g.setColour (border);
    g.drawRoundedRectangle (bounds.reduced (0.5f), radius, 1.0f);
}

inline void drawPanel (juce::Graphics& g, juce::Rectangle<int> bounds, juce::Colour border = line, float radius = 14.0f)
{
    drawPanel (g, bounds.toFloat(), border, radius);
}

inline void drawKeyCap (juce::Graphics& g, juce::Rectangle<float> area, const juce::String& key)
{
    g.setColour (panelDeep);
    g.fillRoundedRectangle (area, 4.0f);
    g.setColour (line.brighter (0.1f));
    g.drawRoundedRectangle (area.reduced (0.5f), 4.0f, 1.0f);
    g.setColour (text);
    g.setFont (uiFont (9.0f, true));
    g.drawFittedText (key, area.toNearestInt(), juce::Justification::centred, 1);
}

inline void drawSectionTitle (juce::Graphics& g, juce::Rectangle<int> areas, const juce::String& title, juce::Colour accentColour)
{
    auto bar = juce::Rectangle<float> (static_cast<float> (areas.getX()), static_cast<float> (areas.getCentreY() - 7),
                                      3.0f, 14.0f);
    g.setColour (accentColour);
    g.fillRoundedRectangle (bar, 1.5f);

    g.setColour (text);
    g.setFont (uiFont (10.8f, true));
    g.drawText (title, areas.withTrimmedLeft (10), juce::Justification::centredLeft, true);
}
} // namespace drumz::theme
