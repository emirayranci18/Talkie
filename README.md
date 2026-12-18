# Talkie

Arkadaşlar arasında sesli ve yazılı sohbet. Discord / Google Meet gibi, ama **ayrı sunucu kurmadan**: sohbeti kim başlatırsa o kişinin bilgisayarı sunucu olur, diğerleri adresini yazıp katılır. Hesap yok, bulut yok, abonelik yok. Windows için, C++ / Qt 6 ile yazılmış hafif bir masaüstü uygulaması.

## Özellikler

- Yazılı sohbet ve **sesli oda** (Opus ile sıkıştırılmış, düşük gecikme)
- Yankı engelleme ve gürültü bastırma
- Mikrofon / hoparlör seçimi, konuşma eşiği ayarı, **Ctrl+M** ile mikrofonu aç/kapat
- Konuşan kişi listede belli olur
- İsteğe bağlı **oda şifresi**
- Router'da portu **otomatik açma (UPnP)**
- Bildirim sesleri (katılma, ayrılma, yeni mesaj, mikrofon)

## Kullanım

### İndirme ve açma
1. [Releases](https://github.com/emirayranci18/Talkie/releases) sayfasından en son `Talkie-x.y.z-win64.zip` dosyasını indir.
2. ZIP'i bir klasöre çıkar (masaüstü olabilir, kurulum yok) ve `Talkie.exe`'ye çift tıkla.
3. İlk açılışta Windows iki şey sorabilir:
   - **"Windows bilgisayarınızı korudu" (SmartScreen):** *Daha fazla bilgi → Yine de çalıştır*. Uygulama henüz imzalı değil.
   - **Güvenlik Duvarı:** *Özel ağlarda erişime izin ver*. Sohbeti başlatan kişi için gerekli.
4. Ses için Windows'ta **Ayarlar → Gizlilik ve güvenlik → Mikrofon → "Masaüstü uygulamalarının mikrofona erişmesine izin ver"** açık olmalı.

### Sohbet başlatma (host)
- Kullanıcı adını yaz, istersen **şifre** koy ve **Sohbet başlat**'a bas.
- Sol altta arkadaşlarına vereceğin **adres** görünür. Aynı ağdaysanız yerel adres, farklı evlerdeyseniz router'ın **dış adresi** (`85.x.x.x:45454` gibi).
- Sohbeti **sen kapatınca herkesin bağlantısı düşer**, çünkü host sensin.

### Katılma
- **Sunucu adresi** alanına host'un verdiği adresi yaz (`adres` ya da `adres:port`), şifre varsa onu da yaz, **Katıl**.
- Ses için **Sese katıl**'a bas. Mikrofon düğmesi bağlanınca hemen kullanılabilir.

### Farklı evlerdeki arkadaşlar (internetten)
Host'un router'ında **45454 portu hem TCP hem UDP** olarak host bilgisayarına yönlendirilmeli.
- **Otomatik:** Sohbet başlatırken Ayarlar'daki *"Portu otomatik aç (UPnP)"* açıksa Talkie router'dan bunu kendisi ister (router'da UPnP açık olmalı). Sonuç sol panelde yazar.
- **Elle:** Router yönetim sayfasında (genelde `192.168.1.1`) *Port yönlendirme / Port forwarding* kısmına 45454 TCP+UDP → host bilgisayarının yerel IP'si.
- **Olmuyorsa:** İnternet sağlayıcın **CGNAT** kullanıyor olabilir (router'ın dış IP'si `10.x`, `100.64-127.x`, `172.16-31.x` ya da `192.168.x` ise). Bu durumda dışarıdan bağlanılamaz, sağlayıcından "genel IP / CGNAT'sız hat" istemek gerekir.
- Host'un **internet yükleme hızı** sesi sınırlar: 4-5 kişi için birkaç Mbit/s yeterlidir.

## İpuçları ve sorun giderme

| Sorun | Çözüm |
|---|---|
| Yankı / ses geri geliyor | **Kulaklık tak.** Yankı engelleme var ama hoparlörde yüksek sesle her zaman yetmez. |
| Sürekli ses gidiyor ya da sesin kesiliyor | **Ayarlar → Konuşma eşiği**: çubuk, kaydırıcıyı geçince sesin gider. Gürültü varsa sağa, kesiliyorsa sola çek. |
| Mikrofon yok / "açılamadı" | Yukarıdaki Windows mikrofon iznini kontrol et, **Ayarlar**'dan doğru mikrofonu seç. |
| "Bağlantı hatası" | Adres/port doğru mu, host sohbeti başlatmış mı, host'un Güvenlik Duvarı izni var mı? |
| "Şifre yanlış" | Host'un koyduğu şifrenin aynısını yaz. Art arda 5 yanlış denemeden sonra 1 dakika beklemen gerekir. |
| "Sürümün uyumsuz" / "güncelleme gerekli" | Host ile aynı Talkie sürümünü kullanman gerekir. Güncel ZIP'i indir (sürüm **Ayarlar**'ın altında yazar). |

## Bilinen sınırlar

- Host çıkarsa sohbet biter.
- Mesajlar kaydedilmez, uygulama kapanınca sohbet silinir.
- Giriş şifreli ama **mesajlar ve ses ağda şifrelenmiyor**. Gizli konuşmalar için uygun değil.
- Sadece Windows.

Yapılacaklar için [TODO.md](TODO.md)'ye bak.

## Geliştiriciler için

Gerekenler: **Qt 6.9** (MSVC 2022 kiti), CMake, Ninja, Visual Studio 2022 C++ araçları. İlk derlemede CMake, Opus ve SpeexDSP kaynaklarını (sabit sürüm, SHA-256 doğrulamalı) kendisi indirir.

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH=C:/Qt/6.9.3/msvc2022_64
cmake --build build
```

Testler (`-DTALKIE_BUILD_TESTS=ON`): `tst_voicerelay`, `tst_mixer`, `tst_opus`, `tst_aec`, `tst_upnp`, `tst_auth`, `tst_notifier`, `tst_update`.

**Dağıtım paketi** (Release derleme + Qt DLL'leri + ZIP, çıktı `dist\`):

```powershell
powershell -ExecutionPolicy Bypass -File tools\package.ps1
```

Sürüm numarası `CMakeLists.txt` içindeki `project(Talkie VERSION x.y.z ...)` satırındadır.

Klasör yapısı: `src/core` (protokol), `src/net` (host, istemci, UPnP), `src/audio` (ses motoru, Opus, yankı engelleme, bildirim sesleri), `src/model`, `src/ui` (pencereler, tema), `src/resources` (yazı tipleri), `tests`, `tools`.

Tasarım (renkler, yazı tipleri, boyutlar): [DESIGN.md](DESIGN.md). Üçüncü taraf bileşenler ve lisanslar: [THIRD_PARTY.md](THIRD_PARTY.md).
