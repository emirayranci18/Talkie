#ifndef TKETITLEBAR_H
#define TKETITLEBAR_H

#include <QUrl>
#include <QWidget>

class QLabel;
class QPushButton;
class QToolButton;

// Çerçevesiz pencerenin kendi başlık çubuğu: boş yerinden tutup taşıma, çift tık ile büyütme,
// küçült / büyüt / kapat düğmeleri ve (varsa) "yeni sürüm" düğmesi.
class TkeTitleBar : public QWidget
{
    Q_OBJECT

public:
    explicit TkeTitleBar(QWidget *parent = nullptr);

    void setTitle(const QString &title);
    void setMinMaxVisible(bool visible); // ayarlar penceresi gibi pencerelerde yalnızca kapat kalır
    void setMaximized(bool maximized);   // büyüt düğmesinin simgesi: büyüt / geri al
    void showUpdate(const QString &version, const QUrl &pageUrl);

signals:
    void minimizeRequested();
    void maximizeToggleRequested();
    void closeRequested();
    void updateClicked(const QUrl &pageUrl);

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;

private:
    QLabel *m_title = nullptr;
    QPushButton *m_update = nullptr;
    QToolButton *m_min = nullptr;
    QToolButton *m_max = nullptr;
    QToolButton *m_close = nullptr;
    QUrl m_updateUrl;
    bool m_minMaxVisible = true;
};

#endif // TKETITLEBAR_H
