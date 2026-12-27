#pragma once

#include "PluginPedalRack.h"
#include "UI/GearCardButton.h"
#include "UI/PedalControls.h"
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
            node->setPedalboardStyle(true);
            node->dragId = juce::String(type);
            node->onClick = [this, type]
            {
                if (selected == type)
                {
                    const auto id = PluginPedalRack::id(type, "bypass");
                    auto* parameter = state.getParameter(id);
                    parameter->beginChangeGesture();
                    parameter->setValueNotifyingHost(parameter->getValue() < 0.5f ? 1.0f : 0.0f);
                    parameter->endChangeGesture();
                    refresh();
                }
                else
                    select(type);
            };
            addChildComponent(*node);
            nodes[static_cast<size_t>(type)] = std::move(node);
        }
        browser.setSelectedId(1, juce::dontSendNotification);
        browser.onChange = [this] { refreshBrowserCard(); };
        refreshBrowserCard();
        addAndMakeVisible(browser);
        const char* names[] = {"Input", "FX Loop", "Rack"};
        for (size_t z = 0; z < tabs.size(); ++z)
        {
            tabs[z].setButtonText(names[z]);
            tabs[z].onClick = [this, z] { switchZone(z); };
            addAndMakeVisible(tabs[z]);
        }
        previous.onClick = [this] { page = juce::jmax(0, page - 1); resized(); if (firstVisible < lastVisible) select(order[currentZone][firstVisible]); };
        next.onClick = [this] { ++page; resized(); if (firstVisible < lastVisible) select(order[currentZone][firstVisible]); };
        addAndMakeVisible(previous);
        addAndMakeVisible(next);
        addAndMakeVisible(add);
        addAndMakeVisible(remove);
        addAndMakeVisible(bypass);
        bypass.setLookAndFeel(&faceLook);
        add.onClick = [this]
        {
            const int type = browser.getSelectedId() - 1;
            if (type < 0)
                return;
            const auto& list = order[currentZone];
            auto it = std::find(list.begin(), list.end(), type);
            if (it == list.end())
                place(type, currentZone, static_cast<int>(list.size()));
            else
                reveal(type, currentZone);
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
        size_t initial = 0;
        while (initial < 2 && order[initial].empty())
            ++initial;
        switchZone(order[initial].empty() ? 0 : initial);
    }

    void addGear(int type)
    {
        if (!juce::isPositiveAndBelow(type, PluginPedalRack::size))
            return;
        refresh();
        const auto& list = order[currentZone];
        if (std::find(list.begin(), list.end(), type) == list.end())
            place(type, currentZone, static_cast<int>(list.size()));
        else
            reveal(type, currentZone);
    }

    void focusGear(int type)
    {
        refresh();
        if (read(type, "present") >= 0.5f)
            reveal(type, static_cast<size_t>(read(type, "zone")));
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xff222224));
        const auto board = rows[currentZone].toFloat();
        if (!board.isEmpty())
        {
            juce::ColourGradient wood(juce::Colour(0xff483628), board.getTopLeft(),
                                      juce::Colour(0xff221a16), board.getBottomLeft(), false);
            g.setGradientFill(wood);
            g.fillRoundedRectangle(board, 9);
            g.setColour(juce::Colour(0xff715343));
            g.drawRoundedRectangle(board.reduced(1), 9, 1);
            juce::Random grain(420);
            for (int x = 0; x < int(board.getWidth()); ++x)
            {
                g.setColour(juce::Colours::black.withAlpha(grain.nextFloat() * 0.17f));
                g.drawVerticalLine(int(board.getX()) + x, board.getY(), board.getBottom());
                if (x % 83 == 0)
                {
                    g.setColour(juce::Colours::black.withAlpha(0.65f));
                    g.drawVerticalLine(int(board.getX()) + x, board.getY(), board.getBottom());
                }
            }
            drawGearCable(g, board.reduced(20, 0));
        }
        if (order[currentZone].empty())
        {
            g.setColour(Theme::textPrimary);
            g.drawText("Drag a pedal from the gear browser", board.translated(0, -22),
                       juce::Justification::centred);
        }
        if (selected < 0)
            return;
        g.setColour(juce::Colour(0xff242426));
        g.fillRoundedRectangle(facePanel.toFloat(), 5);
        auto list = facePanel.reduced(8, 4);
        const auto& knobs = controls[static_cast<size_t>(selected)];
        const int width = list.getWidth() / juce::jmax(1, static_cast<int>(knobs.size()));
        g.setFont(juce::FontOptions(13.0f));
        for (const auto& knob : knobs)
        {
            auto column = list.removeFromLeft(width);
            auto& slider = knob->slider;
            g.setColour(slider.isMouseOverOrDragging() ? Theme::accentOrange : Theme::textPrimary);
            g.drawFittedText(slider.getName(), column.removeFromTop(22), juce::Justification::centred, 1);
            g.setColour(juce::Colour(0xffe5ae66));
            g.drawFittedText(slider.getTextFromValue(slider.getValue()), column, juce::Justification::centred, 1);
        }
    }

    void resized() override
    {
        if (getWidth() < 100 || getHeight() < 100)
            return;
        auto area = getLocalBounds().reduced(10, 6);
        auto head = area.removeFromTop(42);
        for (auto& tab : tabs)
            tab.setBounds(head.removeFromLeft(72).reduced(1, 4));
        browser.setVisible(false);
        browserCard->setVisible(false);
        add.setVisible(false);
        remove.setBounds(head.removeFromRight(72));
        bypass.setBounds(head.removeFromRight(82));
        area.removeFromTop(6);
        rows.fill({});
        const auto zone = currentZone;
        facePanel = area.removeFromBottom(56);
        auto board = area;
        auto navigation = board.removeFromBottom(26);
        previous.setBounds(navigation.removeFromLeft(42).reduced(2));
        next.setBounds(navigation.removeFromRight(42).reduced(2));
        rows[zone] = board;
        auto content = board.reduced(12, 8);
        perPage = juce::jmax(1, content.getWidth() / 202);
        const int cardWidth = juce::jmin(content.getHeight() + 24, content.getWidth() / juce::jlimit(1, perPage, int(order[zone].size())));
        const int count = static_cast<int>(order[zone].size());
        page = juce::jlimit(0, juce::jmax(0, (count - 1) / perPage), page);
        previous.setEnabled(page > 0);
        next.setEnabled((page + 1) * perPage < count);
        for (auto& node : nodes)
            node->setVisible(false);
        firstVisible = page * perPage;
        lastVisible = juce::jmin(count, firstVisible + perPage);
        for (int i = firstVisible; i < lastVisible; ++i)
        {
            const int type = order[zone][static_cast<size_t>(i)];
            const auto id = static_cast<size_t>(type);
            auto& node = *nodes[id];
            node.setBounds(content.removeFromLeft(cardWidth).reduced(3, 0));
            node.setVisible(true);
            ensureControls(type);
            const auto art = getPedalArt(static_cast<EffectType>(type));
            auto frame = node.getLocalBounds().toFloat().reduced(2).withTrimmedBottom(24).reduced(0, 3);
            const auto image = juce::RectanglePlacement(juce::RectanglePlacement::centred)
                .appliedTo(art.getBounds().toFloat(), frame);
            for (size_t k = 0; k < controls[id].size(); ++k)
            {
                const auto centre = pedalControls[id][k];
                const int x = juce::roundToInt(image.getX() + centre.x * image.getWidth());
                const int y = juce::roundToInt(image.getY() + centre.y * image.getHeight());
                const bool treadle = k == 0 && (type == static_cast<int>(EffectType::Volume)
                                              || type == static_cast<int>(EffectType::Wah));
                const int size = juce::jlimit(18, 44, int(image.getWidth() / (controls[id].size() >= 5 ? 10 : 8)));
                const int r = treadle ? size : size / 2;
                controls[id][k]->slider.setBounds(x-r, y-r, 2*r, 2*r);
                auto& label = controls[id][k]->label;
                int labelWidth = juce::jlimit(28, 76, int(image.getWidth() / (controls[id].size() >= 5 ? 5 : 4)));
                int top = y-r-14;
                if ((controls[id].size() == 7 && k >= 4) || (controls[id].size() == 5 && k >= 3 && type != 5)
                    || (controls[id].size() == 4 && k >= 2 && type != 11 && type != 14))
                    top = y+r+1;
                label.setBounds(x-labelWidth/2, juce::jmax(0, top), labelWidth, 14);
            }
        }
    }

    bool isInterestedInDragSource(const SourceDetails& details) override
    {
        return details.description.toString().startsWith("pedal:") || details.sourceComponent.get() == browserCard.get()
            || std::any_of(nodes.begin(), nodes.end(), [&](const auto& node)
        {
            return node.get() == details.sourceComponent.get();
        });
    }

    void itemDropped(const SourceDetails& details) override
    {
        if (!isInterestedInDragSource(details))
            return;
        const int type = details.description.toString().fromLastOccurrenceOf(":", false, false).getIntValue();
        if (!juce::isPositiveAndBelow(type, PluginPedalRack::size))
            return;
        for (size_t zone = 0; zone < rows.size(); ++zone)
        {
            if (tabs[zone].getBounds().contains(details.localPosition))
            {
                place(type, zone, static_cast<int>(order[zone].size()));
                return;
            }
            if (!rows[zone].contains(details.localPosition))
                continue;
            const auto& original = order[zone];
            auto index = lastVisible;
            for (int i = firstVisible; i < lastVisible; ++i)
            {
                if (details.localPosition.x < nodes[static_cast<size_t>(original[static_cast<size_t>(i)])]->getBounds().getCentreX())
                {
                    index = i;
                    break;
                }
            }
            place(type, zone, index);
            return;
        }
    }

private:
    void switchZone(size_t zone)
    {
        currentZone = zone;
        for (size_t z = 0; z < tabs.size(); ++z)
            tabs[z].setToggleState(zone == z, juce::dontSendNotification);
        page = 0;
        resized();
        select(order[zone].empty() ? -1 : order[zone].front());
    }

    void reveal(int type, size_t zone)
    {
        if (currentZone != zone)
            switchZone(zone);
        const auto& list = order[zone];
        page = static_cast<int>(std::find(list.begin(), list.end(), type) - list.begin()) / perPage;
        resized();
        select(type);
    }

    void place(int type, size_t zone, int index)
    {
        auto edited = order;
        auto& destination = edited[zone];
        const auto source = std::find(destination.begin(), destination.end(), type);
        if (source != destination.end() && source - destination.begin() < index)
            --index;
        for (auto& section : edited)
            section.erase(std::remove(section.begin(), section.end(), type), section.end());
        destination.insert(destination.begin() + juce::jlimit(0, static_cast<int>(destination.size()), index), type);
        if (read(type, "present") < 0.5f)
            write(type, "bypass", 0);
        write(type, "zone", static_cast<float>(zone));
        int rank = 0;
        for (const auto& section : edited)
            for (const int entry : section)
                write(entry, "rank", static_cast<float>(rank++));
        write(type, "present", 1);
        refresh();
        reveal(type, zone);
    }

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
        {
            refresh();
            repaint(facePanel);
        }
    }

    void refresh()
    {
        if (selected >= 0 && (read(selected, "present") < 0.5f || static_cast<size_t>(read(selected, "zone")) != currentZone))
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

            nodes[static_cast<size_t>(type)]->setPedalPower(read(type, "bypass") < 0.5f);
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

        bypassAttachment.reset();
        bypass.setVisible(type >= 0);
        remove.setEnabled(type >= 0);

        if (type >= 0)
        {

            bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
                state, PluginPedalRack::id(type, "bypass"), bypass);
        }
        for (int i = 0; i < PluginPedalRack::size; ++i)
            nodes[static_cast<size_t>(i)]->setToggleState(i == selected, juce::dontSendNotification);
        repaint();
    }

    void ensureControls(int type)
    {
        auto& knobs = controls[static_cast<size_t>(type)];
        if (knobs.empty())
        {
            const auto effect = createEffectByType(static_cast<EffectType>(type));
            for (int i = 0; i < effect->getNumParameters(); ++i)
            {
                const auto& parameter = effect->getParameter(i);
                auto knob = std::make_unique<Knob>();
                knob->label.setText(parameter.label, juce::dontSendNotification);
                knob->label.setJustificationType(juce::Justification::centred);
                knob->label.setBorderSize(juce::BorderSize<int>(0));
                knob->label.setColour(juce::Label::backgroundColourId, juce::Colour(0xe9121214));
                knob->label.setColour(juce::Label::textColourId, juce::Colour(0xffffedce));
                knob->label.setFont(juce::FontOptions(11.f, juce::Font::bold));
                knob->label.setInterceptsMouseClicks(false, false);
                nodes[static_cast<size_t>(type)]->addAndMakeVisible(knob->label);
                knob->slider.setName(parameter.label);
                knob->slider.setTooltip(parameter.label);
                knob->slider.setPopupDisplayEnabled(true, true, this);
                knob->slider.setLookAndFeel(&faceLook);
                knob->slider.setSliderStyle(juce::Slider::RotaryVerticalDrag);
                knob->slider.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
                if (parameter.unit.isNotEmpty())
                    knob->slider.setTextValueSuffix(" " + parameter.unit);
                nodes[static_cast<size_t>(type)]->addAndMakeVisible(knob->slider);
                knob->slider.onDragStart = [this, type] { if (type != selected) select(type); };
                knob->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                    state, PluginPedalRack::id(type, parameter.id), knob->slider);
                knob->slider.setMouseDragSensitivity(160);
                knob->slider.setDoubleClickReturnValue(true, parameter.defaultVal);
                knob->slider.setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
                knob->slider.onValueChange = [this] { repaint(); };
                knobs.push_back(std::move(knob));
            }
        }
    }

    class FaceLook final : public juce::LookAndFeel_V4
    {
    public:
        void drawRotarySlider(juce::Graphics& graphics, int x, int y, int width, int height,
                              float value, float start, float end, juce::Slider& slider) override
        {
            const auto bounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                                        static_cast<float>(width), static_cast<float>(height));
            const auto centre = bounds.getCentre();
            const float radius = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.31f;
            const float angle = start + value * (end - start);
            const juce::Point<float> direction {std::sin(angle), -std::cos(angle)};
            graphics.setColour(juce::Colour(0xff0c0d0f));
            graphics.fillEllipse(bounds.reduced(1.0f));
            graphics.setColour(juce::Colour(0xff555a61));
            graphics.drawEllipse(bounds.reduced(1.0f), 1.2f);
            graphics.setColour(juce::Colour(0xffb0b5bb));
            if (slider.isMouseOverOrDragging() || slider.hasKeyboardFocus(false))
            {
                graphics.setColour(juce::Colour(0xb482dfc5));
                graphics.drawEllipse(bounds.reduced(2), 1);
            }
            graphics.setColour(juce::Colour(0xffa4f2d9));
            graphics.drawLine({centre + direction * (radius * 0.48f), centre + direction * radius}, 2.0f);
        }

        void drawToggleButton(juce::Graphics& g, juce::ToggleButton& button,
                              bool highlighted, bool down) override
        {
            auto b = button.getLocalBounds().toFloat().reduced(2.0f);
            const bool on = button.getToggleState();
            g.setColour(on ? juce::Colour(0xffc77936) : juce::Colour(0xff202226));
            g.fillRoundedRectangle(b.translated(0.0f, down ? 2.0f : 0.0f), 5.0f);
            g.setColour(on ? juce::Colour(0xffffd28c) : juce::Colour(0xff6d7075));
            g.drawRoundedRectangle(b, 5.0f, 1.2f);
            g.setColour(on ? juce::Colour(0xff171311) : juce::Colour(0xffd4d6d9));
            g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
            g.drawText(on ? "ON" : "OFF", b, juce::Justification::centred);
        }
    };

    struct Knob
    {
        ~Knob() { slider.setLookAndFeel(nullptr); }
        juce::Label label;
        juce::Slider slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    juce::AudioProcessorValueTreeState& state;
    juce::ComboBox browser;
    std::array<juce::TextButton, 3> tabs;
    size_t currentZone = 0;
    int perPage = 1;
    juce::TextButton previous {"<"}, next {">"};
    int page = 0, firstVisible = 0, lastVisible = 0;
    std::unique_ptr<GearCardButton> browserCard;
    juce::TextButton add { "Add" }, remove { "Remove" };
    juce::ToggleButton bypass { "Bypass" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;
    std::array<std::unique_ptr<GearCardButton>, PluginPedalRack::size> nodes;
    std::array<std::vector<int>, 3> order;
    std::array<juce::Rectangle<int>, 3> rows;
    juce::Rectangle<int> facePanel;
    FaceLook faceLook;
    std::array<std::vector<std::unique_ptr<Knob>>, PluginPedalRack::size> controls;
    int selected = -1;
};
}
