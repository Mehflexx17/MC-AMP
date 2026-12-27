#include "UpdateChecker.h"
#include <juce_events/juce_events.h>

#if JUCE_WINDOWS
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <winhttp.h>
#include <thread>
#include <atomic>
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

#if JUCE_WINDOWS
namespace
{
UpdateCheckResult queryLatestReleaseSync()
{
    UpdateCheckResult res;
    res.downloadUrl = "https://github.com/Mehflexx17/MC-AMP/releases";

    HINTERNET hSession = WinHttpOpen(L"MC-AMP-Updater/1.0",
                                     WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                     WINHTTP_NO_PROXY_NAME,
                                     WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession)
    {
        res.errorMessage = "WinHttpOpen failed";
        return res;
    }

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
                        res.updateAvailable = UpdateChecker::isNewerVersion(res.latestVersion, MC_AMP_VERSION_STR);

                        if (auto* assets = obj->getProperty("assets").getArray())
                        {
                            for (const auto& item : *assets)
                            {
                                if (auto* aObj = item.getDynamicObject())
                                {
                                    const auto name = aObj->getProperty("name").toString();
                                    if (name.endsWithIgnoreCase(".zip"))
                                    {
                                        res.assetZipUrl = aObj->getProperty("browser_download_url").toString();
                                        break;
                                    }
                                }
                            }
                        }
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
    return res;
}
} // namespace
#endif

void UpdateChecker::checkForUpdatesAsync(std::function<void(const UpdateCheckResult&)> callback)
{
#if JUCE_WINDOWS
    std::thread([cb = std::move(callback)]()
    {
        auto res = queryLatestReleaseSync();
        juce::MessageManager::callAsync([cb, res] { if (cb) cb(res); });
    }).detach();
#else
    UpdateCheckResult res;
    res.errorMessage = "Unsupported OS";
    if (callback) callback(res);
#endif
}

void UpdateChecker::checkAndAutoUpdateInBackground(std::function<void(const juce::String&)> onStatus)
{
#if JUCE_WINDOWS
    static std::atomic<bool> started { false };
    if (started.exchange(true))
        return;

    std::thread([cb = std::move(onStatus)]()
    {
        auto res = queryLatestReleaseSync();
        if (!res.success || !res.updateAvailable || res.assetZipUrl.isEmpty())
            return;

        if (cb)
        {
            auto ver = res.latestVersion;
            juce::MessageManager::callAsync([cb, ver] { cb("Updating " + ver + "..."); });
        }

        const auto currentExe = juce::File::getSpecialLocation(juce::File::currentExecutableFile);
        auto tempDir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("MC_AMP_AutoUpdate");
        tempDir.deleteRecursively();
        tempDir.createDirectory();

        auto zipFile = tempDir.getChildFile("update.zip");
        auto extractDir = tempDir.getChildFile("extracted");
        auto scriptFile = tempDir.getChildFile("apply_update.ps1");

        // Download & extract silently via PowerShell Invoke-WebRequest, then wait for PID exit, swap EXE, and relaunch
        const DWORD pid = GetCurrentProcessId();
        juce::String ps;
        ps << "$ErrorActionPreference = 'Stop'\n";
        ps << "Invoke-WebRequest -Uri '" << res.assetZipUrl << "' -OutFile '" << zipFile.getFullPathName() << "' -UseBasicParsing\n";
        ps << "Expand-Archive -Path '" << zipFile.getFullPathName() << "' -DestinationPath '" << extractDir.getFullPathName() << "' -Force\n";
        ps << "$newExe = Get-ChildItem -Path '" << extractDir.getFullPathName() << "' -Filter 'MC AMP FX.exe' -Recurse | Select-Object -First 1\n";
        ps << "if ($null -eq $newExe) { $newExe = Get-ChildItem -Path '" << extractDir.getFullPathName() << "' -Filter 'MC AMP.exe' -Recurse | Select-Object -First 1 }\n";
        ps << "if ($null -eq $newExe) { exit 1 }\n";
        ps << "Start-Sleep -Milliseconds 1200\n";
        ps << "Stop-Process -Id " << static_cast<int>(pid) << " -Force -ErrorAction SilentlyContinue\n";
        ps << "Start-Sleep -Milliseconds 600\n";
        ps << "Copy-Item -Path $newExe.FullName -Destination '" << currentExe.getFullPathName() << "' -Force\n";
        ps << "Start-Process -FilePath '" << currentExe.getFullPathName() << "'\n";
        ps << "Remove-Item -Path '" << tempDir.getFullPathName() << "' -Recurse -Force -ErrorAction SilentlyContinue\n";

        scriptFile.replaceWithText(ps);

        STARTUPINFOW si {};
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESHOWWINDOW;
        si.wShowWindow = SW_HIDE;
        PROCESS_INFORMATION pi {};

        juce::String cmd = "powershell.exe -NoProfile -WindowStyle Hidden -ExecutionPolicy Bypass -File \""
                         + scriptFile.getFullPathName() + "\"";
        std::wstring wCmd = cmd.toWideCharPointer();
        if (CreateProcessW(nullptr, wCmd.data(), nullptr, nullptr, FALSE,
                           CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
        {
            CloseHandle(pi.hProcess);
            CloseHandle(pi.hThread);
        }
    }).detach();
#else
    juce::ignoreUnused(onStatus);
#endif
}

void UpdateChecker::checkAndUpdateNow(std::function<void(const juce::String& status, bool restarting)> onStatus)
{
#if JUCE_WINDOWS
    static std::atomic<bool> busy { false };
    if (busy.exchange(true))
    {
        if (onStatus)
            onStatus(juce::String::fromUTF8("Güncelleme zaten kontrol ediliyor..."), false);
        return;
    }

    if (onStatus)
        onStatus(juce::String::fromUTF8("Güncelleme denetleniyor..."), false);

    std::thread([cb = std::move(onStatus)]()
    {
        auto finish = [&](const juce::String& msg, bool restarting)
        {
            busy.store(false);
            if (cb)
                juce::MessageManager::callAsync([cb, msg, restarting] { cb(msg, restarting); });
        };

        auto res = queryLatestReleaseSync();
        if (!res.success)
        {
            finish(juce::String::fromUTF8("Güncelleme kontrolü başarısız: ") + res.errorMessage, false);
            return;
        }
        if (!res.updateAvailable)
        {
            finish(juce::String::fromUTF8("En güncel sürüm kullanılıyor (v") + juce::String(MC_AMP_VERSION_STR) + ")", false);
            return;
        }
        if (res.assetZipUrl.isEmpty())
        {
            finish(juce::String::fromUTF8("Yeni sürüm bulundu (") + res.latestVersion
                   + juce::String::fromUTF8(") - GitHub Releases üzerinden indirebilirsiniz."), false);
            return;
        }

        if (cb)
        {
            const auto ver = res.latestVersion;
            juce::MessageManager::callAsync([cb, ver]
            {
                cb(juce::String::fromUTF8("Yeni sürüm indiriliyor (") + ver + ")...", false);
            });
        }

        const auto currentExe = juce::File::getSpecialLocation(juce::File::currentExecutableFile);
        auto tempDir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("MC_AMP_AutoUpdate");
        tempDir.deleteRecursively();
        tempDir.createDirectory();

        auto zipFile = tempDir.getChildFile("update.zip");
        auto extractDir = tempDir.getChildFile("extracted");
        auto scriptFile = tempDir.getChildFile("apply_update.ps1");

        const DWORD pid = GetCurrentProcessId();
        juce::String ps;
        ps << "$ErrorActionPreference = 'Stop'\n";
        ps << "Invoke-WebRequest -Uri '" << res.assetZipUrl << "' -OutFile '" << zipFile.getFullPathName() << "' -UseBasicParsing\n";
        ps << "Expand-Archive -Path '" << zipFile.getFullPathName() << "' -DestinationPath '" << extractDir.getFullPathName() << "' -Force\n";
        ps << "$newExe = Get-ChildItem -Path '" << extractDir.getFullPathName() << "' -Filter 'MC AMP FX.exe' -Recurse | Select-Object -First 1\n";
        ps << "if ($null -eq $newExe) { $newExe = Get-ChildItem -Path '" << extractDir.getFullPathName() << "' -Filter 'MC AMP.exe' -Recurse | Select-Object -First 1 }\n";
        ps << "if ($null -eq $newExe) { exit 1 }\n";
        ps << "Start-Sleep -Milliseconds 1400\n";
        ps << "Stop-Process -Id " << static_cast<int>(pid) << " -Force -ErrorAction SilentlyContinue\n";
        ps << "Start-Sleep -Milliseconds 600\n";
        ps << "Copy-Item -Path $newExe.FullName -Destination '" << currentExe.getFullPathName() << "' -Force\n";
        ps << "Start-Process -FilePath '" << currentExe.getFullPathName() << "'\n";
        ps << "Remove-Item -Path '" << tempDir.getFullPathName() << "' -Recurse -Force -ErrorAction SilentlyContinue\n";
        scriptFile.replaceWithText(ps);

        STARTUPINFOW si {};
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESHOWWINDOW;
        si.wShowWindow = SW_HIDE;
        PROCESS_INFORMATION pi {};

        juce::String cmd = "powershell.exe -NoProfile -WindowStyle Hidden -ExecutionPolicy Bypass -File \""
                         + scriptFile.getFullPathName() + "\"";
        std::wstring wCmd = cmd.toWideCharPointer();
        if (CreateProcessW(nullptr, wCmd.data(), nullptr, nullptr, FALSE,
                           CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
        {
            CloseHandle(pi.hProcess);
            CloseHandle(pi.hThread);
            finish(juce::String::fromUTF8("Uygulama güncellendi, yeniden açılıyor..."), true);
        }
        else
        {
            finish(juce::String::fromUTF8("Güncelleme betiği başlatılamadı."), false);
        }
    }).detach();
#else
    if (onStatus)
        onStatus("Unsupported OS", false);
#endif
}

} // namespace mcamp
