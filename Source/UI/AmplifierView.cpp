#include "AmplifierView.h"
#include "LookAndFeel_McAmp.h"
#include "PedalArt.h"
#include "GearCardButton.h"

namespace mcamp
{


AmplifierView::AmplifierView(AudioEngine& audioEngineIn, PresetManager& presetManagerIn)
    : audioEngine(audioEngineIn),
      presetManager(presetManagerIn)
{
    LocalizationManager::getInstance().addChangeListener(this);
    presetManager.addChangeListener(this);

    presetCombo.onChange = [this]
    {
        if (updatingUi) return;
        const int idx = presetCombo.getSelectedId() - 1;
        if (idx >= 0)
        {
            juce::String err;
            presetManager.loadPresetByIndex(idx, err);
            refreshFromEngine();
        }
    };
    addAndMakeVisible(presetCombo);

    stageAmpBtn.onClick = [this] { setStageMode(StageMode::AmpHead); };
    stagePedalBtn.onClick = [this] { setStageMode(StageMode::Pedalboard); };
    stageCabBtn.onClick = [this] { setStageMode(StageMode::CabinetMixer); };
    stageTunerBtn.onClick = [this] { setStageMode(StageMode::Tuner); };
    addAndMakeVisible(stageAmpBtn);
    addAndMakeVisible(stagePedalBtn);
    addAndMakeVisible(stageCabBtn);
    addAndMakeVisible(stageTunerBtn);

    autoGateBtn.onClick = [this]
    {
        const float threshDb = audioEngine.autoCalibrateNoiseGate();
        liveReadoutLabel.setText("Noise Gate: " + juce::String(threshDb, 1) + " dB", juce::dontSendNotification);
        rebuildPedalboard();
        rebuildSignalFlow();
    };
    addAndMakeVisible(autoGateBtn);

    liveReadoutLabel.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    liveReadoutLabel.setColour(juce::Label::textColourId, Theme::accentOrange);
    liveReadoutLabel.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(liveReadoutLabel);

    // Stage 1: Amp Head
    ampPrevBtn.onClick = [this]
    {
        const int cur = static_cast<int>(audioEngine.getAmplifier().getModel());
        audioEngine.getAmplifier().setModel(static_cast<AmpModel>((cur + 11) % 12));
        refreshFromEngine();
    };
    ampNextBtn.onClick = [this]
    {
        const int cur = static_cast<int>(audioEngine.getAmplifier().getModel());
        audioEngine.getAmplifier().setModel(static_cast<AmpModel>((cur + 1) % 12));
        refreshFromEngine();
    };
    addAndMakeVisible(ampPrevBtn);
    addAndMakeVisible(ampNextBtn);

    ampBypassBtn.setClickingTogglesState(true);
    ampBypassBtn.onClick = [this]
    {
        audioEngine.getAmplifier().setBypassed(ampBypassBtn.getToggleState());
        repaint();
    };
    addAndMakeVisible(ampBypassBtn);
    ampDynamicsBtn.setClickingTogglesState(true);
    ampDynamicsBtn.onClick = [this]
    {
        audioEngine.getAmplifier().setDynamicMode(ampDynamicsBtn.getToggleState());
    };
    addAndMakeVisible(ampDynamicsBtn);
    addAndMakeVisible(namControls);
    namControls.bind([this](const juce::File& file) { audioEngine.selectNam(file.getFullPathName()); },
                     [this] { return audioEngine.getNamStatus(); });
    addAndMakeVisible(parallelControls);
    parallelControls.bindIr([this](juce::String path) { audioEngine.getParallelRig().getCustomIr().select(std::move(path)); },
                            [this] { return audioEngine.getParallelRig().getCustomIr().getStatus(); });
    parallelControls.enable.onClick = [this]
    {
        audioEngine.getParallelRig().setEnabled(parallelControls.enable.getToggleState());
        repaint();
    };
    parallelControls.amp.onChange = [this]
    {
        audioEngine.getParallelRig().getAmp().setModel(static_cast<AmpModel>(juce::jmax(0, parallelControls.amp.getSelectedItemIndex())));
    };
    parallelControls.cab.onChange = [this] { audioEngine.getParallelRig().setCab(parallelControls.cab.getSelectedItemIndex()); };
    parallelControls.blend.onValueChange = [this] { audioEngine.getParallelRig().setMix(static_cast<float>(parallelControls.blend.getValue())); };

    for (int i = 0; i < 6; ++i)
    {
        auto& k = ampKnobs[static_cast<size_t>(i)];
        k.label.setFont(juce::FontOptions(12.0f, juce::Font::bold));
        k.label.setColour(juce::Label::textColourId, juce::Colours::white);
        k.label.setColour(juce::Label::backgroundColourId, juce::Colour(0xFF1A1610));
        k.label.setJustificationType(juce::Justification::centred);
        addAndMakeVisible(k.label);

        k.slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 58, 18);
        k.slider.setRange(0.0, 10.0, 0.1);
        k.slider.onValueChange = [this, i]
        {
            if (updatingUi) return;
            const float val = static_cast<float>(ampKnobs[static_cast<size_t>(i)].slider.getValue());
            auto& amp = audioEngine.getAmplifier();
            switch (i)
            {
                case 0: amp.setGain(val); break;
                case 1: amp.setBass(val); break;
                case 2: amp.setMiddle(val); break;
                case 3: amp.setTreble(val); break;
                case 4: amp.setPresence(val); break;
                case 5: amp.setMaster(val); break;
                default: break;
            }
            liveReadoutLabel.setText(ampKnobs[static_cast<size_t>(i)].label.getText() + ": " + juce::String(val, 1),
                                     juce::dontSendNotification);
        };
        addAndMakeVisible(k.slider);
    }

    // Stage 2: Pedalboard
    pedalboardViewport.setViewedComponent(&pedalboardContainer, false);
    pedalboardViewport.setScrollBarsShown(true, true);
    addChildComponent(pedalboardViewport);

    emptyPedalboardLabel.setFont(juce::FontOptions(14.0f, juce::Font::bold));
    emptyPedalboardLabel.setColour(juce::Label::textColourId, juce::Colours::white.withAlpha(0.7f));
    emptyPedalboardLabel.setJustificationType(juce::Justification::centred);
    addChildComponent(emptyPedalboardLabel);

    // Stage 3: Cabinet & Mixer
    cabBypassBtn.setClickingTogglesState(true);
    cabBypassBtn.onClick = [this]
    {
        audioEngine.getCabinet().setBypassed(cabBypassBtn.getToggleState());
        repaint();
    };
    addChildComponent(cabBypassBtn);

    loadIrBtn.onClick = [this]
    {
        irChooser = std::make_unique<juce::FileChooser>(tr("cab.load_ir"), juce::File(), "*.wav");
        irChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                               [this](const juce::FileChooser& fc)
                               {
                                   auto f = fc.getResult();
                                   if (f.existsAsFile())
                                   {
                                       juce::String err;
                                       if (!audioEngine.getCabinet().loadImpulseResponse(f, err))
                                           cabStatusLabel.setText(err, juce::dontSendNotification);
                                       else
                                           refreshFromEngine();
                                   }
                               });
    };
    addChildComponent(loadIrBtn);

    cabStatusLabel.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    cabStatusLabel.setColour(juce::Label::textColourId, Theme::textPrimary);
    addChildComponent(cabStatusLabel);
    speakerDriverChoice.addItemList({ "Brit V30", "Green 25", "Cream 65", "Alnico Blue", "US Jensen", "Modern 75" }, 1);
    speakerDriverChoice.onChange = [this]
    {
        audioEngine.getCabinet().setSpeakerDriver(speakerDriverChoice.getSelectedId() - 1);
        refreshFromEngine();
    };
    addChildComponent(speakerDriverChoice);

    auto setupMixKnob = [this](KnobUnit& k, double min, double max, double val, const juce::String& suffix)
    {
        k.label.setFont(juce::FontOptions(12.0f, juce::Font::bold));
        k.label.setColour(juce::Label::textColourId, Theme::textSecondary);
        k.label.setJustificationType(juce::Justification::centred);
        addChildComponent(k.label);

        k.slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 68, 20);
        k.slider.setRange(min, max, 0.5);
        k.slider.setValue(val, juce::dontSendNotification);
        k.slider.setTextValueSuffix(suffix);
        addChildComponent(k.slider);
    };

    const char* micNames[4] = { "Dyn 57", "Cond 414", "Rib 121", "Tube 47" };
    for (int m = 0; m < 4; ++m)
    {
        micModelButtons[static_cast<size_t>(m)] = std::make_unique<juce::TextButton>(micNames[m]);
        auto* btn = micModelButtons[static_cast<size_t>(m)].get();
        btn->onClick = [this, m]
        {
            audioEngine.getCabinet().setMicModel(static_cast<MicModel>(m));
            refreshFromEngine();
        };
        addChildComponent(*btn);
    }

    setupMixKnob(micAxisKnob, 0.0, 100.0, 25.0, " %");
    micAxisKnob.slider.onValueChange = [this]
    {
        if (!updatingUi)
        {
            audioEngine.getCabinet().setMicAxis(static_cast<float>(micAxisKnob.slider.getValue() / 100.0));
            repaint();
        }
    };

    setupMixKnob(micDistKnob, 0.0, 100.0, 15.0, " %");
    micDistKnob.slider.onValueChange = [this]
    {
        if (!updatingUi)
        {
            audioEngine.getCabinet().setMicDistance(static_cast<float>(micDistKnob.slider.getValue() / 100.0));
            repaint();
        }
    };

    setupMixKnob(roomMixKnob, 0.0, 100.0, 15.0, " %");
    roomMixKnob.slider.onValueChange = [this]
    {
        if (!updatingUi)
            audioEngine.getCabinet().setRoomMix(static_cast<float>(roomMixKnob.slider.getValue() / 100.0));
    };

    setupMixKnob(cabLevelKnob, 0.0, 150.0, 100.0, " %");
    cabLevelKnob.slider.onValueChange = [this]
    {
        if (!updatingUi)
            audioEngine.getCabinet().setLevel(static_cast<float>(cabLevelKnob.slider.getValue() / 100.0));
    };

    setupMixKnob(inputGainKnob, -24.0, 24.0, 0.0, " dB");
    inputGainKnob.slider.onValueChange = [this]
    {
        if (!updatingUi)
            audioEngine.setInputGainDb(static_cast<float>(inputGainKnob.slider.getValue()));
    };

    setupMixKnob(outputGainKnob, -24.0, 24.0, 0.0, " dB");
    outputGainKnob.slider.onValueChange = [this]
    {
        if (!updatingUi)
            audioEngine.setOutputGainDb(static_cast<float>(outputGainKnob.slider.getValue()));
    };

    setupMixKnob(masterVolKnob, 0.0, 100.0, 75.0, " %");
    masterVolKnob.slider.onValueChange = [this]
    {
        if (!updatingUi)
            audioEngine.setMasterVolume(static_cast<float>(masterVolKnob.slider.getValue() / 100.0));
    };

    // Signal Flow Amp & Cab nodes
    flowAmpBtn.onClick = [this] { setStageMode(StageMode::AmpHead); setGearTab(GearTab::Amps); };
    flowCabBtn.onClick = [this] { setStageMode(StageMode::CabinetMixer); setGearTab(GearTab::Cabs); };
    addAndMakeVisible(flowAmpBtn);
    addAndMakeVisible(flowCabBtn);
    flowAmpBtn.isChainNode = true;
    flowCabBtn.isChainNode = true;

    // Backing Track (MP3/WAV) & WAV Recorder Transport Bar
    loadBackingBtn.onClick = [this]
    {
        backingChooser = std::make_unique<juce::FileChooser>(tr("studio.load_backing"), juce::File(), "*.wav;*.mp3;*.flac;*.aiff");
        backingChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                    [this](const juce::FileChooser& fc)
                                    {
                                        auto f = fc.getResult();
                                        if (f.existsAsFile())
                                        {
                                            juce::String err;
                                            if (!audioEngine.loadBackingTrack(f, err))
                                                liveReadoutLabel.setText(err, juce::dontSendNotification);
                                            else
                                                liveReadoutLabel.setText(f.getFileName(), juce::dontSendNotification);
                                        }
                                    });
    };
    addAndMakeVisible(loadBackingBtn);

    playBackingBtn.onClick = [this]
    {
        if (audioEngine.hasBackingTrack())
            audioEngine.setBackingPlaying(!audioEngine.isBackingPlaying());
    };
    addAndMakeVisible(playBackingBtn);

    stopBackingBtn.onClick = [this] { audioEngine.stopBackingTrack(); };
    addAndMakeVisible(stopBackingBtn);

    loopBackingBtn.setToggleState(true, juce::dontSendNotification);
    loopBackingBtn.onClick = [this]
    {
        audioEngine.setBackingLooping(!audioEngine.isBackingLooping());
        loopBackingBtn.setToggleState(audioEngine.isBackingLooping(), juce::dontSendNotification);
    };
    addAndMakeVisible(loopBackingBtn);

    backingInfoLabel.setFont(juce::FontOptions(11.5f, juce::Font::bold));
    backingInfoLabel.setColour(juce::Label::textColourId, Theme::textSecondary);
    addAndMakeVisible(backingInfoLabel);

    backingVolSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    backingVolSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    backingVolSlider.setRange(0.0, 150.0, 1.0);
    backingVolSlider.setValue(75.0, juce::dontSendNotification);
    backingVolSlider.onValueChange = [this]
    {
        audioEngine.setBackingVolume(static_cast<float>(backingVolSlider.getValue() / 100.0));
    };
    addAndMakeVisible(backingVolSlider);

    recBtn.onClick = [this]
    {
        if (audioEngine.isRecording())
        {
            audioEngine.stopRecording();
            recBtn.setToggleState(false, juce::dontSendNotification);
            recBtn.setButtonText(tr("studio.rec_start"));
            liveReadoutLabel.setText(tr("studio.rec_saved", audioEngine.getLastRecordedFile().getFileName()),
                                     juce::dontSendNotification);
        }
        else
        {
            auto defaultDir = juce::File::getSpecialLocation(juce::File::userMusicDirectory).getChildFile("MC AMP");
            defaultDir.createDirectory();
            auto defaultFile = defaultDir.getChildFile("MC_AMP_" + juce::Time::getCurrentTime().formatted("%Y%m%d_%H%M%S") + ".wav");
            recChooser = std::make_unique<juce::FileChooser>(tr("studio.rec_start"), defaultFile, "*.wav");
            recChooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                                    [this](const juce::FileChooser& fc)
                                    {
                                        auto f = fc.getResult();
                                        if (f != juce::File())
                                        {
                                            juce::String err;
                                            if (audioEngine.startRecording(f, err))
                                            {
                                                recBtn.setToggleState(true, juce::dontSendNotification);
                                                recBtn.setButtonText(tr("studio.rec_stop"));
                                            }
                                            else
                                            {
                                                liveReadoutLabel.setText(err, juce::dontSendNotification);
                                            }
                                        }
                                    });
        }
    };
    addAndMakeVisible(recBtn);

    recTimerLabel.setFont(juce::FontOptions(12.5f, juce::Font::bold));
    recTimerLabel.setColour(juce::Label::textColourId, Theme::textPrimary);
    recTimerLabel.setJustificationType(juce::Justification::centred);
    recTimerLabel.setText("00:00", juce::dontSendNotification);
    addAndMakeVisible(recTimerLabel);

    // Right Gear Browser
    gearSearchEditor.onTextChange = [this] { rebuildGearBrowser(); };
    addAndMakeVisible(gearSearchEditor);

    tabAmpsBtn.onClick = [this] { setGearTab(GearTab::Amps); };
    tabPedalsBtn.onClick = [this] { setGearTab(GearTab::Pedals); };
    tabCabsBtn.onClick = [this] { setGearTab(GearTab::Cabs); };
    tabSpeakersBtn.onClick = [this] { setGearTab(GearTab::Speakers); };
    addAndMakeVisible(tabAmpsBtn);
    addAndMakeVisible(tabPedalsBtn);
    addAndMakeVisible(tabCabsBtn);
    addAndMakeVisible(tabSpeakersBtn);

    gearViewport.setViewedComponent(&gearGridContainer, false);
    gearViewport.setScrollBarsShown(true, false);
    addAndMakeVisible(gearViewport);

    updateTexts();
    setStageMode(StageMode::AmpHead);
    setGearTab(GearTab::Amps);
    refreshFromEngine();
    // UI status does not need audio-rate refresh. A lower cadence avoids
    // rebuilding text/layout and repainting the large studio canvas 25 times
    // per second while keeping the tuner and recorder responsive.
    startTimerHz(10);
}

AmplifierView::~AmplifierView()
{
    stopTimer();
    presetManager.removeChangeListener(this);
    LocalizationManager::getInstance().removeChangeListener(this);
}

void AmplifierView::timerCallback()
{
    if (namControls.isShowing())
        namControls.refresh();

    if (stageMode == StageMode::Tuner)
    {
        audioEngine.getTuner().updatePitch();
        repaint();
    }

    auto fmtSec = [](double s)
    {
        const int tot = juce::jmax(0, static_cast<int>(s));
        return juce::String(tot / 60).paddedLeft('0', 2) + ":" + juce::String(tot % 60).paddedLeft('0', 2);
    };

    if (audioEngine.hasBackingTrack())
    {
        const auto playText = audioEngine.isBackingPlaying() ? "||" : ">";
        if (playBackingBtn.getButtonText() != playText)
            playBackingBtn.setButtonText(playText);
        playBackingBtn.setToggleState(audioEngine.isBackingPlaying(), juce::dontSendNotification);
        const auto backingText = audioEngine.getBackingTrackName() + "  "
                               + fmtSec(audioEngine.getBackingPositionSeconds()) + " / "
                               + fmtSec(audioEngine.getBackingDurationSeconds());
        if (backingInfoLabel.getText() != backingText)
            backingInfoLabel.setText(backingText, juce::dontSendNotification);
    }
    else
    {
        playBackingBtn.setButtonText(">");
        playBackingBtn.setToggleState(false, juce::dontSendNotification);
        const auto noBacking = tr("studio.no_backing");
        if (backingInfoLabel.getText() != noBacking)
            backingInfoLabel.setText(noBacking, juce::dontSendNotification);
    }

    if (audioEngine.isRecording())
    {
        recTimerLabel.setColour(juce::Label::textColourId, Theme::meterRed);
        const auto recText = "REC " + fmtSec(audioEngine.getRecordedSeconds());
        if (recTimerLabel.getText() != recText)
            recTimerLabel.setText(recText, juce::dontSendNotification);
    }
    else
    {
        recTimerLabel.setColour(juce::Label::textColourId, Theme::textSecondary);
        if (recTimerLabel.getText() != "00:00")
            recTimerLabel.setText("00:00", juce::dontSendNotification);
    }
}

void AmplifierView::changeListenerCallback(juce::ChangeBroadcaster* source)
{
    if (source == &LocalizationManager::getInstance())
        updateTexts();
    else if (source == &presetManager)
        refreshFromEngine();
}

void AmplifierView::setStageMode(StageMode mode)
{
    stageMode = mode;
    stageAmpBtn.setToggleState(mode == StageMode::AmpHead, juce::dontSendNotification);
    stagePedalBtn.setToggleState(mode == StageMode::Pedalboard, juce::dontSendNotification);
    stageCabBtn.setToggleState(mode == StageMode::CabinetMixer, juce::dontSendNotification);
    stageTunerBtn.setToggleState(mode == StageMode::Tuner, juce::dontSendNotification);

    const bool isAmp = (mode == StageMode::AmpHead);
    const bool isPed = (mode == StageMode::Pedalboard);
    const bool isCab = (mode == StageMode::CabinetMixer);

    ampPrevBtn.setVisible(isAmp);
    ampNextBtn.setVisible(isAmp);
    ampBypassBtn.setVisible(isAmp);
    ampDynamicsBtn.setVisible(isAmp);
    parallelControls.setVisible(isAmp);
    namControls.setVisible(isAmp);
    for (auto& k : ampKnobs)
    {
        k.label.setVisible(isAmp);
        k.slider.setVisible(isAmp);
    }

    pedalboardViewport.setVisible(isPed);
    emptyPedalboardLabel.setVisible(isPed && audioEngine.getEffectsChain().getNumEffects() == 0);

    cabBypassBtn.setVisible(isCab);
    loadIrBtn.setVisible(isCab);
    cabStatusLabel.setVisible(isCab);
    for (auto& mb : micModelButtons)
        mb->setVisible(isCab);
    for (auto* k : { &micAxisKnob, &micDistKnob, &roomMixKnob, &cabLevelKnob, &inputGainKnob, &outputGainKnob, &masterVolKnob })
    {
        k->label.setVisible(isCab);
        k->slider.setVisible(isCab);
    }

    resized();
    repaint();
}

void AmplifierView::setGearTab(GearTab tab)
{
    gearTab = tab;
    tabAmpsBtn.setToggleState(tab == GearTab::Amps, juce::dontSendNotification);
    tabPedalsBtn.setToggleState(tab == GearTab::Pedals, juce::dontSendNotification);
    tabCabsBtn.setToggleState(tab == GearTab::Cabs, juce::dontSendNotification);
    tabSpeakersBtn.setToggleState(tab == GearTab::Speakers, juce::dontSendNotification);
    rebuildGearBrowser();
}

void AmplifierView::updateTexts()
{
    stageAmpBtn.setButtonText(tr("studio.stage_amp"));
    stagePedalBtn.setButtonText(tr("studio.stage_pedals"));
    stageCabBtn.setButtonText(tr("studio.stage_cab"));
    stageTunerBtn.setButtonText(tr("studio.stage_tuner"));
    autoGateBtn.setButtonText(tr("studio.auto_gate"));

    loadBackingBtn.setButtonText(tr("studio.load_backing"));
    loopBackingBtn.setButtonText(tr("studio.loop"));
    recBtn.setButtonText(audioEngine.isRecording() ? tr("studio.rec_stop") : tr("studio.rec_start"));

    ampBypassBtn.setButtonText(tr("common.bypass"));
    ampDynamicsBtn.setButtonText(tr("amp.dynamics"));
    ampKnobs[0].label.setText(tr("amp.gain"), juce::dontSendNotification);
    ampKnobs[1].label.setText(tr("amp.bass"), juce::dontSendNotification);
    ampKnobs[2].label.setText(tr("amp.middle"), juce::dontSendNotification);
    ampKnobs[3].label.setText(tr("amp.treble"), juce::dontSendNotification);
    ampKnobs[4].label.setText(tr("amp.presence"), juce::dontSendNotification);
    ampKnobs[5].label.setText(tr("amp.master"), juce::dontSendNotification);

    emptyPedalboardLabel.setText(tr("fx.empty_chain"), juce::dontSendNotification);

    cabBypassBtn.setButtonText(tr("common.bypass"));
    loadIrBtn.setButtonText(tr("cab.load_ir"));
    micAxisKnob.label.setText(tr("cab.mic_axis"), juce::dontSendNotification);
    micDistKnob.label.setText(tr("cab.mic_distance"), juce::dontSendNotification);
    roomMixKnob.label.setText(tr("cab.room_mix"), juce::dontSendNotification);
    cabLevelKnob.label.setText(tr("cab.level"), juce::dontSendNotification);
    inputGainKnob.label.setText(tr("home.input_gain"), juce::dontSendNotification);
    outputGainKnob.label.setText(tr("home.output_gain"), juce::dontSendNotification);
    masterVolKnob.label.setText(tr("home.master_volume"), juce::dontSendNotification);

    gearSearchEditor.setTextToShowWhenEmpty(tr("common.search"), Theme::textMuted);
    tabAmpsBtn.setButtonText(tr("studio.tab_amps"));
    tabPedalsBtn.setButtonText(tr("studio.tab_pedals"));
    tabCabsBtn.setButtonText(tr("studio.tab_cabs"));
    tabSpeakersBtn.setButtonText("HOPARLÖRLER");

    rebuildGearBrowser();
    refreshFromEngine();
}

void AmplifierView::rebuildGearBrowser()
{
    gearCards.clear();
    const auto q = gearSearchEditor.getText().trim().toLowerCase();

    auto addCard = [this](const juce::String& label, GearCardButton::Kind kind, int model, juce::Colour accent, bool active, std::function<void()> onClick)
    {
        auto btn = std::make_unique<GearCardButton>(label, kind, model, accent);
        btn->dragId = juce::String(static_cast<int>(kind)) + ":" + juce::String(model);
        btn->setToggleState(active, juce::dontSendNotification);
        btn->onClick = std::move(onClick);
        gearGridContainer.addAndMakeVisible(*btn);
        gearCards.push_back(std::move(btn));
    };

    if (gearTab == GearTab::Amps)
    {
        const char* keys[12] = {
            "amp.model.clean", "amp.model.twin_jazz", "amp.model.blackface_clean",
            "amp.model.crunch", "amp.model.blues_tweed", "amp.model.ac30_chime",
            "amp.model.classic_rock", "amp.model.british_80s", "amp.model.plexi_lead",
            "amp.model.high_gain", "amp.model.recto_heavy", "amp.model.modern_metal"
        };
        const juce::Colour cols[12] = {
            juce::Colour(0xFFC0C8D4), juce::Colour(0xFF9FB3C8), juce::Colour(0xFF8AA8C7),
            juce::Colour(0xFFD4AF63), juce::Colour(0xFFC98B3B), juce::Colour(0xFFB85D3B),
            juce::Colour(0xFFD4AF63), juce::Colour(0xFFB99347), juce::Colour(0xFFC79C42),
            juce::Colour(0xFFC83E2B), juce::Colour(0xFFB8292F), juce::Colour(0xFFE04819)
        };
        const int cur = static_cast<int>(audioEngine.getAmplifier().getModel());
        for (int i = 0; i < 12; ++i)
        {
            const auto title = tr(keys[i]);
            if (q.isEmpty() || title.toLowerCase().contains(q))
            {
                addCard(title, GearCardButton::Kind::Amp, i, cols[i], i == cur, [this, i]
                {
                    audioEngine.getAmplifier().setModel(static_cast<AmpModel>(i));
                    setStageMode(StageMode::AmpHead);
                    refreshFromEngine();
                });
            }
        }
    }
    else if (gearTab == GearTab::Pedals)
    {
        for (int i = 0; i <= static_cast<int>(EffectType::TapeEcho); ++i)
        {
            const auto type = static_cast<EffectType>(i);
            const auto title = tr(getEffectNameKey(type));
            if (q.isEmpty() || title.toLowerCase().contains(q))
            {
                const juce::Colour col = (i % 3 == 0) ? Theme::accentOrange : (i % 3 == 1 ? juce::Colour(0xFF2E7D32) : juce::Colour(0xFF1E5F9E));
                addCard("+ " + title, GearCardButton::Kind::Pedal, i, col, false, [this, i]
                {
                    selectedChainIndex = audioEngine.getEffectsChain().addEffect(static_cast<EffectType>(i));
                    setStageMode(StageMode::Pedalboard);
                    rebuildPedalboard();
                    rebuildSignalFlow();
                });
            }
        }
    }
    else if (gearTab == GearTab::Cabs)
    {
        const char* cabKeys[10] = {
            "cab.builtin_1x12", "cab.builtin_1x12_tweed", "cab.builtin_1x12_alnico",
            "cab.builtin_2x12", "cab.builtin_2x12_boutique", "cab.builtin_2x12_jazz",
            "cab.builtin_4x12_classic", "cab.builtin_4x12_green", "cab.builtin_4x12_metal",
            "cab.builtin_4x12_modern"
        };
        const int cur = static_cast<int>(audioEngine.getCabinet().getSelectedCabinet());
        for (int i = 0; i < 10; ++i)
        {
            const auto title = tr(cabKeys[i]);
            if (q.isEmpty() || title.toLowerCase().contains(q))
            {
                addCard(title, GearCardButton::Kind::Cab, i, Theme::accentOrange, i == cur, [this, i]
                {
                    audioEngine.getCabinet().selectBuiltinCabinet(static_cast<BuiltinCabinet>(i));
                    setStageMode(StageMode::CabinetMixer);
                    refreshFromEngine();
                });
            }
        }
    }
    else
    {
        static const char* speakerNames[] = { "Brit V30", "Green 25", "Cream 65", "Alnico Blue" };
        static const char* micNames[] = { "D57", "C414", "R121", "Tube 47" };
        const int selectedSpeaker = audioEngine.getCabinet().getMicSpeaker();
        const int count = juce::jlimit(1, 4, CabinetSimulator::speakerCount(audioEngine.getCabinet().getSelectedCabinet()));
        for (int i = 0; i < count; ++i)
        {
            const auto title = juce::String(speakerNames[i]) + "  •  " + micNames[static_cast<int>(audioEngine.getCabinet().getMicModel())];
            if (q.isEmpty() || title.toLowerCase().contains(q))
                addCard(title, GearCardButton::Kind::Cab, i, Theme::accentOrange, i == selectedSpeaker, [this, i]
                {
                    audioEngine.getCabinet().setMicSpeaker(i);
                    setStageMode(StageMode::CabinetMixer);
                    refreshFromEngine();
                });
        }
    }

    const int w = juce::jmax(220, gearViewport.getWidth() - 14);
    const int cardW = (w - 14) / 2;
    const int cardH = 62;
    const int rows = (static_cast<int>(gearCards.size()) + 1) / 2;
    gearGridContainer.setSize(w, juce::jmax(200, rows * (cardH + 8) + 8));

    for (size_t i = 0; i < gearCards.size(); ++i)
    {
        const int r = static_cast<int>(i / 2);
        const int c = static_cast<int>(i % 2);
        gearCards[i]->setBounds(4 + c * (cardW + 6), 4 + r * (cardH + 8), cardW, cardH);
    }
}

void AmplifierView::rebuildPedalboard()
{
    pedalComponents.clear();
    auto& chain = audioEngine.getEffectsChain();
    const int n = chain.getNumEffects();
    emptyPedalboardLabel.setVisible(stageMode == StageMode::Pedalboard && n == 0);

    for (int i = 0; i < n; ++i)
    {
        auto* fx = chain.getEffect(i);
        auto pedal = std::make_unique<StompboxPedalComponent>(
            *fx, i, n, (i == selectedChainIndex),
            [this]
            {
                rebuildPedalboard();
                rebuildSignalFlow();
            },
            [this](int idx)
            {
                selectedChainIndex = idx;
                rebuildPedalboard();
                rebuildSignalFlow();
            },
            [this](int from, int to)
            {
                if (audioEngine.getEffectsChain().moveEffect(from, to))
                {
                    selectedChainIndex = to;
                    rebuildPedalboard();
                    rebuildSignalFlow();
                }
            },
            [this](int idx)
            {
                audioEngine.getEffectsChain().removeEffect(idx);
                selectedChainIndex = juce::jmin(selectedChainIndex, audioEngine.getEffectsChain().getNumEffects() - 1);
                rebuildPedalboard();
                rebuildSignalFlow();
            });
        pedalboardContainer.addAndMakeVisible(*pedal);
        pedalComponents.push_back(std::move(pedal));
    }

    const int pedalW = 148;
    const int gap = 12;
    const int viewH = 420;
    const int totalW = juce::jmax(pedalboardViewport.getWidth(), n * (pedalW + gap) + gap);
    pedalboardContainer.setSize(totalW, viewH);

    int x = gap;
    for (auto& p : pedalComponents)
    {
        p->setBounds(x, 6, pedalW, viewH - 12);
        x += pedalW + gap;
    }
}

void AmplifierView::rebuildSignalFlow()
{
    flowPedalButtons.clear();
    auto& chain = audioEngine.getEffectsChain();
    const int n = chain.getNumEffects();

    for (int i = 0; i < n; ++i)
    {
        auto* fx = chain.getEffect(i);
        auto btn = std::make_unique<GearCardButton>(tr(fx->getNameKey()), GearCardButton::Kind::Pedal,
                                                    static_cast<int>(fx->getType()), Theme::accentOrange);
        btn->isChainNode = true;
        btn->dragId = "chain:" + juce::String(i);
        btn->setToggleState(!fx->isBypassed(), juce::dontSendNotification);
        btn->onClick = [this, i]
        {
            selectedChainIndex = i;
            setStageMode(StageMode::Pedalboard);
            setGearTab(GearTab::Pedals);
            rebuildPedalboard();
        };
        addAndMakeVisible(*btn);
        flowPedalButtons.push_back(std::move(btn));
    }

    const char* ampKeys[12] = {
        "amp.model.clean", "amp.model.twin_jazz", "amp.model.blackface_clean",
        "amp.model.crunch", "amp.model.blues_tweed", "amp.model.ac30_chime",
        "amp.model.classic_rock", "amp.model.british_80s", "amp.model.plexi_lead",
        "amp.model.high_gain", "amp.model.recto_heavy", "amp.model.modern_metal"
    };
    const int ampIdx = juce::jlimit(0, 11, static_cast<int>(audioEngine.getAmplifier().getModel()));
    flowAmpBtn.setButtonText(tr(ampKeys[ampIdx]));
    flowAmpBtn.setToggleState(!audioEngine.getAmplifier().isBypassed(), juce::dontSendNotification);

    const char* cabKeys[10] = {
        "cab.builtin_1x12", "cab.builtin_1x12_tweed", "cab.builtin_1x12_alnico",
        "cab.builtin_2x12", "cab.builtin_2x12_boutique", "cab.builtin_2x12_jazz",
        "cab.builtin_4x12_classic", "cab.builtin_4x12_green", "cab.builtin_4x12_metal",
        "cab.builtin_4x12_modern"
    };
    const auto cabType = audioEngine.getCabinet().getSelectedCabinet();
    flowCabBtn.setButtonText(cabType == BuiltinCabinet::CustomIR
                                 ? audioEngine.getCabinet().getCustomIrFile().getFileNameWithoutExtension()
                                 : tr(cabKeys[juce::jlimit(0, 9, static_cast<int>(cabType))]));
    flowCabBtn.setToggleState(!audioEngine.getCabinet().isBypassed(), juce::dontSendNotification);

    resized();
    repaint();
}

void AmplifierView::refreshFromEngine()
{
    updatingUi = true;

    presetCombo.clear(juce::dontSendNotification);
    auto all = presetManager.getAllPresets();
    int sel = 0;
    for (int i = 0; i < static_cast<int>(all.size()); ++i)
    {
        presetCombo.addItem(all[static_cast<size_t>(i)].name, i + 1);
        if (all[static_cast<size_t>(i)].name == presetManager.getCurrentPresetName())
            sel = i + 1;
    }
    if (sel > 0) presetCombo.setSelectedId(sel, juce::dontSendNotification);

    const auto& amp = audioEngine.getAmplifier();
    ampBypassBtn.setToggleState(amp.isBypassed(), juce::dontSendNotification);
    ampDynamicsBtn.setToggleState(amp.getDynamicMode(), juce::dontSendNotification);
    auto& branch = audioEngine.getParallelRig();
    parallelControls.enable.setToggleState(branch.isEnabled(), juce::dontSendNotification);
    parallelControls.amp.setSelectedItemIndex(static_cast<int>(branch.getAmp().getModel()), juce::dontSendNotification);
    parallelControls.cab.setSelectedItemIndex(branch.getCab(), juce::dontSendNotification);
    parallelControls.blend.setValue(branch.getMix(), juce::dontSendNotification);
    ampKnobs[0].slider.setValue(amp.getGain(), juce::dontSendNotification);
    ampKnobs[1].slider.setValue(amp.getBass(), juce::dontSendNotification);
    ampKnobs[2].slider.setValue(amp.getMiddle(), juce::dontSendNotification);
    ampKnobs[3].slider.setValue(amp.getTreble(), juce::dontSendNotification);
    ampKnobs[4].slider.setValue(amp.getPresence(), juce::dontSendNotification);
    ampKnobs[5].slider.setValue(amp.getMaster(), juce::dontSendNotification);

    const auto& cab = audioEngine.getCabinet();
    cabBypassBtn.setToggleState(cab.isBypassed(), juce::dontSendNotification);
    const int mm = static_cast<int>(cab.getMicModel());
    for (int i = 0; i < 4; ++i)
        micModelButtons[static_cast<size_t>(i)]->setToggleState(i == mm, juce::dontSendNotification);
    micAxisKnob.slider.setValue(cab.getMicAxis() * 100.0, juce::dontSendNotification);
    micDistKnob.slider.setValue(cab.getMicDistance() * 100.0, juce::dontSendNotification);
    roomMixKnob.slider.setValue(cab.getRoomMix() * 100.0, juce::dontSendNotification);
    cabLevelKnob.slider.setValue(cab.getLevel() * 100.0, juce::dontSendNotification);
    inputGainKnob.slider.setValue(audioEngine.getInputGainDb(), juce::dontSendNotification);
    outputGainKnob.slider.setValue(audioEngine.getOutputGainDb(), juce::dontSendNotification);
    masterVolKnob.slider.setValue(audioEngine.getMasterVolume() * 100.0, juce::dontSendNotification);

    const char* cabKeys[10] = {
        "cab.builtin_1x12", "cab.builtin_1x12_tweed", "cab.builtin_1x12_alnico",
        "cab.builtin_2x12", "cab.builtin_2x12_boutique", "cab.builtin_2x12_jazz",
        "cab.builtin_4x12_classic", "cab.builtin_4x12_green", "cab.builtin_4x12_metal",
        "cab.builtin_4x12_modern"
    };
    cabStatusLabel.setText(cab.getSelectedCabinet() == BuiltinCabinet::CustomIR
                               ? tr("cab.custom_ir", cab.getCustomIrFile().getFileName())
                               : tr(cabKeys[juce::jlimit(0, 9, static_cast<int>(cab.getSelectedCabinet()))]),
                           juce::dontSendNotification);
    speakerDriverChoice.setSelectedId(cab.getSpeakerDriver() + 1, juce::dontSendNotification);

    updatingUi = false;
    rebuildGearBrowser();
    rebuildPedalboard();
    rebuildSignalFlow();
}

void AmplifierView::paint(juce::Graphics& g)
{
    auto area = getLocalBounds().reduced(10);

    // Right Gear Browser Panel
    auto rightBrowser = area.removeFromRight(268).toFloat();
    g.setColour(Theme::bgPanel);
    g.fillRoundedRectangle(rightBrowser, 8.0f);
    g.setColour(Theme::borderSubtle);
    g.drawRoundedRectangle(rightBrowser, 8.0f, 1.0f);

    area.removeFromRight(10);
    area.removeFromTop(38); // top studio strip

    // Bottom Signal Flow Box + Transport Bar
    auto transportBar = area.removeFromBottom(36).toFloat();
    area.removeFromBottom(6);
    auto flowBox = area.removeFromBottom(112).toFloat();
    area.removeFromBottom(6);

    // Upper Stage Box
    auto stageBox = area.toFloat();
    g.setColour(juce::Colour(0xFF0C0E12));
    g.fillRoundedRectangle(stageBox, 10.0f);

    if (stageMode == StageMode::AmpHead)
    {
        auto head = stageBox.reduced(16.0f, 14.0f);
        // 3D drop shadow + top leather handle
        g.setColour(juce::Colours::black.withAlpha(0.65f));
        g.fillRoundedRectangle(head.translated(4.0f, 7.0f), 12.0f);
        g.setColour(juce::Colour(0xFF282B32));
        g.fillRoundedRectangle(head.getCentreX() - 65.0f, head.getY() - 8.0f, 130.0f, 10.0f, 4.0f);

        // 3D Leather/Tolex outer cabinet with beveled edges
        juce::ColourGradient tolexGrad(juce::Colour(0xFF22252C), head.getX(), head.getY(),
                                       juce::Colour(0xFF101216), head.getX(), head.getBottom(), false);
        g.setGradientFill(tolexGrad);
        g.fillRoundedRectangle(head, 12.0f);
        g.setColour(Theme::borderStrong);
        g.drawRoundedRectangle(head, 12.0f, 2.0f);

        // 3D Corner Protectors
        g.setColour(juce::Colour(0xFF2C313A));
        g.fillRoundedRectangle(head.getX(), head.getY(), 22.0f, 22.0f, 4.0f);
        g.fillRoundedRectangle(head.getRight() - 22.0f, head.getY(), 22.0f, 22.0f, 4.0f);
        g.fillRoundedRectangle(head.getX(), head.getBottom() - 22.0f, 22.0f, 22.0f, 4.0f);
        g.fillRoundedRectangle(head.getRight() - 22.0f, head.getBottom() - 22.0f, 22.0f, 22.0f, 4.0f);

        // 3D Recessed Grille Cloth + Glowing Vacuum Tubes
        auto grille = head.reduced(14.0f, 12.0f).withTrimmedBottom(head.getHeight() * 0.42f);
        g.setColour(juce::Colour(0xFF0D0F13));
        g.fillRoundedRectangle(grille, 6.0f);
        if (!audioEngine.getAmplifier().isBypassed())
        {
            for (int t = 0; t < 4; ++t)
            {
                const float tx = grille.getX() + 42.0f + t * 34.0f;
                const float ty = grille.getBottom() - 26.0f;
                g.setColour(Theme::accentOrange.withAlpha(0.22f));
                g.fillEllipse(tx - 6.0f, ty - 4.0f, 22.0f, 26.0f);
                g.setColour(Theme::accentOrange.withAlpha(0.75f));
                g.fillRoundedRectangle(tx, ty, 10.0f, 18.0f, 3.0f);
            }
        }
        g.setColour(juce::Colours::white.withAlpha(0.04f));
        for (float y = grille.getY() + 4.0f; y < grille.getBottom(); y += 4.0f)
            g.drawHorizontalLine(static_cast<int>(y), grille.getX() + 4.0f, grille.getRight() - 4.0f);

        // Big Center MC AMP Script Emblem
        const char* ampKeys[12] = {
            "amp.model.clean", "amp.model.twin_jazz", "amp.model.blackface_clean",
            "amp.model.crunch", "amp.model.blues_tweed", "amp.model.ac30_chime",
            "amp.model.classic_rock", "amp.model.british_80s", "amp.model.plexi_lead",
            "amp.model.high_gain", "amp.model.recto_heavy", "amp.model.modern_metal"
        };
        const int ampIdx = juce::jlimit(0, 11, static_cast<int>(audioEngine.getAmplifier().getModel()));
        g.setColour(juce::Colours::white.withAlpha(0.92f));
        g.setFont(juce::FontOptions(28.0f, juce::Font::bold));
        g.drawText("MC AMP  -  " + tr(ampKeys[ampIdx]).toUpperCase(), grille, juce::Justification::centred, false);

        // Brushed Gold/Brass Control Faceplate
        auto plate = head.reduced(14.0f, 12.0f).withTrimmedTop(grille.getHeight() + 8.0f);
        juce::ColourGradient goldGrad(juce::Colour(0xFFD4AF63), plate.getX(), plate.getY(),
                                      juce::Colour(0xFF9E7B36), plate.getX(), plate.getBottom(), false);
        g.setGradientFill(goldGrad);
        g.fillRoundedRectangle(plate, 6.0f);
        g.setColour(juce::Colour(0xFF4A3814));
        g.drawRoundedRectangle(plate, 6.0f, 1.5f);

        // Red Power Jewel Light on left of faceplate
        const bool ampOn = !audioEngine.getAmplifier().isBypassed();
        auto pwr = juce::Rectangle<float>(plate.getX() + 18.0f, plate.getCentreY() - 14.0f, 22.0f, 28.0f);
        g.setColour(ampOn ? juce::Colour(0xFFFF2A1F) : juce::Colour(0xFF4A1210));
        g.fillRoundedRectangle(pwr, 4.0f);
        g.setColour(juce::Colours::black);
        g.drawRoundedRectangle(pwr, 4.0f, 1.5f);

        // Input Jack + Plug on right of faceplate
        auto jack = juce::Rectangle<float>(plate.getRight() - 42.0f, plate.getCentreY() - 10.0f, 20.0f, 20.0f);
        g.setColour(juce::Colour(0xFF22252A));
        g.fillEllipse(jack);
        g.setColour(juce::Colours::silver);
        g.drawEllipse(jack, 2.5f);
    }
    else if (stageMode == StageMode::Pedalboard)
    {
        // Wood-floor Pedalboard backdrop
        auto wood = stageBox.reduced(6.0f);
        juce::ColourGradient woodGrad(juce::Colour(0xFF5C3E28), wood.getX(), wood.getY(),
                                      juce::Colour(0xFF382315), wood.getX(), wood.getBottom(), false);
        g.setGradientFill(woodGrad);
        g.fillRoundedRectangle(wood, 8.0f);

        g.setColour(juce::Colours::black.withAlpha(0.18f));
        for (float y = wood.getY() + 18.0f; y < wood.getBottom(); y += 26.0f)
            g.drawHorizontalLine(static_cast<int>(y), wood.getX() + 4.0f, wood.getRight() - 4.0f);
    }
    else if (stageMode == StageMode::CabinetMixer)
    {
        // 3D Studio Room + Cabinet + Draggable Microphone Stage
        auto cabVisual = stageBox.reduced(14.0f).removeFromLeft(stageBox.getWidth() * 0.44f);
        cab3dStageRect = cabVisual;

        // 3D Studio wall & perspective floor grid
        juce::ColourGradient studioGrad(juce::Colour(0xFF1A1D24), cabVisual.getX(), cabVisual.getY(),
                                        juce::Colour(0xFF0A0C10), cabVisual.getX(), cabVisual.getBottom(), false);
        g.setGradientFill(studioGrad);
        g.fillRoundedRectangle(cabVisual, 8.0f);

        g.setColour(juce::Colours::white.withAlpha(0.06f));
        const float floorY = cabVisual.getBottom() - cabVisual.getHeight() * 0.28f;
        for (int i = 0; i <= 6; ++i)
        {
            const float xTop = cabVisual.getX() + 20.0f + i * (cabVisual.getWidth() - 40.0f) / 6.0f;
            const float xBot = cabVisual.getX() + i * cabVisual.getWidth() / 6.0f;
            g.drawLine(xTop, floorY, xBot, cabVisual.getBottom(), 1.0f);
        }
        g.drawHorizontalLine(static_cast<int>(floorY), cabVisual.getX(), cabVisual.getRight());

        // 3D Speaker Cabinet Box
        auto cabBox = cabVisual.reduced(28.0f, 22.0f);
        g.setColour(juce::Colours::black.withAlpha(0.6f));
        g.fillRoundedRectangle(cabBox.translated(6.0f, 8.0f), 8.0f);
        g.setColour(juce::Colour(0xFF1E222A));
        g.fillRoundedRectangle(cabBox, 8.0f);
        g.setColour(Theme::borderStrong);
        g.drawRoundedRectangle(cabBox, 8.0f, 2.0f);

        const int selected = audioEngine.getCabinet().getMicSpeaker();
        int speakerIndex = 0;
        speakerBounds.fill({});
        auto draw3dCone = [&g, this, selected, &speakerIndex](juce::Rectangle<float> r)
        {
            speakerBounds[static_cast<size_t>(speakerIndex)] = r;
            const bool active = speakerIndex++ == selected;
            const auto center = r.getCentre();
            juce::ColourGradient cone(juce::Colour(0xff282b2d), center.x, center.y,
                                      juce::Colour(0xff090a0b), r.getRight(), r.getBottom(), true);
            g.setGradientFill(cone);
            g.fillEllipse(r);
            g.setColour(active ? Theme::accentOrange : juce::Colour(0xff41454a));
            g.drawEllipse(r.reduced(2.0f), active ? 2.5f : 1.5f);
            g.setColour(juce::Colour(0xFF1C2027));
            g.fillEllipse(r.reduced(r.getWidth() * 0.14f));
            g.setColour(juce::Colour(0xFF0D0F12));
            g.fillEllipse(r.reduced(r.getWidth() * 0.36f));
        };

        const auto cabType = audioEngine.getCabinet().getSelectedCabinet();
        const int speakers = CabinetSimulator::speakerCount(cabType);
        if (speakers == 1)
        {
            const float sz = juce::jmin(cabBox.getWidth(), cabBox.getHeight()) * 0.76f;
            draw3dCone(juce::Rectangle<float>(cabBox.getCentreX() - sz * 0.5f, cabBox.getCentreY() - sz * 0.5f, sz, sz));
        }
        else if (speakers == 2)
        {
            const float sz = juce::jmin(cabBox.getHeight() * 0.65f, (cabBox.getWidth() - 16.0f) * 0.5f);
            draw3dCone(juce::Rectangle<float>(cabBox.getCentreX() - sz - 4.0f, cabBox.getCentreY() - sz * 0.5f, sz, sz));
            draw3dCone(juce::Rectangle<float>(cabBox.getCentreX() + 4.0f, cabBox.getCentreY() - sz * 0.5f, sz, sz));
        }
        else
        {
            const float sz = juce::jmin(cabBox.getHeight() * 0.43f, (cabBox.getWidth() - 16.0f) * 0.5f);
            for (int row = 0; row < 2; ++row)
                for (int col = 0; col < 2; ++col)
                {
                    const float sx = cabBox.getCentreX() + (col == 0 ? -sz - 3.0f : 3.0f);
                    const float sy = cabBox.getCentreY() + (row == 0 ? -sz - 2.0f : 2.0f);
                    draw3dCone(juce::Rectangle<float>(sx, sy, sz, sz));
                }
        }

        // Interactive 3D Microphone Capsule & Stand
        const float ax = audioEngine.getCabinet().getMicAxis();
        const float dt = audioEngine.getCabinet().getMicDistance();
        const auto speaker = speakerBounds[static_cast<size_t>(selected)];
        const auto anchor = speaker.getCentre();
        const float micX = anchor.x + ax * speaker.getWidth() * 0.45f;
        const float micY = anchor.y + dt * speaker.getHeight() * 0.45f;

        // Sound cone / laser grid
        g.setColour(Theme::accentOrange.withAlpha(0.28f));
        g.drawLine(micX, micY, anchor.x, anchor.y, 1.5f);

        // Mic stand pole
        g.setColour(juce::Colour(0xFF7D8590));
        g.drawLine(micX, micY + 8.0f, micX, cabVisual.getBottom() - 6.0f, 3.0f);

        // Mic capsule head
        g.setColour(Theme::accentOrange);
        g.fillEllipse(micX - 8.0f, micY - 8.0f, 16.0f, 16.0f);
        g.setColour(juce::Colours::white);
        g.drawEllipse(micX - 8.0f, micY - 8.0f, 16.0f, 16.0f, 1.5f);

        g.setColour(Theme::borderSubtle);
        g.drawRoundedRectangle(cabVisual, 8.0f, 1.0f);
    }
    else
    {
        // Stage 4: Real-Time Guitar Tuner
        const auto& tuner = audioEngine.getTuner();
        const auto note = tuner.getNoteName();
        const float cents = tuner.getCents();
        const float freq = tuner.getFrequencyHz();
        const bool active = tuner.getMidiNote() >= 0;
        const bool inTune = active && std::abs(cents) <= 5.0f;

        auto tBox = stageBox.reduced(30.0f, 20.0f);
        g.setColour(juce::Colour(0xFF13161C));
        g.fillRoundedRectangle(tBox, 10.0f);
        g.setColour(inTune ? Theme::meterGreen : Theme::borderStrong);
        g.drawRoundedRectangle(tBox, 10.0f, 1.5f);

        // Big Note Display
        g.setColour(inTune ? Theme::meterGreen : (active ? Theme::accentOrange : Theme::textMuted));
        g.setFont(juce::FontOptions(64.0f, juce::Font::bold));
        g.drawText(note, tBox.withTrimmedBottom(tBox.getHeight() * 0.42f), juce::Justification::centred, false);

        // Frequency & Cents readout
        g.setColour(Theme::textSecondary);
        g.setFont(juce::FontOptions(15.0f, juce::Font::bold));
        const juce::String sub = active
            ? (juce::String(freq, 1) + " Hz   |   " + (cents >= 0 ? "+" : "") + juce::String(cents, 1) + " cents")
            : tr("studio.tuner_play");
        g.drawText(sub, tBox.withTrimmedTop(tBox.getHeight() * 0.48f).removeFromTop(26.0f), juce::Justification::centred, false);

        // LED Tuning Meter Bar (-50 to +50 cents)
        auto meterBar = tBox.withTrimmedTop(tBox.getHeight() * 0.68f).removeFromTop(24.0f).reduced(60.0f, 0.0f);
        const int numLeds = 21;
        const float ledW = (meterBar.getWidth() - (numLeds - 1) * 4.0f) / numLeds;
        const int activeLed = active ? juce::jlimit(0, numLeds - 1, static_cast<int>(std::round(((cents + 50.0f) / 100.0f) * (numLeds - 1)))) : -1;
        for (int i = 0; i < numLeds; ++i)
        {
            auto ledRect = juce::Rectangle<float>(meterBar.getX() + i * (ledW + 4.0f), meterBar.getY(), ledW, meterBar.getHeight());
            const bool isCenter = (i == numLeds / 2);
            juce::Colour col = Theme::bgDarkest;
            if (i == activeLed)
                col = isCenter ? Theme::meterGreen : Theme::accentOrange;
            else if (isCenter)
                col = Theme::meterGreen.withAlpha(0.25f);
            g.setColour(col);
            g.fillRoundedRectangle(ledRect, 3.0f);
        }
    }

    g.setColour(Theme::borderSubtle);
    g.drawRoundedRectangle(stageBox, 10.0f, 1.0f);

    // Bottom Signal Flow Routing Diagram with orange & blue cables
    g.setColour(juce::Colour(0xFF0B0D10));
    g.fillRoundedRectangle(flowBox, 8.0f);
    g.setColour(Theme::borderSubtle);
    g.drawRoundedRectangle(flowBox, 8.0f, 1.0f);

    if (audioEngine.getParallelRig().isEnabled())
        ParallelControls::drawBranch(g, flowBox.withTrimmedTop(flowBox.getHeight() - 21.0f).reduced(18.0f, 0.0f));
    drawGearCable(g, flowBox.reduced(18.0f, 0.0f));


    // Transport / Backing Track / Recording Studio Bar
    g.setColour(Theme::bgPanel);
    g.fillRoundedRectangle(transportBar, 6.0f);
    g.setColour(Theme::borderSubtle);
    g.drawRoundedRectangle(transportBar, 6.0f, 1.0f);
}

void AmplifierView::resized()
{
    auto area = getLocalBounds().reduced(10);

    // Right Gear Browser
    auto rightBrowser = area.removeFromRight(268).reduced(10);
    gearSearchEditor.setBounds(rightBrowser.removeFromTop(28));
    rightBrowser.removeFromTop(6);
    auto tabRow = rightBrowser.removeFromTop(28);
    auto tabCells = tabRow;
    const int cellW = tabRow.getWidth() / 4;
    tabAmpsBtn.setBounds(tabCells.removeFromLeft(cellW).reduced(1));
    tabPedalsBtn.setBounds(tabCells.removeFromLeft(cellW).reduced(1));
    tabCabsBtn.setBounds(tabCells.removeFromLeft(cellW).reduced(1));
    tabSpeakersBtn.setBounds(tabCells.reduced(1));
    rightBrowser.removeFromTop(8);
    gearViewport.setBounds(rightBrowser);
    rebuildGearBrowser();

    area.removeFromRight(10);

    // Top Studio Strip: Preset + Stage Switcher + Auto Gate + Live Value
    auto topStrip = area.removeFromTop(30);
    presetCombo.setBounds(topStrip.removeFromLeft(168));
    topStrip.removeFromLeft(6);
    stageAmpBtn.setBounds(topStrip.removeFromLeft(98));
    topStrip.removeFromLeft(4);
    stagePedalBtn.setBounds(topStrip.removeFromLeft(96));
    topStrip.removeFromLeft(4);
    stageCabBtn.setBounds(topStrip.removeFromLeft(108));
    topStrip.removeFromLeft(4);
    stageTunerBtn.setBounds(topStrip.removeFromLeft(98));
    topStrip.removeFromLeft(6);
    autoGateBtn.setBounds(topStrip.removeFromLeft(116));
    liveReadoutLabel.setBounds(topStrip);

    area.removeFromTop(8);

    // Bottom Transport / Backing Track / Recording Bar
    auto tBar = area.removeFromBottom(36).reduced(6, 4);
    loadBackingBtn.setBounds(tBar.removeFromLeft(130));
    tBar.removeFromLeft(4);
    playBackingBtn.setBounds(tBar.removeFromLeft(34));
    tBar.removeFromLeft(3);
    stopBackingBtn.setBounds(tBar.removeFromLeft(34));
    tBar.removeFromLeft(3);
    loopBackingBtn.setBounds(tBar.removeFromLeft(56));
    tBar.removeFromLeft(6);
    backingVolSlider.setBounds(tBar.removeFromLeft(78));
    tBar.removeFromLeft(6);
    recTimerLabel.setBounds(tBar.removeFromRight(76));
    tBar.removeFromRight(4);
    recBtn.setBounds(tBar.removeFromRight(74));
    tBar.removeFromRight(6);
    backingInfoLabel.setBounds(tBar);

    area.removeFromBottom(6);

    // Bottom Signal Flow Nodes
    chainDropArea = area.removeFromBottom(112);
    auto flowBox = chainDropArea.reduced(16, 12);
    area.removeFromBottom(6);

    const int nodes = static_cast<int>(flowPedalButtons.size()) + 2;
    const int gap = 5;
    const int nodeW = juce::jlimit(16, 108, (flowBox.getWidth() - gap * (nodes - 1)) / nodes);
    const int nodeH = 44;
    const int ny = flowBox.getCentreY() - nodeH / 2;
    int nx = flowBox.getX();
    const auto place = [&](juce::Button& button)
    {
        button.setBounds(nx, ny, nodeW, nodeH);
        nx += nodeW + gap;
    };
    auto& chain = audioEngine.getEffectsChain();
    const auto placeStage = [&](EffectStage stage)
    {
        for (size_t i = 0; i < flowPedalButtons.size(); ++i)
            if (const auto* fx = chain.getEffect(static_cast<int>(i)); fx != nullptr && fx->getStage() == stage)
                place(*flowPedalButtons[i]);
    };
    placeStage(EffectStage::Input);
    place(flowAmpBtn);
    placeStage(EffectStage::Loop);
    place(flowCabBtn);
    placeStage(EffectStage::Rack);

    // Upper Stage Area
    if (stageMode == StageMode::AmpHead)
    {
        auto head = area.reduced(24, 18);
        auto topSwitch = head.removeFromTop(28);
        ampPrevBtn.setBounds(topSwitch.removeFromLeft(30));
        ampNextBtn.setBounds(topSwitch.removeFromRight(30));
        topSwitch.removeFromRight(8);
        ampDynamicsBtn.setBounds(topSwitch.removeFromRight(106));
        parallelControls.setBounds(topSwitch.withSizeKeepingCentre(juce::jmin(405, topSwitch.getWidth()), topSwitch.getHeight()));
        auto namRow = head.removeFromTop(28);
        namControls.setBounds(namRow.withSizeKeepingCentre(juce::jmin(440, namRow.getWidth()), namRow.getHeight()));

        head.removeFromTop(head.getHeight() * 0.45f);
        auto plate = head.reduced(56, 4);
        ampBypassBtn.setBounds(plate.removeFromRight(84).reduced(0, 14));
        plate.removeFromRight(10);
        const int kw = (plate.getWidth() - 30) / 6;
        for (int i = 0; i < 6; ++i)
        {
            auto col = plate.removeFromLeft(kw);
            ampKnobs[static_cast<size_t>(i)].label.setBounds(col.removeFromTop(18));
            ampKnobs[static_cast<size_t>(i)].slider.setBounds(col);
            plate.removeFromLeft(6);
        }
    }
    else if (stageMode == StageMode::Pedalboard)
    {
        auto floor = area.reduced(12, 12);
        pedalboardViewport.setBounds(floor);
        emptyPedalboardLabel.setBounds(floor);
        const int n = static_cast<int>(pedalComponents.size());
        const int pedalW = 148;
        const int gap = 12;
        const int viewH = 420;
        const int totalW = juce::jmax(floor.getWidth(), n * (pedalW + gap) + gap);
        pedalboardContainer.setSize(totalW, viewH);
        int x = gap;
        for (auto& p : pedalComponents)
        {
            p->setBounds(x, 6, pedalW, viewH - 12);
            x += pedalW + gap;
        }
    }
    else if (stageMode == StageMode::CabinetMixer)
    {
        auto mixArea = area.reduced(16);
        mixArea.removeFromLeft(static_cast<int>(area.getWidth() * 0.45f));
        auto topR = mixArea.removeFromTop(28);
        cabStatusLabel.setBounds(topR.removeFromLeft(185));
        speakerDriverChoice.setBounds(topR.removeFromLeft(145));
        loadIrBtn.setBounds(topR.removeFromLeft(130));
        cabBypassBtn.setBounds(topR.removeFromRight(80));
        mixArea.removeFromTop(8);

        auto micRow = mixArea.removeFromTop(26);
        const int mw = (micRow.getWidth() - 12) / 4;
        for (int m = 0; m < 4; ++m)
        {
            micModelButtons[static_cast<size_t>(m)]->setBounds(micRow.removeFromLeft(mw));
            micRow.removeFromLeft(4);
        }
        mixArea.removeFromTop(10);

        const int rowH = (mixArea.getHeight() - 8) / 2;
        auto r1 = mixArea.removeFromTop(rowH);
        mixArea.removeFromTop(8);
        auto r2 = mixArea;

        auto placeKnob = [](juce::Rectangle<int> col, KnobUnit& k)
        {
            k.label.setBounds(col.removeFromTop(16));
            k.slider.setBounds(col);
        };

        const int kw1 = (r1.getWidth() - 18) / 4;
        for (auto* k : { &micAxisKnob, &micDistKnob, &roomMixKnob, &cabLevelKnob })
        {
            placeKnob(r1.removeFromLeft(kw1), *k);
            r1.removeFromLeft(6);
        }

        const int kw2 = (r2.getWidth() - 12) / 3;
        for (auto* k : { &inputGainKnob, &outputGainKnob, &masterVolKnob })
        {
            placeKnob(r2.removeFromLeft(kw2), *k);
            r2.removeFromLeft(6);
        }
    }
}

bool AmplifierView::isInterestedInDragSource(const SourceDetails& details)
{
    return dynamic_cast<GearCardButton*>(details.sourceComponent.get()) != nullptr;
}

void AmplifierView::itemDropped(const SourceDetails& details)
{
    if (!chainDropArea.contains(details.localPosition) || !isInterestedInDragSource(details))
        return;

    const auto id = details.description.toString();
    const int model = id.fromFirstOccurrenceOf(":", false, false).getIntValue();
    auto& chain = audioEngine.getEffectsChain();
    const int x = details.localPosition.x;
    const auto stage = x < flowAmpBtn.getBounds().getCentreX() ? EffectStage::Input
                     : x < flowCabBtn.getBounds().getCentreX() ? EffectStage::Loop
                                                              : EffectStage::Rack;
    int boundary = chain.getNumEffects();
    for (size_t index = 0; index < flowPedalButtons.size(); ++index)
    {
        const auto* fx = chain.getEffect(static_cast<int>(index));
        if (fx == nullptr || fx->getStage() != stage)
            continue;
        if (x < flowPedalButtons[index]->getBounds().getCentreX())
        {
            boundary = static_cast<int>(index);
            break;
        }
        boundary = static_cast<int>(index) + 1;
    }
    if (id.startsWith("chain:"))
    {
        const int destination = boundary > model ? boundary - 1 : boundary;
        if (chain.moveEffect(model, destination, stage))
        {
            selectedChainIndex = destination;
            rebuildPedalboard();
            rebuildSignalFlow();
        }
        return;
    }
    switch (static_cast<GearCardButton::Kind>(id.getIntValue()))
    {
        case GearCardButton::Kind::Amp:
            audioEngine.getAmplifier().setModel(static_cast<AmpModel>(model));
            setStageMode(StageMode::AmpHead);
            break;
        case GearCardButton::Kind::Cab:
            audioEngine.getCabinet().selectBuiltinCabinet(static_cast<BuiltinCabinet>(model));
            setStageMode(StageMode::CabinetMixer);
            break;
        case GearCardButton::Kind::Pedal:
        {
            const int added = chain.addEffect(static_cast<EffectType>(model));
            selectedChainIndex = juce::jmin(boundary, added);
            chain.moveEffect(added, selectedChainIndex, stage);
            setStageMode(StageMode::Pedalboard);
            break;
        }
    }
    refreshFromEngine();
}

void AmplifierView::mouseDown(const juce::MouseEvent& e)
{
    if (stageMode != StageMode::CabinetMixer || !cab3dStageRect.contains(e.position))
        return;
    for (size_t i = 0; i < speakerBounds.size(); ++i)
    {
        if (!speakerBounds[i].contains(e.position))
            continue;
        audioEngine.getCabinet().setMicSpeaker(static_cast<int>(i));
        repaint();
        return;
    }
    handleMicStageDrag(e.position);
}

void AmplifierView::mouseDrag(const juce::MouseEvent& e)
{
    if (stageMode == StageMode::CabinetMixer && cab3dStageRect.contains(e.position))
        handleMicStageDrag(e.position);
}

void AmplifierView::handleMicStageDrag(juce::Point<float> pos)
{
    const auto speaker = speakerBounds[static_cast<size_t>(audioEngine.getCabinet().getMicSpeaker())];
    if (speaker.isEmpty())
        return;
    const float ax = juce::jlimit(0.0f, 1.0f, (pos.x - speaker.getCentreX()) / (speaker.getWidth() * 0.45f));
    const float dt = juce::jlimit(0.0f, 1.0f, (pos.y - speaker.getCentreY()) / (speaker.getHeight() * 0.45f));

    audioEngine.getCabinet().setMicAxis(ax);
    audioEngine.getCabinet().setMicDistance(dt);
    micAxisKnob.slider.setValue(ax * 100.0, juce::dontSendNotification);
    micDistKnob.slider.setValue(dt * 100.0, juce::dontSendNotification);
    liveReadoutLabel.setText("Mic: " + juce::String(ax * 100.0f, 1) + "% / " + juce::String(dt * 100.0f, 1) + "%",
                             juce::dontSendNotification);
    repaint();
}

} // namespace mcamp
