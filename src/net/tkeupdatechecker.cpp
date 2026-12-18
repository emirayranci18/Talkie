#include "tkeupdatechecker.h"
#include "core/tkeversion.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>

namespace {
const QString kEnabledKey = QStringLiteral("update/check");
constexpr qint64 kMaxResponseBytes = 1024 * 1024; // 1 MB: beklenmedik büyük cevaplar atılır

// "v1.2.3-beta" -> {1,2,3}; ek varsa suffix=true
QList<int> versionParts(const QString &text, bool &hasSuffix)
{
    QString t = text.trimmed();
    if (t.startsWith(QLatin1Char('v'), Qt::CaseInsensitive))
        t.remove(0, 1);
    const int dash = int(t.indexOf(QLatin1Char('-')));
    hasSuffix = dash >= 0;
    if (dash >= 0)
        t = t.left(dash);
    QList<int> parts;
    for (const QString &p : t.split(QLatin1Char('.'))) {
        bool ok = false;
        const int v = p.toInt(&ok);
        if (!ok || v < 0)
            return {};
        parts.append(v);
    }
    return parts;
}
} // namespace

TkeUpdateChecker::TkeUpdateChecker(QObject *parent)
    : QObject(parent)
    , m_current(QString::fromLatin1(TkeVersion::kString))
    , m_api(QString::fromLatin1(kLatestReleaseApi))
{
}

bool TkeUpdateChecker::enabled()
{
    return QSettings().value(kEnabledKey, true).toBool();
}

void TkeUpdateChecker::setEnabled(bool on)
{
    QSettings().setValue(kEnabledKey, on);
}

bool TkeUpdateChecker::isNewer(const QString &candidate, const QString &current)
{
    bool candSuffix = false, curSuffix = false;
    const QList<int> a = versionParts(candidate, candSuffix);
    const QList<int> b = versionParts(current, curSuffix);
    if (a.isEmpty() || b.isEmpty())
        return false; // anlaşılamayan sürüm: bildirim çıkarma

    const int n = int(qMax(a.size(), b.size()));
    for (int i = 0; i < n; ++i) {
        const int x = i < a.size() ? a[i] : 0;
        const int y = i < b.size() ? b[i] : 0;
        if (x != y)
            return x > y;
    }
    // Sayılar eşit: "1.0.0" yayını, kurulu "1.0.0-dev"den yenidir; ama "-beta" yayın "1.0.0"dan yeni değildir.
    return !candSuffix && curSuffix;
}

bool TkeUpdateChecker::parseRelease(const QByteArray &json, QString &version, QUrl &pageUrl)
{
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject())
        return false;
    const QJsonObject o = doc.object();
    if (o.value(QStringLiteral("draft")).toBool() || o.value(QStringLiteral("prerelease")).toBool())
        return false;

    const QString tag = o.value(QStringLiteral("tag_name")).toString().trimmed();
    bool suffix = false;
    if (versionParts(tag, suffix).isEmpty())
        return false;

    // Yalnızca GitHub'ın kendi sayfası: cevapta başka bir adres olsa bile oraya yönlendirme.
    const QUrl url(o.value(QStringLiteral("html_url")).toString());
    if (!url.isValid() || url.scheme() != QLatin1String("https")
        || url.host().compare(QLatin1String("github.com"), Qt::CaseInsensitive) != 0)
        return false;

    version = tag.startsWith(QLatin1Char('v'), Qt::CaseInsensitive) ? tag.mid(1) : tag;
    pageUrl = url;
    return true;
}

void TkeUpdateChecker::check()
{
    if (m_busy || !enabled())
        return;
    m_busy = true;

    QNetworkRequest req(m_api);
    req.setRawHeader("Accept", "application/vnd.github+json");
    req.setHeader(QNetworkRequest::UserAgentHeader,
                  QStringLiteral("Talkie/%1").arg(m_current)); // yalnızca uygulama adı ve sürümü
    req.setTransferTimeout(8000);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);

    QNetworkReply *reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        m_busy = false;

        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 404) { // henüz yayınlanmış sürüm yok
            emit upToDate();
            return;
        }
        if (reply->error() != QNetworkReply::NoError) {
            emit checkFailed(reply->errorString());
            return;
        }
        if (reply->bytesAvailable() > kMaxResponseBytes) {
            emit checkFailed(QStringLiteral("Cevap beklenenden büyük."));
            return;
        }

        QString version;
        QUrl page;
        if (!parseRelease(reply->readAll(), version, page)) {
            emit checkFailed(QStringLiteral("Sürüm bilgisi okunamadı."));
            return;
        }
        if (isNewer(version, m_current))
            emit updateAvailable(version, page);
        else
            emit upToDate();
    });
}
