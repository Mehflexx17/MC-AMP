#include "UpdateChecker.h"
#include <juce_events/juce_events.h>

#if JUCE_WINDOWS
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <winhttp.h>
#include <thread>
#endif

namespace mcamp
{

bool UpdateChecker::isNewerVersion(const juce::String& latestTag, const juce::String& currentVersion)
{
    auto clean = [](juce::String s)
    {
        s = s.trim();
        if (s.startsWithIgnoreCase("v"))
            s = s.substring(1);
        return s;
    };

    auto a = juce::StringArray::fromTokens(clean(latestTag), ".", "");
    auto b = juce::StringArray::fromTokens(clean(currentVersion), ".", "");

    const int maxParts = juce::jmax(a.size(), b.size());
    for (int i = 0; i < maxParts; ++i)
    {
        const int va = (i < a.size()) ? a[i].getIntValue() : 0;
        const int vb = (i < b.size()) ? b[i].getIntValue() : 0;
        if (va > vb) return true;
        if (va < vb) return false;
    }
    return false;
}

void UpdateChecker::checkForUpdatesAsync(std::function<void(const UpdateCheckResult&)> callback)
{
#if JUCE_WINDOWS
    std::thread([cb = std::move(callback)]()
    {
        UpdateCheckResult res;
        res.downloadUrl = "https://github.com/Mehflexx17/MC-AMP/releases";

        HINTERNET hSession = WinHttpOpen(L"MC-AMP-Updater/1.0",
                                         WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                         WINHTTP_NO_PROXY_NAME,
                                         WINHTTP_NO_PROXY_BYPASS, 0);
        if (hSession)
        {
            HINTERNET hConnect = WinHttpConnect(hSession, L"api.github.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
            if (hConnect)
            {
                HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"GET",
                                                        L"/repos/Mehflexx17/MC-AMP/releases/latest",
                                                        nullptr, WINHTTP_NO_REFERER,
                                                        WINHTTP_DEFAULT_ACCEPT_TYPES,
                                                        WINHTTP_FLAG_SECURE);
                if (hRequest)
                {
                    LPCWSTR headers = L"User-Agent: MC-AMP-Desktop\r\nAccept: application/vnd.github+json\r\n";
                    if (WinHttpSendRequest(hRequest, headers, static_cast<DWORD>(-1),
                                           WINHTTP_NO_REQUEST_DATA, 0, 0, 0)
                        && WinHttpReceiveResponse(hRequest, nullptr))
                    {
                        DWORD statusCode = 0;
                        DWORD sz = sizeof(statusCode);
                        WinHttpQueryHeaders(hRequest,
                                            WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                            WINHTTP_HEADER_NAME_BY_INDEX,
                                            &statusCode, &sz, WINHTTP_NO_HEADER_INDEX);

                        juce::String body;
                        DWORD avail = 0;
                        while (WinHttpQueryDataAvailable(hRequest, &avail) && avail > 0)
                        {
                            std::string buf(avail, '\0');
                            DWORD read = 0;
                            if (WinHttpReadData(hRequest, buf.data(), avail, &read))
                                body += juce::String::fromUTF8(buf.data(), static_cast<int>(read));
                        }

                        if (statusCode == 200)
                        {
                            auto parsed = juce::JSON::parse(body);
                            if (auto* obj = parsed.getDynamicObject())
                            {
                                res.success = true;
                                res.latestVersion = obj->getProperty("tag_name").toString();
                                if (obj->hasProperty("html_url"))
                                    res.downloadUrl = obj->getProperty("html_url").toString();
                                res.updateAvailable = isNewerVersion(res.latestVersion, MC_AMP_VERSION_STR);
                            }
                        }
                        else if (statusCode == 404)
                        {
                            res.success = true;
                            res.updateAvailable = false;
                            res.latestVersion = MC_AMP_VERSION_STR;
                        }
                        else
                        {
                            res.errorMessage = "HTTP " + juce::String(static_cast<int>(statusCode));
                        }
                    }
                    else
                    {
                        res.errorMessage = "Network request failed";
                    }
                    WinHttpCloseHandle(hRequest);
                }
                WinHttpCloseHandle(hConnect);
            }
            WinHttpCloseHandle(hSession);
        }

        juce::MessageManager::callAsync([cb, res] { if (cb) cb(res); });
    }).detach();
#else
    UpdateCheckResult res;
    res.errorMessage = "Unsupported OS";
    if (callback) callback(res);
#endif
}

} // namespace mcamp
