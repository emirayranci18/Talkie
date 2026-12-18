#ifndef TKEMAINWINDOW_H
#define TKEMAINWINDOW_H

#include <QList>
#include <QMainWindow>
#include <QSet>

#include "net/tkeclient.h" // TkeUserInfo

class TkeHost;
class TkeMessageModel;
class TkeNotifier;
class TkeSettingsDialog;
class TkeUpdateChecker;
class TkeUpnp;
class QTimer;
class TkeVoiceEngine;

QT_BEGIN_NAMESPACE
namespace Ui {
class TkeMainWindow;
}
QT_END_NAMESPACE

// Arayüz düzeni tkemainwindow.ui içinde (Qt Designer'da düzenlenir).
// Mesaj listesi, tema (QSS), ses motoru ve ağ bağlantıları burada kodla bağlanır.
class TkeMainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit TkeMainWindow(QWidget *parent = nullptr);
    ~TkeMainWindow() override;

protected:
    void changeEvent(QEvent *event) override;

private slots:
    void startHosting();
    void joinSession();
    void leaveSession();
    void sendMessage();
    void toggleVoice();

private:
    void connectClientSignals();
    void beginSession(const QString &status);
    void endSession(const QString &status);
    void setVoiceUi(bool inVoice);
    void updateMicButton(bool muted);
    void applyWindowChrome();
    void refreshUserList();
    void appendMessage(const QString &sender, const QString &text, qint64 ts, bool system);
    QString userName() const;
    QString localAddresses(quint16 port) const;

    Ui::TkeMainWindow *ui;
    TkeHost *m_host = nullptr;
    TkeClient *m_client = nullptr;
    TkeMessageModel *m_model = nullptr;
    TkeVoiceEngine *m_voice = nullptr;
    TkeUpnp *m_upnp = nullptr;
    TkeSettingsDialog *m_settings = nullptr;
    TkeNotifier *m_notifier = nullptr;
    TkeUpdateChecker *m_updater = nullptr;
    QTimer *m_speakAnim = nullptr;
    QString m_selfName; // host'un bana verdiği ad; kendi katılma/mesaj bildirimlerimizi susturmak için
    QString m_hostStatus; // "Sohbet açık..." metni; UPnP sonucu bunun altına eklenir
    bool m_active = false;
    bool m_inVoice = false;

    QList<TkeUserInfo> m_users;
    QSet<quint16> m_speaking;
};

#endif // TKEMAINWINDOW_H
