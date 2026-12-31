#ifndef MESSAGELINE_H
#define MESSAGELINE_H

#include "uihelpers.h"
#include "widgets.h"

#include <functional>

class LogView;
class QProgressBar;
class ProcessStatus;
class ReaderConnection;

// Last message, running task, history above it
class MessageLine : public ui::Card
{
    Q_OBJECT

public:
    // The history covers the lower part of area
    MessageLine(ReaderConnection *connection, QWidget *area, QWidget *parent = nullptr);

    void add(const QString &text);
    void add(const ui::LogLink &link);
    void addGood(const QString &text);
    // A step of the task, for the history
    void addStep(const QString &text);
    // Marks the message of the same moment
    void setOutcome(bool ok);
    // Empty text: over; total 0: unknown length
    // web: works without the reader, which comes first
    void setTask(const QString &text, int done = 0, int total = 0, bool web = false);
    // Belongs to what the line shows; empty: over
    void offerCancel(const QObject *owner, std::function<void()> cancel, bool web = false);
    void showHistory(bool show);

signals:
    void linkActivated(const QString &href);

protected:
    bool eventFilter(QObject *object, QEvent *event) override;
    void changeEvent(QEvent *event) override;
    void customEvent(QEvent *event) override;

private:
    QString stamp() const;
    void showDot();
    bool isReaderFirst() const;
    const std::function<void()> *shownStop() const;
    void showLine();
    void placeHistory();

    ReaderConnection *m_connection;
    QWidget *m_area;
    ui::Card *m_history;
    LogView *m_log;
    QWidget *m_dot;
    ui::ElidedLabel *m_text;
    QLabel *m_link;
    QProgressBar *m_bar;
    QWidget *m_processRoom; // gives way to a task
    ProcessStatus *m_process;
    QPushButton *m_cancel;
    QPushButton *m_open;
    QString m_last;
    QString m_task;
    bool m_web = false;   // the task runs without the reader
    bool m_newer = false; // message since the task began
    bool m_quiet = false; // that message stays
    bool m_linked = false; // m_last has a link
    ui::Outcome m_state = ui::Outcome::None; // of the message shown
    ui::Outcome m_outcome = ui::Outcome::None;
    bool m_fresh = false; // outcome told just now
    bool m_told = false;  // message told just now
    struct Stop
    {
        const QObject *owner;
        std::function<void()> cancel;
        bool web;
    };
    QList<Stop> m_stops;
};

#endif // MESSAGELINE_H
