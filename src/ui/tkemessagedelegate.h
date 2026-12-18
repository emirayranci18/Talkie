#ifndef TKEMESSAGEDELEGATE_H
#define TKEMESSAGEDELEGATE_H

#include <QStyledItemDelegate>

class QListView;

// Mesajları QWidget olarak değil, doğrudan çizerek gösterir (hızlı ve az RAM).
class TkeMessageDelegate : public QStyledItemDelegate
{
    Q_OBJECT

public:
    explicit TkeMessageDelegate(QListView *view);

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override;

protected:
    // Linklere tıklama ve üzerinde el imleci.
    bool editorEvent(QEvent *event, QAbstractItemModel *model, const QStyleOptionViewItem &option,
                     const QModelIndex &index) override;

private:
    QListView *m_view;
};

#endif // TKEMESSAGEDELEGATE_H
