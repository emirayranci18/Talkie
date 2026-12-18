# Talkie Tasarım Belgesi

Talkie'nin görünümünün tek kaynağı. Değerler `src/ui/tketheme.cpp` (renkler) ve `src/ui/tketheme.h` (boyutlar) dosyalarından alınmıştır; **değiştirmek için o iki dosya yeterlidir**, QSS, cam kartlar, mesaj/kullanıcı listesi çizimi ve başlık çubuğu bunlardan üretilir.

**Karakter:** koyu, sakin, cam gibi yarı saydam yüzeyler; tek vurgu rengi limon. Yuvarlak, hap şekilli kontroller. Gösterişsiz: renk yalnızca "bu önemli / etkin" demek için kullanılır.

---

## 1. Yazı tipleri

| Kullanım | Yazı tipi | Ağırlık | Dosya |
|---|---|---|---|
| Tüm arayüz | **Manrope** | 400 (normal), 600 (yarı kalın), 700 (kalın) | `src/resources/fonts/Manrope-Variable.ttf` (tek değişken font, 165 KB) |
| Yalnızca **"Talkie" logosu** | **Yellowtail** (eğik, retro fırça yazısı) | 400 (tek ağırlık) | `src/resources/fonts/Yellowtail-Regular.ttf` |

**Manrope** SIL Open Font License 1.1 (`Manrope-OFL.txt`), **Yellowtail** Apache License 2.0 (`Yellowtail-LICENSE.txt`) ile gelir; ikisi de ücretsiz ve dağıtıma açıktır. Uygulamaya Qt kaynağı olarak gömülüdür, kurulum gerekmez. Yellowtail tek ağırlıklıdır: kalın istenmez (sahte kalın çıkar).

### Boyutlar (Qt `pt`)

| Rol | Boyut | Ağırlık | Renk |
|---|---|---|---|
| Gövde metni, giriş kutuları, düğmeler | 10 pt | 400 (düğmelerde 400, ana düğmelerde 600) | `text` |
| Büyük harfli etiketler ("KULLANICI ADI") | 8 pt | 700 | `muted` |
| Sohbet başlığı (`# genel`) | 12 pt | 600 | `text` |
| Durum metni (sol alt) | 10 pt | 400 | `muted` |
| Başlık çubuğu yazısı, güncelleme düğmesi | 9 pt | 600 | `muted` / `onAccent` |
| Ayarlar açıklamaları, sürüm | 8.5–9 pt | 400 | `muted` |
| Logo ("Talkie") | **38 pt**, Yellowtail | 400 | `accent` |

**Yazı ayarları:** Harf konumları tam piksele yuvarlanmaz (`QFont::PreferNoHinting`), yoksa küçük yazılarda harf aralıkları 1 px oynar. Simge için yazı tipi sembolü (emoji, ⚙, ♪) kullanılmaz; Manrope'da yoktur. Simgeler kodla çizilir (`tkeicons.cpp`).

---

## 2. Renkler

Palet **üç ana renk**ten oluşur: siyah, beyaz ve limon. Gerisi bunların saydamlık ve ton varyasyonlarıdır.

### Marka renkleri

| Ad | Hex | Nerede |
|---|---|---|
| **Siyah** (ink) | `#0b0b0c` | Pencere zemini, limon üstündeki yazı (`onAccent`) |
| **Beyaz** (paper) | `#ffffff` | Ana metin, ikonlar |
| **Limon** (accent) | `#c6f432` | Vurgu: ana düğmeler, odak çizgisi, logo, konuşan kişi, seviye çubuğu, seçili kutu |

### Tema değerleri (`tketheme.cpp`)

Şeffaf değerler `rgba(r,g,b,a)` biçiminde, `a` 0–255 (yüzdesi yanında).

| Token | Değer | Kullanım |
|---|---|---|
| `bg0` | `#0b0b0c` | Pencere gradyanının başı |
| `bg1` | `#16171a` | Pencere gradyanının sonu, açılır liste ve ipucu zemini |
| `text` | `#ffffff` | Ana metin |
| `muted` | `rgba(255,255,255,150)` (%59) | İkincil metin, etiketler |
| `accent` | `#c6f432` | Vurgu |
| `accentHover` | `#d8ff62` | Vurgu üzerine gelince, linkler |
| `onAccent` | `#0b0b0c` | Limon yüzey üstündeki yazı (**limon üstünde beyaz kullanılmaz**) |
| `danger` | `#ff5d73` | Yalnızca yıkıcı eylemler: Ayrıl, Kapalı mikrofon, pencere kapat (üzerine gelince) |
| `dangerHover` | `#ff7a8c` | `danger` hover |
| `success` | `#c6f432` | Başarı / "konuşuyor" durumu (vurgu ile aynı) |
| `successHover` | `#d8ff62` | `success` hover |
| `controlFill` | `rgba(255,255,255,22)` (%9) | İkincil düğme dolgusu |
| `controlHover` | `rgba(255,255,255,44)` (%17) | Düğme hover |
| `controlDisabled` | `rgba(255,255,255,9)` (%4) | Pasif düğme |
| `inputFill` | `rgba(0,0,0,110)` (%43) | Giriş kutusu, açılır liste, çubuk yuvası |
| `hairline` | `rgba(255,255,255,30)` (%12) | İnce ayraç ve kontrol kenarı |

### Cam yüzey (kartlar)

| Token | Değer | Rol |
|---|---|---|
| `glassTop` | `rgba(255,255,255,30)` (%12) | Kart dolgusu, üst |
| `glassBottom` | `rgba(255,255,255,10)` (%4) | Kart dolgusu, alt |
| `borderHi` | `rgba(255,255,255,130)` (%51) | Kenar, sol-üst (parlak) |
| `borderLo` | `rgba(255,255,255,16)` (%6) | Kenar, orta/sağ-alt (sönük) |
| `sheen` | `rgba(255,255,255,34)` (%13) | Sol-üst köşedeki yumuşak parlama |

### Arka plan ışık lekeleri

| Token | Değer | Konum |
|---|---|---|
| `blobA` | `rgba(198,244,50,70)` limon %27 | Sol üst, yarıçap ≈ %55 |
| `blobB` | `rgba(255,255,255,34)` beyaz %13 | Sağ alt, yarıçap ≈ %50 |
| `blobC` | `rgba(198,244,50,38)` limon %15 | Sağ orta, yarıçap ≈ %32 |

### Renk kullanım kuralları
- Limon **tek vurgu**: bir ekranda birden çok limon düğme yarışmasın (ana eylem: Sohbet başlat / Gönder / Sese katıl).
- Kırmızı palet dışıdır, yalnızca geri alınması zor ya da "kapat" anlamlı eylemlerde.
- Metin her zaman siyah zemin ya da cam üstünde beyaz; limon yüzey üstünde yazı **siyah**.
- Konuşan kişi: limon hap zemin + limon halka + kalın limon isim + hareketli çubuklar.

---

## 3. Köşe yarıçapları ve boyutlar

| Öğe | Değer | Not |
|---|---|---|
| Pencere dış köşesi | **40 px** (`radiusWindow`) | Tam ekranda 0 |
| Cam kart (sidebar, sohbet) | **32 px** = 2rem (`radiusCard`) | Pencere köşesiyle iç içe uyumlu (40 ≈ 32 + 16/2) |
| Düğme | **24 px**, yükseklik **48 px** (`radiusControl`, `controlHeight`) | Tam hap şekli |
| Giriş kutusu, açılır liste | **24 px**, yükseklik **48 px** (`fieldHeight`) | Tam hap |
| Mesaj kutusu (sohbet) | 24 px, 48 px | Gönder düğmesiyle aynı yükseklik |
| Açılır liste paneli | 24 px (`radiusPopup`) | |
| Başlık çubuğu düğmesi | 16 px, 32×32 px | Daire |
| Güncelleme düğmesi | 16 px, yükseklik 30 px | Hap |
| Seviye çubuğu / kaydırıcı yuvası | 4 px, yükseklik 8 px | |
| Pencere gölgesi | **14 px** şeffaf kenar (`windowShadow`) | Tam ekranda 0 |

> **Qt kuralı:** `border-radius`, kutu yüksekliğinin yarısından büyükse yuvarlama **hiç çizilmez** (düz köşe kalır). Bu yüzden her kontrolde `yükseklik ≥ 2 × yarıçap` olmalıdır. Daha büyük yarıçap için önce yüksekliği artır.

### Boşluklar ve yerleşim
- Pencere içi: başlık çubuğu **48 px**, altında iki kart; kartlar arası **16 px**, pencere kenarına **16 px**.
- Sol kart genişliği **300 px** (sabit), iç boşluk **22 px**.
- Sohbet kartı: üstte başlık satırı, ortada mesaj listesi, altta 48 px mesaj kutusu (iç boşluk 22 px).
- Kontroller arası dikey boşluk 6 px, bölümler arası 8–10 px.
- Pencere en az **960 × 720 px**, varsayılan 1120 × 780.

---

## 4. Bileşenler

**Pencere:** çerçevesiz, şeffaf zeminli, 40 px yuvarlak, 14 px yumuşak gölgeli. Kendi başlık çubuğu: solda "Talkie" (soluk), sağda (varsa) "Yeni sürüm x.y.z · İndir" limon hap, ardından küçült / büyüt / kapat daire düğmeleri. Boş yerinden tutup taşınır, çift tıkla büyür, gölge bandından boyutlanır.

**Cam kart (`TkeGlassFrame`):** dikey gradyan dolgu (`glassTop` → `glassBottom`), sol-üst köşede radyal parlama (`sheen`), köşegen gradyan 1.2 px kenar (`borderHi` → `borderLo`).

**Arka plan (`TkeBackdrop`):** köşegen gradyan (`bg0` → `bg1`) + üç radyal ışık lekesi; boyut değişince bir kez pixmap'e çizilip önbelleğe alınır.

**Düğmeler:**
| Tür | Dolgu | Yazı | Örnek |
|---|---|---|---|
| Ana (limon) | `accent` | `onAccent`, 600 | Sohbet başlat, Gönder, Sese katıl |
| İkincil | `controlFill` + `hairline` kenar | `text` | Katıl, Ayarlar, Sağır et |
| Yıkıcı | `danger` | `text` | Ayrıl, Kapalı mikrofon |
| Pasif | `controlDisabled` | `muted` | |
| Başlık çubuğu | saydam; hover `controlHover` (kapatta `danger`) | | |

**Giriş kutuları:** `inputFill` dolgu, `hairline` kenar; odakta kenar `accent`; seçili metin zemini `accent`, yazısı `onAccent`.

**Kullanıcı listesi:** 46 px satır, 30 px renkli avatar. Konuşanda: limon yarı saydam hap zemin, nabız gibi atan limon halka, kalın limon isim, sağda 3 hareketli ses çubuğu (animasyon yalnızca biri konuşurken çalışır, ~15 fps). Sesteyse sönük 3 çubuk; yalnızca yazıdaysa soluk isim.

**Mesajlar:** 36 px renkli avatar (isimden türetilmiş renk), kalın isim, 8 pt saat, linkler `accentHover` ve altı çizili. Aynı kişinin 5 dakika içindeki mesajları gruplanır.

**İkonlar:** kodla çizilir (4× çözünürlükte, düz dolgu/çizgi, beyaz): çark, mikrofon (kapalıyken üstü çizili), küçült/büyüt/geri al/kapat. Boyut 16–20 px.

---

## 5. Hareket ve ses

- Animasyon yalnızca anlam taşıyor: konuşan kişinin halkası (≈ 7 rad/s nabız) ve çubukları. Geçiş/animasyon yok, hover anında.
- **Bildirim sesleri** kodla üretilen kısa (≤ 0,3 sn) çan notalarıdır: katıl/ayrıl (G5→C6 / C6→G5), ses odasına gir/çık (E6→A6 / A6→E6), mikrofon aç/kapa (A5→D6 / D6→E5), yeni mesaj (B5).

---

## 6. Değiştirme rehberi

| İstenen | Nerede |
|---|---|
| Renk paleti | `defaultTheme()` içinde `tketheme.cpp` |
| Köşe yarıçapı, kontrol yüksekliği, gölge | `tketheme.h` (`radius*`, `controlHeight`, `fieldHeight`, `windowShadow`) |
| Yazı boyutu / ağırlığı | `styleSheet()` içindeki QSS, `tketheme.cpp` |
| Yazı tipi dosyası | `src/resources/fonts/` + `fonts.qrc` + `main.cpp` (aile adı) |
| Yerleşim, boşluk | `src/ui/*.ui` (Qt Designer'da açılır) |
| İkon | `src/ui/tkeicons.cpp` |

Ekran görüntüsüyle kontrol: `Talkie.exe --screenshot cikti.png [--settings]` (başsız ortamda `QT_QPA_PLATFORM=offscreen` ile).
