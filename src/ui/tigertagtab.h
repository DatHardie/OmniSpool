#ifndef TIGERTAGTAB_H
#define TIGERTAGTAB_H

#include "core/tigertag.h"
#include "dialogasker.h"
#include "uihelpers.h"

#include <QList>
#include <QWidget>

class ColorBoard;
class PasswordStore;
class ReaderConnection;
class SpoolBanner;
class SpoolCard;
struct SpoolmanSpool;
class TigerTagDb;
class TigerTagRead;
class TigerTagWrite;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QToolButton;

// TigerTag (own values) and TigerTag+ (a product)
class TigerTagTab : public QWidget
{
    Q_OBJECT

public:
    TigerTagTab(TigerTagDb *database, ReaderConnection *connection, PasswordStore *store,
                QWidget *parent = nullptr);

    tigertag::Data data() const;
    void setData(const tigertag::Data &data);
    // For a Spoolman spool, until written or closed
    void fillFrom(const SpoolmanSpool &spool);
    void endSpool();

signals:
    void logMessage(const QString &text);
    void logLink(const ui::LogLink &link);
    void databaseWanted();
    void finished(bool ok); // a tag was read or written
    void written(int spool, const QString &uid); // for fillFrom()

private:
    // As chosen; its materials differ from Spoolman's
    QStringList filamentNames() const;
    void checkSpool(); // still its filament?
    void fillLists();
    void refillLists();
    void onBrandChanged();
    void onSeriesChanged();
    void showProducts();
    void selectProduct(int index); // in m_products, -1: own values
    void onMaterialChanged();
    QStringList errors() const;
    void updateStatus();
    void writeTag();
    void onRead(bool ok);
    const osc::tigerdb::Product *product() const; // nullptr: own values
    void showValues(const tigertag::Data &data);
    void showTemperatures(const tigertag::Data &data);
    void showChoice();
    bool isBlank(const tigertag::Data &data) const; // no own value yet
    void showState(const QString &text);

    TigerTagDb *m_db;
    TigerTagRead *m_reader;
    TigerTagWrite *m_writer;
    DialogAsker m_asker{this};
    QList<osc::tigerdb::Product> m_products; // of the brand
    int m_product = -1;                      // the chosen one of them
    bool m_ownOpen = false;
    tigertag::Data m_blank;
    // Read from the tag, not shown
    quint8 m_alpha = 255;

    SpoolBanner *m_banner;
    int m_leftOfSpool = 0; // g
    bool m_ownNozzle = false; // Spoolman knows it
    bool m_ownBed = false;
    QComboBox *m_brand;
    QComboBox *m_series;
    ColorBoard *m_board;
    QLabel *m_hint;
    QWidget *m_own; // fields for own values
    SpoolCard *m_card;
    QComboBox *m_material;
    QComboBox *m_aspect;
    QComboBox *m_aspect2;
    QList<QLineEdit *> m_colors;
    QList<QToolButton *> m_colorButtons; // one per color
    QSpinBox *m_minTemp;
    QSpinBox *m_maxTemp;
    QSpinBox *m_bedMin;
    QSpinBox *m_bedMax;
    QSpinBox *m_dryTemp;
    QSpinBox *m_dryTime;
    QSpinBox *m_weight;
    QSpinBox *m_remaining;
    QComboBox *m_diameter;
    QDoubleSpinBox *m_td;
    QLineEdit *m_message;
    QPushButton *m_write;
    QPushButton *m_read;
    QLabel *m_state;
};

#endif // TIGERTAGTAB_H
