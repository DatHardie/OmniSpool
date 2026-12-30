#ifndef LOGVIEW_H
#define LOGVIEW_H

#include <QPlainTextEdit>

// Read-only log with clickable links
class LogView : public QPlainTextEdit
{
    Q_OBJECT

public:
    explicit LogView(QWidget *parent = nullptr);

    // Link part: start/length in text, -1 for none
    void appendLine(const QString &text, qsizetype linkStart = -1, qsizetype linkLength = 0,
                    const QString &href = {});

signals:
    void linkActivated(const QString &href);

protected:
    void changeEvent(QEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    QCursor m_cursor;
    QString m_pressed;
};

#endif // LOGVIEW_H
