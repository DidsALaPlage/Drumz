#include "LookAndFeel.h"
#include "Theme.h"

#include <cmath>

namespace drumz
{
ConsoleLookAndFeel::ConsoleLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, theme::background);
    setColour (juce::Label::textColourId, theme::text);
    setColour (juce::TextButton::textColourOffId, theme::text);
    setColour (juce::TextButton::textColourOnId, theme::ink);
    setColour (juce::TextEditor::backgroundColourId, theme::panelDeep);
    setColour (juce::TextEditor::textColourId, theme::text);
    setColour (juce::TextEditor::highlightColourId, theme::accent.withAlpha (0.35f));
    setColour (juce::TextEditor::highlightedTextColourId, theme::text);
    setColour (juce::TextEditor::outlineColourId, theme::line);
    setColour (juce::TextEditor::focusedOutlineColourId, theme::accent);
    setColour (juce::PopupMenu::backgroundColourId, theme::panel);
    setColour (juce::PopupMenu::textColourId, theme::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, theme::accent);
    setColour (juce::PopupMenu::highlightedTextColourId, theme::ink);
    setColour (juce::TooltipWindow::backgroundColourId, theme::panelDeep);
    setColour (juce::TooltipWindow::textColourId, theme::text);
    setColour (juce::TooltipWindow::outlineColourId, theme::line);
}

void ConsoleLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                           float sliderPosProportional, float rotaryStartAngle,
                                           float rotaryEndAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<float> (static_cast<float> (x), static_cast<float> (y),
                                                static_cast<float> (width), static_cast<float> (height))
                            .reduced (1.0f);
    const auto centre = bounds.getCentre();
    const auto radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto arcRadius = radius - 2.8f;
    const auto topAngle = rotaryStartAngle;
    const auto valueAngle = rotaryStartAngle + (rotaryEndAngle - rotaryStartAngle) * juce::jlimit (0.0f, 1.0f, sliderPosProportional);

    const auto outline = slider.findColour (juce::Slider::rotarySliderOutlineColourId);
    const auto fill = slider.findColour (juce::Slider::rotarySliderFillColourId);

    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, topAngle, rotaryEndAngle, true);
    g.setColour (outline);
    g.strokePath (track, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (sliderPosProportional > 0.002f)
    {
        juce::Path valueArc;
        valueArc.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, topAngle, valueAngle, true);

        g.setColour (fill.withAlpha (0.18f));
        g.strokePath (valueArc, juce::PathStrokeType (8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (fill);
        g.strokePath (valueArc, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const auto capRadius = radius - 10.0f;
    const auto capBounds = juce::Rectangle<float> (centre.x - capRadius, centre.y - capRadius, capRadius * 2.0f,
                                                   capRadius * 2.0f);
    juce::ColourGradient cap (theme::panelHigh.brighter (0.10f), centre.x, capBounds.getY(),
                              theme::panelDeep, centre.x, capBounds.getBottom(), false);
    g.setGradientFill (cap);
    g.fillEllipse (capBounds);

    g.setColour (theme::line.brighter (0.06f));
    g.drawEllipse (capBounds.reduced (0.5f), 1.0f);

    const auto pointerDirection = juce::Point<float> (std::sin (valueAngle), -std::cos (valueAngle));
    g.setColour (fill);
    g.drawLine ({ centre + pointerDirection * (capRadius * 0.28f), centre + pointerDirection * (capRadius * 0.80f) },
                2.4f);

    g.setColour (fill.brighter (0.35f));
    g.fillEllipse (centre.x - 2.1f, centre.y - 2.1f, 4.2f, 4.2f);
}

void ConsoleLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                           float minSliderPos, float maxSliderPos,
                                           const juce::Slider::SliderStyle style, juce::Slider& slider)
{
    if (style != juce::Slider::LinearHorizontal && style != juce::Slider::LinearBar)
    {
        juce::LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, style,
                                                slider);
        return;
    }

    juce::ignoreUnused (minSliderPos, maxSliderPos);

    const auto left = static_cast<float> (x) + 7.0f;
    const auto right = static_cast<float> (x + width) - 7.0f;
    const auto centreY = static_cast<float> (y) + static_cast<float> (height) * 0.5f;
    const auto px = juce::jlimit (left, right, sliderPos);
    const auto outline = slider.findColour (juce::Slider::backgroundColourId);
    const auto fill = slider.findColour (juce::Slider::trackColourId);
    const auto thumb = slider.findColour (juce::Slider::thumbColourId);

    g.setColour (outline);
    g.fillRoundedRectangle (left, centreY - 2.0f, right - left, 4.0f, 2.0f);

    if (px > left + 0.5f)
    {
        g.setColour (fill);
        g.fillRoundedRectangle (left, centreY - 2.0f, px - left, 4.0f, 2.0f);
    }

    const auto radius = slider.isMouseOverOrDragging() ? 6.2f : 5.2f;
    if (slider.isMouseOverOrDragging())
    {
        g.setColour (fill.withAlpha (0.20f));
        g.fillEllipse (px - 11.0f, centreY - 11.0f, 22.0f, 22.0f);
    }

    g.setColour (thumb);
    g.fillEllipse (px - radius, centreY - radius, radius * 2.0f, radius * 2.0f);
    g.setColour (fill);
    g.drawEllipse (px - radius + 0.5f, centreY - radius + 0.5f, radius * 2.0f - 1.0f, radius * 2.0f - 1.0f, 1.3f);
}

void ConsoleLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour& backgroundColour,
                                               bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown)
{
    auto colour = backgroundColour;

    if (! button.isEnabled())
        colour = colour.withMultipliedAlpha (0.35f);
    else if (shouldDrawButtonAsDown)
        colour = colour.brighter (0.14f);
    else if (shouldDrawButtonAsHighlighted)
        colour = colour.brighter (0.07f);

    const auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (colour);
    g.fillRoundedRectangle (bounds, 7.0f);

    const auto border = colour.getPerceivedBrightness() > 0.45f
                            ? theme::ink.withAlpha (0.30f)
                            : theme::line.brighter (0.12f).withAlpha (button.isEnabled() ? 0.9f : 0.35f);
    g.setColour (border);
    g.drawRoundedRectangle (bounds, 7.0f, 1.0f);
}

void ConsoleLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& button, bool, bool)
{
    const auto colour = button.findColour (button.getToggleState() ? juce::TextButton::textColourOnId
                                                                   : juce::TextButton::textColourOffId);
    g.setColour (colour.withMultipliedAlpha (button.isEnabled() ? 1.0f : 0.4f));
    g.setFont (getTextButtonFont (button, button.getHeight()));
    g.drawFittedText (button.getButtonText(), button.getLocalBounds().reduced (5, 1), juce::Justification::centred, 1);
}

juce::Font ConsoleLookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight)
{
    const auto height = buttonHeight >= 36 ? 11.5f : (buttonHeight >= 30 ? 10.0f : 9.2f);
    return theme::uiFont (height, true);
}

void ConsoleLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int width, int height,
                                        bool isScrollbarVertical, int thumbStartPosition, int thumbSize,
                                        bool isMouseOver, bool isMouseDown)
{
    juce::Rectangle<float> thumb;

    if (isScrollbarVertical)
    {
        const auto track = juce::Rectangle<float> (static_cast<float> (x), static_cast<float> (y),
                                                   static_cast<float> (width), static_cast<float> (height));
        thumb = track.withHeight (static_cast<float> (thumbSize)).withY (static_cast<float> (thumbStartPosition))
                    .reduced (juce::jmax (2.0f, track.getWidth() * 0.32f), 2.0f);
    }
    else
    {
        const auto track = juce::Rectangle<float> (static_cast<float> (x), static_cast<float> (y),
                                                   static_cast<float> (width), static_cast<float> (height));
        thumb = track.withWidth (static_cast<float> (thumbSize)).withX (static_cast<float> (thumbStartPosition))
                    .reduced (2.0f, juce::jmax (2.0f, track.getHeight() * 0.32f));
    }

    auto colour = theme::text.withAlpha (isMouseDown ? 0.40f : (isMouseOver ? 0.28f : 0.16f));
    g.setColour (colour);
    g.fillRoundedRectangle (thumb, juce::jmin (thumb.getWidth(), thumb.getHeight()) * 0.5f);
}

void ConsoleLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height)
{
    const auto bounds = juce::Rectangle<float> (0.0f, 0.0f, static_cast<float> (width), static_cast<float> (height));

    g.setColour (theme::panelDeep);
    g.fillRoundedRectangle (bounds, 7.0f);
    g.setColour (theme::line.brighter (0.12f));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 7.0f, 1.0f);

    g.setColour (theme::accent);
    g.fillRoundedRectangle (8.0f, 9.0f, 2.5f, static_cast<float> (height - 18), 1.2f);

    g.setColour (theme::text);
    g.setFont (theme::uiFont (11.0f));
    g.drawFittedText (text, juce::Rectangle<int> (17, 5, width - 25, height - 10), juce::Justification::centredLeft, 4);
}
} // namespace drumz
