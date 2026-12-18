#ifndef TKEUSERDELEGATE_H
#define TKEUSERDELEGATE_H

#include <QStyledItemDelegate>

// Çevrimiçi listesindeki satır: renkli avatar, isim; sesteyse "♪", konuşuyorsa avatarın
// etrafında yeşil halka.
class TkeUserDelegate : public QStyledItemDelegate
{
    Q_OBJECT

public:
    enum Role { InVoiceRole = Qt::UserRole + 1, SpeakingRole };

    using QStyledItemDelegate::QStyledItemDelegate;

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;
};

#endif // TKEUSERDELEGATE_H
