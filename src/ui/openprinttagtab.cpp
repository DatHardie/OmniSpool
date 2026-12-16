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
                     "NFC-V support is needed: so far the PN5180, CLRC663, PN7150 and PN7160 (not tested on "
                     "hardware yet).<br><br>"
                     "With such a reader, Diagnostics already recognizes these tags and shows "
                     "their memory."));
    root->addWidget(info);
    root->addStretch(1);
}
