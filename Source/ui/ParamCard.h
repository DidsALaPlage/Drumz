#pragma once

#include "Widgets.h"

#include <memory>
#include <optional>
#include <vector>

namespace drumz
{
struct ParamEditCallbacks
{
    std::function<void()> onEdited;
    std::function<void()> onGestureStart;
    std::function<void (ParamSection)> onRandomizeSection;
    std::function<void (ParamSection)> onMutateSection;
};

struct HeaderSelectorSpec
{
    ParamId id = ParamId::Count;
    juce::StringArray labels;
};

class ParamCard : public juce::Component
{
public:
    ParamCard (juce::String cardTitle, juce::Colour accentColour, ParamSection sectionToUse,
               ParameterStore& storeToUse, ParamEditCallbacks callbacks, std::vector<ParamId> knobIds,
               std::vector<ParamId> sliderIds, std::optional<HeaderSelectorSpec> headerSelector = std::nullopt,
               bool placeSelectorBelowHeader = false);

    void refreshFromStore();
    int getPreferredHeight() const noexcept;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    static constexpr int kPadding = 10;
    static constexpr int kHeaderHeight = 34;
    static constexpr int kHeaderTop = 6;
    static constexpr int kContentTop = 46;
    static constexpr int kSelectorRowExtra = 32;
    static constexpr int kColumns = 4;
    static constexpr int kKnobHeight = KnobComponent::preferredHeight;
    static constexpr int kSliderHeight = LinearParamComponent::preferredHeight;
    static constexpr int kBottomPadding = 8;
    static constexpr int kActionButtonWidth = 40;
    static constexpr int kActionButtonHeight = 24;
    static constexpr int kActionGap = 4;
    static constexpr int kActionAreaWidth = kActionButtonWidth * 2 + kActionGap;

    juce::String title;
    juce::Colour accent;
    ParamSection section;
    ParameterStore& store;
    ParamEditCallbacks editCallbacks;
    std::vector<std::unique_ptr<KnobComponent>> knobs;
    std::vector<std::unique_ptr<LinearParamComponent>> sliders;
    std::unique_ptr<SegmentedControl> headerControl;
    ParamId headerParam = ParamId::Count;
    bool wideSelector = false;
    juce::TextButton randomButton;
    juce::TextButton mutateButton;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ParamCard)
};
} // namespace drumz
