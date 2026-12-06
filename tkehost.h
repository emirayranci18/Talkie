#ifndef TKEHOST_H
#define TKEHOST_H

#include <QByteArray>
#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QTcpServer>

class QTcpSocket;

// Sohbeti başlatan kişinin uygulamasındaki sunucu rolü.
// Kendi istemcisi de dahil herkes buraya TCP ile bağlanır.
class TkeHost : public QObject
{
    Q_OBJECT

public:
    explicit TkeHost(QObject *parent = nullptr);
    ~TkeHost() override;

    bool start(quint16 port);
    void stop();

    bool isListening() const { return m_server.isListening(); }
    QString errorString() const { return m_server.errorString(); }

private slots:
    void onNewConnection();
    void onReadyRead();
    void onDisconnected();

private:
    struct Peer {
        QByteArray buffer;
        QString name;
        bool hello = false;
    };

    void handleLine(QTcpSocket *sock, const QByteArray &line);
    void send(QTcpSocket *sock, const QJsonObject &obj);
    void broadcast(const QJsonObject &obj);
    void broadcastUsers();
    void broadcastSystem(const QString &text);
    QString uniqueName(const QString &wanted) const;

    QTcpServer m_server;
    QHash<QTcpSocket *, Peer> m_peers;
};

#endif // TKEHOST_H
