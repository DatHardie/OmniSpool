#ifndef SPOOLMANTAB_H
#define SPOOLMANTAB_H

#include "core/secretbackend.h"
#include "core/spoolmanlink.h"
#include "dialogasker.h"

#include <OscDatabase.h>

#include <QJsonObject>
#include <QList>
#include <QWidget>

#include <functional>
#include <memory>

class QCheckBox;
class QDialog;
class QLineEdit;
class QPoint;
class QPushButton;
class QTableWidget;
class ReaderConnection;
class SpoolCard;
class SpoolmanTransfer;

// Link tag UIDs to Spoolman spools (native tags)
class SpoolmanTab : public QWidget
{
    Q_OBJECT

public:
    explicit SpoolmanTab(ReaderConnection *connection, QWidget *parent = nullptr);

    // For the settings
    QPushButton *sendButton() const { return m_send; }
    QString server() const;
    void editServer();
    // A page wrote this tag for the spool
    void linkWritten(int spoolId, const QString &uid);

signals:
    void logMessage(const QString &text);
    void serverEntered(); // maybe the same
    void serverChanged();
    void finished(bool ok); // a tag was linked, unlinked or found
    void writeWanted(osc::database::Kind kind, const SpoolmanSpool &spool);

protected:
    void showEvent(QShowEvent *event) override;

private:
    void buildServerDialog();
    void saveUrl();
    void onUserEdited();
    void savePassword();
    // Prepares a request; false while one runs
    bool beginNet();
    void withCredentials(std::function<void()> next);
    void setNetBusy(bool busy);
    void updateButtons();
    void loadSpools(std::function<void()> then = {});
    void showSpools(const QList<SpoolmanSpool> &spools);
    void filterSpools();
    void showSpool();
    int selectedRow() const;
    bool selectSpool(int id);
    void readUid(const QString &actionId);
    void linkTag(const QString &uid);
    void unlinkTag(const QString &uid);
    // Its tags, after beginNet()
    void unlinkSpool(const SpoolmanSpool &spool);
    void showSpoolMenu(const QPoint &pos);
    void findSpool(const QString &uid);
    void offerWriting();
    void weighSpool();
    void retireSpool();
    void changed(const SpoolmanLink::Result &result);
    void sendToDevice();
    void onActionFinished(const QString &actionId, const QJsonObject &response);

    ReaderConnection *m_connection;
    DialogAsker m_asker{this};
    SpoolmanLink *m_spoolman;
    SpoolmanTransfer *m_transfer;
    std::unique_ptr<SecretBackend> m_secrets;
    bool m_netBusy = false;
    QString m_checkedServer; // answered, version logged
    QString m_listServer;    // of the spools shown
    bool m_reload = false;   // after the running request
    int m_linkSpool = 0; // chosen when the tag was read
    QString m_writtenUid; // to link after the running request
    QList<SpoolmanSpool> m_spoolList;
    QDialog *m_serverDialog;
    QWidget *m_noServer;
    SpoolCard *m_card;
    QLineEdit *m_search;
    QLineEdit *m_serverUrl;
    QLineEdit *m_user;
    QLineEdit *m_password;
    QCheckBox *m_showArchived;
    QTableWidget *m_spools;
    QPushButton *m_send;
    QPushButton *m_refresh;
    QPushButton *m_write;
    QPushButton *m_link;
    QPushButton *m_weigh;
    QPushButton *m_retire;
    QPushButton *m_unlink;
    QPushButton *m_find;
};

#endif // SPOOLMANTAB_H
