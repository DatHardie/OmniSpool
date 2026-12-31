#ifndef PROCESSBAR_H
#define PROCESSBAR_H

#include <OscBar.h>

#include <QObject>

class ReaderConnection;

// One bar over all commands of a process
class ProcessBar : public QObject
{
    Q_OBJECT

public:
    ProcessBar(ReaderConnection *connection, QObject *parent);

    // token: of ProcessTracker
    void start(int token);
    int token() const { return m_token; }
    // As in osc::FlowNext
    void stage(int done, int total);
    // As in osc::JobNext; a count shows it
    void step(int done, int total, int part);

private:
    void show();

    ReaderConnection *m_connection;
    osc::Bar m_bar;
    int m_token = 0;
};

#endif // PROCESSBAR_H
