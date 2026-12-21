#include "PlaceholderView.h"
#include "LookAndFeel_McAmp.h"
#include "Settings/AppSettings.h"

namespace mcamp
{

PlaceholderView::PlaceholderView(juce::String titleKeyIn, juce::String descKeyIn, bool showLangSelector)
    : titleKey(std::move(titleKeyIn)),
      descKey(std::move(descKeyIn)),
      hasLanguageSelector(showLangSelector)
{
    LocalizationManager::getInstance().addChangeListener(this);

    titleLabel.setFont(juce::FontOptions(22.0f, juce::Font::bold));
    titleLabel.setColour(juce::Label::textColourId, Theme::textPrimary);
    addAndMakeVisible(titleLabel);

    descLabel.setFont(juce::FontOptions(14.0f));
    descLabel.setColour(juce::Label::textColourId, Theme::textSecondary);
    descLabel.setJustificationType(juce::Justification::topLeft);
    addAndMakeVisible(descLabel);

    if (hasLanguageSelector)
    {
        langLabel.setFont(juce::FontOptions(14.0f, juce::Font::bold));
        langLabel.setColour(juce::Label::textColourId, Theme::textPrimary);
        addAndMakeVisible(langLabel);

        langCombo.onChange = [this]
        {
            const int id = langCombo.getSelectedId();
            if (id == 1)
                AppSettings::getInstance().setLanguageCode("tr");
            else if (id == 2)
                AppSettings::getInstance().setLanguageCode("en");
        };
        addAndMakeVisible(langCombo);
    }

    updateTexts();
}

PlaceholderView::~PlaceholderView()
{
    LocalizationManager::getInstance().removeChangeListener(this);
}

void PlaceholderView::changeListenerCallback(juce::ChangeBroadcaster*)
{
    updateTexts();
}

void PlaceholderView::updateTexts()
{
    titleLabel.setText(tr(titleKey), juce::dontSendNotification);
    descLabel.setText(tr(descKey), juce::dontSendNotification);

    if (hasLanguageSelector)
    {
        langLabel.setText(tr("settings.language"), juce::dontSendNotification);
        langCombo.clear(juce::dontSendNotification);
        langCombo.addItem(tr("settings.language_tr"), 1);
        langCombo.addItem(tr("settings.language_en"), 2);
        const auto current = LocalizationManager::getInstance().getLanguage();
        langCombo.setSelectedId(current == Language::Turkish ? 1 : 2, juce::dontSendNotification);
    }

    repaint();
}

void PlaceholderView::paint(juce::Graphics& g)
{
    auto panel = getLocalBounds().reduced(20).toFloat();
    g.setColour(Theme::bgPanel);
    g.fillRoundedRectangle(panel, 10.0f);
    g.setColour(Theme::borderSubtle);
    g.drawRoundedRectangle(panel, 10.0f, 1.0f);
}

void PlaceholderView::resized()
{
    auto area = getLocalBounds().reduced(38);
    titleLabel.setBounds(area.removeFromTop(34));
    area.removeFromTop(8);
    descLabel.setBounds(area.removeFromTop(48));

    if (hasLanguageSelector)
    {
        area.removeFromTop(16);
        auto row = area.removeFromTop(34);
        langLabel.setBounds(row.removeFromLeft(180));
        langCombo.setBounds(row.removeFromLeft(220));
    }
}

} // namespace mcamp
