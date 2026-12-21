# MC AMP

**MC AMP**, C++20 ve JUCE 8 kullanılarak geliştirilmiş, ücretsiz ve açık kaynaklı (**GPL-3.0**) bir Windows x64 gitar amfisi ve efekt işlemcisi masaüstü uygulamasıdır.

## Temel Özellikler

- **Gerçek Zamanlı Ses Motoru:**
  - **ASIO** (temiz oda COM `IASIO` köprüsü ile **ASIO4ALL v2** ve donanım ASIO sürücüleri desteği), **WASAPI** ve **DirectSound**.
  - Giriş/çıkış cihazı, kanal (Mono/Stereo), örnekleme hızı ve tampon boyutu seçimi.
  - Gerçek zamanlı kilitsiz (lock-free) giriş/çıkış kazancı, ana ses, seviye metreleri, clipping LED'leri ve cihaz yeniden bağlama.
- **Amfi ve Kabin Simülasyonu:**
  - 5 özgün amfi modeli: `Clean`, `Crunch`, `Classic Rock`, `High Gain`, `Modern Metal`.
  - Kontroller: `Gain`, `Bass`, `Middle`, `Treble`, `Presence`, `Master`, `Bypass`.
  - 4 dahili kabin modeli (`1x12 Vintage`, `2x12 Studio`, `4x12 Classic`, `4x12 Modern`) ve özel `.wav` Impulse Response (IR) yükleme.
- **14 Bağımsız DSP Efekti ve Modüler Sinyal Zinciri:**
  - `Noise Gate`, `Compressor`, `Overdrive`, `Distortion`, `Fuzz`, `Equalizer`, `Parametric EQ`, `Chorus`, `Flanger`, `Phaser`, `Delay`, `Reverb`, `Tremolo`, `Volume`.
  - Zincire efekt ekleme, silme, sıra değiştirme (yukarı/aşağı), bypass ve parametre sıfırlama.
- **MIDI Kontrol Sistemi:**
  - Ses cihazından bağımsız MIDI giriş cihazı seçimi.
  - MIDI CC eşleme, **MIDI Learn**, Program Change ile preset değiştirme, canlı aktivite göstergesi ve yerel kalıcı kayıt.
- **Preset Yöneticisi:**
  - 7 özgün başlangıç preseti (`Clean`, `Blues`, `Classic Rock`, `Hard Rock`, `Heavy Metal`, `Modern Metal`, `Ambient`).
  - Sürümlü JSON (`.mcamp.json`) formatında kaydetme, yükleme, arama, kategori/favori filtreleme, yeniden adlandırma, çoğaltma, silme ve içe/dışa aktarma.
- **Çift Dil Desteği (TR / EN):**
  - Varsayılan dil **Türkçe**; Ayarlar ekranından yeniden başlatma gerekmeden anında **Türkçe / English** geçişi.

## Derleme (Windows x64)

Ayrıntılı adımlar için [docs/BUILD.md](docs/BUILD.md) dosyasına bakın:

```powershell
# Debug derleme ve birim testler
powershell -ExecutionPolicy Bypass -File .\build.ps1 -Config Debug -RunTests

# Release derleme ve birim testler
powershell -ExecutionPolicy Bypass -File .\build.ps1 -Config Release -RunTests
```

## Lisans

Bu proje **GNU General Public License v3.0 (GPL-3.0)** altında lisanslanmıştır. Ayrıntılar için [LICENSE](LICENSE) dosyasına bakın.
