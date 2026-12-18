# Üçüncü taraf yazılımlar ve lisanslar

Talkie aşağıdaki açık kaynak bileşenleri kullanır. Hepsi, ücretsiz dağıtıma izin veren lisanslarla gelir.

| Bileşen | Sürüm | Lisans | Nerede / nasıl kullanılıyor |
|---|---|---|---|
| **Qt** (Core, Gui, Widgets, Network, Multimedia) | 6.9 | LGPL v3 | `Qt6*.dll` dosyaları olarak, **dinamik bağlı** (değiştirilebilir) olarak paketle birlikte gelir. Kaynak kodu ve lisans metni: https://www.qt.io/licensing |
| Qt Multimedia'nın FFmpeg arka ucu | Qt ile gelir | LGPL | Qt'nin ses arka ucunun parçası (`plugins\multimedia`) |
| **Opus** | 1.5.2 | BSD-3-Clause | Ses sıkıştırma. Derleme sırasında https://github.com/xiph/opus adresinden alınır, uygulamaya statik gömülür |
| **SpeexDSP** | 1.2.1 | BSD-3-Clause | Yankı engelleme ve gürültü bastırma. https://github.com/xiph/speexdsp adresinden alınır, statik gömülür |
| **Manrope** (yazı tipi) | Google Fonts sürümü | SIL Open Font License 1.1 | Arayüz yazı tipi (`licenses\Manrope-OFL.txt`) |
| **Yellowtail** (yazı tipi) | Google Fonts sürümü | Apache License 2.0 | Yalnızca "Talkie" logosu (`licenses\Yellowtail-LICENSE.txt`) |
| Microsoft Visual C++ çalışma zamanı | MSVC 2022 | Microsoft yeniden dağıtılabilir | `vcruntime140*.dll`, `msvcp140*.dll` |

## Notlar

- Qt LGPL gereği: Qt DLL'leri uygulamadan ayrı dosyalardır, istediğin Qt 6.9 sürümüyle değiştirebilirsin.
- Opus ve SpeexDSP'nin BSD lisans metinleri ilgili depolarda bulunur (`COPYING`). Telif hakkı bildirimi bu dosyada belirtilmiştir.
- Bu dosya yasal tavsiye değildir. Talkie'yi arkadaş grubunun ötesine dağıtmayı düşünürsen lisans metinlerini gözden geçir.
