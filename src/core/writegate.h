#ifndef WRITEGATE_H
#define WRITEGATE_H

#include "frontend.h"
#include "passwordstore.h"
#include "taganalysis.h"

#include <QObject>

#include <functional>
#include <vector>

class ReaderConnection;
class TagAnalyzer;

// Analyses the tag before a mode writes
class WriteGate : public QObject
{
    Q_OBJECT

public:
    // Reasons against writing; empty allows it
    using Check = std::function<std::vector<osc::Text>(const taganalysis::Report &)>;

    // passwords may be null
    WriteGate(ReaderConnection *connection, PasswordStore *passwords, QObject *parent = nullptr);

    // Calls cleared() only if check() finds nothing
    bool start(const QString &mode, Check check, std::function<void()> cleared);
    // Also tried while checking
    void setMoreKeys(const tagkeys::Keys &keys);
    // See TagAnalyzer
    void setTryLimited(bool on);
    // See TagAnalyzer
    void setPassword(const QString &name, PasswordStore::Fetch fetch);
    bool isRunning() const;
    const taganalysis::Report &report() const;
    // After refused(): "refused", or why the analysis failed
    const QString &code() const { return m_code; }
    // Shown when writing starts
    static QString keepTagHint();
    // False and a log line if another tag lies there
    bool isCheckedTag(const QString &uid);

signals:
    void logMessage(const QString &text);
    void hint(const Hint &hint);
    // Check failed or refused; nothing written
    void refused(const QString &message);

private:
    void onFinished(bool ok, const QString &error);

    ReaderConnection *m_connection;
    TagAnalyzer *m_analyzer;
    QString m_mode;
    QString m_code;
    Check m_check;
    std::function<void()> m_cleared;
};

#endif // WRITEGATE_H
