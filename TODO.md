# Talkie – Yapılacaklar

Öncelik: **P1** önce, **P2** sonra, **P3** olursa. `[x]` yapıldı, `[ ]` yapılacak.

## Yapıldı

- [x] Qt Widgets arayüz iskeleti (koyu tema, `.ui` + QSS), klasör yapısı (`src/core, net, audio, model, ui`)
- [x] Metin sohbeti: ilk açan host olur, herkes TCP + JSON ile bağlanır
- [x] Mesaj listesi özel çizimli (delegate), bellekte en fazla 5000 mesaj
- [x] Sesli sohbet v1: ham PCM 16 kHz mono, UDP, host relay, jitter/mixer, konuşma algılama
- [x] Sese katıl / Sustur / Sağır et düğmeleri, konuşan kişi yeşil
- [x] Mikrofon / hoparlör seçimi (ses açıkken de değişir, seçim hatırlanır)
- [x] Mikrofon seviye çubuğu ve konuşma eşiği kaydırıcısı
- [x] Ayarlar penceresi (ses cihazları, eşik, port, UPnP); sol panel bağlanmadan önce/sonra olarak sadeleşti; ad/adres/pencere boyutu hatırlanıyor
- [x] Kullanıcı listesi: avatar + konuşan kişide yeşil halka; mesajlarda gruplama, tıklanabilir linkler
- [x] Cam (liquid glass) tema: 32px kartlar, hap düğmeler, tüm renkler tketheme.cpp'de tek yerde (yer tutucu palet, gerçek renkler bekleniyor)
- [x] Yazı tipleri: Manrope (arayüz) ve Yellowtail ("Talkie" logosu) uygulamaya gömülü; kontroller 64px yüksek (Qt, yarıçap yüksekliğin yarısından büyükse köşeyi hiç yuvarlamaz)
- [x] Bildirim sesleri: katılma, ayrılma, arka planda yeni mesaj (kodla üretilen kısa sesler, Ayarlar'dan kapatılır; kulakla denenmedi)
- [x] Mikrofon düğmesi bağlanınca aktif (ikonlu, Ctrl+M, durum sese girip çıkınca korunur), açma/kapama sesleri; sese katılma/ayrılma için ayrı sesler; konuşan kişi limon hap + nabız halkası + hareketli çubuklarla belirgin (kulakla/ekranda gerçek denenmedi)
- [x] Dağıtım paketi: `tools\package.ps1` Release derler, Qt DLL'leri + VC++ çalışma zamanını toplar, `dist\Talkie-<sürüm>-win64.zip` (22 MB) ve .sha256 üretir; sürüm numarası CMake'ten, Ayarlar'da görünür; README ve THIRD_PARTY.md yazıldı
- [x] Protokol sürüm kontrolü: host ve istemci birbirinin protokol numarasını doğrular, uyumsuzsa "güncelle" mesajı (şifre sorulmadan, deneme sayısına yazılmadan); numara tkeprotocol.h'deki kProtocolVersion
- [x] Çerçevesiz, 40px yuvarlak köşeli, gölgeli kendi pencere çerçevemiz (başlık çubuğu, taşıma, boyutlandırma, tam ekran); Ayarlar penceresi de aynı dilde
- [x] Yeni sürüm bildirimi: GitHub Releases'e bakar (açılışta + 6 saatte bir, Ayarlar'dan kapatılır), başlık çubuğunda "Yeni sürüm x.y.z · İndir" düğmesi; kendi kendine bir şey indirmez
- [x] DESIGN.md: yazı tipleri, renk kodları, yarıçaplar, bileşenler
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

- [ ] **P2** Mesaj geçmişi (SQLite), sayfa sayfa yükleme
- [ ] **P2** Sistem tepsisi simgesi (bildirim sesleri tamam)
- [ ] **P3** Resim ve dosya paylaşımı
- [ ] **P3** Emoji seçici, mesajlarda link önizleme
- [ ] **P3** Avatar renkleri/ikonlar, kanal listesi (şu an tek "# genel" odası)
- [ ] **P3** Çeviri dosyası (`translations/Talkie_en_US.ts`) şu an kullanılmıyor, ya bağla ya sil

## Sonraya


- [ ] Gerçek bulanıklık (Windows 11 Acrylic/Mica arka plan) — şimdilik cam görünümü çizimle taklit ediliyor

- [ ] Kamera (video)
- [ ] Ekran paylaşımı

## Proje düzeni

- [ ] **P3** Otomatik güncelleme (indir + kur + yeniden başlat, SHA-256 doğrulamalı); şimdilik yalnızca "Yeni sürüm" bildirimi var
- [ ] **P3** Temel kod gözden geçirme (özellikle ağ tarafı: kötü niyetli paket/satır dayanıklılığı)

## Bilinen sınırlar

- Host çıkarsa sohbet biter
- Opus gerçek ağda/gerçek mikrofonla denenmedi; eski (ham PCM) sürümle konuşulamaz
- Yankı engelleme SpeexDSP ile, WebRTC kadar iyi değil; hoparlörde yüksek sesle hâlâ yankı kalabilir, kulaklık en güvenlisi
- Mesaj geçmişi yok, uygulama kapanınca sohbet silinir
- UPnP router'a bağlı: kapalıysa elle port yönlendirme gerekir; CGNAT'ta hiç çalışmaz
