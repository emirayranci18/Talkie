#include "tkemainwindow.h"
#include "tkeclient.h"
#include "tkehost.h"
#include "tkemessagedelegate.h"
#include "tkemessagemodel.h"
#include "tkeprotocol.h"

#include <QAbstractSocket>
#include <QFrame>
#include <QHBoxLayout>
#include <QHostAddress>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QNetworkInterface>
#include <QPushButton>
#include <QScrollBar>
#include <QSpinBox>
#include <QTimer>
#include <QVBoxLayout>

namespace {

const char *kStyleSheet = R"(
QWidget { background: #313338; color: #dbdee1; font-size: 10pt; }
QFrame#sidebar { background: #2b2d31; }
QLabel { background: transparent; }
QLabel#brand { font-size: 20pt; font-weight: 700; color: #ffffff; }
QLabel#section { color: #949ba4; font-size: 8pt; font-weight: 700; }
QLabel#status { color: #949ba4; }
QLabel#header { font-size: 11pt; font-weight: 600; color: #ffffff; padding: 12px 16px; }
QFrame#headerBar { border-bottom: 1px solid #26282c; }
QLineEdit, QSpinBox {
    background: #1e1f22; border: 1px solid transparent; border-radius: 6px;
    padding: 7px 10px; selection-background-color: #5865f2;
}
QLineEdit:focus, QSpinBox:focus { border: 1px solid #5865f2; }
QLineEdit:disabled { color: #6d6f78; }
QFrame#inputBar { background: #313338; }
QLineEdit#chatInput { background: #383a40; border-radius: 8px; padding: 10px 14px; }
QPushButton {
    background: #4e5058; color: #ffffff; border: none; border-radius: 6px; padding: 8px 14px;
}
QPushButton:hover { background: #6d6f78; }
QPushButton:disabled { background: #3a3c41; color: #7a7d85; }
QPushButton#primary { background: #5865f2; }
QPushButton#primary:hover { background: #4752c4; }
QPushButton#primary:disabled { background: #3a3f7a; color: #8b90c0; }
QPushButton#danger { background: #da373c; }
QPushButton#danger:hover { background: #a12828; }
QListWidget, QListView { background: transparent; border: none; outline: none; }
QListWidget::item { padding: 6px 8px; border-radius: 6px; }
QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
QScrollBar::handle:vertical { background: #1a1b1e; border-radius: 4px; min-height: 30px; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }
)";

QLabel *makeSection(const QString &text)
{
    auto *l = new QLabel(text);
    l->setObjectName(QStringLiteral("section"));
    return l;
}

} // namespace

TkeMainWindow::TkeMainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_host(new TkeHost(this))
    , m_client(new TkeClient(this))
    , m_model(new TkeMessageModel(this))
{
    setWindowTitle(QStringLiteral("Talkie"));
    resize(1000, 680);
    setMinimumSize(720, 480);

    buildUi();
    connectClientSignals();
    endSession(QStringLiteral("Bir sohbet başlat ya da mevcut bir sohbete katıl."));
}

TkeMainWindow::~TkeMainWindow()
{
    m_client->disconnectFromHost();
    m_host->stop();
}

void TkeMainWindow::buildUi()
{
    setStyleSheet(QString::fromUtf8(kStyleSheet));

    auto *central = new QWidget;
    auto *root = new QHBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // ---- Sol panel
    auto *sidebar = new QFrame;
    sidebar->setObjectName(QStringLiteral("sidebar"));
    sidebar->setFixedWidth(270);
    auto *side = new QVBoxLayout(sidebar);
    side->setContentsMargins(16, 16, 16, 16);
    side->setSpacing(6);

    auto *brand = new QLabel(QStringLiteral("Talkie"));
    brand->setObjectName(QStringLiteral("brand"));
    side->addWidget(brand);
    side->addSpacing(8);

    side->addWidget(makeSection(QStringLiteral("KULLANICI ADI")));
    m_nameEdit = new QLineEdit(qEnvironmentVariable("USERNAME", QStringLiteral("Misafir")));
    m_nameEdit->setMaxLength(TkeProtocol::kMaxNameChars);
    side->addWidget(m_nameEdit);

    side->addSpacing(6);
    side->addWidget(makeSection(QStringLiteral("SUNUCU ADRESİ (KATILMAK İÇİN)")));
    m_addrEdit = new QLineEdit;
    m_addrEdit->setPlaceholderText(QStringLiteral("örn. 192.168.1.20"));
    side->addWidget(m_addrEdit);

    side->addWidget(makeSection(QStringLiteral("PORT")));
    m_portSpin = new QSpinBox;
    m_portSpin->setRange(1024, 65535);
    m_portSpin->setValue(TkeProtocol::kDefaultPort);
    m_portSpin->setButtonSymbols(QAbstractSpinBox::NoButtons);
    side->addWidget(m_portSpin);

    side->addSpacing(6);
    m_hostBtn = new QPushButton(QStringLiteral("Sohbet başlat"));
    m_hostBtn->setObjectName(QStringLiteral("primary"));
    m_joinBtn = new QPushButton(QStringLiteral("Katıl"));
    m_leaveBtn = new QPushButton(QStringLiteral("Ayrıl"));
    m_leaveBtn->setObjectName(QStringLiteral("danger"));
    side->addWidget(m_hostBtn);
    side->addWidget(m_joinBtn);
    side->addWidget(m_leaveBtn);

    m_statusLabel = new QLabel;
    m_statusLabel->setObjectName(QStringLiteral("status"));
    m_statusLabel->setWordWrap(true);
    m_statusLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    side->addWidget(m_statusLabel);

    side->addSpacing(10);
    side->addWidget(makeSection(QStringLiteral("ÇEVRİMİÇİ")));
    m_userList = new QListWidget;
    m_userList->setSelectionMode(QAbstractItemView::NoSelection);
    m_userList->setFocusPolicy(Qt::NoFocus);
    side->addWidget(m_userList, 1);

    root->addWidget(sidebar);

    // ---- Sağ panel (sohbet)
    auto *chat = new QWidget;
    auto *chatLay = new QVBoxLayout(chat);
    chatLay->setContentsMargins(0, 0, 0, 0);
    chatLay->setSpacing(0);

    auto *headerBar = new QFrame;
    headerBar->setObjectName(QStringLiteral("headerBar"));
    auto *headerLay = new QHBoxLayout(headerBar);
    headerLay->setContentsMargins(0, 0, 0, 0);
    auto *header = new QLabel(QStringLiteral("# genel"));
    header->setObjectName(QStringLiteral("header"));
    headerLay->addWidget(header);
    chatLay->addWidget(headerBar);

    m_view = new QListView;
    m_view->setModel(m_model);
    m_view->setItemDelegate(new TkeMessageDelegate(m_view));
    m_view->setSelectionMode(QAbstractItemView::NoSelection);
    m_view->setFocusPolicy(Qt::NoFocus);
    m_view->setResizeMode(QListView::Adjust);
    m_view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_view->setUniformItemSizes(false);
    m_view->setMouseTracking(true);
    chatLay->addWidget(m_view, 1);

    auto *inputBar = new QFrame;
    inputBar->setObjectName(QStringLiteral("inputBar"));
    auto *inputLay = new QHBoxLayout(inputBar);
    inputLay->setContentsMargins(16, 8, 16, 16);
    inputLay->setSpacing(8);
    m_input = new QLineEdit;
    m_input->setObjectName(QStringLiteral("chatInput"));
    m_input->setMaxLength(TkeProtocol::kMaxTextChars);
    inputLay->addWidget(m_input, 1);
    m_sendBtn = new QPushButton(QStringLiteral("Gönder"));
    m_sendBtn->setObjectName(QStringLiteral("primary"));
    inputLay->addWidget(m_sendBtn);
    chatLay->addWidget(inputBar);

    root->addWidget(chat, 1);
    setCentralWidget(central);

    connect(m_hostBtn, &QPushButton::clicked, this, &TkeMainWindow::startHosting);
    connect(m_joinBtn, &QPushButton::clicked, this, &TkeMainWindow::joinSession);
    connect(m_leaveBtn, &QPushButton::clicked, this, &TkeMainWindow::leaveSession);
    connect(m_sendBtn, &QPushButton::clicked, this, &TkeMainWindow::sendMessage);
    connect(m_input, &QLineEdit::returnPressed, this, &TkeMainWindow::sendMessage);
    connect(m_addrEdit, &QLineEdit::returnPressed, this, &TkeMainWindow::joinSession);
}

void TkeMainWindow::connectClientSignals()
{
    connect(m_client, &TkeClient::welcomed, this, [this](const QString &) {
        m_input->setFocus();
    });
    connect(m_client, &TkeClient::chatReceived, this,
            [this](const QString &from, const QString &text, qint64 ts) {
                appendMessage(from, text, ts, false);
            });
    connect(m_client, &TkeClient::systemMessage, this,
            [this](const QString &text, qint64 ts) { appendMessage({}, text, ts, true); });
    connect(m_client, &TkeClient::usersChanged, this, [this](const QStringList &users) {
        m_userList->clear();
        m_userList->addItems(users);
    });
    connect(m_client, &TkeClient::disconnected, this,
            [this] { endSession(QStringLiteral("Bağlantı kesildi.")); });
    connect(m_client, &TkeClient::errorOccurred, this, [this](const QString &msg) {
        endSession(QStringLiteral("Bağlantı hatası: ") + msg);
    });
}

QString TkeMainWindow::userName() const
{
    const QString n = m_nameEdit->text().simplified();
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
    const quint16 port = quint16(m_portSpin->value());
    if (!m_host->start(port)) {
        m_statusLabel->setText(QStringLiteral("Sunucu başlatılamadı: ") + m_host->errorString());
        return;
    }

    m_model->clear();
    beginSession(QStringLiteral("Sohbet açık. Arkadaşların bu adreslerden katılabilir:\n")
                 + localAddresses(port));
    m_client->connectToHost(QStringLiteral("127.0.0.1"), port, userName());
}

void TkeMainWindow::joinSession()
{
    const QString addr = m_addrEdit->text().trimmed();
    if (addr.isEmpty()) {
        m_statusLabel->setText(QStringLiteral("Katılmak için sunucu adresini yaz."));
        m_addrEdit->setFocus();
        return;
    }

    m_model->clear();
    beginSession(QStringLiteral("Bağlanılıyor: ") + addr);
    m_client->connectToHost(addr, quint16(m_portSpin->value()), userName());
}

void TkeMainWindow::leaveSession()
{
    endSession(QStringLiteral("Sohbetten ayrıldın."));
}

void TkeMainWindow::sendMessage()
{
    const QString text = m_input->text().trimmed();
    if (text.isEmpty() || !m_client->isConnected())
        return;
    m_client->sendChat(text);
    m_input->clear();
}

void TkeMainWindow::beginSession(const QString &status)
{
    m_active = true;
    m_statusLabel->setText(status);
    m_hostBtn->hide();
    m_joinBtn->hide();
    m_leaveBtn->show();
    m_nameEdit->setEnabled(false);
    m_addrEdit->setEnabled(false);
    m_portSpin->setEnabled(false);
    m_input->setEnabled(true);
    m_sendBtn->setEnabled(true);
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

    m_statusLabel->setText(status);
    m_hostBtn->show();
    m_joinBtn->show();
    m_leaveBtn->hide();
    m_nameEdit->setEnabled(true);
    m_addrEdit->setEnabled(true);
    m_portSpin->setEnabled(true);
    m_input->setEnabled(false);
    m_sendBtn->setEnabled(false);
    m_input->clear();
    m_userList->clear();
}

void TkeMainWindow::appendMessage(const QString &sender, const QString &text, qint64 ts,
                                  bool system)
{
    QScrollBar *bar = m_view->verticalScrollBar();
    const bool atBottom = bar->value() >= bar->maximum() - 40;

    m_model->append(sender, text, ts, system);

    if (atBottom)
        QTimer::singleShot(0, m_view, &QListView::scrollToBottom);
}
