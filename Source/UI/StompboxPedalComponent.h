#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Effects/EffectBase.h"
#include <vector>

namespace mcamp
{

class StompboxPedalComponent : public juce::Component
{
public:
    StompboxPedalComponent(EffectBase& effectIn,
                           int indexIn,
                           int totalCountIn,
                           bool isSelectedIn,
                           std::function<void()> onChangedIn,
                           std::function<void(int)> onSelectIn,
                           std::function<void(int, int)> onMoveIn,
                           std::function<void(int)> onRemoveIn);

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;

private:
    static juce::Colour getPedalColour(EffectType type);

    EffectBase& effect;
    int index = 0;
    int totalCount = 0;
    bool isSelected = false;

    std::function<void()> onChanged;
    std::function<void(int)> onSelect;
    std::function<void(int, int)> onMove;
    std::function<void(int)> onRemove;

    struct MiniKnob
    {
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::Label> valueLabel;
    };
    std::vector<MiniKnob> knobs;

    juce::TextButton footswitchBtn;
    juce::TextButton leftBtn { "<" };
    juce::TextButton rightBtn { ">" };
    juce::TextButton removeBtn { "X" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(StompboxPedalComponent)
};

} // namespace mcamp
