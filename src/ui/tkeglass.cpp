#include "tkeglass.h"
#include "tketheme.h"

#include <QPainter>
#include <QPainterPath>
#include <QResizeEvent>

TkeBackdrop::TkeBackdrop(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_OpaquePaintEvent); // her piksel çiziliyor
}

void TkeBackdrop::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    rebuild();
}

void TkeBackdrop::rebuild()
{
    const qreal dpr = devicePixelRatioF();
    m_cache = QPixmap(size() * dpr);
    m_cache.setDevicePixelRatio(dpr);

    const TkeTheme &t = TkeTheme::current();
    QPainter p(&m_cache);
    p.setRenderHint(QPainter::Antialiasing);

    const QRectF r(QPointF(0, 0), QSizeF(size()));
    QLinearGradient base(r.topLeft(), r.bottomRight());
    base.setColorAt(0, t.bg0);
    base.setColorAt(1, t.bg1);
    p.fillRect(r, base);

    // Işık lekeleri: (merkezin göreli konumu, yarıçapın pencere genişliğine oranı, renk)
    struct Blob { qreal x, y, rad; QColor color; };
    const Blob blobs[] = {
        {0.08, 0.10, 0.55, t.blobA},
        {0.95, 0.95, 0.50, t.blobB},
        {0.88, 0.30, 0.32, t.blobC},
    };
    const qreal scale = qMax(r.width(), r.height());
    for (const Blob &b : blobs) {
        const QPointF c(r.width() * b.x, r.height() * b.y);
        QRadialGradient g(c, scale * b.rad);
        QColor inner = b.color;
        QColor outer = b.color;
        outer.setAlpha(0);
        g.setColorAt(0, inner);
        g.setColorAt(1, outer);
        p.fillRect(r, g);
    }
}

void TkeBackdrop::paintEvent(QPaintEvent *event)
{
    if (m_cache.isNull())
        rebuild();
    QPainter p(this);
    p.drawPixmap(event->rect().topLeft(), m_cache, QRectF(event->rect().topLeft() * m_cache.devicePixelRatio(),
                                                          event->rect().size() * m_cache.devicePixelRatio()));
}

TkeGlassFrame::TkeGlassFrame(QWidget *parent)
    : QFrame(parent)
{
    setFrameShape(QFrame::NoFrame);
}

void TkeGlassFrame::paintEvent(QPaintEvent *)
{
    const TkeTheme &t = TkeTheme::current();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    const qreal radius = qMin<qreal>(t.radiusCard, qMin(r.width(), r.height()) / 2);
    QPainterPath shape;
    shape.addRoundedRect(r, radius, radius);

    // Dolgu
    QLinearGradient fill(r.topLeft(), r.bottomLeft());
    fill.setColorAt(0, t.glassTop);
    fill.setColorAt(1, t.glassBottom);
    p.fillPath(shape, fill);

    // Sol-üst köşeden yayılan yumuşak parlama (sıvı cam hissi)
    p.save();
    p.setClipPath(shape);
    QRadialGradient sheen(r.topLeft() + QPointF(r.width() * 0.15, r.height() * 0.02),
                          qMax(r.width(), r.height()) * 0.75);
    sheen.setColorAt(0, t.sheen);
    QColor none = t.sheen;
    none.setAlpha(0);
    sheen.setColorAt(1, none);
    p.fillRect(r, sheen);
    p.restore();

    // Kenar: köşegen gradyan (sol-üst parlak, sağ-alt sönük)
    QLinearGradient border(r.topLeft(), r.bottomRight());
    border.setColorAt(0, t.borderHi);
    border.setColorAt(0.5, t.borderLo);
    QColor lowEnd = t.borderLo;
    lowEnd.setAlpha(qMin(255, t.borderLo.alpha() * 2));
    border.setColorAt(1, lowEnd);
    p.setPen(QPen(QBrush(border), 1.2));
    p.setBrush(Qt::NoBrush);
    p.drawPath(shape);
}
