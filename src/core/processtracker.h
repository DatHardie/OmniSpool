#ifndef PROCESSTRACKER_H
#define PROCESSTRACKER_H

#include <QList>
#include <QObject>
#include <QString>

// Running long tasks, newest on top
class ProcessTracker : public QObject
{
    Q_OBJECT

public:
    explicit ProcessTracker(QObject *parent = nullptr);

    // Returns a token for progress() and end()
    // shown false: only keeps other actions away
    int begin(const QString &name, bool shown = true);
    // total 0: unknown length
    void progress(int token, int done, int total);
    // What the process does right now
    void setStep(int token, const QString &text);
    void end(int token);

    bool isActive() const;
    bool isShown() const;
    QString name() const;
    int done() const;
    int total() const;
    QString step() const;

signals:
    void changed();

private:
    struct Entry
    {
        int token = 0;
        QString name;
        int done = 0;
        int total = 0;
        QString step;
        bool shown = true;
    };
    Entry top() const; // shown ones first
    QList<Entry> m_entries;
    int m_next = 0;
};

#endif // PROCESSTRACKER_H
