#pragma once

#include "PluginPedalRack.h"
#include "UI/GearCardButton.h"
#include <algorithm>

namespace mcamp
{
class PluginPedalEditor final : public juce::Component, public juce::DragAndDropContainer,
                               public juce::DragAndDropTarget, private juce::Timer
{
public:
    explicit PluginPedalEditor(juce::AudioProcessorValueTreeState& stateIn) : state(stateIn)
    {
        for (int type = 0; type < PluginPedalRack::size; ++type)
        {
            browser.addItem(PluginPedalRack::name(type), type + 1);
            auto node = std::make_unique<GearCardButton>(PluginPedalRack::name(type), GearCardButton::Kind::Pedal,
                                                        type, Theme::accentOrange);
            node->isChainNode = true;
            node->dragId = juce::String(type);
            node->onClick = [this, type] { select(type); };
            addChildComponent(*node);
            nodes[static_cast<size_t>(type)] = std::move(node);
        }
        browser.setSelectedId(1, juce::dontSendNotification);
        browser.onChange = [this] { refreshBrowserCard(); };
        refreshBrowserCard();
        addAndMakeVisible(browser);
        addAndMakeVisible(add);
        addAndMakeVisible(remove);
        addAndMakeVisible(bypass);
        add.onClick = [this]
        {
            const int type = browser.getSelectedId() - 1;
            if (type < 0)
                return;
            write(type, "present", 1);
            select(type);
            refresh();
        };
        remove.onClick = [this]
        {
            if (selected >= 0)
            {
                write(selected, "present", 0);
                select(-1);
                refresh();
            }
        };
        startTimerHz(8);
        refresh();
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(Theme::bgBase);
        const char* const labels[] = { "Input", "FX Loop", "Rack" };
        for (size_t i = 0; i < rows.size(); ++i)
        {
            g.setColour(Theme::bgPanel);
            g.fillRoundedRectangle(rows[i].toFloat(), 6.0f);
            auto label = rows[i].withWidth(74);
            g.setColour(Theme::textSecondary);
            g.setFont(juce::FontOptions(12.0f));
            g.drawText(labels[i], label, juce::Justification::centred);
            drawGearCable(g, rows[i].withTrimmedLeft(74).reduced(6, 0).toFloat());
        }
        if (selectedArt.isValid())
        {
            g.setColour(juce::Colour(0xff252421));
            g.fillRoundedRectangle(artBounds.toFloat(), 10);
            g.setColour(Theme::textPrimary);
            g.setFont(juce::FontOptions(16.0f, juce::Font::bold));
            g.drawText(PluginPedalRack::name(selected), artBounds.withHeight(34), juce::Justification::centred);
            g.drawImage(selectedArt, artBounds.withTrimmedTop(34).reduced(8).toFloat(), juce::RectanglePlacement::centred);
        }
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(10, 6);
        auto head = area.removeFromTop(42);
        browser.setBounds(head.removeFromLeft(158));
        browserCard->setBounds(head.removeFromLeft(85));
        add.setBounds(head.removeFromLeft(71).reduced(3, 0));
        remove.setBounds(head.removeFromRight(72));
        bypass.setBounds(head.removeFromRight(82));
        area.removeFromTop(6);
        for (size_t zone = 0; zone < rows.size(); ++zone)
        {
            rows[zone] = area.removeFromTop(50);
            area.removeFromTop(4);
            auto content = rows[zone].withTrimmedLeft(76).reduced(4, 1);
            const int count = static_cast<int>(order[zone].size());
            const int width = count > 0 ? juce::jmin(104, content.getWidth() / count) : 0;
            for (const int type : order[zone])
                nodes[static_cast<size_t>(type)]->setBounds(content.removeFromLeft(width).reduced(2, 0));
        }
        area.removeFromTop(12);
        artBounds = area.removeFromLeft(juce::jmin(280, area.getWidth() / 3)).reduced(4);
        area.removeFromLeft(12);
        if (knobs.empty())
            return;
        const int count = static_cast<int>(knobs.size());
        const int columns = juce::jmax(1, juce::jmin(count, area.getWidth() / 105));
        const int rowCount = (count + columns - 1) / columns;
        const int cellWidth = juce::jmin(130, area.getWidth() / columns);
        const int cellHeight = juce::jmin(126, area.getHeight() / rowCount);
        const auto grid = area.withSizeKeepingCentre(columns * cellWidth, rowCount * cellHeight);
        int index = 0;
        for (auto& knob : knobs)
        {
            auto cell = juce::Rectangle<int>(grid.getX() + (index % columns) * cellWidth,
                                             grid.getY() + (index / columns) * cellHeight,
                                             cellWidth, cellHeight).reduced(6, 2);
            ++index;
            knob->title.setBounds(cell.removeFromTop(20));
            knob->slider.setBounds(cell);
        }
    }

    bool isInterestedInDragSource(const SourceDetails& details) override
    {
        return details.sourceComponent.get() == browserCard.get()
            || std::any_of(nodes.begin(), nodes.end(), [&](const auto& node)
        {
            return node.get() == details.sourceComponent.get();
        });
    }

    void itemDropped(const SourceDetails& details) override
    {
        if (!isInterestedInDragSource(details))
            return;
        const int type = details.description.toString().getIntValue();
        if (!juce::isPositiveAndBelow(type, PluginPedalRack::size))
            return;
        for (size_t zone = 0; zone < rows.size(); ++zone)
        {
            if (!rows[zone].contains(details.localPosition))
                continue;
            auto edited = order;
            for (auto& section : edited)
                section.erase(std::remove(section.begin(), section.end(), type), section.end());
            auto& destination = edited[zone];
            const auto at = std::find_if(destination.begin(), destination.end(), [&](int existing)
            {
                return details.localPosition.x < nodes[static_cast<size_t>(existing)]->getBounds().getCentreX();
            });
            destination.insert(at, type);
            write(type, "zone", static_cast<float>(zone));
            int rank = 0;
            for (const auto& section : edited)
                for (const int entry : section)
                    write(entry, "rank", static_cast<float>(rank++));
            write(type, "present", 1);
            select(type);
            refresh();
            return;
        }
    }

private:
    void refreshBrowserCard()
    {
        const int type = juce::jmax(0, browser.getSelectedId() - 1);
        const auto bounds = browserCard == nullptr ? juce::Rectangle<int>{} : browserCard->getBounds();
        browserCard = std::make_unique<GearCardButton>(PluginPedalRack::name(type), GearCardButton::Kind::Pedal,
                                                      type, Theme::accentOrange);
        browserCard->isChainNode = true;
        browserCard->dragId = juce::String(type);
        browserCard->setBounds(bounds);
        addAndMakeVisible(*browserCard);
    }

    float read(int type, const char* field)
    {
        return state.getRawParameterValue(PluginPedalRack::id(type, field))->load(std::memory_order_relaxed);
    }

    void write(int type, const char* field, float value)
    {
        auto* parameter = state.getParameter(PluginPedalRack::id(type, field));
        const auto normalized = parameter->convertTo0to1(value);
        if (parameter->getValue() != normalized)
        {
            parameter->beginChangeGesture();
            parameter->setValueNotifyingHost(normalized);
            parameter->endChangeGesture();
        }
    }

    void timerCallback() override
    {
        if (isShowing())
            refresh();
    }

    void refresh()
    {
        if (selected >= 0 && read(selected, "present") < 0.5f)
            select(-1);
        decltype(order) next;
        std::array<float, PluginPedalRack::size> ranks {};
        for (int type = 0; type < PluginPedalRack::size; ++type)
        {
            ranks[static_cast<size_t>(type)] = read(type, "rank");
            if (read(type, "present") >= 0.5f)
                next[static_cast<size_t>(juce::jlimit(0, 2, static_cast<int>(read(type, "zone"))))].push_back(type);
        }
        for (auto& section : next)
            std::stable_sort(section.begin(), section.end(), [&](int a, int b)
            {
                return ranks[static_cast<size_t>(a)] < ranks[static_cast<size_t>(b)];
            });
        for (int type = 0; type < PluginPedalRack::size; ++type)
        {
            nodes[static_cast<size_t>(type)]->setVisible(read(type, "present") >= 0.5f);
            nodes[static_cast<size_t>(type)]->setToggleState(type == selected, juce::dontSendNotification);
        }
        if (next != order)
        {
            order = std::move(next);
            resized();
            repaint();
        }
    }

    void select(int type)
    {
        selected = type;
        knobs.clear();
        bypassAttachment.reset();
        bypass.setVisible(type >= 0);
        remove.setEnabled(type >= 0);
        selectedArt = {};
        if (type >= 0)
        {
            const auto effect = createEffectByType(static_cast<EffectType>(type));
            selectedArt = getPedalArt(effect->getType());
            bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
                state, PluginPedalRack::id(type, "bypass"), bypass);
            for (int i = 0; i < effect->getNumParameters(); ++i)
            {
                const auto& parameter = effect->getParameter(i);
                auto knob = std::make_unique<Knob>();
                knob->title.setText(parameter.label, juce::dontSendNotification);
                knob->title.setJustificationType(juce::Justification::centred);
                knob->slider.setSliderStyle(juce::Slider::RotaryVerticalDrag);
                knob->slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 80, 20);
                if (parameter.unit.isNotEmpty())
                    knob->slider.setTextValueSuffix(" " + parameter.unit);
                addAndMakeVisible(knob->title);
                addAndMakeVisible(knob->slider);
                knob->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                    state, PluginPedalRack::id(type, parameter.id), knob->slider);
                knobs.push_back(std::move(knob));
            }
        }
        resized();
        repaint();
    }

    struct Knob
    {
        juce::Label title;
        juce::Slider slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    juce::AudioProcessorValueTreeState& state;
    juce::ComboBox browser;
    std::unique_ptr<GearCardButton> browserCard;
    juce::TextButton add { "Add" }, remove { "Remove" };
    juce::ToggleButton bypass { "Bypass" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;
    std::array<std::unique_ptr<GearCardButton>, PluginPedalRack::size> nodes;
    std::array<std::vector<int>, 3> order;
    std::array<juce::Rectangle<int>, 3> rows;
    juce::Image selectedArt;
    juce::Rectangle<int> artBounds;
    std::vector<std::unique_ptr<Knob>> knobs;
    int selected = -1;
};
}
