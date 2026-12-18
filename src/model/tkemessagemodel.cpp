#include "tkemessagemodel.h"

TkeMessageModel::TkeMessageModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int TkeMessageModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_items.size());
}

QVariant TkeMessageModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_items.size())
        return {};

    const Item &it = m_items.at(index.row());
    switch (role) {
    case SenderRole:
        return it.sender;
    case TextRole:
    case Qt::DisplayRole:
        return it.text;
    case TimeRole:
        return it.time;
    case SystemRole:
        return it.system;
    default:
        return {};
    }
}

void TkeMessageModel::append(const QString &sender, const QString &text, qint64 timestampMs,
                             bool system)
{
    const int row = int(m_items.size());
    beginInsertRows({}, row, row);
    m_items.append({sender, text, timestampMs, system});
    endInsertRows();

    if (m_items.size() > kMaxMessages) {
        const int extra = int(m_items.size()) - kMaxMessages;
        beginRemoveRows({}, 0, extra - 1);
        m_items.remove(0, extra);
        endRemoveRows();
    }
}

void TkeMessageModel::clear()
{
    beginResetModel();
    m_items.clear();
    endResetModel();
}
