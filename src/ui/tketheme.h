#ifndef TKETHEME_H
#define TKETHEME_H

#include <QColor>
#include <QString>

// Uygulamanın tüm renkleri ve köşe yarıçapları BURADA. Yeni renk paleti verildiğinde yalnızca
// tketheme.cpp'deki defaultTheme() içindeki değerler değişir; QSS, cam paneller, mesaj ve
// kullanıcı listesi çizimi bu değerlerden üretilir.
struct TkeTheme {
    // Pencere arka planı: köşegen gradyan + üstüne yumuşak renkli "ışık lekeleri" (cam bunların üstünde parlar)
    QColor bg0, bg1;
    QColor blobA, blobB, blobC;

    // Cam paneller (sidebar, sohbet kartı)
    QColor glassTop, glassBottom;   // dolgu: üstten alta
    QColor borderHi, borderLo;      // 1px kenar: sol-üstte parlak, sağ-altta sönük
    QColor sheen;                   // sol-üst köşedeki parlama

    QColor hairline;                // ince ayraç çizgileri ve giriş kutusu kenarı

    // Metin
    QColor text, muted;

    // Vurgu ve durum renkleri
    QColor accent, accentHover;
    QColor onAccent;                // vurgu rengi üstündeki yazı/ikon
    QColor danger, dangerHover;
    QColor success, successHover;

    // Kontroller (düğme, giriş kutusu)
    QColor controlFill, controlHover, controlDisabled;
    QColor inputFill;

    int radiusCard = 32;     // 2rem: büyük cam kartlar
    int radiusWindow = 40;   // pencerenin dış köşesi (kartlar 16px içeride: 32 + 16 ≈ iç içe uyumlu)
    int windowShadow = 14;   // pencere gölgesi için şeffaf kenar payı (px); büyütülünce 0
    int radiusPopup = 24;    // açılır liste paneli
    // DİKKAT: Qt, border-radius kutu yüksekliğinin yarısından büyükse yuvarlamayı HİÇ çizmez.
    // Bu yüzden kontrol yüksekliği her zaman >= 2 * radiusControl olmalı (controlHeight).
    int radiusControl = 24;  // düğmeler (= controlHeight / 2, tam hap)
    int controlHeight = 48;  // = 2 * radiusControl: düğmeler ve sohbet mesaj kutusu
    int fieldHeight = 48;    // giriş kutuları ve açılır listeler; radius = fieldHeight / 2
    int radiusInput = 24;    // sohbet mesaj kutusu (= controlHeight / 2)

    // Uygulamanın aktif teması.
    static const TkeTheme &current();

    // Tüm uygulama için QSS.
    QString styleSheet() const;
};

#endif // TKETHEME_H
