#ifndef TKEUPDATECHECKER_H
#define TKEUPDATECHECKER_H

#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QUrl>

// Açılışta GitHub'daki en son Release'e bakar ve yeni sürüm varsa haber verir. Kendi kendine
// bir şey indirmez veya çalıştırmaz: yalnızca "yeni sürüm var" der, indirme sayfasını kullanıcı açar.
class TkeUpdateChecker : public QObject
{
    Q_OBJECT

public:
    // Sürümlerin yayınlandığı depo.
    static constexpr const char *kLatestReleaseApi =
        "https://api.github.com/repos/emirayranci18/Talkie/releases/latest";

    explicit TkeUpdateChecker(QObject *parent = nullptr);

    // Ayarlar: "update/check" (varsayılan açık). Kapalıyken check() hiçbir şey yapmaz.
    static bool enabled();
    static void setEnabled(bool on);

    void setCurrentVersion(const QString &version) { m_current = version; }
    void setApiUrl(const QUrl &url) { m_api = url; } // testler için
    void check();

    // Saf fonksiyonlar (test edilebilsin diye açık)
    // "v1.2.3" / "1.2.3" biçimlerini sayısal karşılaştırır; "-beta" gibi ekler aynı sürümden yeni sayılmaz.
    static bool isNewer(const QString &candidate, const QString &current);
    // GitHub release JSON'undan sürüm ve indirme sayfası; yalnızca https://github.com/ adresleri kabul edilir.
    static bool parseRelease(const QByteArray &json, QString &version, QUrl &pageUrl);

signals:
    void updateAvailable(const QString &version, const QUrl &pageUrl);
    void upToDate();
    void checkFailed(const QString &reason);

private:
    QNetworkAccessManager m_nam;
    QString m_current;
    QUrl m_api;
    bool m_busy = false;
};

#endif // TKEUPDATECHECKER_H
