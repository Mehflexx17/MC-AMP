#include "StompboxPedalComponent.h"
#include "LookAndFeel_McAmp.h"
#include "Localization/LocalizationManager.h"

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
        default:                       return Theme::bgPanelRaised;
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
    const int numParams = juce::jmin(4, effect.getNumParameters());
    for (int p = 0; p < numParams; ++p)
    {
        const auto& param = effect.getParameter(p);
        MiniKnob mk;
        mk.label = std::make_unique<juce::Label>();
        mk.label->setText(param.label, juce::dontSendNotification);
        mk.label->setFont(juce::FontOptions(10.0f, juce::Font::bold));
        mk.label->setColour(juce::Label::textColourId, juce::Colours::white.withAlpha(0.9f));
        mk.label->setJustificationType(juce::Justification::centred);
        addAndMakeVisible(*mk.label);

        mk.slider = std::make_unique<juce::Slider>(juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox);
        mk.slider->setRange(param.minVal, param.maxVal, param.step);
        mk.slider->setValue(param.get(), juce::dontSendNotification);
        mk.slider->setTooltip(param.label + ": " + juce::String(param.get(), 2) + " " + param.unit);
        mk.slider->onValueChange = [this, p, sld = mk.slider.get()]
        {
            effect.setParameterValue(p, static_cast<float>(sld->getValue()));
            const auto& prm = effect.getParameter(p);
            sld->setTooltip(prm.label + ": " + juce::String(prm.get(), 2) + " " + prm.unit);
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
    const auto baseCol = getPedalColour(effect.getType());

    // Drop shadow
    g.setColour(juce::Colours::black.withAlpha(0.45f));
    g.fillRoundedRectangle(bounds.translated(2.0f, 3.0f), 10.0f);

    // Metallic stompbox body
    juce::ColourGradient grad(baseCol.brighter(0.18f), bounds.getX(), bounds.getY(),
                              baseCol.darker(0.35f), bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill(grad);
    g.fillRoundedRectangle(bounds, 10.0f);

    g.setColour(isSelected ? Theme::accentOrange : juce::Colours::white.withAlpha(0.25f));
    g.drawRoundedRectangle(bounds, 10.0f, isSelected ? 2.2f : 1.0f);

    // Corner screws
    g.setColour(juce::Colours::silver.withAlpha(0.75f));
    for (auto pt : { juce::Point<float>(bounds.getX() + 7, bounds.getY() + 7),
                     juce::Point<float>(bounds.getRight() - 7, bounds.getY() + 7),
                     juce::Point<float>(bounds.getX() + 7, bounds.getBottom() - 7),
                     juce::Point<float>(bounds.getRight() - 7, bounds.getBottom() - 7) })
    {
        g.fillEllipse(pt.x - 2.2f, pt.y - 2.2f, 4.4f, 4.4f);
    }

    // Status LED
    const bool active = !effect.isBypassed();
    auto ledRect = juce::Rectangle<float>(bounds.getCentreX() - 4.5f, bounds.getY() + 10.0f, 9.0f, 9.0f);
    if (active)
    {
        g.setColour(Theme::meterRed.withAlpha(0.45f));
        g.fillEllipse(ledRect.expanded(3.0f));
    }
    g.setColour(active ? juce::Colour(0xFFFF3B30) : juce::Colour(0xFF3A1A1A));
    g.fillEllipse(ledRect);

    // Pedal Name
    auto titleRect = bounds.withTrimmedTop(22.0f).removeFromTop(20.0f).reduced(6.0f, 0.0f);
    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
    g.drawText(tr(effect.getNameKey()).toUpperCase(), titleRect, juce::Justification::centred, true);

    // Footswitch rubber pad area
    auto padRect = bounds.withTrimmedTop(bounds.getHeight() - 56.0f).reduced(10.0f, 8.0f);
    g.setColour(juce::Colours::black.withAlpha(0.35f));
    g.fillRoundedRectangle(padRect, 6.0f);
}

void StompboxPedalComponent::resized()
{
    auto area = getLocalBounds().reduced(8);

    // Top tiny reorder/remove buttons
    auto topBar = area.removeFromTop(18);
    removeBtn.setBounds(topBar.removeFromRight(18));
    leftBtn.setBounds(topBar.removeFromLeft(18));
    topBar.removeFromLeft(2);
    rightBtn.setBounds(topBar.removeFromLeft(18));

    area.removeFromTop(20); // space for LED + pedal title

    // Bottom footswitch
    auto bottomArea = area.removeFromBottom(44);
    footswitchBtn.setBounds(bottomArea.reduced(16, 8));

    // Knobs grid (up to 4 knobs in 2x2 or 1xN)
    const int n = static_cast<int>(knobs.size());
    if (n == 0) return;

    if (n <= 2)
    {
        const int kw = area.getWidth() / n;
        for (int i = 0; i < n; ++i)
        {
            auto cell = area.removeFromLeft(kw);
            knobs[static_cast<size_t>(i)].label->setBounds(cell.removeFromTop(14));
            knobs[static_cast<size_t>(i)].slider->setBounds(cell.reduced(2));
        }
    }
    else
    {
        const int rowH = area.getHeight() / 2;
        auto r1 = area.removeFromTop(rowH);
        auto r2 = area;
        const int kw1 = r1.getWidth() / 2;
        for (int i = 0; i < 2; ++i)
        {
            auto cell = r1.removeFromLeft(kw1);
            knobs[static_cast<size_t>(i)].label->setBounds(cell.removeFromTop(13));
            knobs[static_cast<size_t>(i)].slider->setBounds(cell.reduced(1));
        }
        const int rem = n - 2;
        const int kw2 = r2.getWidth() / rem;
        for (int i = 2; i < n; ++i)
        {
            auto cell = r2.removeFromLeft(kw2);
            knobs[static_cast<size_t>(i)].label->setBounds(cell.removeFromTop(13));
            knobs[static_cast<size_t>(i)].slider->setBounds(cell.reduced(1));
        }
    }
}

} // namespace mcamp
