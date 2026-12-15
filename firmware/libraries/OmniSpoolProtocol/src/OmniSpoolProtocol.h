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

#define SP_PROTOCOL_VERSION 15

// Arduino: names stay in flash, not RAM
#ifdef ARDUINO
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
static const char SP_KEY_TYPE[] SP_PROGMEM   = "type";    // Kartentyp (z. B. "MIFARE_1K", "NTAG215")
static const char SP_KEY_FW[] SP_PROGMEM     = "fw";      // Firmware-Version (int)
static const char SP_KEY_PROTO[] SP_PROGMEM  = "proto";   // Protokollversion (int)
static const char SP_KEY_DEVICE[] SP_PROGMEM = "device";  // Plattform-Kennung (z. B. "OmniSpool-ESP8266")
static const char SP_KEY_DATA[] SP_PROGMEM   = "data";    // NTAG: Seiteninhalt als Hex-String
static const char SP_KEY_BLOCKS[] SP_PROGMEM = "blocks";  // 64 Hex-Bloecke (bamburead/bambuwrite)
static const char SP_KEY_KEEPUID[] SP_PROGMEM = "keepuid";// bambuwrite: nur Datenbloecke schreiben
static const char SP_KEY_BYTES[] SP_PROGMEM   = "bytes";   // ntagwrite: Anzahl geschriebener Bytes
static const char SP_KEY_KEY[] SP_PROGMEM     = "key";     // benutzter Schluessel als Hex-String
static const char SP_KEY_KEYS[] SP_PROGMEM    = "keys";    // bambukdf (<=6): Liste; scan (8): hex je Sektor
static const char SP_KEY_MODE[] SP_PROGMEM    = "mode";    // bambuwrite: SP_MODE_CLONE oder SP_MODE_DATA
static const char SP_KEY_SECTORS[] SP_PROGMEM = "sectors"; // scan: Liste der Sektoren
static const char SP_KEY_SECTOR[] SP_PROGMEM  = "s";       // scan: Sektornummer
static const char SP_KEY_SLOT[] SP_PROGMEM    = "slot";    // scan: Schluesseltyp "A", "B", "-"
static const char SP_KEY_READ[] SP_PROGMEM    = "read";    // scan: Sektor lesbar (bool)
static const char SP_KEY_WRITE[] SP_PROGMEM   = "write";   // scan: Sektor beschreibbar (bool)
static const char SP_KEY_PAGE[] SP_PROGMEM    = "page";    // ntagwrite: erste Seite
static const char SP_KEY_PAGES[] SP_PROGMEM   = "pages";   // ntag: Seitenzahl des Tags
static const char SP_KEY_PWD[] SP_PROGMEM     = "pwd";     // NTAG-Passwort, 8 Hex-Zeichen
static const char SP_KEY_NEWPWD[] SP_PROGMEM  = "newpwd";  // ntagprotect: neues Passwort
static const char SP_KEY_PACK[] SP_PROGMEM    = "pack";    // ntagprotect: Bestaetigung, 4 Hex-Zeichen
static const char SP_KEY_AUTH0[] SP_PROGMEM   = "auth0";   // erste geschuetzte Seite (255 = aus)
static const char SP_KEY_ACCESS[] SP_PROGMEM  = "access";  // ntag: ACCESS-Byte (PROT, CFGLCK, ...)
static const char SP_KEY_CC[] SP_PROGMEM     = "cc";      // ntag: Capability Container (Seite 3)
static const char SP_KEY_LOCK[] SP_PROGMEM   = "lock";    // ntag: statische + dynamische Sperrbytes

// Protocol 3: envelope, identification and capabilities
static const char SP_KEY_ID[] SP_PROGMEM      = "id";      // request number, echoed in replies
static const char SP_KEY_CODE[] SP_PROGMEM    = "code";    // machine-readable error code (SP_ERR_*)
static const char SP_KEY_MCU[] SP_PROGMEM     = "mcu";     // microcontroller, e.g. "ESP8266"
static const char SP_KEY_CMDS[] SP_PROGMEM    = "cmds";    // supported command names
static const char SP_KEY_READERS[] SP_PROGMEM = "readers"; // RF front ends, one object each
static const char SP_KEY_CHIP[] SP_PROGMEM    = "chip";    // reader chip, e.g. "MFRC522"
static const char SP_KEY_VER[] SP_PROGMEM     = "ver";     // chip version as hex
static const char SP_KEY_RF[] SP_PROGMEM      = "rf";      // air interfaces (SP_RF_*)
static const char SP_KEY_MAXLINE[] SP_PROGMEM = "maxline"; // longest accepted request line
static const char SP_KEY_ENC[] SP_PROGMEM     = "enc";     // bulk data encodings (SP_ENC_*)
static const char SP_KEY_EVENTS[] SP_PROGMEM  = "events";  // event names (SP_EV_*)
static const char SP_KEY_OPTS[] SP_PROGMEM    = "opts";    // understood optional request keys
static const char SP_KEY_QUEUE[] SP_PROGMEM   = "queue";   // reserved: commands accepted at once
static const char SP_KEY_READER[] SP_PROGMEM  = "reader";  // index into "readers", default 0
static const char SP_KEY_TIMEOUT[] SP_PROGMEM = "timeout"; // tag wait time in ms
static const char SP_KEY_EVENT[] SP_PROGMEM   = "event";   // event name in status "event"
static const char SP_KEY_DONE[] SP_PROGMEM    = "done";    // progress: finished steps
static const char SP_KEY_TOTAL[] SP_PROGMEM   = "total";   // progress: all steps

// Protocol 4: select, mfcread, mfcwrite, raw, field
static const char SP_KEY_COUNT[] SP_PROGMEM   = "count";   // number of pages or blocks
static const char SP_KEY_BLOCK[] SP_PROGMEM   = "block";   // first MIFARE Classic block
static const char SP_KEY_KEYB[] SP_PROGMEM    = "keyb";    // true: authenticate with key B
static const char SP_KEY_ATQA[] SP_PROGMEM    = "atqa";    // ISO 14443-A ATQA as hex
static const char SP_KEY_SAK[] SP_PROGMEM     = "sak";     // ISO 14443-A SAK as hex
static const char SP_KEY_GETVER[] SP_PROGMEM  = "getver";  // NTAG/Ultralight GET_VERSION as hex
static const char SP_KEY_ATS[] SP_PROGMEM     = "ats";     // answer to RATS as hex
static const char SP_KEY_MAGIC[] SP_PROGMEM   = "magic";   // select: magic card features (SP_MAGIC_*)
static const char SP_KEY_BITS[] SP_PROGMEM    = "bits";    // raw: valid bits in last byte
static const char SP_KEY_CRC[] SP_PROGMEM     = "crc";     // raw: append CRC_A to the frame
static const char SP_KEY_WUPA[] SP_PROGMEM    = "wupa";    // raw: wake up and select first
static const char SP_KEY_RAW[] SP_PROGMEM     = "raw";     // readers entry: raw frame abilities
static const char SP_KEY_ON[] SP_PROGMEM      = "on";      // field: RF field on or off

// Protocol 5: mfcwprobe
static const char SP_KEY_WRITABLE[] SP_PROGMEM = "writable"; // mfcwprobe: block accepts WRITE

// Protocol 6: mfcwrite option
static const char SP_KEY_BLOCK0[] SP_PROGMEM = "block0"; // mfcwrite: allow block 0 alone

// Protocol 9: mfcread/mfcwrite option
static const char SP_KEY_ANYTYPE[] SP_PROGMEM = "anytype"; // skip the MIFARE Classic type check (magic tag with a wrong SAK)

// Protocol 10: cfgget/cfgset, reader bus
static const char SP_KEY_NAME[] SP_PROGMEM  = "name";  // cfgget/cfgset: setting name
static const char SP_KEY_VALUE[] SP_PROGMEM = "value"; // cfgget/cfgset: setting value
static const char SP_KEY_BUS[] SP_PROGMEM   = "bus";   // readers entry: SP_BUS_*
static const char SP_BUS_SPI[] SP_PROGMEM   = "spi";
static const char SP_BUS_I2C[] SP_PROGMEM   = "i2c";
static const char SP_CFG_READER[] SP_PROGMEM = "reader"; // setting: chip, bus, pins
static const char SP_CFG_AUTO[] SP_PROGMEM   = "auto";   // reader value: find at default pins
static const char SP_CHIP_MFRC522[] SP_PROGMEM = "mfrc522"; // reader value: chip
static const char SP_CHIP_PN532[] SP_PROGMEM   = "pn532";   // reader value, protocol 11
static const char SP_CHIP_CLRC663[] SP_PROGMEM = "clrc663"; // reader value, protocol 12
static const char SP_CHIP_PN5180[] SP_PROGMEM  = "pn5180";  // reader value, protocol 13
static const char SP_CHIP_PN7150[] SP_PROGMEM  = "pn7150";  // reader value, protocol 14
static const char SP_CHIP_PN7160[] SP_PROGMEM  = "pn7160";  // reader value, protocol 14
static const char SP_CHIP_ST25R3916[] SP_PROGMEM = "st25r3916"; // reader value, protocol 15

// Reserved keys for planned commands (not implemented)
static const char SP_KEY_FLAGS[] SP_PROGMEM   = "flags";   // ISO 15693 request flags
static const char SP_KEY_TAGS[] SP_PROGMEM    = "tags";    // inventory result list
static const char SP_KEY_PRESENT[] SP_PROGMEM = "present"; // tag event: tag on reader
static const char SP_KEY_BUTTON[] SP_PROGMEM  = "button";  // button event: button index
static const char SP_KEY_PRESSED[] SP_PROGMEM = "pressed"; // button event: pressed or released
static const char SP_KEY_TEXT[] SP_PROGMEM    = "text";    // log event: diagnostic text

// --- Werte fuer SP_KEY_MODE -----------------------------------------------
static const char SP_MODE_CLONE[] SP_PROGMEM = "clone";  // Vollklon inklusive UID
static const char SP_MODE_DATA[] SP_PROGMEM  = "data";   // nur Datenbloecke geschrieben

// --- Kommandos (App -> Reader) --------------------------------------------
static const char SP_CMD_PING[] SP_PROGMEM      = "ping";
static const char SP_CMD_SCAN[] SP_PROGMEM      = "scan";
static const char SP_CMD_BAMBU_KDF[] SP_PROGMEM  = "bambukdf";
static const char SP_CMD_BAMBU_READ[] SP_PROGMEM = "bamburead";
static const char SP_CMD_BAMBU_WRITE[] SP_PROGMEM= "bambuwrite";
static const char SP_CMD_NTAG_READ[] SP_PROGMEM  = "ntagread";
static const char SP_CMD_NTAG_WRITE[] SP_PROGMEM = "ntagwrite";
static const char SP_CMD_NTAG_PROTECT[] SP_PROGMEM   = "ntagprotect";
static const char SP_CMD_NTAG_UNPROTECT[] SP_PROGMEM = "ntagunprotect";
static const char SP_CMD_NTAG_LOCK[] SP_PROGMEM  = "ntaglock";
static const char SP_CMD_SUBSCRIBE[] SP_PROGMEM  = "subscribe"; // protocol 3: choose events
static const char SP_CMD_SELECT[] SP_PROGMEM   = "select";   // protocol 4: identify tag, magic probes
static const char SP_CMD_MFC_READ[] SP_PROGMEM = "mfcread";  // protocol 4: MIFARE Classic blocks
static const char SP_CMD_MFC_WRITE[] SP_PROGMEM = "mfcwrite"; // protocol 4: MIFARE Classic blocks
static const char SP_CMD_RAW[] SP_PROGMEM      = "raw";      // protocol 4: ISO 14443-A raw frame
static const char SP_CMD_FIELD[] SP_PROGMEM    = "field";    // protocol 4: RF field on or off
static const char SP_CMD_MFC_WPROBE[] SP_PROGMEM = "mfcwprobe"; // protocol 5: WRITE probe, no data
static const char SP_CMD_CFG_GET[] SP_PROGMEM  = "cfgget";   // protocol 10: read device setting
static const char SP_CMD_CFG_SET[] SP_PROGMEM  = "cfgset";   // protocol 10: change device setting

// Reserved commands (planned, not implemented)
static const char SP_CMD_CANCEL[] SP_PROGMEM   = "cancel";   // stop the running command
static const char SP_CMD_T2_READ[] SP_PROGMEM  = "t2read";   // Type 2: read pages
static const char SP_CMD_T2_WRITE[] SP_PROGMEM = "t2write";  // Type 2: write pages
static const char SP_CMD_I15_INV[] SP_PROGMEM  = "i15inv";   // ISO 15693: inventory
static const char SP_CMD_I15_XFER[] SP_PROGMEM = "i15xfer";  // ISO 15693: raw request
static const char SP_CMD_SELFTEST[] SP_PROGMEM = "selftest"; // reader chip self-test

// --- Statuswerte (Reader -> App) ------------------------------------------
static const char SP_ST_READY[] SP_PROGMEM    = "ready";     // nach Boot
static const char SP_ST_OK[] SP_PROGMEM       = "ok";        // Kommando erfolgreich
static const char SP_ST_ERROR[] SP_PROGMEM    = "error";     // Kommando fehlgeschlagen (+ SP_KEY_ERROR)
static const char SP_ST_SCAN[] SP_PROGMEM     = "scan";      // Sektor-Diagnose
static const char SP_ST_BAMBU_KDF[] SP_PROGMEM = "bambukdf"; // abgeleitete Bambu-Keys (Test)
static const char SP_ST_BAMBU[] SP_PROGMEM    = "bambu";     // Bambu-Rohdump (64 Bloecke)
static const char SP_ST_NTAG[] SP_PROGMEM     = "ntag";      // NTAG-Inhalt und Konfiguration
static const char SP_ST_EVENT[] SP_PROGMEM    = "event";     // protocol 3: unsolicited, after subscribe

// --- Error codes (SP_KEY_CODE, protocol 3) --------------------------------
static const char SP_ERR_INVALID_JSON[] SP_PROGMEM     = "invalid_json";
static const char SP_ERR_LINE_TOO_LONG[] SP_PROGMEM    = "line_too_long";
static const char SP_ERR_UNKNOWN_COMMAND[] SP_PROGMEM  = "unknown_command";
static const char SP_ERR_INVALID_ARGUMENT[] SP_PROGMEM = "invalid_argument";
static const char SP_ERR_MISSING_ARGUMENT[] SP_PROGMEM = "missing_argument";
static const char SP_ERR_NOT_SUPPORTED[] SP_PROGMEM    = "not_supported";
static const char SP_ERR_NO_TAG[] SP_PROGMEM           = "no_tag";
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
static const char SP_ERR_NO_READER[] SP_PROGMEM        = "no_reader"; // protocol 10: no reader chip answers

// --- Event names (SP_KEY_EVENT, protocol 3) -------------------------------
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

// --- Raw frame abilities (protocol 4) ----------
static const char SP_RAW_BITS[] SP_PROGMEM  = "bits";  // last byte may have 1-7 bits
static const char SP_RAW_NOCRC[] SP_PROGMEM = "nocrc"; // frames without CRC_A

// --- Magic card features (SP_KEY_MAGIC, protocol 4) -----------------------
static const char SP_MAGIC_GEN1A[] SP_PROGMEM   = "gen1a";   // 40/43 backdoor, full access
static const char SP_MAGIC_GEN1B[] SP_PROGMEM   = "gen1b";   // 40 backdoor without 43
static const char SP_MAGIC_USCUID[] SP_PROGMEM  = "uscuid";  // config readable after backdoor
static const char SP_MAGIC_GDM[] SP_PROGMEM     = "gdm";     // magic auth command 80
static const char SP_MAGIC_GEN2[] SP_PROGMEM    = "gen2";    // block 0 direct write (CUID)
static const char SP_MAGIC_FUID[] SP_PROGMEM    = "fuid";    // write-once UID, not written yet
static const char SP_MAGIC_GEN3[] SP_PROGMEM    = "gen3";    // block 0 readable without auth
static const char SP_MAGIC_GEN4GTU[] SP_PROGMEM = "gen4gtu"; // CF commands, default password
static const char SP_MAGIC_NTAG21X[] SP_PROGMEM = "ntag21x"; // magic NTAG21x (page F0)

// --- Bulk data encodings (SP_KEY_ENC) -------------------------------------
static const char SP_ENC_HEX[] SP_PROGMEM = "hex"; // default, always supported
static const char SP_ENC_B64[] SP_PROGMEM = "b64"; // RFC 4648 base64, optional
