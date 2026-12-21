#include "LevelMeterComponent.h"
#include "LookAndFeel_McAmp.h"
#include "Localization/LocalizationManager.h"

namespace mcamp
{

void LevelMeterComponent::setLevels(float leftNorm, float rightNorm, bool clipping)
{
    const float newL = juce::jlimit(0.0f, 1.0f, leftNorm);
    const float newR = juce::jlimit(0.0f, 1.0f, rightNorm);
    if (std::abs(newL - levelL) > 0.004f || std::abs(newR - levelR) > 0.004f || clipping != isClipping)
    {
        levelL = newL;
        levelR = newR;
        isClipping = clipping;
        repaint();
    }
}

void LevelMeterComponent::setTitle(const juce::String& newTitle)
{
    title = newTitle;
    repaint();
}

void LevelMeterComponent::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    auto header = bounds.removeFromTop(18.0f);
    g.setFont(juce::FontOptions(11.5f, juce::Font::bold));
    g.setColour(Theme::textSecondary);
    g.drawText(title, header.removeFromLeft(header.getWidth() - 44.0f), juce::Justification::centredLeft);

    // Clipping LED
    auto clipBox = header.reduced(1.0f);
    g.setColour(isClipping ? Theme::meterRed : Theme::bgDarkest);
    g.fillRoundedRectangle(clipBox, 3.0f);
    g.setColour(isClipping ? Theme::meterRed.brighter() : Theme::borderSubtle);
    g.drawRoundedRectangle(clipBox, 3.0f, 1.0f);
    g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
    g.setColour(isClipping ? Theme::textPrimary : Theme::textMuted);
    g.drawText(tr("common.clip"), clipBox, juce::Justification::centred);

    bounds.removeFromTop(4.0f);

    auto drawBar = [&g](juce::Rectangle<float> bar, float level)
    {
        g.setColour(Theme::bgDarkest);
        g.fillRoundedRectangle(bar, 3.0f);

        const float fillW = bar.getWidth() * level;
        if (fillW > 1.0f)
        {
            juce::ColourGradient grad(Theme::meterGreen, bar.getX(), 0.0f,
                                      Theme::meterRed, bar.getRight(), 0.0f, false);
            grad.addColour(0.70, Theme::meterYellow);
            g.setGradientFill(grad);
            g.fillRoundedRectangle(bar.withWidth(fillW), 3.0f);
        }

        g.setColour(Theme::borderSubtle);
        g.drawRoundedRectangle(bar, 3.0f, 1.0f);
    };

    const float barH = (bounds.getHeight() - 4.0f) * 0.5f;
    drawBar(bounds.removeFromTop(barH), levelL);
    bounds.removeFromTop(4.0f);
    drawBar(bounds.removeFromTop(barH), levelR);
}

} // namespace mcamp
