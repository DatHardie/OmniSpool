// UI task: session, screens, shared reader
#if defined(ARDUINO_ARCH_ESP32)
#include "../OmniSpoolDevice.h"
#include "../session/OsdArbiter.h"
#include "../session/OsdSession.h"
#include "../data/OsdTigerTag.h"
#include "../session/OsdDatabases.h"
#include "../session/OsdDataInbox.h"
#include "../session/OsdLists.h"
#include "../session/OsdSounds.h"
#include "../session/OsdTiger.h"
#include "../session/OsdTransfer.h"
#include "../ui/OsdFonts.h"
#include "../ui/OsdUi.h"
#include "OsdAudio.h"
#include "OsdDataLoad.h"
#include "OsdHttp.h"
#include "OsdJson.h"
#include "OsdKdf.h"
#include "OsdLink.h"
#include "OsdMemory.h"
#include "OsdOta.h"
#include "OsdPanel.h"
#include "OsdRadio.h"
#include "OsdSd.h"
#include "OsdUnpack.h"
#include "OsdVault.h"

#include <Arduino.h>
#include <OscProtocol.h>
#include <OsuNet.h>
#include <Preferences.h>
#include <lvgl.h>

#include <memory>
#include <mutex>
#include <string>
#include <atomic>
#include <utility>
#include <vector>

#include "esp_core_dump.h"
#include "esp_random.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "psa/crypto.h"
#if defined(OSD_SCRIPT)
#include "esp_heap_caps.h"
#include "esp_ota_ops.h"
#include "lwip/sockets.h"

#include <algorithm>
#include <dirent.h>
#include <iterator>
#include <sys/stat.h>
#endif

namespace osd {

namespace {

constexpr std::uint32_t DefaultOffSeconds = 30; // user decision 2026-12-20
constexpr const char *Prefs = "omnispool";
constexpr const char *PrefOffSeconds = "disp_off_s", *PrefLanguage = "lang", *PrefMakers = "makers", *PrefHidden = "modes_off",
                      *PrefSounds = "tones", *PrefSetup = "setup", *PrefBrightness = "disp_light",
                      *PrefSpoolOrder = "spool_order";
constexpr std::uint32_t StackBytes = 16384; // drawing and analysis
// Certificates of github.com take 3 to 5 s
// The core's 5 s restarted a busy display
constexpr std::uint32_t WatchdogMs = 20000;

Session *g_session = nullptr;
ui::Ui *g_ui = nullptr;
std::shared_ptr<const Dumps> g_dumps;
Wifi *g_wifi = nullptr;
Spoolman *g_spoolman = nullptr;
Passwords *g_passwords = nullptr;
PasswordFiles *g_passwordFiles = nullptr;
Transfer *g_transfer = nullptr;
Update *g_update = nullptr;
TigerData *g_tiger = nullptr;
Lists *g_lists = nullptr;
Databases *g_databases = nullptr;
DataClaim g_dataClaim;
DataInbox *g_dataInbox = nullptr; // loop() uses it
Storage g_storage;
std::atomic<std::uint32_t> g_waitsSince{0}; // for a tag, 0: does not
Sounds g_sounds(audio::play, [](int sound, int volume) { audio::run(sound, volume); });
bool g_confirmed = false;   // this firmware works
// pwdsave, spoolsave: loop() to UI task, back
std::mutex g_transferLock;
std::unique_ptr<Transfer::Line> g_transferLine;
std::unique_ptr<Transfer::Server> g_transferServer;
std::unique_ptr<Transfer::Answer> g_transferAnswer;
bool g_transferCancelled = false;
bool g_transferDropped = false; // before the next line
// Network, update: between loop() and the UI task
std::mutex g_joinedLock;
Joined g_joined;
std::atomic<bool> g_isJoined{false}, g_stopping{false}, g_stopped{false};
std::atomic<std::uint32_t> g_pcDone{0}, g_pcAll{0};
std::uint32_t g_offSeconds = DefaultOffSeconds, g_hiddenModes = 0;
int g_brightness = ui::MaxBrightness;
osc::spoolman::Order g_spoolOrder = osc::spoolman::Order::Number;
bool g_setup = false; // the first start has not ended
std::atomic<std::uint32_t> g_usedKinds{~0u}; // bits by DataKind, for loop()
Arbiter g_arbiter;
portMUX_TYPE g_arbiterLock = portMUX_INITIALIZER_UNLOCKED; // loop() and UI task

long long now()
{
    return esp_timer_get_time() / 1000;
}

template <typename Use>
bool arbiter(Use use)
{
    portENTER_CRITICAL(&g_arbiterLock);
    const bool result = use(g_arbiter);
    portEXIT_CRITICAL(&g_arbiterLock);
    return result;
}

osc::Bytes randomBytes(std::size_t count)
{
    osc::Bytes bytes(count, '\0');
    esp_fill_random(bytes.data(), count);
    return bytes;
}

std::string hmacSha256(const std::string &key, const std::string &data)
{
    const psa_algorithm_t algorithm = PSA_ALG_HMAC(PSA_ALG_SHA_256);
    psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_type(&attributes, PSA_KEY_TYPE_HMAC);
    psa_set_key_usage_flags(&attributes, PSA_KEY_USAGE_SIGN_MESSAGE);
    psa_set_key_algorithm(&attributes, algorithm);
    psa_key_id_t id = 0;
    if (psa_crypto_init() != PSA_SUCCESS
        || psa_import_key(&attributes, reinterpret_cast<const std::uint8_t *>(key.data()), key.size(), &id)
            != PSA_SUCCESS)
        return {};
    std::uint8_t mac[32];
    size_t size = 0;
    const psa_status_t status = psa_mac_compute(id, algorithm, reinterpret_cast<const std::uint8_t *>(data.data()),
                                                data.size(), mac, sizeof mac, &size);
    psa_destroy_key(id);
    return status == PSA_SUCCESS ? std::string(reinterpret_cast<const char *>(mac), size) : std::string();
}

void storeOffSeconds(std::uint32_t seconds)
{
    g_offSeconds = seconds;
    Preferences prefs;
    if (prefs.begin(Prefs, false)) {
        prefs.putUInt(PrefOffSeconds, seconds);
        prefs.end();
    }
}

void storeBrightness(int level)
{
    panel::setBrightness(level);
    Preferences prefs;
    if (prefs.begin(Prefs, false)) {
        prefs.putUInt(PrefBrightness, static_cast<std::uint32_t>(level));
        prefs.end();
    }
}

void storeSpoolOrder(osc::spoolman::Order order)
{
    Preferences prefs;
    if (prefs.begin(Prefs, false)) {
        prefs.putString(PrefSpoolOrder, osc::spoolman::orderId(order));
        prefs.end();
    }
}

void storeHiddenModes(std::uint32_t modes)
{
    Preferences prefs;
    if (prefs.begin(Prefs, false)) {
        prefs.putUInt(PrefHidden, modes);
        prefs.end();
    }
}

void storeSetup(bool isOpen)
{
    g_setup = isOpen;
    Preferences prefs;
    if (prefs.begin(Prefs, false)) {
        prefs.putBool(PrefSetup, isOpen);
        prefs.end();
    }
}

void storeLanguage(texts::Language language)
{
    Preferences prefs;
    if (prefs.begin(Prefs, false)) {
        prefs.putString(PrefLanguage, texts::code(language));
        prefs.end();
    }
}

void storeSounds(const SoundSettings &settings)
{
    g_sounds.set(settings);
    const std::vector<std::uint8_t> bytes = settings.save();
    Preferences prefs;
    if (prefs.begin(Prefs, false)) {
        prefs.putBytes(PrefSounds, bytes.data(), bytes.size());
        prefs.end();
    }
}

SoundSettings loadSounds()
{
    SoundSettings settings;
    Preferences prefs;
    if (!prefs.begin(Prefs, true))
        return settings;
    std::vector<std::uint8_t> bytes(prefs.isKey(PrefSounds) ? prefs.getBytesLength(PrefSounds) : 0);
    if (!bytes.empty() && prefs.getBytes(PrefSounds, bytes.data(), bytes.size()) == bytes.size())
        settings.load(bytes);
    prefs.end();
    return settings;
}

// One per line
void storeMakers(const std::vector<std::string> &makers)
{
    std::string text;
    for (const std::string &maker : makers)
        text += maker + '\n';
    Preferences prefs;
    if (prefs.begin(Prefs, false)) {
        prefs.putString(PrefMakers, text.c_str());
        prefs.end();
    }
}

std::vector<std::string> loadMakers()
{
    std::vector<std::string> makers;
    Preferences prefs;
    if (!prefs.begin(Prefs, true))
        return makers;
    const std::string text = prefs.getString(PrefMakers, "").c_str();
    prefs.end();
    for (size_t from = 0, to; (to = text.find('\n', from)) != std::string::npos; from = to + 1) {
        if (to > from && makers.size() < ui::Ui::MaxMakers)
            makers.push_back(text.substr(from, to - from));
    }
    return makers;
}

void loadSettings()
{
    texts::Language language = texts::Language::English;
    g_setup = true;
    Preferences prefs;
    if (prefs.begin(Prefs, true)) {
        // Set up before there was a setup
        const char *const others[] = {PrefOffSeconds, PrefLanguage, PrefMakers, PrefHidden, PrefSounds};
        const bool isOld = std::any_of(std::begin(others), std::end(others), [&prefs](const char *key) { return prefs.isKey(key); });
        g_setup = prefs.getBool(PrefSetup, !isOld);
        g_offSeconds = prefs.getUInt(PrefOffSeconds, DefaultOffSeconds); // 0: never
        g_hiddenModes = prefs.getUInt(PrefHidden, 0);
        const std::uint32_t level = prefs.getUInt(PrefBrightness, 0);
        if (level >= 1 && level <= ui::MaxBrightness)
            g_brightness = static_cast<int>(level);
        g_spoolOrder = osc::spoolman::orderOf(prefs.getString(PrefSpoolOrder, "").c_str());
        language = texts::fromCode(prefs.getString(PrefLanguage, "en").c_str());
        prefs.end();
    }
    texts::setLanguage(language);
    if (g_setup)
        storeSetup(true); // goes on after a restart
}

// Requests and replies, until nothing is left
void exchange()
{
    std::string line;
    while (screenLink().receive(&line))
        g_session->received(json::parseLine(line), now());
    g_session->tick(now());
    for (;;) {
        line = g_session->takeLine();
        if (line.empty())
            return;
        screenLink().send(line); // else the request times out
    }
}

// Passwords or the Spoolman server from the PC
void takeTransfer()
{
    std::unique_ptr<Transfer::Line> line;
    std::unique_ptr<Transfer::Server> server;
    bool cancelled = false, dropped = false;
    {
        const std::lock_guard<std::mutex> lock(g_transferLock);
        line = std::move(g_transferLine);
        server = std::move(g_transferServer);
        cancelled = std::exchange(g_transferCancelled, false);
        dropped = std::exchange(g_transferDropped, false);
    }
    if (dropped)
        g_transfer->drop();
    if (line)
        g_transfer->add(line.get(), now());
    if (server)
        g_transfer->add(server.get(), now());
    if (cancelled)
        g_transfer->cancel();
    g_transfer->tick(now());
    Transfer::Answer answer;
    if (!g_transfer->takeAnswer(&answer))
        return;
    const std::lock_guard<std::mutex> lock(g_transferLock);
    g_transferAnswer = std::make_unique<Transfer::Answer>(std::move(answer));
}

void tellJoined()
{
    static unsigned revision = ~0U;
    if (revision == g_wifi->revision())
        return;
    revision = g_wifi->revision();
    const WifiView &view = g_wifi->view();
    const std::lock_guard<std::mutex> lock(g_joinedLock);
    g_joined.ssid = view.ssid;
    g_joined.address = view.state == WifiView::State::Connected ? view.address : std::string();
    g_isJoined = !g_joined.address.empty();
}

// Else the next start restores the old version
void confirm()
{
    constexpr long long StableMs = 10000;
    // The reader part has answered: both tasks run
    if (g_confirmed || now() < StableMs || g_session->view().tag == View::Tag::Starting)
        return;
    g_confirmed = true;
    confirmFirmware();
    g_ui->confirmed();
}

// A new tag and every step wake it
void keepAwake()
{
    static unsigned placed = 0;
    static View::State state = View::State::None;
    static SpoolmanView::State request = SpoolmanView::State::Idle;
    const View &view = g_session->view();
    const SpoolmanView::State now = g_spoolman->view().state;
    // Runs by itself, also after the PC's turn
    const bool looks = g_spoolman->view().action == SpoolmanView::Action::Find && now != SpoolmanView::State::Ask;
    const bool running = view.state == View::State::Wait || view.state == View::State::Check
        || view.state == View::State::Ask || view.state == View::State::Write;
    const PasswordFilesView::State files = g_passwordFiles->view().state;
    const bool asks = (now == SpoolmanView::State::Working && !looks) || now == SpoolmanView::State::Ask
        || files == PasswordFilesView::State::Working || files == PasswordFilesView::State::AskKey
        || g_transfer->asks() != Transfer::Asks::Nothing
        || (g_update->view().state >= UpdateView::State::Loading && g_update->view().state != UpdateView::State::Failed)
        || g_databases->view().state == DataView::State::FromPc
        || (g_databases->view().state == DataView::State::Loading && g_ui->page() == ui::Ui::Page::Databases);
    if (view.placed != placed && !panel::isOn()) {
        g_ui->placedInTheDark();
        g_ui->update();
        lv_refr_now(nullptr); // else the old page flashes
    }
    if (running || asks || view.placed != placed || view.state != state || (!looks && now != request))
        panel::wake();
    placed = view.placed;
    state = view.state;
    request = now;
    if (panel::hasTouch()) // else nothing could wake it
        panel::turnOffAfter(g_offSeconds * 1000);
}

#if defined(OSD_SCRIPT)
#include "OsdScript.inc"
#endif

// The only user of lv_* and the session
void uiTask(void *)
{
    lv_refr_now(nullptr);
    panel::wake();
    g_wifi->begin(now());
    g_spoolman->begin();
    g_tiger->load();
    for (;;) {
        if (g_stopping) {
            g_databases->cancel(); // closes its file, too
            g_stopped = !g_databases->busy();
            vTaskDelay(g_stopped ? portMAX_DELAY : 5);
            continue;
        }
        exchange();
        const std::uint32_t since = g_waitsSince;
        const int waitedMs = since ? static_cast<int>(millis() - since) + 1 : 0;
        g_session->searches(waitedMs, now());
        g_wifi->tick(now());
        tellJoined();
        g_update->fromPc(g_pcDone, g_pcAll);
        g_spoolman->tick(g_wifi->view().state == WifiView::State::Connected, now());
        g_passwordFiles->tick(now());
        takeTransfer();
        g_update->tick(now());
        g_databases->tick(now());
        confirm();
        g_ui->update();
        std::uint32_t used = 0;
        for (const DataKind kind : g_ui->usedKinds())
            used |= 1u << static_cast<int>(kind);
        g_usedKinds = used;
        keepAwake();
        g_sounds.tick(g_session->view(), now(), waitedMs);
#if defined(OSD_SCRIPT)
        publishState();
        scriptCard();
        answerTransfer();
        timeLoads();
        lookAfterClearing();
        const std::uint32_t start = millis();
#endif
        const std::uint32_t wait = lv_timer_handler();
#if defined(OSD_SCRIPT)
        countFrame(millis() - start);
#endif
        vTaskDelay(pdMS_TO_TICKS(wait < 5 ? wait + 1 : 5));
    }
}

// Waits for the answer of the UI task
SaveReply awaitTransfer(std::unique_ptr<Transfer::Line> line, std::unique_ptr<Transfer::Server> server,
                        std::uint32_t waitMs, Stream &port)
{
    constexpr std::uint32_t SaveMs = 10000; // card and flash, after the tap
    {
        const std::lock_guard<std::mutex> lock(g_transferLock);
        g_transferLine = std::move(line);
        g_transferServer = std::move(server);
        g_transferAnswer.reset();
        g_transferCancelled = false;
    }
    SaveReply reply;
    bool cancelled = false;
    for (const std::uint32_t start = millis(); millis() - start < waitMs + SaveMs; delay(5)) {
        const std::lock_guard<std::mutex> lock(g_transferLock);
        if (g_transferAnswer) {
            reply.code = g_transferAnswer->code;
            reply.message = g_transferAnswer->message.render(); // English
            reply.saved = g_transferAnswer->saved;
            reply.added = g_transferAnswer->added;
            reply.renamed = g_transferAnswer->renamed;
            return reply;
        }
        if (!cancelled && port.available() > 0)
            cancelled = g_transferCancelled = true;
    }
    reply.code = SP_ERR_INTERNAL;
    reply.message = "The screens do not answer";
    return reply;
}

} // namespace

bool begin(int firmware, const char *board)
{
    esp_log_level_set("*", ESP_LOG_NONE); // the PC reads this port
    if (esp_core_dump_image_check() != ESP_ERR_NOT_FOUND)
        esp_core_dump_image_erase(); // stacks may hold passwords
    const esp_task_wdt_config_t watchdog = {WatchdogMs, 1 << 0, true}; // idle task of core 0
    esp_task_wdt_reconfigure(&watchdog);
    moveTls();
    loadSettings();
    lv_init();
    if (!panel::begin() || !screenLink().begin())
        return false;
    panel::setBrightness(g_brightness);
    fonts::begin(); // else built-in font, no umlauts

    Session::Hooks hooks;
    hooks.hmac = hmacSha256;
    hooks.parseJson = json::parseObject;
    hooks.render = texts::render;
    hooks.claim = [] { return arbiter([](Arbiter &a) { return a.claim(now()); }); };
    hooks.release = [] { arbiter([](Arbiter &a) { a.release(); return true; }); };
    hooks.pcActive = [] { return arbiter([](Arbiter &a) { return a.isPcActive(now()); }); };
    Storage storage = sdStorage();
#if defined(OSD_SCRIPT)
    storage = withFaults(std::move(storage));
#endif
    g_storage = storage;
    const Originals originals = {storage, newUnpacker, [] { return std::make_shared<ListMemory>(); }};
    g_dumps = std::make_shared<Dumps>(originals, json::parseDump);
    g_tiger = new TigerData(originals, tigertag::shippedNames());
    g_lists = new Lists(originals);
    g_dataInbox = new DataInbox(storage, newUnpacker, &g_dataClaim);
    DataPort data = dataPort(storage, &g_dataClaim);
    data.fromPc = [] { return g_dataInbox->progress(); };
    g_databases = new Databases(std::move(data), storage, g_lists, g_tiger);
    hooks.tiger = g_tiger;
    const Radio radio = wifiRadio();
    Secrets::Hooks vault = vaultHooks(hmacSha256);
    // Passwords also come without a network
    vault.random = [start = radio.start, random = vault.random](std::size_t count) {
        return start() ? random(count) : osc::Bytes();
    };
    const Secrets secrets(storage, vault);
    g_wifi = new Wifi(radio, secrets);
    g_passwords = new Passwords(secrets);
    g_passwordFiles = new PasswordFiles(storage, {backgroundKdf(), vault, json::parseObject, json::parsePasswords},
                                        g_passwords);
    g_spoolman = new Spoolman(httpClient(), secrets, std::move(storage), osu::net::name());
    g_spoolman->sortBy(g_spoolOrder);
    g_transfer = new Transfer(g_passwords, g_spoolman);
    hooks.dump = [](const std::string &uid) {
        osc::bambu::Dump dump;
        g_dumps->find(uid, &dump);
        return dump;
    };
    hooks.passwords = [](const std::string &uid, osc::Text *problem) { return g_passwords->lookUp(uid, problem); };
    UpdatePort port = updatePort(board);
    port.claim = hooks.claim;
    port.release = hooks.release;
    // Asked again until the card is unused
    port.restart = [restart = port.restart] {
        g_databases->cancel();
        if (!g_databases->busy())
            restart();
    };
#if defined(OSD_SCRIPT)
    g_update = new Update(std::move(port), board, "http://127.0.0.1:8080/fix.bin");
#else
    g_update = new Update(std::move(port), board);
#endif
    g_session = new Session(hooks);
    ui::Settings settings;
    settings.firmware = firmware;
    settings.offSeconds = g_offSeconds;
    settings.brightness = g_brightness;
    settings.makers = loadMakers();
    settings.hiddenModes = g_hiddenModes;
    settings.firmwareNote = updateNote();
    settings.sounds = loadSounds();
    settings.networkName = osu::net::name();
    g_sounds.set(settings.sounds);
    const bool speaker = audio::begin();
    g_ui = new ui::Ui(*g_session, settings, {now, storeOffSeconds, storeLanguage, storeMakers, randomBytes,
                                          [] { return bambuReadMode(hmacSha256, g_dumps); }, g_wifi, g_spoolman,
                                          storeHiddenModes, g_dumps, [](const osc::bambu::Dump &dump, bool once, osc::bambu::CloneFlow::OwnDump own) {
                                              return bambuCloneMode(dump, hmacSha256,
                                                                    [] { return g_session->readerInfo(); }, g_passwords, once, std::move(own));
                                          }, g_passwords, g_passwordFiles,
                                          g_transfer, g_update, speaker ? storeSounds : nullptr,
                                          speaker ? audio::play : nullptr,
                                          [](int sound, int volume) { audio::run(sound, volume, 2000); },
                                          g_tiger, g_lists, g_databases, [] { storeSetup(false); },
                                          [] { return g_storage.state(); }, [] {
                                              static Secret key;
                                              if (!g_dataClaim.take()) // the PC sends
                                                  return false;
                                              const bool ok = formatCard(g_storage, &key);
                                              g_dataClaim.free();
                                              g_lists->changed();
                                              g_databases->look();
                                              return ok;
                                          }, storeBrightness, storeSpoolOrder});
    if (g_setup)
        g_ui->startSetup();
    if (settings.firmwareNote != FirmwareNote::None)
        g_ui->open(ui::Ui::Page::Firmware); // says how it went
    g_ui->create(lv_screen_active());
    vTaskPrioritySet(nullptr, ReaderPriority); // of loop()
    // Core 0; loop() and reader on core 1
    if (xTaskCreatePinnedToCore(uiTask, "ui", StackBytes, nullptr, 1, nullptr, 0) == pdPASS)
        return true;
    screenLink().end();
    return false;
}

Stream &link()
{
    return screenLink();
}

Joined joined()
{
    const std::lock_guard<std::mutex> lock(g_joinedLock);
    return g_joined;
}

bool isJoined()
{
    return g_isJoined;
}

void holdRadio(bool hold)
{
    static std::unique_ptr<NoPowerSave> held;
    held.reset();
    if (hold)
        held = std::make_unique<NoPowerSave>();
}

void showUpdate(std::uint32_t done, std::uint32_t all)
{
    g_pcDone = done;
    g_pcAll = all;
}

void prepareRestart()
{
    constexpr std::uint32_t StopMs = 3000; // card and flash writes end before
    rememberUpdate();
    dropData();
    g_stopping = true;
    for (const std::uint32_t start = millis(); !g_stopped && millis() - start < StopMs;)
        delay(5);
}

bool admit(const Stream *port)
{
    if (port == &screenLink())
        return arbiter([](Arbiter &a) { return a.admitScreens(now()); });
    return arbiter([](Arbiter &a) { return a.admitPc(); });
}

void done(const Stream *port)
{
    if (port != &screenLink())
        arbiter([](Arbiter &a) { a.pcDone(now()); return true; });
}

std::uint32_t searchMs(const Stream *port, std::uint32_t waitMs)
{
    return port == &screenLink() ? std::min<std::uint32_t>(waitMs, Reader::SearchMs) : waitMs;
}

void waitsForTag(bool waits)
{
    if (!waits)
        g_waitsSince = 0;
    else if (!g_waitsSince)
        g_waitsSince = std::max<std::uint32_t>(1, millis());
}

SaveReply savePassword(int index, int count, const char *name, const std::uint8_t pwd[4],
                       const std::uint8_t pack[2], const char *uid, std::uint32_t waitMs, Stream &port)
{
    auto line = std::make_unique<Transfer::Line>();
    line->index = index;
    line->count = count;
    line->password.name = name;
    line->password.pwd.assign(reinterpret_cast<const char *>(pwd), 4);
    line->password.pack.assign(reinterpret_cast<const char *>(pack), 2);
    line->uid = uid;
    line->waitMs = waitMs;
    return awaitTransfer(std::move(line), nullptr, waitMs, port);
}

SaveReply saveServer(const char *address, const char *user, const char *password, std::uint32_t waitMs, Stream &port)
{
    auto server = std::make_unique<Transfer::Server>();
    server->address = address;
    server->user = user;
    server->password = password;
    server->waitMs = waitMs;
    return awaitTransfer(nullptr, std::move(server), waitMs, port);
}

void dropPasswords()
{
    const std::lock_guard<std::mutex> lock(g_transferLock);
    g_transferDropped = true;
}

bool dataDates(DataDate dates[DataKinds], std::string *noCard)
{
    *noCard = cardError(g_storage.state()).render();
    for (const DataKind kind : osc::database::Kinds) {
        const std::string date = g_databases->isDamaged(kind) ? "" : dataState(g_storage, kind).date;
        *dates++ = {osc::database::name(kind), std::max(date, builtInDate(kind)),
                    (g_usedKinds & 1u << static_cast<int>(kind)) != 0};
    }
    return noCard->empty();
}

DataAnswer beginData(const char *name, std::uint32_t size, std::uint32_t packed, const char *sha256)
{
    DataInbox::Answer answer = g_dataInbox->begin(name, size, packed, sha256);
    return {answer.code ? answer.code : "", std::move(answer.message)};
}

DataAnswer addData(std::uint32_t offset, const std::uint8_t *data, std::size_t size)
{
    DataInbox::Answer answer = g_dataInbox->add(offset, reinterpret_cast<const char *>(data), size);
    return {answer.code ? answer.code : "", std::move(answer.message)};
}

std::uint32_t dataOffset()
{
    return g_dataInbox->offset();
}

bool isTakingData()
{
    return g_dataInbox && g_dataInbox->runs();
}

void dropData()
{
    if (g_dataInbox)
        g_dataInbox->drop();
}

#if defined(OSD_SCRIPT)
bool isTagAway()
{
    return g_awayMs && millis() - g_awayFrom < g_awayMs;
}

bool script(const char *line, const Stream *port, Stream &pc)
{
    return runScript(line, port, pc);
}
#endif

} // namespace osd
#endif
