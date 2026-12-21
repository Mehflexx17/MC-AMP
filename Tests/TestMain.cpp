#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <iostream>

class ConsoleTestLogger final : public juce::Logger
{
public:
    void logMessage(const juce::String& message) override
    {
        std::cout << message.toRawUTF8() << std::endl;
    }
};

int main(int argc, char* argv[])
{
    juce::ignoreUnused(argc, argv);
    ConsoleTestLogger logger;
    juce::Logger::setCurrentLogger(&logger);
    juce::ScopedJuceInitialiser_GUI juceInit;

    juce::UnitTestRunner runner;
    runner.runAllTests();

    int failures = 0;
    for (int i = 0; i < runner.getNumResults(); ++i)
    {
        if (auto* res = runner.getResult(i))
        {
            failures += res->failures;
            if (res->failures > 0)
            {
                std::cout << "FAILED TEST: " << res->unitTestName << " / " << res->subcategoryName << std::endl;
                for (const auto& msg : res->messages)
                    std::cout << "  " << msg.toRawUTF8() << std::endl;
            }
        }
    }

    juce::Logger::setCurrentLogger(nullptr);
    return failures == 0 ? 0 : 1;
}
