# 1.8.1 bakım sürümü

Bu çıktı VST3/v2 teslimi değildir. Tam dönüşümün planı PLAN.md içindedir.

Değişiklikler:
- Tarayıcıdaki pedallar, amfiler ve kabinler sinyal zincirine sürüklenebilir.
- Pedalların dört parametre sınırı kaldırıldı; küçük pencerelerde dikey kaydırma eklendi.
- Üç kontrollü pedalda son knob diğerleriyle aynı genişliği kullanır.
- 2x12/4x12 hoparlörleri kabin genişliğiyle sınırlandı.
- Mikrofon yüzdeleri tek ondalıkla gösterilir.
- Ses yoluna karşılık gelmeyen mavi çizgi kaldırıldı.
- Açılışta uygulamayı zorla kapatan otomatik güncelleme çağrısı kaldırıldı.
- Manuel güncelleme sonucunda kapanmış pencereye erişim engellendi.
- Preset yeniden adlandırma isim çakışmasını reddeder ve yeni dosya yazılmadan kaynağı silmez.

Manuel kontrol: yedi kontrollü Parametric EQ ekleyin, küçük pencerede bütün kontrollere kaydırarak erişin. Kabinleri dar/geniş pencerede inceleyin. Bir preseti mevcut başka bir presetin adına yeniden adlandırmayı deneyin; iki dosya korunmalıdır.

Henüz doğrulanmayanlar: canlı ses, UI ekran testi, ASIO donanımı, FL Studio. VST3, yeni wah/amp DSP, NAM, Blender arayüzü ve pluginval henüz uygulanmadı.
