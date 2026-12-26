#ifndef MFC_H
#define MFC_H

#include <OscMfc.h>

#include <QByteArray>
#include <QString>

// MIFARE Classic access bits, MAD, NDEF (AN1304, AN10787)
namespace mfc {

// C1C2C3 per block group, C1 is bit 2
using Conditions = osc::mfc::Conditions;

QByteArray accessBytes(const Conditions &conditions);
bool decodeAccess(const QByteArray &bytes, Conditions *conditions);

// Writable trailer parts per key, MF1S50YYX_V1 Table 7
using TrailerRights = osc::mfc::TrailerRights;
TrailerRights trailerRights(quint8 trailerCondition, bool withKeyB);
// Data blocks, MF1S50YYX_V1 Table 8
bool dataWritable(quint8 condition, bool withKeyB);
// Readable key B cannot authenticate
bool keyBReadable(quint8 trailerCondition);
// Plain text, Tables 7 and 8
QString dataAccessText(quint8 condition);
QString trailerAccessText(quint8 condition);

int firstBlock(int sector);
int blocksInSector(int sector);

// BCC, SAK, ATQA: Classic with 4-byte UID
bool block0Valid(const QByteArray &block);

QByteArray trailer(const QByteArray &keyA, const QByteArray &access, quint8 gpb,
                   const QByteArray &keyB);

using Protection = osc::mfc::Protection;

} // namespace mfc

#endif // MFC_H
