#ifndef NDEF_H
#define NDEF_H

#include <OscNdef.h>

#include <QByteArray>
#include <QList>

// NDEF-Nachrichten und TLV-Huelle (NFC Forum Type 2 Tag)
namespace ndef {

struct Record
{
    quint8 tnf = 0;
    QByteArray type;
    QByteArray payload;
};

QList<Record> decodeMessage(const QByteArray &message, bool *ok);

// Erste NDEF-TLV im Datenbereich suchen
QByteArray findTlvMessage(const QByteArray &dataArea, bool *found);

} // namespace ndef

#endif // NDEF_H
