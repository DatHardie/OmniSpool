#include "OsdPasswordFiles.h"

#include "OsdAsk.h"

#include <algorithm>
#include <utility>

namespace osd {

namespace {

using FileState = osc::pwexport::State;

constexpr const char *Prefix = "omnispool-passwords-", *Suffix = ".json";

std::string pathOf(const std::string &name)
{
    return std::string(PasswordFiles::Dir) + '/' + name;
}

bool isJson(const std::string &name)
{
    const std::size_t size = std::string(Suffix).size();
    return name.size() > size && osc::upperAscii(name.substr(name.size() - size)) == osc::upperAscii(Suffix);
}

osc::Text fileText(FileState state)
{
    switch (state) {
    case FileState::Ok:
        break;
    case FileState::Foreign:
        return OSC_TR("exportcrypto", "The file is not an OmniSpool password export.");
    case FileState::Damaged:
        return OSC_TR("exportcrypto", "The password export is damaged.");
    case FileState::TooMuchMemory:
        return OSC_TR("OsdPasswords", "This file is for a computer; the device has too little memory for it. Export the "
                                      "passwords in OmniSpool again, for the display device.");
    }
    return {};
}

// Number after the prefix, 0: another file
int numberOf(const std::string &name)
{
    const std::string prefix = osc::upperAscii(Prefix);
    if (!isJson(name) || osc::upperAscii(name.substr(0, prefix.size())) != prefix)
        return 0;
    const std::string digits = name.substr(prefix.size(), name.rfind('.') - prefix.size());
    if (digits.size() > 6 || digits.find_first_not_of("0123456789") != std::string::npos)
        return 0;
    return osc::toInt(digits);
}

} // namespace

PasswordFiles::PasswordFiles(Storage card, Hooks hooks, Passwords *passwords)
    : m_card(std::move(card)), m_hooks(std::move(hooks)), m_passwords(passwords)
{
}

osc::Text PasswordFiles::list(std::vector<std::string> *names) const
{
    names->clear();
    const Storage::State card = m_card.state();
    if (card != Storage::State::Ready)
        return cardError(card);
    std::vector<std::string> all;
    if (m_card.list(Dir, MaxListed, &all) == Storage::Read::Failed)
        return OSC_TR("OsdPasswords", "The folder %1 cannot be read.").arg(Dir);
    // Files with a dot in front: macOS
    std::copy_if(all.rbegin(), all.rend(), std::back_inserter(*names),
                 [](const std::string &name) { return name[0] != '.' && isJson(name); });
    return {};
}

void PasswordFiles::begin(bool exporting, const std::string &file)
{
    osc::pwexport::wipe(&m_content);
    m_file = {};
    m_view = {};
    m_view.exporting = exporting;
    m_view.file = file;
}

void PasswordFiles::end(State state, const osc::Text &message)
{
    m_view.state = state;
    m_view.message = message;
    ++m_revision;
}

void PasswordFiles::finish()
{
    if (m_view.state == State::Working)
        return;
    begin(false, {});
    ++m_revision;
}

void PasswordFiles::startKdf(const std::string &passphrase)
{
    if (!m_hooks.kdf.start(passphrase, m_file.salt, m_file.cost))
        return end(State::Failed, OSC_TR("OsdPasswords", "The device is still busy. Try again in some seconds."));
    end(State::Working, {});
}

void PasswordFiles::tick(long long nowMs)
{
    if (m_view.state != State::AskKey)
        m_askEndMs = 0;
    else if (!m_askEndMs)
        m_askEndMs = nowMs + AskMs;
    else if (nowMs >= m_askEndMs)
        answerKey(false); // the read passwords go
    if (m_view.state != State::Working)
        return;
    Secret key;
    if (!m_hooks.kdf.done(&key.bytes))
        return;
    if (key.bytes.size() != osc::pwexport::KeyBytes)
        return end(State::Failed, OSC_TR("OsdPasswords", "Not enough free memory. Restart the device and try again."));
    m_view.exporting ? encrypt(key.bytes) : decrypt(key.bytes);
}

// ---- Import

osc::Text PasswordFiles::read(const std::string &name, osc::pwexport::File *file) const
{
    const Storage::State card = m_card.state();
    if (card != Storage::State::Ready)
        return cardError(card);
    osc::Bytes text;
    const Storage::Read read = m_card.pieces(pathOf(name), [&text](const char *data, std::size_t size) {
        text.append(data, size);
        return text.size() <= MaxFile;
    });
    if (read != Storage::Read::Ok)
        return OSC_TR("OsdPasswords", "The file %1 cannot be read.").arg(name);
    osc::JsonObject json;
    if (text.size() > MaxFile || !m_hooks.parseJson(text, &json))
        return fileText(FileState::Foreign);
    return fileText(osc::pwexport::readFile(json, osc::pwexport::Device.memory, file));
}

void PasswordFiles::importFile(const std::string &name, const std::string &passphrase)
{
    if (m_view.state == State::Working)
        return;
    begin(false, name);
    const osc::Text problem = read(name, &m_file);
    if (!problem.isEmpty())
        return end(State::Failed, problem);
    startKdf(passphrase);
}

void PasswordFiles::decrypt(const osc::Bytes &key)
{
    Secret plain;
    if (!m_hooks.crypto.open(key, m_file.nonce, osc::pwexport::AssociatedData, m_file.cipher, &plain.bytes)) {
        m_view.wrongPassphrase = true;
        return end(State::Failed, OSC_TR("exportcrypto", "Wrong export password or damaged file."));
    }
    const FileState state = m_hooks.readContent(plain.bytes, &m_content);
    if (state != FileState::Ok)
        return end(State::Failed, fileText(state));
    merge(false);
}

void PasswordFiles::merge(bool createKey)
{
    Passwords::Merged merged;
    Passwords::State state = m_passwords->open();
    if (state == Passwords::State::Ok)
        state = m_passwords->merge(m_content, createKey, &merged);
    m_passwords->close();
    if (state == Passwords::State::NoKey && !createKey && !m_passwords->stored())
        return end(State::AskKey, {});
    osc::pwexport::wipe(&m_content);
    if (state == Passwords::State::Full)
        return end(State::Failed, OSC_TR("OsdPasswords", "The passwords of this file do not fit into the device; none "
                                                         "was imported."));
    if (state != Passwords::State::Ok)
        return end(State::Failed, Passwords::text(state));
    end(State::Done, merged.renamed
            //: %2: their names were taken
            ? OSC_TR("OsdPasswords", "New passwords: %1, %2 of them renamed").arg(merged.added).arg(merged.renamed)
            : OSC_TR("OsdPasswords", "New passwords: %1").arg(merged.added));
}

void PasswordFiles::answerKey(bool create)
{
    if (m_view.state != State::AskKey)
        return;
    create ? merge(true) : finish();
}

bool PasswordFiles::removeFile()
{
    // Another card may hold another file of this name
    osc::pwexport::File there;
    return m_view.state == State::Done && !m_view.exporting && read(m_view.file, &there).isEmpty()
        && there.nonce == m_file.nonce && m_card.remove(pathOf(m_view.file));
}

// ---- Export

void PasswordFiles::exportAll(const std::string &passphrase)
{
    if (m_view.state == State::Working)
        return;
    begin(true, {});
    const Storage::State card = m_card.state();
    if (card != Storage::State::Ready)
        return end(State::Failed, cardError(card));
    if (!osc::pwexport::isDevicePassphrase(passphrase))
        return end(State::Failed, OSC_TR("OsdPasswords", "The export password is too short."));
    m_file.cost = osc::pwexport::Device;
    m_file.salt = m_hooks.crypto.random(osc::pwexport::SaltBytes);
    m_file.nonce = m_hooks.crypto.random(osc::pwexport::NonceBytes);
    if (m_file.salt.size() != osc::pwexport::SaltBytes || m_file.nonce.size() != osc::pwexport::NonceBytes)
        return end(State::Failed, Passwords::text(Passwords::State::NoRandom));
    startKdf(passphrase);
}

void PasswordFiles::encrypt(const osc::Bytes &key)
{
    const Passwords::State state = m_passwords->open();
    if (state != Passwords::State::Ok)
        return end(State::Failed, Passwords::text(state));
    osc::pwexport::Content content = m_passwords->content();
    {
        const Secret plain(osc::pwexport::contentText(content));
        m_file.cipher = m_hooks.crypto.seal(key, m_file.nonce, osc::pwexport::AssociatedData, plain.bytes);
    }
    const int count = static_cast<int>(content.passwords.size());
    osc::pwexport::wipe(&content);
    // Never replaces a file
    std::vector<std::string> names;
    Storage::Written written = Storage::Written::Failed;
    if (m_card.state() == Storage::State::Ready && !m_file.cipher.empty()
        && m_card.list(Dir, MaxListed, &names) != Storage::Read::Failed) {
        int number = 0;
        for (const std::string &name : names)
            number = std::max(number, numberOf(name));
        const std::string digits = std::to_string(number + 1);
        m_view.file = Prefix + std::string(digits.size() < 3 ? 3 - digits.size() : 0, '0') + digits + Suffix;
        written = m_card.write(pathOf(m_view.file), osc::pwexport::fileText(m_file), false);
    }
    if (written == Storage::Written::Ok)
        m_passwords->setBackedUp(); // failed: the list still warns
    m_passwords->close();
    switch (written) {
    case Storage::Written::Ok:
        return end(State::Done, OSC_TR("OsdPasswords", "Exported passwords: %1").arg(count));
    case Storage::Written::Full:
        return end(State::Failed, OSC_TR("OsdPasswords", "The microSD card is full; nothing was exported."));
    case Storage::Written::Failed:
        end(State::Failed, OSC_TR("OsdPasswords", "The file could not be saved on the microSD card."));
    }
}

std::string PasswordFiles::suggestion(const Random &random)
{
    // 16 of 23 letters: 72 bits
    constexpr char Letters[] = "abcdefghjkmnpqrstuvwxyz";
    constexpr unsigned Count = sizeof Letters - 1, Fair = 256 / Count * Count;
    std::string text;
    text.reserve(20); // no copies while it grows
    while (text.size() < 19) {
        Secret bytes(random(16));
        if (bytes.bytes.empty())
            return {};
        for (const char byte : bytes.bytes) {
            const auto value = static_cast<unsigned char>(byte);
            if (value >= Fair || text.size() == 19)
                continue;
            text += Letters[value % Count];
            if (text.size() % 5 == 4 && text.size() < 19)
                text += ' ';
        }
    }
    return text;
}

} // namespace osd
