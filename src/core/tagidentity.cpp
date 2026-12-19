#include "tagidentity.h"

#include "protocol.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QRegularExpression>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace tagid {

namespace {

bool isHex(const QString &text)
{
    static const QRegularExpression re(u"^([0-9A-Fa-f]{2})+$"_s);
    return re.match(text).hasMatch();
}

QByteArray hexBytes(const QJsonValue &value)
{
    const QString text = value.toString();
    return isHex(text) ? QByteArray::fromHex(text.toLatin1()) : QByteArray();
}

QString hex(const QByteArray &bytes)
{
    return QString::fromLatin1(bytes.toHex().toUpper());
}

// GET_VERSION byte 2 low nibble, AN10833 Table 1
int productType(const QByteArray &getver)
{
    return getver.size() == 8 ? quint8(getver.at(2)) & 0x0F : -1;
}

} // namespace

bool Identity::isClassic() const
{
    return classicBlocks() > 0;
}

bool Identity::isNfcV() const
{
    return type == proto::TypeIso15693;
}

int Identity::classicBlocks() const
{
    if (type == proto::str("MIFARE_MINI"))
        return 20;
    if (type == proto::str("MIFARE_1K"))
        return 64;
    if (type == proto::str("MIFARE_4K"))
        return 256;
    return 0;
}

QString Identity::ntagModel() const
{
    if (productType(getver) != 0x04)
        return {};
    // Storage byte, NTAG21x data sheet Table 28
    switch (quint8(getver.at(6))) {
    case 0x0F:
        return u"NTAG213"_s;
    case 0x11:
        return u"NTAG215"_s;
    case 0x13:
        return u"NTAG216"_s;
    default:
        return {};
    }
}

ntagsig::Origin Identity::origin() const
{
    if (isNfcV()) {
        if (!type5::isSlix2(uid))
            return ntagsig::Origin::Unknown;
        // Signed UID: least significant byte first
        QByteArray message = QByteArray::fromHex(uid.toLatin1());
        std::reverse(message.begin(), message.end());
        return ntagsig::origin(message, sig, sigRead, ntagsig::Key::Icode);
    }
    if (ntagModel().isEmpty())
        return ntagsig::Origin::Unknown;
    return ntagsig::origin(QByteArray::fromHex(uid.toLatin1()), sig, sigRead);
}

QString Identity::chipName() const
{
    if (isNfcV()) {
        const QString name = type5::chipName(uid, system.icRef);
        //: %1 = NTAG model or ICODE SLIX2
        return origin() == ntagsig::Origin::Other
                   ? QCoreApplication::translate("tagid", "%1 clone (NXP signature invalid)").arg(name)
                   : name;
    }
    const QString model = ntagModel();
    if (!model.isEmpty()) {
        const quint8 vendor = quint8(getver.at(1));
        if (vendor != 0x04) {
            //: %1 = NTAG model, %2 = vendor byte of GET_VERSION
            return QCoreApplication::translate("tagid", "%1 compatible (vendor %2)").arg(model, hex(getver.mid(1, 1)));
        }
        //: %1 = NTAG model or ICODE SLIX2
        return origin() == ntagsig::Origin::Other
                   ? QCoreApplication::translate("tagid", "%1 clone (NXP signature invalid)").arg(model)
                   : model;
    }
    if (productType(getver) == 0x03)
        return u"MIFARE Ultralight EV1"_s;
    if (productType(getver) == 0x04)
        return QCoreApplication::translate("tagid", "NTAG (unknown size)");
    const QString uid7 = uidBytes() == 7 ? QCoreApplication::translate("tagid", " (7-byte UID)") : QString();
    switch (classicBlocks()) {
    case 20:
        return u"MIFARE Mini"_s + uid7;
    case 64:
        return u"MIFARE Classic 1K"_s + uid7;
    case 256:
        return u"MIFARE Classic 4K"_s + uid7;
    default:
        break;
    }
    if (type == proto::str("ULTRALIGHT_NTAG"))
        return QCoreApplication::translate("tagid", "MIFARE Ultralight, Ultralight C or NTAG203 (no GET_VERSION)");
    return QCoreApplication::translate("tagid", "Unknown tag (SAK %1)").arg(sak);
}

Identity fromResponse(const QJsonObject &response)
{
    Identity id;
    if (response.value(proto::str(SP_KEY_STATUS)).toString() != proto::str(SP_ST_OK))
        return id;
    const QString uid = response.value(proto::str(SP_KEY_UID)).toString();
    if (!isHex(uid))
        return id;
    id.uid = uid.toUpper();
    id.atqa = response.value(proto::str(SP_KEY_ATQA)).toString().toUpper();
    id.sak = response.value(proto::str(SP_KEY_SAK)).toString().toUpper();
    id.type = response.value(proto::str(SP_KEY_TYPE)).toString();
    id.getver = hexBytes(response.value(proto::str(SP_KEY_GETVER)));
    const QJsonValue sig = response.value(proto::str(SP_KEY_SIG));
    id.sigRead = sig.isString(); // empty: the tag did not answer
    id.sig = hexBytes(sig);
    id.ats = hexBytes(response.value(proto::str(SP_KEY_ATS)));
    id.dsfid = hexBytes(response.value(proto::str(SP_KEY_DSFID)));
    id.system = type5::parseSystemInfo(hexBytes(response.value(proto::KeySystemInfo)), false);
    const QJsonValue magic = response.value(proto::str(SP_KEY_MAGIC));
    id.magicChecked = magic.isArray();
    for (const QJsonValue &v : magic.toArray()) {
        if (v.isString())
            id.magic.append(v.toString());
    }
    return id;
}

QString describe(const Identity &identity)
{
    if (identity.isNfcV()) {
        //: %1 = chip, %2 = UID, %3 = DSFID
        QString text = QCoreApplication::translate("tagid", "%1, UID %2, DSFID %3")
                           .arg(identity.chipName(), identity.uid, hex(identity.dsfid));
        if (!identity.system.afi.isEmpty())
            text += QCoreApplication::translate("tagid", ", AFI %1").arg(hex(identity.system.afi));
        if (identity.system.blocks > 0)
            text += QCoreApplication::translate("tagid", ", %1 blocks of %2 bytes")
                        .arg(identity.system.blocks)
                        .arg(identity.system.blockSize);
        return text;
    }
    //: %1 = chip, %2 = UID, %3 = ATQA, %4 = SAK
    QString text = QCoreApplication::translate("tagid", "%1, UID %2, ATQA %3, SAK %4")
                       .arg(identity.chipName(), identity.uid, identity.atqa, identity.sak);
    if (!identity.ats.isEmpty())
        text += QCoreApplication::translate("tagid", ", ATS %1").arg(hex(identity.ats));
    return text;
}

QString originWarning(const Identity &identity)
{
    if (identity.origin() != ntagsig::Origin::Other)
        return {};
    if (identity.isNfcV())
        return QCoreApplication::translate("tagid", "Not an NXP original: the tag has no valid NXP signature and may "
                                                    "behave differently from the data sheet.");
    return QCoreApplication::translate("tagid", "Not an NXP original: the tag has no valid NXP signature and may behave "
                                                "differently from the data sheet. Clones we tested apply a new password "
                                                "only after a restart; the reader firmware restarts them and checks the "
                                                "protection since firmware 36.");
}

QStringList magicDescriptions(const Identity &identity)
{
    if (identity.isNfcV())
        return {};
    if (!identity.magicChecked)
        return {QCoreApplication::translate("tagid", "Magic card features not checked (the reader cannot probe).")};
    if (identity.magic.isEmpty())
        return {QCoreApplication::translate("tagid", "No magic card features found.")};
    QStringList out;
    for (const QString &m : identity.magic) {
        if (m == proto::str(SP_MAGIC_GEN1A))
            out << QCoreApplication::translate("tagid", "Gen 1a: UID changeable through the backdoor commands 40/43.");
        else if (m == proto::str(SP_MAGIC_GEN1B))
            out << QCoreApplication::translate("tagid", "Gen 1b: backdoor command 40 without 43.");
        else if (m == proto::str(SP_MAGIC_USCUID))
            out << QCoreApplication::translate("tagid", "USCUID/UFUID: configuration readable through the backdoor (sealable).");
        else if (m == proto::str(SP_MAGIC_GDM))
            out << QCoreApplication::translate("tagid", "GDM: magic authentication (command 80).");
        else if (m == proto::str(SP_MAGIC_GEN2))
            out << QCoreApplication::translate("tagid", "Gen 2 (CUID): block 0 writable with normal write commands.");
        else if (m == proto::str(SP_MAGIC_FUID))
            out << QCoreApplication::translate("tagid", "FUID: UID can be written once and is not written yet (AA55C396).");
        else if (m == proto::str(SP_MAGIC_GEN3))
            out << QCoreApplication::translate("tagid", "Gen 3: block 0 readable without authentication (APDU commands).");
        else if (m == proto::str(SP_MAGIC_GEN4GTU))
            out << QCoreApplication::translate("tagid", "Gen 4 GTU (Ultimate): CF commands with the default password.");
        else if (m == proto::str(SP_MAGIC_NTAG21X))
            out << QCoreApplication::translate("tagid", "Magic NTAG21x: hidden configuration pages (F0h).");
        else
            out << QCoreApplication::translate("tagid", "%1 (unknown feature).").arg(m);
    }
    return out;
}

QString modeName(Mode mode)
{
    switch (mode) {
    case Mode::Spoolman:
        return u"Spoolman"_s;
    case Mode::OpenSpool:
        return u"OpenSpool"_s;
    case Mode::OpenPrintTag:
        return u"OpenPrintTag"_s;
    case Mode::BambuRead:
        return QCoreApplication::translate("tagid", "Bambu Lab: read original");
    case Mode::BambuClone:
        return QCoreApplication::translate("tagid", "Bambu Lab: clone target");
    }
    return {};
}

ClonePath clonePath(const Identity &identity, QString *reason)
{
    const auto fail = [reason](const QString &text) {
        if (reason)
            *reason = text;
        return ClonePath::None;
    };
    if (identity.classicBlocks() != 64)
        return fail(QCoreApplication::translate("tagid", "A Bambu Lab clone needs a MIFARE Classic 1K card."));
    if (identity.uidBytes() != 4)
        return fail(QCoreApplication::translate("tagid", "A Bambu Lab clone needs a card with a 4-byte UID."));
    if (!identity.magicChecked)
        return ClonePath::Unknown;
    if (identity.hasMagic(proto::str(SP_MAGIC_GEN4GTU)))
        return ClonePath::Gen4Gtu;
    if (identity.hasMagic(proto::str(SP_MAGIC_USCUID)))
        return ClonePath::Ufuid;
    if (identity.hasMagic(proto::str(SP_MAGIC_FUID)))
        return ClonePath::Fuid;
    if (identity.hasMagic(proto::str(SP_MAGIC_GEN2)))
        return ClonePath::Cuid;
    if (identity.hasMagic(proto::str(SP_MAGIC_GEN1A)) || identity.hasMagic(proto::str(SP_MAGIC_GEN1B))) {
        return fail(QCoreApplication::translate("tagid", "Gen 1 cards answer the backdoor command 0x40, and the AMS rejects such "
                       "cards (Bambu Research Group RFID Tag Guide)."));
    }
    if (identity.hasMagic(proto::str(SP_MAGIC_GEN3)))
        return fail(QCoreApplication::translate("tagid", "Writing Gen 3 cards (APDU commands) is not implemented."));
    if (identity.hasMagic(proto::str(SP_MAGIC_GDM)))
        return fail(QCoreApplication::translate("tagid", "Writing GDM cards through the magic authentication is not implemented."));
    return fail(QCoreApplication::translate("tagid", "No writable magic card found: the UID of this card cannot be changed. "
                   "(Gen 2 cards are only detected while sector 0 has the transport key FFFFFFFFFFFF.)"));
}

QList<ModeFit> modes(const Identity &identity)
{
    QList<ModeFit> out;
    if (!identity.isValid())
        return out;

    out.append({Mode::Spoolman, true, QCoreApplication::translate("tagid", "links the UID only, nothing is written onto the tag")});

    ModeFit openSpool{Mode::OpenSpool, false, QString()};
    const QString model = identity.ntagModel();
    if (!model.isEmpty()) {
        openSpool.possible = true;
        openSpool.note = model == u"NTAG213"_s ? QCoreApplication::translate("tagid", "NDEF on NTAG213, only if the data fits (144 bytes)")
                                               : QCoreApplication::translate("tagid", "NDEF on %1").arg(model);
        if (identity.hasMagic(proto::str(SP_MAGIC_NTAG21X)))
            openSpool.note += QCoreApplication::translate("tagid", "; magic NTAG: whether it behaves like a genuine NTAG is not tested");
        if (identity.origin() == ntagsig::Origin::Other)
            openSpool.note += QCoreApplication::translate("tagid", "; not an NXP original, may behave differently");
    } else if (identity.classicBlocks() == 64 || identity.classicBlocks() == 256) {
        openSpool.possible = true;
        openSpool.note = QCoreApplication::translate("tagid", "NDEF on MIFARE Classic (NXP AN1304); of the known readers only "
                            "OpenSpool's ESPHome firmware reads it");
        if (identity.uidBytes() == 7)
            openSpool.note += QCoreApplication::translate("tagid", "; with a 7-byte UID only if built with ESPHome 2026.10.0 or newer");
    } else if (identity.classicBlocks() == 20) {
        openSpool.note = QCoreApplication::translate("tagid", "OmniSpool writes NDEF only on MIFARE Classic 1K and 4K");
    } else if (identity.isNfcV()) {
        openSpool.note = QCoreApplication::translate("tagid", "needs an NTAG21x or a MIFARE Classic 1K/4K tag");
    } else if (identity.type == proto::str("ULTRALIGHT_NTAG")) {
        openSpool.note = QCoreApplication::translate("tagid", "other NFC Forum Type 2 tags are planned (ROADMAP)");
    } else {
        openSpool.note = QCoreApplication::translate("tagid", "unknown chip");
    }
    out.append(openSpool);

    if (!identity.isNfcV())
        out.append({Mode::OpenPrintTag, false,
                    QCoreApplication::translate("tagid", "needs an ISO 15693 (NFC-V) tag such as ICODE SLIX2")});
    else if (type5::isSlix2(identity.uid))
        out.append({Mode::OpenPrintTag, true,
                    QCoreApplication::translate("tagid", "NDEF on ICODE SLIX2, with password protection or lock if wanted")});
    else
        out.append({Mode::OpenPrintTag, true,
                    QCoreApplication::translate("tagid", "NDEF on NFC-V; protection only on ICODE SLIX2")});

    if (identity.classicBlocks() == 64)
        out.append({Mode::BambuRead, true, QCoreApplication::translate("tagid", "only genuine Bambu Lab tags (keys derived from the UID)")});
    else
        out.append({Mode::BambuRead, false, QCoreApplication::translate("tagid", "Bambu Lab tags are MIFARE Classic 1K")});

    QString reason;
    switch (clonePath(identity, &reason)) {
    case ClonePath::None:
        out.append({Mode::BambuClone, false, reason});
        break;
    case ClonePath::Unknown:
        out.append({Mode::BambuClone, true,
                    QCoreApplication::translate("tagid", "not checked; writing fails safely if the UID cannot be changed")});
        break;
    case ClonePath::Cuid:
        out.append({Mode::BambuClone, true,
                    QCoreApplication::translate("tagid", "Gen 2 (CUID): the AMS may overwrite block 0 and make the card unusable "
                       "(RFID Tag Guide issue #41)")});
        break;
    case ClonePath::Fuid:
        out.append({Mode::BambuClone, true, QCoreApplication::translate("tagid", "FUID: the UID can be written only once")});
        break;
    case ClonePath::Ufuid:
        out.append({Mode::BambuClone, true,
                    QCoreApplication::translate("tagid", "UFUID/USCUID: written through the backdoor, then sealed for good")});
        break;
    case ClonePath::Gen4Gtu:
        out.append({Mode::BambuClone, true,
                    QCoreApplication::translate("tagid", "Gen 4 GTU: written through the backdoor with the default password")});
        break;
    }
    return out;
}

} // namespace tagid
