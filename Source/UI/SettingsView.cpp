#include "SettingsView.h"
#include "LookAndFeel_McAmp.h"
#include "Settings/AppSettings.h"
#include "Settings/UpdateChecker.h"

namespace mcamp
{

SettingsView::SettingsView(AudioEngine& audioEngineIn)
    : audioEngine(audioEngineIn)
{
    LocalizationManager::getInstance().addChangeListener(this);
    audioEngine.getDeviceManager().addChangeListener(this);

    titleLabel.setFont(juce::FontOptions(22.0f, juce::Font::bold));
    titleLabel.setColour(juce::Label::textColourId, Theme::textPrimary);
    addAndMakeVisible(titleLabel);

    auto setupSection = [this](juce::Label& lbl)
    {
        lbl.setFont(juce::FontOptions(15.0f, juce::Font::bold));
        lbl.setColour(juce::Label::textColourId, Theme::accentOrange);
        addAndMakeVisible(lbl);
    };

    auto setupFieldLabel = [this](juce::Label& lbl)
    {
        lbl.setFont(juce::FontOptions(13.0f));
        lbl.setColour(juce::Label::textColourId, Theme::textSecondary);
        addAndMakeVisible(lbl);
    };

    setupSection(audioSectionLabel);
    setupFieldLabel(driverLabel);
    setupFieldLabel(deviceLabel);
    setupFieldLabel(sampleRateLabel);
    setupFieldLabel(bufferSizeLabel);
    setupFieldLabel(inputChannelLabel);

    driverCombo.onChange = [this]
    {
        if (updatingAudioUi) return;
        const auto selected = driverCombo.getText();
        if (selected.isNotEmpty())
        {
            audioEngine.setAudioDeviceType(selected);
            refreshAudioControls();
        }
    };

    deviceCombo.onChange = [this] { if (!updatingAudioUi) applySelectedAudioSettings(); };
    sampleRateCombo.onChange = [this] { if (!updatingAudioUi) applySelectedAudioSettings(); };
    bufferSizeCombo.onChange = [this] { if (!updatingAudioUi) applySelectedAudioSettings(); };
    inputChannelCombo.onChange = [this] { if (!updatingAudioUi) applySelectedAudioSettings(); };

    addAndMakeVisible(driverCombo);
    addAndMakeVisible(deviceCombo);
    addAndMakeVisible(sampleRateCombo);
    addAndMakeVisible(bufferSizeCombo);
    addAndMakeVisible(inputChannelCombo);

    reconnectButton.onClick = [this]
    {
        audioEngine.reconnectDevices();
        refreshAudioControls();
    };
    addAndMakeVisible(reconnectButton);

    asioPanelButton.onClick = [this]
    {
        if (auto* dev = audioEngine.getDeviceManager().getCurrentAudioDevice())
        {
            if (dev->hasControlPanel())
                dev->showControlPanel();
        }
    };
    addAndMakeVisible(asioPanelButton);

    audioErrorLabel.setFont(juce::FontOptions(12.5f));
    audioErrorLabel.setColour(juce::Label::textColourId, Theme::meterRed);
    addAndMakeVisible(audioErrorLabel);

    // App section
    setupSection(appSectionLabel);
    setupFieldLabel(langLabel);
    langCombo.onChange = [this]
    {
        const int id = langCombo.getSelectedId();
        if (id == 1)
            AppSettings::getInstance().setLanguageCode("tr");
        else if (id == 2)
            AppSettings::getInstance().setLanguageCode("en");
    };
    addAndMakeVisible(langCombo);

    autoAudioToggle.setToggleState(AppSettings::getInstance().getAutoConnectAudio(), juce::dontSendNotification);
    autoAudioToggle.onClick = [this]
    {
        AppSettings::getInstance().setAutoConnectAudio(autoAudioToggle.getToggleState());
    };
    addAndMakeVisible(autoAudioToggle);

    setupFieldLabel(presetDirLabel);
    presetDirValue.setFont(juce::FontOptions(12.5f));
    presetDirValue.setColour(juce::Label::textColourId, Theme::textPrimary);
    presetDirValue.setText(AppSettings::getInstance().getPresetDirectory().getFullPathName(), juce::dontSendNotification);
    addAndMakeVisible(presetDirValue);

    presetDirBrowseButton.onClick = [this]
    {
        folderChooser = std::make_unique<juce::FileChooser>(
            tr("settings.preset_dir"),
            AppSettings::getInstance().getPresetDirectory());
        folderChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                                   [this](const juce::FileChooser& fc)
                                   {
                                       auto dir = fc.getResult();
                                       if (dir.isDirectory())
                                       {
                                           AppSettings::getInstance().setPresetDirectory(dir);
                                           presetDirValue.setText(dir.getFullPathName(), juce::dontSendNotification);
                                       }
                                   });
    };
    addAndMakeVisible(presetDirBrowseButton);

    setupSection(aboutHeaderLabel);
    aboutDescLabel.setFont(juce::FontOptions(13.0f));
    aboutDescLabel.setColour(juce::Label::textColourId, Theme::textSecondary);
    aboutDescLabel.setJustificationType(juce::Justification::topLeft);
    addAndMakeVisible(aboutDescLabel);

    checkUpdatesButton.onClick = [this]
    {
        updateStatusLabel.setText(tr("settings.checking_updates"), juce::dontSendNotification);
        openReleaseButton.setVisible(false);
        UpdateChecker::checkForUpdatesAsync([this, safeThis = juce::Component::SafePointer<SettingsView>(this)](const UpdateCheckResult& res)
        {
            if (safeThis == nullptr) return;
            if (!res.success)
            {
                updateStatusLabel.setColour(juce::Label::textColourId, Theme::meterRed);
                updateStatusLabel.setText(tr("settings.update_error", res.errorMessage), juce::dontSendNotification);
            }
            else if (res.updateAvailable)
            {
                latestReleaseUrl = res.downloadUrl;
                updateStatusLabel.setColour(juce::Label::textColourId, Theme::accentOrange);
                updateStatusLabel.setText(tr("settings.update_available", res.latestVersion), juce::dontSendNotification);
                openReleaseButton.setVisible(true);
            }
            else
            {
                updateStatusLabel.setColour(juce::Label::textColourId, Theme::meterGreen);
                updateStatusLabel.setText(tr("settings.up_to_date", MC_AMP_VERSION_STR), juce::dontSendNotification);
            }
        });
    };
    addAndMakeVisible(checkUpdatesButton);

    openReleaseButton.onClick = [this]
    {
        if (latestReleaseUrl.isNotEmpty())
            juce::URL(latestReleaseUrl).launchInDefaultBrowser();
    };
    addChildComponent(openReleaseButton);

    updateStatusLabel.setFont(juce::FontOptions(12.5f));
    updateStatusLabel.setColour(juce::Label::textColourId, Theme::textSecondary);
    addAndMakeVisible(updateStatusLabel);

    updateTexts();
    refreshAudioControls();
}

SettingsView::~SettingsView()
{
    audioEngine.getDeviceManager().removeChangeListener(this);
    LocalizationManager::getInstance().removeChangeListener(this);
}

void SettingsView::changeListenerCallback(juce::ChangeBroadcaster* source)
{
    if (source == &LocalizationManager::getInstance())
        updateTexts();
    else if (source == &audioEngine.getDeviceManager())
        refreshAudioControls();
}

void SettingsView::updateTexts()
{
    titleLabel.setText(tr("settings.title"), juce::dontSendNotification);
    audioSectionLabel.setText(tr("settings.audio_section"), juce::dontSendNotification);
    driverLabel.setText(tr("settings.driver_type"), juce::dontSendNotification);
    deviceLabel.setText(tr("settings.output_device") + " / " + tr("settings.input_device"), juce::dontSendNotification);
    sampleRateLabel.setText(tr("settings.sample_rate"), juce::dontSendNotification);
    bufferSizeLabel.setText(tr("settings.buffer_size"), juce::dontSendNotification);
    inputChannelLabel.setText(tr("settings.input_channels"), juce::dontSendNotification);
    reconnectButton.setButtonText(tr("settings.reconnect"));
    asioPanelButton.setButtonText(tr("settings.asio_panel"));

    appSectionLabel.setText(tr("settings.app_section"), juce::dontSendNotification);
    langLabel.setText(tr("settings.language"), juce::dontSendNotification);
    langCombo.clear(juce::dontSendNotification);
    langCombo.addItem(tr("settings.language_tr"), 1);
    langCombo.addItem(tr("settings.language_en"), 2);
    langCombo.setSelectedId(LocalizationManager::getInstance().getLanguage() == Language::Turkish ? 1 : 2,
                            juce::dontSendNotification);

    autoAudioToggle.setButtonText(tr("settings.auto_audio"));
    presetDirLabel.setText(tr("settings.preset_dir"), juce::dontSendNotification);
    presetDirBrowseButton.setButtonText(tr("common.browse"));
    aboutHeaderLabel.setText(tr("settings.about"), juce::dontSendNotification);
    aboutDescLabel.setText(tr("settings.about_desc"), juce::dontSendNotification);
    checkUpdatesButton.setButtonText(tr("settings.check_updates"));
    openReleaseButton.setButtonText(tr("settings.open_release"));
    audioErrorLabel.setText(audioEngine.getLastError(), juce::dontSendNotification);
    repaint();
}

void SettingsView::refreshAudioControls()
{
    updatingAudioUi = true;
    auto& dm = audioEngine.getDeviceManager();
    auto setup = dm.getAudioDeviceSetup();

    // Driver types
    driverCombo.clear(juce::dontSendNotification);
    const auto currentTypeName = dm.getCurrentAudioDeviceType();
    int selectedTypeIdx = 0;
    int idx = 1;
    for (auto* t : dm.getAvailableDeviceTypes())
    {
        driverCombo.addItem(t->getTypeName(), idx);
        if (t->getTypeName() == currentTypeName)
            selectedTypeIdx = idx;
        ++idx;
    }
    if (selectedTypeIdx > 0)
        driverCombo.setSelectedId(selectedTypeIdx, juce::dontSendNotification);

    // Devices
    deviceCombo.clear(juce::dontSendNotification);
    if (auto* currentType = dm.getCurrentDeviceTypeObject())
    {
        currentType->scanForDevices();
        auto names = currentType->getDeviceNames(false);
        int devIdx = 1;
        int selDev = 0;
        for (const auto& n : names)
        {
            deviceCombo.addItem(n, devIdx);
            if (n == setup.outputDeviceName || n == setup.inputDeviceName)
                selDev = devIdx;
            ++devIdx;
        }
        if (selDev > 0)
            deviceCombo.setSelectedId(selDev, juce::dontSendNotification);
        else if (!names.isEmpty())
            deviceCombo.setSelectedId(1, juce::dontSendNotification);
    }

    // Sample rates & Buffer sizes & Channels
    sampleRateCombo.clear(juce::dontSendNotification);
    bufferSizeCombo.clear(juce::dontSendNotification);
    inputChannelCombo.clear(juce::dontSendNotification);

    if (auto* dev = dm.getCurrentAudioDevice())
    {
        int srIdx = 1, selSr = 0;
        for (double sr : dev->getAvailableSampleRates())
        {
            sampleRateCombo.addItem(juce::String(static_cast<int>(sr)) + " Hz", srIdx);
            if (std::abs(sr - dev->getCurrentSampleRate()) < 1.0)
                selSr = srIdx;
            ++srIdx;
        }
        if (selSr > 0) sampleRateCombo.setSelectedId(selSr, juce::dontSendNotification);

        int bsIdx = 1, selBs = 0;
        for (int bs : dev->getAvailableBufferSizes())
        {
            bufferSizeCombo.addItem(juce::String(bs) + " samples", bsIdx);
            if (bs == dev->getCurrentBufferSizeSamples())
                selBs = bsIdx;
            ++bsIdx;
        }
        if (selBs > 0) bufferSizeCombo.setSelectedId(selBs, juce::dontSendNotification);

        auto inNames = dev->getInputChannelNames();
        inputChannelCombo.addItem("Mono (Ch 1)", 1);
        if (inNames.size() >= 2)
            inputChannelCombo.addItem("Stereo (Ch 1+2)", 2);
        const int activeInCount = setup.inputChannels.countNumberOfSetBits();
        inputChannelCombo.setSelectedId(activeInCount >= 2 && inNames.size() >= 2 ? 2 : 1, juce::dontSendNotification);

        asioPanelButton.setEnabled(dev->hasControlPanel());
    }
    else
    {
        asioPanelButton.setEnabled(false);
    }

    audioErrorLabel.setText(audioEngine.getLastError(), juce::dontSendNotification);
    updatingAudioUi = false;
}

void SettingsView::applySelectedAudioSettings()
{
    auto& dm = audioEngine.getDeviceManager();
    auto setup = dm.getAudioDeviceSetup();

    const auto devName = deviceCombo.getText();
    if (devName.isNotEmpty())
    {
        setup.outputDeviceName = devName;
        setup.inputDeviceName = devName;
    }

    const auto srText = sampleRateCombo.getText().upToFirstOccurrenceOf(" ", false, false);
    if (srText.isNotEmpty())
        setup.sampleRate = srText.getDoubleValue();

    const auto bsText = bufferSizeCombo.getText().upToFirstOccurrenceOf(" ", false, false);
    if (bsText.isNotEmpty())
        setup.bufferSize = bsText.getIntValue();

    setup.useDefaultInputChannels = false;
    setup.useDefaultOutputChannels = true;
    setup.inputChannels.clear();
    setup.inputChannels.setBit(0);
    if (inputChannelCombo.getSelectedId() == 2)
        setup.inputChannels.setBit(1);

    audioEngine.applyAudioSetup(setup);
    refreshAudioControls();
}

void SettingsView::paint(juce::Graphics& g)
{
    auto area = getLocalBounds().reduced(20);
    area.removeFromTop(42);

    auto leftCol = area.removeFromLeft((area.getWidth() - 16) / 2).toFloat();
    area.removeFromLeft(16);
    auto rightCol = area.toFloat();

    for (const auto& panel : { leftCol, rightCol })
    {
        g.setColour(Theme::bgPanel);
        g.fillRoundedRectangle(panel, 10.0f);
        g.setColour(Theme::borderSubtle);
        g.drawRoundedRectangle(panel, 10.0f, 1.0f);
    }
}

void SettingsView::resized()
{
    auto area = getLocalBounds().reduced(20);
    titleLabel.setBounds(area.removeFromTop(34));
    area.removeFromTop(8);

    auto leftCol = area.removeFromLeft((area.getWidth() - 16) / 2).reduced(18);
    area.removeFromLeft(16);
    auto rightCol = area.reduced(18);

    // Left: Audio
    audioSectionLabel.setBounds(leftCol.removeFromTop(26));
    leftCol.removeFromTop(10);

    auto placeRow = [](juce::Rectangle<int>& col, juce::Label& lbl, juce::Component& comp)
    {
        auto r = col.removeFromTop(30);
        lbl.setBounds(r.removeFromLeft(185));
        comp.setBounds(r);
        col.removeFromTop(10);
    };

    placeRow(leftCol, driverLabel, driverCombo);
    placeRow(leftCol, deviceLabel, deviceCombo);
    placeRow(leftCol, sampleRateLabel, sampleRateCombo);
    placeRow(leftCol, bufferSizeLabel, bufferSizeCombo);
    placeRow(leftCol, inputChannelLabel, inputChannelCombo);

    leftCol.removeFromTop(6);
    auto btnRow = leftCol.removeFromTop(34);
    reconnectButton.setBounds(btnRow.removeFromLeft(190));
    btnRow.removeFromLeft(10);
    asioPanelButton.setBounds(btnRow.removeFromLeft(180));

    leftCol.removeFromTop(10);
    audioErrorLabel.setBounds(leftCol.removeFromTop(42));

    // Right: Application
    appSectionLabel.setBounds(rightCol.removeFromTop(26));
    rightCol.removeFromTop(10);
    placeRow(rightCol, langLabel, langCombo);

    autoAudioToggle.setBounds(rightCol.removeFromTop(30));
    rightCol.removeFromTop(12);

    presetDirLabel.setBounds(rightCol.removeFromTop(22));
    auto dirRow = rightCol.removeFromTop(30);
    presetDirBrowseButton.setBounds(dirRow.removeFromRight(100));
    dirRow.removeFromRight(8);
    presetDirValue.setBounds(dirRow);

    rightCol.removeFromTop(24);
    aboutHeaderLabel.setBounds(rightCol.removeFromTop(24));
    rightCol.removeFromTop(6);
    aboutDescLabel.setBounds(rightCol.removeFromTop(64));
    rightCol.removeFromTop(8);
    auto updRow = rightCol.removeFromTop(32);
    checkUpdatesButton.setBounds(updRow.removeFromLeft(230));
    updRow.removeFromLeft(10);
    openReleaseButton.setBounds(updRow.removeFromLeft(180));
    rightCol.removeFromTop(6);
    updateStatusLabel.setBounds(rightCol.removeFromTop(24));
}

} // namespace mcamp
