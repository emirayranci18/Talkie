#include <QtTest>

#include <QTcpServer>
#include <QTcpSocket>

#include "net/tkeupdatechecker.h"

namespace {

// Tek cevap veren sahte "GitHub": verilen durum kodu ve gövdeyi döndürür.
class FakeApi : public QObject
{
public:
    FakeApi(int status, QByteArray body)
        : m_status(status), m_body(std::move(body))
    {
        m_server.listen(QHostAddress::LocalHost);
        connect(&m_server, &QTcpServer::newConnection, this, [this] {
            QTcpSocket *s = m_server.nextPendingConnection();
            connect(s, &QTcpSocket::readyRead, this, [this, s] {
                requests += s->readAll();
                s->write(QStringLiteral("HTTP/1.1 %1 X\r\nContent-Type: application/json\r\n"
                                        "Content-Length: %2\r\nConnection: close\r\n\r\n")
                             .arg(m_status).arg(m_body.size()).toUtf8() + m_body);
                s->disconnectFromHost();
            });
        });
    }
    QUrl url() const { return QUrl(QStringLiteral("http://127.0.0.1:%1/latest").arg(m_server.serverPort())); }
    QByteArray requests;

private:
    QTcpServer m_server;
    int m_status;
    QByteArray m_body;
};

QByteArray release(const QString &tag, const QString &url = QStringLiteral("https://github.com/o/r/releases/tag/x"),
                   bool draft = false, bool pre = false)
{
    return QJsonDocument(QJsonObject{{"tag_name", tag}, {"html_url", url}, {"draft", draft}, {"prerelease", pre}})
        .toJson();
}

struct Result {
    bool available = false, upToDate = false, failed = false;
    QString version, reason;
    QUrl page;
};

} // namespace

class TstUpdate : public QObject
{
    Q_OBJECT

private:
    // QTRY_* makroları yalnızca test slotlarında çalışır; bu yüzden bekleme burada elle yapılır.
    static void waitFor(const Result &r, int ms = 4000)
    {
        QElapsedTimer t; t.start();
        while (!(r.available || r.upToDate || r.failed) && t.elapsed() < ms)
            QTest::qWait(20);
    }

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("TalkieTest"));
        QCoreApplication::setApplicationName(QStringLiteral("TalkieUpdateTest"));
        QSettings().clear();
    }

    void versionComparison_data()
    {
        QTest::addColumn<QString>("candidate");
        QTest::addColumn<QString>("current");
        QTest::addColumn<bool>("newer");
        QTest::newRow("patch") << "0.1.1" << "0.1.0" << true;
        QTest::newRow("minor") << "0.2.0" << "0.1.9" << true;
        QTest::newRow("major") << "1.0.0" << "0.9.9" << true;
        QTest::newRow("v prefix") << "v0.2.0" << "0.1.0" << true;
        QTest::newRow("same") << "0.1.0" << "0.1.0" << false;
        QTest::newRow("older") << "0.0.9" << "0.1.0" << false;
        QTest::newRow("numeric not text") << "0.10.0" << "0.9.0" << true;
        QTest::newRow("missing part") << "1.0" << "1.0.0" << false;
        QTest::newRow("release beats dev") << "0.1.0" << "0.1.0-dev" << true;
        QTest::newRow("beta not newer than same") << "0.1.0-beta" << "0.1.0" << false;
        QTest::newRow("garbage candidate") << "latest" << "0.1.0" << false;
        QTest::newRow("garbage current") << "0.2.0" << "dev" << false;
        QTest::newRow("empty") << "" << "0.1.0" << false;
    }
    void versionComparison()
    {
        QFETCH(QString, candidate);
        QFETCH(QString, current);
        QFETCH(bool, newer);
        QCOMPARE(TkeUpdateChecker::isNewer(candidate, current), newer);
    }

    void parsesAGoodRelease()
    {
        QString v; QUrl u;
        QVERIFY(TkeUpdateChecker::parseRelease(release("v0.3.1"), v, u));
        QCOMPARE(v, QString("0.3.1"));
        QCOMPARE(u.host(), QString("github.com"));
    }

    void rejectsBadReleases()
    {
        QString v; QUrl u;
        QVERIFY(!TkeUpdateChecker::parseRelease("not json", v, u));
        QVERIFY(!TkeUpdateChecker::parseRelease("[]", v, u));
        QVERIFY(!TkeUpdateChecker::parseRelease(release("v1.0.0", "https://evil.example.com/x"), v, u));
        QVERIFY(!TkeUpdateChecker::parseRelease(release("v1.0.0", "http://github.com/x"), v, u));        // https değil
        QVERIFY(!TkeUpdateChecker::parseRelease(release("v1.0.0", "https://github.com.evil.com/x"), v, u));
        QVERIFY(!TkeUpdateChecker::parseRelease(release("nightly"), v, u));
        QVERIFY(!TkeUpdateChecker::parseRelease(release("v1.0.0", "https://github.com/o/r", true), v, u));       // taslak
        QVERIFY(!TkeUpdateChecker::parseRelease(release("v1.0.0", "https://github.com/o/r", false, true), v, u)); // ön sürüm
    }

    void announcesANewerRelease()
    {
        FakeApi api(200, release("v0.2.0"));
        TkeUpdateChecker c; c.setApiUrl(api.url()); c.setCurrentVersion("0.1.0");
        Result r;
        connect(&c, &TkeUpdateChecker::updateAvailable, this, [&](const QString &v, const QUrl &u) { r.available = true; r.version = v; r.page = u; });
        connect(&c, &TkeUpdateChecker::upToDate, this, [&] { r.upToDate = true; });
        connect(&c, &TkeUpdateChecker::checkFailed, this, [&](const QString &w) { r.failed = true; r.reason = w; });
        c.check();
        waitFor(r);
        QVERIFY2(r.available, qPrintable(r.reason));
        QCOMPARE(r.version, QString("0.2.0"));
        QVERIFY(api.requests.contains("Talkie/0.1.0")); // kullanıcı ajanı yalnızca uygulama adı+sürüm
        QVERIFY(!api.requests.contains("Authorization"));
    }

    void saysUpToDateWhenNotNewer()
    {
        FakeApi api(200, release("v0.1.0"));
        TkeUpdateChecker c; c.setApiUrl(api.url()); c.setCurrentVersion("0.1.0");
        Result r;
        connect(&c, &TkeUpdateChecker::updateAvailable, this, [&] { r.available = true; });
        connect(&c, &TkeUpdateChecker::upToDate, this, [&] { r.upToDate = true; });
        connect(&c, &TkeUpdateChecker::checkFailed, this, [&] { r.failed = true; });
        c.check(); waitFor(r);
        QVERIFY(r.upToDate && !r.available && !r.failed);
    }

    void noReleaseYetIsNotAnError()
    {
        FakeApi api(404, "{\"message\":\"Not Found\"}");
        TkeUpdateChecker c; c.setApiUrl(api.url()); c.setCurrentVersion("0.1.0");
        Result r;
        connect(&c, &TkeUpdateChecker::updateAvailable, this, [&] { r.available = true; });
        connect(&c, &TkeUpdateChecker::upToDate, this, [&] { r.upToDate = true; });
        connect(&c, &TkeUpdateChecker::checkFailed, this, [&] { r.failed = true; });
        c.check(); waitFor(r);
        QVERIFY(r.upToDate && !r.failed);
    }

    void garbageAndServerErrorsFailQuietly()
    {
        for (auto [status, body] : {std::pair<int, QByteArray>{200, "<html>oops</html>"}, {500, "boom"}}) {
            FakeApi api(status, body);
            TkeUpdateChecker c; c.setApiUrl(api.url()); c.setCurrentVersion("0.1.0");
            Result r;
            connect(&c, &TkeUpdateChecker::updateAvailable, this, [&] { r.available = true; });
            connect(&c, &TkeUpdateChecker::upToDate, this, [&] { r.upToDate = true; });
            connect(&c, &TkeUpdateChecker::checkFailed, this, [&] { r.failed = true; });
            c.check(); waitFor(r);
            QVERIFY(r.failed && !r.available);
        }
    }

    void unreachableServerFails()
    {
        TkeUpdateChecker c; c.setApiUrl(QUrl("http://127.0.0.1:9/latest")); c.setCurrentVersion("0.1.0");
        Result r;
        connect(&c, &TkeUpdateChecker::checkFailed, this, [&] { r.failed = true; });
        c.check(); waitFor(r, 6000);
        QVERIFY(r.failed);
    }

    void disabledSettingMeansNoRequest()
    {
        FakeApi api(200, release("v9.9.9"));
        TkeUpdateChecker::setEnabled(false);
        TkeUpdateChecker c; c.setApiUrl(api.url()); c.setCurrentVersion("0.1.0");
        Result r;
        connect(&c, &TkeUpdateChecker::updateAvailable, this, [&] { r.available = true; });
        c.check();
        QTest::qWait(400);
        QVERIFY(!r.available);
        QVERIFY(api.requests.isEmpty()); // ağa hiç çıkılmadı
        TkeUpdateChecker::setEnabled(true);
        QVERIFY(TkeUpdateChecker::enabled());
    }
};

QTEST_MAIN(TstUpdate)
#include "tst_update.moc"
