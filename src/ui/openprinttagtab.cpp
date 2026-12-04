#include "openprinttagtab.h"

#include <QLabel>
#include <QVBoxLayout>

OpenPrintTagTab::OpenPrintTagTab(QWidget *parent)
    : QWidget(parent)
{
    auto *root = new QVBoxLayout(this);
    auto *info = new QLabel(this);
    info->setWordWrap(true);
    info->setTextFormat(Qt::RichText);
    info->setOpenExternalLinks(true);
    info->setText(tr("<b>OpenPrintTag</b> (<a href=\"https://openprinttag.org\">"
                     "openprinttag.org</a>) is not implemented yet.<br><br>"
                     "These tags use ISO/IEC 15693 (NFC-V, e.g. ICODE SLIX2). The RC522 only "
                     "supports ISO 14443A and can neither read nor write them. A reader with "
                     "NFC-V support is needed, e.g. PN5180 or PN7150; the app's serial "
                     "protocol stays the same."));
    root->addWidget(info);
    root->addStretch(1);
}
