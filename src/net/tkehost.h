#ifndef TKEHOST_H
#define TKEHOST_H

#include <QByteArray>
#include <QHash>
#include <QHostAddress>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QTcpServer>
#include <QUdpSocket>

class QNetworkDatagram;
class QTcpSocket;

// Sohbeti başlatan kişinin uygulamasındaki sunucu rolü.
// Kendi istemcisi de dahil herkes buraya TCP ile bağlanır (metin, kullanıcı listesi).
// Ses paketleri aynı port numarasında UDP ile gelir ve host tarafından diğer ses
// katılımcılarına olduğu gibi iletilir (relay).
class TkeHost : public QObject
{
    Q_OBJECT

public:
    explicit TkeHost(QObject *parent = nullptr);
    ~TkeHost() override;

    bool start(quint16 port);
    void stop();

    // Boş değilse katılmak için bu şifre gerekir. start()'tan önce ayarla.
    void setPassword(const QString &password) { m_password = password; }

    bool isListening() const { return m_server.isListening(); }
    QString errorString() const { return m_error; }

private slots:
    void onNewConnection();
    void onReadyRead();
    void onDisconnected();
    void onUdpReadyRead();

private:
    struct Peer {
        QByteArray buffer;
        QString name;
        bool hello = false;
        QByteArray nonce;       // şifre kanıtı için bu bağlantıya özel rastgele değer (hex)

        quint16 id = 0;
        quint32 token = 0;      // UDP kaydını doğrulamak için
        bool voice = false;     // ses odasında mı
        bool udpValid = false;  // UDP adresi kayıtlı mı
        QHostAddress udpAddr;
        quint16 udpPort = 0;
    };

    void handleLine(QTcpSocket *sock, const QByteArray &line);
    void handleDatagram(const QNetworkDatagram &dg);
    void send(QTcpSocket *sock, const QJsonObject &obj);
    void broadcast(const QJsonObject &obj);
    void broadcastUsers();
    void broadcastSystem(const QString &text);
    QString uniqueName(const QString &wanted) const;
    bool isLockedOut(const QString &addr);
    void recordAuthFailure(const QString &addr);

    QTcpServer m_server;
    QUdpSocket m_udp;
    QString m_error;
    QString m_password;
    QHash<QString, QList<qint64>> m_authFailures; // adres -> yanlış deneme zamanları (ms)
    QHash<QTcpSocket *, Peer> m_peers;
    QHash<quint16, QTcpSocket *> m_byId;
    quint16 m_nextId = 1;
};

#endif // TKEHOST_H
