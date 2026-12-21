#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace mcamp
{

namespace Theme
{
    inline const juce::Colour bgDarkest      { 0xFF0E1013 };
    inline const juce::Colour bgBase         { 0xFF14171C };
    inline const juce::Colour bgPanel        { 0xFF1B1F26 };
    inline const juce::Colour bgPanelRaised  { 0xFF232832 };
    inline const juce::Colour borderSubtle   { 0xFF2D3340 };
    inline const juce::Colour borderStrong   { 0xFF3E4656 };

    inline const juce::Colour accentOrange   { 0xFFFF6B1A };
    inline const juce::Colour accentHover    { 0xFFFF853D };
    inline const juce::Colour accentDim      { 0xFF8A380B };

    inline const juce::Colour textPrimary    { 0xFFF2F4F8 };
    inline const juce::Colour textSecondary  { 0xFF9AA3B2 };
    inline const juce::Colour textMuted      { 0xFF636B7A };

    inline const juce::Colour meterGreen     { 0xFF2ECC71 };
    inline const juce::Colour meterYellow    { 0xFFF1C40F };
    inline const juce::Colour meterRed       { 0xFFE74C3C };
}

class LookAndFeel_McAmp : public juce::LookAndFeel_V4
{
public:
    LookAndFeel_McAmp();

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPosProportional, float rotaryStartAngle,
                          float rotaryEndAngle, juce::Slider& slider) override;

    void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float minSliderPos, float maxSliderPos,
                          juce::Slider::SliderStyle style, juce::Slider& slider) override;

    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override;

    void drawComboBox(juce::Graphics& g, int width, int height, bool isButtonDown,
                      int buttonX, int buttonY, int buttonW, int buttonH,
                      juce::ComboBox& box) override;

    static void drawMcAmpLogo(juce::Graphics& g, juce::Rectangle<float> bounds);
};

} // namespace mcamp
