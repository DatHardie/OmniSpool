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

#define SP_PROTOCOL_VERSION 9

// --- JSON-Schluessel (beide Richtungen) -----------------------------------
static const char *const SP_KEY_CMD    = "cmd";     // App -> Reader: gewuenschtes Kommando
static const char *const SP_KEY_STATUS = "status";  // Reader -> App: Antworttyp
static const char *const SP_KEY_ERROR  = "message"; // Fehlertext (bei status=error)
static const char *const SP_KEY_UID    = "uid";     // Tag-UID als Hex-String
static const char *const SP_KEY_TYPE   = "type";    // Kartentyp (z. B. "MIFARE_1K", "NTAG215")
static const char *const SP_KEY_FW     = "fw";      // Firmware-Version (int)
static const char *const SP_KEY_PROTO  = "proto";   // Protokollversion (int)
static const char *const SP_KEY_DEVICE = "device";  // Plattform-Kennung (z. B. "OmniSpool-ESP8266")
static const char *const SP_KEY_DATA   = "data";    // NTAG: Seiteninhalt als Hex-String
static const char *const SP_KEY_BLOCKS = "blocks";  // 64 Hex-Bloecke (bamburead/bambuwrite)
static const char *const SP_KEY_KEEPUID = "keepuid";// bambuwrite: nur Datenbloecke schreiben
static const char *const SP_KEY_BYTES   = "bytes";   // ntagwrite: Anzahl geschriebener Bytes
static const char *const SP_KEY_KEY     = "key";     // benutzter Schluessel als Hex-String
static const char *const SP_KEY_KEYS    = "keys";    // bambukdf (<=6): Liste; scan (8): hex je Sektor
static const char *const SP_KEY_MODE    = "mode";    // bambuwrite: SP_MODE_CLONE oder SP_MODE_DATA
static const char *const SP_KEY_SECTORS = "sectors"; // scan: Liste der Sektoren
static const char *const SP_KEY_SECTOR  = "s";       // scan: Sektornummer
static const char *const SP_KEY_SLOT    = "slot";    // scan: Schluesseltyp "A", "B", "-"
static const char *const SP_KEY_READ    = "read";    // scan: Sektor lesbar (bool)
static const char *const SP_KEY_WRITE   = "write";   // scan: Sektor beschreibbar (bool)
static const char *const SP_KEY_PAGE    = "page";    // ntagwrite: erste Seite
static const char *const SP_KEY_PAGES   = "pages";   // ntag: Seitenzahl des Tags
static const char *const SP_KEY_PWD     = "pwd";     // NTAG-Passwort, 8 Hex-Zeichen
static const char *const SP_KEY_NEWPWD  = "newpwd";  // ntagprotect: neues Passwort
static const char *const SP_KEY_PACK    = "pack";    // ntagprotect: Bestaetigung, 4 Hex-Zeichen
static const char *const SP_KEY_AUTH0   = "auth0";   // erste geschuetzte Seite (255 = aus)
static const char *const SP_KEY_ACCESS  = "access";  // ntag: ACCESS-Byte (PROT, CFGLCK, ...)
static const char *const SP_KEY_CC     = "cc";      // ntag: Capability Container (Seite 3)
static const char *const SP_KEY_LOCK   = "lock";    // ntag: statische + dynamische Sperrbytes

// Protocol 3: envelope, identification and capabilities
static const char *const SP_KEY_ID      = "id";      // request number, echoed in replies
static const char *const SP_KEY_CODE    = "code";    // machine-readable error code (SP_ERR_*)
static const char *const SP_KEY_MCU     = "mcu";     // microcontroller, e.g. "ESP8266"
static const char *const SP_KEY_CMDS    = "cmds";    // supported command names
static const char *const SP_KEY_READERS = "readers"; // RF front ends, one object each
static const char *const SP_KEY_CHIP    = "chip";    // reader chip, e.g. "MFRC522"
static const char *const SP_KEY_VER     = "ver";     // chip version as hex
static const char *const SP_KEY_RF      = "rf";      // air interfaces (SP_RF_*)
static const char *const SP_KEY_MAXLINE = "maxline"; // longest accepted request line
static const char *const SP_KEY_ENC     = "enc";     // bulk data encodings (SP_ENC_*)
static const char *const SP_KEY_EVENTS  = "events";  // event names (SP_EV_*)
static const char *const SP_KEY_OPTS    = "opts";    // understood optional request keys
static const char *const SP_KEY_QUEUE   = "queue";   // reserved: commands accepted at once
static const char *const SP_KEY_READER  = "reader";  // index into "readers", default 0
static const char *const SP_KEY_TIMEOUT = "timeout"; // tag wait time in ms
static const char *const SP_KEY_EVENT   = "event";   // event name in status "event"
static const char *const SP_KEY_DONE    = "done";    // progress: finished steps
static const char *const SP_KEY_TOTAL   = "total";   // progress: all steps

// Protocol 4: select, mfcread, mfcwrite, raw, field
static const char *const SP_KEY_COUNT   = "count";   // number of pages or blocks
static const char *const SP_KEY_BLOCK   = "block";   // first MIFARE Classic block
static const char *const SP_KEY_KEYB    = "keyb";    // true: authenticate with key B
static const char *const SP_KEY_ATQA    = "atqa";    // ISO 14443-A ATQA as hex
static const char *const SP_KEY_SAK     = "sak";     // ISO 14443-A SAK as hex
static const char *const SP_KEY_GETVER  = "getver";  // NTAG/Ultralight GET_VERSION as hex
static const char *const SP_KEY_ATS     = "ats";     // answer to RATS as hex
static const char *const SP_KEY_MAGIC   = "magic";   // select: magic card features (SP_MAGIC_*)
static const char *const SP_KEY_BITS    = "bits";    // raw: valid bits in last byte
static const char *const SP_KEY_CRC     = "crc";     // raw: append CRC_A to the frame
static const char *const SP_KEY_WUPA    = "wupa";    // raw: wake up and select first
static const char *const SP_KEY_RAW     = "raw";     // readers entry: raw frame abilities
static const char *const SP_KEY_ON      = "on";      // field: RF field on or off

// Protocol 5: mfcwprobe
static const char *const SP_KEY_WRITABLE = "writable"; // mfcwprobe: block accepts WRITE

// Protocol 6: mfcwrite option
static const char *const SP_KEY_BLOCK0 = "block0"; // mfcwrite: allow block 0 alone

// Protocol 9: mfcread/mfcwrite option
static const char *const SP_KEY_ANYTYPE = "anytype"; // skip the MIFARE Classic type check (magic tag with a wrong SAK)

// Reserved keys for planned commands (not implemented)
static const char *const SP_KEY_FLAGS   = "flags";   // ISO 15693 request flags
static const char *const SP_KEY_TAGS    = "tags";    // inventory result list
static const char *const SP_KEY_PRESENT = "present"; // tag event: tag on reader
static const char *const SP_KEY_BUTTON  = "button";  // button event: button index
static const char *const SP_KEY_PRESSED = "pressed"; // button event: pressed or released
static const char *const SP_KEY_NAME    = "name";    // cfgget/cfgset: setting name
static const char *const SP_KEY_VALUE   = "value";   // cfgget/cfgset: setting value
static const char *const SP_KEY_TEXT    = "text";    // log event: diagnostic text

// --- Werte fuer SP_KEY_MODE -----------------------------------------------
static const char *const SP_MODE_CLONE = "clone";  // Vollklon inklusive UID
static const char *const SP_MODE_DATA  = "data";   // nur Datenbloecke geschrieben

// --- Kommandos (App -> Reader) --------------------------------------------
static const char *const SP_CMD_PING      = "ping";
static const char *const SP_CMD_SCAN      = "scan";
static const char *const SP_CMD_BAMBU_KDF  = "bambukdf";
static const char *const SP_CMD_BAMBU_READ = "bamburead";
static const char *const SP_CMD_BAMBU_WRITE= "bambuwrite";
static const char *const SP_CMD_NTAG_READ  = "ntagread";
static const char *const SP_CMD_NTAG_WRITE = "ntagwrite";
static const char *const SP_CMD_NTAG_PROTECT   = "ntagprotect";
static const char *const SP_CMD_NTAG_UNPROTECT = "ntagunprotect";
static const char *const SP_CMD_NTAG_LOCK  = "ntaglock";
static const char *const SP_CMD_SUBSCRIBE  = "subscribe"; // protocol 3: choose events
static const char *const SP_CMD_SELECT   = "select";   // protocol 4: identify tag, magic probes
static const char *const SP_CMD_MFC_READ = "mfcread";  // protocol 4: MIFARE Classic blocks
static const char *const SP_CMD_MFC_WRITE = "mfcwrite"; // protocol 4: MIFARE Classic blocks
static const char *const SP_CMD_RAW      = "raw";      // protocol 4: ISO 14443-A raw frame
static const char *const SP_CMD_FIELD    = "field";    // protocol 4: RF field on or off
static const char *const SP_CMD_MFC_WPROBE = "mfcwprobe"; // protocol 5: WRITE probe, no data

// Reserved commands (planned, not implemented)
static const char *const SP_CMD_CANCEL   = "cancel";   // stop the running command
static const char *const SP_CMD_T2_READ  = "t2read";   // Type 2: read pages
static const char *const SP_CMD_T2_WRITE = "t2write";  // Type 2: write pages
static const char *const SP_CMD_I15_INV  = "i15inv";   // ISO 15693: inventory
static const char *const SP_CMD_I15_XFER = "i15xfer";  // ISO 15693: raw request
static const char *const SP_CMD_SELFTEST = "selftest"; // reader chip self-test
static const char *const SP_CMD_CFG_GET  = "cfgget";   // read device setting
static const char *const SP_CMD_CFG_SET  = "cfgset";   // store device setting

// --- Statuswerte (Reader -> App) ------------------------------------------
static const char *const SP_ST_READY    = "ready";     // nach Boot
static const char *const SP_ST_OK       = "ok";        // Kommando erfolgreich
static const char *const SP_ST_ERROR    = "error";     // Kommando fehlgeschlagen (+ SP_KEY_ERROR)
static const char *const SP_ST_SCAN     = "scan";      // Sektor-Diagnose
static const char *const SP_ST_BAMBU_KDF = "bambukdf"; // abgeleitete Bambu-Keys (Test)
static const char *const SP_ST_BAMBU    = "bambu";     // Bambu-Rohdump (64 Bloecke)
static const char *const SP_ST_NTAG     = "ntag";      // NTAG-Inhalt und Konfiguration
static const char *const SP_ST_EVENT    = "event";     // protocol 3: unsolicited, after subscribe

// --- Error codes (SP_KEY_CODE, protocol 3) --------------------------------
static const char *const SP_ERR_INVALID_JSON     = "invalid_json";
static const char *const SP_ERR_LINE_TOO_LONG    = "line_too_long";
static const char *const SP_ERR_UNKNOWN_COMMAND  = "unknown_command";
static const char *const SP_ERR_INVALID_ARGUMENT = "invalid_argument";
static const char *const SP_ERR_MISSING_ARGUMENT = "missing_argument";
static const char *const SP_ERR_NOT_SUPPORTED    = "not_supported";
static const char *const SP_ERR_NO_TAG           = "no_tag";
static const char *const SP_ERR_WRONG_TAG        = "wrong_tag";
static const char *const SP_ERR_TAG_MISMATCH     = "tag_mismatch";
static const char *const SP_ERR_TAG_LOST         = "tag_lost";
static const char *const SP_ERR_AUTH_FAILED      = "auth_failed";
static const char *const SP_ERR_READ_FAILED      = "read_failed";
static const char *const SP_ERR_WRITE_FAILED     = "write_failed";
static const char *const SP_ERR_VERIFY_FAILED    = "verify_failed";
static const char *const SP_ERR_LOCKED           = "locked";
static const char *const SP_ERR_BUSY             = "busy";
static const char *const SP_ERR_CANCELLED        = "cancelled";
static const char *const SP_ERR_INTERNAL         = "internal";

// --- Event names (SP_KEY_EVENT, protocol 3) -------------------------------
static const char *const SP_EV_PROGRESS = "progress"; // step of the running command
static const char *const SP_EV_TAG      = "tag";      // reserved: tag placed or removed
static const char *const SP_EV_BUTTON   = "button";   // reserved: hardware button
static const char *const SP_EV_LOG      = "log";      // reserved: diagnostic text

// --- Air interfaces (SP_KEY_RF) -------------------------------------------
static const char *const SP_RF_14A    = "14a";    // ISO 14443-A
static const char *const SP_RF_14B    = "14b";    // ISO 14443-B
static const char *const SP_RF_15693  = "15693";  // ISO 15693 (NFC-V)
static const char *const SP_RF_FELICA = "felica"; // FeliCa (NFC-F)
static const char *const SP_RF_LF     = "lf";     // 125 kHz tags

// --- Raw frame abilities (protocol 4) ----------
static const char *const SP_RAW_BITS  = "bits";  // last byte may have 1-7 bits
static const char *const SP_RAW_NOCRC = "nocrc"; // frames without CRC_A

// --- Magic card features (SP_KEY_MAGIC, protocol 4) -----------------------
static const char *const SP_MAGIC_GEN1A   = "gen1a";   // 40/43 backdoor, full access
static const char *const SP_MAGIC_GEN1B   = "gen1b";   // 40 backdoor without 43
static const char *const SP_MAGIC_USCUID  = "uscuid";  // config readable after backdoor
static const char *const SP_MAGIC_GDM     = "gdm";     // magic auth command 80
static const char *const SP_MAGIC_GEN2    = "gen2";    // block 0 direct write (CUID)
static const char *const SP_MAGIC_FUID    = "fuid";    // write-once UID, not written yet
static const char *const SP_MAGIC_GEN3    = "gen3";    // block 0 readable without auth
static const char *const SP_MAGIC_GEN4GTU = "gen4gtu"; // CF commands, default password
static const char *const SP_MAGIC_NTAG21X = "ntag21x"; // magic NTAG21x (page F0)

// --- Bulk data encodings (SP_KEY_ENC) -------------------------------------
static const char *const SP_ENC_HEX = "hex"; // default, always supported
static const char *const SP_ENC_B64 = "b64"; // RFC 4648 base64, optional
