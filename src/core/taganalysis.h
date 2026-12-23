#ifndef TAGANALYSIS_H
#define TAGANALYSIS_H

#include "ntag.h"
#include "tagidentity.h"
#include "tagkeys.h"
#include "type5.h"

#include <OscTagAnalysis.h>

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

// What is on a tag: chip, keys, content
namespace taganalysis {

using Family = osc::taganalysis::Family;
using SectorKind = osc::taganalysis::SectorKind;

struct Sector
{
    int index = 0;
    tagkeys::Key keyA;      // empty: no known key opens it
    tagkeys::Key keyB;      // empty: not known
    bool keyBReadable = false;
    QByteArray access;      // 3 bytes, empty if not read
    quint8 gpb = 0;
    QByteArray blocks;      // as read, empty if not read
    SectorKind kind = SectorKind::Unread;

    bool opened() const { return !keyA.isEmpty(); }
    // C1C2C3 of the trailer, -1 unknown
    int trailerCondition() const;
};

using Content = osc::taganalysis::Content;

struct Report
{
    tagid::Identity identity;
    Family family = Family::None;
    // MIFARE Classic
    QList<Sector> sectors;
    int block0Writable = -1; // -1 not checked
    // Magic Classic tag whose block 0 claims another type
    QByteArray wrongTypeBlock0; // read with "anytype"
    QByteArray wrongTypeKey;
    bool wrongTypeKeyB = false;
    bool wrongType() const { return !wrongTypeBlock0.isEmpty(); }
    // NTAG213/215/216
    ntag::TagInfo ntag;
    QByteArray ntagPassword; // verified PWD+PACK, if needed
    QList<QByteArray> ntagRefused; // saved ones the tag refused
    // NFC-V
    type5::Memory type5;
    // Content found
    Content content = Content::Unknown;
    QString contentDetail;
};

osc::taganalysis::Sector toCore(const Sector &sector);
osc::taganalysis::Report toCore(const Report &report);
Report fromCore(const osc::taganalysis::Report &report);
SectorKind classify(const Sector &sector);
// Sets kinds and content from the raw data
void evaluate(Report *report);
// NXP data sheet Rev. 3.2, 8.5.6 Tables 5-7
QByteArray ntagDeliveryData(const QString &type, int bytes);
QString contentName(Content content);

// One labelled entry of the summary
struct Field
{
    QString label;
    QStringList lines;
};
QList<Field> summary(const Report &report);
QStringList details(const Report &report);
// Summary first, then the details
QStringList describe(const Report &report, const QList<Field> &extra = {});
// e.g. "0–3, 5"
QString sectorList(const QList<int> &sectors);
// "Sector 3: ..." or "Sectors 3–5: ..."
QString sectorText(const QList<int> &sectors, const QString &reason);

} // namespace taganalysis

#endif // TAGANALYSIS_H
