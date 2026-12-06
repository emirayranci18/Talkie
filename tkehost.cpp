#include "tkehost.h"
#include "tkeprotocol.h"

#include <QDateTime>
#include <QHostAddress>
#include <QJsonArray>
#include <QTcpSocket>

TkeHost::TkeHost(QObject *parent)
    : QObject(parent)
{
    connect(&m_server, &QTcpServer::newConnection, this, &TkeHost::onNewConnection);
}

TkeHost::~TkeHost()
{
    stop();
}

bool TkeHost::start(quint16 port)
{
    if (m_server.isListening())
        return true;
    return m_server.listen(QHostAddress::Any, port);
}

void TkeHost::stop()
{
    m_server.close();

    const QList<QTcpSocket *> socks = m_peers.keys();
    m_peers.clear();
    for (QTcpSocket *s : socks) {
        s->disconnect(this);
        s->abort();
        s->deleteLater();
    }
}

void TkeHost::onNewConnection()
{
    while (m_server.hasPendingConnections()) {
        QTcpSocket *sock = m_server.nextPendingConnection();
        m_peers.insert(sock, Peer{});
        connect(sock, &QTcpSocket::readyRead, this, &TkeHost::onReadyRead);
        connect(sock, &QTcpSocket::disconnected, this, &TkeHost::onDisconnected);
    }
}

void TkeHost::onReadyRead()
{
    auto *sock = qobject_cast<QTcpSocket *>(sender());
    if (!sock || !m_peers.contains(sock))
        return;

    m_peers[sock].buffer += sock->readAll();

    // Soket döngü içinde kapatılabilir; her turda tekrar kontrol et.
    while (m_peers.contains(sock)) {
        QByteArray &buf = m_peers[sock].buffer;
        const int idx = buf.indexOf('\n');
        if (idx < 0) {
            if (buf.size() > TkeProtocol::kMaxLineBytes) // satır sonu gelmeyen şişkin veri
                sock->abort();
            return;
        }
        const QByteArray line = buf.left(idx);
        buf.remove(0, idx + 1);
        if (line.size() <= TkeProtocol::kMaxLineBytes)
            handleLine(sock, line);
    }
}

void TkeHost::onDisconnected()
{
    auto *sock = qobject_cast<QTcpSocket *>(sender());
    if (!sock)
        return;

    const auto it = m_peers.find(sock);
    if (it == m_peers.end()) {
        sock->deleteLater();
        return;
    }

    const bool wasJoined = it->hello;
    const QString name = it->name;
    m_peers.erase(it);
    sock->deleteLater();

    if (wasJoined) {
        broadcastSystem(name + QStringLiteral(" ayrıldı"));
        broadcastUsers();
    }
}

void TkeHost::handleLine(QTcpSocket *sock, const QByteArray &line)
{
    const QJsonObject obj = TkeProtocol::decode(line);
    const QString type = obj.value(QStringLiteral("t")).toString();
    Peer &peer = m_peers[sock];

    if (type == QLatin1String("hello")) {
        if (peer.hello)
            return;
        QString name = obj.value(QStringLiteral("name")).toString().simplified();
        name = name.left(TkeProtocol::kMaxNameChars);
        if (name.isEmpty())
            name = QStringLiteral("Misafir");
        peer.name = uniqueName(name);
        peer.hello = true;

        send(sock, {{QStringLiteral("t"), QStringLiteral("welcome")},
                    {QStringLiteral("name"), peer.name}});
        broadcastSystem(peer.name + QStringLiteral(" katıldı"));
        broadcastUsers();
        return;
    }

    if (!peer.hello)
        return; // hello göndermeden başka bir şey kabul etme

    if (type == QLatin1String("chat")) {
        QString text = obj.value(QStringLiteral("text")).toString().trimmed();
        text = text.left(TkeProtocol::kMaxTextChars);
        if (text.isEmpty())
            return;
        broadcast({{QStringLiteral("t"), QStringLiteral("chat")},
                   {QStringLiteral("from"), peer.name},
                   {QStringLiteral("text"), text},
                   {QStringLiteral("ts"), double(QDateTime::currentMSecsSinceEpoch())}});
    }
}

void TkeHost::send(QTcpSocket *sock, const QJsonObject &obj)
{
    sock->write(TkeProtocol::encode(obj));
}

void TkeHost::broadcast(const QJsonObject &obj)
{
    const QByteArray data = TkeProtocol::encode(obj);
    for (auto it = m_peers.cbegin(); it != m_peers.cend(); ++it) {
        if (it->hello)
            it.key()->write(data);
    }
}

void TkeHost::broadcastUsers()
{
    QJsonArray users;
    for (const Peer &p : std::as_const(m_peers)) {
        if (p.hello)
            users.append(p.name);
    }
    broadcast({{QStringLiteral("t"), QStringLiteral("users")},
               {QStringLiteral("users"), users}});
}

void TkeHost::broadcastSystem(const QString &text)
{
    broadcast({{QStringLiteral("t"), QStringLiteral("sys")},
               {QStringLiteral("text"), text},
               {QStringLiteral("ts"), double(QDateTime::currentMSecsSinceEpoch())}});
}

QString TkeHost::uniqueName(const QString &wanted) const
{
    auto taken = [this](const QString &n) {
        for (const Peer &p : m_peers) {
            if (p.hello && p.name.compare(n, Qt::CaseInsensitive) == 0)
                return true;
        }
        return false;
    };

    if (!taken(wanted))
        return wanted;
    for (int i = 2;; ++i) {
        const QString candidate = QStringLiteral("%1 (%2)").arg(wanted).arg(i);
        if (!taken(candidate))
            return candidate;
    }
}
