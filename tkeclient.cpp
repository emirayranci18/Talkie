#include "tkeclient.h"
#include "tkeprotocol.h"

#include <QDateTime>
#include <QJsonArray>

TkeClient::TkeClient(QObject *parent)
    : QObject(parent)
{
    connect(&m_socket, &QTcpSocket::connected, this, &TkeClient::onConnected);
    connect(&m_socket, &QTcpSocket::disconnected, this, &TkeClient::disconnected);
    connect(&m_socket, &QTcpSocket::readyRead, this, &TkeClient::onReadyRead);
    connect(&m_socket, &QTcpSocket::errorOccurred, this, &TkeClient::onError);
}

void TkeClient::connectToHost(const QString &host, quint16 port, const QString &name)
{
    m_socket.abort();
    m_buffer.clear();
    m_name = name;
    m_socket.connectToHost(host, port);
}

void TkeClient::disconnectFromHost()
{
    m_socket.abort();
    m_buffer.clear();
}

void TkeClient::sendChat(const QString &text)
{
    if (!isConnected())
        return;
    m_socket.write(TkeProtocol::encode({{QStringLiteral("t"), QStringLiteral("chat")},
                                        {QStringLiteral("text"), text}}));
}

void TkeClient::onConnected()
{
    m_socket.write(TkeProtocol::encode({{QStringLiteral("t"), QStringLiteral("hello")},
                                        {QStringLiteral("name"), m_name}}));
    emit connected();
}

void TkeClient::onReadyRead()
{
    m_buffer += m_socket.readAll();

    int idx;
    while ((idx = m_buffer.indexOf('\n')) >= 0) {
        const QByteArray line = m_buffer.left(idx);
        m_buffer.remove(0, idx + 1);
        handleLine(line);
    }

    if (m_buffer.size() > TkeProtocol::kMaxLineBytes) // satır sonu gelmeyen şişkin veri
        m_socket.abort();
}

void TkeClient::onError()
{
    // Karşı taraf bağlantıyı kapattığında zaten disconnected() gelir; ayrıca hata sayma.
    if (m_socket.error() == QAbstractSocket::RemoteHostClosedError)
        return;
    emit errorOccurred(m_socket.errorString());
}

void TkeClient::handleLine(const QByteArray &line)
{
    const QJsonObject obj = TkeProtocol::decode(line);
    const QString type = obj.value(QStringLiteral("t")).toString();
    const qint64 ts = qint64(obj.value(QStringLiteral("ts")).toDouble(
        double(QDateTime::currentMSecsSinceEpoch())));

    if (type == QLatin1String("welcome")) {
        emit welcomed(obj.value(QStringLiteral("name")).toString());
    } else if (type == QLatin1String("chat")) {
        emit chatReceived(obj.value(QStringLiteral("from")).toString(),
                          obj.value(QStringLiteral("text")).toString(), ts);
    } else if (type == QLatin1String("sys")) {
        emit systemMessage(obj.value(QStringLiteral("text")).toString(), ts);
    } else if (type == QLatin1String("users")) {
        QStringList users;
        const QJsonArray arr = obj.value(QStringLiteral("users")).toArray();
        for (const QJsonValue &v : arr)
            users << v.toString();
        emit usersChanged(users);
    }
}
