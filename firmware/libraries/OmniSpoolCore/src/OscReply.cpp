#include "OscReply.h"

#include "OscOnline.h"
#include "OscProtocol.h"
#include "OscType5.h"

namespace osc {

bool Reply::isOk() const
{
    return stringAt(message, SP_KEY_STATUS) == SP_ST_OK;
}

#if OSC_FEATURE_READ_FLOWS || OSC_FEATURE_TAG_REPORT
bool Reply::isError() const
{
    return stringAt(message, SP_KEY_STATUS) == SP_ST_ERROR;
}
#endif

std::string Reply::code() const
{
    return stringAt(message, SP_KEY_CODE);
}

bool notSentToTag(const std::string &code)
{
    return code == SP_ERR_NO_TAG || code == SP_ERR_SEVERAL_TAGS || code == SP_ERR_TAG_MISMATCH
           || code == SP_ERR_NO_READER;
}

bool maybeWritten(const std::string &code)
{
    return code == SP_ERR_WRITE_FAILED || code == SP_ERR_VERIFY_FAILED || code == SP_ERR_TAG_LOST;
}

#if OSC_FEATURE_PC_EXTRAS
bool changesTag(const JsonObject &command)
{
    const std::string name = stringAt(command, SP_KEY_CMD);
    const Bytes data = looseHex(stringAt(command, SP_KEY_DATA));
    const std::uint8_t code = data.empty() ? 0 : static_cast<std::uint8_t>(data[0]);
    if (name == SP_CMD_RAW)
        return code != 0x30; // READ of a Type 2 tag
    if (name == SP_CMD_I15_XFER)
        return type5::changesTag(code);
    return name == SP_CMD_MFC_WRITE || name == SP_CMD_NTAG_WRITE || name == SP_CMD_NTAG_PROTECT
           || name == SP_CMD_NTAG_UNPROTECT || name == SP_CMD_NTAG_LOCK;
}
#endif // OSC_FEATURE_PC_EXTRAS

std::vector<std::string> tagErrors()
{
    return {SP_ERR_NO_TAG,      SP_ERR_SEVERAL_TAGS, SP_ERR_TAG_MISMATCH, SP_ERR_TAG_LOST, SP_ERR_TAG_ERROR,
            SP_ERR_AUTH_FAILED, SP_ERR_READ_FAILED,  SP_ERR_WRITE_FAILED, SP_ERR_BUSY};
}

Text errorText(const JsonObject &message)
{
    const std::string code = stringAt(message, SP_KEY_CODE);
    if (code == SP_ERR_NO_TAG)
        return OSC_TR("ReaderConnection", "No tag on the reader.");
    if (code == SP_ERR_SEVERAL_TAGS)
        return OSC_TR("ReaderConnection", "Several tags on the reader. Leave only one.");
    if (code == SP_ERR_TAG_LOST)
        return OSC_TR("ReaderConnection", "The tag was lost during the command.");
    if (code == SP_ERR_AUTH_FAILED)
        return OSC_TR("ReaderConnection", "Authentication failed.");
    if (code == SP_ERR_READ_FAILED)
        return OSC_TR("ReaderConnection", "Reading failed.");
    if (code == SP_ERR_WRITE_FAILED)
        return OSC_TR("ReaderConnection", "Writing failed.");
    if (code == SP_ERR_VERIFY_FAILED)
        return OSC_TR("ReaderConnection", "Reading back after writing failed.");
    if (code == SP_ERR_TAG_MISMATCH)
        return OSC_TR("ReaderConnection", "Another tag is on the reader.");
    if (code == SP_ERR_BUSY)
        return OSC_TR("ReaderConnection", "The reader is in use on its own screen or by another program.");
    if (code == SP_ERR_NOT_ACCEPTED)
        return OSC_TR("ReaderConnection", "Not confirmed on the screen of the device; nothing was saved.");
    const std::string text = stringAt(message, SP_KEY_ERROR);
    if (code == SP_ERR_WIFI_FAILED || code == SP_ERR_DOWNLOAD_FAILED || code == SP_ERR_UPDATE_REFUSED)
        return text.empty() ? Text("", "%1").arg(code) : onlineText(text);
    if (code == SP_ERR_NO_STORAGE)
        return OSC_TR("ReaderConnection", "The device could not save it: %1").arg(text);
    if (text.empty() && code.empty())
        return Text();
    return Text("", "%1").arg(text.empty() ? code : text);
}

Text shownError(const JsonObject &message)
{
    const std::string code = stringAt(message, SP_KEY_CODE);
    if (code == SP_ERR_NO_TAG || code == SP_ERR_SEVERAL_TAGS || code == SP_ERR_TAG_LOST
        || code == SP_ERR_WIFI_FAILED || code == SP_ERR_DOWNLOAD_FAILED || code == SP_ERR_UPDATE_REFUSED)
        return errorText(message);
    const std::string text = stringAt(message, SP_KEY_ERROR);
    // Firmware up to 50 guesses a lock
    if (code == SP_ERR_WRITE_FAILED && text.rfind("Write failed", 0) == 0)
        return errorText(message);
    return text.empty() ? Text() : Text("", "%1").arg(text);
}

Text noAnswerText()
{
    return OSC_TR("ReaderConnection", "The reader did not answer.");
}

Text notAcceptedText()
{
    return OSC_TR("ReaderConnection", "The reader did not accept the command.");
}

Text cancelledText()
{
    return OSC_TR("OpenPrintTagWrite", "Cancelled; nothing written.");
}

} // namespace osc
