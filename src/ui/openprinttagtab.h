#ifndef OPENPRINTTAGTAB_H
#define OPENPRINTTAGTAB_H

#include <QWidget>

// OpenPrintTag (NFC-V): Hinweis, bis das Format unterstuetzt wird
class OpenPrintTagTab : public QWidget
{
    Q_OBJECT

public:
    explicit OpenPrintTagTab(QWidget *parent = nullptr);
};

#endif // OPENPRINTTAGTAB_H
