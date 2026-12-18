#ifndef TKEGLASS_H
#define TKEGLASS_H

#include <QFrame>
#include <QPixmap>
#include <Qt>
#include <QWidget>

// Pencerenin arka planı: koyu gradyan + yumuşak renkli ışık lekeleri. Cam kartlar bunun
// üstünde parlar. Yeniden çizim ucuz olsun diye boyut değişince bir kez pixmap'e çizilir.
class TkeBackdrop : public QWidget
{
    Q_OBJECT

public:
    explicit TkeBackdrop(QWidget *parent = nullptr);

    // Çerçevesiz pencerenin görünümü: etrafında gölge payı (shadowMargin px) ve yuvarlak köşe (radius px).
    // Tam ekranda ikisi de 0 verilir.
    void setChrome(int shadowMargin, int radius);
    int shadowMargin() const { return m_shadow; }
    // Gölge bandından tutup pencereyi yeniden boyutlandırma (yalnızca ana pencerede açık).
    void setResizable(bool on);

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;

private:
    void rebuild();
    Qt::Edges edgesAt(const QPoint &pos) const;

    QPixmap m_cache;
    int m_shadow = 0;
    int m_radius = 0;
    bool m_resizable = false;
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
