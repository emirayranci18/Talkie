#ifndef TKEMAINWINDOW_H
#define TKEMAINWINDOW_H

#include <QMainWindow>

class QLabel;
class QLineEdit;
class QListView;
class QListWidget;
class QPushButton;
class QSpinBox;
class TkeClient;
class TkeHost;
class TkeMessageModel;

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
    void buildUi();
    void connectClientSignals();
    void beginSession(const QString &status);
    void endSession(const QString &status);
    void appendMessage(const QString &sender, const QString &text, qint64 ts, bool system);
    QString userName() const;
    QString localAddresses(quint16 port) const;

    TkeHost *m_host = nullptr;
    TkeClient *m_client = nullptr;
    TkeMessageModel *m_model = nullptr;
    bool m_active = false;

    QLineEdit *m_nameEdit = nullptr;
    QLineEdit *m_addrEdit = nullptr;
    QSpinBox *m_portSpin = nullptr;
    QPushButton *m_hostBtn = nullptr;
    QPushButton *m_joinBtn = nullptr;
    QPushButton *m_leaveBtn = nullptr;
    QLabel *m_statusLabel = nullptr;
    QListWidget *m_userList = nullptr;
    QListView *m_view = nullptr;
    QLineEdit *m_input = nullptr;
    QPushButton *m_sendBtn = nullptr;
};

#endif // TKEMAINWINDOW_H
