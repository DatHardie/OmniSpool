#include "type5write.h"

#include "protocol.h"
#include "readeraction.h"
#include "readerconnection.h"
#include "writecheck.h"
#include "writegate.h"

#include <QPointer>

using namespace Qt::StringLiterals;

namespace {

QString hex(const QByteArray &bytes)
{
    return QString::fromLatin1(bytes.toHex(' ').toUpper());
}

} // namespace

Type5Write::Type5Write(ReaderConnection *connection, Asker *asker, QObject *parent)
    : QObject(parent)
    , m_connection(connection)
    , m_asker(asker)
    , m_gate(new WriteGate(connection, nullptr, this))
    , m_action(new ReaderAction(connection, u"type5-write"_s, this))
{
    connect(m_gate, &WriteGate::logMessage, this, &Type5Write::logMessage);
    connect(m_gate, &WriteGate::hint, this, &Type5Write::hint);
    connect(m_gate, &WriteGate::refused, this, [this](const QString &text) {
        if (!m_running)
            return;
        m_result.code = m_gate->code();
        m_result.message = text;
        m_running = false;
        emit finished(false);
    });
    connect(m_action, &ReaderAction::finished, this, &Type5Write::onReply);
}

bool Type5Write::start(int block, const QByteArray &data)
{
    if (m_running)
        return false;
    m_result = Result();
    m_block = block;
    m_data = data;
    m_verify = false;
    const auto check = [block, data](const taganalysis::Report &report) {
        return writecheck::type5Block(report, block, data);
    };
    if (!m_gate->start(tr("NFC-V block"), check, [this] { onCleared(); })) {
        m_result.code = u"busy"_s; // the gate logged why
        return false;
    }
    m_running = true;
    return true;
}

void Type5Write::onCleared()
{
    if (!m_running)
        return;
    const taganalysis::Report &report = m_gate->report();
    m_result.identity = report.identity;
    m_result.before = report.type5.blocks.at(m_block).data;
    QPointer<Type5Write> self(this);
    //: %1 = block, %2 = UID, %3 = old bytes, %4 = new bytes
    m_asker->ask({u"block-write"_s, Question::Kind::Warning, tr("Write block"),
                  tr("Write block %1 of tag %2?\n\nNow: %3\nNew: %4")
                      .arg(QString::number(m_block), report.identity.uid, hex(m_result.before),
                           hex(m_data)),
                  tr("Write"), {}},
                 [self](bool yes) {
                     if (!self)
                         return;
                     if (yes)
                         self->write();
                     else
                         self->fail(u"declined"_s, tr("Cancelled; nothing written."));
                 });
}

void Type5Write::write()
{
    const QByteArray command =
        QByteArray(1, char(type5::WriteSingle)) + char(m_block) + m_data;
    if (!m_action->start(tr("Write NFC-V block"),
                         type5::request(m_result.identity.uid, command)))
        fail(u"busy"_s, {});
}

void Type5Write::onReply(const QJsonObject &response)
{
    if (!m_running)
        return;
    const bool ok =
        response.value(proto::str(SP_KEY_STATUS)).toString() == proto::str(SP_ST_OK);
    const QString code = ReaderConnection::errorCode(response);
    if (!m_verify) {
        if (!ok) {
            // Nothing was sent to the tag
            if (code == proto::str(SP_ERR_NO_TAG) || code == proto::str(SP_ERR_TAG_MISMATCH))
                fail(code, ReaderConnection::errorText(response));
            else if (code == proto::str(SP_ERR_TAG_ERROR))
                //: %1 = block, %2 = error code of the tag, hex
                fail(u"write_failed"_s, tr("The tag refused to write block %1 (error %2).")
                                            .arg(QString::number(m_block),
                                                 response.value(proto::str(SP_KEY_TAGCODE)).toString()));
            else
                fail(u"write_failed"_s,
                     tr("Writing block %1 failed; it may be damaged, write it again.").arg(m_block));
            return;
        }
        m_verify = true;
        if (!m_action->start(tr("Read NFC-V block"),
                             type5::request(m_result.identity.uid,
                                            type5::readRequest(m_block, 1, false, false))))
            fail(u"verify_failed"_s, {});
        return;
    }
    if (!ok) {
        fail(u"verify_failed"_s,
             tr("Block %1 was written but could not be read back.").arg(m_block));
        return;
    }
    const QByteArray back =
        QByteArray::fromHex(response.value(proto::str(SP_KEY_DATA)).toString().toLatin1());
    if (back != m_data) {
        //: %1 = block, %2 = bytes on the tag
        fail(u"verify_failed"_s, tr("Block %1 reads back as %2, not as written.")
                                     .arg(QString::number(m_block), hex(back)));
        return;
    }
    //: %1 = block, %2 = UID, %3 = bytes
    m_result.message = tr("Block %1 of tag %2 written and read back: %3.")
                           .arg(QString::number(m_block), m_result.identity.uid, hex(m_data));
    emit logMessage(m_result.message);
    m_running = false;
    emit finished(true);
}

void Type5Write::fail(const QString &code, const QString &message)
{
    m_result.code = code;
    m_result.message = message;
    if (!message.isEmpty())
        emit logMessage(message);
    m_running = false;
    emit finished(false);
}
