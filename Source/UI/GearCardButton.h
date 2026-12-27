#pragma once

#include "GearDragButton.h"
#include "LookAndFeel_McAmp.h"
#include "PedalArt.h"

namespace mcamp
{
inline juce::Image studioImage(const juce::String& prefix, int index)
{
    int bytes = 0;
    const auto key = prefix + juce::String(index) + "_png";
    const auto* data = GearArt::getNamedResource(key.toRawUTF8(), bytes);
    if (!data)
        return {};
    const auto raw = juce::ImageCache::getFromMemory(data, bytes);
    return makeCrispHdImage(raw, key.hashCode64() ^ 0x48443278LL);
}

inline void drawGearCable(juce::Graphics& graphics, juce::Rectangle<float> strip)
{
    const auto y = strip.getCentreY();
    graphics.setColour(juce::Colours::black.withAlpha(0.55f));
    graphics.drawLine(strip.getX(), y + 1.5f, strip.getRight(), y + 1.5f, 3.0f);
    graphics.setColour(juce::Colour(0xffc77b42));
    graphics.drawLine(strip.getX(), y, strip.getRight(), y, 2.0f);
}

class GearCardButton : public GearDragButton<juce::Button>
{
public:
    enum class Kind { Amp, Pedal, Cab };

    GearCardButton(const juce::String& titleIn, Kind kind, int model, juce::Colour accentIn)
        : GearDragButton<juce::Button>(titleIn), accent(accentIn),
          art(kind == Kind::Amp ? studioImage("head", model)
            : kind == Kind::Cab ? studioImage("box", model)
                                : getPedalArt(static_cast<EffectType>(model)))
    {
    }

    void setArt(juce::Image next)
    {
        art = next;
        repaint();
    }

    void setPedalboardStyle(bool enabled) { pedalboardStyle = enabled; }

    bool isChainNode = false, studioTile = false;
    void setPedalPower(bool on)
    {
        if (powered != on)
        {
            powered = on;
            repaint();
        }
    }
    bool powered = true;

    void paintButton(juce::Graphics& g, bool isMouseOver, bool isButtonDown) override
    {
        auto b = getLocalBounds().toFloat().reduced(2.0f);

        if (studioTile)
        {
            const bool active = getToggleState();
            const auto topCol = active ? juce::Colour(0xff3b2f24)
                              : (isMouseOver ? juce::Colour(0xff2e2f34) : juce::Colour(0xff1e1f23));
            const auto botCol = active ? juce::Colour(0xff241d17) : juce::Colour(0xff151619);
            juce::ColourGradient grad(topCol, b.getX(), b.getY(), botCol, b.getX(), b.getBottom(), false);
            g.setGradientFill(grad);
            g.fillRoundedRectangle(b, 6.0f);
            g.setColour(juce::Colours::white.withAlpha(active ? 0.14f : 0.06f));
            g.drawLine(b.getX() + 5.0f, b.getY() + 1.0f, b.getRight() - 5.0f, b.getY() + 1.0f, 1.0f);
            auto text = b.removeFromBottom(18.0f);
            g.setOpacity(1.0f);
            g.drawImage(art, b.reduced(4.0f, 2.0f), juce::RectanglePlacement::centred);
            g.setColour(juce::Colour(active ? 0xffffb866 : 0xffd7d6d3));
            g.setFont(juce::FontOptions(11.5f, juce::Font::bold));
            g.drawFittedText(getButtonText(), text.toNearestInt(), juce::Justification::centred, 1, 0.77f);
            g.setColour(active ? juce::Colour(0xffe5ae66)
                               : (isMouseOver ? juce::Colour(0xff4c4e56) : juce::Colour(0xff2d2f36)));
            g.drawRoundedRectangle(b.getX(), b.getY(), b.getWidth(), b.getHeight() + 18.0f, 6.0f, active ? 1.5f : 1.0f);
            return;
        }
        if (pedalboardStyle)
        {
            auto title = b.removeFromBottom(24.0f);
            g.setColour(juce::Colours::black.withAlpha(0.45f));
            g.fillEllipse(b.withTrimmedTop(b.getHeight() * 0.68f).reduced(6.0f, 4.0f));
            g.setOpacity(powered ? 1.0f : 0.58f);
            g.drawImage(art, b.reduced(0.0f, 3.0f), juce::RectanglePlacement::centred);
            g.setOpacity(1.0f);
            if (getToggleState())
            {
                g.setColour(juce::Colour(0xffe5ae66).withAlpha(0.55f));
                g.drawRoundedRectangle(b.reduced(1.0f), 8.0f, 1.5f);
            }
            const auto led = juce::Rectangle<float>(title.getX() + 6.0f, title.getCentreY() - 4.0f, 8.0f, 8.0f);
            if (powered)
            {
                g.setColour(juce::Colour(0xff4df25b).withAlpha(0.32f));
                g.fillEllipse(led.expanded(3.0f));
            }
            g.setColour(juce::Colour(powered ? 0xff7df085 : 0xff5e6064));
            g.fillEllipse(led);
            g.setColour(getToggleState() ? Theme::accentOrange : Theme::textPrimary);
            g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
            g.drawFittedText(getButtonText(), title.toNearestInt(), juce::Justification::centred, 1);
            return;
        }

        // 3D cast shadow
        if (!isButtonDown)
        {
            g.setColour(juce::Colours::black.withAlpha(0.55f));
            g.fillRoundedRectangle(b.translated(1.5f, 2.5f), 6.0f);
        }
        else
        {
            b = b.translated(0.0f, 1.0f);
        }

        // 3D Rack Card Gradient
        auto topC = getToggleState() ? juce::Colour(0xFF2D333F) : (isMouseOver ? juce::Colour(0xFF242933) : juce::Colour(0xFF191D24));
        auto botC = juce::Colour(0xFF0E1014);
        juce::ColourGradient cardGrad(topC, b.getX(), b.getY(), botC, b.getX(), b.getBottom(), false);
        g.setGradientFill(cardGrad);
        g.fillRoundedRectangle(b, 6.0f);

        g.setColour(juce::Colours::white.withAlpha(0.12f));
        g.drawLine(b.getX() + 5.0f, b.getY() + 1.0f, b.getRight() - 5.0f, b.getY() + 1.0f, 1.0f);

        g.setColour(getToggleState() ? Theme::accentOrange : (isMouseOver ? Theme::borderStrong : Theme::borderSubtle));
        g.drawRoundedRectangle(b, 6.0f, getToggleState() ? 1.8f : 1.0f);

        auto iconArea = b.removeFromTop(isChainNode ? 23.0f : 42.0f).reduced(5.0f, 1.0f);
        g.drawImage(art, iconArea, juce::RectanglePlacement::centred);
        g.setColour(accent);
        g.fillEllipse(b.getX() + 3.0f, b.getY() + 1.0f, 3.0f, 3.0f);

        // Title at bottom
        g.setColour(getToggleState() ? Theme::accentOrange : Theme::textPrimary);
        g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        g.drawText(getButtonText(), b.reduced(4.0f, 2.0f), juce::Justification::centred, true);
    }

private:
    bool pedalboardStyle = false;
    juce::Colour accent;
    juce::Image art;
};
}
