#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <objbase.h>
#include <string>

#define IDR_MAIN_ICON      1
#define IDR_PAYLOAD_EXE    101

#define IDC_CHK_DESKTOP    201
#define IDC_CHK_STARTMENU  202
#define IDC_CHK_LAUNCH     203
#define IDC_PROGRESS       204
#define IDC_BTN_INSTALL    205
#define IDC_BTN_CANCEL     206
#define IDC_LBL_STATUS     207

static HFONT gFontTitle = nullptr;
static HFONT gFontNormal = nullptr;
static HWND gChkDesktop = nullptr;
static HWND gChkStartMenu = nullptr;
static HWND gChkLaunch = nullptr;
static HWND gProgress = nullptr;
static HWND gBtnInstall = nullptr;
static HWND gLblStatus = nullptr;

static std::wstring getInstallDir()
{
    wchar_t localApp[MAX_PATH] {};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, localApp)))
        return std::wstring(localApp) + L"\\MC AMP";
    return L"C:\\MC AMP";
}

static bool createShortcut(const std::wstring& lnkPath, const std::wstring& targetExe, const std::wstring& workDir)
{
    IShellLinkW* psl = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, reinterpret_cast<void**>(&psl));
    if (FAILED(hr) || !psl) return false;

    psl->SetPath(targetExe.c_str());
    psl->SetWorkingDirectory(workDir.c_str());
    psl->SetDescription(L"MC AMP Gitar Amfisi ve Efekt Islemcisi");

    IPersistFile* ppf = nullptr;
    hr = psl->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&ppf));
    if (SUCCEEDED(hr) && ppf)
    {
        hr = ppf->Save(lnkPath.c_str(), TRUE);
        ppf->Release();
    }
    psl->Release();
    return SUCCEEDED(hr);
}

static bool extractPayloadExe(const std::wstring& destPath)
{
    HRSRC hRes = FindResourceW(nullptr, MAKEINTRESOURCEW(IDR_PAYLOAD_EXE), RT_RCDATA);
    if (!hRes) return false;
    HGLOBAL hData = LoadResource(nullptr, hRes);
    if (!hData) return false;
    DWORD size = SizeofResource(nullptr, hRes);
    void* ptr = LockResource(hData);
    if (!ptr || size == 0) return false;

    HANDLE hFile = CreateFileW(destPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return false;

    DWORD written = 0;
    BOOL ok = WriteFile(hFile, ptr, size, &written, nullptr);
    CloseHandle(hFile);
    return ok && written == size;
}

static void runInstallation(HWND hwnd)
{
    EnableWindow(gBtnInstall, FALSE);
    SendMessageW(gProgress, PBM_SETPOS, 20, 0);
    SetWindowTextW(gLblStatus, L"Kurulum klasoru hazirlaniyor...");

    const std::wstring installDir = getInstallDir();
    SHCreateDirectoryExW(nullptr, installDir.c_str(), nullptr);

    // Stop running MC AMP if any
    HWND existing = FindWindowW(nullptr, L"MC AMP");
    if (existing) PostMessageW(existing, WM_CLOSE, 0, 0);
    Sleep(300);

    SendMessageW(gProgress, PBM_SETPOS, 50, 0);
    SetWindowTextW(gLblStatus, L"MC AMP.exe kopyalaniyor...");

    const std::wstring exePath = installDir + L"\\MC AMP.exe";
    if (!extractPayloadExe(exePath))
    {
        MessageBoxW(hwnd, L"MC AMP.exe dosyasi cikarilamadi. Lutfen acik olan uygulamayi kapatip tekrar deneyin.",
                    L"Kurulum Hatasi", MB_ICONERROR | MB_OK);
        EnableWindow(gBtnInstall, TRUE);
        return;
    }

    SendMessageW(gProgress, PBM_SETPOS, 80, 0);
    SetWindowTextW(gLblStatus, L"Kisayollar olusturuluyor...");

    if (SendMessageW(gChkDesktop, BM_GETCHECK, 0, 0) == BST_CHECKED)
    {
        wchar_t desk[MAX_PATH] {};
        if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_DESKTOPDIRECTORY, nullptr, 0, desk)))
            createShortcut(std::wstring(desk) + L"\\MC AMP.lnk", exePath, installDir);
    }

    if (SendMessageW(gChkStartMenu, BM_GETCHECK, 0, 0) == BST_CHECKED)
    {
        wchar_t progs[MAX_PATH] {};
        if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_PROGRAMS, nullptr, 0, progs)))
        {
            std::wstring menuDir = std::wstring(progs) + L"\\MC AMP";
            SHCreateDirectoryExW(nullptr, menuDir.c_str(), nullptr);
            createShortcut(menuDir + L"\\MC AMP.lnk", exePath, installDir);
        }
    }

    SendMessageW(gProgress, PBM_SETPOS, 100, 0);
    SetWindowTextW(gLblStatus, L"Kurulum basariyla tamamlandi!");

    const bool launchNow = (SendMessageW(gChkLaunch, BM_GETCHECK, 0, 0) == BST_CHECKED);
    MessageBoxW(hwnd, L"MC AMP kurulumu basariyla tamamlandi!", L"MC AMP Kurulum", MB_ICONINFORMATION | MB_OK);

    if (launchNow)
        ShellExecuteW(nullptr, L"open", exePath.c_str(), nullptr, installDir.c_str(), SW_SHOWNORMAL);

    PostQuitMessage(0);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
        case WM_CREATE:
        {
            gFontTitle = CreateFontW(22, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                     OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
            gFontNormal = CreateFontW(16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                      OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");

            HWND hTitle = CreateWindowW(L"STATIC", L"MC AMP v1.8.0 - Kurulum Sihirbazi",
                                        WS_CHILD | WS_VISIBLE, 22, 18, 440, 28, hwnd, nullptr, nullptr, nullptr);
            SendMessageW(hTitle, WM_SETFONT, reinterpret_cast<WPARAM>(gFontTitle), TRUE);

            std::wstring dirText = L"Kurulum Konumu: " + getInstallDir();
            HWND hDir = CreateWindowW(L"STATIC", dirText.c_str(),
                                      WS_CHILD | WS_VISIBLE, 22, 54, 440, 22, hwnd, nullptr, nullptr, nullptr);
            SendMessageW(hDir, WM_SETFONT, reinterpret_cast<WPARAM>(gFontNormal), TRUE);

            gChkDesktop = CreateWindowW(L"BUTTON", L"Masaustune kisayol olusturulsun mu? (MC AMP)",
                                        WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, 22, 92, 420, 24,
                                        hwnd, reinterpret_cast<HMENU>(IDC_CHK_DESKTOP), nullptr, nullptr);
            SendMessageW(gChkDesktop, WM_SETFONT, reinterpret_cast<WPARAM>(gFontNormal), TRUE);
            SendMessageW(gChkDesktop, BM_SETCHECK, BST_CHECKED, 0);

            gChkStartMenu = CreateWindowW(L"BUTTON", L"Baslat Menusune kisayol eklensin mi?",
                                          WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, 22, 122, 420, 24,
                                          hwnd, reinterpret_cast<HMENU>(IDC_CHK_STARTMENU), nullptr, nullptr);
            SendMessageW(gChkStartMenu, WM_SETFONT, reinterpret_cast<WPARAM>(gFontNormal), TRUE);
            SendMessageW(gChkStartMenu, BM_SETCHECK, BST_CHECKED, 0);

            gChkLaunch = CreateWindowW(L"BUTTON", L"Kurulum bitince MC AMP otomatik baslatilsin",
                                       WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, 22, 152, 420, 24,
                                       hwnd, reinterpret_cast<HMENU>(IDC_CHK_LAUNCH), nullptr, nullptr);
            SendMessageW(gChkLaunch, WM_SETFONT, reinterpret_cast<WPARAM>(gFontNormal), TRUE);
            SendMessageW(gChkLaunch, BM_SETCHECK, BST_CHECKED, 0);

            gLblStatus = CreateWindowW(L"STATIC", L"Kuruluma hazir. Devam etmek icin 'Kur' butonuna tiklayin.",
                                       WS_CHILD | WS_VISIBLE, 22, 192, 440, 20,
                                       hwnd, reinterpret_cast<HMENU>(IDC_LBL_STATUS), nullptr, nullptr);
            SendMessageW(gLblStatus, WM_SETFONT, reinterpret_cast<WPARAM>(gFontNormal), TRUE);

            gProgress = CreateWindowW(PROGRESS_CLASSW, nullptr, WS_CHILD | WS_VISIBLE | PBS_SMOOTH,
                                      22, 218, 440, 20, hwnd, reinterpret_cast<HMENU>(IDC_PROGRESS), nullptr, nullptr);
            SendMessageW(gProgress, PBM_SETRANGE, 0, MAKELPARAM(0, 100));

            gBtnInstall = CreateWindowW(L"BUTTON", L"Kur", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
                                        272, 254, 90, 30, hwnd, reinterpret_cast<HMENU>(IDC_BTN_INSTALL), nullptr, nullptr);
            SendMessageW(gBtnInstall, WM_SETFONT, reinterpret_cast<WPARAM>(gFontNormal), TRUE);

            HWND hCancel = CreateWindowW(L"BUTTON", L"Iptal", WS_CHILD | WS_VISIBLE,
                                         372, 254, 90, 30, hwnd, reinterpret_cast<HMENU>(IDC_BTN_CANCEL), nullptr, nullptr);
            SendMessageW(hCancel, WM_SETFONT, reinterpret_cast<WPARAM>(gFontNormal), TRUE);
            return 0;
        }
        case WM_COMMAND:
        {
            const int id = LOWORD(wParam);
            if (id == IDC_BTN_INSTALL)
                runInstallation(hwnd);
            else if (id == IDC_BTN_CANCEL)
                PostQuitMessage(0);
            return 0;
        }
        case WM_DESTROY:
            if (gFontTitle) DeleteObject(gFontTitle);
            if (gFontNormal) DeleteObject(gFontNormal);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR, int nCmdShow)
{
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    INITCOMMONCONTROLSEX icc { sizeof(icc), ICC_PROGRESS_CLASS };
    InitCommonControlsEx(&icc);

    WNDCLASSEXW wc {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hIcon = LoadIconW(hInstance, MAKEINTRESOURCEW(IDR_MAIN_ICON));
    wc.hIconSm = wc.hIcon;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"McAmpInstallerClass";
    RegisterClassExW(&wc);

    const int w = 500, h = 335;
    const int sx = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
    const int sy = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;

    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"MC AMP v1.8.0 Kurulum",
                                WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                                sx, sy, w, h, nullptr, nullptr, hInstance, nullptr);
    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg {};
    while (GetMessageW(&msg, nullptr, 0, 0))
    {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    CoUninitialize();
    return 0;
}
