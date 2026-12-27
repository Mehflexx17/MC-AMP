# MC AMP — Açık Kaynak Gitar Amfisi ve Efekt İşlemcisi (Windows x64)

**MC AMP**, C++20 ve JUCE 8 kullanılarak sıfırdan geliştirilmiş, ücretsiz ve açık kaynaklı (**GPL-3.0**) profesyonel bir Windows x64 gitar amfisi, efekt işlemcisi, altyapı çalar ve kayıt stüdyosu uygulamasıdır.

> **Son Sürüm İndir (Kurulum Paketi):** [MC AMP FX v2.2.0 (Windows x64)](https://github.com/Mehflexx17/MC-AMP/releases/latest)

---

## Tanıtım Videosu

https://github.com/Mehflexx17/MC-AMP/raw/main/docs/media/tanitim.mp4

*(Videoyu eklemek için 1 dakikalık `.mp4` dosyanızı `docs/media/tanitim.mp4` adıyla bu klasöre yüklemeniz yeterlidir.)*

---

## Ekran Görüntüleri

### 1. 3D Amfi Kafası & Sinyal Yönlendirme Şeması
![MC AMP - Amfi Kafası](docs/media/01_amp_head.png)

### 2. 3D Stompbox Pedalboard & Altyapı Çalar
![MC AMP - Pedalboard](docs/media/02_pedalboard.png)

### 3. 3D Kabin Odası & Sürüklenebilir Mikrofon Yerleşimi
![MC AMP - Kabin ve Mikrofon](docs/media/03_cabinet_mic.png)

### 4. Gerçek Zamanlı Gitar Tuner (Akort Cihazı)
![MC AMP - Tuner](docs/media/04_tuner.png)

---

## Temel Özellikler

- **Gerçek Zamanlı Ses Motoru:**
  - **ASIO** (temiz oda COM `IASIO` köprüsü ile **ASIO4ALL v2**, **FL Studio ASIO** ve donanım ASIO desteği), **WASAPI** ve **DirectSound**.
  - Giriş/çıkış cihazı, kanal (Mono/Stereo), örnekleme hızı, tampon boyutu seçimi ve kilitsiz (lock-free) seviye metreleri.
- **12 Amfi Modeli & 10 Dahili Kabin + 4 Mikrofon:**
  - Amfiler: `Clean`, `Twin Jazz`, `Blackface Clean`, `Crunch`, `Blues Tweed`, `AC-30 Chime`, `Classic Rock`, `British 80s`, `Plexi Lead`, `High Gain`, `Recto Heavy`, `Modern Metal`.
  - Kabin & Mikrofon: 10 dahili kabin + özel `.wav` IR yükleme, fareyle sürüklenebilen 3D mikrofon (`Dyn 57`, `Cond 414`, `Rib 121`, `Tube 47`), Eksen, Mesafe ve Stüdyo Odası DSP'si.
- **18 Bağımsız 3D Stompbox DSP Pedalı:**
  - `Noise Gate` (Hysteresis + Hold + Tek Tıkla **OTO NOISE GATE**), `Compressor`, `Overdrive`, `Distortion`, `Fuzz`, `Equalizer`, `Parametric EQ`, `Chorus`, `Flanger`, `Phaser`, `Delay`, `Reverb`, `Tremolo`, `Volume`, `Wah`, `Clean Boost`, `Octaver`, `Tape Echo`.
- **Altyapı Çalar (MP3/WAV) & 24-bit WAV Kayıt Stüdyosu:**
  - Altyapı müziği gitar efektlerinden **hiç etkilenmeden** doğrudan çıkışa mikslenir (`Oynat`, `Durdur`, `Döngü`, `Ses`).
  - Çaldığınız gitar + altyapı miksini gerçek zamanlı olarak 24-bit `.wav` formatında kaydeder.
- **MIDI Kontrol, 18 Fabrika Preseti & Çift Dil (TR / EN):**
  - MIDI Learn, CC eşleme, Program Change, 18 hazır ton ve tek tıkla **TR / EN** dil geçişi.

## Derleme (Windows x64)

Ayrıntılı adımlar için [docs/BUILD.md](docs/BUILD.md) ve [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) dosyalarına bakın:

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1 -Config Release -RunTests
```

## Lisans

Bu proje **GNU General Public License v3.0 (GPL-3.0)** altında lisanslanmıştır. Ayrıntılar için [LICENSE](LICENSE) dosyasına bakın.
