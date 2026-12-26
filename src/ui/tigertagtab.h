#ifndef TIGERTAGTAB_H
#define TIGERTAGTAB_H

#include "core/tigertag.h"
#include "dialogasker.h"
#include "uihelpers.h"

#include <QList>
#include <QWidget>

class PasswordStore;
class ReaderConnection;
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

signals:
    void logMessage(const QString &text);
    void logLink(const ui::LogLink &link);

private:
    void fillLists();
    void refillLists();
    void onBrandChanged();
    void onProductChanged();
    void onMaterialChanged();
    QStringList errors() const;
    void updateStatus();
    void writeTag();
    void updateDatabaseInfo();
    void updateDatabase();
    void onRead(bool ok);
    const osc::tigerdb::Product *product() const; // nullptr: own values
    void showValues(const tigertag::Data &data);
    void showTemperatures(const tigertag::Data &data);

    TigerTagDb *m_db;
    TigerTagRead *m_reader;
    TigerTagWrite *m_writer;
    DialogAsker m_asker{this};
    QList<osc::tigerdb::Product> m_products; // of the brand
    tigertag::Data m_blank;
    // Read from the tag, not shown
    quint8 m_alpha = 255;
    quint8 m_tagIndex = 0;

    QComboBox *m_brand;
    QComboBox *m_product;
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
    QLabel *m_dbInfo;
    QPushButton *m_dbUpdate;
};

#endif // TIGERTAGTAB_H
