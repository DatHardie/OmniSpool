#ifndef WIRINGVIEW_H
#define WIRINGVIEW_H

#include <QList>
#include <QString>
#include <QWidget>

// Drawing of the wires between board and reader
class WiringView : public QWidget
{
    Q_OBJECT

public:
    struct Wire
    {
        QString pin;  // of the board, as printed on it
        QString role; // on the reader
    };

    explicit WiringView(QWidget *parent = nullptr);

    void show(const QString &board, const QString &reader, const QList<Wire> &wires);
    const QList<Wire> &wires() const { return m_wires; }

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    int rowHeight() const;
    int headHeight() const;

    QString m_board;
    QString m_reader;
    QList<Wire> m_wires;
};

#endif // WIRINGVIEW_H
