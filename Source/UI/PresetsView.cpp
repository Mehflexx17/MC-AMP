#include "PresetsView.h"
#include "LookAndFeel_McAmp.h"

namespace mcamp
{

PresetsView::PresetsView(PresetManager& presetManagerIn, std::function<void()> onPresetLoadedIn)
    : presetManager(presetManagerIn),
      onPresetLoaded(std::move(onPresetLoadedIn))
{
    LocalizationManager::getInstance().addChangeListener(this);
    presetManager.addChangeListener(this);

    titleLabel.setFont(juce::FontOptions(22.0f, juce::Font::bold));
    titleLabel.setColour(juce::Label::textColourId, Theme::textPrimary);
    addAndMakeVisible(titleLabel);

    searchEditor.onTextChange = [this] { refreshList(); };
    addAndMakeVisible(searchEditor);

    categoryCombo.onChange = [this] { refreshList(); };
    addAndMakeVisible(categoryCombo);

    favoritesToggle.onClick = [this] { refreshList(); };
    addAndMakeVisible(favoritesToggle);

    addAndMakeVisible(newNameEditor);
    addAndMakeVisible(newCatCombo);

    saveButton.onClick = [this]
    {
        const auto name = newNameEditor.getText().trim();
        if (name.isEmpty()) return;
        const auto cat = newCatCombo.getText();
        if (presetManager.savePreset(name, cat, false))
        {
            statusLabel.setText(tr("msg.preset_saved", name), juce::dontSendNotification);
            newNameEditor.clear();
        }
    };
    addAndMakeVisible(saveButton);

    importButton.onClick = [this]
    {
        fileChooser = std::make_unique<juce::FileChooser>(tr("common.import"), juce::File(), "*.json;*.at4p;*.at5p");
        fileChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                 [this](const juce::FileChooser& fc)
                                 {
                                     auto f = fc.getResult();
                                     if (f.existsAsFile())
                                     {
                                         juce::String err;
                                         if (!presetManager.importPreset(f, err))
                                             statusLabel.setText(err, juce::dontSendNotification);
                                         else if (f.hasFileExtension("at4p;at5p"))
                                             statusLabel.setText(tr("preset.at_import"), juce::dontSendNotification);
                                     }
                                 });
    };
    addAndMakeVisible(importButton);

    statusLabel.setFont(juce::FontOptions(12.5f));
    statusLabel.setColour(juce::Label::textColourId, Theme::accentOrange);
    addAndMakeVisible(statusLabel);

    updateTexts();
    refreshList();
}

PresetsView::~PresetsView()
{
    presetManager.removeChangeListener(this);
    LocalizationManager::getInstance().removeChangeListener(this);
}

void PresetsView::changeListenerCallback(juce::ChangeBroadcaster* source)
{
    if (source == &LocalizationManager::getInstance())
        updateTexts();
    else if (source == &presetManager)
        refreshList();
}

void PresetsView::updateTexts()
{
    titleLabel.setText(tr("presets.title"), juce::dontSendNotification);
    searchEditor.setTextToShowWhenEmpty(tr("common.search"), Theme::textMuted);
    favoritesToggle.setButtonText(tr("presets.favorites"));
    newNameEditor.setTextToShowWhenEmpty(tr("presets.name_prompt"), Theme::textMuted);
    saveButton.setButtonText(tr("presets.save_new"));
    importButton.setButtonText(tr("common.import"));

    categoryCombo.clear(juce::dontSendNotification);
    categoryCombo.addItem(tr("presets.all"), 1);
    int idx = 2;
    for (const auto& c : presetManager.getCategories())
        categoryCombo.addItem(c, idx++);
    categoryCombo.setSelectedId(1, juce::dontSendNotification);

    newCatCombo.clear(juce::dontSendNotification);
    int cIdx = 1;
    for (const auto& c : presetManager.getCategories())
        newCatCombo.addItem(c, cIdx++);
    newCatCombo.setSelectedId(1, juce::dontSendNotification);

    refreshList();
}

void PresetsView::refreshList()
{
    rows.clear();
    const auto filtered = presetManager.getFilteredPresets(searchEditor.getText(),
                                                             categoryCombo.getText(),
                                                             favoritesToggle.getToggleState());

    for (const auto& p : filtered)
    {
        PresetRow r;
        const bool isCurrent = (p.name == presetManager.getCurrentPresetName());

        r.loadBtn = std::make_unique<juce::TextButton>(p.name + "  [" + p.category + "]");
        r.loadBtn->setToggleState(isCurrent, juce::dontSendNotification);
        r.loadBtn->onClick = [this, file = p.file]
        {
            juce::String err;
            if (!presetManager.loadPreset(file, err))
                statusLabel.setText(err, juce::dontSendNotification);
            else if (onPresetLoaded)
                onPresetLoaded();
        };
        addAndMakeVisible(*r.loadBtn);

        r.favBtn = std::make_unique<juce::TextButton>(p.favorite ? "*" : "-");
        r.favBtn->setToggleState(p.favorite, juce::dontSendNotification);
        r.favBtn->onClick = [this, file = p.file] { presetManager.toggleFavorite(file); };
        addAndMakeVisible(*r.favBtn);

        r.dupBtn = std::make_unique<juce::TextButton>(tr("common.duplicate"));
        r.dupBtn->onClick = [this, file = p.file] { presetManager.duplicatePreset(file); };
        addAndMakeVisible(*r.dupBtn);

        r.renBtn = std::make_unique<juce::TextButton>(tr("common.rename"));
        r.renBtn->onClick = [this, file = p.file, oldName = p.name]
        {
            auto typed = newNameEditor.getText().trim();
            if (typed.isNotEmpty() && typed != oldName)
                presetManager.renamePreset(file, typed);
        };
        addAndMakeVisible(*r.renBtn);

        r.expBtn = std::make_unique<juce::TextButton>(tr("common.export"));
        r.expBtn->onClick = [this, file = p.file]
        {
            fileChooser = std::make_unique<juce::FileChooser>(tr("common.export"), file, "*.mcamp.json");
            fileChooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                                     [file](const juce::FileChooser& fc)
                                     {
                                         auto dest = fc.getResult();
                                         if (dest != juce::File())
                                             file.copyFileTo(dest);
                                     });
        };
        addAndMakeVisible(*r.expBtn);

        r.delBtn = std::make_unique<juce::TextButton>(tr("common.delete"));
        r.delBtn->onClick = [this, file = p.file] { presetManager.deletePreset(file); };
        addAndMakeVisible(*r.delBtn);

        rows.push_back(std::move(r));
    }

    resized();
    repaint();
}

void PresetsView::paint(juce::Graphics& g)
{
    auto area = getLocalBounds().reduced(20);
    area.removeFromTop(42);

    auto panel = area.toFloat();
    g.setColour(Theme::bgPanel);
    g.fillRoundedRectangle(panel, 10.0f);
    g.setColour(Theme::borderSubtle);
    g.drawRoundedRectangle(panel, 10.0f, 1.0f);
}

void PresetsView::resized()
{
    auto area = getLocalBounds().reduced(20);
    titleLabel.setBounds(area.removeFromTop(34));
    area.removeFromTop(8);

    auto inner = area.reduced(16);
    auto filterRow = inner.removeFromTop(32);
    searchEditor.setBounds(filterRow.removeFromLeft(220));
    filterRow.removeFromLeft(10);
    categoryCombo.setBounds(filterRow.removeFromLeft(180));
    filterRow.removeFromLeft(10);
    favoritesToggle.setBounds(filterRow.removeFromLeft(130));
    filterRow.removeFromLeft(10);
    importButton.setBounds(filterRow.removeFromRight(120));

    inner.removeFromTop(10);
    auto saveRow = inner.removeFromTop(32);
    newNameEditor.setBounds(saveRow.removeFromLeft(220));
    saveRow.removeFromLeft(10);
    newCatCombo.setBounds(saveRow.removeFromLeft(180));
    saveRow.removeFromLeft(10);
    saveButton.setBounds(saveRow.removeFromLeft(160));
    saveRow.removeFromLeft(12);
    statusLabel.setBounds(saveRow);

    inner.removeFromTop(12);
    for (auto& r : rows)
    {
        auto rowRect = inner.removeFromTop(32);
        r.delBtn->setBounds(rowRect.removeFromRight(70));
        rowRect.removeFromRight(4);
        r.expBtn->setBounds(rowRect.removeFromRight(80));
        rowRect.removeFromRight(4);
        r.renBtn->setBounds(rowRect.removeFromRight(115));
        rowRect.removeFromRight(4);
        r.dupBtn->setBounds(rowRect.removeFromRight(80));
        rowRect.removeFromRight(4);
        r.favBtn->setBounds(rowRect.removeFromRight(34));
        rowRect.removeFromRight(8);
        r.loadBtn->setBounds(rowRect);
        inner.removeFromTop(6);
    }
}

} // namespace mcamp
