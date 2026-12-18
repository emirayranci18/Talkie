#ifndef TKEPROTOCOL_H
#define TKEPROTOCOL_H

#include <QByteArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageAuthenticationCode>
#include <QtGlobal>

// Satır tabanlı JSON protokolü: her mesaj tek satır, sonu '\n'.
//
//  host -> istemci : {"t":"challenge","nonce":"<hex>","auth":true|false,"proto":N,"version":"x.y.z"}
//                    (bağlanınca ilk mesaj)
//  istemci -> host : {"t":"hello","name":"...","proof":"<hex>","proto":N,"version":"x.y.z"}
//                    (proof yalnızca auth=true ise)
//                    {"t":"chat","text":"..."}
//  host -> istemci : {"t":"denied","reason":"..."}   (şifre yanlış; ardından bağlantı kapanır)
//                    {"t":"welcome","name":"..."}    (host'un verdiği benzersiz ad)
//                    {"t":"users","users":["a","b"]}
//                    {"t":"chat","from":"..","text":"..","ts":<ms>}
//                    {"t":"sys","text":"..","ts":<ms>}
namespace TkeProtocol {

inline constexpr quint16 kDefaultPort = 45454;
// Protokol (mesaj ve ses formatı) uyumluluk numarası. Uygulama sürümünden BAĞIMSIZDIR: yalnızca
// birbirini anlamayacak bir değişiklik yapıldığında (yeni alan zorunluysa, ses/paket biçimi
// değiştiyse) artırılır. Farklı numaralı iki Talkie bağlanamaz ve kullanıcıya "güncelle" denir.
inline constexpr int kProtocolVersion = 1;
inline constexpr int kMaxLineBytes = 64 * 1024;
inline constexpr int kMaxTextChars = 4000;
inline constexpr int kMaxNameChars = 24;
inline constexpr int kMaxPasswordChars = 64;
// Aynı adresten bu kadar yanlış şifre denemesinden sonra bir süre yeni bağlantı kabul edilmez.
inline constexpr int kMaxAuthFailures = 5;
inline constexpr qint64 kAuthLockoutMs = 60 * 1000;

// Şifre ağdan hiç geçmez: istemci, host'un o bağlantıya özel gönderdiği rastgele "nonce"u
// şifreyle HMAC-SHA256'dan geçirip sonucu (proof) yollar. Başka bir bağlantıda tekrar kullanılamaz.
inline QByteArray authProof(const QString &password, const QByteArray &nonceHex)
{
    return QMessageAuthenticationCode::hash(nonceHex, password.toUtf8(), QCryptographicHash::Sha256)
        .toHex();
}

// Zamanlama farkından bilgi sızdırmayan karşılaştırma.
inline bool constantTimeEquals(const QByteArray &a, const QByteArray &b)
{
    unsigned diff = unsigned(a.size() ^ b.size());
    const int n = int(qMin(a.size(), b.size()));
    for (int i = 0; i < n; ++i)
        diff |= unsigned(quint8(a[i]) ^ quint8(b[i]));
    return diff == 0;
}

inline QByteArray encode(const QJsonObject &obj)
{
    return QJsonDocument(obj).toJson(QJsonDocument::Compact) + '\n';
}

// Geçersiz satırda boş obje döner.
inline QJsonObject decode(const QByteArray &line)
{
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(line, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject())
        return {};
    return doc.object();
}

} // namespace TkeProtocol

#endif // TKEPROTOCOL_H
