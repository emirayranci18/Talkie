#include "tkemessagedelegate.h"
#include "model/tkemessagemodel.h"

#include <QDateTime>
#include <QFontMetrics>
#include <QListView>
#include <QPainter>

namespace {

constexpr int kPadX = 16;
constexpr int kPadY = 8;
constexpr int kAvatar = 36;
constexpr int kGap = 12;
constexpr int kTextLeft = kPadX + kAvatar + kGap;
constexpr int kTextFlags = Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap | Qt::TextWrapAnywhere;

const QColor kTextColor(0xdb, 0xde, 0xe1);
const QColor kMutedColor(0x94, 0x9b, 0xa4);

QColor avatarColor(const QString &name)
{
    const uint h = qHash(name.toLower());
    return QColor::fromHsl(int(h % 360), 140, 110);
}

QFont boldFont(QFont f)
{
    f.setBold(true);
    return f;
}

QFont smallFont(QFont f)
{
    f.setPointSizeF(f.pointSizeF() * 0.8);
    return f;
}

int textWidth(int rowWidth)
{
    return qMax(60, rowWidth - kTextLeft - kPadX);
}

} // namespace

TkeMessageDelegate::TkeMessageDelegate(QListView *view)
    : QStyledItemDelegate(view)
    , m_view(view)
{
}

QSize TkeMessageDelegate::sizeHint(const QStyleOptionViewItem &option,
                                   const QModelIndex &index) const
{
    const int rowWidth = m_view->viewport()->width();
    const QString text = index.data(TkeMessageModel::TextRole).toString();
    const QFontMetrics fm(option.font);

    if (index.data(TkeMessageModel::SystemRole).toBool())
        return {rowWidth, fm.height() + 2 * kPadY};

    const int nameH = QFontMetrics(boldFont(option.font)).height();
    const int textH = fm.boundingRect(0, 0, textWidth(rowWidth), 100000, kTextFlags, text).height();
    const int h = kPadY + nameH + 2 + textH + kPadY;
    return {rowWidth, qMax(h, kAvatar + 2 * kPadY)};
}

void TkeMessageDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option,
                               const QModelIndex &index) const
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setRenderHint(QPainter::TextAntialiasing);

    const QRect r = option.rect;
    if (option.state & QStyle::State_MouseOver)
        painter->fillRect(r, QColor(255, 255, 255, 8));

    const QString text = index.data(TkeMessageModel::TextRole).toString();

    if (index.data(TkeMessageModel::SystemRole).toBool()) {
        QFont f = option.font;
        f.setItalic(true);
        painter->setFont(f);
        painter->setPen(kMutedColor);
        painter->drawText(r.adjusted(kPadX, 0, -kPadX, 0), Qt::AlignCenter, text);
        painter->restore();
        return;
    }

    const QString sender = index.data(TkeMessageModel::SenderRole).toString();
    const qint64 ts = index.data(TkeMessageModel::TimeRole).toLongLong();

    // Avatar: renkli daire + baş harf
    const QRect avatar(r.left() + kPadX, r.top() + kPadY, kAvatar, kAvatar);
    painter->setPen(Qt::NoPen);
    painter->setBrush(avatarColor(sender));
    painter->drawEllipse(avatar);
    painter->setPen(Qt::white);
    painter->setFont(boldFont(option.font));
    painter->drawText(avatar, Qt::AlignCenter, sender.left(1).toUpper());

    // İsim + saat
    const QFont nameFont = boldFont(option.font);
    const QFontMetrics nameFm(nameFont);
    painter->setFont(nameFont);
    painter->setPen(avatarColor(sender).lighter(150));
    painter->drawText(r.left() + kTextLeft, r.top() + kPadY + nameFm.ascent(), sender);

    const QString time = QDateTime::fromMSecsSinceEpoch(ts).toString(QStringLiteral("HH:mm"));
    painter->setFont(smallFont(option.font));
    painter->setPen(kMutedColor);
    painter->drawText(r.left() + kTextLeft + nameFm.horizontalAdvance(sender) + 8,
                      r.top() + kPadY + nameFm.ascent(), time);

    // Mesaj metni
    painter->setFont(option.font);
    painter->setPen(kTextColor);
    const QRect textRect(r.left() + kTextLeft, r.top() + kPadY + nameFm.height() + 2,
                         textWidth(r.width()), r.height());
    painter->drawText(textRect, kTextFlags, text);

    painter->restore();
}
