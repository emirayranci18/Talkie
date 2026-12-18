#ifndef TKEICONS_H
#define TKEICONS_H

#include <QColor>
#include <QIcon>

// Kodla çizilen küçük ikonlar (yazı tiplerinde simge olmadığı için emoji/sembol kullanmıyoruz).
QIcon tkeGearIcon(const QColor &color, int logicalSize = 20);
// Mikrofon; slashed = true ise üstü çizili (kapalı).
QIcon tkeMicIcon(const QColor &color, bool slashed, int logicalSize = 20);

#endif // TKEICONS_H
