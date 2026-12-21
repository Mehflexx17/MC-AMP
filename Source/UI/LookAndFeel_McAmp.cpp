#include "LookAndFeel_McAmp.h"
#include <cmath>

namespace mcamp
{

LookAndFeel_McAmp::LookAndFeel_McAmp()
{
    setColour(juce::ResizableWindow::backgroundColourId, Theme::bgBase);
    setColour(juce::Label::textColourId, Theme::textPrimary);
    setColour(juce::TextButton::buttonColourId, Theme::bgPanelRaised);
    setColour(juce::TextButton::buttonOnColourId, Theme::accentOrange);
    setColour(juce::TextButton::textColourOffId, Theme::textPrimary);
    setColour(juce::TextButton::textColourOnId, Theme::bgDarkest);
    setColour(juce::ComboBox::backgroundColourId, Theme::bgDarkest);
    setColour(juce::ComboBox::textColourId, Theme::textPrimary);
    setColour(juce::ComboBox::outlineColourId, Theme::borderStrong);
    setColour(juce::PopupMenu::backgroundColourId, Theme::bgPanel);
    setColour(juce::PopupMenu::textColourId, Theme::textPrimary);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, Theme::accentOrange);
    setColour(juce::PopupMenu::highlightedTextColourId, Theme::bgDarkest);
    setColour(juce::Slider::textBoxTextColourId, Theme::textPrimary);
    setColour(juce::Slider::textBoxBackgroundColourId, Theme::bgDarkest);
    setColour(juce::Slider::textBoxOutlineColourId, Theme::borderSubtle);
    setColour(juce::TextEditor::backgroundColourId, Theme::bgDarkest);
    setColour(juce::TextEditor::textColourId, Theme::textPrimary);
    setColour(juce::TextEditor::outlineColourId, Theme::borderSubtle);
    setColour(juce::TextEditor::focusedOutlineColourId, Theme::accentOrange);
    setColour(juce::ToggleButton::textColourId, Theme::textPrimary);
    setColour(juce::ToggleButton::tickColourId, Theme::accentOrange);
}

void LookAndFeel_McAmp::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                                         float sliderPosProportional, float rotaryStartAngle,
                                         float rotaryEndAngle, juce::Slider& slider)
{
    auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat().reduced(3.0f);
    auto radius = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.5f;
    auto centre = bounds.getCentre();
    auto angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

    // 11 hardware tick marks around knob
    const float tickOuter = radius - 1.0f;
    const float tickInner = radius - 5.0f;
    for (int i = 0; i <= 10; ++i)
    {
        const float a = rotaryStartAngle + (static_cast<float>(i) / 10.0f) * (rotaryEndAngle - rotaryStartAngle) - juce::MathConstants<float>::halfPi;
        g.setColour(i <= static_cast<int>(sliderPosProportional * 10.0f) ? Theme::accentOrange.withAlpha(0.75f) : Theme::textMuted.withAlpha(0.45f));
        g.drawLine(centre.x + std::cos(a) * tickInner, centre.y + std::sin(a) * tickInner,
                   centre.x + std::cos(a) * tickOuter, centre.y + std::sin(a) * tickOuter, 1.3f);
    }

    // Active value arc
    auto arcRadius = radius - 6.5f;
    juce::Path backgroundArc;
    backgroundArc.addCentredArc(centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                                rotaryStartAngle, rotaryEndAngle, true);
    g.setColour(Theme::bgDarkest);
    g.strokePath(backgroundArc, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (slider.isEnabled())
    {
        juce::Path valueArc;
        valueArc.addCentredArc(centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                               rotaryStartAngle, angle, true);
        g.setColour(Theme::accentOrange);
        g.strokePath(valueArc, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // 3D Shadow + Metallic Skirt + Knurled Cap
    auto knobRadius = arcRadius - 4.5f;
    if (knobRadius > 4.0f)
    {
        g.setColour(juce::Colours::black.withAlpha(0.55f));
        g.fillEllipse(centre.x - knobRadius + 1.5f, centre.y - knobRadius + 2.5f, knobRadius * 2.0f, knobRadius * 2.0f);

        juce::ColourGradient skirtGrad(juce::Colour(0xFF424956), centre.x, centre.y - knobRadius,
                                       juce::Colour(0xFF14171C), centre.x, centre.y + knobRadius, false);
        g.setGradientFill(skirtGrad);
        g.fillEllipse(centre.x - knobRadius, centre.y - knobRadius, knobRadius * 2.0f, knobRadius * 2.0f);

        auto capRadius = knobRadius * 0.80f;
        juce::ColourGradient capGrad(juce::Colour(0xFF2D323B), centre.x - capRadius * 0.4f, centre.y - capRadius,
                                     juce::Colour(0xFF111317), centre.x + capRadius * 0.4f, centre.y + capRadius, false);
        g.setGradientFill(capGrad);
        g.fillEllipse(centre.x - capRadius, centre.y - capRadius, capRadius * 2.0f, capRadius * 2.0f);

        g.setColour(juce::Colours::white.withAlpha(0.18f));
        g.drawEllipse(centre.x - knobRadius, centre.y - knobRadius, knobRadius * 2.0f, knobRadius * 2.0f, 1.0f);

        // Indicator pointer
        juce::Path p;
        auto pointerLength = capRadius * 0.72f;
        p.addRoundedRectangle(-1.6f, -capRadius + 2.0f, 3.2f, pointerLength, 1.4f);
        p.applyTransform(juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));
        g.setColour(slider.isEnabled() ? Theme::accentOrange : Theme::textMuted);
        g.fillPath(p);
    }
}

void LookAndFeel_McAmp::drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                                         float sliderPos, float /*minSliderPos*/, float /*maxSliderPos*/,
                                         juce::Slider::SliderStyle style, juce::Slider& slider)
{
    auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat();
    if (style == juce::Slider::LinearHorizontal)
    {
        auto trackY = bounds.getCentreY();
        g.setColour(Theme::bgDarkest);
        g.fillRoundedRectangle(bounds.getX(), trackY - 3.0f, bounds.getWidth(), 6.0f, 3.0f);
        g.setColour(Theme::borderSubtle);
        g.drawRoundedRectangle(bounds.getX(), trackY - 3.0f, bounds.getWidth(), 6.0f, 3.0f, 1.0f);

        g.setColour(slider.isEnabled() ? Theme::accentOrange : Theme::textMuted);
        g.fillRoundedRectangle(bounds.getX(), trackY - 2.5f, juce::jmax(0.0f, sliderPos - bounds.getX()), 5.0f, 2.5f);

        g.setColour(juce::Colours::black.withAlpha(0.5f));
        g.fillEllipse(sliderPos - 6.5f, trackY - 5.5f, 14.0f, 14.0f);
        g.setColour(Theme::textPrimary);
        g.fillEllipse(sliderPos - 7.0f, trackY - 7.0f, 14.0f, 14.0f);
    }
    else
    {
        auto trackX = bounds.getCentreX();
        g.setColour(Theme::bgDarkest);
        g.fillRoundedRectangle(trackX - 3.0f, bounds.getY(), 6.0f, bounds.getHeight(), 3.0f);

        g.setColour(slider.isEnabled() ? Theme::accentOrange : Theme::textMuted);
        g.fillRoundedRectangle(trackX - 2.5f, sliderPos, 5.0f, juce::jmax(0.0f, bounds.getBottom() - sliderPos), 2.5f);

        g.setColour(Theme::textPrimary);
        g.fillEllipse(trackX - 7.0f, sliderPos - 7.0f, 14.0f, 14.0f);
    }
}

void LookAndFeel_McAmp::drawButtonBackground(juce::Graphics& g, juce::Button& button,
                                             const juce::Colour& backgroundColour,
                                             bool shouldDrawButtonAsHighlighted,
                                             bool shouldDrawButtonAsDown)
{
    auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
    const bool isOn = button.getToggleState();

    // 3D cast shadow
    if (!shouldDrawButtonAsDown)
    {
        g.setColour(juce::Colours::black.withAlpha(0.45f));
        g.fillRoundedRectangle(bounds.translated(0.0f, 1.5f), 4.5f);
    }
    else
    {
        bounds = bounds.translated(0.0f, 1.0f);
    }

    auto topCol = isOn ? Theme::accentHover : backgroundColour.brighter(shouldDrawButtonAsHighlighted ? 0.22f : 0.12f);
    auto botCol = isOn ? Theme::accentDim.brighter(0.15f) : backgroundColour.darker(0.32f);
    if (shouldDrawButtonAsDown)
        std::swap(topCol, botCol);

    juce::ColourGradient grad(topCol, bounds.getX(), bounds.getY(),
                              botCol, bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill(grad);
    g.fillRoundedRectangle(bounds, 4.5f);

    // Top specular rim
    g.setColour(juce::Colours::white.withAlpha(isOn ? 0.35f : 0.14f));
    g.drawLine(bounds.getX() + 4.0f, bounds.getY() + 1.0f, bounds.getRight() - 4.0f, bounds.getY() + 1.0f, 1.0f);

    g.setColour(isOn ? Theme::accentHover : Theme::borderStrong);
    g.drawRoundedRectangle(bounds, 4.5f, 1.0f);
}

void LookAndFeel_McAmp::drawComboBox(juce::Graphics& g, int width, int height, bool /*isButtonDown*/,
                                     int /*buttonX*/, int /*buttonY*/, int /*buttonW*/, int /*buttonH*/,
                                     juce::ComboBox& box)
{
    auto bounds = juce::Rectangle<int>(0, 0, width, height).toFloat().reduced(0.5f);

    // Recessed 3D LCD display frame
    juce::ColourGradient grad(juce::Colour(0xFF0A0C0F), 0.0f, 0.0f,
                              juce::Colour(0xFF181C22), 0.0f, static_cast<float>(height), false);
    g.setGradientFill(grad);
    g.fillRoundedRectangle(bounds, 4.5f);

    g.setColour(box.hasKeyboardFocus(true) ? Theme::accentOrange : Theme::borderStrong);
    g.drawRoundedRectangle(bounds, 4.5f, 1.0f);

    juce::Path arrow;
    auto cx = static_cast<float>(width - 14);
    auto cy = static_cast<float>(height) * 0.5f;
    arrow.addTriangle(cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
    g.setColour(Theme::accentOrange);
    g.fillPath(arrow);
}

void LookAndFeel_McAmp::drawMcAmpLogo(juce::Graphics& g, juce::Rectangle<float> bounds)
{
    // 3D White badge with bold black "MCA" lettering
    auto badge = bounds.removeFromLeft(54.0f).reduced(2.0f, 3.0f);
    g.setColour(juce::Colours::black.withAlpha(0.55f));
    g.fillRoundedRectangle(badge.translated(1.5f, 2.0f), 5.0f);

    juce::ColourGradient badgeGrad(juce::Colours::white, badge.getX(), badge.getY(),
                                   juce::Colour(0xFFDCDFE6), badge.getX(), badge.getBottom(), false);
    g.setGradientFill(badgeGrad);
    g.fillRoundedRectangle(badge, 5.0f);
    g.setColour(Theme::borderStrong);
    g.drawRoundedRectangle(badge, 5.0f, 1.0f);

    g.setColour(juce::Colours::black);
    g.setFont(juce::FontOptions(17.0f, juce::Font::bold));
    g.drawText("MCA", badge, juce::Justification::centred, false);

    bounds.removeFromLeft(7.0f);
    g.setColour(Theme::textPrimary);
    g.setFont(juce::FontOptions(16.0f, juce::Font::bold));
    g.drawText("MC AMP", bounds, juce::Justification::centredLeft, false);
}

} // namespace mcamp
