#ifndef NDEF_H
#define NDEF_H

#include <QByteArray>
#include <QList>

// NDEF-Nachrichten und TLV-Huelle (NFC Forum Type 2 Tag)
namespace ndef {

inline constexpr quint8 TnfMimeMedia = 0x02;

struct Record
{
    quint8 tnf = 0;
    QByteArray type;
    QByteArray payload;
};

QByteArray encodeMessage(const QList<Record> &records);
QList<Record> decodeMessage(const QByteArray &message, bool *ok);

// NDEF-TLV (03) mit Terminator (FE)
QByteArray wrapTlv(const QByteArray &message);
// Erste NDEF-TLV im Datenbereich suchen
QByteArray findTlvMessage(const QByteArray &dataArea, bool *found);

} // namespace ndef

#endif // NDEF_H
