#ifndef TKECLIENT_H
#define TKECLIENT_H

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTcpSocket>

// Bir sohbete (host'a) bağlanan taraf. Host da kendi sunucusuna bunu kullanarak bağlanır.
class TkeClient : public QObject
{
    Q_OBJECT

public:
    explicit TkeClient(QObject *parent = nullptr);

    void connectToHost(const QString &host, quint16 port, const QString &name);
    void disconnectFromHost();
    void sendChat(const QString &text);

    bool isConnected() const { return m_socket.state() == QAbstractSocket::ConnectedState; }

signals:
    void connected();
    void disconnected();
    void errorOccurred(const QString &message);
    void welcomed(const QString &assignedName);
    void chatReceived(const QString &from, const QString &text, qint64 timestampMs);
    void systemMessage(const QString &text, qint64 timestampMs);
    void usersChanged(const QStringList &users);

private slots:
    void onConnected();
    void onReadyRead();
    void onError();

private:
    void handleLine(const QByteArray &line);

    QTcpSocket m_socket;
    QByteArray m_buffer;
    QString m_name;
};

#endif // TKECLIENT_H
