#include "LookAndFeel_McAmp.h"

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
    setColour(juce::ComboBox::backgroundColourId, Theme::bgPanelRaised);
    setColour(juce::ComboBox::textColourId, Theme::textPrimary);
    setColour(juce::ComboBox::outlineColourId, Theme::borderSubtle);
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
    auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat().reduced(4.0f);
    auto radius = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.5f;
    auto centre = bounds.getCentre();
    auto angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

    // Outer track
    auto arcRadius = radius - 3.0f;
    juce::Path backgroundArc;
    backgroundArc.addCentredArc(centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                                rotaryStartAngle, rotaryEndAngle, true);
    g.setColour(Theme::borderSubtle);
    g.strokePath(backgroundArc, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Active value arc
    if (slider.isEnabled())
    {
        juce::Path valueArc;
        valueArc.addCentredArc(centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                               rotaryStartAngle, angle, true);
        g.setColour(Theme::accentOrange);
        g.strokePath(valueArc, juce::PathStrokeType(3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Knob body
    auto knobRadius = arcRadius - 6.0f;
    if (knobRadius > 4.0f)
    {
        juce::ColourGradient grad(Theme::bgPanelRaised.brighter(0.08f), centre.x, centre.y - knobRadius,
                                  Theme::bgDarkest, centre.x, centre.y + knobRadius, false);
        g.setGradientFill(grad);
        g.fillEllipse(centre.x - knobRadius, centre.y - knobRadius, knobRadius * 2.0f, knobRadius * 2.0f);

        g.setColour(Theme::borderStrong);
        g.drawEllipse(centre.x - knobRadius, centre.y - knobRadius, knobRadius * 2.0f, knobRadius * 2.0f, 1.2f);

        // Indicator line
        juce::Path p;
        auto pointerLength = knobRadius * 0.65f;
        p.addRoundedRectangle(-1.5f, -knobRadius + 3.0f, 3.0f, pointerLength, 1.5f);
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
        g.setColour(Theme::borderSubtle);
        g.fillRoundedRectangle(bounds.getX(), trackY - 2.5f, bounds.getWidth(), 5.0f, 2.5f);

        g.setColour(slider.isEnabled() ? Theme::accentOrange : Theme::textMuted);
        g.fillRoundedRectangle(bounds.getX(), trackY - 2.5f, juce::jmax(0.0f, sliderPos - bounds.getX()), 5.0f, 2.5f);

        g.setColour(Theme::textPrimary);
        g.fillEllipse(sliderPos - 7.0f, trackY - 7.0f, 14.0f, 14.0f);
    }
    else
    {
        auto trackX = bounds.getCentreX();
        g.setColour(Theme::borderSubtle);
        g.fillRoundedRectangle(trackX - 2.5f, bounds.getY(), 5.0f, bounds.getHeight(), 2.5f);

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
    auto base = backgroundColour;

    if (button.getToggleState())
        base = Theme::accentOrange;
    else if (shouldDrawButtonAsDown)
        base = base.darker(0.2f);
    else if (shouldDrawButtonAsHighlighted)
        base = base.brighter(0.12f);

    g.setColour(base);
    g.fillRoundedRectangle(bounds, 6.0f);

    g.setColour(button.getToggleState() ? Theme::accentHover : Theme::borderSubtle);
    g.drawRoundedRectangle(bounds, 6.0f, 1.0f);
}

void LookAndFeel_McAmp::drawComboBox(juce::Graphics& g, int width, int height, bool /*isButtonDown*/,
                                     int /*buttonX*/, int /*buttonY*/, int /*buttonW*/, int /*buttonH*/,
                                     juce::ComboBox& box)
{
    auto bounds = juce::Rectangle<int>(0, 0, width, height).toFloat().reduced(0.5f);
    g.setColour(box.findColour(juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle(bounds, 6.0f);
    g.setColour(box.hasKeyboardFocus(true) ? Theme::accentOrange : Theme::borderSubtle);
    g.drawRoundedRectangle(bounds, 6.0f, 1.0f);

    juce::Path arrow;
    auto cx = static_cast<float>(width - 16);
    auto cy = static_cast<float>(height) * 0.5f;
    arrow.addTriangle(cx - 4.5f, cy - 2.5f, cx + 4.5f, cy - 2.5f, cx, cy + 3.5f);
    g.setColour(Theme::textSecondary);
    g.fillPath(arrow);
}

void LookAndFeel_McAmp::drawMcAmpLogo(juce::Graphics& g, juce::Rectangle<float> bounds)
{
    // Original geometric waveform + guitar pick emblem
    auto iconArea = bounds.removeFromLeft(bounds.getHeight()).reduced(4.0f);
    g.setColour(Theme::accentOrange);
    g.fillRoundedRectangle(iconArea, 7.0f);

    juce::Path wave;
    auto w = iconArea.getWidth();
    auto h = iconArea.getHeight();
    auto x0 = iconArea.getX();
    auto cy = iconArea.getCentreY();
    wave.startNewSubPath(x0 + w * 0.14f, cy);
    wave.lineTo(x0 + w * 0.30f, cy - h * 0.24f);
    wave.lineTo(x0 + w * 0.45f, cy + h * 0.28f);
    wave.lineTo(x0 + w * 0.62f, cy - h * 0.30f);
    wave.lineTo(x0 + w * 0.76f, cy + h * 0.16f);
    wave.lineTo(x0 + w * 0.88f, cy);

    g.setColour(Theme::bgDarkest);
    g.strokePath(wave, juce::PathStrokeType(2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    bounds.removeFromLeft(8.0f);
    g.setColour(Theme::textPrimary);
    g.setFont(juce::FontOptions(19.0f, juce::Font::bold));
    g.drawText("MC AMP", bounds, juce::Justification::centredLeft, false);
}

} // namespace mcamp
