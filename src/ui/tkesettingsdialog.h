#ifndef TKESETTINGSDIALOG_H
#define TKESETTINGSDIALOG_H

#include <QDialog>

class TkeVoiceEngine;

QT_BEGIN_NAMESPACE
namespace Ui {
class TkeSettingsDialog;
}
QT_END_NAMESPACE

// Ayarlar penceresi (düzeni tkesettingsdialog.ui'de). Değişiklikler anında uygulanır ve
// QSettings'e yazılır; "Tamam/İptal" yoktur. Pencere açıkken konuşup mikrofon çubuğunu izleyebilirsin.
class TkeSettingsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit TkeSettingsDialog(TkeVoiceEngine *voice, QWidget *parent = nullptr);
    ~TkeSettingsDialog() override;

    // Sohbet açıkken port/UPnP değiştirilemez.
    void setSessionActive(bool active);

    static quint16 savedPort();
    static bool savedUpnp();

private:
    void populateDevices();

    Ui::TkeSettingsDialog *ui;
    TkeVoiceEngine *m_voice;
};

#endif // TKESETTINGSDIALOG_H
