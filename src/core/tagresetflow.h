#ifndef TAGRESETFLOW_H
#define TAGRESETFLOW_H

#include "frontend.h"
#include "taganalysis.h"
#include "tagreset.h"

#include <QObject>

class PasswordStore;
class ReaderConnection;
class TagAnalyzer;
class TagResetJob;

// Analysis, reset plan, question, reset
class TagResetFlow : public QObject
{
    Q_OBJECT

public:
    struct Result
    {
        taganalysis::Report report;
        tagreset::Plan plan;
        QString code;    // empty on success
        QString message; // final text, also on success
    };

    // passwords may be null
    TagResetFlow(ReaderConnection *connection, PasswordStore *passwords, Asker *asker,
                 QObject *parent = nullptr);
    // expectedUid: refuse when another tag lies there
    bool start(const QString &expectedUid, QString *error);
    bool isRunning() const { return m_running; }
    const Result &result() const { return m_result; }

signals:
    void analysed(const taganalysis::Report &report, const tagreset::Plan &plan);
    // Steps of the reset itself
    void stepMessage(const QString &text);
    void finished(bool ok, const QString &error);

private:
    void onAnalysed(bool ok, const QString &error);
    void onReset(bool ok, const QString &error);
    Question question() const;
    void fail(const QString &code, const QString &message);

    TagAnalyzer *m_analyzer;
    TagResetJob *m_job;
    Asker *m_asker;
    QString m_expected;
    Result m_result;
    bool m_running = false;
};

#endif // TAGRESETFLOW_H
