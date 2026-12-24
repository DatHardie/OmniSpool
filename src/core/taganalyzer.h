#ifndef TAGANALYZER_H
#define TAGANALYZER_H

#include "passwordstore.h"
#include "taganalysis.h"

#include <OscAnalyzer.h>

#include <QJsonObject>
#include <QObject>
#include <QStringList>

#include <vector>

class ReaderConnection;

// Reads a tag with known keys, never writes
// The steps come from osc::Analyzer
class TagAnalyzer : public QObject
{
    Q_OBJECT

public:
    // passwords may be null
    TagAnalyzer(ReaderConnection *connection, PasswordStore *passwords, QObject *parent = nullptr);

    // false: not started, see error
    bool start(QString *error);
    // Name in the status bar
    void setProcessName(const QString &name);
    // Also tried, e.g. keys of a clone
    void setMoreKeys(const tagkeys::Keys &keys) { m_moreKeys = keys; }
    // One more to try, after the saved ones
    void setPassword(const QString &name, PasswordStore::Fetch fetch);
    // One saved password also on tags that count wrong ones
    void setTryLimited(bool on) { m_tryLimited = on; }
    bool isRunning() const { return m_state != State::Idle; }
    // Both complete after finished()
    const taganalysis::Report &report() const { return m_report; }
    const tagkeys::Keys &keys() const { return m_keys; }
    // One may fit; NFC-V: not tried
    bool passwordSaved() const;
    // After finished(false): reader code, no_answer or failed
    const QString &errorCode() const { return m_errorCode; }

signals:
    void finished(bool ok, const QString &error);

private:
    enum class State { Idle, Command, Passwords };

    void onActionFinished(const QString &actionId, const QJsonObject &response);
    void onBusyChanged(bool busy);
    void proceed(const osc::Analyzer::Next &next);
    bool send(const osc::Analyzer::Next &next);
    void fetchPasswords(QStringList names);

    ReaderConnection *m_connection;
    int m_process = 0; // status bar token
    QString m_processName;
    QString m_errorCode;
    PasswordStore *m_passwords;
    QString m_chosen;
    PasswordStore::Fetch m_fetch; // empty: from the store
    osc::Analyzer m_analyzer;
    State m_state = State::Idle;
    taganalysis::Report m_report;
    tagkeys::Keys m_keys;
    tagkeys::Keys m_moreKeys;
    std::vector<osc::Bytes> m_saved; // passwords fetched so far
    int m_step = 0;
    int m_run = 0;
    bool m_answered = false;
    bool m_tryLimited = true;
};

#endif // TAGANALYZER_H
