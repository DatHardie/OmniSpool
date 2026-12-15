#include "magicclone.h"

#include "protocol.h"

#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>

#include <limits>

namespace magicclone {

namespace {

const QString Ack = QStringLiteral("0A"); // 4-bit ACK, ISO 14443-3 / MF1S50

QString text(const char *source)
{
    return QCoreApplication::translate("magicclone", source);
}

QString hex(const QByteArray &bytes)
{
    return QString::fromLatin1(bytes.toHex().toUpper());
}

CommandSequence::Step field(bool on)
{
    return {{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_FIELD)}, {proto::str(SP_KEY_ON), on}},
            {},
            0,
            on ? text(QT_TRANSLATE_NOOP("magicclone", "Switch the field on"))
               : text(QT_TRANSLATE_NOOP("magicclone", "Switch the field off"))};
}

CommandSequence::Step raw(const QByteArray &data, int bits, bool crc, const QString &expect,
                          const QString &step)
{
    QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_RAW)},
                    {proto::str(SP_KEY_DATA), hex(data)}};
    if (bits)
        cmd.insert(proto::str(SP_KEY_BITS), bits);
    if (crc)
        cmd.insert(proto::str(SP_KEY_CRC), true);
    return {cmd, expect, 0, step};
}

// Field reset, Gen 1 unlock 40/43
QList<CommandSequence::Step> unlock()
{
    return {field(false), field(true),
            raw(QByteArray(1, char(0x40)), 7, false, Ack,
                text(QT_TRANSLATE_NOOP("magicclone", "Unlock the card (Gen 1, command 40)"))),
            raw(QByteArray(1, char(0x43)), 0, false, Ack,
                text(QT_TRANSLATE_NOOP("magicclone", "Unlock the card (Gen 1, command 43)")))};
}

} // namespace

QList<CommandSequence::Step> ufuidWrite(const QByteArray &blocks, int firstBlock)
{
    QList<CommandSequence::Step> steps = unlock();
    for (int b = 0; b * 16 < blocks.size(); ++b) {
        const int block = firstBlock + b;
        //: %1 = block number
        steps.append(raw(QByteArray::fromHex("A0") + char(block), 0, true, Ack,
                         QCoreApplication::translate("magicclone", "Block %1: start writing")
                             .arg(block)));
        //: %1 = block number
        steps.append(raw(blocks.mid(b * 16, 16), 0, true, Ack,
                         QCoreApplication::translate("magicclone", "Block %1: send the data")
                             .arg(block)));
    }
    steps.append(field(false));
    return steps;
}

QList<CommandSequence::Step> ufuidSeal()
{
    QList<CommandSequence::Step> steps = unlock();
    steps.append(raw(QByteArray::fromHex("E100"), 0, true, {},
                     text(QT_TRANSLATE_NOOP("magicclone", "Seal the card, step 1 of 2"))));
    steps.append(raw(QByteArray::fromHex("85000000000000000000000000000008"), 0, true, {},
                     text(QT_TRANSLATE_NOOP("magicclone", "Seal the card, step 2 of 2"))));
    steps.append(field(false));
    return steps;
}

QList<CommandSequence::Step> cuidWrite(const QByteArray &blocks, const QString &targetUid,
                                       int maxLine)
{
    const int count = int(blocks.size() / 16);
    if (count < 2)
        return {};
    // Transport key; the reader writes trailers last
    const auto write = [&blocks](int first, int n, const QString &uid) {
        return QJsonObject{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_MFC_WRITE)},
                           {proto::str(SP_KEY_BLOCK), first},
                           {proto::str(SP_KEY_KEY), QStringLiteral("FFFFFFFFFFFF")},
                           {proto::str(SP_KEY_DATA), hex(blocks.mid(first * 16, n * 16))},
                           {proto::str(SP_KEY_UID), uid}};
    };
    // Line with the longest "id" ReaderConnection adds
    const auto fits = [maxLine](QJsonObject cmd) {
        cmd.insert(proto::str(SP_KEY_ID), std::numeric_limits<int>::max());
        return QJsonDocument(cmd).toJson(QJsonDocument::Compact).size() <= maxLine;
    };
    // Afterwards the card answers with this UID
    const QString cloneUid = hex(blocks.left(4));
    QJsonObject first = write(0, 1, targetUid);
    first.insert(proto::str(SP_KEY_BLOCK0), true);
    //: %1 = UID
    const QString firstText = QCoreApplication::translate("magicclone", "Block 0: write UID %1");
    QList<CommandSequence::Step> steps{{first, {}, 0, firstText.arg(cloneUid)}};
    constexpr int MaxBlocks = 64; // per mfcwrite, PROTOCOL.md
    for (int block = 1; block < count;) {
        int end = qMin(count, (block / 4 + 1) * 4); // whole sectors
        while (end + 4 <= count && end + 4 - block <= MaxBlocks
               && fits(write(block, end + 4 - block, cloneUid)))
            end += 4;
        //: %1 = first block, %2 = last block
        const QString text = QCoreApplication::translate("magicclone",
                                                         "Blocks %1 to %2: write and read back");
        steps.append({write(block, end - block, cloneUid), {}, 0, text.arg(block).arg(end - 1)});
        block = end;
    }
    return steps;
}

QList<CommandSequence::Step> gtuWrite(const QByteArray &blocks, const QByteArray &password,
                                      int firstBlock)
{
    QList<CommandSequence::Step> steps;
    for (int b = 0; b * 16 < blocks.size(); ++b) {
        // CF pwd CD block data, answer 9000+CRC
        const QByteArray frame = QByteArray::fromHex("CF") + password + QByteArray::fromHex("CD")
                               + char(firstBlock + b) + blocks.mid(b * 16, 16);
        //: %1 = block number
        CommandSequence::Step step = raw(
            frame, 0, true, QStringLiteral("9000FD07"),
            QCoreApplication::translate("magicclone", "Block %1: write (Gen 4)").arg(firstBlock + b));
        step.command.insert(proto::str(SP_KEY_WUPA), true);
        step.command.insert(proto::str(SP_KEY_TIMEOUT), GtuTimeoutMs);
        step.timeoutMs = 5000;
        steps.append(step);
    }
    steps.append(field(false));
    return steps;
}

// Backdoors take any card
QList<CommandSequence::Step> boundTo(const QString &uid, QList<CommandSequence::Step> steps,
                                     const QString &newUid)
{
    QStringList uids{uid};
    if (!newUid.isEmpty() && newUid != uid)
        uids << newUid; // after block 0 is written
    for (CommandSequence::Step &s : steps) {
        if (s.command.value(proto::str(SP_KEY_WUPA)).toBool())
            s.uids = uids;
    }
    steps.prepend({{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_SELECT)}},
                   {},
                   0,
                   text(QT_TRANSLATE_NOOP("magicclone", "Check that the same tag is on the reader")),
                   {uid}});
    return steps;
}

} // namespace magicclone
