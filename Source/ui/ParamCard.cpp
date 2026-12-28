#include "ParamCard.h"
#include "Theme.h"

#include <cmath>

namespace drumz
{
ParamCard::ParamCard (juce::String cardTitle, juce::Colour accentColour, ParamSection sectionToUse,
                      ParameterStore& storeToUse, ParamEditCallbacks callbacks, std::vector<ParamId> knobIds,
                      std::vector<ParamId> sliderIds, std::optional<HeaderSelectorSpec> headerSelector,
                      bool placeSelectorBelowHeader)
    : title (std::move (cardTitle)), accent (accentColour), section (sectionToUse), store (storeToUse),
      editCallbacks (std::move (callbacks)), wideSelector (placeSelectorBelowHeader)
{
    for (auto id : knobIds)
    {
        auto knob = std::make_unique<KnobComponent> (store, id, accent, editCallbacks.onEdited,
                                                     editCallbacks.onGestureStart);
        addAndMakeVisible (*knob);
        knobs.push_back (std::move (knob));
    }

    for (auto id : sliderIds)
    {
        auto slider = std::make_unique<LinearParamComponent> (store, id, accent, editCallbacks.onEdited,
                                                              editCallbacks.onGestureStart);
        addAndMakeVisible (*slider);
        sliders.push_back (std::move (slider));
    }

    if (headerSelector.has_value())
    {
        headerParam = headerSelector->id;
        const auto& spec = specFor (headerParam);
        const auto initial = static_cast<int> (std::round (store.get (headerParam)));

        headerControl = std::make_unique<SegmentedControl> (headerSelector->labels, initial, accent,
                                                             [this] (int newIndex)
                                                             {
                                                                 if (editCallbacks.onGestureStart)
                                                                     editCallbacks.onGestureStart();

                                                                 store.set (headerParam, static_cast<float> (newIndex));
                                                                 if (editCallbacks.onEdited)
                                                                     editCallbacks.onEdited();
                                                             });
        headerControl->setTooltip (spec.description);
        addAndMakeVisible (*headerControl);
    }

    auto configureSectionButton = [this] (juce::TextButton& button, const juce::String& text, const juce::String& tip)
    {
        button.setButtonText (text);
        button.setTooltip (tip);
        button.setColour (juce::TextButton::buttonColourId, theme::panelDeep);
        button.setColour (juce::TextButton::buttonOnColourId, theme::panelHigh);
        button.setColour (juce::TextButton::textColourOffId, accent.brighter (0.08f));
        button.setColour (juce::TextButton::textColourOnId, theme::ink);
        button.setWantsKeyboardFocus (false);
        addAndMakeVisible (button);
    };

    configureSectionButton (randomButton, "RAND", "Randomize " + title + " only.");
    configureSectionButton (mutateButton, "MUTATE", "Mutate " + title + " only.");

    randomButton.onClick = [this]
    {
        if (editCallbacks.onRandomizeSection)
            editCallbacks.onRandomizeSection (section);
    };

    mutateButton.onClick = [this]
    {
        if (editCallbacks.onMutateSection)
            editCallbacks.onMutateSection (section);
    };
}

int ParamCard::getPreferredHeight() const noexcept
{
    const auto rows = static_cast<int> ((knobs.size() + static_cast<size_t> (kColumns) - 1) / kColumns);
    return kContentTop + (wideSelector ? kSelectorRowExtra : 0) + rows * kKnobHeight
           + static_cast<int> (sliders.size()) * kSliderHeight + kBottomPadding;
}

void ParamCard::refreshFromStore()
{
    for (auto& knob : knobs)
        knob->refreshFromStore();
    for (auto& slider : sliders)
        slider->refreshFromStore();

    if (headerControl != nullptr)
        headerControl->setSelectedIndex (static_cast<int> (std::round (store.get (headerParam))), false);
}

void ParamCard::paint (juce::Graphics& g)
{
    theme::drawPanel (g, getLocalBounds());

    const auto selectorWidth = (headerControl != nullptr && ! wideSelector) ? headerControl->getWidth() + 8 : 0;
    const auto actionWidth = kActionAreaWidth + 6;
    const auto titleWidth = juce::jmax (40, getWidth() - kPadding * 2 - selectorWidth - actionWidth);

    auto titleArea = juce::Rectangle<int> (kPadding, kHeaderTop, titleWidth, kHeaderHeight);
    g.setColour (accent);
    g.fillRoundedRectangle (static_cast<float> (titleArea.getX() + 1), static_cast<float> (titleArea.getCentreY() - 7),
                            3.0f, 14.0f, 1.5f);

    g.setColour (theme::text);
    g.setFont (theme::uiFont (10.8f, true));
    g.drawFittedText (title, titleArea.withTrimmedLeft (10), juce::Justification::centredLeft, 1, 0.75f);
}

void ParamCard::resized()
{
    const auto width = getWidth();
    const auto innerWidth = width - kPadding * 2;

    const auto actionsX = width - kPadding - kActionAreaWidth;
    const auto actionY = kHeaderTop + (kHeaderHeight - kActionButtonHeight) / 2;
    randomButton.setBounds (actionsX, actionY, kActionButtonWidth, kActionButtonHeight);
    mutateButton.setBounds (actionsX + kActionButtonWidth + kActionGap, actionY, kActionButtonWidth,
                            kActionButtonHeight);

    const auto contentTop = kContentTop + (wideSelector ? kSelectorRowExtra : 0);

    if (headerControl != nullptr)
    {
        if (wideSelector)
        {
            headerControl->setBounds (kPadding, kContentTop, innerWidth, 26);
        }
        else
        {
            const auto preferred = headerControl->getPreferredWidth();
            const auto titleWidth = static_cast<int> (std::ceil (theme::uiFont (10.8f, true).getStringWidthFloat (title)))
                                    + 28;
            const auto available = juce::jmax (40, innerWidth - titleWidth - kActionAreaWidth - 14);
            const auto selectorWidth = juce::jmin (preferred, available);
            const auto selectorX = actionsX - 6 - selectorWidth;
            headerControl->setBounds (selectorX, kHeaderTop + (kHeaderHeight - 26) / 2, selectorWidth, 26);
        }
    }

    const auto columnWidth = static_cast<float> (innerWidth) / static_cast<float> (kColumns);
    int index = 0;
    for (auto& knob : knobs)
    {
        const auto column = index % kColumns;
        const auto row = index / kColumns;
        knob->setBounds (kPadding + static_cast<int> (std::round (columnWidth * static_cast<float> (column))),
                         contentTop + row * kKnobHeight, static_cast<int> (std::round (columnWidth)), kKnobHeight);
        ++index;
    }

    const auto rows = static_cast<int> ((knobs.size() + static_cast<size_t> (kColumns) - 1) / kColumns);
    int y = contentTop + rows * kKnobHeight;
    for (auto& slider : sliders)
    {
        slider->setBounds (kPadding, y, innerWidth, kSliderHeight);
        y += kSliderHeight;
    }
}
} // namespace drumz
