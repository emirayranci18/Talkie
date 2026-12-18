# Talkie – Yapılacaklar

Öncelik: **P1** önce, **P2** sonra, **P3** olursa. `[x]` yapıldı, `[ ]` yapılacak.

## Yapıldı

- [x] Qt Widgets arayüz iskeleti (koyu tema, `.ui` + QSS), klasör yapısı (`src/core, net, audio, model, ui`)
- [x] Metin sohbeti: ilk açan host olur, herkes TCP + JSON ile bağlanır
- [x] Mesaj listesi özel çizimli (delegate), bellekte en fazla 5000 mesaj
- [x] Sesli sohbet v1: ham PCM 16 kHz mono, UDP, host relay, jitter/mixer, konuşma algılama
- [x] Sese katıl / Sustur / Sağır et düğmeleri, konuşan kişi yeşil
- [x] Oda şifresi (challenge-response, yanlış denemede kilitleme)
- [x] UPnP ile otomatik port açma (TCP+UDP), kapanışta geri alma
- [x] Opus ses sıkıştırması (~24 kbit/s, kayıp paket telafisi FEC/PLC)
- [x] Yankı engelleme + gürültü bastırma (SpeexDSP), kulaklıksız konuşma için (gerçek cihazda denenmedi)
- [x] Otomatik testler (`-DTALKIE_BUILD_TESTS=ON`): relay, mixer, UPnP
- [x] CLion ve Qt Creator için CMake ayarı, `windeployqt` ile DLL kopyalama

## Önce doğrulanması gerekenler (kod değil, deneme)

- [ ] **P1** İki bilgisayar arasında gerçek ses denemesi (kulaklıkla). Mikrofon izni: Windows Ayarlar → Gizlilik → Mikrofon → masaüstü uygulamalarına izin
- [ ] **P1** Router'da UPnP açık mı? Değilse portu (45454 TCP+UDP) elle yönlendir
- [ ] **P1** CGNAT kontrolü: router'daki WAN IP ile "what is my ip" aynı mı?
- [ ] **P1** Farklı evlerdeki bir arkadaşla (İstanbul) deneme
- [ ] **P2** 4-5 kişiyle deneme (host'un yükleme hızı yeterli mi)
- [ ] **P2** Mikrofon 16 kHz mono'yu desteklemezse Qt dönüştürüyor mu? Sorun çıkarsa yeniden örnekleme ekle

## Ses

- [ ] **P2** Yankı engelleme gerçek cihazlarla denenmeli; yetmezse `webrtc-audio-processing`'e geç (daha kaliteli ama derlemesi zor)
- [ ] **P2** Mikrofon / hoparlör seçimi (şu an sadece Windows varsayılan cihazı)
- [ ] **P2** Mikrofon hassasiyeti (konuşma algılama eşiği) ayarı ve ses seviyesi göstergesi
- [ ] **P2** Basıp konuş (push-to-talk) seçeneği
- [ ] **P2** Çok kişi aynı anda yüksek sesle konuşunca kırpılmayı azalt (otomatik seviye dengeleme)
- [ ] **P3** Kişi başına ses seviyesi ayarı

## Ağ ve güvenlik

- [ ] **P2** Sohbet trafiği şifrelenmiyor (TLS yok): şifre güvende ama mesajlar ağda okunabilir
- [ ] **P2** Kullanıcı sayısı üst sınırı (örn. 8)
- [ ] **P2** Bağlantı koparsa otomatik yeniden bağlanma
- [ ] **P2** `TalkieServer`: arayüzsüz sunucu programı (7/24 açık bir bilgisayar ya da ileride VPS için)
- [ ] **P2** Aynı ağda otomatik bulma (UDP broadcast), IP yazmaya gerek kalmasın
- [ ] **P3** Host çıkınca sıradaki kişi host olsun (host migration)
- [ ] **P3** Dış adres 4-5 kişide yetmezse: kiralık VPS ya da Tailscale seçeneği (şimdilik istenmiyor)

## Arayüz

- [ ] **P2** Çerçevesiz pencere, Discord tarzı özel başlık çubuğu
- [ ] **P2** Mesaj geçmişi (SQLite), sayfa sayfa yükleme
- [ ] **P2** Bildirim sesleri (biri katıldı / mesaj geldi), sistem tepsisi simgesi
- [ ] **P3** Resim ve dosya paylaşımı
- [ ] **P3** Emoji seçici, mesajlarda link önizleme
- [ ] **P3** Avatar renkleri/ikonlar, kanal listesi (şu an tek "# genel" odası)
- [ ] **P3** Çeviri dosyası (`translations/Talkie_en_US.ts`) şu an kullanılmıyor, ya bağla ya sil

## Sonraya

- [ ] Kamera (video)
- [ ] Ekran paylaşımı

## Proje düzeni

- [ ] **P1** Yapılan değişiklikleri commit et (ses, UPnP, testler, klasör düzeni henüz commit edilmedi)
- [ ] **P2** README: kurulum, nasıl bağlanılır, port yönlendirme, kulaklık uyarısı
- [ ] **P2** Dağıtım: `windeployqt` ile tek klasör/ZIP, arkadaşlara verilebilir paket
- [ ] **P3** Temel kod gözden geçirme (özellikle ağ tarafı: kötü niyetli paket/satır dayanıklılığı)

## Bilinen sınırlar

- Host çıkarsa sohbet biter
- Opus gerçek ağda/gerçek mikrofonla denenmedi; eski (ham PCM) sürümle konuşulamaz
- Yankı engelleme SpeexDSP ile, WebRTC kadar iyi değil; hoparlörde yüksek sesle hâlâ yankı kalabilir, kulaklık en güvenlisi
- Mesaj geçmişi yok, uygulama kapanınca sohbet silinir
- UPnP router'a bağlı: kapalıysa elle port yönlendirme gerekir; CGNAT'ta hiç çalışmaz
