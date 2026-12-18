#include "ui/tkemainwindow.h"
#include "ui/tkesettingsdialog.h"

#include <QApplication>
#include <QFont>
#include <QFontDatabase>
#include <QLocale>
#include <QTimer>
#include <QTranslator>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("Talkie")); // QSettings (seçili ses cihazları)
    QApplication::setApplicationName(QStringLiteral("Talkie"));
    // Manrope (değişken font: tüm ağırlıklar tek dosyada) uygulamaya gömülü, kurulum gerekmez.
    QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/fonts/Manrope-Variable.ttf"));
    QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/fonts/Yellowtail-Regular.ttf")); // yalnızca "Talkie" logosu
    QFont appFont(QStringLiteral("Manrope"), 10);
    appFont.setStyleStrategy(QFont::PreferAntialias);
    // Harf konumları tam piksele yuvarlanmasın (yoksa harf aralıkları 1px oynar, yazı "pikselli" durur).
    appFont.setHintingPreference(QFont::PreferNoHinting);
    a.setFont(appFont);
    a.setStyle(QStringLiteral("Fusion")); // QSS temasının her platformda aynı görünmesi için

    QTranslator translator;
    const QStringList uiLanguages = QLocale::system().uiLanguages();
    for (const QString &locale : uiLanguages) {
        const QString baseName = "Talkie_" + QLocale(locale).name();
        if (translator.load(":/i18n/" + baseName)) {
            a.installTranslator(&translator);
            break;
        }
    }
    TkeMainWindow w;
    w.show();

    // Geliştirici aracı: `Talkie --screenshot dosya.png [--settings]` pencereyi PNG'ye çizip çıkar
    // (arayüz değişikliklerini ekrana bakmadan kontrol etmek için).
    const QStringList args = QApplication::arguments();
    const int shot = int(args.indexOf(QStringLiteral("--screenshot")));
    if (shot >= 0 && shot + 1 < args.size()) {
        const QString path = args.at(shot + 1);
        const bool settings = args.contains(QStringLiteral("--settings"));
        if (settings) { // `--settings`: ana pencere yerine Ayarlar penceresini çiz
            if (auto *d = w.findChild<TkeSettingsDialog *>())
                QTimer::singleShot(100, d, &QWidget::show);
        }
        QTimer::singleShot(1200, &a, [&w, &a, path, settings] {
            QWidget *target = &w;
            if (settings) {
                if (auto *d = w.findChild<TkeSettingsDialog *>())
                    target = d;
            }
            target->grab().save(path);
            a.quit();
        });
    }
    return a.exec();
}
