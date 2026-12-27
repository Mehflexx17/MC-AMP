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
    juce::String assetZipUrl;
    juce::String errorMessage;
};

class UpdateChecker
{
public:
    static void checkForUpdatesAsync(std::function<void(const UpdateCheckResult&)> callback);
    static void checkAndAutoUpdateInBackground(std::function<void(const juce::String&)> onStatus);
    static void checkAndUpdateNow(std::function<void(const juce::String& status, bool restarting)> onStatus);
    static bool isNewerVersion(const juce::String& latestTag, const juce::String& currentVersion);
};

} // namespace mcamp
