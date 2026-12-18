#include "tkeclient.h"
#include "core/tkeprotocol.h"
#include "core/tkeversion.h"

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

void TkeClient::connectToHost(const QString &host, quint16 port, const QString &name,
                              const QString &password)
{
    m_socket.abort();
    m_buffer.clear();
    m_name = name;
    m_password = password;
    m_host = host;
    m_port = port;
    m_selfId = 0;
    m_token = 0;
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

void TkeClient::setVoiceActive(bool on)
{
    if (!isConnected())
        return;
    m_socket.write(TkeProtocol::encode({{QStringLiteral("t"), QStringLiteral("voice")},
                                        {QStringLiteral("on"), on}}));
}

void TkeClient::onConnected()
{
    // hello, host'un "challenge" mesajı gelince gönderilir (şifre kanıtı için nonce gerekir).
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

    if (type == QLatin1String("challenge")) {
        // Host'un protokol sürümü bizimkiyle uyuşmuyorsa hiç hello göndermeden kullanıcıya söyle.
        const int hostProto = obj.value(QStringLiteral("proto")).toInt(0); // eski host: alan yok
        if (hostProto != TkeProtocol::kProtocolVersion) {
            const QString hostVer = obj.value(QStringLiteral("version")).toString();
            const QString mine = QString::fromLatin1(TkeVersion::kString);
            emit denied(hostProto < TkeProtocol::kProtocolVersion
                            ? QStringLiteral("Bu sohbeti açan kişinin Talkie'si (%1) seninkinden "
                                             "(%2) eski. Ondan güncellemesini iste.")
                                  .arg(hostVer.isEmpty() ? QStringLiteral("eski sürüm") : hostVer, mine)
                            : QStringLiteral("Talkie sürümün (%1) bu sohbetin sürümüyle (%2) "
                                             "uyumsuz. Güncel Talkie'yi indirip tekrar dene.")
                                  .arg(mine, hostVer));
            m_socket.abort();
            return;
        }
        QJsonObject hello{{QStringLiteral("t"), QStringLiteral("hello")},
                          {QStringLiteral("name"), m_name},
                          {QStringLiteral("proto"), TkeProtocol::kProtocolVersion},
                          {QStringLiteral("version"), QString::fromLatin1(TkeVersion::kString)}};
        if (obj.value(QStringLiteral("auth")).toBool()) {
            const QByteArray nonce = obj.value(QStringLiteral("nonce")).toString().toLatin1();
            hello.insert(QStringLiteral("proof"),
                         QString::fromLatin1(TkeProtocol::authProof(m_password, nonce)));
        }
        m_socket.write(TkeProtocol::encode(hello));
    } else if (type == QLatin1String("denied")) {
        emit denied(obj.value(QStringLiteral("reason")).toString());
    } else if (type == QLatin1String("welcome")) {
        m_selfId = quint16(obj.value(QStringLiteral("id")).toInt());
        m_token = quint32(obj.value(QStringLiteral("token")).toDouble());
        emit welcomed(obj.value(QStringLiteral("name")).toString(), m_selfId, m_token);
    } else if (type == QLatin1String("chat")) {
        emit chatReceived(obj.value(QStringLiteral("from")).toString(),
                          obj.value(QStringLiteral("text")).toString(), ts);
    } else if (type == QLatin1String("sys")) {
        emit systemMessage(obj.value(QStringLiteral("text")).toString(), ts);
    } else if (type == QLatin1String("users")) {
        QList<TkeUserInfo> users;
        const QJsonArray arr = obj.value(QStringLiteral("users")).toArray();
        for (const QJsonValue &v : arr) {
            const QJsonObject u = v.toObject();
            users.append({quint16(u.value(QStringLiteral("id")).toInt()),
                          u.value(QStringLiteral("name")).toString(),
                          u.value(QStringLiteral("voice")).toBool()});
        }
        emit usersChanged(users);
    }
}
