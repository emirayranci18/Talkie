#include "tkesettingsdialog.h"
#include "./ui_tkesettingsdialog.h"
#include "audio/tkenotifier.h"
#include "audio/tkevoiceengine.h"
#include "core/tkeprotocol.h"
#include "core/tkeversion.h"
#include "net/tkeupdatechecker.h"
#include "tkeglass.h"
#include "tketheme.h"
#include "tketitlebar.h"

#include <QAudioDevice>
#include <QMediaDevices>
#include <QSettings>
#include <QSignalBlocker>

namespace {
const QString kInputKey = QStringLiteral("audio/inputId");
const QString kOutputKey = QStringLiteral("audio/outputId");
const QString kThresholdKey = QStringLiteral("audio/thresholdPercent");
const QString kPortKey = QStringLiteral("net/port");
const QString kUpnpKey = QStringLiteral("net/upnp");
} // namespace

quint16 TkeSettingsDialog::savedPort()
{
    const int p = QSettings().value(kPortKey, TkeProtocol::kDefaultPort).toInt();
    return quint16(p >= 1024 && p <= 65535 ? p : TkeProtocol::kDefaultPort);
}

bool TkeSettingsDialog::savedUpnp()
{
    return QSettings().value(kUpnpKey, true).toBool();
}

TkeSettingsDialog::TkeSettingsDialog(TkeVoiceEngine *voice, QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::TkeSettingsDialog)
    , m_voice(voice)
{
    ui->setupUi(this);
    // Çerçevesiz, yuvarlak köşeli, gölgeli pencere (ana pencereyle aynı dil)
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground, true);
    const TkeTheme &theme = TkeTheme::current();
    ui->root->setChrome(theme.windowShadow, theme.radiusWindow);
    ui->titleBar->setTitle(QStringLiteral("Ayarlar"));
    ui->titleBar->setMinMaxVisible(false);
    connect(ui->titleBar, &TkeTitleBar::closeRequested, this, &QDialog::accept);

    QSettings settings;
    ui->portSpin->setValue(savedPort());
    ui->upnpCheck->setChecked(savedUpnp());
    ui->notifyCheck->setChecked(TkeNotifier::enabled());
    ui->updateCheck->setChecked(TkeUpdateChecker::enabled());
    ui->versionLabel->setText(QStringLiteral("Talkie %1").arg(QLatin1String(TkeVersion::kString)));

    const int thr = settings.value(kThresholdKey, TkeVoiceEngine::kDefaultThresholdPercent).toInt();
    ui->thresholdSlider->setValue(thr);
    m_voice->setThresholdPercent(thr);

    populateDevices();

    connect(ui->micCombo, &QComboBox::activated, this, [this] {
        const QByteArray id = ui->micCombo->currentData().toByteArray();
        QSettings().setValue(kInputKey, id);
        ui->micCombo->setToolTip(ui->micCombo->currentText());
        m_voice->setInputDevice(id);
    });
    connect(ui->speakerCombo, &QComboBox::activated, this, [this] {
        const QByteArray id = ui->speakerCombo->currentData().toByteArray();
        QSettings().setValue(kOutputKey, id);
        ui->speakerCombo->setToolTip(ui->speakerCombo->currentText());
        m_voice->setOutputDevice(id);
    });
    connect(ui->thresholdSlider, &QSlider::valueChanged, this, [this](int v) {
        QSettings().setValue(kThresholdKey, v);
        m_voice->setThresholdPercent(v);
    });
    connect(m_voice, &TkeVoiceEngine::micLevel, ui->micLevelBar, &QProgressBar::setValue);
    connect(ui->portSpin, &QSpinBox::valueChanged, this,
            [](int v) { QSettings().setValue(kPortKey, v); });
    connect(ui->upnpCheck, &QCheckBox::toggled, this,
            [](bool on) { QSettings().setValue(kUpnpKey, on); });
    connect(ui->notifyCheck, &QCheckBox::toggled, this, [](bool on) { TkeNotifier::setEnabled(on); });
    connect(ui->updateCheck, &QCheckBox::toggled, this, [](bool on) { TkeUpdateChecker::setEnabled(on); });
    connect(ui->closeBtn, &QPushButton::clicked, this, &QDialog::accept);

    // Kulaklık takılıp çıkarılınca listeler güncellensin.
    auto *devices = new QMediaDevices(this);
    connect(devices, &QMediaDevices::audioInputsChanged, this, &TkeSettingsDialog::populateDevices);
    connect(devices, &QMediaDevices::audioOutputsChanged, this, &TkeSettingsDialog::populateDevices);
}

TkeSettingsDialog::~TkeSettingsDialog()
{
    delete ui;
}

void TkeSettingsDialog::setSessionActive(bool active)
{
    ui->portSpin->setEnabled(!active);
    ui->upnpCheck->setEnabled(!active);
    ui->netHint->setText(active ? QStringLiteral("Bağlantı ayarları sohbet açıkken değiştirilemez.")
                                : QString());
    if (!active)
        ui->micLevelBar->setValue(0);
}

void TkeSettingsDialog::populateDevices()
{
    QSettings settings;
    // Liste yenilenirken kullanıcının o anki seçimi korunur; ilk açılışta kayıtlı seçim okunur.
    const QByteArray wantIn = ui->micCombo->count() > 0
                                  ? ui->micCombo->currentData().toByteArray()
                                  : settings.value(kInputKey).toByteArray();
    const QByteArray wantOut = ui->speakerCombo->count() > 0
                                   ? ui->speakerCombo->currentData().toByteArray()
                                   : settings.value(kOutputKey).toByteArray();

    auto fill = [](QComboBox *box, const QList<QAudioDevice> &devs, const QAudioDevice &def,
                   const QByteArray &want) {
        const QSignalBlocker block(box);
        box->clear();
        box->addItem(QStringLiteral("Varsayılan (%1)").arg(def.isNull() ? QStringLiteral("yok")
                                                                        : def.description()),
                     QByteArray());
        int select = 0;
        for (const QAudioDevice &d : devs) {
            box->addItem(d.description(), d.id());
            if (!want.isEmpty() && d.id() == want)
                select = box->count() - 1;
        }
        box->setCurrentIndex(select);
        box->setToolTip(box->currentText());
    };
    fill(ui->micCombo, QMediaDevices::audioInputs(), QMediaDevices::defaultAudioInput(), wantIn);
    fill(ui->speakerCombo, QMediaDevices::audioOutputs(), QMediaDevices::defaultAudioOutput(),
         wantOut);

    // Seçili cihaz çıkarıldıysa motor da varsayılana dönsün.
    m_voice->setInputDevice(ui->micCombo->currentData().toByteArray());
    m_voice->setOutputDevice(ui->speakerCombo->currentData().toByteArray());
}
