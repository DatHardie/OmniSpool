#pragma once
// ---------------------------------------------------------------------------
// OmniSpool – serielles JSON-Protokoll (plattformunabhaengig)
//
// Diese Header-Datei ist die EINZIGE Quelle fuer alle Protokoll-Konstanten.
// Jede Firmware-Plattform (ESP8266, ESP32, Arduino, RP2040/Pico, ...) bindet
// sie ein, damit App und Reader garantiert dieselben Namen verwenden.
//
// Protokoll: Zeilenbasiertes JSON ueber USB-Serial (115200 Baud), eine
// Zeile = ein JSON-Objekt, mit '\n' terminiert. Siehe ../PROTOCOL.md.
// ---------------------------------------------------------------------------

#define SP_PROTOCOL_VERSION 22

// Arduino: names stay in flash; SP_NO_PROGMEM: plain C++
#if defined(ARDUINO) && !defined(SP_NO_PROGMEM)
#include <Arduino.h>
#define SP_PROGMEM PROGMEM
#else
#define SP_PROGMEM
#endif

// --- JSON-Schluessel (beide Richtungen) -----------------------------------
static const char SP_KEY_CMD[] SP_PROGMEM    = "cmd";     // App -> Reader: gewuenschtes Kommando
static const char SP_KEY_STATUS[] SP_PROGMEM = "status";  // Reader -> App: Antworttyp
static const char SP_KEY_ERROR[] SP_PROGMEM  = "message"; // Fehlertext (bei status=error)
static const char SP_KEY_UID[] SP_PROGMEM    = "uid";     // Tag-UID als Hex-String
static const char SP_KEY_TYPE[] SP_PROGMEM   = "type";    // Tag-Klasse nach SAK (z. B. "MIFARE_1K")
static const char SP_KEY_FW[] SP_PROGMEM     = "fw";      // Firmware-Version (int)
static const char SP_KEY_PROTO[] SP_PROGMEM  = "proto";   // Protokollversion (int)
static const char SP_KEY_DEVICE[] SP_PROGMEM = "device";  // Plattform-Kennung (z. B. "OmniSpool-ESP8266")
static const char SP_KEY_DATA[] SP_PROGMEM   = "data";    // Seiten, Bloecke oder Frame als Hex-String
static const char SP_KEY_BYTES[] SP_PROGMEM   = "bytes";   // ntagwrite: Anzahl geschriebener Bytes
static const char SP_KEY_KEY[] SP_PROGMEM     = "key";     // benutzter Schluessel als Hex-String
static const char SP_KEY_KEYS[] SP_PROGMEM    = "keys";    // scan: 12 Hex-Zeichen je Sektor ab 0
static const char SP_KEY_SECTORS[] SP_PROGMEM = "sectors"; // scan: Liste der Sektoren
static const char SP_KEY_SECTOR[] SP_PROGMEM  = "s";       // scan: Sektornummer
static const char SP_KEY_SLOT[] SP_PROGMEM    = "slot";    // scan: Schluesseltyp "A", "B", "-"
static const char SP_KEY_READ[] SP_PROGMEM    = "read";    // scan: Sektor lesbar (bool)
static const char SP_KEY_WRITE[] SP_PROGMEM   = "write";   // scan: Sektor beschreibbar (bool)
static const char SP_KEY_PAGE[] SP_PROGMEM    = "page";    // ntag: erste Seite; Fehler: betroffene Seite
static const char SP_KEY_PAGES[] SP_PROGMEM   = "pages";   // ntag: Seitenzahl des Tags
static const char SP_KEY_PWD[] SP_PROGMEM     = "pwd";     // NTAG-Passwort, 8 Hex-Zeichen
static const char SP_KEY_NEWPWD[] SP_PROGMEM  = "newpwd";  // ntagprotect: neues Passwort
static const char SP_KEY_PACK[] SP_PROGMEM    = "pack";    // ntagprotect: Bestaetigung, 4 Hex-Zeichen
static const char SP_KEY_AUTH0[] SP_PROGMEM   = "auth0";   // erste geschuetzte Seite (255 = aus)
static const char SP_KEY_ACCESS[] SP_PROGMEM  = "access";  // ntag: ACCESS-Byte (PROT, CFGLCK, ...)
static const char SP_KEY_CC[] SP_PROGMEM     = "cc";      // ntag: Capability Container (Seite 3)
static const char SP_KEY_LOCK[] SP_PROGMEM   = "lock";    // ntag: statische + dynamische Sperrbytes
static const char SP_KEY_MODEL[] SP_PROGMEM  = "model";   // ntag: "NTAG213", "NTAG215", "NTAG216"

// Envelope, identification and capabilities
static const char SP_KEY_ID[] SP_PROGMEM      = "id";      // request number, echoed in replies
static const char SP_KEY_CODE[] SP_PROGMEM    = "code";    // machine-readable error code (SP_ERR_*)
static const char SP_KEY_MCU[] SP_PROGMEM     = "mcu";     // microcontroller, e.g. "ESP8266"
static const char SP_KEY_BOARD[] SP_PROGMEM   = "board";   // image id, if the build defines one
static const char SP_KEY_CMDS[] SP_PROGMEM    = "cmds";    // supported command names
static const char SP_KEY_READERS[] SP_PROGMEM = "readers"; // one object per reader slot, {} if empty
static const char SP_KEY_CHIP[] SP_PROGMEM    = "chip";    // reader chip, e.g. "MFRC522"
static const char SP_KEY_VER[] SP_PROGMEM     = "ver";     // chip version as hex
static const char SP_KEY_RF[] SP_PROGMEM      = "rf";      // air interfaces (SP_RF_*)
static const char SP_KEY_MAXLINE[] SP_PROGMEM = "maxline"; // longest accepted request line
static const char SP_KEY_MAXDATA[] SP_PROGMEM = "maxdata"; // most data bytes per reply
static const char SP_KEY_CHIPS[] SP_PROGMEM   = "chips";   // chips the reader setting accepts
static const char SP_KEY_EVENTS[] SP_PROGMEM  = "events";  // event names (SP_EV_*)
static const char SP_KEY_OPTS[] SP_PROGMEM    = "opts";    // reserved: later additions, "<command>.<key>"
static const char SP_KEY_QUEUE[] SP_PROGMEM   = "queue";   // reserved: commands accepted at once
static const char SP_KEY_READER[] SP_PROGMEM  = "reader";  // index into "readers", default 0
static const char SP_KEY_TIMEOUT[] SP_PROGMEM = "timeout"; // tag wait time in ms
static const char SP_KEY_EVENT[] SP_PROGMEM   = "event";   // event name in status "event"
static const char SP_KEY_DONE[] SP_PROGMEM    = "done";    // progress: finished steps
static const char SP_KEY_TOTAL[] SP_PROGMEM   = "total";   // progress: all steps

// select, mfcread, mfcwrite, mfcwprobe, raw, field
static const char SP_KEY_COUNT[] SP_PROGMEM   = "count";   // number of pages or blocks
static const char SP_KEY_BLOCK[] SP_PROGMEM   = "block";   // first MIFARE Classic block; error: failed block
static const char SP_KEY_END[] SP_PROGMEM     = "end";     // mfcwrite, ntagwrite: last block or page of the whole write
static const char SP_KEY_KEYB[] SP_PROGMEM    = "keyb";    // true: authenticate with key B
static const char SP_KEY_ATQA[] SP_PROGMEM    = "atqa";    // ISO 14443-A ATQA as hex
static const char SP_KEY_SAK[] SP_PROGMEM     = "sak";     // ISO 14443-A SAK as hex
static const char SP_KEY_GETVER[] SP_PROGMEM  = "getver";  // NTAG/Ultralight GET_VERSION as hex
static const char SP_KEY_ATS[] SP_PROGMEM     = "ats";     // answer to RATS as hex
static const char SP_KEY_SIG[] SP_PROGMEM     = "sig";     // select: NTAG READ_SIG answer as hex
static const char SP_KEY_MAGIC[] SP_PROGMEM   = "magic";   // select: magic tag features (SP_MAGIC_*)
static const char SP_KEY_BITS[] SP_PROGMEM    = "bits";    // raw: valid bits in last byte
static const char SP_KEY_CRC[] SP_PROGMEM     = "crc";     // raw: append CRC_A to the frame
static const char SP_KEY_WUPA[] SP_PROGMEM    = "wupa";    // raw: wake up and select first
static const char SP_KEY_RAW[] SP_PROGMEM     = "raw";     // readers entry: raw frame abilities
static const char SP_KEY_ON[] SP_PROGMEM      = "on";      // field: RF field on or off
static const char SP_KEY_WRITABLE[] SP_PROGMEM = "writable"; // mfcwprobe: block accepts WRITE
static const char SP_KEY_BLOCK0[] SP_PROGMEM = "block0"; // mfcwrite: allow block 0 alone
static const char SP_KEY_ANYTYPE[] SP_PROGMEM = "anytype"; // skip the MIFARE Classic type check (magic tag with a wrong SAK)

// i15inv, i15xfer
static const char SP_KEY_TAGS[] SP_PROGMEM    = "tags";    // i15inv: list of uid and dsfid
static const char SP_KEY_DSFID[] SP_PROGMEM   = "dsfid";   // data storage format identifier as hex
static const char SP_KEY_FLAGS[] SP_PROGMEM   = "flags";   // i15xfer: option bit 64 or 0
static const char SP_KEY_TAGCODE[] SP_PROGMEM = "tagcode"; // tag_error: the tag's error code as hex

// cfgget/cfgset, reader bus
static const char SP_KEY_NAME[] SP_PROGMEM  = "name";  // cfgget/cfgset: setting name; ping, wifiget: name in the network
static const char SP_KEY_VALUE[] SP_PROGMEM = "value"; // cfgget/cfgset: setting value
static const char SP_KEY_INDEX[] SP_PROGMEM = "index"; // pwdsave: line of "count", from 0
static const char SP_KEY_ADDED[] SP_PROGMEM = "added"; // pwdsave: new passwords
static const char SP_KEY_RENAMED[] SP_PROGMEM = "renamed"; // pwdsave: of them, names were taken
static const char SP_KEY_BUS[] SP_PROGMEM   = "bus";   // readers entry: SP_BUS_*
static const char SP_KEY_SIZE[] SP_PROGMEM  = "size";  // fwupdate: bytes of the new firmware
static const char SP_KEY_MD5[] SP_PROGMEM   = "md5";   // fwupdate: checksum of the new firmware as hex
static const char SP_KEY_BAUD[] SP_PROGMEM  = "baud";  // fwupdate: speed of the serial port until the end
static const char SP_KEY_OFFSET[] SP_PROGMEM = "offset"; // fwupdate: position of the data; reply: next one
static const char SP_KEY_URL[] SP_PROGMEM   = "url";   // fwcheck, fwload: address of a firmware file
static const char SP_KEY_SSID[] SP_PROGMEM  = "ssid";  // wifiset, wifiget: name of the network
static const char SP_KEY_PASSWORD[] SP_PROGMEM = "password"; // wifiset: of the network
static const char SP_KEY_ADDRESS[] SP_PROGMEM = "address"; // ping, wifiset, wifiget: the board's address there
static const char SP_KEY_PROTECTED[] SP_PROGMEM = "protected"; // wifiget, wifipwd: apps in the network need a password
static const char SP_KEY_SALT[] SP_PROGMEM  = "salt";  // wifipwd, login_needed: of the access key, hex
static const char SP_KEY_ROUNDS[] SP_PROGMEM = "rounds"; // wifipwd, login_needed: PBKDF2 rounds of the key
static const char SP_KEY_NONCE[] SP_PROGMEM = "nonce"; // login_needed: to be answered, once
static const char SP_KEY_PROOF[] SP_PROGMEM = "proof"; // login: answer to the nonce
static const char SP_BUS_SPI[] SP_PROGMEM   = "spi";
static const char SP_BUS_I2C[] SP_PROGMEM   = "i2c";
static const char SP_CFG_READER[] SP_PROGMEM = "reader"; // setting: chip, bus, pins
static const char SP_CFG_AUTO[] SP_PROGMEM   = "auto";   // reader value: find at default pins
static const char SP_CHIP_MFRC522[] SP_PROGMEM = "mfrc522"; // reader value: chip
static const char SP_CHIP_PN532[] SP_PROGMEM   = "pn532";   // reader value
static const char SP_CHIP_CLRC663[] SP_PROGMEM = "clrc663"; // reader value
static const char SP_CHIP_PN5180[] SP_PROGMEM  = "pn5180";  // reader value
static const char SP_CHIP_PN7150[] SP_PROGMEM  = "pn7150";  // reader value
static const char SP_CHIP_PN7160[] SP_PROGMEM  = "pn7160";  // reader value
static const char SP_CHIP_ST25R3916[] SP_PROGMEM = "st25r3916"; // reader value

// Reserved keys for planned commands (not implemented)
static const char SP_KEY_PRESENT[] SP_PROGMEM = "present"; // tag event: tag on reader
static const char SP_KEY_BUTTON[] SP_PROGMEM  = "button";  // button event: button index
static const char SP_KEY_PRESSED[] SP_PROGMEM = "pressed"; // button event: pressed or released
static const char SP_KEY_TEXT[] SP_PROGMEM    = "text";    // log event: diagnostic text

// --- Kommandos (App -> Reader) --------------------------------------------
static const char SP_CMD_PING[] SP_PROGMEM      = "ping";
static const char SP_CMD_SCAN[] SP_PROGMEM      = "scan";
static const char SP_CMD_NTAG_READ[] SP_PROGMEM  = "ntagread";
static const char SP_CMD_NTAG_WRITE[] SP_PROGMEM = "ntagwrite";
static const char SP_CMD_NTAG_PROTECT[] SP_PROGMEM   = "ntagprotect";
static const char SP_CMD_NTAG_UNPROTECT[] SP_PROGMEM = "ntagunprotect";
static const char SP_CMD_NTAG_LOCK[] SP_PROGMEM  = "ntaglock";
static const char SP_CMD_SUBSCRIBE[] SP_PROGMEM  = "subscribe"; // choose events
static const char SP_CMD_SELECT[] SP_PROGMEM   = "select";   // identify tag, magic probes
static const char SP_CMD_MFC_READ[] SP_PROGMEM = "mfcread";  // MIFARE Classic blocks
static const char SP_CMD_MFC_WRITE[] SP_PROGMEM = "mfcwrite"; // MIFARE Classic blocks
static const char SP_CMD_RAW[] SP_PROGMEM      = "raw";      // ISO 14443-A raw frame
static const char SP_CMD_FIELD[] SP_PROGMEM    = "field";    // RF field on or off
static const char SP_CMD_MFC_WPROBE[] SP_PROGMEM = "mfcwprobe"; // WRITE probe, no data
static const char SP_CMD_CFG_GET[] SP_PROGMEM  = "cfgget";   // read device setting
static const char SP_CMD_CFG_SET[] SP_PROGMEM  = "cfgset";   // change device setting
static const char SP_CMD_I15_INV[] SP_PROGMEM  = "i15inv";   // ISO 15693: find tags
static const char SP_CMD_I15_XFER[] SP_PROGMEM = "i15xfer";  // ISO 15693: one request to a tag
static const char SP_CMD_PWD_SAVE[] SP_PROGMEM = "pwdsave";  // display boards: save tag passwords
static const char SP_CMD_FW_UPDATE[] SP_PROGMEM = "fwupdate"; // new firmware over the serial line
static const char SP_CMD_WIFI_GET[] SP_PROGMEM = "wifiget"; // stored network
static const char SP_CMD_WIFI_SET[] SP_PROGMEM = "wifiset"; // join and store a network, or forget it
static const char SP_CMD_WIFI_PWD[] SP_PROGMEM = "wifipwd"; // key for apps in the network, or none
static const char SP_CMD_LOGIN[] SP_PROGMEM    = "login";   // only over Wi-Fi: proves the key
static const char SP_CMD_FW_CHECK[] SP_PROGMEM = "fwcheck"; // firmware at an address, over Wi-Fi
static const char SP_CMD_FW_LOAD[] SP_PROGMEM  = "fwload";  // install it, over Wi-Fi
static const char SP_CMD_BOOTLOADER[] SP_PROGMEM = "bootloader"; // restart into the boot loader drive

// Reserved commands (planned, not implemented)
static const char SP_CMD_CANCEL[] SP_PROGMEM   = "cancel";   // stop the running command
static const char SP_CMD_T2_READ[] SP_PROGMEM  = "t2read";   // Type 2: read pages
static const char SP_CMD_T2_WRITE[] SP_PROGMEM = "t2write";  // Type 2: write pages
static const char SP_CMD_SELFTEST[] SP_PROGMEM = "selftest"; // reader chip self-test

// --- Wi-Fi: DNS-SD service "_omnispool._tcp" ------------------------------
#define SP_NET_SERVICE "omnispool"
#define SP_NET_PORT 7920
// TXT entries besides SP_KEY_MCU, SP_KEY_BOARD, SP_KEY_FW, SP_KEY_PROTO
#define SP_NET_PROTECTED "pw" // "1": needs a password

// --- Statuswerte (Reader -> App) ------------------------------------------
static const char SP_ST_READY[] SP_PROGMEM    = "ready";     // nach Boot
static const char SP_ST_OK[] SP_PROGMEM       = "ok";        // Kommando erfolgreich
static const char SP_ST_ERROR[] SP_PROGMEM    = "error";     // Kommando fehlgeschlagen (+ SP_KEY_ERROR)
static const char SP_ST_EVENT[] SP_PROGMEM    = "event";     // unsolicited, after subscribe

// --- Error codes (SP_KEY_CODE) --------------------------------
static const char SP_ERR_INVALID_JSON[] SP_PROGMEM     = "invalid_json";
static const char SP_ERR_LINE_TOO_LONG[] SP_PROGMEM    = "line_too_long";
static const char SP_ERR_UNKNOWN_COMMAND[] SP_PROGMEM  = "unknown_command";
static const char SP_ERR_INVALID_ARGUMENT[] SP_PROGMEM = "invalid_argument";
static const char SP_ERR_MISSING_ARGUMENT[] SP_PROGMEM = "missing_argument";
static const char SP_ERR_NOT_SUPPORTED[] SP_PROGMEM    = "not_supported";
static const char SP_ERR_NO_TAG[] SP_PROGMEM           = "no_tag";
static const char SP_ERR_SEVERAL_TAGS[] SP_PROGMEM     = "several_tags"; // only one may lie there
static const char SP_ERR_WRONG_TAG[] SP_PROGMEM        = "wrong_tag";
static const char SP_ERR_TAG_MISMATCH[] SP_PROGMEM     = "tag_mismatch";
static const char SP_ERR_TAG_LOST[] SP_PROGMEM         = "tag_lost";
static const char SP_ERR_AUTH_FAILED[] SP_PROGMEM      = "auth_failed";
static const char SP_ERR_READ_FAILED[] SP_PROGMEM      = "read_failed";
static const char SP_ERR_WRITE_FAILED[] SP_PROGMEM     = "write_failed";
static const char SP_ERR_VERIFY_FAILED[] SP_PROGMEM    = "verify_failed";
static const char SP_ERR_LOCKED[] SP_PROGMEM           = "locked";
static const char SP_ERR_BUSY[] SP_PROGMEM             = "busy";
static const char SP_ERR_CANCELLED[] SP_PROGMEM        = "cancelled";
static const char SP_ERR_INTERNAL[] SP_PROGMEM         = "internal";
static const char SP_ERR_NO_READER[] SP_PROGMEM        = "no_reader"; // no reader chip answers
static const char SP_ERR_TAG_ERROR[] SP_PROGMEM        = "tag_error"; // the tag refused the request
static const char SP_ERR_NOT_ACCEPTED[] SP_PROGMEM     = "not_accepted"; // the user declined on the screen
static const char SP_ERR_NO_STORAGE[] SP_PROGMEM       = "no_storage"; // no room, or the device cannot save it
static const char SP_ERR_WIFI_FAILED[] SP_PROGMEM      = "wifi_failed"; // no network joined
static const char SP_ERR_DOWNLOAD_FAILED[] SP_PROGMEM  = "download_failed"; // the release cannot be loaded
static const char SP_ERR_UPDATE_REFUSED[] SP_PROGMEM   = "update_refused"; // none for this board, or not usable
static const char SP_ERR_LOGIN_NEEDED[] SP_PROGMEM    = "login_needed"; // over Wi-Fi: no or a wrong proof

// --- Event names (SP_KEY_EVENT) -------------------------------
static const char SP_EV_PROGRESS[] SP_PROGMEM = "progress"; // step of the running command
static const char SP_EV_TAG[] SP_PROGMEM      = "tag";      // reserved: tag placed or removed
static const char SP_EV_BUTTON[] SP_PROGMEM   = "button";   // reserved: hardware button
static const char SP_EV_LOG[] SP_PROGMEM      = "log";      // reserved: diagnostic text

// --- Air interfaces (SP_KEY_RF) -------------------------------------------
static const char SP_RF_14A[] SP_PROGMEM    = "14a";    // ISO 14443-A
static const char SP_RF_14B[] SP_PROGMEM    = "14b";    // ISO 14443-B
static const char SP_RF_15693[] SP_PROGMEM  = "15693";  // ISO 15693 (NFC-V)
static const char SP_RF_FELICA[] SP_PROGMEM = "felica"; // FeliCa (NFC-F)
static const char SP_RF_LF[] SP_PROGMEM     = "lf";     // 125 kHz tags

// --- Raw frame abilities (SP_KEY_RAW) -------------------------------------
static const char SP_RAW_CRC[] SP_PROGMEM   = "crc";   // whole bytes with CRC_A
static const char SP_RAW_BITS[] SP_PROGMEM  = "bits";  // last byte may have 1-7 bits
static const char SP_RAW_NOCRC[] SP_PROGMEM = "nocrc"; // frames without CRC_A

// --- Magic tag features (SP_KEY_MAGIC) -----------------------
static const char SP_MAGIC_GEN1A[] SP_PROGMEM   = "gen1a";   // 40/43 backdoor, full access
static const char SP_MAGIC_GEN1B[] SP_PROGMEM   = "gen1b";   // 40 backdoor without 43
static const char SP_MAGIC_USCUID[] SP_PROGMEM  = "uscuid";  // config readable after backdoor
static const char SP_MAGIC_GDM[] SP_PROGMEM     = "gdm";     // magic auth command 80
static const char SP_MAGIC_GEN2[] SP_PROGMEM    = "gen2";    // block 0 direct write (CUID)
static const char SP_MAGIC_FUID[] SP_PROGMEM    = "fuid";    // write-once UID, not written yet
static const char SP_MAGIC_GEN3[] SP_PROGMEM    = "gen3";    // block 0 readable without auth
static const char SP_MAGIC_GEN4GTU[] SP_PROGMEM = "gen4gtu"; // CF commands, default password
static const char SP_MAGIC_NTAG21X[] SP_PROGMEM = "ntag21x"; // magic NTAG21x (page F0)
