#include "tkemainwindow.h"
#include "./ui_tkemainwindow.h"
#include "tkeclient.h"
#include "tkehost.h"
#include "tkemessagedelegate.h"
#include "tkemessagemodel.h"
#include "tkeprotocol.h"

#include <QAbstractSocket>
#include <QHostAddress>
#include <QNetworkInterface>
#include <QScrollBar>
#include <QTimer>

namespace {

// Tema burada, düzen .ui'de. Seçiciler .ui'deki nesne adlarına bağlı
// (sidebar, brand, status, header, headerBar, chatInput, hostBtn, sendBtn, leaveBtn).
const char *kStyleSheet = R"(
QWidget { background: #313338; color: #dbdee1; font-size: 10pt; }
QFrame#sidebar { background: #2b2d31; }
QLabel { background: transparent; }
QFrame#sidebar QLabel { color: #949ba4; font-size: 8pt; font-weight: 700; }
QFrame#sidebar QLabel#brand { font-size: 20pt; font-weight: 700; color: #ffffff; }
QFrame#sidebar QLabel#status { color: #949ba4; font-size: 10pt; font-weight: 400; }
QLabel#header { font-size: 11pt; font-weight: 600; color: #ffffff; padding: 12px 16px; }
QFrame#headerBar { border-bottom: 1px solid #26282c; }
QLineEdit, QSpinBox {
    background: #1e1f22; border: 1px solid transparent; border-radius: 6px;
    padding: 7px 10px; selection-background-color: #5865f2;
}
QLineEdit:focus, QSpinBox:focus { border: 1px solid #5865f2; }
QLineEdit:disabled, QSpinBox:disabled { color: #6d6f78; }
QLineEdit#chatInput { background: #383a40; border-radius: 8px; padding: 10px 14px; }
QPushButton {
    background: #4e5058; color: #ffffff; border: none; border-radius: 6px; padding: 8px 14px;
}
QPushButton:hover { background: #6d6f78; }
QPushButton:disabled { background: #3a3c41; color: #7a7d85; }
QPushButton#hostBtn, QPushButton#sendBtn { background: #5865f2; }
QPushButton#hostBtn:hover, QPushButton#sendBtn:hover { background: #4752c4; }
QPushButton#hostBtn:disabled, QPushButton#sendBtn:disabled { background: #3a3f7a; color: #8b90c0; }
QPushButton#leaveBtn { background: #da373c; }
QPushButton#leaveBtn:hover { background: #a12828; }
QListWidget, QListView { background: transparent; border: none; outline: none; }
QListWidget::item { padding: 6px 8px; border-radius: 6px; }
QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
QScrollBar::handle:vertical { background: #1a1b1e; border-radius: 4px; min-height: 30px; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }
)";

} // namespace

TkeMainWindow::TkeMainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::TkeMainWindow)
    , m_host(new TkeHost(this))
    , m_client(new TkeClient(this))
    , m_model(new TkeMessageModel(this))
{
    ui->setupUi(this);
    setStyleSheet(QString::fromUtf8(kStyleSheet));

    ui->nameEdit->setText(qEnvironmentVariable("USERNAME", QStringLiteral("Misafir")));

    ui->messageView->setModel(m_model);
    ui->messageView->setItemDelegate(new TkeMessageDelegate(ui->messageView));
    ui->messageView->setMouseTracking(true);

    connect(ui->hostBtn, &QPushButton::clicked, this, &TkeMainWindow::startHosting);
    connect(ui->joinBtn, &QPushButton::clicked, this, &TkeMainWindow::joinSession);
    connect(ui->leaveBtn, &QPushButton::clicked, this, &TkeMainWindow::leaveSession);
    connect(ui->sendBtn, &QPushButton::clicked, this, &TkeMainWindow::sendMessage);
    connect(ui->chatInput, &QLineEdit::returnPressed, this, &TkeMainWindow::sendMessage);
    connect(ui->addrEdit, &QLineEdit::returnPressed, this, &TkeMainWindow::joinSession);
    connectClientSignals();

    endSession(QStringLiteral("Bir sohbet başlat ya da mevcut bir sohbete katıl."));
}

TkeMainWindow::~TkeMainWindow()
{
    m_client->disconnectFromHost();
    m_host->stop();
    delete ui;
}

void TkeMainWindow::connectClientSignals()
{
    connect(m_client, &TkeClient::welcomed, this, [this](const QString &) {
        ui->chatInput->setFocus();
    });
    connect(m_client, &TkeClient::chatReceived, this,
            [this](const QString &from, const QString &text, qint64 ts) {
                appendMessage(from, text, ts, false);
            });
    connect(m_client, &TkeClient::systemMessage, this,
            [this](const QString &text, qint64 ts) { appendMessage({}, text, ts, true); });
    connect(m_client, &TkeClient::usersChanged, this, [this](const QStringList &users) {
        ui->userList->clear();
        ui->userList->addItems(users);
    });
    connect(m_client, &TkeClient::disconnected, this,
            [this] { endSession(QStringLiteral("Bağlantı kesildi.")); });
    connect(m_client, &TkeClient::errorOccurred, this, [this](const QString &msg) {
        endSession(QStringLiteral("Bağlantı hatası: ") + msg);
    });
}

QString TkeMainWindow::userName() const
{
    const QString n = ui->nameEdit->text().simplified();
    return n.isEmpty() ? QStringLiteral("Misafir") : n;
}

QString TkeMainWindow::localAddresses(quint16 port) const
{
    QStringList lines;
    const auto addrs = QNetworkInterface::allAddresses();
    for (const QHostAddress &a : addrs) {
        if (a.protocol() == QAbstractSocket::IPv4Protocol && !a.isLoopback())
            lines << QStringLiteral("%1:%2").arg(a.toString()).arg(port);
    }
    return lines.join(QLatin1Char('\n'));
}

void TkeMainWindow::startHosting()
{
    const quint16 port = quint16(ui->portSpin->value());
    if (!m_host->start(port)) {
        ui->status->setText(QStringLiteral("Sunucu başlatılamadı: ") + m_host->errorString());
        return;
    }

    m_model->clear();
    beginSession(QStringLiteral("Sohbet açık. Arkadaşların bu adreslerden katılabilir:\n")
                 + localAddresses(port));
    m_client->connectToHost(QStringLiteral("127.0.0.1"), port, userName());
}

void TkeMainWindow::joinSession()
{
    const QString addr = ui->addrEdit->text().trimmed();
    if (addr.isEmpty()) {
        ui->status->setText(QStringLiteral("Katılmak için sunucu adresini yaz."));
        ui->addrEdit->setFocus();
        return;
    }

    m_model->clear();
    beginSession(QStringLiteral("Bağlanılıyor: ") + addr);
    m_client->connectToHost(addr, quint16(ui->portSpin->value()), userName());
}

void TkeMainWindow::leaveSession()
{
    endSession(QStringLiteral("Sohbetten ayrıldın."));
}

void TkeMainWindow::sendMessage()
{
    const QString text = ui->chatInput->text().trimmed();
    if (text.isEmpty() || !m_client->isConnected())
        return;
    m_client->sendChat(text);
    ui->chatInput->clear();
}

void TkeMainWindow::beginSession(const QString &status)
{
    m_active = true;
    ui->status->setText(status);
    ui->hostBtn->hide();
    ui->joinBtn->hide();
    ui->leaveBtn->show();
    ui->nameEdit->setEnabled(false);
    ui->addrEdit->setEnabled(false);
    ui->portSpin->setEnabled(false);
    ui->chatInput->setEnabled(true);
    ui->sendBtn->setEnabled(true);
}

// Birden fazla yoldan (ayrıl, bağlantı kopması, hata) çağrılabilir; tekrar çağrılması zararsız.
void TkeMainWindow::endSession(const QString &status)
{
    const bool wasActive = m_active;
    m_active = false;
    if (wasActive) {
        m_client->disconnectFromHost();
        m_host->stop();
    }

    ui->status->setText(status);
    ui->hostBtn->show();
    ui->joinBtn->show();
    ui->leaveBtn->hide();
    ui->nameEdit->setEnabled(true);
    ui->addrEdit->setEnabled(true);
    ui->portSpin->setEnabled(true);
    ui->chatInput->setEnabled(false);
    ui->sendBtn->setEnabled(false);
    ui->chatInput->clear();
    ui->userList->clear();
}

void TkeMainWindow::appendMessage(const QString &sender, const QString &text, qint64 ts,
                                  bool system)
{
    QScrollBar *bar = ui->messageView->verticalScrollBar();
    const bool atBottom = bar->value() >= bar->maximum() - 40;

    m_model->append(sender, text, ts, system);

    if (atBottom)
        QTimer::singleShot(0, ui->messageView, &QListView::scrollToBottom);
}
