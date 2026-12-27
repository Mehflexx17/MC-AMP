#pragma once
#include <juce_graphics/juce_graphics.h>

namespace mcamp
{
// Rotate in the plane of the photographed cap. The skirt and panel stay fixed.
inline void paintRenderedDial(juce::Graphics& g, const juce::Image& art,
                              juce::Point<float> source, juce::Point<float> pivot,
                              float scale, float radius, float aspect, float angle)
{
    if (!art.isValid() || radius <= 0 || scale <= 0)
        return;
    juce::Graphics::ScopedSaveState save(g);
    juce::Path mask;
    mask.addEllipse(pivot.x-radius, pivot.y-radius*aspect, 2*radius, 2*radius*aspect);
    g.reduceClipRegion(mask);
    g.setOpacity(1);
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    g.drawImageTransformed(art, juce::AffineTransform::translation(-source.x, -source.y)
        .scaled(scale, scale/aspect).rotated(angle).scaled(1, aspect).translated(pivot.x, pivot.y));
}
}
