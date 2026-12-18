#include "tkeicons.h"

#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <cmath>

QIcon tkeGearIcon(const QColor &color, int logicalSize)
{
    constexpr int kScale = 4; // yüksek çözünürlükte çizilip küçültülür: her ekran ölçeğinde keskin kalır
    const int px = logicalSize * kScale;
    QPixmap pm(px, px);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(px / 2.0, px / 2.0);

    const qreal outer = px * 0.47;  // diş ucu
    const qreal inner = px * 0.36;  // gövde
    const qreal hole = px * 0.16;   // orta delik
    constexpr int kTeeth = 8;
    const qreal step = 2 * M_PI / kTeeth;

    QPainterPath gear;
    for (int i = 0; i < kTeeth; ++i) {
        const qreal a = i * step;
        // her diş: gövdeden yükselir, düz bir uç yapar, iner
        const QPointF pts[] = {
            {inner * std::cos(a - step * 0.30), inner * std::sin(a - step * 0.30)},
            {outer * std::cos(a - step * 0.16), outer * std::sin(a - step * 0.16)},
            {outer * std::cos(a + step * 0.16), outer * std::sin(a + step * 0.16)},
            {inner * std::cos(a + step * 0.30), inner * std::sin(a + step * 0.30)},
        };
        if (i == 0)
            gear.moveTo(pts[0]);
        else
            gear.lineTo(pts[0]);
        gear.lineTo(pts[1]);
        gear.lineTo(pts[2]);
        gear.lineTo(pts[3]);
        // dişler arası gövde yayı
        const qreal next = (i + 1) * step - step * 0.30;
        gear.arcTo(QRectF(-inner, -inner, 2 * inner, 2 * inner), -(a + step * 0.30) * 180 / M_PI,
                   -(next - (a + step * 0.30)) * 180 / M_PI);
    }
    gear.closeSubpath();
    gear.addEllipse(QPointF(0, 0), hole, hole); // OddEvenFill: orta delik

    p.setPen(Qt::NoPen);
    p.setBrush(color);
    p.drawPath(gear);
    p.end();

    return QIcon(pm);
}

QIcon tkeMicIcon(const QColor &color, bool slashed, int logicalSize)
{
    constexpr int kScale = 4;
    const int px = logicalSize * kScale;
    QPixmap pm(px, px);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    const qreal u = px / 20.0; // 20 birimlik kılavuz

    // Gövde (kapsül)
    p.setPen(Qt::NoPen);
    p.setBrush(color);
    p.drawRoundedRect(QRectF(7 * u, 1.5 * u, 6 * u, 10.5 * u), 3 * u, 3 * u);

    // Taşıyıcı yay, sap ve taban
    QPen pen(color, 1.6 * u, Qt::SolidLine, Qt::RoundCap);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    p.drawArc(QRectF(4.5 * u, 5.5 * u, 11 * u, 9.5 * u), 180 * 16, 180 * 16);
    p.drawLine(QPointF(10 * u, 15 * u), QPointF(10 * u, 18 * u));
    p.drawLine(QPointF(7 * u, 18 * u), QPointF(13 * u, 18 * u));

    if (slashed) {
        // Önce çizginin çevresini silip boşluk bırak, sonra çizgiyi çiz.
        p.setCompositionMode(QPainter::CompositionMode_Clear);
        p.setPen(QPen(Qt::transparent, 4.6 * u, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(3.5 * u, 3 * u), QPointF(16.5 * u, 17 * u));
        p.setCompositionMode(QPainter::CompositionMode_SourceOver);
        p.setPen(QPen(color, 1.8 * u, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(3.5 * u, 3 * u), QPointF(16.5 * u, 17 * u));
    }
    p.end();
    return QIcon(pm);
}

QIcon tkeWindowIcon(TkeWindowIcon kind, const QColor &color, int logicalSize)
{
    constexpr int kScale = 4;
    const int px = logicalSize * kScale;
    QPixmap pm(px, px);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    const qreal u = px / 16.0;
    p.setPen(QPen(color, 1.5 * u, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    switch (kind) {
    case TkeWindowIcon::Minimize:
        p.drawLine(QPointF(3.5 * u, 11 * u), QPointF(12.5 * u, 11 * u));
        break;
    case TkeWindowIcon::Maximize:
        p.drawRoundedRect(QRectF(3.5 * u, 3.5 * u, 9 * u, 9 * u), 2 * u, 2 * u);
        break;
    case TkeWindowIcon::Restore:
        p.drawRoundedRect(QRectF(3 * u, 5.5 * u, 7.5 * u, 7.5 * u), 1.8 * u, 1.8 * u);
        p.drawLine(QPointF(6 * u, 3 * u), QPointF(11 * u, 3 * u));
        p.drawLine(QPointF(11 * u, 3 * u), QPointF(13 * u, 5 * u));
        p.drawLine(QPointF(13 * u, 5 * u), QPointF(13 * u, 10 * u));
        break;
    case TkeWindowIcon::Close:
        p.drawLine(QPointF(4 * u, 4 * u), QPointF(12 * u, 12 * u));
        p.drawLine(QPointF(12 * u, 4 * u), QPointF(4 * u, 12 * u));
        break;
    }
    p.end();
    return QIcon(pm);
}
