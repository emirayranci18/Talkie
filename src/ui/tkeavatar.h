#ifndef TKEAVATAR_H
#define TKEAVATAR_H

#include <QColor>
#include <QHashFunctions>
#include <QString>

// Aynı isim her yerde (mesajlar, kullanıcı listesi) aynı renkte görünsün.
inline QColor tkeAvatarColor(const QString &name)
{
    const uint h = qHash(name.toLower());
    return QColor::fromHsl(int(h % 360), 140, 110);
}

#endif // TKEAVATAR_H
