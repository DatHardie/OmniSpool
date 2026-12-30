#ifndef COLORBOARD_H
#define COLORBOARD_H

#include "icons.h"

#include <QColor>
#include <QList>
#include <QWidget>

class QComboBox;

// Colors to pick from, as named tiles
class ColorBoard : public QWidget
{
    Q_OBJECT

public:
    struct Tile
    {
        QString name;
        QList<QColor> colors; // empty: unknown
        QString note;         // tooltip
        int id = 0;           // for the page
        QString detail;       // tells equal names apart
        QString shortDetail;  // drawn where detail is too long
    };

    explicit ColorBoard(QWidget *parent = nullptr);

    // Grays first, by hue, noted ones last
    void setTiles(QList<Tile> tiles);
    const QList<Tile> &tiles() const { return m_tiles; }
    // One more tile at the end, e.g. "Own color"
    void setExtra(const QString &text);
    int extra() const { return m_extra.isEmpty() ? -1 : int(m_tiles.size()); }
    // Same start of the names, not shown
    void setPrefix(const QString &prefix);
    QString shownName(const QString &name) const;
    // -1: none
    void setCurrent(int index);
    int current() const { return m_current; }
    // Entries of a combo box; picks set it
    void follow(QComboBox *combo);
    // Tile of a name; case does not matter
    int indexOf(const QString &name);
    // Shows it in a scrolling form
    void reveal(int index);
    QRect tileRect(int index) const;

    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int width) const override;
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    void picked(int index); // by the user

protected:
    bool event(QEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    int count() const { return int(m_tiles.size()) + (m_extra.isEmpty() ? 0 : 1); }
    int columns(int width) const;
    int tileHeight() const;
    int marked() const;
    int tileAt(const QPoint &pos) const;
    QString nameOf(int index) const;
    void pick(int index);
    void readCombo();

    QList<Tile> m_tiles;
    QString m_extra;
    QString m_prefix;
    int m_current = -1;
    int m_marked = -1; // by the arrow keys, not picked
    int m_hovered = -1;
    int m_pressed = -1;
    QComboBox *m_combo = nullptr;
    bool m_changed = false; // the combo box, not read yet
};

#endif // COLORBOARD_H
