#include "LocalizationManager.h"

namespace mcamp
{

LocalizationManager& LocalizationManager::getInstance()
{
    static LocalizationManager instance;
    return instance;
}

LocalizationManager::LocalizationManager()
{
    initializeDictionaries();
}

void LocalizationManager::setLanguage(Language lang)
{
    if (currentLanguage != lang)
    {
        currentLanguage = lang;
        sendChangeMessage();
    }
}

juce::String LocalizationManager::getLanguageCode() const noexcept
{
    return currentLanguage == Language::Turkish ? "tr" : "en";
}

void LocalizationManager::setLanguageFromCode(const juce::String& code)
{
    if (code.equalsIgnoreCase("en"))
        setLanguage(Language::English);
    else
        setLanguage(Language::Turkish);
}

juce::String LocalizationManager::translate(const juce::String& key) const
{
    const auto& primary = (currentLanguage == Language::Turkish) ? turkishStrings : englishStrings;
    if (auto it = primary.find(key); it != primary.end())
        return it->second;

    const auto& fallback = (currentLanguage == Language::Turkish) ? englishStrings : turkishStrings;
    if (auto it = fallback.find(key); it != fallback.end())
        return it->second;

    return "[" + key + "]";
}

juce::String LocalizationManager::translate(const juce::String& key, const juce::String& arg1) const
{
    return translate(key).replace("{0}", arg1);
}

juce::String LocalizationManager::translate(const juce::String& key, const juce::String& arg1, const juce::String& arg2) const
{
    return translate(key).replace("{0}", arg1).replace("{1}", arg2);
}

bool LocalizationManager::hasKey(const juce::String& key) const
{
    return turkishStrings.find(key) != turkishStrings.end()
        && englishStrings.find(key) != englishStrings.end();
}

juce::StringArray LocalizationManager::getAllKeys() const
{
    juce::StringArray keys;
    for (const auto& [k, v] : turkishStrings)
        keys.add(k);
    return keys;
}

void LocalizationManager::initializeDictionaries()
{
    auto add = [this](const juce::String& key, const char* trText, const char* enText)
    {
        turkishStrings[key] = juce::String::fromUTF8(trText);
        englishStrings[key] = juce::String::fromUTF8(enText);
    };

    // App & Branding
    add("app.name", "MC AMP", "MC AMP");
    add("app.tagline", "Açık Kaynak Gitar Amfisi ve Efekt İşlemcisi", "Open Source Guitar Amplifier & Effects Processor");
    add("app.version", "Sürüm {0}", "Version {0}");
    add("app.ready", "Hazır", "Ready");

    // Navigation
    add("nav.home", "STÜDYO", "STUDIO");
    add("nav.amplifier", "AMFİ", "AMPLIFIER");
    add("nav.effects", "EFEKTLER", "EFFECTS");
    add("nav.midi", "MIDI", "MIDI");
    add("nav.presets", "PRESETLER", "PRESETS");
    add("nav.settings", "AYARLAR", "SETTINGS");

    // Common Actions & States
    add("common.on", "AÇIK", "ON");
    add("common.off", "KAPALI", "OFF");
    add("common.bypass", "BYPASS", "BYPASS");
    add("common.active", "AKTİF", "ACTIVE");
    add("common.reset", "Sıfırla", "Reset");
    add("common.save", "Kaydet", "Save");
    add("common.load", "Yükle", "Load");
    add("common.delete", "Sil", "Delete");
    add("common.rename", "Yeniden Adlandır", "Rename");
    add("common.duplicate", "Çoğalt", "Duplicate");
    add("common.import", "İçe Aktar", "Import");
    add("common.export", "Dışa Aktar", "Export");
    add("common.cancel", "İptal", "Cancel");
    add("common.apply", "Uygula", "Apply");
    add("common.browse", "Gözat...", "Browse...");
    add("common.search", "Ara...", "Search...");
    add("common.add", "Ekle", "Add");
    add("common.remove", "Kaldır", "Remove");
    add("common.up", "Yukarı", "Up");
    add("common.down", "Aşağı", "Down");
    add("common.clip", "CLIP", "CLIP");
    add("common.connected", "Bağlı", "Connected");
    add("common.disconnected", "Bağlı Değil", "Disconnected");
    add("common.none", "Yok", "None");
    add("common.default", "Varsayılan", "Default");

    // Home Screen
    add("home.title", "Sinyal Genel Bakışı", "Signal Overview");
    add("home.current_preset", "Aktif Preset", "Current Preset");
    add("home.audio_status", "Ses Motoru Durumu", "Audio Engine Status");
    add("home.input_meter", "Giriş Seviyesi", "Input Level");
    add("home.output_meter", "Çıkış Seviyesi", "Output Level");
    add("home.master_volume", "Ana Ses", "Master Volume");
    add("home.input_gain", "Giriş Kazancı", "Input Gain");
    add("home.output_gain", "Çıkış Kazancı", "Output Gain");
    add("home.signal_chain", "Sinyal Zinciri", "Signal Chain");
    add("home.cpu_usage", "CPU Kullanımı", "CPU Usage");
    add("home.audio_shortcut", "Ses Ayarları", "Audio Setup");
    add("home.midi_status", "MIDI Durumu", "MIDI Status");
    add("home.quick_presets", "Hızlı Presetler", "Quick Presets");
    add("home.sample_rate", "Örnekleme Hızı", "Sample Rate");
    add("home.buffer_size", "Tampon Boyutu", "Buffer Size");
    add("home.latency", "Gecikme", "Latency");

    // Amplifier & Cabinet
    add("amp.title", "Amfi ve Kabin Simülasyonu", "Amplifier & Cabinet Simulation");
    add("amp.model", "Amfi Modeli", "Amp Model");
    add("amp.model.clean", "Clean", "Clean");
    add("amp.model.twin_jazz", "Twin Jazz", "Twin Jazz");
    add("amp.model.blackface_clean", "Blackface Clean", "Blackface Clean");
    add("amp.model.crunch", "Crunch", "Crunch");
    add("amp.model.blues_tweed", "Blues Tweed", "Blues Tweed");
    add("amp.model.ac30_chime", "AC-30 Chime", "AC-30 Chime");
    add("amp.model.classic_rock", "Classic Rock", "Classic Rock");
    add("amp.model.british_80s", "British 80s", "British 80s");
    add("amp.model.plexi_lead", "Plexi Lead", "Plexi Lead");
    add("amp.model.high_gain", "High Gain", "High Gain");
    add("amp.model.recto_heavy", "Recto Heavy", "Recto Heavy");
    add("amp.model.modern_metal", "Modern Metal", "Modern Metal");
    add("amp.gain", "Gain", "Gain");
    add("amp.bass", "Bass", "Bass");
    add("amp.middle", "Middle", "Middle");
    add("amp.treble", "Treble", "Treble");
    add("amp.presence", "Presence", "Presence");
    add("amp.master", "Master", "Master");
    add("amp.dynamics", "Dinamik Amfi", "Dynamic Amp");
    add("cab.title", "Kabin Simülasyonu", "Cabinet Simulation");
    add("cab.model", "Kabin Modeli", "Cabinet Model");
    add("cab.load_ir", "IR Dosyası Yükle (.wav)", "Load IR File (.wav)");
    add("cab.level", "Kabin Seviyesi", "Cabinet Level");
    add("cab.builtin_1x12", "1x12 Açık Arka", "1x12 Open Back");
    add("cab.builtin_1x12_tweed", "1x12 Tweed Blues", "1x12 Tweed Blues");
    add("cab.builtin_1x12_alnico", "1x12 Alnico Blue", "1x12 Alnico Blue");
    add("cab.builtin_2x12", "2x12 Stüdyo", "2x12 Studio");
    add("cab.builtin_2x12_boutique", "2x12 Boutique", "2x12 Boutique");
    add("cab.builtin_2x12_jazz", "2x12 Jazz Clean", "2x12 Jazz Clean");
    add("cab.builtin_4x12_classic", "4x12 Klasik Rock", "4x12 Classic Rock");
    add("cab.builtin_4x12_green", "4x12 Greenback", "4x12 Greenback");
    add("cab.builtin_4x12_metal", "4x12 Heavy Metal", "4x12 Heavy Metal");
    add("cab.builtin_4x12_modern", "4x12 Modern Metal", "4x12 Modern Metal");
    add("cab.custom_ir", "Özel IR: {0}", "Custom IR: {0}");

    // Effects
    add("fx.title", "Modüler Efekt Zinciri", "Modular Effects Chain");
    add("fx.add_effect", "Efekt Ekle", "Add Effect");
    add("fx.empty_chain", "Efekt zinciri boş. Başlamak için bir efekt ekleyin.", "Effects chain is empty. Add an effect to begin.");
    add("fx.noise_gate", "Noise Gate", "Noise Gate");
    add("fx.noise_gate.desc", "Giriş sinyalindeki istenmeyen dip gürültüsünü bastırır.", "Suppresses unwanted background noise in the input signal.");
    add("fx.compressor", "Compressor", "Compressor");
    add("fx.compressor.desc", "Dinamik aralığı dengeler ve sustain süresini uzatır.", "Balances dynamic range and extends sustain.");
    add("fx.overdrive", "Overdrive", "Overdrive");
    add("fx.overdrive.desc", "Sıcak, tüp benzeri yumuşak kırılma karakteri ekler.", "Adds warm, tube-like soft clipping saturation.");
    add("fx.distortion", "Distortion", "Distortion");
    add("fx.distortion.desc", "Yoğun ve keskin harmonik doygunluk üretir.", "Produces dense and aggressive harmonic saturation.");
    add("fx.fuzz", "Fuzz", "Fuzz");
    add("fx.fuzz.desc", "Klasik kare dalga karakterli kalın fuzz tonu sağlar.", "Delivers thick vintage square-wave fuzz tone.");
    add("fx.equalizer", "Equalizer", "Equalizer");
    add("fx.equalizer.desc", "Çok bantlı grafik frekans şekillendirici.", "Multi-band graphic frequency shaper.");
    add("fx.parametric_eq", "Parametric EQ", "Parametric EQ");
    add("fx.parametric_eq.desc", "Hassas frekans, kazanç ve Q kontrollü parametrik ekolayzer.", "Precision parametric equalizer with frequency, gain, and Q controls.");
    add("fx.chorus", "Chorus", "Chorus");
    add("fx.chorus.desc", "Modüle edilmiş gecikme ile zengin ve geniş stereo doku oluşturur.", "Creates rich, wide stereo texture using modulated delay.");
    add("fx.flanger", "Flanger", "Flanger");
    add("fx.flanger.desc", "Tarak filtresi taraması ile karakteristik jet efekti üretir.", "Generates sweeping comb-filter jet modulation.");
    add("fx.phaser", "Phaser", "Phaser");
    add("fx.phaser.desc", "All-pass filtre aşamalarıyla dönen faz hareketi ekler.", "Adds swirling phase movement via all-pass filter stages.");
    add("fx.delay", "Delay", "Delay");
    add("fx.delay.desc", "Geri besleme ve miks kontrollü temiz/analog eko.", "Clean/analog echo with feedback and mix controls.");
    add("fx.reverb", "Reverb", "Reverb");
    add("fx.reverb.desc", "Oda ve salon akustik yansıma simülasyonu.", "Room and hall acoustic space simulation.");
    add("fx.tremolo", "Tremolo", "Tremolo");
    add("fx.tremolo.desc", "LFO tabanlı ritmik ses genliği modülasyonu.", "LFO-driven rhythmic amplitude modulation.");
    add("fx.volume", "Volume", "Volume");
    add("fx.volume.desc", "Zincir içi temiz seviye ve boost kontrolü.", "In-chain clean level and boost control.");
    add("fx.wah", "Wah", "Wah");
    add("fx.wah.desc", "Klasik ifade ve auto-wah rezonans filtresi.", "Classic expression and auto-wah resonant filter.");
    add("fx.clean_boost", "Clean Boost", "Clean Boost");
    add("fx.clean_boost.desc", "Şeffaf seviye artışı ve mid vurgusu.", "Transparent level boost with mid-range push.");
    add("fx.octaver", "Octaver", "Octaver");
    add("fx.octaver.desc", "Alt oktav (-1) ve üst oktav (+1) armoni ekler.", "Adds sub-octave (-1) and octave-up (+1) harmonics.");
    add("fx.tape_echo", "Tape Echo", "Tape Echo");
    add("fx.tape_echo.desc", "Sıcak analog bant eko ve flutter modülasyonu.", "Warm analog tape echo with flutter modulation.");

    // MIDI
    add("midi.title", "MIDI Kontrol ve Öğrenme", "MIDI Control & Learn");
    add("midi.device", "MIDI Giriş Cihazı", "MIDI Input Device");
    add("midi.no_devices", "MIDI cihazı bulunamadı", "No MIDI devices found");
    add("midi.activity", "MIDI Aktivitesi", "MIDI Activity");
    add("midi.learn", "MIDI Öğren", "MIDI Learn");
    add("midi.learning", "MIDI bekleniyor...", "Waiting for MIDI...");
    add("midi.mappings", "MIDI Eşlemeleri", "MIDI Mappings");
    add("midi.cc", "CC #{0}", "CC #{0}");
    add("midi.pc", "Program Değişikliği", "Program Change");
    add("midi.target", "Hedef Parametre", "Target Parameter");
    add("midi.clear_all", "Tüm Eşlemeleri Temizle", "Clear All Mappings");

    // Presets
    add("presets.title", "Preset Yöneticisi", "Preset Manager");
    add("presets.category", "Kategori", "Category");
    add("presets.all", "Tümü", "All");
    add("presets.favorites", "Favoriler", "Favorites");
    add("presets.save_new", "Yeni Preset Kaydet", "Save New Preset");
    add("presets.name_prompt", "Preset Adı", "Preset Name");
    add("presets.category_prompt", "Kategori", "Category");

    // Settings
    add("settings.title", "Uygulama ve Donanım Ayarları", "Application & Hardware Settings");
    add("settings.audio_section", "Ses Donanımı", "Audio Hardware");
    add("settings.driver_type", "Ses Sürücüsü (ASIO / WASAPI)", "Audio Driver (ASIO / WASAPI)");
    add("settings.input_device", "Giriş Cihazı", "Input Device");
    add("settings.output_device", "Çıkış Cihazı", "Output Device");
    add("settings.input_channels", "Giriş Kanalları", "Input Channels");
    add("settings.output_channels", "Çıkış Kanalları", "Output Channels");
    add("settings.sample_rate", "Örnekleme Hızı", "Sample Rate");
    add("settings.buffer_size", "Tampon Boyutu", "Buffer Size");
    add("settings.reconnect", "Cihazları Yenile / Bağlan", "Refresh / Reconnect Devices");
    add("settings.asio_panel", "ASIO Kontrol Paneli", "ASIO Control Panel");
    add("settings.midi_section", "MIDI Ayarları", "MIDI Settings");
    add("settings.app_section", "Uygulama Tercihleri", "Application Preferences");
    add("settings.language", "Uygulama Dili", "Application Language");
    add("settings.language_tr", "Türkçe", "Turkish (Türkçe)");
    add("settings.language_en", "İngilizce (English)", "English");
    add("settings.theme", "Tema", "Theme");
    add("settings.theme_charcoal_orange", "Koyu Antrasit & Turuncu", "Dark Charcoal & Orange");
    add("settings.ui_scale", "Arayüz Ölçeği", "UI Scaling");
    add("settings.preset_dir", "Preset Klasörü", "Preset Directory");
    add("settings.auto_audio", "Açılışta Son Ses Cihazına Bağlan", "Auto-connect Last Audio Device on Startup");
    add("settings.about", "MC AMP Hakkında", "About MC AMP");
    add("settings.about_desc", "MC AMP, C++20 ve JUCE ile geliştirilmiş ücretsiz, açık kaynaklı (GPL-3.0) bir Windows gitar amfisi ve efekt işlemcisidir.", "MC AMP is a free, open-source (GPL-3.0) Windows guitar amplifier and effects processor built with C++20 and JUCE.");

    // Studio Rig & Updates
    add("studio.pedals_rack", "Pedallar & Efektler", "Pedals & Effects");
    add("studio.cabinets_rack", "Kabinler & IR", "Cabinets & IR");
    add("studio.quick_presets", "Hızlı Presetler", "Quick Presets");
    add("studio.signal_flow", "Sinyal Zinciri", "Signal Chain");
    add("studio.add_pedal", "+ Ekle", "+ Add");
    add("studio.stage_amp", "AMFİ KAFASI", "AMP HEAD");
    add("studio.stage_pedals", "PEDALBOARD", "PEDALBOARD");
    add("studio.stage_cab", "KABİN & MİKSER", "CABINET & MIXER");
    add("studio.stage_tuner", "TUNER (AKORT)", "TUNER");
    add("studio.tuner_play", "Akort etmek için bir tel çalın...", "Pluck a string to tune...");
    add("studio.auto_gate", "OTO NOISE GATE", "AUTO GATE");
    add("cab.mic_model", "Mikrofon", "Microphone");
    add("cab.mic_axis", "Eksen (Merkez-Kenar)", "Axis (Cap-Edge)");
    add("cab.mic_distance", "Mesafe (Yakın-Uzak)", "Distance (Close-Far)");
    add("cab.room_mix", "Stüdyo Odası", "Studio Room");
    add("studio.load_backing", "Altyapı (MP3/WAV)", "Backing (MP3/WAV)");
    add("studio.no_backing", "Altyapı Yok", "No Backing Track");
    add("studio.backing_vol", "Altyapı Ses", "Track Vol");
    add("studio.loop", "DÖNGÜ", "LOOP");
    add("studio.rec_start", "KAYIT", "REC");
    add("studio.rec_stop", "DURDUR", "STOP REC");
    add("studio.rec_saved", "Kayıt kaydedildi: {0}", "Recording saved: {0}");
    add("studio.tab_amps", "AMFİLER", "AMPS");
    add("studio.tab_pedals", "PEDALLAR", "PEDALS");
    add("studio.tab_cabs", "KABİNLER", "CABS");
    add("footer.github_promo", "GitHub: github.com/Mehflexx17/MC-AMP  |  Açık Kaynak & Ücretsiz Gitar Amfisi", "GitHub: github.com/Mehflexx17/MC-AMP  |  Free & Open Source Guitar Amp");
    add("settings.check_updates", "Güncellemeleri Denetle (GitHub)", "Check for Updates (GitHub)");
    add("settings.checking_updates", "GitHub kontrol ediliyor...", "Checking GitHub...");
    add("settings.up_to_date", "Uygulama güncel (v{0}).", "Up to date (v{0}).");
    add("settings.update_available", "Yeni sürüm mevcut: {0}", "New version available: {0}");
    add("settings.update_error", "Güncelleme kontrolü başarısız: {0}", "Update check failed: {0}");
    add("settings.open_release", "İndirme Sayfasını Aç", "Open Download Page");

    // Errors & Notifications
    add("err.audio_init", "Ses cihazı başlatılamadı: {0}", "Failed to initialize audio device: {0}");
    add("err.device_lost", "Ses cihazı bağlantısı kesildi. Yeniden bağlanmayı deneyin.", "Audio device disconnected. Please try reconnecting.");
    add("err.midi_lost", "MIDI cihazı bağlantısı kesildi: {0}", "MIDI device disconnected: {0}");
    add("err.preset_load", "Preset yüklenemedi: {0}", "Failed to load preset: {0}");
    add("err.preset_invalid", "Geçersiz veya bozuk preset dosyası.", "Invalid or corrupted preset file.");
    add("err.ir_load", "IR dosyası yüklenemedi: {0}", "Failed to load IR file: {0}");
    add("msg.preset_saved", "Preset kaydedildi: {0}", "Preset saved: {0}");
    add("preset.at_import", "Amfi ve kabin ayarları yaklaşık olarak aktarıldı.", "Approximate amp and cabinet settings imported.");
    add("msg.settings_saved", "Ayarlar kaydedildi.", "Settings saved.");
}

} // namespace mcamp
