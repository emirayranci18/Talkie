#include "tkemessagedelegate.h"
#include "model/tkemessagemodel.h"
#include "tkeavatar.h"
#include "tketheme.h"

#include <QDateTime>
#include <QDesktopServices>
#include <QFontMetrics>
#include <QListView>
#include <QMouseEvent>
#include <QPainter>
#include <QRegularExpression>
#include <QTextLayout>
#include <QTextOption>
#include <QUrl>

namespace {

constexpr int kPadX = 16;
constexpr int kPadY = 8;
constexpr int kAvatar = 36;
constexpr int kGap = 12;
constexpr int kTextLeft = kPadX + kAvatar + kGap;
constexpr qint64 kGroupGapMs = 5 * 60 * 1000; // aynı kişinin bu süre içindeki mesajları gruplanır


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

// Önceki mesajla aynı kişiden ve yakın zamanda mı? O zaman avatar/isim tekrarlanmaz.
bool continuesGroup(const QModelIndex &index)
{
    if (index.row() == 0 || index.data(TkeMessageModel::SystemRole).toBool())
        return false;
    const QModelIndex prev = index.siblingAtRow(index.row() - 1);
    if (prev.data(TkeMessageModel::SystemRole).toBool())
        return false;
    if (prev.data(TkeMessageModel::SenderRole).toString()
        != index.data(TkeMessageModel::SenderRole).toString())
        return false;
    const qint64 dt = index.data(TkeMessageModel::TimeRole).toLongLong()
                      - prev.data(TkeMessageModel::TimeRole).toLongLong();
    return dt >= 0 && dt < kGroupGapMs;
}

struct LinkRange {
    int start;
    int length;
    QString url;
};

QList<LinkRange> findLinks(const QString &text)
{
    static const QRegularExpression re(QStringLiteral("https?://[^\\s<>\"]+"),
                                       QRegularExpression::CaseInsensitiveOption);
    QList<LinkRange> out;
    auto it = re.globalMatch(text);
    while (it.hasNext()) {
        const auto m = it.next();
        QString url = m.captured();
        // Cümle sonundaki noktalama linkin parçası sayılmasın.
        while (!url.isEmpty() && QStringLiteral(".,;:!?)]}'").contains(url.back()))
            url.chop(1);
        if (url.size() > 8)
            out.append({int(m.capturedStart()), int(url.size()), url});
    }
    return out;
}

// Metni verilen genişliğe sarıp yerleştirir (boyama, boyut ve tıklama aynı düzeni kullansın diye).
// Dönüş: toplam yükseklik. Linkler mavi ve altı çizili.
int layoutText(QTextLayout &lay, const QString &text, const QFont &font, int width,
               const QList<LinkRange> &links)
{
    lay.setText(text);
    lay.setFont(font);
    QTextOption opt;
    opt.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    lay.setTextOption(opt);

    QList<QTextLayout::FormatRange> formats;
    for (const LinkRange &l : links) {
        QTextCharFormat f;
        f.setForeground(TkeTheme::current().accentHover);
        f.setFontUnderline(true);
        formats.append({l.start, l.length, f});
    }
    lay.setFormats(formats);

    qreal y = 0;
    lay.beginLayout();
    for (;;) {
        QTextLine line = lay.createLine();
        if (!line.isValid())
            break;
        line.setLineWidth(width);
        line.setPosition(QPointF(0, y));
        y += line.height();
    }
    lay.endLayout();
    return int(std::ceil(y));
}

QString linkAt(const QString &text, const QFont &font, int width, const QPoint &pos)
{
    const QList<LinkRange> links = findLinks(text);
    if (links.isEmpty())
        return {};
    QTextLayout lay;
    layoutText(lay, text, font, width, links);
    for (int i = 0; i < lay.lineCount(); ++i) {
        const QTextLine line = lay.lineAt(i);
        if (pos.y() < line.y() || pos.y() >= line.y() + line.height())
            continue;
        if (pos.x() < 0 || pos.x() > line.naturalTextWidth())
            return {};
        const int cursor = line.xToCursor(pos.x(), QTextLine::CursorOnCharacter);
        for (const LinkRange &l : links) {
            if (cursor >= l.start && cursor < l.start + l.length)
                return l.url;
        }
        return {};
    }
    return {};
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

    QTextLayout lay;
    const int textH = layoutText(lay, text, option.font, textWidth(rowWidth), findLinks(text));

    if (continuesGroup(index))
        return {rowWidth, textH + 4}; // devam mesajı: avatar ve isim yok, sıkı aralık

    const int nameH = QFontMetrics(boldFont(option.font)).height();
    const int h = kPadY + nameH + 2 + textH + 4;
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
        painter->setPen(TkeTheme::current().muted);
        painter->drawText(r.adjusted(kPadX, 0, -kPadX, 0), Qt::AlignCenter, text);
        painter->restore();
        return;
    }

    const QString sender = index.data(TkeMessageModel::SenderRole).toString();
    const qint64 ts = index.data(TkeMessageModel::TimeRole).toLongLong();
    const QString time = QDateTime::fromMSecsSinceEpoch(ts).toString(QStringLiteral("HH:mm"));

    int textTop;
    if (continuesGroup(index)) {
        textTop = r.top() + 2;
        if (option.state & QStyle::State_MouseOver) { // üzerine gelince saati göster
            painter->setFont(smallFont(option.font));
            painter->setPen(TkeTheme::current().muted);
            painter->drawText(QRect(r.left(), r.top(), kTextLeft - kGap, r.height() - 2),
                              Qt::AlignRight | Qt::AlignTop, time);
        }
    } else {
        // Avatar: renkli daire + baş harf
        const QRect avatar(r.left() + kPadX, r.top() + kPadY, kAvatar, kAvatar);
        painter->setPen(Qt::NoPen);
        painter->setBrush(tkeAvatarColor(sender));
        painter->drawEllipse(avatar);
        painter->setPen(Qt::white);
        painter->setFont(boldFont(option.font));
        painter->drawText(avatar, Qt::AlignCenter, sender.left(1).toUpper());

        // İsim + saat
        const QFont nameFont = boldFont(option.font);
        const QFontMetrics nameFm(nameFont);
        painter->setFont(nameFont);
        painter->setPen(tkeAvatarColor(sender).lighter(150));
        painter->drawText(r.left() + kTextLeft, r.top() + kPadY + nameFm.ascent(), sender);

        painter->setFont(smallFont(option.font));
        painter->setPen(TkeTheme::current().muted);
        painter->drawText(r.left() + kTextLeft + nameFm.horizontalAdvance(sender) + 8,
                          r.top() + kPadY + nameFm.ascent(), time);
        textTop = r.top() + kPadY + nameFm.height() + 2;
    }

    // Mesaj metni (linkler renkli)
    QTextLayout lay;
    layoutText(lay, text, option.font, textWidth(r.width()), findLinks(text));
    painter->setPen(TkeTheme::current().text);
    lay.draw(painter, QPointF(r.left() + kTextLeft, textTop));

    painter->restore();
}

bool TkeMessageDelegate::editorEvent(QEvent *event, QAbstractItemModel *model,
                                     const QStyleOptionViewItem &option, const QModelIndex &index)
{
    if (event->type() != QEvent::MouseMove && event->type() != QEvent::MouseButtonRelease)
        return QStyledItemDelegate::editorEvent(event, model, option, index);
    if (index.data(TkeMessageModel::SystemRole).toBool()) {
        m_view->viewport()->unsetCursor();
        return false;
    }

    const auto *me = static_cast<QMouseEvent *>(event);
    const QRect r = option.rect;
    const int textTop = continuesGroup(index)
                            ? 2
                            : kPadY + QFontMetrics(boldFont(option.font)).height() + 2;
    const QPoint local = me->position().toPoint() - QPoint(r.left() + kTextLeft, r.top() + textTop);
    const QString url = linkAt(index.data(TkeMessageModel::TextRole).toString(), option.font,
                               textWidth(r.width()), local);

    if (event->type() == QEvent::MouseMove) {
        if (url.isEmpty())
            m_view->viewport()->unsetCursor();
        else
            m_view->viewport()->setCursor(Qt::PointingHandCursor);
        return false;
    }
    if (me->button() == Qt::LeftButton && !url.isEmpty()) {
        QDesktopServices::openUrl(QUrl(url));
        return true;
    }
    return false;
}
