#include "Widgets.h"

#include <cmath>

namespace drumz
{
namespace
{
constexpr float kArcStart = juce::MathConstants<float>::pi * 1.2f;
constexpr float kArcEnd = juce::MathConstants<float>::pi * 2.8f;

juce::String valueLabelFor (ParamId id, float actual)
{
    return formatParamValue (id, actual);
}
} // namespace

// =============================================================================
// ScopeData
// =============================================================================
ScopeData::ScopeData()
{
    for (auto& sample : samples)
        sample.store (0.0f, std::memory_order_relaxed);
}

void ScopeData::push (float sample) noexcept
{
    const auto index = writeIndex.fetch_add (1, std::memory_order_relaxed);
    samples[static_cast<size_t> (index & (kSize - 1))].store (sample, std::memory_order_relaxed);
}

void ScopeData::readLatest (float* destination, int numSamples) const noexcept
{
    const auto available = juce::jlimit (0, kSize, numSamples);
    const auto current = writeIndex.load (std::memory_order_relaxed);

    for (int i = 0; i < available; ++i)
    {
        const auto position = current - available + i;
        destination[i] = samples[static_cast<size_t> (position & (kSize - 1))].load (std::memory_order_relaxed);
    }
}

// =============================================================================
// KnobComponent
// =============================================================================
KnobComponent::KnobComponent (ParameterStore& storeToUse, ParamId paramId, juce::Colour accentColour,
                              std::function<void()> onEditedCallback, std::function<void()> onGestureStartCallback)
    : store (storeToUse), id (paramId), onEdited (std::move (onEditedCallback)),
      onGestureStart (std::move (onGestureStartCallback))
{
    const auto& spec = specFor (id);

    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setRange (0.0, 1.0, 0.0);
    slider.setRotaryParameters (kArcStart, kArcEnd, true);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accentColour);
    slider.setColour (juce::Slider::rotarySliderOutlineColourId, theme::line);
    slider.setColour (juce::Slider::backgroundColourId, theme::line);
    slider.setColour (juce::Slider::trackColourId, accentColour);
    slider.setColour (juce::Slider::thumbColourId, theme::text);
    slider.setDoubleClickReturnValue (true, toNormalized (spec, spec.defaultValue));
    slider.setValue (toNormalized (spec, store.get (id)), juce::dontSendNotification);
    slider.setTooltip (spec.description);
    slider.setName (spec.name);

    slider.onValueChange = [this]
    {
        const auto actual = fromNormalized (specFor (id), static_cast<float> (slider.getValue()));
        store.set (id, actual);
        repaint();
        if (onEdited)
            onEdited();
    };

    slider.onDragStart = [this]
    {
        if (onGestureStart)
            onGestureStart();
    };

    addAndMakeVisible (slider);
    setTooltip (spec.description);
    setInterceptsMouseClicks (true, true);
}

void KnobComponent::refreshFromStore()
{
    const auto& spec = specFor (id);
    slider.setValue (toNormalized (spec, store.get (id)), juce::dontSendNotification);
    repaint();
}

void KnobComponent::resized()
{
    const auto width = getWidth();
    const auto diameter = juce::jmin (54, juce::jmax (36, width - 8));
    slider.setBounds ((width - diameter) / 2, 15, diameter, diameter);
}

void KnobComponent::paint (juce::Graphics& g)
{
    const auto& spec = specFor (id);
    const auto width = getWidth();
    const auto current = store.get (id);

    g.setColour (theme::muted);
    g.setFont (theme::uiFont (8.9f, true));
    g.drawFittedText (spec.name, juce::Rectangle<int> (0, 0, width, 13), juce::Justification::centred, 1, 0.7f);

    g.setColour (theme::text);
    g.setFont (theme::monoFont (9.8f, false));
    g.drawFittedText (valueLabelFor (id, current), juce::Rectangle<int> (0, 71, width, 15),
                      juce::Justification::centred, 1, 0.65f);
}

// =============================================================================
// LinearParamComponent
// =============================================================================
LinearParamComponent::LinearParamComponent (ParameterStore& storeToUse, ParamId paramId, juce::Colour accentColour,
                                            std::function<void()> onEditedCallback,
                                            std::function<void()> onGestureStartCallback)
    : store (storeToUse), id (paramId), onEdited (std::move (onEditedCallback)),
      onGestureStart (std::move (onGestureStartCallback))
{
    const auto& spec = specFor (id);

    slider.setSliderStyle (juce::Slider::LinearHorizontal);
    slider.setRange (0.0, 1.0, 0.0);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setColour (juce::Slider::backgroundColourId, theme::line.brighter (0.16f));
    slider.setColour (juce::Slider::trackColourId, accentColour);
    slider.setColour (juce::Slider::thumbColourId, theme::text);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accentColour);
    slider.setDoubleClickReturnValue (true, toNormalized (spec, spec.defaultValue));
    slider.setValue (toNormalized (spec, store.get (id)), juce::dontSendNotification);
    slider.setTooltip (spec.description);
    slider.setName (spec.name);

    slider.onValueChange = [this]
    {
        store.set (id, fromNormalized (specFor (id), static_cast<float> (slider.getValue())));
        repaint();
        if (onEdited)
            onEdited();
    };

    slider.onDragStart = [this]
    {
        if (onGestureStart)
            onGestureStart();
    };

    addAndMakeVisible (slider);
    setTooltip (spec.description);
}

void LinearParamComponent::refreshFromStore()
{
    const auto& spec = specFor (id);
    slider.setValue (toNormalized (spec, store.get (id)), juce::dontSendNotification);
    repaint();
}

void LinearParamComponent::resized()
{
    const auto width = getWidth();
    const auto labelWidth = 96;
    const auto valueWidth = 64;
    slider.setBounds (labelWidth + 2, 0, juce::jmax (20, width - labelWidth - valueWidth - 6), getHeight());
}

void LinearParamComponent::paint (juce::Graphics& g)
{
    const auto& spec = specFor (id);
    const auto width = getWidth();

    g.setColour (theme::muted);
    g.setFont (theme::uiFont (9.0f, true));
    g.drawFittedText (spec.name, juce::Rectangle<int> (0, 0, 96, getHeight()),
                      juce::Justification::centredLeft, 1, 0.75f);

    g.setColour (theme::text);
    g.setFont (theme::monoFont (9.8f, false));
    g.drawFittedText (valueLabelFor (id, store.get (id)), juce::Rectangle<int> (width - 64, 0, 64, getHeight()),
                      juce::Justification::centredRight, 1, 0.75f);
}

// =============================================================================
// SegmentedControl
// =============================================================================
SegmentedControl::SegmentedControl (juce::StringArray optionsToUse, int initialIndex, juce::Colour accentColour,
                                    std::function<void (int)> onChangeCallback)
    : options (std::move (optionsToUse)),
      selected (juce::jlimit (0, juce::jmax (0, static_cast<int> (options.size()) - 1), initialIndex)),
      accent (accentColour), onChange (std::move (onChangeCallback))
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setRepaintsOnMouseActivity (true);
}

void SegmentedControl::setSelectedIndex (int newIndex, bool sendNotification)
{
    const auto clamped = juce::jlimit (0, juce::jmax (0, options.size() - 1), newIndex);
    if (clamped == selected)
        return;

    selected = clamped;
    repaint();

    if (sendNotification && onChange)
        onChange (selected);
}

int SegmentedControl::getPreferredWidth() const
{
    const auto font = theme::uiFont (8.8f, true);
    float widest = 34.0f;

    for (const auto& option : options)
        widest = juce::jmax (widest, font.getStringWidthFloat (option) + 12.0f);

    return static_cast<int> (std::ceil (widest)) * options.size() + 4;
}

int SegmentedControl::indexAt (float x) const noexcept
{
    if (options.isEmpty())
        return -1;

    const auto inner = static_cast<float> (getWidth()) - 4.0f;
    const auto slot = inner / static_cast<float> (options.size());
    const auto index = static_cast<int> ((x - 2.0f) / slot);
    return juce::jlimit (0, options.size() - 1, index);
}

void SegmentedControl::paint (juce::Graphics& g)
{
    if (options.isEmpty())
        return;

    const auto bounds = getLocalBounds().toFloat();
    g.setColour (theme::panelDeep);
    g.fillRoundedRectangle (bounds, 7.0f);
    g.setColour (theme::lineSoft);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 7.0f, 1.0f);

    const auto inner = bounds.reduced (2.0f);
    const auto slot = inner.getWidth() / static_cast<float> (options.size());

    for (int i = 0; i < options.size(); ++i)
    {
        auto slotBounds = juce::Rectangle<float> (inner.getX() + slot * static_cast<float> (i), inner.getY(), slot,
                                                  inner.getHeight());
        const auto padding = slot > 30.0f ? 1.5f : 0.8f;
        auto pill = slotBounds.reduced (padding, 1.0f);

        if (i == selected)
        {
            g.setColour (accent);
            g.fillRoundedRectangle (pill, 5.0f);
        }
        else if (i == hover)
        {
            g.setColour (theme::text.withAlpha (0.06f));
            g.fillRoundedRectangle (pill, 5.0f);
        }

        g.setColour (i == selected ? theme::ink : (i == hover ? theme::text : theme::muted));
        g.setFont (theme::uiFont (8.8f, true));
        g.drawFittedText (options[i], slotBounds.toNearestInt().reduced (1, 0), juce::Justification::centred, 1, 0.62f);
    }
}

void SegmentedControl::mouseDown (const juce::MouseEvent& event)
{
    const auto index = indexAt (static_cast<float> (event.x));
    if (index >= 0 && index != selected)
        setSelectedIndex (index, true);
}

void SegmentedControl::mouseMove (const juce::MouseEvent& event)
{
    const auto index = indexAt (static_cast<float> (event.x));
    if (index != hover)
    {
        hover = index;
        repaint();
    }
}

void SegmentedControl::mouseExit (const juce::MouseEvent&)
{
    if (hover != -1)
    {
        hover = -1;
        repaint();
    }
}

// =============================================================================
// ToggleSwitch
// =============================================================================
ToggleSwitch::ToggleSwitch (juce::String labelText, bool initialState, juce::Colour accentColour,
                            std::function<void (bool)> onChangeCallback)
    : label (std::move (labelText)), on (initialState), accent (accentColour), onChange (std::move (onChangeCallback))
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setRepaintsOnMouseActivity (true);
}

void ToggleSwitch::setToggleState (bool newState, bool sendNotification)
{
    if (on == newState)
        return;

    on = newState;
    repaint();

    if (sendNotification && onChange)
        onChange (on);
}

void ToggleSwitch::paint (juce::Graphics& g)
{
    const auto height = static_cast<float> (getHeight());
    const auto switchWidth = 34.0f;
    const auto switchHeight = 18.0f;
    auto track = juce::Rectangle<float> (static_cast<float> (getWidth()) - switchWidth - 1.0f,
                                         (height - switchHeight) * 0.5f, switchWidth, switchHeight);

    g.setColour (on ? theme::text : (isMouseOver() ? theme::text.withAlpha (0.85f) : theme::muted));
    g.setFont (theme::uiFont (9.2f, true));
    g.drawFittedText (label, juce::Rectangle<int> (0, 0, juce::jmax (0, static_cast<int> (track.getX()) - 8),
                                                   getHeight()),
                      juce::Justification::centredLeft, 1, 0.7f);

    g.setColour (on ? accent.withAlpha (0.20f) : juce::Colours::transparentBlack);
    g.fillRoundedRectangle (track.expanded (3.0f, 2.0f), 11.0f);

    g.setColour (on ? accent : theme::panelDeep);
    g.fillRoundedRectangle (track, switchHeight * 0.5f);
    g.setColour (on ? accent.brighter (0.25f) : theme::line);
    g.drawRoundedRectangle (track.reduced (0.5f), switchHeight * 0.5f, 1.0f);

    const auto knobDiameter = 14.0f;
    const auto knobX = on ? track.getRight() - knobDiameter - 2.0f : track.getX() + 2.0f;
    const auto knobBounds = juce::Rectangle<float> (knobX, track.getY() + 2.0f, knobDiameter, knobDiameter);
    g.setColour (on ? theme::ink : theme::muted);
    g.fillEllipse (knobBounds);
}

void ToggleSwitch::mouseDown (const juce::MouseEvent&)
{
    setToggleState (! on, true);
}

void ToggleSwitch::mouseEnter (const juce::MouseEvent&)
{
    repaint();
}

void ToggleSwitch::mouseExit (const juce::MouseEvent&)
{
    repaint();
}

// =============================================================================
// IconButton
// =============================================================================
IconButton::IconButton (Icon initialIcon, Style buttonStyle, juce::Colour accentColour,
                        std::function<void()> onClickCallback)
    : icon (initialIcon), style (buttonStyle), accent (accentColour), onClick (std::move (onClickCallback))
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setRepaintsOnMouseActivity (true);
}

void IconButton::setIcon (Icon newIcon)
{
    if (icon != newIcon)
    {
        icon = newIcon;
        repaint();
    }
}

void IconButton::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto diameter = juce::jmin (bounds.getWidth(), bounds.getHeight()) - 2.0f;
    const auto circle = juce::Rectangle<float> (bounds.getCentreX() - diameter * 0.5f,
                                                bounds.getCentreY() - diameter * 0.5f, diameter, diameter);
    const auto active = hover || pressed;

    if (style == Style::filled)
    {
        g.setColour (accent.withAlpha (active ? 0.26f : 0.13f));
        g.fillEllipse (circle.expanded (active ? 4.0f : 2.5f));

        g.setColour (pressed ? accent.darker (0.18f) : (hover ? accent.brighter (0.08f) : accent));
        g.fillEllipse (circle);
    }
    else if (style == Style::outline)
    {
        g.setColour (theme::panelHigh);
        g.fillEllipse (circle);
        g.setColour (hover ? accent.withAlpha (0.65f) : theme::line.brighter (0.10f));
        g.drawEllipse (circle.reduced (0.5f), 1.0f);
    }
    else
    {
        if (active)
        {
            g.setColour (theme::text.withAlpha (0.07f));
            g.fillEllipse (circle);
        }
    }

    const auto iconColour = style == Style::filled ? theme::ink : (active ? theme::text : theme::muted);
    const auto centre = circle.getCentre();
    const auto size = diameter * (style == Style::filled ? 0.36f : 0.34f);

    g.setColour (iconColour);

    switch (icon)
    {
        case Icon::play:
        {
            juce::Path triangle;
            triangle.addTriangle (centre.x - size * 0.36f, centre.y - size * 0.62f,
                                  centre.x + size * 0.62f, centre.y,
                                  centre.x - size * 0.36f, centre.y + size * 0.62f);
            g.fillPath (triangle);
            break;
        }
        case Icon::pause:
        {
            const auto barW = size * 0.28f;
            const auto barH = size * 1.10f;
            g.fillRoundedRectangle (centre.x - barW - size * 0.12f, centre.y - barH * 0.5f, barW, barH, 2.0f);
            g.fillRoundedRectangle (centre.x + size * 0.12f, centre.y - barH * 0.5f, barW, barH, 2.0f);
            break;
        }
        case Icon::stop:
        {
            const auto side = size * 0.86f;
            g.fillRoundedRectangle (centre.x - side * 0.5f, centre.y - side * 0.5f, side, side, 3.0f);
            break;
        }
        case Icon::previous:
        case Icon::next:
        {
            const auto direction = icon == Icon::next ? 1.0f : -1.0f;
            juce::Path triangle;
            triangle.addTriangle (centre.x - direction * size * 0.34f, centre.y - size * 0.58f,
                                  centre.x + direction * size * 0.42f, centre.y,
                                  centre.x - direction * size * 0.34f, centre.y + size * 0.58f);
            g.fillPath (triangle);
            break;
        }
    }
}

void IconButton::mouseDown (const juce::MouseEvent& event)
{
    if (event.mods.isLeftButtonDown())
    {
        pressed = true;
        repaint();
    }
}

void IconButton::mouseUp (const juce::MouseEvent& event)
{
    const auto wasPressed = pressed;
    pressed = false;
    repaint();

    if (wasPressed && event.mouseWasClicked() && getLocalBounds().contains (event.getPosition()) && onClick)
        onClick();
}

void IconButton::mouseEnter (const juce::MouseEvent&)
{
    hover = true;
    repaint();
}

void IconButton::mouseExit (const juce::MouseEvent&)
{
    hover = false;
    repaint();
}

// =============================================================================
// StepGrid
// =============================================================================
StepGrid::StepGrid (uint16_t initialMask, juce::Colour stepColour, juce::Colour playheadColour,
                    std::function<void (uint16_t)> onMaskChangedCallback)
    : mask (initialMask), stepColour (stepColour), playheadColour (playheadColour),
      onMaskChanged (std::move (onMaskChangedCallback))
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setTooltip ("Click steps to build an audition pattern. Space starts and stops playback.");
}

void StepGrid::setPlayhead (int newStep)
{
    newStep = newStep < 0 ? -1 : newStep % 16;
    if (newStep != playhead)
    {
        playhead = newStep;
        repaint();
    }
}

juce::Rectangle<float> StepGrid::cellBounds (int index) const noexcept
{
    const auto width = static_cast<float> (getWidth());
    const auto height = static_cast<float> (getHeight());
    const auto gap = 4.0f;
    const auto groupGap = 9.0f;
    const auto sidePadding = 3.0f;
    const auto cellHeight = juce::jlimit (12.0f, 27.0f, height - 20.0f);
    const auto available = width - sidePadding * 2.0f - gap * 15.0f - groupGap * 3.0f;
    const auto cellWidth = juce::jmax (8.0f, available / 16.0f);
    const auto x = sidePadding + static_cast<float> (index) * (cellWidth + gap)
                   + static_cast<float> (index / 4) * groupGap;
    return { x, 5.0f, cellWidth, cellHeight };
}

int StepGrid::indexAt (juce::Point<int> position) const noexcept
{
    for (int i = 0; i < 16; ++i)
        if (cellBounds (i).contains (position.toFloat()))
            return i;
    return -1;
}

void StepGrid::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour (theme::panelDeep);
    g.fillRoundedRectangle (bounds.reduced (0.0f, 1.0f), 8.0f);
    g.setColour (theme::lineSoft);
    g.drawRoundedRectangle (bounds.reduced (0.5f, 1.5f), 8.0f, 1.0f);

    const auto numberFont = theme::uiFont (7.4f, true);

    for (int i = 0; i < 16; ++i)
    {
        const auto cell = cellBounds (i);
        const auto active = ((mask >> i) & 0x1u) != 0u;
        const auto isPlayhead = i == playhead;
        const auto isHover = i == hover;

        if (isPlayhead)
        {
            g.setColour (playheadColour.withAlpha (active ? 0.22f : 0.10f));
            g.fillRoundedRectangle (cell.expanded (2.4f), 6.5f);
        }

        if (active)
        {
            g.setColour (stepColour);
            g.fillRoundedRectangle (cell, 4.5f);
            g.setColour (juce::Colours::white.withAlpha (0.18f));
            g.drawRoundedRectangle (cell.reduced (1.0f), 3.5f, 1.0f);
        }
        else
        {
            g.setColour (isHover ? theme::panelHigh.brighter (0.10f) : theme::panelHigh);
            g.fillRoundedRectangle (cell, 4.5f);
            g.setColour (isPlayhead ? playheadColour : theme::line);
            g.drawRoundedRectangle (cell.reduced (0.5f), 4.5f, isPlayhead ? 1.5f : 1.0f);
        }

        if (isPlayhead)
        {
            g.setColour (playheadColour);
            g.drawRoundedRectangle (cell.expanded (0.7f), 5.2f, 1.5f);
        }

        g.setColour (isPlayhead ? playheadColour : (active ? stepColour : theme::dim));
        g.setFont (numberFont);
        g.drawFittedText (juce::String (i + 1), juce::Rectangle<int> (static_cast<int> (cell.getX()) - 1,
                                                                     static_cast<int> (cell.getBottom()) + 1,
                                                                     static_cast<int> (cell.getWidth()) + 2, 11),
                          juce::Justification::centred, 1);
    }
}

void StepGrid::mouseDown (const juce::MouseEvent& event)
{
    const auto index = indexAt (event.getPosition());
    if (index < 0)
        return;

    mask ^= static_cast<uint16_t> (1u << index);
    repaint();

    if (onMaskChanged)
        onMaskChanged (mask);
}

void StepGrid::mouseMove (const juce::MouseEvent& event)
{
    const auto index = indexAt (event.getPosition());
    if (index != hover)
    {
        hover = index;
        repaint();
    }
}

void StepGrid::mouseExit (const juce::MouseEvent&)
{
    if (hover != -1)
    {
        hover = -1;
        repaint();
    }
}

// =============================================================================
// ScopeComponent
// =============================================================================
ScopeComponent::ScopeComponent (ScopeData& dataToShow, juce::Colour accentColour)
    : data (dataToShow), accent (accentColour)
{
}

void ScopeComponent::setAudioAvailable (bool available)
{
    if (audioAvailable != available)
    {
        audioAvailable = available;
        repaint();
    }
}

void ScopeComponent::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour (theme::panelDeep);
    g.fillRoundedRectangle (bounds, 9.0f);
    g.setColour (theme::lineSoft);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 9.0f, 1.0f);

    const auto graph = bounds.reduced (8.0f, 7.0f);
    const auto centreY = graph.getCentreY();

    g.setColour (theme::lineSoft.withAlpha (0.85f));
    for (int i = 1; i < 4; ++i)
    {
        const auto x = graph.getX() + graph.getWidth() * static_cast<float> (i) / 4.0f;
        g.drawVerticalLine (static_cast<int> (x), graph.getY(), graph.getBottom());
    }
    for (int i = 1; i < 3; ++i)
    {
        const auto y = graph.getY() + graph.getHeight() * static_cast<float> (i) / 3.0f;
        g.drawHorizontalLine (static_cast<int> (y), graph.getX(), graph.getRight());
    }

    g.setColour (theme::line);
    g.drawHorizontalLine (static_cast<int> (centreY), graph.getX(), graph.getRight());

    if (! audioAvailable)
    {
        g.setColour (theme::muted);
        g.setFont (theme::uiFont (10.0f, true));
        g.drawFittedText ("NO AUDIO OUTPUT", graph.toNearestInt(), juce::Justification::centred, 1);
        g.setColour (theme::dim);
        g.setFont (theme::uiFont (8.8f));
        g.drawFittedText ("CHECK WINDOWS SOUND SETTINGS", graph.toNearestInt().withTrimmedTop (18),
                          juce::Justification::centredTop, 1, 0.7f);
        return;
    }

    std::array<float, ScopeData::kSize> samples {};
    data.readLatest (samples.data(), ScopeData::kSize);

    float peak = 0.0f;
    for (const auto sample : samples)
        peak = juce::jmax (peak, std::abs (sample));

    if (peak < 1.0e-5f)
    {
        g.setColour (theme::dim);
        g.setFont (theme::uiFont (9.0f, true));
        g.drawFittedText ("SIGNAL QUIET", graph.toNearestInt(), juce::Justification::centredBottom, 1);
        return;
    }

    int offset = 0;
    for (int i = 120; i < 700; ++i)
    {
        if (samples[static_cast<size_t> (i - 1)] <= 0.0f && samples[static_cast<size_t> (i)] > 0.0f)
        {
            offset = i;
            break;
        }
    }

    const auto visibleSamples = juce::jmin (ScopeData::kSize - offset, 1400);
    const auto maxAmplitude = graph.getHeight() * 0.37f;
    const auto displayGain = maxAmplitude / juce::jmax (0.10f, peak);

    juce::Path wave;
    for (int i = 0; i < visibleSamples; ++i)
    {
        const auto x = graph.getX() + graph.getWidth() * static_cast<float> (i) / static_cast<float> (visibleSamples - 1);
        const auto y = centreY - juce::jlimit (-1.15f, 1.15f, samples[static_cast<size_t> (offset + i)] * displayGain);
        if (i == 0)
            wave.startNewSubPath (x, y);
        else
            wave.lineTo (x, y);
    }

    g.setColour (accent.withAlpha (0.14f));
    g.strokePath (wave, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (accent);
    g.strokePath (wave, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

// =============================================================================
// OptionSlider
// =============================================================================
OptionSlider::OptionSlider (juce::String labelText, double minimum, double maximum, bool logarithmic,
                            double initialValue, juce::String suffixText, juce::Colour accentColour, int decimalsToUse,
                            std::function<void (double)> onChangeCallback)
    : label (std::move (labelText)), minValue (minimum), maxValue (maximum), logScale (logarithmic),
      decimals (decimalsToUse), suffix (std::move (suffixText)), accent (accentColour),
      onChange (std::move (onChangeCallback))
{
    slider.setSliderStyle (juce::Slider::LinearHorizontal);
    slider.setRange (0.0, 1.0, 0.0);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setColour (juce::Slider::backgroundColourId, theme::line.brighter (0.16f));
    slider.setColour (juce::Slider::trackColourId, accent);
    slider.setColour (juce::Slider::thumbColourId, theme::text);
    slider.setValue (toNormalised (initialValue), juce::dontSendNotification);

    slider.onValueChange = [this]
    {
        repaint();
        if (onChange)
            onChange (getValue());
    };

    addAndMakeVisible (slider);
}

double OptionSlider::toNormalised (double value) const noexcept
{
    value = juce::jlimit (minValue, maxValue, value);
    if (logScale && minValue > 0.0)
        return std::log (value / minValue) / std::log (maxValue / minValue);
    return (value - minValue) / (maxValue - minValue);
}

double OptionSlider::fromNormalised (double value) const noexcept
{
    value = juce::jlimit (0.0, 1.0, value);
    if (logScale && minValue > 0.0)
        return minValue * std::pow (maxValue / minValue, value);
    return minValue + (maxValue - minValue) * value;
}

double OptionSlider::getValue() const noexcept
{
    return fromNormalised (slider.getValue());
}

void OptionSlider::setValue (double newValue, bool sendNotification)
{
    const auto normalised = toNormalised (newValue);
    if (! sendNotification)
    {
        slider.setValue (normalised, juce::dontSendNotification);
        repaint();
    }
    else
    {
        slider.setValue (normalised, juce::sendNotificationSync);
    }
}

juce::String OptionSlider::formatValue (double value) const
{
    return juce::String (value, decimals) + suffix;
}

void OptionSlider::resized()
{
    const auto labelFont = theme::uiFont (9.0f, true);
    const auto labelWidth = static_cast<int> (std::ceil (labelFont.getStringWidthFloat (label))) + 12;
    const auto valueWidth = 62;
    slider.setBounds (labelWidth, 0, juce::jmax (20, getWidth() - labelWidth - valueWidth - 4), getHeight());
}

void OptionSlider::paint (juce::Graphics& g)
{
    const auto labelWidth = static_cast<int> (std::ceil (theme::uiFont (9.0f, true).getStringWidthFloat (label))) + 12;

    g.setColour (theme::muted);
    g.setFont (theme::uiFont (9.0f, true));
    g.drawFittedText (label, juce::Rectangle<int> (0, 0, labelWidth, getHeight()), juce::Justification::centredLeft, 1,
                      0.7f);

    g.setColour (theme::text);
    g.setFont (theme::monoFont (9.8f, false));
    g.drawFittedText (formatValue (getValue()), juce::Rectangle<int> (getWidth() - 64, 0, 64, getHeight()),
                      juce::Justification::centredRight, 1, 0.75f);
}
} // namespace drumz
