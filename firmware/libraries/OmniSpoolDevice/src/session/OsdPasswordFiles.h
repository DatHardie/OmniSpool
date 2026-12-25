#ifndef OSD_PASSWORDFILES_H
#define OSD_PASSWORDFILES_H

#include "OsdDumps.h"
#include "OsdPasswords.h"

#include <OmniSpoolCore.h>

#include <functional>
#include <string>
#include <vector>

namespace osd {

// Argon2id beside the screens, by the port
struct Kdf
{
    // false: the last one still runs
    std::function<bool(const osc::Bytes &passphrase, const osc::Bytes &salt, osc::pwexport::Cost cost)> start;
    // true: finished; empty key: no memory
    std::function<bool(osc::Bytes *key)> done;
};

struct PasswordFilesView
{
    enum class State { Idle, Working, AskKey, Done, Failed };
    State state = State::Idle;
    bool exporting = false; // else an import
    std::string file;       // its name
    osc::Text message;      // of Done and Failed
    bool wrongPassphrase = false; // or a damaged file
};

// Export files of the app on the microSD card
// No input, output or clock of its own
class PasswordFiles
{
public:
    using View = PasswordFilesView;
    using Reader = std::function<osc::pwexport::State(const osc::Bytes &json, osc::pwexport::Content *content)>;
    using Random = std::function<osc::Bytes(std::size_t)>;
    struct Hooks
    {
        Kdf kdf;
        // Of Secrets: cipher and true random numbers
        Secrets::Hooks crypto;
        osc::JsonParser parseJson;
        Reader readContent;
    };
    static constexpr const char *Dir = "/OmniSpool/passwords";
    static constexpr std::size_t MaxFile = 65536, MaxListed = 200;

    PasswordFiles(Storage card, Hooks hooks, Passwords *passwords);
    PasswordFiles(const PasswordFiles &) = delete;
    PasswordFiles &operator=(const PasswordFiles &) = delete;

    const View &view() const { return m_view; }
    unsigned revision() const { return m_revision; } // changes with the view
    void tick(long long nowMs);

    // Names, last saved first; not Ok: the reason
    osc::Text list(std::vector<std::string> *names) const;
    void importFile(const std::string &name, const std::string &passphrase);
    void answerKey(bool create);
    bool removeFile(); // the imported one
    void exportAll(const std::string &passphrase);
    void finish(); // back to Idle, not while Working

    // For writing down: letters no one confuses
    // Empty: no true random numbers
    std::string suggest() const { return suggestion(m_hooks.crypto.random); }
    static std::string suggestion(const Random &random);

private:
    using State = View::State;

    void begin(bool exporting, const std::string &file);
    void startKdf(const std::string &passphrase);
    void end(State state, const osc::Text &message);
    osc::Text read(const std::string &name, osc::pwexport::File *file) const;
    void decrypt(const osc::Bytes &key);
    void merge(bool createKey);
    void encrypt(const osc::Bytes &key);

    Storage m_card;
    Hooks m_hooks;
    Passwords *m_passwords;
    View m_view;
    long long m_askEndMs = 0; // 0: no question waits
    unsigned m_revision = 0;
    osc::pwexport::File m_file;
    osc::pwexport::Content m_content; // until merged
};

} // namespace osd

#endif // OSD_PASSWORDFILES_H
