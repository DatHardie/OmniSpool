#ifndef OSC_PASSWORDEXPORTJSON_H
#define OSC_PASSWORDEXPORTJSON_H

#include "OscPasswordExport.h"
#include "OscStrings.h"

// Decrypted content from any JSON tree
// Value: see OscSpoolmanJson.h; also members(function(key, value))
namespace osc::pwexport {

template <typename Value>
State readContent(const Value &root, Content *content)
{
    *content = {};
    if (!root.isObject() || !root.at("format").isString() || root.at("format").text() != "omnispool-ntag-passwords")
        return State::Foreign;
    const auto text = [](const Value &value) { return value.isString() ? value.text() : std::string(); };
    const Value passwords = root.at("passwords");
    // No reallocation: it would leave copies
    size_t count = 0;
    if (passwords.isArray())
        passwords.each([&count](const Value &) { return ++count > 0; });
    content->passwords.reserve(count);
    const bool good = passwords.isArray() && passwords.each([&](const Value &value) {
        if (!value.isObject())
            return false;
        Password p{trimmed(text(value.at("name"))), {}, {}};
        const bool valid = !p.name.empty() && fromHex(text(value.at("pwd")), &p.pwd)
            && fromHex(text(value.at("pack")), &p.pack) && p.pwd.size() == 4 && p.pack.size() == 2;
        content->passwords.push_back(std::move(p));
        return valid;
    });
    if (!good) {
        wipe(content);
        return State::Damaged;
    }
    if (root.at("uids").isObject()) {
        root.at("uids").members([&](const std::string &uid, const Value &name) {
            if (name.isString())
                content->linked.emplace_back(uid, trimmed(name.text()));
        });
    }
    if (root.at("pending").isObject()) {
        root.at("pending").members([&](const std::string &uid, const Value &names) {
            if (!names.isArray())
                return;
            names.each([&](const Value &name) {
                if (name.isString())
                    content->pending.emplace_back(uid, trimmed(name.text()));
                return true;
            });
        });
    }
    return State::Ok;
}

} // namespace osc::pwexport

#endif // OSC_PASSWORDEXPORTJSON_H
