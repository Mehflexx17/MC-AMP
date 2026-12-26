#include "StompboxPedalComponent.h"
#include "LookAndFeel_McAmp.h"
#include "Localization/LocalizationManager.h"
#include "GearArt.h"

namespace mcamp
{

juce::Colour StompboxPedalComponent::getPedalColour(EffectType type)
{
    switch (type)
    {
        case EffectType::NoiseGate:    return juce::Colour(0xFF2B303A);
        case EffectType::Compressor:   return juce::Colour(0xFF1A6B6E);
        case EffectType::Overdrive:    return juce::Colour(0xFF2E7D32);
        case EffectType::Distortion:   return juce::Colour(0xFFC85A17);
        case EffectType::Fuzz:         return juce::Colour(0xFF6A2C70);
        case EffectType::Equalizer:    return juce::Colour(0xFF3A4250);
        case EffectType::ParametricEQ: return juce::Colour(0xFF454E5E);
        case EffectType::Chorus:       return juce::Colour(0xFF1E5F9E);
        case EffectType::Flanger:      return juce::Colour(0xFF512DA8);
        case EffectType::Phaser:       return juce::Colour(0xFFD35400);
        case EffectType::Delay:        return juce::Colour(0xFF2874A6);
        case EffectType::Reverb:       return juce::Colour(0xFF243B6B);
        case EffectType::Tremolo:      return juce::Colour(0xFFA93226);
        case EffectType::Volume:       return juce::Colour(0xFF4A4E54);
        case EffectType::Wah:          return juce::Colour(0xFF9A7B16);
        case EffectType::CleanBoost:   return juce::Colour(0xFFBD8E1C);
        case EffectType::Octaver:      return juce::Colour(0xFF4B2C5E);
        case EffectType::TapeEcho:     return juce::Colour(0xFF2D6A4F);
        default:                       return Theme::bgPanelRaised;
    }
}

namespace
{
juce::String formatParamValue(const EffectParameter& p, double val)
{
    const int decimals = (p.step >= 1.0f) ? 0 : (p.step >= 0.1f ? 1 : 2);
    juce::String txt(val, decimals);
    if (p.unit.isNotEmpty())
        txt += " " + p.unit;
    return txt;
}
}

StompboxPedalComponent::StompboxPedalComponent(EffectBase& effectIn,
                                               int indexIn,
                                               int totalCountIn,
                                               bool isSelectedIn,
                                               std::function<void()> onChangedIn,
                                               std::function<void(int)> onSelectIn,
                                               std::function<void(int, int)> onMoveIn,
                                               std::function<void(int)> onRemoveIn)
    : effect(effectIn),
      index(indexIn),
      totalCount(totalCountIn),
      isSelected(isSelectedIn),
      onChanged(std::move(onChangedIn)),
      onSelect(std::move(onSelectIn)),
      onMove(std::move(onMoveIn)),
      onRemove(std::move(onRemoveIn))
{
    const int numParams = effect.getNumParameters();
    for (int p = 0; p < numParams; ++p)
    {
        const auto& param = effect.getParameter(p);
        MiniKnob mk;
        mk.label = std::make_unique<juce::Label>();
        mk.label->setText(param.label, juce::dontSendNotification);
        mk.label->setFont(juce::FontOptions(9.5f, juce::Font::bold));
        mk.label->setColour(juce::Label::textColourId, juce::Colours::white.withAlpha(0.92f));
        mk.label->setJustificationType(juce::Justification::centred);
        addAndMakeVisible(*mk.label);

        mk.valueLabel = std::make_unique<juce::Label>();
        mk.valueLabel->setText(formatParamValue(param, param.get()), juce::dontSendNotification);
        mk.valueLabel->setFont(juce::FontOptions(9.5f, juce::Font::bold));
        mk.valueLabel->setColour(juce::Label::textColourId, Theme::accentOrange.brighter(0.3f));
        mk.valueLabel->setColour(juce::Label::backgroundColourId, juce::Colours::black.withAlpha(0.45f));
        mk.valueLabel->setJustificationType(juce::Justification::centred);
        addAndMakeVisible(*mk.valueLabel);

        mk.slider = std::make_unique<juce::Slider>(juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox);
        mk.slider->setRange(param.minVal, param.maxVal, param.step);
        mk.slider->setValue(param.get(), juce::dontSendNotification);
        mk.slider->setTooltip(param.label + ": " + formatParamValue(param, param.get()));
        mk.slider->onValueChange = [this, p, sld = mk.slider.get(), vLbl = mk.valueLabel.get()]
        {
            const float val = static_cast<float>(sld->getValue());
            effect.setParameterValue(p, val);
            const auto& prm = effect.getParameter(p);
            const auto txt = formatParamValue(prm, val);
            vLbl->setText(txt, juce::dontSendNotification);
            sld->setTooltip(prm.label + ": " + txt);
        };
        addAndMakeVisible(*mk.slider);
        knobs.push_back(std::move(mk));
    }

    footswitchBtn.setButtonText(effect.isBypassed() ? "OFF" : "ON");
    footswitchBtn.setToggleState(!effect.isBypassed(), juce::dontSendNotification);
    footswitchBtn.onClick = [this]
    {
        effect.setBypassed(!effect.isBypassed());
        if (onChanged) onChanged();
    };
    addAndMakeVisible(footswitchBtn);

    leftBtn.setEnabled(index > 0);
    leftBtn.onClick = [this] { if (onMove) onMove(index, index - 1); };
    addAndMakeVisible(leftBtn);

    rightBtn.setEnabled(index + 1 < totalCount);
    rightBtn.onClick = [this] { if (onMove) onMove(index, index + 1); };
    addAndMakeVisible(rightBtn);

    removeBtn.onClick = [this] { if (onRemove) onRemove(index); };
    addAndMakeVisible(removeBtn);
}

void StompboxPedalComponent::mouseDown(const juce::MouseEvent&)
{
    if (onSelect) onSelect(index);
}

void StompboxPedalComponent::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced(2.0f);

    // 3D Top 1/4" input/output jack plugs with metallic ring
    for (float jx : { bounds.getX() + 18.0f, bounds.getRight() - 32.0f })
    {
        g.setColour(juce::Colour(0xFF3B4048));
        g.fillRoundedRectangle(jx, 0.0f, 14.0f, 8.0f, 2.0f);
        g.setColour(juce::Colour(0xFFB8C0CC));
        g.fillRoundedRectangle(jx + 2.0f, 1.0f, 10.0f, 5.0f, 1.5f);
    }

    bounds.removeFromTop(5.0f);
    const auto baseCol = getPedalColour(effect.getType());

    // 3D deep cast shadow
    g.setColour(juce::Colours::black.withAlpha(0.65f));
    g.fillRoundedRectangle(bounds.translated(4.0f, 6.0f), 11.0f);

    // 3D lower/side extruded chassis depth
    auto sideDepth = bounds.translated(2.0f, 3.0f);
    g.setColour(baseCol.darker(0.65f));
    g.fillRoundedRectangle(sideDepth, 10.0f);

    // Main 3D metallic stompbox face
    juce::ColourGradient grad(baseCol.brighter(0.28f), bounds.getX(), bounds.getY(),
                              baseCol.darker(0.35f), bounds.getRight(), bounds.getBottom(), false);
    g.setGradientFill(grad);
    g.fillRoundedRectangle(bounds, 10.0f);

    // Top specular bevel highlight
    g.setColour(juce::Colours::white.withAlpha(0.28f));
    g.drawLine(bounds.getX() + 10.0f, bounds.getY() + 1.5f, bounds.getRight() - 10.0f, bounds.getY() + 1.5f, 1.5f);

    g.setColour(isSelected ? Theme::accentOrange : juce::Colours::white.withAlpha(0.22f));
    g.drawRoundedRectangle(bounds, 10.0f, isSelected ? 2.4f : 1.0f);

    // 3D Corner Phillips screws
    for (auto pt : { juce::Point<float>(bounds.getX() + 8, bounds.getY() + 8),
                     juce::Point<float>(bounds.getRight() - 8, bounds.getY() + 8),
                     juce::Point<float>(bounds.getX() + 8, bounds.getBottom() - 8),
                     juce::Point<float>(bounds.getRight() - 8, bounds.getBottom() - 8) })
    {
        g.setColour(juce::Colour(0xFF9EA6B2));
        g.fillEllipse(pt.x - 3.0f, pt.y - 3.0f, 6.0f, 6.0f);
        g.setColour(juce::Colour(0xFF282C34));
        g.drawLine(pt.x - 1.5f, pt.y, pt.x + 1.5f, pt.y, 1.0f);
    }

    // 3D Glowing Status LED with chrome bezel
    const bool active = !effect.isBypassed();
    auto ledRect = juce::Rectangle<float>(bounds.getCentreX() - 5.0f, bounds.getY() + 9.0f, 10.0f, 10.0f);
    g.setColour(juce::Colour(0xFF20242A));
    g.fillEllipse(ledRect.expanded(1.5f));
    if (active)
    {
        g.setColour(Theme::meterRed.withAlpha(0.45f));
        g.fillEllipse(ledRect.expanded(4.0f));
    }
    g.setColour(active ? juce::Colour(0xFFFF3B30) : juce::Colour(0xFF421414));
    g.fillEllipse(ledRect);

    // Pedal Nameplate
    auto titleRect = bounds.withTrimmedTop(21.0f).removeFromTop(18.0f).reduced(8.0f, 0.0f);
    g.setColour(juce::Colours::black.withAlpha(0.35f));
    g.fillRoundedRectangle(titleRect, 3.0f);
    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    g.drawText(tr(effect.getNameKey()).toUpperCase(), titleRect, juce::Justification::centred, true);

    const auto render = juce::ImageCache::getFromMemory(GearArt::pedal_png, GearArt::pedal_pngSize);
    auto renderArea = bounds.withTrimmedTop(43.0f).removeFromTop(110.0f).reduced(4.0f, 1.0f);
    g.drawImage(render, renderArea, juce::RectanglePlacement::centred);

    // 3D Rubber Footswitch Pad & Chrome Hex Nut
    auto padRect = bounds.withTrimmedTop(bounds.getHeight() - 48.0f).reduced(10.0f, 5.0f);
    g.setColour(juce::Colour(0xFF14161A));
    g.fillRoundedRectangle(padRect, 6.0f);
    g.setColour(juce::Colours::white.withAlpha(0.10f));
    g.drawRoundedRectangle(padRect, 6.0f, 1.0f);
}

void StompboxPedalComponent::resized()
{
    auto area = getLocalBounds().reduced(8);
    area.removeFromTop(4); // jack clearance

    auto topBar = area.removeFromTop(17);
    removeBtn.setBounds(topBar.removeFromRight(18));
    leftBtn.setBounds(topBar.removeFromLeft(18));
    topBar.removeFromLeft(2);
    rightBtn.setBounds(topBar.removeFromLeft(18));

    area.removeFromTop(18); // LED + title
    area.removeFromTop(104); // Equipment render

    auto bottomArea = area.removeFromBottom(38);
    footswitchBtn.setBounds(bottomArea.reduced(14, 6));

    const int n = static_cast<int>(knobs.size());
    if (n == 0) return;

    auto placeKnob = [](juce::Rectangle<int> cell, MiniKnob& mk)
    {
        mk.label->setBounds(cell.removeFromTop(12));
        mk.valueLabel->setBounds(cell.removeFromBottom(13).reduced(4, 0));
        mk.slider->setBounds(cell.reduced(1));
    };

    if (n <= 2)
    {
        const int kw = area.getWidth() / n;
        for (int i = 0; i < n; ++i)
            placeKnob(area.removeFromLeft(kw), knobs[static_cast<size_t>(i)]);
    }
    else
    {
        const int rows = (n + 1) / 2;
        const int rowH = area.getHeight() / rows;
        const int cellW = area.getWidth() / 2;
        for (int row = 0; row < rows; ++row)
        {
            auto rowArea = area.removeFromTop(rowH);
            for (int col = 0; col < 2; ++col)
            {
                const int index = row * 2 + col;
                if (index < n)
                    placeKnob(rowArea.removeFromLeft(cellW), knobs[static_cast<size_t>(index)]);
            }
        }
    }
}

} // namespace mcamp
