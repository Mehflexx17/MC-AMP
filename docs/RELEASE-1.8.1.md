# 1.8.1 bakım sürümü

Bu paket Windows x64 Standalone ve VST3 derlemelerini içerir. Tam dönüşümün planı PLAN.md içindedir.

Değişiklikler:
- Tarayıcıdaki pedallar, amfiler ve kabinler sinyal zincirine sürüklenebilir.
- Standalone zincirindeki görünen pedallar sürüklenerek sıralanabilir. Tarayıcı ve zincir pedal kartları Blender önizlemelerini kullanır.
- 18 ayrı Blender pedalı tarayıcıda, zincirde ve pedalboard'da kendi renderını gösterir. Düzenlenebilir sahneler Blender/Pedals klasöründedir.
- Standalone üst menüsünde tuner ve giriş/çıkış metreleri yer alır.
- Standalone kabin ekranında hoparlöre tıklayarak seçin, mikrofon konumunu seçilen hoparlöre göre sürükleyin.
- AmpliTube içe aktarma geçici olarak kapalı. Yerel MC AMP presetleri açılabilir.
- Amfi ekranında B kutusunu açın, ikinci amfiyi ve üç filtre tabanlı kabin sesinden birini seçin. Yanındaki sürgü A ile B arasındaki karışımı ayarlar. VST3 iki amfi yolunda da 4× oversampling kullanır.
- **IR B** menüsünden dört saniyeye kadar mono/stereo WAV kabin IR'ı yükleyebilir veya temizleyebilirsiniz. Dosya yolu preset ya da DAW projesine kaydedilir. IR'ı başka cihaza taşıyınca aynı dosya yoluna yerleştirin veya yeniden seçin.
- Zincirdeki 3D ekipman kartları ve kablo çizimi Standalone ile VST3 arasında paylaşılır.
- VST3'te **Pedals** ekranını açın. Tarayıcıdan efekt seçip kartı Input, FX Loop veya Rack'e sürükleyin ya da **Add** düğmesini kullanın. Kartı seçince tüm düğmeleri açılır. Her pedal türünden bir örnek kullanılabilir; sıra, değerler ve bypass DAW projesine kaydedilir.
- Pedalı amfi ile kabin arasına bırakarak FX Loop'a, kabinin sağına bırakarak Rack'e yerleştirin. Önceki MC AMP presetlerindeki pedallar amfi önündeki yerini korur.
- Dinamik Amfi seçeneği bias hareketi, ara kat filtresi ve sag ekler. Seçenek eski presetlerde kapalıdır.
- Tek çıkışta sağ giriş de duyulabilir. Stereo kanallar tek çıkış için ortalanır.
- VST3'ün yeni örnekleri girişte Toplam ile açılır. Kayıtlı projelerin seçimi korunur.
- Pedalların dört parametre sınırı kaldırıldı; küçük pencerelerde dikey kaydırma eklendi.
- Üç kontrollü pedalda son knob diğerleriyle aynı genişliği kullanır.
- 2x12/4x12 hoparlörleri kabin genişliğiyle sınırlandı.
- Mikrofon yüzdeleri tek ondalıkla gösterilir.
- Ses yoluna karşılık gelmeyen mavi çizgi kaldırıldı.
- Açılışta uygulamayı zorla kapatan otomatik güncelleme çağrısı kaldırıldı.
- Manuel güncelleme sonucunda kapanmış pencereye erişim engellendi.
- Preset yeniden adlandırma isim çakışmasını reddeder ve yeni dosya yazılmadan kaynağı silmez.

Manuel kontrol: yedi kontrollü Parametric EQ ekleyin, küçük pencerede bütün kontrollere kaydırarak erişin. Kabinleri dar/geniş pencerede inceleyin. Bir preseti mevcut başka bir presetin adına yeniden adlandırmayı deneyin; iki dosya korunmalıdır.

VST3 önizlemesi 4× amfi oversampling, host gecikme bildirimi, otomasyon parametreleri ve 425–2200 Hz TPT wah içerir. Amp, Wah ve Cab ekranları Standalone ile aynı Blender renderlarını kullanır. FL Studio'da Plugin Manager üzerinden önizleme klasörünü arama yoluna ekleyip taratın. Mixer'a **MC AMP FX** ekleyin, düşük seviyeli girişle deneyin ve projeyi kaydedip yeniden açın.

VST3 Amp ekranında **Load NAM** ile proje hızına uygun mono bir `.nam` modeli açılabilir. Örneğin 48 kHz model için projenin örnekleme hızı 48 kHz olmalıdır. Farklı hızdaki model için uygulama durum mesajı gösterir. **NAM off** dahili amfiyi geri getirir. Amp, Wah ve Cab kartlarını üst sırada sürükleyerek ses zincirini değiştirin. Sıra ve model yolu FL projesine kaydedilir.

Standalone amfi ekranı aynı **Load NAM** ve **NAM off** kontrollerini kullanır. Mono NAM modeli A yolunda dahili amfinin yerini alır. Preset modelin dosya yolunu saklar. Modelin örnekleme hızı ses cihazıyla eşleşmelidir.

Henüz doğrulanmayanlar: FL Studio'da ses ve otomasyon, ASIO donanımı, wah frekans ölçümü ve manuel sürükle-bırak testi. Ortak tam ekran zincir editörü, tüm amfi ve kabinler için ayrı Blender modelleri, Standalone oversampling, otomatik NAM örnekleme hızı dönüşümü, devre tone stack ve VST3'te aynı pedal türünden birden fazla örnek bekliyor.
