#include "tkehost.h"
#include "core/tkeprotocol.h"
#include "core/tkevoicepacket.h"
#include "core/tkeversion.h"

#include <QDateTime>
#include <QJsonArray>
#include <QNetworkDatagram>
#include <QRandomGenerator>
#include <QTcpSocket>

TkeHost::TkeHost(QObject *parent)
    : QObject(parent)
{
    connect(&m_server, &QTcpServer::newConnection, this, &TkeHost::onNewConnection);
    connect(&m_udp, &QUdpSocket::readyRead, this, &TkeHost::onUdpReadyRead);
}

TkeHost::~TkeHost()
{
    stop();
}

bool TkeHost::start(quint16 port)
{
    if (m_server.isListening())
        return true;

    m_error.clear();
    if (!m_server.listen(QHostAddress::Any, port)) {
        m_error = m_server.errorString();
        return false;
    }
    if (!m_udp.bind(QHostAddress::AnyIPv4, port)) {
        m_error = m_udp.errorString();
        m_server.close();
        return false;
    }
    return true;
}

void TkeHost::stop()
{
    m_server.close();
    m_udp.close();

    const QList<QTcpSocket *> socks = m_peers.keys();
    m_peers.clear();
    m_byId.clear();
    m_authFailures.clear();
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
        if (isLockedOut(sock->peerAddress().toString())) { // çok fazla yanlış şifre denemesi
            sock->abort();
            sock->deleteLater();
            continue;
        }

        Peer peer;
        peer.nonce = QByteArray::number(QRandomGenerator::system()->generate64(), 16)
                     + QByteArray::number(QRandomGenerator::system()->generate64(), 16);
        m_peers.insert(sock, peer);
        connect(sock, &QTcpSocket::readyRead, this, &TkeHost::onReadyRead);
        connect(sock, &QTcpSocket::disconnected, this, &TkeHost::onDisconnected);

        send(sock, {{QStringLiteral("t"), QStringLiteral("challenge")},
                    {QStringLiteral("nonce"), QString::fromLatin1(peer.nonce)},
                    {QStringLiteral("auth"), !m_password.isEmpty()},
                    {QStringLiteral("proto"), TkeProtocol::kProtocolVersion},
                    {QStringLiteral("version"), QString::fromLatin1(TkeVersion::kString)}});
    }
}

bool TkeHost::isLockedOut(const QString &addr)
{
    QList<qint64> &list = m_authFailures[addr];
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    while (!list.isEmpty() && now - list.first() > TkeProtocol::kAuthLockoutMs)
        list.removeFirst();
    if (list.isEmpty()) {
        m_authFailures.remove(addr);
        return false;
    }
    return list.size() >= TkeProtocol::kMaxAuthFailures;
}

void TkeHost::recordAuthFailure(const QString &addr)
{
    m_authFailures[addr].append(QDateTime::currentMSecsSinceEpoch());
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
    m_byId.remove(it->id);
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

        // Sürüm uyumluluğu şifreden ÖNCE bakılır: eski sürüm, şifre sorulmadan net bir cevap alır.
        const int proto = obj.value(QStringLiteral("proto")).toInt(0); // eski istemcilerde alan yok
        if (proto != TkeProtocol::kProtocolVersion) {
            const QString theirs = obj.value(QStringLiteral("version")).toString();
            const QString mine = QString::fromLatin1(TkeVersion::kString);
            const QString who = theirs.isEmpty() ? QStringLiteral("eski bir sürüm")
                                                 : QStringLiteral("sürüm %1").arg(theirs);
            const bool clientOlder = proto < TkeProtocol::kProtocolVersion;
            send(sock, {{QStringLiteral("t"), QStringLiteral("denied")},
                        {QStringLiteral("code"), QStringLiteral("version")},
                        {QStringLiteral("reason"),
                         clientOlder
                             ? QStringLiteral("Talkie sürümün (%1) bu sohbetin sürümüyle (%2) "
                                              "uyumsuz. Güncel Talkie'yi indirip tekrar dene.")
                                   .arg(who, mine)
                             : QStringLiteral("Bu sohbeti açan kişinin Talkie'si (%1) seninkinden "
                                              "eski. Ondan güncellemesini iste.").arg(mine)}});
            sock->disconnectFromHost();
            return;
        }

        if (!m_password.isEmpty()) {
            const QByteArray proof = obj.value(QStringLiteral("proof")).toString().toLatin1();
            const QByteArray expected = TkeProtocol::authProof(m_password, peer.nonce);
            if (!TkeProtocol::constantTimeEquals(proof, expected)) {
                recordAuthFailure(sock->peerAddress().toString());
                send(sock, {{QStringLiteral("t"), QStringLiteral("denied")},
                            {QStringLiteral("reason"), QStringLiteral("Şifre yanlış.")}});
                sock->disconnectFromHost(); // yazılanlar gönderildikten sonra kapanır
                return;
            }
        }

        QString name = obj.value(QStringLiteral("name")).toString().simplified();
        name = name.left(TkeProtocol::kMaxNameChars);
        if (name.isEmpty())
            name = QStringLiteral("Misafir");
        peer.name = uniqueName(name);
        peer.hello = true;
        peer.id = m_nextId++;
        peer.token = QRandomGenerator::system()->generate();
        m_byId.insert(peer.id, sock);

        send(sock, {{QStringLiteral("t"), QStringLiteral("welcome")},
                    {QStringLiteral("name"), peer.name},
                    {QStringLiteral("id"), int(peer.id)},
                    {QStringLiteral("token"), double(peer.token)}});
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
    } else if (type == QLatin1String("voice")) {
        const bool on = obj.value(QStringLiteral("on")).toBool();
        if (on == peer.voice)
            return;
        peer.voice = on;
        if (!on)
            peer.udpValid = false;
        broadcastSystem(peer.name
                        + (on ? QStringLiteral(" sese katıldı") : QStringLiteral(" sesten ayrıldı")));
        broadcastUsers();
    }
}

void TkeHost::onUdpReadyRead()
{
    while (m_udp.hasPendingDatagrams())
        handleDatagram(m_udp.receiveDatagram());
}

void TkeHost::handleDatagram(const QNetworkDatagram &dg)
{
    const QByteArray data = dg.data();
    TkeVoice::Header h;
    if (!TkeVoice::parseHeader(data, h))
        return;

    QTcpSocket *sock = m_byId.value(h.senderId, nullptr);
    if (!sock)
        return;
    Peer &peer = m_peers[sock];
    if (!peer.hello || !peer.voice)
        return;

    if (h.type == TkeVoice::Register) {
        if (data.size() < TkeVoice::kHeaderBytes + 4 || TkeVoice::readToken(data) != peer.token)
            return;
        // Her kayıt (keep-alive) adresi tazeler; NAT/port değişse bile takip eder.
        peer.udpAddr = dg.senderAddress();
        peer.udpPort = quint16(dg.senderPort());
        peer.udpValid = true;
        return;
    }

    // Ses: yalnızca kayıtlı adresten gelenleri ilet (başkası adına ses basılamasın).
    if (!peer.udpValid || peer.udpPort != dg.senderPort()
        || !peer.udpAddr.isEqual(dg.senderAddress(), QHostAddress::ConvertV4MappedToIPv4))
        return;
    if (data.size() > TkeVoice::kHeaderBytes + TkeVoice::kMaxPayloadBytes)
        return;

    for (auto it = m_peers.cbegin(); it != m_peers.cend(); ++it) {
        if (it.key() == sock || !it->hello || !it->voice || !it->udpValid)
            continue;
        m_udp.writeDatagram(data, it->udpAddr, it->udpPort);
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
        if (!p.hello)
            continue;
        users.append(QJsonObject{{QStringLiteral("id"), int(p.id)},
                                 {QStringLiteral("name"), p.name},
                                 {QStringLiteral("voice"), p.voice}});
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
