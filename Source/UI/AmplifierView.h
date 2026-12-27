#pragma once
#include "ParallelControls.h"
#include "NamControls.h"
#include "GearCardButton.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include "Audio/AudioEngine.h"
#include "Presets/PresetManager.h"
#include "Localization/LocalizationManager.h"
#include "StompboxPedalComponent.h"
#include <array>
#include <vector>

namespace mcamp
{

class AmplifierView : public juce::Component,
                      public juce::DragAndDropContainer,
                      public juce::DragAndDropTarget,
                      public juce::ChangeListener,
                      private juce::Timer
{
public:
    enum class StageMode { AmpHead = 0, Pedalboard = 1, CabinetMixer = 2, Tuner = 3 };
    enum class GearTab { Amps = 0, Pedals = 1, Cabs = 2, Speakers = 3 };

    AmplifierView(AudioEngine& audioEngineIn, PresetManager& presetManagerIn);
    ~AmplifierView() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    bool isInterestedInDragSource(const SourceDetails& details) override;
    void itemDropped(const SourceDetails& details) override;
    void changeListenerCallback(juce::ChangeBroadcaster* source) override;

    void refreshFromEngine();
    void updateTexts();
    void openTunerStage() { setStageMode(StageMode::Tuner); }

private:
    void timerCallback() override;
    void setStageMode(StageMode mode);
    void setGearTab(GearTab tab);
    void rebuildGearBrowser();
    void rebuildPedalboard();
    void rebuildSignalFlow();
    void handleMicStageDrag(juce::Point<float> pos);

    AudioEngine& audioEngine;
    PresetManager& presetManager;

    StageMode stageMode = StageMode::AmpHead;
    GearTab gearTab = GearTab::Amps;
    juce::Rectangle<float> cab3dStageRect;
    std::array<juce::Rectangle<float>, 4> speakerBounds;
    juce::Rectangle<int> chainDropArea;

    // Top-left preset & stage switcher strip inside Studio
    juce::ComboBox presetCombo;
    juce::TextButton stageAmpBtn;
    juce::TextButton stagePedalBtn;
    juce::TextButton stageCabBtn;
    juce::TextButton stageTunerBtn;
    juce::TextButton autoGateBtn;
    juce::Label liveReadoutLabel;

    // Stage 1: Realistic Amp Head controls
    juce::TextButton ampPrevBtn { "<" };
    juce::TextButton ampNextBtn { ">" };
    juce::TextButton ampBypassBtn;
    juce::TextButton ampDynamicsBtn;
    ParallelControls parallelControls;
    NamControls namControls;
    struct KnobUnit
    {
        juce::Label label;
        juce::Slider slider;
    };
    std::array<KnobUnit, 6> ampKnobs; // Gain, Bass, Middle, Treble, Presence, Master

    // Stage 2: Wood-floor Pedalboard
    juce::Viewport pedalboardViewport;
    juce::Component pedalboardContainer;
    std::vector<std::unique_ptr<StompboxPedalComponent>> pedalComponents;
    juce::Label emptyPedalboardLabel;

    // Stage 3: Cabinet & Room Mixer + Mic Placement
    juce::TextButton cabBypassBtn;
    juce::TextButton loadIrBtn;
    juce::Label cabStatusLabel;
    juce::ComboBox speakerDriverChoice;
    std::array<std::unique_ptr<juce::TextButton>, 4> micModelButtons;
    KnobUnit micAxisKnob;
    KnobUnit micDistKnob;
    KnobUnit roomMixKnob;
    KnobUnit cabLevelKnob;
    KnobUnit inputGainKnob;
    KnobUnit outputGainKnob;
    KnobUnit masterVolKnob;

    // Studio Backing Track (MP3/WAV) & WAV Recorder Transport Bar
    juce::TextButton loadBackingBtn;
    juce::TextButton playBackingBtn { ">" };
    juce::TextButton stopBackingBtn { "[]" };
    juce::TextButton loopBackingBtn;
    juce::Label backingInfoLabel;
    juce::Slider backingVolSlider;
    juce::TextButton recBtn;
    juce::Label recTimerLabel;

    // Bottom: Visual Signal Chain Routing Strip
    std::vector<std::unique_ptr<juce::Button>> flowPedalButtons;
    GearCardButton flowAmpBtn { "Amp", GearCardButton::Kind::Amp, 0, Theme::accentOrange };
    GearCardButton flowCabBtn { "Cab", GearCardButton::Kind::Cab, 0, Theme::accentOrange };

    // Right Sidebar: Gear Browser (Search + Tabs + 2-col visual cards)
    juce::TextEditor gearSearchEditor;
    juce::TextButton tabAmpsBtn;
    juce::TextButton tabPedalsBtn;
    juce::TextButton tabCabsBtn;
    juce::TextButton tabSpeakersBtn;
    juce::Viewport gearViewport;
    juce::Component gearGridContainer;
    std::vector<std::unique_ptr<juce::Button>> gearCards;

    std::unique_ptr<juce::FileChooser> irChooser;
    std::unique_ptr<juce::FileChooser> backingChooser;
    std::unique_ptr<juce::FileChooser> recChooser;
    int selectedChainIndex = -1;
    bool updatingUi = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AmplifierView)
};

} // namespace mcamp
