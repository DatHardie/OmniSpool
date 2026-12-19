#ifndef TAGANALYZER_H
#define TAGANALYZER_H

#include "taganalysis.h"

#include <QJsonObject>
#include <QObject>
#include <QStringList>

class PasswordStore;
class ReaderConnection;

// Reads a tag with known keys, never writes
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
    bool isRunning() const { return m_state != State::Idle; }
    const taganalysis::Report &report() const { return m_report; }
    const tagkeys::Keys &keys() const { return m_keys; }
    // After finished(false): reader code, no_answer or failed
    const QString &errorCode() const { return m_errorCode; }

signals:
    void finished(bool ok, const QString &error);

private:
    enum class State { Idle, Select, Keys, ReadSector, ReadTrailer, CheckKeyB, ProbeBlock0, NtagRead,
                       ProbeType, Type5Info, Type5Size, Type5Read, Type5Nxp, Type5Sig };

    void onActionFinished(const QString &actionId, const QJsonObject &response);
    void onBusyChanged(bool busy);
    bool send(State state, QJsonObject command);
    QString stepText(State state) const;
    void onSelected(const QJsonObject &response);
    void fetchPasswords(QStringList names);
    void startMemory();
    void readSector();
    void readTrailer();
    void takeTrailer(const QByteArray &trailer);
    void checkKeyB();
    void nextSector();
    void readNtag();
    void onNtag(bool ok, const QJsonObject &response);
    QList<tagkeys::Key> ordered(const QList<tagkeys::Key> &keys, tagkeys::Source preferred) const;
    void proceed(bool sent);
    void probeType();
    void startType5();
    void readType5();
    void onType5(const QByteArray &data);
    // SLIX2: page protection, signature, then finish
    void readNxpInfo();
    void readSignature();
    void finish();
    void fail(const QString &error);

    ReaderConnection *m_connection;
    int m_process = 0; // status bar token
    QString m_processName;
    QString m_replyCode;
    QString m_errorCode;
    PasswordStore *m_passwords;
    State m_state = State::Idle;
    taganalysis::Report m_report;
    tagkeys::Keys m_keys;
    tagkeys::Keys m_moreKeys;
    QList<tagkeys::Key> m_candidates;
    int m_sector = 0;
    int m_candidate = 0;
    int m_typeProbe = 0; // key of the wrong-type probe
    int m_password = -1; // NTAG: -1 without password
    // NFC-V: request, abilities of the tag
    int m_count = 0;       // blocks asked for
    int m_singles = 0;     // blocks left to read one by one
    bool m_singleFailed = false;
    bool m_multiple = true; // READ MULTIPLE BLOCKS
    bool m_option = true;   // lock status with the data
    bool m_optionWorks = false;
    bool m_plainWorks = false;
    int m_sigTries = 0; // READ SIGNATURE requests sent
    tagkeys::Source m_preferA = tagkeys::Source::Transport;
    tagkeys::Source m_preferB = tagkeys::Source::Transport;
    int m_step = 0;
    int m_run = 0;
    bool m_answered = false;
};

#endif // TAGANALYZER_H
