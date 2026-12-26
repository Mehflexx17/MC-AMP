#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace mcamp
{
template <typename ButtonType>
class GearDragButton : public ButtonType
{
public:
    using ButtonType::ButtonType;
    juce::String dragId;

    void mouseDrag(const juce::MouseEvent& event) override
    {
        if (event.getDistanceFromDragStart() < 6 || dragId.isEmpty())
            return;
        if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor(this))
            if (!container->isDragAndDropActive())
                container->startDragging(dragId, this);
    }
};
}
