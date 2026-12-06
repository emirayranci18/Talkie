#ifndef TKEMESSAGEMODEL_H
#define TKEMESSAGEMODEL_H

#include <QAbstractListModel>
#include <QList>
#include <QString>

class TkeMessageModel : public QAbstractListModel
{
    Q_OBJECT

public:
    enum Role {
        SenderRole = Qt::UserRole + 1,
        TextRole,
        TimeRole,   // qint64, ms
        SystemRole  // bool
    };

    // RAM'i sınırlı tutmak için bellekte en fazla bu kadar mesaj durur.
    static constexpr int kMaxMessages = 5000;

    explicit TkeMessageModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;

    void append(const QString &sender, const QString &text, qint64 timestampMs, bool system);
    void clear();

private:
    struct Item {
        QString sender;
        QString text;
        qint64 time;
        bool system;
    };
    QList<Item> m_items;
};

#endif // TKEMESSAGEMODEL_H
