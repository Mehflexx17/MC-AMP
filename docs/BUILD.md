# MC AMP — Build & Dependency Guide (Windows x64)

## 1. Bağımlılıklar ve Lisans Uyumluluğu

| Bileşen | Sürüm | Lisans | Açıklama |
|---|---|---|---|
| **JUCE** | 8.0.6 | AGPL-3.0 / Commercial | `external/JUCE/LICENSE.md`; dağıtım lisans envanteri henüz tamamlanmadı |
| **C++ Standard** | C++20 | - | MSVC / Clang-CL + Windows SDK |
| **CMake** | >= 3.22 | BSD-3-Clause | Yapılandırma sistemi |
| **Ninja** | >= 1.11 | Apache-2.0 | Hızlı derleme aracı |
| **Windows ASIO Bridge** | Dahili | GPL-3.0 | Tescilli Steinberg SDK olmadan doğrudan `HKLM\SOFTWARE\ASIO` ve `IASIO` COM arayüzü |

VST3, MIT lisanslı NeuralAmpModelerCore kullanır. CMake motorun sabit commit'ini ve Eigen alt modülünü indirir. Ayrıntılar ve üçüncü taraf lisansları için ilgili paketin `ThirdPartyLicenses` klasörüne bakın.

## 2. Kurulum ve Derleme

### Seçenek A: Taşınabilir Clang-CL + MSVC/WinSDK (`build.ps1`)
Proje kökündeki `build.ps1` betiği, `%LOCALAPPDATA%\DevTools` altındaki `clang-cl`, `lld-link`, `cmake`, `ninja` ve `msvc` araçlarını kullanarak statik CRT (`/MT` / `/MTd`) ile tek dosya taşınabilir çıktı üretir:

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1 -Config Release -RunTests
```

### Seçenek B: Visual Studio 2022 (MSVC) ile Standart CMake
```powershell
cmake -S . -B build/release -G "Visual Studio 17 2022" -A x64
cmake --build build/release --config Release -j 8
ctest --test-dir build/release -C Release --output-on-failure
```

## 3. Çıktı Konumları
- Uygulama: `build/release/MC_AMP_artefacts/Release/MC AMP.exe`
- Birim Testler: `build/release/bin/MC_AMP_Tests.exe`
- Taşınabilir Paket: `release/MC_AMP_Windows_x64/`
