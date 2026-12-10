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
    int begin(const QString &name);
    // total 0: unknown length
    void progress(int token, int done, int total);
    void end(int token);

    bool isActive() const;
    QString name() const;
    int done() const;
    int total() const;

signals:
    void changed();

private:
    struct Entry
    {
        int token = 0;
        QString name;
        int done = 0;
        int total = 0;
    };
    QList<Entry> m_entries;
    int m_next = 0;
};

#endif // PROCESSTRACKER_H
