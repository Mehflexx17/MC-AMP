#pragma once

#include "Effects/EffectBase.h"
#include "GearArt.h"
#include <juce_graphics/juce_graphics.h>

namespace mcamp
{
inline juce::Image makeCrispHdImage(const juce::Image& src, juce::int64 cacheKey)
{
    if (!src.isValid())
        return src;
    if (auto cached = juce::ImageCache::getFromHashCode(cacheKey); cached.isValid())
        return cached;

    const int w = src.getWidth() * 2;
    const int h = src.getHeight() * 2;
    juce::Image up(src.hasAlphaChannel() ? juce::Image::ARGB : juce::Image::RGB, w, h, true, juce::SoftwareImageType());
    {
        juce::Graphics g(up);
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        g.drawImage(src, 0, 0, w, h, 0, 0, src.getWidth(), src.getHeight());
    }

    juce::Image sharp = up.createCopy();
    {
        const juce::Image::BitmapData sData(up, juce::Image::BitmapData::readOnly);
        juce::Image::BitmapData dData(sharp, juce::Image::BitmapData::writeOnly);
        const int bpp = sData.pixelStride;
        for (int y = 1; y < h - 1; ++y)
        {
            const auto* prev = sData.getLinePointer(y - 1);
            const auto* curr = sData.getLinePointer(y);
            const auto* next = sData.getLinePointer(y + 1);
            auto* out = dData.getLinePointer(y);
            for (int x = 1; x < w - 1; ++x)
            {
                const int idx = x * bpp;
                for (int c = 0; c < 3; ++c)
                {
                    const int center = curr[idx + c];
                    const int avg = (prev[idx + c] + next[idx + c] + curr[idx - bpp + c] + curr[idx + bpp + c]) >> 2;
                    const int val = center + ((center - avg) * 55) / 100;
                    out[idx + c] = static_cast<juce::uint8>(juce::jlimit(0, 255, val));
                }
            }
        }
    }
    juce::ImageCache::addImageToCache(sharp, cacheKey);
    return sharp;
}

inline juce::Image getPedalArt(EffectType type)
{
    const auto index = juce::jlimit(0, static_cast<int>(EffectType::TapeEcho), static_cast<int>(type));
    const auto name = "pedal_" + juce::String(index).paddedLeft('0', 2) + "_png";
    int size = 0;
    const auto* data = GearArt::getNamedResource(name.toRawUTF8(), size);
    if (data == nullptr)
        return {};
    const auto raw = juce::ImageCache::getFromMemory(data, size);
    return makeCrispHdImage(raw, name.hashCode64() ^ 0x48443278LL);
}
}
