#ifndef TKEGLASS_H
#define TKEGLASS_H

#include <QFrame>
#include <QPixmap>
#include <QWidget>

// Pencerenin arka planı: koyu gradyan + yumuşak renkli ışık lekeleri. Cam kartlar bunun
// üstünde parlar. Yeniden çizim ucuz olsun diye boyut değişince bir kez pixmap'e çizilir.
class TkeBackdrop : public QWidget
{
    Q_OBJECT

public:
    explicit TkeBackdrop(QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    void rebuild();
    QPixmap m_cache;
};

// "Sıvı cam" kart: yarı saydam dolgu, sol-üstte parlak / sağ-altta sönük 1px kenar ve köşede
// yumuşak parlama. İçindeki widget'lar saydam olmalı (tema QSS'i bunu zaten yapar).
class TkeGlassFrame : public QFrame
{
    Q_OBJECT

public:
    explicit TkeGlassFrame(QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *event) override;
};

#endif // TKEGLASS_H
