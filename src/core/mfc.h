#ifndef MFC_H
#define MFC_H

#include <QByteArray>
#include <QList>
#include <QString>

#include <array>

// MIFARE Classic access bits, MAD, NDEF (AN1304, AN10787)
namespace mfc {

// C1C2C3 per block group, C1 is bit 2
using Conditions = std::array<quint8, 4>;

QByteArray transportKey(); // FFFFFFFFFFFF
QByteArray madKeyA();      // A0A1A2A3A4A5, AN1304 2.5.1
QByteArray ndefKeyA();     // D3F7D3F7D3F7, AN1304 2.5.2

QByteArray accessBytes(const Conditions &conditions);
bool accessBytesValid(const QByteArray &bytes);
bool decodeAccess(const QByteArray &bytes, Conditions *conditions);

// Trailer parts a key may write, MF1S50YYX_V1 Table 7
struct TrailerRights
{
    bool keyA = false;
    bool access = false; // with the GPB byte
    bool keyB = false;
    bool any() const { return keyA || access || keyB; }
};
TrailerRights trailerRights(quint8 trailerCondition, bool withKeyB);
// Readable key B cannot authenticate
bool keyBReadable(quint8 trailerCondition);
// Plain text, Tables 7 and 8
QString dataAccessText(quint8 condition);
QString trailerAccessText(quint8 condition);

int sectorCount(int tagBlocks);
int firstBlock(int sector);
int blocksInSector(int sector);
int trailerBlock(int sector);
int sectorOf(int block);
bool isTrailer(int block);

// BCC, SAK, ATQA: Classic with 4-byte UID
bool block0Valid(const QByteArray &block);

// MAD CRC-8 over info byte, AIDs (AN10787 2.2)
quint8 madCrc(const QByteArray &bytes);
QByteArray trailer(const QByteArray &keyA, const QByteArray &access, quint8 gpb,
                   const QByteArray &keyB);

enum class Protection {
    None,     // key B FFFFFFFFFFFF, AN1304 read/write
    Password, // secret key B, data writable only with it
    Lock,     // AN1304 read-only, permanent
};

// NDEF sectors and their capacity in bytes
struct Layout
{
    int tagBlocks = 0;
    QList<int> sectors;
    int capacity = 0;
    bool isValid() const { return !sectors.isEmpty(); }
};

Layout ndefLayout(int tagBlocks);

struct Mad
{
    bool ok = false;
    QList<int> ndefSectors; // contiguous run from the first one
    bool otherApplications = false;
    QString error;
};

// Sector 0 blocks 1-2; sector 16 blocks 0-2
Mad parseMad(const QByteArray &sector0, const QByteArray &sector16 = {});

// NDEF TLV, terminator only if room (AN1304 6.4.3)
QByteArray tlv(const QByteArray &message, int capacity, QString *error);
// Data blocks of the sectors, trailers left out
QByteArray dataArea(const QByteArray &blocks, int firstBlockNumber);

// One mfcwrite: whole blocks, at most 64, contiguous
struct Write
{
    int block = 0;
    QByteArray data;
};

// Protection written by planNdef, else false
bool protectionOf(const QByteArray &access, Protection *protection);
// Data and trailer writable with key B
bool writableWithKeyB(const QByteArray &access);
// Transport configuration: writable with key A
bool writableWithKeyA(const QByteArray &access);

QList<Write> planNdef(int tagBlocks, const QByteArray &message, Protection protection,
                      const QByteArray &keyB, QString *error);
QList<Write> planTrailers(int tagBlocks, Protection protection, const QByteArray &keyB);

} // namespace mfc

#endif // MFC_H
