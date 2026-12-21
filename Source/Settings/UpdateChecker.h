#pragma once

#include <juce_core/juce_core.h>
#include <functional>

namespace mcamp
{

struct UpdateCheckResult
{
    bool success = false;
    bool updateAvailable = false;
    juce::String latestVersion;
    juce::String downloadUrl;
    juce::String errorMessage;
};

class UpdateChecker
{
public:
    static void checkForUpdatesAsync(std::function<void(const UpdateCheckResult&)> callback);
    static bool isNewerVersion(const juce::String& latestTag, const juce::String& currentVersion);
};

} // namespace mcamp
