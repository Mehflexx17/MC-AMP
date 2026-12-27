#pragma once

#include "PluginPedalRack.h"
#include "UI/GearCardButton.h"
#include "UI/PedalControls.h"
#include "UI/RenderedDial.h"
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
            node->onClick = [this, type] { select(type); };
            for (auto& foot : footswitches[type])
            {
                node->addChildComponent(foot);
                foot.setTooltip("Pedal on / bypass");
                foot.onClick = [this, type]
                {
                    select(type);
                    write(type, "bypass", read(type, "bypass") < 0.5f ? 1.f : 0.f);
                    refresh();
                };
            }
            addAndMakeVisible(*node);
            boardContainer.addChildComponent(*node);
            nodes[static_cast<size_t>(type)] = std::move(node);
        }
        boardContainer.setInterceptsMouseClicks(false, true);
        boardViewport.setViewedComponent(&boardContainer, false);
        boardViewport.setScrollBarsShown(false, true);
        boardViewport.setScrollBarThickness(8);
        addAndMakeVisible(boardViewport);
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
        previous.onClick = [this] { scrollBoardBy(-1); };
        next.onClick = [this] { scrollBoardBy(1); };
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
            for (float y : {board.getY() + 9, board.getBottom() - 9})
            {
                for (float x : {board.getX() + 9, board.getRight() - 9})
                {
                    g.setColour(juce::Colour(0xff191513));
                    g.fillEllipse(x-4,y-4,8,8);
                    g.setColour(juce::Colour(0xff938679));
                    g.drawLine(x-2,y+2,x+2,y-2,1);
                }
            }
        }
        if (order[currentZone].empty())
        {
            g.setColour(Theme::textPrimary);
            g.drawText("Drag a pedal from the gear browser", board.translated(0, -22),
                       juce::Justification::centred);
        }
        if (selected < 0)
            return;
        g.setColour(juce::Colour(0xff1d1e21));
        g.fillRoundedRectangle(facePanel.toFloat(), 6.0f);
        g.setColour(juce::Colour(0xff34363c));
        g.drawRoundedRectangle(facePanel.toFloat().reduced(0.5f), 6.0f, 1.0f);
        auto list = facePanel.reduced(8, 4);
        const auto& knobs = controls[static_cast<size_t>(selected)];
        const int width = list.getWidth() / juce::jmax(1, static_cast<int>(knobs.size()));
        g.setFont(juce::FontOptions(12.5f, juce::Font::bold));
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
        boardViewport.setBounds(board.reduced(6, 4));
        const int count = static_cast<int>(order[zone].size());
        const int viewH = juce::jmax(120, boardViewport.getHeight() - 10);
        const int slotWidth = juce::jlimit(196, 420, static_cast<int>(viewH * 0.98f));
        const int totalWidth = juce::jmax(boardViewport.getWidth(), count * slotWidth + 24);
        boardContainer.setSize(totalWidth, viewH);
        const bool canScroll = totalWidth > boardViewport.getWidth();
        previous.setVisible(canScroll);
        next.setVisible(canScroll);
        previous.setEnabled(canScroll && boardViewport.getViewPositionX() > 0);
        next.setEnabled(canScroll && boardViewport.getViewPositionX() + boardViewport.getWidth() < totalWidth);
        for (auto& node : nodes)
            node->setVisible(false);
        int cursorX = count > 0 ? juce::jmax(12, (totalWidth - count * slotWidth) / 2) : 12;
        for (int i = 0; i < count; ++i)
        {
            const int type = order[zone][static_cast<size_t>(i)];
            const auto id = static_cast<size_t>(type);
            auto& node = *nodes[id];
            node.setBounds(cursorX + 4, 2, slotWidth - 8, viewH - 4);
            cursorX += slotWidth;
            node.setVisible(true);
            ensureControls(type);
            const auto art = getPedalArt(static_cast<EffectType>(type));
            auto frame = node.getLocalBounds().toFloat().reduced(2).withTrimmedBottom(24).reduced(0, 3);
            const auto image = juce::RectanglePlacement(juce::RectanglePlacement::centred)
                .appliedTo(art.getBounds().toFloat(), frame);
            for (size_t n = 0; n < footswitches[id].size(); ++n)
            {
                auto& foot = footswitches[id][n];
                const auto point = pedalSwitches[id][n];
                foot.setVisible(point.x > 0);
                if (point.x <= 0) continue;
                const int r = juce::jmax(6, juce::roundToInt(image.getWidth() * 0.05f));
                const auto pivot = image.getPosition() + juce::Point<float>(point.x * image.getWidth(), point.y * image.getHeight());
                foot.setBounds(juce::Rectangle<int>(2*r, 2*r).withCentre(pivot.roundToInt()));
                foot.art = art;
                foot.source = {point.x * art.getWidth(), point.y * art.getHeight()};
                foot.scale = image.getWidth() / art.getWidth();
            }
            for (size_t k = 0; k < controls[id].size(); ++k)
            {
                const auto centre = pedalControls[id][k];
                const int x = juce::roundToInt(image.getX() + centre.x * image.getWidth());
                const int y = juce::roundToInt(image.getY() + centre.y * image.getHeight());
                const bool treadle = k == 0 && (type == static_cast<int>(EffectType::Volume)
                                              || type == static_cast<int>(EffectType::Wah));
                const int size = juce::jlimit(18, 44, int(image.getWidth() / (controls[id].size() >= 5 ? 10 : 8)));
                const float capRadius = pedalCapRadii[id][k] * image.getWidth();
                const int r = juce::jmax(static_cast<int>(std::ceil(capRadius)), treadle ? size : size / 2);
                const int h = (type == 5) ? juce::jmax(r * 2, juce::roundToInt(image.getHeight() * 0.22f)) : 2 * r;
                controls[id][k]->slider.setBounds(x - r, y - h / 2, 2 * r, h);
                auto& face = controls[id][k]->slider;
                face.art = art;
                face.source = {centre.x * art.getWidth(), centre.y * art.getHeight()};
                face.scale = image.getWidth() / art.getWidth();
                face.radius = capRadius;
                face.rotary = type != 5 && type != 13 && type != 14;
                face.isFader = (type == 5);
                face.isTreadle = treadle;
                auto& label = controls[id][k]->label;
                int labelWidth = juce::jlimit(28, 76, int(image.getWidth() / (controls[id].size() >= 5 ? 5 : 4)));
                int top = y - h / 2 - 14;
                if ((controls[id].size() == 7 && k >= 4) || (controls[id].size() == 5 && k >= 3 && type != 5)
                    || (controls[id].size() == 4 && k >= 2 && type != 11 && type != 14))
                    top = y + h / 2 + 1;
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
            const int dropX = details.localPosition.x - boardViewport.getX() + boardViewport.getViewPositionX();
            auto index = static_cast<int>(original.size());
            for (int i = 0; i < static_cast<int>(original.size()); ++i)
            {
                if (dropX < nodes[static_cast<size_t>(original[static_cast<size_t>(i)])]->getBounds().getCentreX())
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
    void scrollBoardBy(int deltaSlots)
    {
        const int step = juce::jmax(165, boardViewport.getWidth() / 3);
        const int maxScroll = juce::jmax(0, boardContainer.getWidth() - boardViewport.getWidth());
        const int nextX = juce::jlimit(0, maxScroll, boardViewport.getViewPositionX() + deltaSlots * step);
        boardViewport.setViewPosition(nextX, 0);
        previous.setEnabled(nextX > 0);
        next.setEnabled(nextX < maxScroll);
    }

    void switchZone(size_t zone)
    {
        currentZone = zone;
        for (size_t z = 0; z < tabs.size(); ++z)
            tabs[z].setToggleState(zone == z, juce::dontSendNotification);
        boardViewport.setViewPosition(0, 0);
        resized();
        select(order[zone].empty() ? -1 : order[zone].front());
    }

    void reveal(int type, size_t zone)
    {
        if (currentZone != zone)
            switchZone(zone);
        resized();
        const auto& nodeBounds = nodes[static_cast<size_t>(type)]->getBounds();
        const int viewX = boardViewport.getViewPositionX();
        const int viewW = boardViewport.getWidth();
        if (nodeBounds.getX() < viewX)
            boardViewport.setViewPosition(juce::jmax(0, nodeBounds.getX() - 12), 0);
        else if (nodeBounds.getRight() > viewX + viewW)
            boardViewport.setViewPosition(juce::jmax(0, nodeBounds.getRight() - viewW + 12), 0);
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
            // The Blender-rendered pedal artwork supplies the visible knob.
            // This slider remains an invisible hit area over that knob.
        }

        void drawBubble(juce::Graphics& g, juce::BubbleComponent&, const juce::Point<float>&, const juce::Rectangle<float>& body) override
        {
            g.setColour(juce::Colour(0xee141517));
            g.fillRoundedRectangle(body, 4.0f);
            g.setColour(juce::Colour(0xffe5ae66));
            g.drawRoundedRectangle(body.reduced(0.5f), 4.0f, 1.0f);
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

    struct Footswitch : juce::Button
    {
        Footswitch() : Button("Footswitch") {}
        juce::Image art;
        juce::Point<float> source;
        float scale = 1;
        void paintButton(juce::Graphics& g, bool, bool down) override
        {
            if (!down || !art.isValid()) return;
            auto centre = getLocalBounds().toFloat().getCentre();
            auto circle = getLocalBounds().toFloat().reduced(1);
            juce::Path clip;
            clip.addEllipse(circle);
            g.reduceClipRegion(clip);
            g.drawImageTransformed(art, juce::AffineTransform::translation(-source.x,-source.y)
                .scaled(scale, scale*0.82f).translated(centre.x, centre.y + circle.getHeight()*0.09f));
        }
    };
    std::array<std::array<Footswitch, 2>, PluginPedalRack::size> footswitches;

    struct Knob
    {
        struct Dial : juce::Slider
        {
            juce::Image art;
            juce::Point<float> source;
            float scale = 1, radius = 0;
            bool rotary = false;
            bool isFader = false;
            bool isTreadle = false;
            void paint(juce::Graphics& g) override
            {
                const float norm = static_cast<float>(valueToProportionOfLength(getValue()));
                if (rotary)
                {
                    const auto c = getLocalBounds().toFloat().getCentre();
                    const float tickIn = radius + 1.5f;
                    const float tickOut = radius + 4.5f;
                    for (int i = 0; i <= 10; ++i)
                    {
                        const float a = -2.35f + (static_cast<float>(i) / 10.0f) * 4.7f - juce::MathConstants<float>::halfPi;
                        g.setColour(i <= static_cast<int>(norm * 10.0f)
                            ? juce::Colour(0xffe5ae66).withAlpha(0.85f)
                            : juce::Colours::white.withAlpha(0.28f));
                        g.drawLine(c.x + std::cos(a) * tickIn, c.y + std::sin(a) * tickIn,
                                   c.x + std::cos(a) * tickOut, c.y + std::sin(a) * tickOut, 1.1f);
                    }
                    paintRenderedDial(g, art, source, c, scale, radius, 0.877f, (norm - 0.5f) * 4.7f);
                    return;
                }
                const auto b = getLocalBounds().toFloat();
                if (isFader)
                {
                    const float y = b.getBottom() - 5.0f - norm * (b.getHeight() - 10.0f);
                    auto cap = juce::Rectangle<float>(b.getCentreX() - 7.0f, y - 4.0f, 14.0f, 8.0f);
                    g.setColour(juce::Colours::black.withAlpha(0.6f));
                    g.fillRoundedRectangle(cap.translated(0.0f, 1.5f), 2.0f);
                    g.setColour(juce::Colour(0xffcfd4dc));
                    g.fillRoundedRectangle(cap, 2.0f);
                    g.setColour(juce::Colour(0xff1a1c20));
                    g.drawLine(cap.getX() + 2.0f, y, cap.getRight() - 2.0f, y, 1.4f);
                }
                else if (isTreadle)
                {
                    auto bar = juce::Rectangle<float>(b.getRight() - 6.0f, b.getY() + 4.0f, 4.0f, b.getHeight() - 8.0f);
                    g.setColour(juce::Colours::black.withAlpha(0.65f));
                    g.fillRoundedRectangle(bar, 2.0f);
                    g.setColour(juce::Colour(0xffe5ae66));
                    g.fillRoundedRectangle(bar.withTrimmedTop(bar.getHeight() * (1.0f - norm)), 2.0f);
                }
            }
        };
        ~Knob() { slider.setLookAndFeel(nullptr); }
        juce::Label label;
        Dial slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    juce::AudioProcessorValueTreeState& state;
    juce::ComboBox browser;
    std::array<juce::TextButton, 3> tabs;
    size_t currentZone = 0;
    juce::Viewport boardViewport;
    juce::Component boardContainer;
    juce::TextButton previous {"<"}, next {">"};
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
