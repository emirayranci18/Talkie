#include "tkemainwindow.h"
#include "./ui_tkemainwindow.h"
#include "audio/tkenotifier.h"
#include "audio/tkevoiceengine.h"
#include "core/tkeprotocol.h"
#include "model/tkemessagemodel.h"
#include "net/tkeclient.h"
#include "net/tkehost.h"
#include "net/tkeupdatechecker.h"
#include "net/tkeupnp.h"
#include "tkeglass.h"
#include "tkemessagedelegate.h"
#include "tkeicons.h"
#include "tkesettingsdialog.h"
#include "tketitlebar.h"
#include "tketheme.h"
#include "tkeuserdelegate.h"

#include <QAbstractSocket>
#include <QBrush>
#include <QHostAddress>
#include <QAudioDevice>
#include <QDesktopServices>
#include <QListWidgetItem>
#include <QMediaDevices>
#include <QSettings>
#include <QNetworkInterface>
#include <QScrollBar>
#include <QStyle>
#include <QTimer>

namespace {

} // namespace

TkeMainWindow::TkeMainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::TkeMainWindow)
    , m_host(new TkeHost(this))
    , m_client(new TkeClient(this))
    , m_model(new TkeMessageModel(this))
    , m_voice(new TkeVoiceEngine(this))
    , m_upnp(new TkeUpnp(this))
    , m_notifier(new TkeNotifier(this))
{
    // Çerçevesiz, şeffaf zeminli pencere: çerçeveyi ve yuvarlak köşeleri kendimiz çiziyoruz
    setWindowFlag(Qt::FramelessWindowHint, true);
    setAttribute(Qt::WA_TranslucentBackground, true);
    ui->setupUi(this);
    ui->centralwidget->setResizable(true);
    ui->rootLayout->setContentsMargins(16, 0, 16, 16); // üst boşluğu başlık çubuğu veriyor
    ui->titleBar->setTitle(QStringLiteral("Talkie"));
    connect(ui->titleBar, &TkeTitleBar::minimizeRequested, this, &QWidget::showMinimized);
    connect(ui->titleBar, &TkeTitleBar::maximizeToggleRequested, this, [this] {
        if (isMaximized())
            showNormal();
        else
            showMaximized();
    });
    connect(ui->titleBar, &TkeTitleBar::closeRequested, this, &QWidget::close);
    connect(ui->titleBar, &TkeTitleBar::updateClicked, this,
            [](const QUrl &url) { QDesktopServices::openUrl(url); });
    setStyleSheet(TkeTheme::current().styleSheet());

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
    connect(ui->muteBtn, &QPushButton::toggled, this, [this](bool muted) { updateMicButton(muted); });
    // Ses yalnızca kullanıcı tıklayınca (programatik sıfırlamada değil) çalsın.
    connect(ui->muteBtn, &QPushButton::clicked, this, [this](bool muted) {
        m_notifier->play(muted ? TkeNotifier::MicOff : TkeNotifier::MicOn);
    });
    ui->muteBtn->setShortcut(QKeySequence(QStringLiteral("Ctrl+M")));
    updateMicButton(false);
    connect(ui->deafenBtn, &QPushButton::toggled, this, [this](bool on) {
        m_voice->setDeafened(on);
        // Kulağı kapatan mikrofonu da kapatmış olur; sustur düğmesini de buna göre göster.
        ui->muteBtn->setEnabled(m_active && !on);
    });

    connect(m_voice, &TkeVoiceEngine::speakingChanged, this, [this](quint16 id, bool speaking) {
        if (speaking)
            m_speaking.insert(id);
        else
            m_speaking.remove(id);
        refreshUserList();
        // Konuşan varken liste ~15 fps yeniden çizilir (halka ve çubuklar hareket etsin); yoksa durur.
        if (m_speaking.isEmpty())
            m_speakAnim->stop();
        else if (!m_speakAnim->isActive())
            m_speakAnim->start();
    });
    connect(m_voice, &TkeVoiceEngine::errorMessage, this,
            [this](const QString &msg) { ui->status->setText(msg); });
    connect(m_upnp, &TkeUpnp::finished, this, [this](const TkeUpnpResult &r) {
        if (m_active)
            ui->status->setText(m_hostStatus + QLatin1Char('\n') + r.message);
    });

    m_settings = new TkeSettingsDialog(m_voice, this);
    ui->settingsBtn->setIcon(tkeGearIcon(TkeTheme::current().text));
    ui->settingsBtn->setIconSize(QSize(18, 18));
    connect(ui->settingsBtn, &QPushButton::clicked, this, [this] {
        m_settings->show();
        m_settings->raise();
        m_settings->activateWindow();
    });

    ui->userList->setItemDelegate(new TkeUserDelegate(ui->userList));
    m_speakAnim = new QTimer(this);
    m_speakAnim->setInterval(66);
    connect(m_speakAnim, &QTimer::timeout, ui->userList->viewport(), qOverload<>(&QWidget::update));

    // Son kullanılan ad ve adres hatırlanır (şifre asla kaydedilmez).
    QSettings prefs;
    ui->nameEdit->setText(prefs.value(QStringLiteral("session/name"), ui->nameEdit->text()).toString());
    ui->addrEdit->setText(prefs.value(QStringLiteral("session/address")).toString());
    restoreGeometry(prefs.value(QStringLiteral("ui/geometry")).toByteArray());
    applyWindowChrome();

    // Yeni sürüm denetimi: açılıştan kısa süre sonra ve sonra 6 saatte bir (Ayarlar'dan kapatılabilir)
    m_updater = new TkeUpdateChecker(this);
    connect(m_updater, &TkeUpdateChecker::updateAvailable, this,
            [this](const QString &version, const QUrl &url) { ui->titleBar->showUpdate(version, url); });
    QTimer::singleShot(5000, m_updater, &TkeUpdateChecker::check);
    auto *recheck = new QTimer(this);
    recheck->setInterval(6 * 60 * 60 * 1000);
    connect(recheck, &QTimer::timeout, m_updater, &TkeUpdateChecker::check);
    recheck->start();

    connectClientSignals();
    endSession(QStringLiteral("Bir sohbet başlat ya da mevcut bir sohbete katıl."));
}

void TkeMainWindow::applyWindowChrome()
{
    // Tam ekranda gölge payı ve yuvarlak köşe kalkar; normalde pencere şeffaf kenarlı ve yuvarlak.
    const bool full = isMaximized() || isFullScreen();
    const TkeTheme &theme = TkeTheme::current();
    const int shadow = full ? 0 : theme.windowShadow;
    ui->centralwidget->setChrome(shadow, full ? 0 : theme.radiusWindow);
    ui->windowLayout->setContentsMargins(shadow, shadow, shadow, shadow);
    ui->titleBar->setMaximized(full);
}

void TkeMainWindow::changeEvent(QEvent *event)
{
    QMainWindow::changeEvent(event);
    if (event->type() == QEvent::WindowStateChange)
        applyWindowChrome();
}

TkeMainWindow::~TkeMainWindow()
{
    QSettings().setValue(QStringLiteral("ui/geometry"), saveGeometry());
    m_upnp->closeBlocking(); // router'daki yönlendirmeyi kapanırken geri al
    m_voice->stop();
    m_client->disconnectFromHost();
    m_host->stop();
    delete ui;
}

void TkeMainWindow::connectClientSignals()
{
    connect(m_client, &TkeClient::welcomed, this, [this](const QString &name, quint16, quint32) {
        m_selfName = name;
        ui->chatInput->setFocus();
    });
    connect(m_client, &TkeClient::chatReceived, this,
            [this](const QString &from, const QString &text, qint64 ts) {
                appendMessage(from, text, ts, false);
                // Pencere öndeyken mesajı zaten görüyorsun; yalnızca arka plandayken ses çal.
                if (from != m_selfName && !isActiveWindow())
                    m_notifier->play(TkeNotifier::Message);
            });
    connect(m_client, &TkeClient::systemMessage, this,
            [this](const QString &text, qint64 ts) {
                appendMessage({}, text, ts, true);
                // Host "<ad> katıldı / ayrıldı / sese katıldı / sesten ayrıldı" der; kendimizi sayma.
                if (!m_selfName.isEmpty()) {
                    // Tam eşleşme: "Ali" için "Ali Veli katıldı" susturulmasın.
                    static const QStringList kSuffixes = {
                        QStringLiteral(" katıldı"), QStringLiteral(" ayrıldı"),
                        QStringLiteral(" sese katıldı"), QStringLiteral(" sesten ayrıldı")};
                    for (const QString &suffix : kSuffixes) {
                        if (text == m_selfName + suffix)
                            return;
                    }
                }
                if (text.endsWith(QStringLiteral(" sese katıldı")))
                    m_notifier->play(TkeNotifier::VoiceJoin);
                else if (text.endsWith(QStringLiteral(" sesten ayrıldı")))
                    m_notifier->play(TkeNotifier::VoiceLeave);
                else if (text.endsWith(QStringLiteral(" katıldı")))
                    m_notifier->play(TkeNotifier::Join);
                else if (text.endsWith(QStringLiteral(" ayrıldı")))
                    m_notifier->play(TkeNotifier::Leave);
            });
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
    const quint16 port = TkeSettingsDialog::savedPort();
    const QString password = ui->passEdit->text();
    m_host->setPassword(password);
    if (!m_host->start(port)) {
        ui->status->setText(QStringLiteral("Sunucu başlatılamadı: ") + m_host->errorString());
        return;
    }

    QSettings().setValue(QStringLiteral("session/name"), userName());
    m_model->clear();
    m_hostStatus = QStringLiteral("Sohbet açık. Aynı ağdaki arkadaşların bu adreslerden katılabilir:\n")
                   + localAddresses(port);
    if (!password.isEmpty())
        m_hostStatus += QStringLiteral("\nŞifreli oda: arkadaşların şifreyi de yazmalı.");
    beginSession(m_hostStatus);
    m_client->connectToHost(QStringLiteral("127.0.0.1"), port, userName(), password);

    if (TkeSettingsDialog::savedUpnp()) {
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

    // "adres:port" yazılabilir; yazılmazsa Ayarlar'daki port kullanılır.
    QString host = addr;
    quint16 port = TkeSettingsDialog::savedPort();
    const int colon = addr.lastIndexOf(QLatin1Char(':'));
    if (colon > 0 && addr.count(QLatin1Char(':')) == 1) {
        bool ok = false;
        const int p = addr.mid(colon + 1).toInt(&ok);
        if (!ok || p < 1 || p > 65535) {
            ui->status->setText(QStringLiteral("Port geçersiz (1-65535)."));
            return;
        }
        host = addr.left(colon);
        port = quint16(p);
    }

    QSettings prefs;
    prefs.setValue(QStringLiteral("session/name"), userName());
    prefs.setValue(QStringLiteral("session/address"), addr);
    m_model->clear();
    beginSession(QStringLiteral("Bağlanılıyor: ") + addr);
    m_client->connectToHost(host, port, userName(), ui->passEdit->text());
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
        m_notifier->play(TkeNotifier::VoiceLeave);
        return;
    }

    m_client->setVoiceActive(true); // TCP: host seni ses listesine alır
    if (!m_voice->start(m_client->hostName(), m_client->port(), m_client->selfId(),
                        m_client->voiceToken())) {
        m_client->setVoiceActive(false);
        return; // hata mesajı errorMessage sinyaliyle durum satırına yazıldı
    }
    setVoiceUi(true);
    m_notifier->play(TkeNotifier::VoiceJoin);
}

void TkeMainWindow::updateMicButton(bool muted)
{
    ui->muteBtn->setText(muted ? QStringLiteral("Kapalı") : QStringLiteral("Mikrofon"));
    ui->muteBtn->setIcon(tkeMicIcon(TkeTheme::current().text, muted));
    ui->muteBtn->setIconSize(QSize(18, 18));
    ui->muteBtn->setToolTip(muted ? QStringLiteral("Mikrofon kapalı: açmak için tıkla (Ctrl+M)")
                                  : QStringLiteral("Mikrofonu kapat (Ctrl+M)"));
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
        auto *item = new QListWidgetItem(u.name);
        item->setData(TkeUserDelegate::InVoiceRole, u.inVoice);
        item->setData(TkeUserDelegate::SpeakingRole, m_speaking.contains(u.id));
        ui->userList->addItem(item);
    }
}

void TkeMainWindow::beginSession(const QString &status)
{
    m_active = true;
    ui->status->setText(status);
    ui->connectPanel->hide();
    ui->sessionPanel->show();
    ui->muteBtn->setEnabled(true);
    m_settings->setSessionActive(true);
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
    m_selfName.clear();
    if (m_speakAnim)
        m_speakAnim->stop();
    ui->muteBtn->setChecked(false); // yeni sohbette mikrofon açık başlar

    ui->status->setText(status);
    ui->connectPanel->show();
    ui->sessionPanel->hide();
    m_settings->setSessionActive(false);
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
