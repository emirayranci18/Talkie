#ifndef TKEPROTOCOL_H
#define TKEPROTOCOL_H

#include <QByteArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtGlobal>

// Satır tabanlı JSON protokolü: her mesaj tek satır, sonu '\n'.
//
//  istemci -> host : {"t":"hello","name":"..."}      (bağlanınca ilk mesaj)
//                    {"t":"chat","text":"..."}
//  host -> istemci : {"t":"welcome","name":"..."}    (host'un verdiği benzersiz ad)
//                    {"t":"users","users":["a","b"]}
//                    {"t":"chat","from":"..","text":"..","ts":<ms>}
//                    {"t":"sys","text":"..","ts":<ms>}
namespace TkeProtocol {

inline constexpr quint16 kDefaultPort = 45454;
inline constexpr int kMaxLineBytes = 64 * 1024;
inline constexpr int kMaxTextChars = 4000;
inline constexpr int kMaxNameChars = 24;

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
