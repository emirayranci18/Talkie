#include "tkeuserdelegate.h"
#include "tkeavatar.h"
#include "tketheme.h"

#include <QDateTime>
#include <QPainter>
#include <QPainterPath>
#include <cmath>

namespace {
constexpr int kRowHeight = 46;
constexpr int kAvatar = 30;
constexpr int kPadX = 8;
constexpr int kBars = 3;
} // namespace

QSize TkeUserDelegate::sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const
{
    return {0, kRowHeight};
}

void TkeUserDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option,
                            const QModelIndex &index) const
{
    const TkeTheme &theme = TkeTheme::current();
    const QString name = index.data(Qt::DisplayRole).toString();
    const bool inVoice = index.data(InVoiceRole).toBool();
    const bool speaking = index.data(SpeakingRole).toBool();
    const double t = QDateTime::currentMSecsSinceEpoch() / 1000.0; // animasyon zamanı (sn)

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setRenderHint(QPainter::TextAntialiasing);

    const QRectF r = QRectF(option.rect).adjusted(0, 3, 0, -3);
    const QPointF avatarC(r.left() + kPadX + 4 + kAvatar / 2.0, r.center().y());
    const QRectF avatar(avatarC.x() - kAvatar / 2.0, avatarC.y() - kAvatar / 2.0, kAvatar, kAvatar);

    if (speaking) {
        // 1) Satır: limon tonlu yarı saydam hap, ince kenarlı
        QColor fill = theme.success;
        fill.setAlpha(34);
        QColor edge = theme.success;
        edge.setAlpha(110);
        painter->setPen(QPen(edge, 1));
        painter->setBrush(fill);
        painter->drawRoundedRect(r.adjusted(0.5, 0.5, -0.5, -0.5), r.height() / 2, r.height() / 2);

        // 2) Avatar çevresinde nabız gibi atan parlama + sabit halka
        const double pulse = 0.5 + 0.5 * std::sin(t * 7.0);
        QColor glow = theme.success;
        glow.setAlpha(int(40 + 70 * pulse));
        painter->setPen(QPen(glow, 3));
        painter->setBrush(Qt::NoBrush);
        painter->drawEllipse(avatar.adjusted(-6 - 2 * pulse, -6 - 2 * pulse, 6 + 2 * pulse, 6 + 2 * pulse));
        painter->setPen(QPen(theme.success, 2.5));
        painter->drawEllipse(avatar.adjusted(-3, -3, 3, 3));
    }

    painter->setPen(Qt::NoPen);
    painter->setBrush(tkeAvatarColor(name));
    painter->drawEllipse(avatar);

    QFont bold = option.font;
    bold.setBold(true);
    painter->setFont(bold);
    painter->setPen(Qt::white);
    painter->drawText(avatar, Qt::AlignCenter, name.left(1).toUpper());

    // İsim: konuşuyorsa kalın ve limon; sesteyse beyaz; yalnızca yazıdaysa soluk
    QFont nameFont = option.font;
    nameFont.setBold(speaking);
    painter->setFont(nameFont);
    painter->setPen(speaking ? theme.success : inVoice ? theme.text : theme.muted);
    const QRectF textRect(avatar.right() + 14, r.top(), r.right() - avatar.right() - 56, r.height());
    painter->drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft,
                      painter->fontMetrics().elidedText(name, Qt::ElideRight, int(textRect.width())));

    // Sağda küçük ses çubukları: sesteyse görünür, konuşuyorsa hareket eder
    if (inVoice || speaking) {
        const qreal barW = 3.5, gap = 3, maxH = 16, minH = 5;
        const qreal totalW = kBars * barW + (kBars - 1) * gap;
        qreal x = r.right() - 16 - totalW;
        const qreal cy = r.center().y();
        painter->setPen(Qt::NoPen);
        painter->setBrush(speaking ? theme.success : theme.muted);
        for (int i = 0; i < kBars; ++i) {
            const qreal h = speaking
                                ? minH + (maxH - minH) * (0.5 + 0.5 * std::sin(t * (9.0 + i * 3.1) + i * 1.7))
                                : minH;
            painter->drawRoundedRect(QRectF(x, cy - h / 2, barW, h), barW / 2, barW / 2);
            x += barW + gap;
        }
    }
    painter->restore();
}
