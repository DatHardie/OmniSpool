#include "OscReply.h"

#include "OscProtocol.h"

namespace osc {

bool Reply::isOk() const
{
    return stringAt(message, SP_KEY_STATUS) == SP_ST_OK;
}

bool Reply::isError() const
{
    return stringAt(message, SP_KEY_STATUS) == SP_ST_ERROR;
}

std::string Reply::code() const
{
    return stringAt(message, SP_KEY_CODE);
}

Text errorText(const JsonObject &message)
{
    const std::string code = stringAt(message, SP_KEY_CODE);
    if (code == SP_ERR_NO_TAG)
        return OSC_TR("ReaderConnection", "No tag on the reader.");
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
        return OSC_TR("ReaderConnection", "The reader is in use on its own screen.");
    const std::string text = stringAt(message, SP_KEY_ERROR);
    if (text.empty() && code.empty())
        return Text();
    return Text("", "%1").arg(text.empty() ? code : text);
}

} // namespace osc
