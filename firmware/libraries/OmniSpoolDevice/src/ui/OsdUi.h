#ifndef OSD_UI_H
#define OSD_UI_H

#include "../i18n/OsdTexts.h"
#include "../session/OsdDatabases.h"
#include "../session/OsdFilament.h"
#include "../session/OsdLists.h"
#include "../session/OsdPasswordFiles.h"
#include "../session/OsdSession.h"
#include "../session/OsdSpoolman.h"
#include "../session/OsdTransfer.h"
#include "../session/OsdSounds.h"
#include "../session/OsdTiger.h"
#include "../session/OsdUpdate.h"
#include "../session/OsdWifi.h"
#include "OsdKeys.h"
#include "OsdList.h"

#include <lvgl.h>

#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

// Screens of the device, LVGL only
namespace osd::ui {

// Modes on offer; stored bits, keep (8 taken)
namespace mode {
inline constexpr std::uint32_t OpenSpool = 1, Reset = 2, OpenPrintTag = 4, Spoolman = 16,
                               BambuClone = 32, TigerTag = 64;
} // namespace mode

inline constexpr int MaxBrightness = 5; // steps, from 1

struct Settings
{
    int firmware = 0;
    std::uint32_t offSeconds = 0; // display timeout, 0: never
    int brightness = MaxBrightness;
    std::vector<std::string> makers; // last used first
    std::uint32_t hiddenModes = 0;   // bits of mode::
    SoundSettings sounds;
    std::string networkName; // for the app
    FirmwareNote firmwareNote = FirmwareNote::None;
};

struct Hooks
{
    std::function<long long()> now; // ms, never wraps
    // Store them
    std::function<void(std::uint32_t)> setOffSeconds;
    std::function<void(texts::Language)> setLanguage;
    std::function<void(const std::vector<std::string> &)> setMakers;
    Random random; // secure bytes
    // Null: this device cannot save dumps
    std::function<std::shared_ptr<Mode>()> readBambu;
    Wifi *wifi = nullptr; // null: no Wi-Fi
    Spoolman *spoolman = nullptr; // needs the Wi-Fi
    std::function<void(std::uint32_t)> setHiddenModes; // stores them
    // Both null: no clones
    std::shared_ptr<const Dumps> dumps;
    std::function<std::shared_ptr<Mode>(const osc::bambu::Dump &, bool once, osc::bambu::CloneFlow::OwnDump)> cloneBambu;
    // Both null: no tag passwords
    Passwords *passwords = nullptr; // closed outside of a process
    PasswordFiles *passwordFiles = nullptr;
    Transfer *transfer = nullptr; // null: none from the PC
    Update *update = nullptr; // always there
    // Both null: no speaker
    std::function<void(const SoundSettings &)> setSounds; // stores them
    std::function<void(int tone, int volume)> play;
    std::function<void(int sound, int volume)> tryRunning; // for a moment, 0: stop
    TigerData *tiger = nullptr; // null: no TigerTags
    Lists *lists = nullptr; // null: only the built-in one
    Databases *databases = nullptr; // null: no page for them
    std::function<void()> endSetup; // stores it
    std::function<Storage::State()> card;
    std::function<bool()> formatCard; // takes seconds
    std::function<void(int)> setBrightness; // stores it
    std::function<void(osc::spoolman::Order)> setSpoolOrder; // stores it
};

// Last row of a list: own entry
inline constexpr int OwnRow = -1;
inline constexpr int NothingRow = -2; // only a text

class Ui
{
public:
    enum class Page {
        Start, Tag, Settings, Timeout, Language,
        // Data to write, for all formats
        Form, Makers, Materials, Colors, OwnMaker, Types, Palette, Hex, ColorName, Temperature, Weight, OwnWeight,
        Diameter, Protection,
        Wifi, WifiName, WifiPassword, WifiNetwork,
        Spools, Spool, SpoolmanResult,
        SpoolmanSettings, SpoolmanServer, SpoolmanUser, SpoolmanPassword, SpoolmanForget, Modes,
        CloneMaterials, CloneTypes, CloneColors, CloneScans, CloneSource,
        TagPasswords, TagPassword, TagPasswordDelete, PasswordFiles, PasswordImport, PasswordExport, PasswordRepeat,
        PasswordWork, PasswordChoice, PasswordName, PasswordCreate, Firmware, Sounds, Sound, Volume,
        TigerBrands, TigerProducts, TigerMaterials, TigerFinishes, Databases, AskLoad, Reading,
        SetupLanguage, SetupCard, SetupTags, // first start, with Wifi and Databases
        WriteSpool, Weigh, EmptySpool, // of page Spool
        Brightness,
        SpoolOrder, Locations, Location,
        TagFormats, // of page Tag
        NewSpool, NewSpoolFilament, OtherFilaments, OtherFilament, NewSpoolWeight // for its tag
    };
    enum class Format { OpenSpool, OpenPrintTag, TigerTag };
    static constexpr size_t MaxMakers = 5; // last used

    Ui(Session &session, Settings settings, Hooks hooks);

    void create(lv_obj_t *screen);
    // After lv_timer_handler: taps and changes
    void update();
    void open(Page page);
    // from: the page to go back to
    void openForm(Format format, Page from = Page::Start);
    void confirmed(); // this firmware stays
    void startSetup(); // first start
    // Tag woke it; true: on the start screen
    bool placedInTheDark();
    std::vector<DataKind> usedKinds() const; // of the modes on offer
    Page page() const { return m_page; }
    const Filament &filament() const { return m_filament; }

private:
    using Action = std::function<void()>;
    enum class Tone { Neutral, Good, Warning, Bad };

    void rebuild();
    std::array<int, 4> shownNow() const;
    void updateStep();
    // Input pages stay when only the tag changes
    bool stays() const;
    // Loses nothing typed, asked or unread
    bool givesWay(Page page) const;
    // Second tap for the page before
    bool tooEarly() const;
    void tapped(lv_obj_t *object, Action action);
    // Parts of the screens
    void statusBar();
    void fillStatusBar();
    void header(const std::string &title, Action back, const std::string &subtitle = {});
    lv_obj_t *actionButton(int index, int count, const std::string &text, std::uint32_t background, Action action);
    void progress(int y);
    static void styleBar(lv_obj_t *bar, int y);
    // more: sign at the right end
    void row(lv_obj_t *list, int y, int height, const std::string &name, const std::string &value, bool more,
             Action action, const char *sign = LV_SYMBOL_RIGHT);
    void choice(lv_obj_t *list, int index, const std::string &name, bool selected, Action action);
    // Screens
    void pageScreen();
    void startScreen();
    void tagCard();
    // Lies there or did last; null: none
    const Card *shownCard() const;
    enum class TileStatus { Neutral, Good, Off };
    struct Tile
    {
        const char *icon = nullptr;
        std::string title, brief; // brief: for small tiles
        std::string text;
        TileStatus status = TileStatus::Neutral;
        Action action;
    };
    struct TagPassword
    {
        std::string name;
        int tags = 0;
        bool backedUp = false;
    };
    void showTiles(std::vector<Tile> tiles);
    void wideTile(lv_obj_t *t, int height, const Tile &tile);
    void smallTile(lv_obj_t *t, const Tile &tile);
    void compactTile(lv_obj_t *t, int height, const Tile &tile);
    void largeTile(lv_obj_t *t, const Tile &tile);
    std::uint32_t knownModes() const; // of this device and reader
    std::uint32_t possibleModes() const; // all while no reader is known
    void setupLanguageScreen();
    void openSetupCard();
    void setupCardScreen();
    void formatCard();
    void setupTagsScreen();
    void endSetup();
    std::vector<DataKind> kindsOf(std::uint32_t modes) const;
    bool isOffered(std::uint32_t mode) const { return !(m_settings.hiddenModes & mode); }
    // Name of a mode on tiles and lists
    static osc::Text modeTitle(std::uint32_t bit);
    void modesScreen();
    // action: with a sign at the right end
    void fact(lv_obj_t *area, int *y, const std::string &name, const std::string &value, std::uint32_t text_color,
              Action action = {});
    void tagScreen();
    void settingsScreen();
    void brightnessScreen();
    void timeoutScreen();
    void languageScreen();
    void processScreen();
    void questionScreen(const osc::Question &q, std::function<void(bool)> answer);
    void emblem(int y, Tone tone, const char *icon, const std::string &title);
    void subjectBand();
    // Link below the text, empty: none
    void result(int y, int height, const std::string &link = {}, Action action = {});
    void reset(const std::string &uid);

    // Data to write (OsdUiForm.cpp)
    void formScreen();
    // pick may be empty: only shown
    void filamentCard(const std::string &colorHex, const std::string &brand, const std::string &product, Action pick);
    bool hasFilament() const;
    void dataChanged();
    static const char *formatName(Format format);
    std::vector<Format> offeredFormats(bool nfcA, bool nfcV, bool fitsTigerTag) const;
    void formatList(const std::vector<Format> &formats, std::function<void(Format)> pick);
    // Values of a read tag for another one
    std::vector<Format> newTagFormats() const;
    void toNewTag(const osc::filamenttag::TagValues &values, const std::string &uid);
    void tagFormatsScreen();
    void fillFromTag(Format format);
    void updateFit();
    void writeTag();
    osc::opt::Request request() const;
    std::vector<osc::Text> dataErrors(Format format) const;
    std::vector<osc::Text> tagReasons(Format format, bool *present) const;
    Tile writeTile(const osc::Text &title, const char *brief, Format format);
    void makersScreen();
    // Of the current form
    DataKind listKind() const { return m_format == Format::OpenPrintTag ? DataKind::OpenPrintTag : DataKind::OpenSpool; }
    const filaments::Table &table(DataKind kind) const;
    const filaments::Table &table() const { return table(listKind()); }
    // Reads what is missing from the card first
    // maker: whose materials are needed, empty: none
    void withList(DataKind kind, const std::string &maker, const std::string &title, Page from, Action then);
    void readingScreen();
    void readList();
    void pickMaker(const std::string &name);
    void openMaterials(int maker);
    void openColors(int material);
    void openMakers();
    void picked();
    void materialsScreen();
    void colorsScreen();
    void typesScreen();
    void ownMakerScreen();
    void paletteScreen();
    void hexScreen();
    void pickHex(const std::string &hex);
    void colorNameScreen();
    void temperatureScreen();
    void stepper(int y, const std::string &name, bool lower);
    void showTemperatures();
    void weightScreen();
    void ownWeightScreen();
    void diameterScreen();
    void protectionScreen();
    // Search field and list; last row: own entry
    void searchList(const std::string &title, const std::string &subtitle, Action back, List::Fill fill,
                    std::function<void(int)> pick);
    void search(bool keepPlace = false);
    // Wi-Fi (OsdUiWifi.cpp)
    std::string wifiSetting() const;
    void wifiSymbol();
    void wifiChanged();
    void openWifi();
    void wifiScreen();
    void showNetworks();
    void pickNetwork(const Network &network);
    void wifiNameScreen();
    void openPassword(bool keep);
    void wifiPasswordScreen();
    void wifiNetworkScreen();
    void enterAgain();
    // Spoolman (OsdUiSpoolman.cpp)
    bool isSpoolmanPage() const;
    bool isPageOfSpool() const;
    void spoolmanChanged();
    void takeRest(); // of a newer list
    Tile spoolmanTile();
    void takeSpool(const osc::spoolman::Spool &spool); // for its page, the list starts anew
    void openSpool(const osc::spoolman::Spool &spool); // from the start screen
    void openSpools();
    void backToSpools(); // search, filter and place stay
    void loadSpools();
    void spoolsScreen();
    bool showsSpools() const; // maybe an older list
    std::string spoolState() const;
    void showSpools();
    void showSpoolsState();
    void spoolRow(int index, List::Row *r) const;
    void spoolButtons(); // order and filter
    void spoolOrderScreen();
    std::string tagOwner() const;
    std::string tagLine() const;
    void spoolScreen();
    void backToSpool();
    // Of a read tag, in Spoolman
    static bool isNewSpoolPage(Page page);
    bool offersNewSpool() const; // for the shown tag
    bool hasOffer() const;
    void openNewSpool(const std::string &uid, const osc::filamenttag::TagValues &values);
    void newSpoolScreen();
    void newSpoolForm(Action leave);
    double newSpoolWeight() const; // g, 0: unknown
    void choiceList(const std::vector<osc::spoolman::Choice> &choices, bool isOffer, Action back);
    void pickChoice(const osc::spoolman::Choice &choice, int row);
    void openOtherFilaments();
    void otherFilamentsScreen();
    void newSpoolWeightScreen();
    void leaveNewSpool(); // to its page, else to the tag
    // Settings lead back to that page
    void spoolmanFailure(Page from, Action again);
    std::vector<Format> spoolFormats() const; // that fit the tag
    void writeSpool();
    void writeSpoolScreen();
    void fillForm(const osc::spoolman::Spool &spool, Format format);
    // Spool the written tag gets, 0: none
    int linksTo() const;
    // Of the tag with the values; null: unknown
    const osc::spoolman::Spool *spoolOfSpared() const;
    void linkTo(const osc::spoolman::Spool &spool, const std::string &uid);
    void linkLine(); // of the form
    void linkWritten();
    void linkScreen();
    void openWeigh();
    void weighScreen();
    void emptySpoolScreen();
    void showNet();
    void openLocations();
    void locationsScreen();
    void takeNewest();
    void showLocations();
    void locationScreen();
    void setLocation(const std::string &location);
    void spoolmanResultScreen();
    // from: the page to go back to
    void openSpoolmanSettings(Page from);
    void spoolmanSettingsScreen();
    void connectSpoolman();
    static std::string shownServer(const std::string &server);
    void leaveSpoolmanSettings(Page to);
    bool keepsPassword() const;
    void spoolmanServerScreen();
    void spoolmanUserScreen();
    void spoolmanPasswordScreen();
    void spoolmanForgetScreen();
    void serverTransferScreen();
    // Bambu Lab clones (OsdUiBambu.cpp)
    bool canClone() const;
    void openCollection();
    void loadCollection();
    const Collection::Tree &dumps() const { return m_collection->tree(); }
    void collectionList(const std::string &title, const std::string &subtitle, Action back, int count, List::Fill fill,
                        std::function<void(int)> pick);
    void cloneMaterialsScreen();
    void openCloneTypes(std::uint32_t material);
    void cloneTypesScreen();
    void openCloneColors(std::uint32_t type);
    void cloneColorsScreen();
    void openScans();
    void loadRow();
    void cloneScansScreen();
    bool loadSource(const std::string &uid);
    void drawSource();
    // Invalid: not of the chosen color
    osc::bambu::Dump dumpOfColor(const std::string &uid) const;
    void cloneRead(const std::string &uid);
    void cloneSourceScreen();
    // Tag passwords (OsdUiPasswords.cpp)
    static osc::Text pcHint();
    osc::Question withPasswordHint(osc::Question q) const;
    osc::Question passwordKeyQuestion() const;
    void loadTagPasswords();
    void passwordsUnavailable();
    static std::string passwordDetail(const TagPassword &p);
    void openPasswordChoice();
    void passwordChoiceScreen();
    void passwordNameScreen();
    bool isTaken(const std::string &name) const;
    void createPassword(bool createKey);
    void passwordCreateScreen();
    void openTagPasswords();
    void tagPasswordsScreen();
    void tagPasswordScreen();
    void tagPasswordDeleteScreen();
    void openPasswordFiles();
    void passwordFilesScreen();
    void openPassphrase(Page page);
    void passwordImportScreen();
    void passwordExportScreen();
    void passwordRepeatScreen();
    void passwordWorkScreen();
    bool asksTransfer() const;
    void transferScreen();
    // Updates (OsdUiUpdate.cpp)
    void openFirmware();
    void lookForUpdate();
    void firmwareScreen();
    void showLoaded();
    // TigerTag (OsdUiTiger.cpp)
    osc::tiger::Data tigerData() const;
    Subject tigerSubject() const;
    osc::Text tigerHint() const;
    void tigerForm();
    void openTigerOwn();
    void openTigerBrands();
    void tigerBrandsScreen();
    void openTigerProducts(std::uint16_t brand);
    void loadTigerProducts();
    void tigerProductsScreen();
    std::string tigerMaterialName() const;
    void tigerMaterialsScreen();
    void tigerFinishesScreen();
    std::vector<int> searchTiger() const;
    // Data of all tag types (OsdUiDatabases.cpp)
    void openDatabases(Page from);
    void leaveDatabases();
    bool hasDatabase(DataKind kind) const;
    void leaveModes();
    void askLoadScreen();
    void loadNext();
    std::string databaseDate(DataKind kind) const;
    void databasesScreen();
    void loadDatabases(std::vector<DataKind> kinds);
    void showDatabaseLoaded();
    // Tones (OsdUiSounds.cpp)
    std::string soundSetting() const;
    void soundsScreen();
    void soundScreen();
    void volumeScreen();
    void soundsChanged();
    void leaveFirmware();
    // Text or number with keys
    void openInput(Page page, std::string text, Keys::Layout layout);
    void field(int y, int width, const std::string &hint, Action action);
    void passwordField(int y);
    bool isPassword() const;
    void updateField();
    // maxBytes 0: any
    void keys(size_t maxLetters, std::function<bool()> valid, Action done, size_t maxBytes = 0);
    void inputChanged();

    Session &m_session;
    Settings m_settings;
    Hooks m_hooks;
    lv_obj_t *m_screen = nullptr;
    Page m_page = Page::Start;
    std::deque<Action> m_actions; // of the objects shown
    Action m_pending;             // tapped, for update()
    bool m_stale = true;
    unsigned m_revision = 0;
    unsigned m_stepRevision = 0;
    // Updated in place while a step runs
    lv_obj_t *m_bar = nullptr;
    lv_obj_t *m_status = nullptr;
    lv_obj_t *m_subtitle = nullptr;
    bool m_process = false; // shown now
    // For a second tap on a new page
    static constexpr long long GuardMs = 400;
    static constexpr long long SuddenMs = 1000; // question over any page
    static constexpr long long DrawnMs = 60; // the screen is visible
    std::array<int, 4> m_shown = {}; // page and its states
    long long m_shownAt = 0;

    unsigned m_transferRevision = 0;
    unsigned m_updateRevision = 0;
    int m_soundEvent = 0; // of page Sound
    lv_obj_t *m_loadBar = nullptr;
    lv_obj_t *m_loadText = nullptr;
    lv_obj_t *m_loadLeft = nullptr;

    // Data to write, kept until the next start
    Filament m_filament;
    std::string m_spoolServer; // of its spool
    Format m_format = Format::OpenSpool;
    Page m_formFrom = Page::Start;
    osc::filamenttag::TagValues m_taken; // of page Tag, until another filament
    std::string m_takenFrom; // its UID: this tag is never written
    osc::TagProtection m_protection = osc::TagProtection::None;
    std::string m_passwordName; // for Password
    osc::Bytes m_message; // empty: data not valid
    lv_obj_t *m_form = nullptr;
    lv_obj_t *m_fit = nullptr;
    int m_formY = 0;
    // Picked so far, before the color
    bool m_chain = false; // else one value of the form
    int m_maker = -1;     // of the table, -1: own one
    std::string m_readTitle; // while the list is read
    Page m_readFrom = Page::Form;
    Action m_readThen;
    int m_material = -1;
    std::string m_ownMaker;
    std::string m_ownMaterial;
    lv_obj_t *m_temperatures[2] = {};
    int m_minBefore = 0, m_maxBefore = 0; // back restores them
    // Lists
    std::unique_ptr<List> m_list;
    std::vector<int> m_found; // table index, OwnRow, below: last used
    bool m_searching = false; // keys are open
    lv_obj_t *m_count = nullptr;
    // Input
    std::unique_ptr<Keys> m_keys;
    Keys::Layout m_layout = Keys::Layout::Letters;
    std::string m_text;
    std::string m_spoolSearch; // of the spool list
    int m_spoolsTop = 0;       // its place, for the next search()
    bool m_withoutTag = false; // its filter
    bool m_wantsReason = false; // loaded by hand: a failure in full
    std::string m_spoolShown;  // spoolState() of the page, text of the tile
    std::string m_pickedFrom;  // server of m_spool or the offer
    std::string m_hint;
    std::function<bool()> m_valid;
    bool m_changed = false;
    lv_obj_t *m_field = nullptr;
    lv_obj_t *m_cursor = nullptr;
    lv_obj_t *m_swatch = nullptr;
    lv_obj_t *m_unit = nullptr; // behind the number
    // Wi-Fi
    unsigned m_wifiRevision = 0;
    std::vector<Network> m_networks; // rows after the current one
    bool m_current = false;          // the list starts with it
    Network m_network;               // password asked for
    bool m_hidden = false;           // its name was entered
    bool m_cardReady = false;
    bool m_visible = false; // the password
    lv_obj_t *m_refresh = nullptr;
    // Spoolman
    unsigned m_spoolmanRevision = 0;
    osc::spoolman::Spool m_spool; // of its page
    int m_formSpool = 0; // the form was filled for it, 0: none
    std::optional<osc::spoolman::Choice> m_choice; // for a new spool
    int m_choiceRow = -1; // in the offer, -1: another filament
    std::vector<osc::spoolman::Choice> m_otherChoices; // of page OtherFilament
    std::optional<double> m_newWeight; // entered, g
    bool m_newSpoolShown = false;      // the button of page Tag
    enum class Link { None, Wanted, Started };
    Link m_link = Link::None; // of the tag being written
    std::string m_scale; // entered
    std::optional<double> m_emptySpool; // g, of m_spool
    std::vector<std::string> m_locations; // rows, empty: none
    lv_obj_t *m_net = nullptr;
    Page m_setupFrom = Page::Settings;
    std::string m_server, m_user, m_password; // entered, not checked yet
    bool m_keepPassword = false;              // the one of the device
    // Bambu Lab clones
    std::unique_ptr<Collection> m_collection; // null: not opened
    bool m_loading = false;   // reads the card after the next drawing
    bool m_noDumps = false;   // m_dumpsError: load them
    osc::Text m_dumpsError;   // of the index
    bool m_noScans = false; // none saved, no error
    osc::Text m_scansError;
    std::uint32_t m_dumpMaterial = 0, m_dumpType = 0, m_dumpColor = 0;
    std::vector<std::optional<std::string>> m_dumpDots; // of this type's colors
    struct Scan
    {
        std::string uid, name, colorHex;
        bool read = false;
    };
    std::vector<Scan> m_scans;
    int m_rowWanted = -1; // shown, but not read yet
    struct Source
    {
        enum class From { Collection, Scans, Tag };
        From from = From::Collection;
        std::string uid;
        osc::bambu::Dump dump;
        osc::Text error; // empty: the dump can be written
        bool damaged = false; // the collection, load it again
        bool used = false;
    };
    Source m_source;
    // Data of all tag types
    unsigned m_databasesRevision = 0;
    bool m_setup = false;         // first start
    enum class CardStep { Look, Ask, Format, Failed };
    CardStep m_cardStep = CardStep::Look;
    std::uint32_t m_setupTags = 0; // ticked there, bits of mode::
    std::uint32_t m_possible = 0;  // on the page now
    bool m_readerKnown = false;    // what it can do
    Page m_databasesFrom = Page::Settings;
    std::uint32_t m_addedModes = 0;      // turned on, page Modes
    std::vector<DataKind> m_addedKinds; // not loaded yet, page AskLoad
    std::vector<DataKind> m_nextKinds;  // wanted, once nothing else loads
    bool m_pcShown = false; // what the PC sends
    // Tag passwords
    std::vector<TagPassword> m_tagPasswords;
    std::string m_newName;
    Secrets::State m_passwordsState = Secrets::State::Ok;
    int m_passwordRow = -1; // of its page
    unsigned m_filesRevision = 0;
    std::vector<std::string> m_passwordFiles;
    osc::Text m_filesError;
    std::string m_passwordFile;
    std::string m_passphrase; // until it is repeated
    bool m_mismatch = false;
    osc::Text m_removed; // after an import
    // TigerTag
    std::optional<osc::tigerdb::Product> m_product; // of a TigerTag+, else own values
    std::vector<osc::tigerdb::Brand> m_tigerBrands; // with products
    std::uint16_t m_tigerBrand = 0; // products of this one
    struct TigerProduct
    {
        std::uint32_t id = 0;
        std::uint32_t name = 0, detail = 0, sku = 0; // in m_tigerNames
        bool twin = false; // another one has the same text
        osc::tiger::Rgb color{};
    };
    std::vector<TigerProduct> m_tigerProducts;
    std::string m_tigerNames; // each ends with 0
};

} // namespace osd::ui

#endif // OSD_UI_H
