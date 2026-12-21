#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace mcamp
{

class LevelMeterComponent : public juce::Component
{
public:
    LevelMeterComponent() = default;

    void setLevels(float leftNorm, float rightNorm, bool clipping);
    void setTitle(const juce::String& newTitle);

    void paint(juce::Graphics& g) override;

private:
    float levelL = 0.0f;
    float levelR = 0.0f;
    bool isClipping = false;
    juce::String title;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LevelMeterComponent)
};

} // namespace mcamp
