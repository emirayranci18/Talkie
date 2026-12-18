#ifndef TKECLIENT_H
#define TKECLIENT_H

#include <QByteArray>
#include <QList>
#include <QObject>
#include <QString>
#include <QTcpSocket>

// Sohbetteki bir kullanıcı (host'un gönderdiği liste girdisi).
struct TkeUserInfo {
    quint16 id = 0;
    QString name;
    bool inVoice = false;
};

// Bir sohbete (host'a) bağlanan taraf. Host da kendi sunucusuna bunu kullanarak bağlanır.
class TkeClient : public QObject
{
    Q_OBJECT

public:
    explicit TkeClient(QObject *parent = nullptr);

    void connectToHost(const QString &host, quint16 port, const QString &name,
                       const QString &password = QString());
    void disconnectFromHost();
    void sendChat(const QString &text);
    void setVoiceActive(bool on); // ses odasına katıldığını / ayrıldığını host'a bildirir

    bool isConnected() const { return m_socket.state() == QAbstractSocket::ConnectedState; }
    QString hostName() const { return m_host; }
    quint16 port() const { return m_port; }
    quint16 selfId() const { return m_selfId; }
    quint32 voiceToken() const { return m_token; }

signals:
    void connected();
    void disconnected();
    void errorOccurred(const QString &message);
    void denied(const QString &reason); // host katılmana izin vermedi (örn. şifre yanlış)
    void welcomed(const QString &assignedName, quint16 id, quint32 voiceToken);
    void chatReceived(const QString &from, const QString &text, qint64 timestampMs);
    void systemMessage(const QString &text, qint64 timestampMs);
    void usersChanged(const QList<TkeUserInfo> &users);

private slots:
    void onConnected();
    void onReadyRead();
    void onError();

private:
    void handleLine(const QByteArray &line);

    QTcpSocket m_socket;
    QByteArray m_buffer;
    QString m_name;
    QString m_password;
    QString m_host;
    quint16 m_port = 0;
    quint16 m_selfId = 0;
    quint32 m_token = 0;
};

#endif // TKECLIENT_H
