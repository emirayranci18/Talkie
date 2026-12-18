#include "tketitlebar.h"
#include "tkeicons.h"
#include "tketheme.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPushButton>
#include <QToolButton>
#include <QWindow>

namespace {
constexpr int kBarHeight = 48;

QToolButton *makeButton(const QString &objectName, const QString &tip, QWidget *parent)
{
    auto *b = new QToolButton(parent);
    b->setObjectName(objectName);
    b->setToolTip(tip);
    b->setAutoRaise(false);
    b->setFocusPolicy(Qt::NoFocus);
    b->setIconSize(QSize(16, 16));
    return b;
}
} // namespace

TkeTitleBar::TkeTitleBar(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("titleBar"));
    setFixedHeight(kBarHeight);

    const QColor icon = TkeTheme::current().text;

    m_title = new QLabel(this);
    m_title->setObjectName(QStringLiteral("titleText"));
    m_title->setAttribute(Qt::WA_TransparentForMouseEvents); // taşıma için çubuğa geçsin

    m_update = new QPushButton(this);
    m_update->setObjectName(QStringLiteral("updateBtn"));
    m_update->setCursor(Qt::PointingHandCursor);
    m_update->setFocusPolicy(Qt::NoFocus);
    m_update->hide();
    connect(m_update, &QPushButton::clicked, this, [this] { emit updateClicked(m_updateUrl); });

    m_min = makeButton(QStringLiteral("winBtn"), QStringLiteral("Küçült"), this);
    m_max = makeButton(QStringLiteral("winBtn"), QStringLiteral("Büyüt"), this);
    m_close = makeButton(QStringLiteral("winClose"), QStringLiteral("Kapat"), this);
    m_min->setIcon(tkeWindowIcon(TkeWindowIcon::Minimize, icon));
    m_max->setIcon(tkeWindowIcon(TkeWindowIcon::Maximize, icon));
    m_close->setIcon(tkeWindowIcon(TkeWindowIcon::Close, icon));
    connect(m_min, &QToolButton::clicked, this, &TkeTitleBar::minimizeRequested);
    connect(m_max, &QToolButton::clicked, this, &TkeTitleBar::maximizeToggleRequested);
    connect(m_close, &QToolButton::clicked, this, &TkeTitleBar::closeRequested);

    auto *lay = new QHBoxLayout(this);
    lay->setContentsMargins(26, 8, 18, 0);
    lay->setSpacing(6);
    lay->addWidget(m_title);
    lay->addStretch(1);
    lay->addWidget(m_update);
    lay->addSpacing(6);
    lay->addWidget(m_min);
    lay->addWidget(m_max);
    lay->addWidget(m_close);
}

void TkeTitleBar::setTitle(const QString &title)
{
    m_title->setText(title);
}

void TkeTitleBar::setMinMaxVisible(bool visible)
{
    m_minMaxVisible = visible;
    m_min->setVisible(visible);
    m_max->setVisible(visible);
}

void TkeTitleBar::setMaximized(bool maximized)
{
    const QColor icon = TkeTheme::current().text;
    m_max->setIcon(tkeWindowIcon(maximized ? TkeWindowIcon::Restore : TkeWindowIcon::Maximize, icon));
    m_max->setToolTip(maximized ? QStringLiteral("Geri al") : QStringLiteral("Büyüt"));
}

void TkeTitleBar::showUpdate(const QString &version, const QUrl &pageUrl)
{
    m_updateUrl = pageUrl;
    m_update->setText(QStringLiteral("Yeni sürüm %1 · İndir").arg(version));
    m_update->setToolTip(QStringLiteral("İndirme sayfasını tarayıcıda aç"));
    m_update->show();
}

void TkeTitleBar::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        if (QWindow *w = window()->windowHandle()) {
            w->startSystemMove(); // Windows: kenara sürükleyince yapışma (snap) da çalışır
            event->accept();
            return;
        }
    }
    QWidget::mousePressEvent(event);
}

void TkeTitleBar::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && m_minMaxVisible) {
        emit maximizeToggleRequested();
        return;
    }
    QWidget::mouseDoubleClickEvent(event);
}
