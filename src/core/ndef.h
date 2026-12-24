#ifndef NDEF_H
#define NDEF_H

#include <OscNdef.h>

#include <QByteArray>
#include <QList>

// NDEF messages and TLV wrapper, NFC Type 2
namespace ndef {

struct Record
{
    quint8 tnf = 0;
    QByteArray type;
    QByteArray payload;
};

QList<Record> decodeMessage(const QByteArray &message, bool *ok);

// First NDEF TLV in the data area
QByteArray findTlvMessage(const QByteArray &dataArea, bool *found);

} // namespace ndef

#endif // NDEF_H
