#ifndef TAGIDENTITY_H
#define TAGIDENTITY_H

#include "ntagsignature.h"
#include "type5.h"

#include <QByteArray>
#include <QJsonObject>
#include <QLatin1StringView>
#include <QList>
#include <QString>
#include <QStringList>

// Tag identity from the "select" reply
namespace tagid {

struct Identity
{
    QString uid;
    QString atqa;
    QString sak;
    QString type;
    QByteArray getver;
    QByteArray sig;       // NTAG READ_SIG, SLIX2 READ SIGNATURE answer
    bool sigRead = false; // false: reader did not ask
    QByteArray ats;
    QStringList magic;
    bool magicChecked = false; // false: reader did not probe
    // NFC-V only
    QByteArray dsfid;
    type5::SystemInfo system;

    bool isValid() const { return !uid.isEmpty(); }
    int uidBytes() const { return int(uid.size() / 2); }
    bool hasMagic(QLatin1StringView feature) const { return magic.contains(feature); }
    bool isClassic() const;
    bool isNfcV() const;
    // Blocks of a MIFARE Classic tag, 0 otherwise
    int classicBlocks() const;
    // NTAG213/215/216 from GET_VERSION, empty otherwise
    QString ntagModel() const;
    // NTAG and ICODE SLIX2; Unknown otherwise
    ntagsig::Origin origin() const;
    QString chipName() const;
};

enum class Mode { Spoolman, OpenSpool, OpenPrintTag, BambuRead, BambuClone };

struct ModeFit
{
    Mode mode;
    bool possible = false;
    QString note;
};

// Ways to write a Bambu clone
enum class ClonePath {
    None,    // not possible, see reason
    Unknown, // reader did not probe: try CUID write
    Cuid,    // Gen 2: bambuwrite
    Fuid,    // write-once UID: bambuwrite
    Ufuid,   // USCUID backdoor write, then seal
    Gen4Gtu, // CF backdoor write
};

Identity fromResponse(const QJsonObject &response);
QString describe(const Identity &identity);
QStringList magicDescriptions(const Identity &identity);
// Empty unless NTAG or SLIX2 fails the check
QString originWarning(const Identity &identity);
QString modeName(Mode mode);
QList<ModeFit> modes(const Identity &identity);
ClonePath clonePath(const Identity &identity, QString *reason);

} // namespace tagid

#endif // TAGIDENTITY_H
