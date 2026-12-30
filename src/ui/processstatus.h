#ifndef PROCESSSTATUS_H
#define PROCESSSTATUS_H

#include <QJsonObject>
#include <QTimer>
#include <QWidget>

class QLabel;
class QProgressBar;
class ReaderConnection;

namespace ui {
class ElidedLabel;
}

// The running process, hidden without one
class ProcessStatus : public QWidget
{
    Q_OBJECT

public:
    static constexpr int IdleDelayMs = 300; // no flicker between commands

    explicit ProcessStatus(ReaderConnection *connection, QWidget *parent = nullptr);

    QString text() const;
    QString step() const;
    // -1: hidden, 0: busy without length
    int percent() const;

signals:
    void changed();

private:
    void refresh();
    void showIdle();
    void onEvent(const QJsonObject &event);

    ReaderConnection *m_connection;
    QLabel *m_label;
    ui::ElidedLabel *m_step;
    QProgressBar *m_bar;
    QTimer m_idle;
    int m_eventDone = -1;
    int m_eventTotal = 0;
};

#endif // PROCESSSTATUS_H
