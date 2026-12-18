#include "tketheme.h"

#include <QHash>

namespace {

// ---- RENKLER BURADA ----------------------------------------------------------------------
// Şimdilik yer tutucu bir "gece moru/camgöbeği" paleti. Gerçek renkler gelince sadece bu
// fonksiyon değişir.
TkeTheme defaultTheme()
{
    // Marka paleti: ana #0b0b0c (siyah) ve #ffffff (beyaz), üçüncül/vurgu #c6f432 (limon yeşili).
    const QColor ink(0x0b, 0x0b, 0x0c);
    const QColor paper(0xff, 0xff, 0xff);
    const QColor lime(0xc6, 0xf4, 0x32);

    TkeTheme t;
    t.bg0 = ink;
    t.bg1 = QColor(0x16, 0x17, 0x1a);          // siyahtan bir ton açık: gradyanın öbür ucu
    t.blobA = QColor(lime.red(), lime.green(), lime.blue(), 70);   // sol üst: hafif limon ışık
    t.blobB = QColor(255, 255, 255, 34);        // sağ alt: soğuk beyaz ışık
    t.blobC = QColor(lime.red(), lime.green(), lime.blue(), 38);   // sağ orta: limon kıvılcım

    t.glassTop = QColor(255, 255, 255, 30);
    t.glassBottom = QColor(255, 255, 255, 10);
    t.borderHi = QColor(255, 255, 255, 130);
    t.borderLo = QColor(255, 255, 255, 16);
    t.sheen = QColor(255, 255, 255, 34);

    t.hairline = QColor(255, 255, 255, 30);

    t.text = paper;
    t.muted = QColor(255, 255, 255, 150);

    t.accent = lime;
    t.accentHover = QColor(0xd8, 0xff, 0x62);
    t.onAccent = ink;
    // Kırmızı yalnızca "yıkıcı" eylemler (Ayrıl, sustur) için; paletin parçası değil, işlevsel renk.
    t.danger = QColor(0xff, 0x5d, 0x73);
    t.dangerHover = QColor(0xff, 0x7a, 0x8c);
    // Başarı/konuşuyor durumu da vurgu rengini kullanır.
    t.success = lime;
    t.successHover = t.accentHover;

    t.controlFill = QColor(255, 255, 255, 22);
    t.controlHover = QColor(255, 255, 255, 44);
    t.controlDisabled = QColor(255, 255, 255, 9);
    t.inputFill = QColor(0, 0, 0, 110);
    return t;
}
// -------------------------------------------------------------------------------------------

QString rgba(const QColor &c)
{
    return QStringLiteral("rgba(%1,%2,%3,%4)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(c.alpha());
}

} // namespace

const TkeTheme &TkeTheme::current()
{
    static const TkeTheme theme = defaultTheme();
    return theme;
}

QString TkeTheme::styleSheet() const
{
    // @isim@ yer tutucuları aşağıdaki tablodan doldurulur.
    const QHash<QString, QString> v = {
        {QStringLiteral("bg0"), rgba(bg0)},
        {QStringLiteral("bg1"), rgba(bg1)},
        {QStringLiteral("hairline"), rgba(hairline)},
        {QStringLiteral("text"), rgba(text)},
        {QStringLiteral("muted"), rgba(muted)},
        {QStringLiteral("accent"), rgba(accent)},
        {QStringLiteral("accentHover"), rgba(accentHover)},
        {QStringLiteral("onAccent"), rgba(onAccent)},
        {QStringLiteral("danger"), rgba(danger)},
        {QStringLiteral("dangerHover"), rgba(dangerHover)},
        {QStringLiteral("success"), rgba(success)},
        {QStringLiteral("successHover"), rgba(successHover)},
        {QStringLiteral("control"), rgba(controlFill)},
        {QStringLiteral("controlHover"), rgba(controlHover)},
        {QStringLiteral("controlOff"), rgba(controlDisabled)},
        {QStringLiteral("input"), rgba(inputFill)},
        {QStringLiteral("rControl"), QString::number(radiusControl)},
        {QStringLiteral("rInput"), QString::number(radiusInput)},
        {QStringLiteral("rList"), QString::number(radiusPopup)},
        {QStringLiteral("hControl"), QString::number(controlHeight - 2)}, // 1px kenarlık payı
        {QStringLiteral("hField"), QString::number(fieldHeight - 2)},
        {QStringLiteral("rField"), QString::number(fieldHeight / 2)},
    };

    QString qss = QStringLiteral(R"(
QWidget { background: transparent; color: @text@; font-family: "Manrope"; font-size: 10pt; }
QMainWindow, QDialog { background: transparent; }
QLabel { background: transparent; }
QToolTip {
    background: @bg1@; color: @text@; border: 1px solid @hairline@; padding: 6px 10px;
}

QFrame#sidebar QLabel { color: @muted@; font-size: 8pt; font-weight: 700; }
QFrame#sidebar QLabel#brand {
    font-family: "Yellowtail"; font-size: 38pt; font-weight: 400; color: @accent@;
}
QFrame#sidebar QLabel#status { color: @muted@; font-size: 10pt; font-weight: 400; }
QLabel#header { font-size: 12pt; font-weight: 600; color: @text@; padding: 16px 26px; }
QFrame#headerBar { background: transparent; border: none; border-bottom: 1px solid @hairline@; }

QLineEdit, QSpinBox {
    background: @input@; border: 1px solid @hairline@; border-radius: @rField@px;
    padding: 0 22px; min-height: @hField@px; selection-background-color: @accent@;
    selection-color: @onAccent@;
}
QLineEdit:focus, QSpinBox:focus { border: 1px solid @accent@; }
QLineEdit:disabled, QSpinBox:disabled { color: @muted@; }
QLineEdit#chatInput { border-radius: @rInput@px; padding: 0 28px; min-height: @hControl@px; }

QPushButton {
    background: @control@; color: @text@; border: 1px solid @hairline@;
    border-radius: @rControl@px; padding: 0 26px; min-height: @hControl@px;
}
QPushButton:hover { background: @controlHover@; }
QPushButton:disabled { background: @controlOff@; color: @muted@; }
QPushButton:checked { background: @danger@; border: 1px solid transparent; }
QPushButton#hostBtn, QPushButton#sendBtn {
    background: @accent@; color: @onAccent@; border: 1px solid transparent; font-weight: 600;
}
QPushButton#hostBtn:hover, QPushButton#sendBtn:hover { background: @accentHover@; }
QPushButton#hostBtn:disabled, QPushButton#sendBtn:disabled { background: @controlOff@; color: @muted@; }
QPushButton#leaveBtn { background: @danger@; border: 1px solid transparent; }
QPushButton#leaveBtn:hover { background: @dangerHover@; }
QPushButton#voiceBtn {
    background: @success@; color: @onAccent@; border: 1px solid transparent; font-weight: 600;
}
QPushButton#voiceBtn:hover { background: @successHover@; }
QPushButton#voiceBtn:disabled { background: @controlOff@; color: @muted@; }
QPushButton#voiceBtn[inVoice="true"] { background: @control@; color: @text@; border: 1px solid @hairline@; }
QPushButton#voiceBtn[inVoice="true"]:hover { background: @controlHover@; }

QPushButton#muteBtn, QPushButton#deafenBtn { padding: 0 12px; }

QLabel#titleText { color: @muted@; font-size: 9pt; font-weight: 600; }
QToolButton#winBtn, QToolButton#winClose {
    background: transparent; border: none; border-radius: 16px;
    min-width: 32px; max-width: 32px; min-height: 32px; max-height: 32px;
}
QToolButton#winBtn:hover { background: @controlHover@; }
QToolButton#winClose:hover { background: @danger@; }
QPushButton#updateBtn {
    background: @accent@; color: @onAccent@; border: 1px solid transparent; font-weight: 600;
    font-size: 9pt; min-height: 30px; border-radius: 16px; padding: 0 16px;
}
QPushButton#updateBtn:hover { background: @accentHover@; }

QCheckBox { background: transparent; spacing: 8px; }
QCheckBox::indicator {
    width: 16px; height: 16px; border-radius: 8px; border: 1px solid @hairline@; background: @input@;
}
QCheckBox::indicator:checked { background: @accent@; border: 1px solid @accent@; }
QSlider::handle:horizontal:hover { background: @accent@; }

QComboBox {
    background: @input@; border: 1px solid @hairline@; border-radius: @rField@px; padding: 0 22px; min-height: @hField@px;
}
QComboBox:focus, QComboBox:on { border: 1px solid @accent@; }
QComboBox::drop-down { border: none; width: 26px; }
QComboBox QAbstractItemView {
    background: @bg1@; color: @text@; border: 1px solid @hairline@; border-radius: @rList@px;
    padding: 4px; selection-background-color: @accent@; outline: none;
}

QProgressBar { background: @input@; border: none; border-radius: 4px; max-height: 8px; }
QProgressBar::chunk { background: @success@; border-radius: 4px; }
QSlider::groove:horizontal { background: @input@; height: 8px; border-radius: 4px; }
QSlider::handle:horizontal { background: @text@; width: 16px; margin: -5px 0; border-radius: 8px; }
QSlider::sub-page:horizontal { background: @accent@; border-radius: 4px; }

QDialog QLabel { color: @muted@; font-size: 9pt; }
QDialog QLabel#audioTitle, QDialog QLabel#netTitle { font-size: 8pt; font-weight: 700; }
QDialog QLabel#audioHint, QDialog QLabel#netHint, QDialog QLabel#versionLabel { font-size: 8.5pt; }

QListWidget, QListView { background: transparent; border: none; outline: none; }
QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
QScrollBar::handle:vertical { background: @hairline@; border-radius: 4px; min-height: 30px; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }
)");

    for (auto it = v.cbegin(); it != v.cend(); ++it)
        qss.replace(QLatin1Char('@') + it.key() + QLatin1Char('@'), it.value());
    return qss;
}
