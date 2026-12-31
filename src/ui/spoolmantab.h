#ifndef SPOOLMANTAB_H
#define SPOOLMANTAB_H

#include "core/secretbackend.h"
#include "core/spoolmanlink.h"
#include "dialogasker.h"
#include "widgets.h"

#include <OscDatabase.h>

#include <QJsonObject>
#include <QList>
#include <QWidget>

#include <functional>
#include <memory>

class QCheckBox;
class QComboBox;
class QDialog;
class QLabel;
class QLineEdit;
class QPoint;
class QPushButton;
class QTableWidget;
class NewSpoolDialog;
class ReaderAction;
class ReaderConnection;
class SpoolCard;
class SpoolmanTransfer;
class TagAnalyzer;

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
    void hideEvent(QHideEvent *event) override;

private:
    enum class TagAction { Link, Unlink, Find };

    void buildServerDialog();
    void saveUrl();
    void onUserEdited();
    void savePassword();
    // Prepares a request; false while one runs
    bool beginNet();
    bool beginNetOrTell(); // for a click that would be lost
    void withCredentials(std::function<void()> next);
    void setNetBusy(bool busy);
    void updateButtons();
    void loadSpools(std::function<void()> then = {});
    void showSpools(const QList<SpoolmanSpool> &spools);
    void filterSpools();
    void showSpool();
    int selectedRow() const;
    bool selectSpool(int id);
    // How it ended, on its spool only
    void setMark(int spoolId, ui::Outcome outcome);
    void showMark();
    // An action ended; declined: no finished()
    void end(bool ok, const QString &code, int spoolId);
    // false: told why
    bool readyToRead();
    void readUid(TagAction action);
    void onUidRead(const QJsonObject &response);
    // written: just now, for this spool
    void linkTag(const QString &uid, bool written);
    void unlinkTag(const QString &uid);
    // Its tags, after beginNet()
    void unlinkSpool(const SpoolmanSpool &spool);
    void showSpoolMenu(const QPoint &pos);
    void findSpool(const QString &uid);
    // In the list, loaded again if needed
    void showFound(const SpoolmanSpool &spool);
    void newSpool();
    void onTagRead(bool ok, const QString &error);
    void openNewSpool(const osc::spoolman::Offer &offer);
    void createSpool(NewSpoolDialog *dialog);
    void offerWriting();
    void weighSpool();
    void retireSpool();
    void changeLocation();
    void changed(const SpoolmanLink::Result &result, int spoolId);
    void sendToDevice();

    ReaderConnection *m_connection;
    ReaderAction *m_uidReader;
    TagAnalyzer *m_tagReader; // for a new spool
    TagAction m_tagAction = TagAction::Link; // for the UID
    DialogAsker m_asker{this};
    SpoolmanLink *m_spoolman;
    SpoolmanTransfer *m_transfer;
    std::unique_ptr<SecretBackend> m_secrets;
    bool m_netBusy = false;
    QString m_checkedServer; // answered, version logged
    QString m_listServer;    // of the spools shown
    bool m_reload = false;   // after the running request
    int m_keptSpool = 0; // shown whatever is searched for
    int m_tagSpool = 0; // of the tag being read or linked
    int m_markSpool = 0; // of the last action, 0: none
    ui::Outcome m_mark = ui::Outcome::None;
    QString m_writtenUid; // to link after the running request
    QList<SpoolmanSpool> m_spoolList;
    QDialog *m_serverDialog;
    QWidget *m_noServer;
    SpoolCard *m_card;
    QLineEdit *m_search;
    QComboBox *m_order;
    QLineEdit *m_serverUrl;
    QLineEdit *m_user;
    QLineEdit *m_password;
    QCheckBox *m_withoutTag;
    QCheckBox *m_showArchived;
    QLabel *m_nothing;
    QTableWidget *m_spools;
    QPushButton *m_send;
    QPushButton *m_refresh;
    QPushButton *m_relocate;
    QPushButton *m_write;
    QPushButton *m_link;
    QPushButton *m_new;
    QPushButton *m_weigh;
    QPushButton *m_retire;
    QPushButton *m_unlink;
    QPushButton *m_find;
};

#endif // SPOOLMANTAB_H
