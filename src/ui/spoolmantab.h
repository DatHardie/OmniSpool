#ifndef SPOOLMANTAB_H
#define SPOOLMANTAB_H

#include "core/secretbackend.h"
#include "core/spoolmanlink.h"
#include "dialogasker.h"

#include <QJsonObject>
#include <QList>
#include <QWidget>

#include <functional>
#include <memory>

class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;
class ReaderConnection;

// Link tag UIDs to Spoolman spools (native tags)
class SpoolmanTab : public QWidget
{
    Q_OBJECT

public:
    explicit SpoolmanTab(ReaderConnection *connection, QWidget *parent = nullptr);

signals:
    void logMessage(const QString &text);

protected:
    void showEvent(QShowEvent *event) override;

private:
    void saveUrl();
    void onUserEdited();
    void savePassword();
    // Prepares a request; false while one runs
    bool beginNet();
    void withCredentials(std::function<void()> next);
    void setNetBusy(bool busy);
    void updateButtons();
    void testConnection();
    void loadSpools(std::function<void()> then = {});
    void showSpools(const QList<SpoolmanSpool> &spools);
    int selectedRow() const;
    bool selectSpool(int id);
    void readUid(const QString &actionId);
    void linkTag();
    void unlinkTag();
    void findSpool(const QString &uid);
    void onActionFinished(const QString &actionId, const QJsonObject &response);

    ReaderConnection *m_connection;
    DialogAsker m_asker{this};
    SpoolmanLink *m_spoolman;
    std::unique_ptr<SecretBackend> m_secrets;
    bool m_passwordKnown = false;
    QString m_hintedServer; // password hint shown for it
    bool m_netBusy = false;
    QString m_uid;
    QList<SpoolmanSpool> m_spoolList;
    QLineEdit *m_serverUrl;
    QLineEdit *m_user;
    QLineEdit *m_password;
    QCheckBox *m_showArchived;
    QTableWidget *m_spools;
    QLabel *m_uidLabel;
    QPushButton *m_test;
    QPushButton *m_refresh;
    QPushButton *m_readUid;
    QPushButton *m_link;
    QPushButton *m_unlink;
    QPushButton *m_find;
};

#endif // SPOOLMANTAB_H
