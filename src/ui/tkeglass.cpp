#include "tkeglass.h"
#include "tketheme.h"

#include <QMouseEvent>
#include <QPainter>
#include <QWindow>
#include <QPainterPath>
#include <QResizeEvent>

TkeBackdrop::TkeBackdrop(QWidget *parent)
    : QWidget(parent)
{
    setMouseTracking(true);
}

void TkeBackdrop::setChrome(int shadowMargin, int radius)
{
    if (m_shadow == shadowMargin && m_radius == radius)
        return;
    m_shadow = shadowMargin;
    m_radius = radius;
    rebuild();
    update();
}

void TkeBackdrop::setResizable(bool on)
{
    m_resizable = on;
}

void TkeBackdrop::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    rebuild();
}

void TkeBackdrop::rebuild()
{
    if (width() <= 0 || height() <= 0)
        return;
    const qreal dpr = devicePixelRatioF();
    m_cache = QPixmap(size() * dpr);
    m_cache.setDevicePixelRatio(dpr);
    m_cache.fill(Qt::transparent);

    const TkeTheme &t = TkeTheme::current();
    QPainter p(&m_cache);
    p.setRenderHint(QPainter::Antialiasing);

    // Pencere gövdesi (gölge payının içi)
    const QRectF win = QRectF(rect()).adjusted(m_shadow, m_shadow, -m_shadow, -m_shadow);
    QPainterPath shape;
    shape.addRoundedRect(win, m_radius, m_radius);

    // Yumuşak gölge: dışa doğru genişleyen, giderek sönen katmanlar (gövde bunların üstüne çizilir)
    if (m_shadow > 0) {
        p.setPen(Qt::NoPen);
        for (int i = m_shadow; i >= 1; --i) {
            const qreal k = 1.0 - qreal(i) / (m_shadow + 1);   // dışta 0, içte 1'e yakın
            p.setBrush(QColor(0, 0, 0, int(7 + 14 * k * k)));
            const QRectF r = win.adjusted(-i, -i + 3, i, i + 3); // biraz aşağı kaydır: ışık yukarıdan
            p.drawRoundedRect(r, m_radius + i, m_radius + i);
        }
    }

    // Gövde: köşegen gradyan + ışık lekeleri
    p.save();
    p.setClipPath(shape);
    QLinearGradient base(win.topLeft(), win.bottomRight());
    base.setColorAt(0, t.bg0);
    base.setColorAt(1, t.bg1);
    p.fillRect(win, base);

    struct Blob { qreal x, y, rad; QColor color; };
    const Blob blobs[] = {
        {0.08, 0.10, 0.55, t.blobA},
        {0.95, 0.95, 0.50, t.blobB},
        {0.88, 0.30, 0.32, t.blobC},
    };
    const qreal scale = qMax(win.width(), win.height());
    for (const Blob &b : blobs) {
        const QPointF c(win.left() + win.width() * b.x, win.top() + win.height() * b.y);
        QRadialGradient g(c, scale * b.rad);
        QColor outer = b.color;
        outer.setAlpha(0);
        g.setColorAt(0, b.color);
        g.setColorAt(1, outer);
        p.fillRect(win, g);
    }
    p.restore();

    // Pencere kenarı: ince, açık bir çizgi (koyu masaüstünde sınır belli olsun)
    if (m_radius > 0) {
        QPen edge(t.hairline, 1);
        p.setPen(edge);
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(win.adjusted(0.5, 0.5, -0.5, -0.5), m_radius, m_radius);
    }
}

void TkeBackdrop::paintEvent(QPaintEvent *event)
{
    if (m_cache.isNull())
        rebuild();
    QPainter p(this);
    p.drawPixmap(event->rect().topLeft(), m_cache,
                 QRectF(event->rect().topLeft() * m_cache.devicePixelRatio(),
                        event->rect().size() * m_cache.devicePixelRatio()));
}

Qt::Edges TkeBackdrop::edgesAt(const QPoint &pos) const
{
    if (!m_resizable || m_shadow <= 0 || window()->isMaximized() || window()->isFullScreen())
        return {};
    const int band = m_shadow + 2; // gölge bandı + 2px içeri
    Qt::Edges e;
    if (pos.x() < band)
        e |= Qt::LeftEdge;
    if (pos.x() >= width() - band)
        e |= Qt::RightEdge;
    if (pos.y() < band)
        e |= Qt::TopEdge;
    if (pos.y() >= height() - band)
        e |= Qt::BottomEdge;
    return e;
}

void TkeBackdrop::mouseMoveEvent(QMouseEvent *event)
{
    const Qt::Edges e = edgesAt(event->position().toPoint());
    if (e == (Qt::LeftEdge | Qt::TopEdge) || e == (Qt::RightEdge | Qt::BottomEdge))
        setCursor(Qt::SizeFDiagCursor);
    else if (e == (Qt::RightEdge | Qt::TopEdge) || e == (Qt::LeftEdge | Qt::BottomEdge))
        setCursor(Qt::SizeBDiagCursor);
    else if (e & (Qt::LeftEdge | Qt::RightEdge))
        setCursor(Qt::SizeHorCursor);
    else if (e & (Qt::TopEdge | Qt::BottomEdge))
        setCursor(Qt::SizeVerCursor);
    else
        unsetCursor();
    QWidget::mouseMoveEvent(event);
}

void TkeBackdrop::mousePressEvent(QMouseEvent *event)
{
    const Qt::Edges e = edgesAt(event->position().toPoint());
    if (event->button() == Qt::LeftButton && e) {
        if (QWindow *w = window()->windowHandle()) {
            w->startSystemResize(e);
            return;
        }
    }
    QWidget::mousePressEvent(event);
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
