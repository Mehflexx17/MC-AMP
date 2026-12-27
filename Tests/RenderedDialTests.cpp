#include "UI/RenderedDial.h"

namespace mcamp::tests
{
class RenderedDialTests final : public juce::UnitTest
{
public:
    RenderedDialTests() : UnitTest("Rendered dial geometry", "MC AMP") {}
    void runTest() override
    {
        beginTest("The index rotates about the projected cap at two display scales");
        juce::Image art(juce::Image::RGB, 100, 80, true);
        const juce::Point<float> source(67, 32);
        {
            juce::Graphics g(art);
            g.fillAll(juce::Colours::black);
            g.setColour(juce::Colours::white);
            g.fillEllipse(64, 25, 6, 4);
        }
        for (float scale : {1.f, 2.f})
        {
            juce::Image canvas(juce::Image::RGB, 100, 100, true);
            {
                juce::Graphics g(canvas);
                g.fillAll(juce::Colours::red);
                paintRenderedDial(g, art, source, {46, 49}, scale, 12*scale, 0.5f,
                                  juce::MathConstants<float>::halfPi);
            }
            expect(canvas.getPixelAt(46 + int(10*scale), 49).getGreen() > 170);
            expect(canvas.getPixelAt(46, 49).getGreen() < 30);
            expect(canvas.getPixelAt(46, 49 - int(6*scale) - 1) == juce::Colours::red);
        }
    }
};
static RenderedDialTests renderedDialTests;
}
