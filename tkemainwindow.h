#ifndef TKEMAINWINDOW_H
#define TKEMAINWINDOW_H

#include <QMainWindow>

class TkeClient;
class TkeHost;
class TkeMessageModel;

QT_BEGIN_NAMESPACE
namespace Ui {
class TkeMainWindow;
}
QT_END_NAMESPACE

// Arayüz düzeni tkemainwindow.ui içinde (Qt Designer'da düzenlenir).
// Mesaj listesi, tema (QSS) ve ağ bağlantıları burada kodla bağlanır.
class TkeMainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit TkeMainWindow(QWidget *parent = nullptr);
    ~TkeMainWindow() override;

private slots:
    void startHosting();
    void joinSession();
    void leaveSession();
    void sendMessage();

private:
    void connectClientSignals();
    void beginSession(const QString &status);
    void endSession(const QString &status);
    void appendMessage(const QString &sender, const QString &text, qint64 ts, bool system);
    QString userName() const;
    QString localAddresses(quint16 port) const;

    Ui::TkeMainWindow *ui;
    TkeHost *m_host = nullptr;
    TkeClient *m_client = nullptr;
    TkeMessageModel *m_model = nullptr;
    bool m_active = false;
};

#endif // TKEMAINWINDOW_H
