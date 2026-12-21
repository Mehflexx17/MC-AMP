#include "MidiView.h"
#include "LookAndFeel_McAmp.h"

namespace mcamp
{

MidiView::MidiView(MidiController& midiControllerIn)
    : midiController(midiControllerIn)
{
    LocalizationManager::getInstance().addChangeListener(this);
    midiController.addChangeListener(this);

    titleLabel.setFont(juce::FontOptions(22.0f, juce::Font::bold));
    titleLabel.setColour(juce::Label::textColourId, Theme::textPrimary);
    addAndMakeVisible(titleLabel);

    auto setupLbl = [this](juce::Label& l)
    {
        l.setFont(juce::FontOptions(13.5f, juce::Font::bold));
        l.setColour(juce::Label::textColourId, Theme::textSecondary);
        addAndMakeVisible(l);
    };

    setupLbl(deviceLabel);
    deviceCombo.onChange = [this]
    {
        if (updatingUi) return;
        const int idx = deviceCombo.getSelectedId() - 1;
        auto devs = midiController.getAvailableDevices();
        if (idx >= 0 && idx < devs.size())
            midiController.openDevice(devs[idx].identifier);
        else
            midiController.closeDevice();
    };
    addAndMakeVisible(deviceCombo);

    refreshDevicesButton.onClick = [this] { refreshDevices(); };
    addAndMakeVisible(refreshDevicesButton);

    setupLbl(activityLabel);
    lastMsgLabel.setFont(juce::FontOptions(13.0f));
    lastMsgLabel.setColour(juce::Label::textColourId, Theme::textPrimary);
    addAndMakeVisible(lastMsgLabel);

    setupLbl(targetLabel);
    addAndMakeVisible(targetCombo);

    learnButton.onClick = [this]
    {
        if (midiController.isLearning())
        {
            midiController.cancelLearn();
        }
        else
        {
            const int id = targetCombo.getSelectedId();
            if (id >= 1)
                midiController.startLearn(static_cast<MidiTargetType>(id - 1));
        }
    };
    addAndMakeVisible(learnButton);

    clearAllButton.onClick = [this] { midiController.clearMappings(); };
    addAndMakeVisible(clearAllButton);

    mappingsHeaderLabel.setFont(juce::FontOptions(15.0f, juce::Font::bold));
    mappingsHeaderLabel.setColour(juce::Label::textColourId, Theme::accentOrange);
    addAndMakeVisible(mappingsHeaderLabel);

    updateTexts();
    refreshDevices();
    refreshMappings();
    startTimerHz(20);
}

MidiView::~MidiView()
{
    stopTimer();
    midiController.removeChangeListener(this);
    LocalizationManager::getInstance().removeChangeListener(this);
}

void MidiView::changeListenerCallback(juce::ChangeBroadcaster* source)
{
    if (source == &LocalizationManager::getInstance())
        updateTexts();
    else if (source == &midiController)
    {
        refreshMappings();
        updateTexts();
    }
}

void MidiView::updateTexts()
{
    updatingUi = true;
    titleLabel.setText(tr("midi.title"), juce::dontSendNotification);
    deviceLabel.setText(tr("midi.device"), juce::dontSendNotification);
    refreshDevicesButton.setButtonText(tr("settings.reconnect"));
    activityLabel.setText(tr("midi.activity"), juce::dontSendNotification);
    targetLabel.setText(tr("midi.target"), juce::dontSendNotification);
    learnButton.setButtonText(midiController.isLearning() ? tr("midi.learning") : tr("midi.learn"));
    learnButton.setToggleState(midiController.isLearning(), juce::dontSendNotification);
    clearAllButton.setButtonText(tr("midi.clear_all"));
    mappingsHeaderLabel.setText(tr("midi.mappings"), juce::dontSendNotification);

    const int prevTarget = targetCombo.getSelectedId();
    targetCombo.clear(juce::dontSendNotification);
    for (int i = 0; i <= static_cast<int>(MidiTargetType::CabBypass); ++i)
        targetCombo.addItem(MidiController::getTargetDisplayName(static_cast<MidiTargetType>(i)), i + 1);
    targetCombo.setSelectedId(prevTarget > 0 ? prevTarget : 1, juce::dontSendNotification);

    updatingUi = false;
    refreshMappings();
}

void MidiView::refreshDevices()
{
    updatingUi = true;
    deviceCombo.clear(juce::dontSendNotification);
    auto devs = midiController.getAvailableDevices();
    if (devs.isEmpty())
    {
        deviceCombo.addItem(tr("midi.no_devices"), 1);
        deviceCombo.setSelectedId(1, juce::dontSendNotification);
    }
    else
    {
        int sel = 0;
        for (int i = 0; i < devs.size(); ++i)
        {
            deviceCombo.addItem(devs[i].name, i + 1);
            if (devs[i].identifier == midiController.getCurrentDeviceId())
                sel = i + 1;
        }
        if (sel > 0)
            deviceCombo.setSelectedId(sel, juce::dontSendNotification);
    }
    updatingUi = false;
}

void MidiView::refreshMappings()
{
    mappingRows.clear();
    auto list = midiController.getMappings();
    for (int i = 0; i < static_cast<int>(list.size()); ++i)
    {
        const auto& m = list[static_cast<size_t>(i)];
        MappingRow row;
        row.infoLabel = std::make_unique<juce::Label>();
        row.infoLabel->setText(tr("midi.cc", juce::String(m.ccNumber)) + "  ->  " + MidiController::getTargetDisplayName(m.target),
                               juce::dontSendNotification);
        row.infoLabel->setFont(juce::FontOptions(13.5f));
        row.infoLabel->setColour(juce::Label::textColourId, Theme::textPrimary);
        addAndMakeVisible(*row.infoLabel);

        row.removeBtn = std::make_unique<juce::TextButton>(tr("common.remove"));
        row.removeBtn->onClick = [this, i] { midiController.removeMapping(i); };
        addAndMakeVisible(*row.removeBtn);

        mappingRows.push_back(std::move(row));
    }
    resized();
    repaint();
}

void MidiView::timerCallback()
{
    const auto msg = midiController.getLastMessageSummary();
    lastMsgLabel.setText(msg.isNotEmpty() ? msg : "-", juce::dontSendNotification);
    repaint(getWidth() - 120, 70, 80, 40);
}

void MidiView::paint(juce::Graphics& g)
{
    auto area = getLocalBounds().reduced(20);
    area.removeFromTop(42);

    auto topCard = area.removeFromTop(140).toFloat();
    g.setColour(Theme::bgPanel);
    g.fillRoundedRectangle(topCard, 10.0f);
    g.setColour(Theme::borderSubtle);
    g.drawRoundedRectangle(topCard, 10.0f, 1.0f);

    // Activity LED
    const bool active = midiController.wasRecentlyActive();
    auto led = juce::Rectangle<float>(topCard.getRight() - 34.0f, topCard.getY() + 20.0f, 14.0f, 14.0f);
    g.setColour(active ? Theme::meterGreen : Theme::bgDarkest);
    g.fillEllipse(led);
    g.setColour(Theme::borderStrong);
    g.drawEllipse(led, 1.0f);

    area.removeFromTop(14);
    auto bottomCard = area.toFloat();
    g.setColour(Theme::bgPanel);
    g.fillRoundedRectangle(bottomCard, 10.0f);
    g.setColour(Theme::borderSubtle);
    g.drawRoundedRectangle(bottomCard, 10.0f, 1.0f);
}

void MidiView::resized()
{
    auto area = getLocalBounds().reduced(20);
    titleLabel.setBounds(area.removeFromTop(34));
    area.removeFromTop(8);

    auto topCard = area.removeFromTop(140).reduced(18);
    auto r1 = topCard.removeFromTop(32);
    deviceLabel.setBounds(r1.removeFromLeft(160));
    deviceCombo.setBounds(r1.removeFromLeft(260));
    r1.removeFromLeft(10);
    refreshDevicesButton.setBounds(r1.removeFromLeft(180));
    r1.removeFromLeft(14);
    activityLabel.setBounds(r1.removeFromLeft(110));
    lastMsgLabel.setBounds(r1.removeFromLeft(180));

    topCard.removeFromTop(14);
    auto r2 = topCard.removeFromTop(34);
    targetLabel.setBounds(r2.removeFromLeft(160));
    targetCombo.setBounds(r2.removeFromLeft(260));
    r2.removeFromLeft(10);
    learnButton.setBounds(r2.removeFromLeft(180));
    r2.removeFromLeft(10);
    clearAllButton.setBounds(r2.removeFromLeft(180));

    area.removeFromTop(14);
    auto bottomCard = area.reduced(18);
    mappingsHeaderLabel.setBounds(bottomCard.removeFromTop(26));
    bottomCard.removeFromTop(8);

    for (auto& row : mappingRows)
    {
        auto r = bottomCard.removeFromTop(30);
        row.removeBtn->setBounds(r.removeFromRight(100));
        r.removeFromRight(8);
        row.infoLabel->setBounds(r);
        bottomCard.removeFromTop(6);
    }
}

} // namespace mcamp
