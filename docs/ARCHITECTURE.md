# MC AMP — Yazılım Mimarisi

## Dizin Yapısı

- `Source/Application/` — `McAmpApplication` ve `MainWindow` yaşam döngüsü.
- `Source/Audio/` — `AudioEngine` (gerçek zamanlı ses iş parçacığı) ve `AsioBridge` (temiz oda Windows ASIO `IASIO` COM sürücü köprüsü).
- `Source/DSP/` — `DspUtils` (Biquad filtreler, DC blocker, asimetrik tüp/diyot dalga şekillendiriciler, denormal koruması).
- `Source/Amplifier/` — `AmplifierEngine` (5 amfi modeli ve 3-bant ton yığını + presence/master).
- `Source/Cabinet/` — `CabinetSimulator` (4 dahili sentezlenmiş kabin IR'ı ve `.wav` IR konvolüsyonu).
- `Source/Effects/` — `EffectBase`, 14 bağımsız DSP efekti (`AllEffects`) ve modüler `EffectsChain`.
- `Source/MIDI/` — `MidiController` (MIDI cihaz yönetimi, CC öğrenme, Program Change, kalıcı JSON eşleme).
- `Source/Presets/` — `PresetManager` (sürümlü `.mcamp.json` formatı, 7 fabrika preseti, arama/filtre/içe-dışa aktarma).
- `Source/Localization/` — `LocalizationManager` (dinamik TR/EN sözlük ve `ChangeBroadcaster`).
- `Source/Settings/` — `AppSettings` (`%APPDATA%/MC AMP/settings.json`).
- `Source/UI/` — Özgün `LookAndFeel_McAmp` ve 6 ana ekran (`HomeView`, `AmplifierView`, `EffectsView`, `MidiView`, `PresetsView`, `SettingsView`).

## Gerçek Zamanlı Ses İş Parçacığı Kuralları

`AudioEngine::audioDeviceIOCallbackWithContext` içinde:
- Dinamik bellek ayırma (`new`, `malloc`, `std::vector` büyütme) yapılmaz.
- Bloke edici kilit (`mutex`) kullanılmaz (`EffectsChain` `SpinLock::ScopedTryLockType` ile kilit beklemez).
- Disk erişimi veya UI çağrısı yapılmaz.
- Tüm parametreler `std::atomic<float>` / `std::atomic<int>` / `std::atomic<bool>` üzerinden lock-free aktarılır.
