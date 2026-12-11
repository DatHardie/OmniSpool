#include "magicclone.h"

#include "protocol.h"

#include <QCoreApplication>
#include <QJsonObject>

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

} // namespace magicclone
