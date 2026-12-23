#pragma once

#include "Params.h"
#include "Theme.h"

#include <array>
#include <atomic>
#include <functional>
#include <vector>

namespace drumz
{
/** Recent live output samples, written by the audio thread and read by the scope. */
struct ScopeData
{
    static constexpr int kSize = 2048;

    ScopeData();

    void push (float sample) noexcept;
    void readLatest (float* destination, int numSamples) const noexcept;

    std::array<std::atomic<float>, kSize> samples;
    std::atomic<int> writeIndex { 0 };
};

/** A rotary parameter control with a name, value readout and tooltip. */
class KnobComponent : public juce::Component, public juce::SettableTooltipClient
{
public:
    KnobComponent (ParameterStore& storeToUse, ParamId paramId, juce::Colour accentColour,
                   std::function<void()> onEditedCallback, std::function<void()> onGestureStartCallback);

    void refreshFromStore();
    ParamId getParamId() const noexcept { return id; }

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int preferredHeight = 90;

private:
    ParameterStore& store;
    ParamId id;
    juce::Slider slider;
    std::function<void()> onEdited;
    std::function<void()> onGestureStart;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KnobComponent)
};

/** A compact horizontal parameter slider with its label and value on one line. */
class LinearParamComponent : public juce::Component, public juce::SettableTooltipClient
{
public:
    LinearParamComponent (ParameterStore& storeToUse, ParamId paramId, juce::Colour accentColour,
                          std::function<void()> onEditedCallback, std::function<void()> onGestureStartCallback);

    void refreshFromStore();
    ParamId getParamId() const noexcept { return id; }

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int preferredHeight = 27;

private:
    ParameterStore& store;
    ParamId id;
    juce::Slider slider;
    std::function<void()> onEdited;
    std::function<void()> onGestureStart;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LinearParamComponent)
};

/** A row of mutually exclusive pill buttons. */
class SegmentedControl : public juce::Component, public juce::SettableTooltipClient
{
public:
    SegmentedControl (juce::StringArray optionsToUse, int initialIndex, juce::Colour accentColour,
                      std::function<void (int)> onChangeCallback);

    void setSelectedIndex (int newIndex, bool sendNotification);
    int getSelectedIndex() const noexcept { return selected; }
    int getPreferredWidth() const;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    static constexpr int preferredHeight = 26;

private:
    int indexAt (float x) const noexcept;

    juce::StringArray options;
    int selected = 0;
    int hover = -1;
    juce::Colour accent;
    std::function<void (int)> onChange;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SegmentedControl)
};

/** Label + animated-looking pill switch. */
class ToggleSwitch : public juce::Component, public juce::SettableTooltipClient
{
public:
    ToggleSwitch (juce::String labelText, bool initialState, juce::Colour accentColour,
                  std::function<void (bool)> onChangeCallback);

    bool getToggleState() const noexcept { return on; }
    void setToggleState (bool newState, bool sendNotification);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    static constexpr int preferredHeight = 26;

private:
    juce::String label;
    bool on = false;
    juce::Colour accent;
    std::function<void (bool)> onChange;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ToggleSwitch)
};

/** Small vector-drawn transport / navigation button. */
class IconButton : public juce::Component, public juce::SettableTooltipClient
{
public:
    enum class Icon
    {
        play,
        pause,
        stop,
        previous,
        next
    };

    enum class Style
    {
        filled,
        outline,
        ghost
    };

    IconButton (Icon initialIcon, Style buttonStyle, juce::Colour accentColour, std::function<void()> onClickCallback);

    void setIcon (Icon newIcon);
    Icon getIcon() const noexcept { return icon; }

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    Icon icon;
    Style style;
    juce::Colour accent;
    bool pressed = false;
    bool hover = false;
    std::function<void()> onClick;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (IconButton)
};

/** 16-step audition strip. Click to toggle steps. */
class StepGrid : public juce::Component, public juce::SettableTooltipClient
{
public:
    StepGrid (uint16_t initialMask, juce::Colour stepColour, juce::Colour playheadColour,
              std::function<void (uint16_t)> onMaskChangedCallback);

    void setPlayhead (int newStep);
    uint16_t getMask() const noexcept { return mask; }

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    int indexAt (juce::Point<int> position) const noexcept;
    juce::Rectangle<float> cellBounds (int index) const noexcept;

    uint16_t mask = 0;
    int playhead = -1;
    int hover = -1;
    juce::Colour stepColour;
    juce::Colour playheadColour;
    std::function<void (uint16_t)> onMaskChanged;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StepGrid)
};

/** Draws the latest output waveform from ScopeData. */
class ScopeComponent : public juce::Component
{
public:
    ScopeComponent (ScopeData& dataToShow, juce::Colour accentColour);

    void setAudioAvailable (bool available);
    void paint (juce::Graphics&) override;

private:
    ScopeData& data;
    juce::Colour accent;
    bool audioAvailable = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScopeComponent)
};

/** A generic, non-parameter slider used for tempo, monitor level and export length. */
class OptionSlider : public juce::Component, public juce::SettableTooltipClient
{
public:
    OptionSlider (juce::String labelText, double minimum, double maximum, bool logarithmic, double initialValue,
                  juce::String suffixText, juce::Colour accentColour, int decimalsToUse,
                  std::function<void (double)> onChangeCallback);

    double getValue() const noexcept;
    void setValue (double newValue, bool sendNotification);

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int preferredHeight = 28;

private:
    double toNormalised (double value) const noexcept;
    double fromNormalised (double value) const noexcept;
    juce::String formatValue (double value) const;

    juce::String label;
    double minValue = 0.0;
    double maxValue = 1.0;
    bool logScale = false;
    int decimals = 0;
    juce::String suffix;
    juce::Colour accent;
    juce::Slider slider;
    std::function<void (double)> onChange;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OptionSlider)
};
} // namespace drumz
