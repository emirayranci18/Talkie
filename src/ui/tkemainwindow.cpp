#include "tkemainwindow.h"
#include "./ui_tkemainwindow.h"
#include "audio/tkevoiceengine.h"
#include "core/tkeprotocol.h"
#include "model/tkemessagemodel.h"
#include "net/tkeclient.h"
#include "net/tkehost.h"
#include "net/tkeupnp.h"
#include "tkemessagedelegate.h"

#include <QAbstractSocket>
#include <QBrush>
#include <QHostAddress>
#include <QListWidgetItem>
#include <QNetworkInterface>
#include <QScrollBar>
#include <QStyle>
#include <QTimer>

namespace {

// Tema burada, düzen .ui'de. Seçiciler .ui'deki nesne adlarına bağlı
// (sidebar, brand, status, header, headerBar, chatInput, hostBtn, sendBtn, leaveBtn, voiceBtn).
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
QPushButton:checked { background: #da373c; }
QPushButton#hostBtn, QPushButton#sendBtn { background: #5865f2; }
QPushButton#hostBtn:hover, QPushButton#sendBtn:hover { background: #4752c4; }
QPushButton#hostBtn:disabled, QPushButton#sendBtn:disabled { background: #3a3f7a; color: #8b90c0; }
QPushButton#leaveBtn { background: #da373c; }
QPushButton#leaveBtn:hover { background: #a12828; }
QPushButton#voiceBtn { background: #248046; }
QPushButton#voiceBtn:hover { background: #1a6334; }
QPushButton#voiceBtn:disabled { background: #3a3c41; color: #7a7d85; }
QPushButton#voiceBtn[inVoice="true"] { background: #4e5058; }
QPushButton#voiceBtn[inVoice="true"]:hover { background: #6d6f78; }
QFrame#sidebar QCheckBox { background: transparent; color: #dbdee1; }
QListWidget, QListView { background: transparent; border: none; outline: none; }
QListWidget::item { padding: 6px 8px; border-radius: 6px; }
QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
QScrollBar::handle:vertical { background: #1a1b1e; border-radius: 4px; min-height: 30px; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }
)";

const QColor kSpeakingColor(0x3b, 0xa5, 0x5d);
const QColor kInVoiceColor(0xdb, 0xde, 0xe1);
const QColor kTextOnlyColor(0x94, 0x9b, 0xa4);

} // namespace

TkeMainWindow::TkeMainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::TkeMainWindow)
    , m_host(new TkeHost(this))
    , m_client(new TkeClient(this))
    , m_model(new TkeMessageModel(this))
    , m_voice(new TkeVoiceEngine(this))
    , m_upnp(new TkeUpnp(this))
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
    connect(ui->passEdit, &QLineEdit::returnPressed, this, [this] {
        if (!ui->addrEdit->text().trimmed().isEmpty())
            joinSession();
    });
    connect(ui->voiceBtn, &QPushButton::clicked, this, &TkeMainWindow::toggleVoice);

    connect(ui->muteBtn, &QPushButton::toggled, m_voice, &TkeVoiceEngine::setMuted);
    connect(ui->deafenBtn, &QPushButton::toggled, this, [this](bool on) {
        m_voice->setDeafened(on);
        // Kulağı kapatan mikrofonu da kapatmış olur; sustur düğmesini de buna göre göster.
        ui->muteBtn->setEnabled(m_inVoice && !on);
    });

    connect(m_voice, &TkeVoiceEngine::speakingChanged, this, [this](quint16 id, bool speaking) {
        if (speaking)
            m_speaking.insert(id);
        else
            m_speaking.remove(id);
        refreshUserList();
    });
    connect(m_voice, &TkeVoiceEngine::errorMessage, this,
            [this](const QString &msg) { ui->status->setText(msg); });
    connect(m_upnp, &TkeUpnp::finished, this, [this](const TkeUpnpResult &r) {
        if (m_active)
            ui->status->setText(m_hostStatus + QLatin1Char('\n') + r.message);
    });

    connectClientSignals();
    endSession(QStringLiteral("Bir sohbet başlat ya da mevcut bir sohbete katıl."));
}

TkeMainWindow::~TkeMainWindow()
{
    m_upnp->closeBlocking(); // router'daki yönlendirmeyi kapanırken geri al
    m_voice->stop();
    m_client->disconnectFromHost();
    m_host->stop();
    delete ui;
}

void TkeMainWindow::connectClientSignals()
{
    connect(m_client, &TkeClient::welcomed, this, [this](const QString &, quint16, quint32) {
        ui->chatInput->setFocus();
    });
    connect(m_client, &TkeClient::chatReceived, this,
            [this](const QString &from, const QString &text, qint64 ts) {
                appendMessage(from, text, ts, false);
            });
    connect(m_client, &TkeClient::systemMessage, this,
            [this](const QString &text, qint64 ts) { appendMessage({}, text, ts, true); });
    connect(m_client, &TkeClient::usersChanged, this, [this](const QList<TkeUserInfo> &users) {
        m_users = users;
        refreshUserList();
    });
    connect(m_client, &TkeClient::disconnected, this, [this] {
        if (m_active) // zaten kapanmış bir oturumun durum mesajını (örn. "şifre yanlış") ezme
            endSession(QStringLiteral("Bağlantı kesildi."));
    });
    connect(m_client, &TkeClient::denied, this, [this](const QString &reason) {
        endSession(QStringLiteral("Katılamadın: ") + reason);
    });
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
    const QString password = ui->passEdit->text();
    m_host->setPassword(password);
    if (!m_host->start(port)) {
        ui->status->setText(QStringLiteral("Sunucu başlatılamadı: ") + m_host->errorString());
        return;
    }

    m_model->clear();
    m_hostStatus = QStringLiteral("Sohbet açık. Aynı ağdaki arkadaşların bu adreslerden katılabilir:\n")
                   + localAddresses(port);
    if (!password.isEmpty())
        m_hostStatus += QStringLiteral("\nŞifreli oda: arkadaşların şifreyi de yazmalı.");
    beginSession(m_hostStatus);
    m_client->connectToHost(QStringLiteral("127.0.0.1"), port, userName(), password);

    if (ui->upnpCheck->isChecked()) {
        ui->status->setText(m_hostStatus + QStringLiteral("\nRouter'da port açılıyor..."));
        m_upnp->open(port, QStringLiteral("Talkie"));
    }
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
    m_client->connectToHost(addr, quint16(ui->portSpin->value()), userName(),
                            ui->passEdit->text());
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

void TkeMainWindow::toggleVoice()
{
    if (!m_active || !m_client->isConnected() || m_client->selfId() == 0)
        return; // host henüz kimlik vermedi

    if (m_inVoice) {
        m_voice->stop();
        m_client->setVoiceActive(false);
        setVoiceUi(false);
        return;
    }

    m_client->setVoiceActive(true); // TCP: host seni ses listesine alır
    if (!m_voice->start(m_client->hostName(), m_client->port(), m_client->selfId(),
                        m_client->voiceToken())) {
        m_client->setVoiceActive(false);
        return; // hata mesajı errorMessage sinyaliyle durum satırına yazıldı
    }
    setVoiceUi(true);
}

void TkeMainWindow::setVoiceUi(bool inVoice)
{
    m_inVoice = inVoice;
    ui->voiceBtn->setText(inVoice ? QStringLiteral("Sesten ayrıl") : QStringLiteral("Sese katıl"));
    ui->voiceBtn->setProperty("inVoice", inVoice);
    ui->voiceBtn->style()->unpolish(ui->voiceBtn); // dinamik özellik değişince QSS'i yenile
    ui->voiceBtn->style()->polish(ui->voiceBtn);

    if (!inVoice) {
        ui->muteBtn->setChecked(false);
        ui->deafenBtn->setChecked(false);
    }
    ui->muteBtn->setEnabled(inVoice && !ui->deafenBtn->isChecked());
    ui->deafenBtn->setEnabled(inVoice);
}

void TkeMainWindow::refreshUserList()
{
    ui->userList->clear();
    for (const TkeUserInfo &u : std::as_const(m_users)) {
        const bool speaking = m_speaking.contains(u.id);
        auto *item = new QListWidgetItem(
            (u.inVoice ? QStringLiteral("♪ ") : QStringLiteral("   ")) + u.name);
        item->setForeground(speaking ? kSpeakingColor
                            : u.inVoice ? kInVoiceColor
                                        : kTextOnlyColor);
        ui->userList->addItem(item);
    }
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
    ui->passEdit->setEnabled(false);
    ui->upnpCheck->setEnabled(false);
    ui->chatInput->setEnabled(true);
    ui->sendBtn->setEnabled(true);
    ui->voiceBtn->setEnabled(true);
}

// Birden fazla yoldan (ayrıl, bağlantı kopması, hata) çağrılabilir; tekrar çağrılması zararsız.
void TkeMainWindow::endSession(const QString &status)
{
    const bool wasActive = m_active;
    m_active = false;
    if (wasActive) {
        m_voice->stop();
        m_client->disconnectFromHost();
        m_host->stop();
        m_upnp->close(); // router'daki yönlendirmeyi kaldır
    }

    m_users.clear();
    m_speaking.clear();

    ui->status->setText(status);
    ui->hostBtn->show();
    ui->joinBtn->show();
    ui->leaveBtn->hide();
    ui->nameEdit->setEnabled(true);
    ui->addrEdit->setEnabled(true);
    ui->portSpin->setEnabled(true);
    ui->passEdit->setEnabled(true);
    ui->upnpCheck->setEnabled(true);
    ui->chatInput->setEnabled(false);
    ui->sendBtn->setEnabled(false);
    ui->voiceBtn->setEnabled(false);
    setVoiceUi(false);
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
