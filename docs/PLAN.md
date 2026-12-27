# MC AMP v2 planı

Kullanıcı bütün fazları ve GitHub gönderimini onayladı. Çalışma dalı: v2.
Başlangıç: b830671 (1.8.0). Yeni oturum önce bu dosyayı okumalı.

## Kabul ölçütleri
1. VST3 + Standalone, ortak processor/editor, sabit APVTS kimlikleri, host state ve MIDI; FL Studio testi.
2. Kilitsiz ses zinciri, arka plan dosya işlemleri, sayısal koruma, 44.1–192 kHz ve değişken blok testleri.
3. TPT wah, log tarama, smoothing, expression/auto/host kontrolü ve beş konum ölçümü.
4. Legacy tonları koruyarak yeni amfi/efekt motoru, oversampling, NAM ve çoklu mikrofon.
5. Blender kaynaklarıyla özgün ekipmanlar, ölçeklenebilir arayüz, tam zincir/preset/mikser iş akışı ve Standalone araçları.
6. pluginval >=8, FL Studio matrisi, kurulum ve lisans envanteri.

## Kararlar
- Mevcut kod temel alınacak; eski algoritmalar Legacy olarak korunacak.
- Eski version=1 presetlerde enum numaraları sürümler arasında değişmiş. Belirsiz dosyalarda kaynak sürümü seçimi gerekli.
- Host otomasyon kimlikleri zincir sırasından bağımsız kalıcı slotlara bağlanacak.
- JUCE 8.0.6 yerel lisansı AGPLv3/ticari; BUILD tablosu düzeltilmeli.
- Plugin içinde ses cihazı, çalar, kayıt ve güncelleyici başlatılmayacak.
- Geçmeyen veya yapılmayan test başarılı gösterilmeyecek.

## İlerleme
- ADIM 0 kaynak incelemesi tamamlandı.
- v2 dalı oluşturuldu. GitHub repo erişimi doğrulandı.
- Standalone bakım düzeltmeleri derlendi ve mevcut birim testleri geçti.
- Ekipman tarayıcısından pedalları zincire ekleme, amfi ve kabini değiştirme için sürükle-bırak eklendi. Canlı arayüz testi bekliyor.
- Standalone sinyal zincirinde görünen pedallar sürüklenerek yeniden sıralanabiliyor. Zincir dışına sürükleyerek silme ve paralel yollar bekliyor.
- Blender için özgün amfi, pedal ve kabin örneklerinin kaynak betiği eklendi. Örnekler ayrı .blend ve şeffaf PNG olarak üretilir.
- Üç Blender renderı Standalone ekipman tarayıcısına gömüldü. Zincir pedal kartları da pedal renderını kullanıyor. Tam ekran ekipman görünümleri bekliyor.
- FL Studio, pluginval, NAM ve DSP ölçümleri henüz yapılmadı.
- VST3, amfi ve kabin DSP'si, APVTS, giriş seçimi, değişken blok ve TPT wah içeriyor. VST3 editörü Standalone ile aynı Blender renderlarını kullanıyor. Tam zincir, MIDI eşleme, NAM ve iki biçimin ortak zincir editörü bekliyor.
- Tek Standalone çıkışına iki kanalın ortalaması gönderiliyor ve bağlı olmayan çıkışlar metreleri beslemiyor. ASIO köprüsü ek PCM biçimlerini destekliyor. Fiziksel FL Studio ASIO çıkışı yeniden denenmeli.
- Blender ile 18 ayrı pedal üretildi. Tarayıcı, zincir ve pedalboard efekt türüne göre ilgili renderı gösteriyor. Düzenlenebilir modeller önizleme paketine ekleniyor.
- Standalone üst menüsünde tuner ile giriş ve çıkış metreleri bir araya getirildi. Tam 3D ortak editör bekliyor.
- Dinamik amfi seçeneği bias hareketi, ara kat filtresi, besleme sag ve çıkış filtresi ekliyor. Eski presetlerde Legacy varsayılanı korunuyor. VST3 amfi yolu 4× oversampling ve host gecikme bildirimi kullanıyor. Standalone oversampling, devre tone stack ve NAM bekliyor.
- v2 Git ile GitHub'a gönderildi. Kullanıcı FL Studio canlı testini daha sonra kendisi yapacak.
- VST3 için NeuralAmpModelerCore yükleyicisi, ses thread'i dışındaki model hazırlığı ve geçişli amfi seçimi eklendi. Eşleşen örnekleme hızındaki mono modeller destekleniyor. Model yolu host durumunda saklanıyor.
- VST3'te Amp/Wah/Cab sırası sürüklenerek değiştirilebiliyor ve host durumuna kaydediliyor. Standalone ile sürükleme bileşeni ortak. Tam pedal kataloğu ve paralel yollar bekliyor.
- Standalone kabinde hoparlöre tıklamak mikrofonun hedefini değiştirir. Seçim preset ile kaydedilir.
- AmpliTube içe aktarma kullanıcının isteğiyle askıya alındı. Önceden yerel MC AMP presetine dönüştürülmüş dosyalar açılabilir.
- Standalone'da FX Loop amfi ile kabin arasında, Rack kabinden sonra işlenir. Ekipman sürüklenerek bu bölümlere yerleştirilebilir.
- Standalone ve VST3, ortak DSP ve kontrol bileşeniyle paralel B yolu kullanır. B için 12 amfi ve üç filtre tabanlı kabin sesi seçilebilir. Kontroller Standalone presetine veya DAW durumuna kaydedilir. Tam ortak 3D zincir editörü bekliyor.
- B yolu için mono/stereo WAV IR yükleme ve temizleme eklendi. Dosya arka planda hazırlanır, seçili yol durumla kaydedilir.
- Standalone ve VST3 sinyal bölümü aynı 3D amfi/pedal/kabin kartı ve kablo çizimini kullanır. VST3'ün Standalone ile aynı tam pedal kataloğu ve zincir düzeni bekliyor.
- VST3 Pedals ekranı 18 efekt türü ve Input/FX Loop/Rack bölgeleri sunuyor. Pedal başına sabit APVTS parametreleri, bir türden tek örnek, sürükleme ile sıra ve bölge değişimi, bypass ve DAW durum kaydı var. Standalone sınırsız pedal örneklerini kendi zincirinde desteklemeye devam ediyor.
- Standalone ve VST3 aynı NAM yükleyiciyi ve amfi ekranı kontrollerini kullanıyor. Standalone presetleri model yolunu kaydediyor. Örnekleme hızı eşleşmeli. Standalone oversampling ve tam ortak ekipman editörü bekliyor.

## Studio ortak editör

- MC AMP FX Standalone ve VST3 aynı PluginProcessor ve PluginEditor ile derlenir. Klasik MC AMP uygulaması kayıt, yerel presetler, MIDI Learn ve ASIO araçlarını korur.
- tools/blender/studio.py ile 12 amfi, 10 kabin, dört mikrofon ve bir oda sahnesi üretildi. Geometriler ve prosedürel materyaller proje içinde üretildi. Harici doku kullanılmadı.
- Amfi ve kabin kartları sağdan sahneye veya alt zincire bırakılabilir. Pedals ekranı üç efekt bölgesini yönetir.
- Cab ekranında ana mikrofon taşınır. Mixer açıldığında Main, Close, Room L, Room R ve DI için seviye, pan, mute, solo ve polarite ayrı ayarlanır. Ek mikrofon konumları sabittir.
