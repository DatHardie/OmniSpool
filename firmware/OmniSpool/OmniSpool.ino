/*
 * OmniSpool – Firmware für ESP8266 (LOLIN D1 mini / WEMOS) + RFID-RC522
 * ESP32 family, RP2040 and RP2350 too; pins in ../../README.md.
 *
 * Arbeitet als serielle Brücke (115200 Baud, JSON-Zeilen) für die Qt-App.
 * Protokoll-Konstanten kommen aus der geteilten Bibliothek OmniSpoolProtocol
 * (siehe ../PROTOCOL.md); weitere Plattformen: ../README.md.
 *
 *   ESP8266      RC522
 *   ------------------
 *   D5  (SCK) -> SCK
 *   D6  (MISO)-> MISO
 *   D7  (MOSI)-> MOSI
 *   D8  (SS)  -> SDA
 *   D3  (RST) -> RST
 *   3V3       -> 3.3V   (NIEMALS an 5V anschließen!)
 *   GND       -> GND
 *
 * Protokoll (Zeilen-JSON, Details in ../PROTOCOL.md):
 *   {"cmd":"ping"}                       -> {"status":"ok","device":...,"fw":12,"proto":4,...}
 *   {"cmd":"subscribe","events":["progress"]} -> progress events (protocol 3)
 *   {"cmd":"select"}                     -> UID, ATQA, SAK, GET_VERSION, ATS, magic probes (protocol 4)
 *   {"cmd":"mfcread"|"mfcwrite",...}     -> MIFARE Classic blocks with a key from the app
 *   {"cmd":"raw",...}, {"cmd":"field",...} -> raw ISO 14443-A frames, RF field
 *   {"cmd":"scan"}                       -> je Sektor Lesen/Schreiben pruefen
 *   {"cmd":"ntagread"}                   -> NTAG213/215/216 lesen (Inhalt + Konfiguration)
 *   {"cmd":"ntagwrite","page":4,"data":"hex"} -> NTAG-Seiten schreiben und pruefen
 *   {"cmd":"ntagprotect"|"ntagunprotect"|"ntaglock",...} -> Passwortschutz, Sperre
 *   {"cmd":"bambukdf","uid":"hex"}       -> Bambu-Keys aus UID ableiten (Test, ohne Tag)
 *   {"cmd":"bamburead"}                  -> Original-Bambu-Tag komplett lesen (64 Bloecke)
 *   {"cmd":"bambuwrite","blocks":"<2048 Hex-Zeichen>","keepuid":bool}
 *        keepuid=false: kompletter Klon auf blankes Magic-CUID-Tag (UID wird mitgeschrieben)
 *        keepuid=true : nur Datenbloecke; scheitert an Bambu-Zugriffsbits
 *
 * Bambu-Hintergrund (github.com/Bambu-Research-Group/RFID-Tag-Guide):
 *   Die Schluessel der Bambu-Tags (FM11RF08S) lassen sich per HKDF-SHA256
 *   aus der UID ableiten (KDF oeffentlich). Original-Tags sind deshalb mit
 *   dem RC522 lesbar, Datenbloecke aber nicht beschreibbar. Ein vollstaendiger
 *   Klon inkl. UID benoetigt eine Magic-CUID-Karte (Gen 2), da die UID
 *   originaler Tags nicht aenderbar ist und der Drucker die Schluessel
 *   aus der UID ableitet.
 *
 * Benötigte Arduino-Bibliotheken (Bibliotheksverwalter):
 *   - MFRC522 (GithubCommunity)
 *   - ArduinoJson (Benoit Blanchon)
 */

#include <Arduino.h>
#include <SPI.h>
#include <MFRC522.h>
#include <ArduinoJson.h>
#include <OmniSpoolProtocol.h>

#if defined(ESP8266)
#define SS_PIN  D8   // GPIO15
#define RST_PIN D3   // GPIO0
#define UART_PORT Serial
#elif defined(ARDUINO_ARCH_ESP32)
#define SS_PIN  SS   // core default per chip
#if defined(CONFIG_IDF_TARGET_ESP32C3) || defined(CONFIG_IDF_TARGET_ESP32C6)
#define RST_PIN 3    // GPIO4 is SCK or strapping there
#else
#define RST_PIN 4
#endif
#define UART_PORT Serial0
#if ARDUINO_USB_MODE
#define USB_PORT HWCDCSerial // USB-Serial/JTAG next to UART0
#if !ARDUINO_USB_CDC_ON_BOOT
HWCDC HWCDCSerial;           // core defines it only with CDC on boot
#endif
#endif
#elif defined(ARDUINO_ARCH_RP2040)
#define SS_PIN  PIN_SPI0_SS // GP17, core default
#define RST_PIN 20
#define UART_PORT Serial    // USB CDC
#else
#error "Unsupported platform"
#endif

MFRC522 mfrc522(SS_PIN, RST_PIN);

static const uint32_t CARD_TIMEOUT_MS = 10000;
static const int FW_VERSION = 16;
static const size_t MAX_LINE = 8192; // announced as "maxline"
// Before all functions: Arduino inserts prototypes there
enum LineResult { LINE_NONE, LINE_OK, LINE_TOO_LONG };
// mfcread/mfcwrite arguments
struct MfcRequest {
  MFRC522::MIFARE_Key key;
  bool keyB;
  int block;
  int count;
};

// Protocol 3: commands listed in "cmds"
static const char *const SUPPORTED_CMDS[] = {
  SP_CMD_PING, SP_CMD_SUBSCRIBE, SP_CMD_SCAN, SP_CMD_BAMBU_KDF,
  SP_CMD_BAMBU_READ, SP_CMD_BAMBU_WRITE, SP_CMD_NTAG_READ, SP_CMD_NTAG_WRITE,
  SP_CMD_NTAG_PROTECT, SP_CMD_NTAG_UNPROTECT, SP_CMD_NTAG_LOCK,
  SP_CMD_SELECT, SP_CMD_MFC_READ, SP_CMD_MFC_WRITE, SP_CMD_RAW, SP_CMD_FIELD,
  SP_CMD_MFC_WPROBE
};

// Protocol 4: raw frame wait times
static const uint32_t RAW_DEFAULT_MS = 100;
static const uint32_t RAW_MAX_MS = 1600;   // 16-bit timer at 25 us
static const uint32_t PROBE_MS = 30;
static const byte MFC_MAX_BLOCKS = 64;     // per mfcread/mfcwrite

// Context of the request being handled
static bool g_inRequest = false;
static int32_t g_reqId = 0;          // 0: request had no id
static char g_reqCmd[16] = "";
static uint32_t g_cardTimeoutMs = CARD_TIMEOUT_MS;
static bool g_progressOn = false;    // set by "subscribe"

// NTAG213/215/216 (NXP-Datenblatt Rev. 3.2)
struct NtagModel {
  const char *name;
  byte storage;     // GET_VERSION Byte 6
  byte lastUser;    // letzte Nutzerseite
  byte dynLock;     // Seite der dynamischen Sperrbytes
  byte cfg0;        // CFG0, danach CFG1, PWD, PACK
  byte dynBits[3];  // Sperrwerte, RFUI-Bits bleiben 0
};

static const NtagModel NTAG_MODELS[3] = {
  { "NTAG213", 0x0F, 0x27, 0x28, 0x29, { 0xFF, 0x0F, 0x3F } },
  { "NTAG215", 0x11, 0x81, 0x82, 0x83, { 0xFF, 0x00, 0x0F } },
  { "NTAG216", 0x13, 0xE1, 0xE2, 0xE3, { 0xFF, 0x3F, 0x7F } },
};

static const byte NTAG_GET_VERSION = 0x60;
static const byte NTAG_PWD_AUTH = 0x1B;
static const byte NTAG_ACCESS_PROT = 0x80;
static const byte NTAG_ACCESS_CFGLCK = 0x40;
static const int NTAG_MAX_BYTES = 892; // CC + 888 Nutzerbytes

// ---------------------------------------------------------------
// Schluessel-Woerterbuch fuer MIFARE-Classic-Tags
// ---------------------------------------------------------------
static const byte KEY_COUNT = 46;
static const byte KEYS[KEY_COUNT][6] PROGMEM = {
  {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF}, // MIFARE Transport-Standard
  {0xA0,0xA1,0xA2,0xA3,0xA4,0xA5}, // MAD
  {0xD3,0xF7,0xD3,0xF7,0xD3,0xF7}, // NXP / NTAG-Style
  {0x00,0x00,0x00,0x00,0x00,0x00},
  {0xB0,0xB1,0xB2,0xB3,0xB4,0xB5},
  {0x4D,0x3A,0x99,0xC3,0x51,0xDD},
  {0x1A,0x98,0x2C,0x7E,0x45,0x9A},
  {0xAA,0xBB,0xCC,0xDD,0xEE,0xFF},
  {0x71,0x4C,0x5C,0x88,0x6E,0x09},
  {0x58,0x7E,0xE5,0xF9,0x35,0x0F},
  {0xA0,0x47,0x8C,0xC3,0x90,0x91},
  {0x53,0x3C,0xB6,0xC7,0x23,0xF0},
  {0x8F,0xD0,0xA4,0xF2,0x56,0x58},
  {0xB5,0xFF,0x67,0xCB,0xA9,0x50},
  {0x0F,0x12,0x91,0x8A,0xC5,0x73},
  {0x5C,0x59,0x88,0x40,0x8A,0xA2},
  {0x71,0xFE,0x08,0x9B,0xA5,0x2C},
  {0xB7,0xBF,0x0B,0x17,0xE3,0x1F},
  {0x13,0xED,0x2C,0x65,0x1C,0x93},
  {0x89,0xF5,0x8F,0x59,0xC5,0x44},
  {0xF8,0x8A,0x82,0xE3,0xD2,0x43},
  {0x1F,0xE8,0xA6,0xE4,0xB4,0x89},
  {0x96,0xA3,0x01,0xBC,0x7F,0x71},
  {0x50,0x43,0x55,0xF4,0x4A,0x9C},
  {0xD9,0x8E,0xF5,0x8E,0x22,0x18},
  {0xC9,0x9A,0x97,0xCA,0xBF,0xE1},
  {0xF4,0xEA,0x6B,0x7D,0x7A,0xB7},
  {0x42,0x7D,0x78,0xD1,0xEF,0xC0},
  {0x91,0x95,0x56,0xC8,0x1E,0x67},
  {0x4A,0xC8,0xD9,0x7A,0x05,0xBE},
  {0x6B,0x0E,0xBD,0xE2,0x86,0x37},
  {0xC4,0xE4,0x2D,0x9C,0x9B,0x3F},
  {0x0E,0x34,0x5C,0x1C,0x2C,0x63},
  {0xA9,0x75,0x72,0x86,0x90,0x66},
  {0x71,0xA3,0xD6,0x8E,0x55,0x83},
  {0x47,0x6B,0x05,0x24,0x8C,0x77},
  {0x39,0xF9,0xFD,0x9C,0xA8,0x06},
  {0x4D,0x9E,0x4D,0xD1,0xFE,0x63},
  {0x64,0x71,0x3C,0x13,0x29,0xAD},
  {0x2C,0x90,0xAA,0xCC,0xC7,0x22},
  {0x74,0xC0,0xC0,0xD7,0xA7,0xA1},
  {0x98,0x92,0x98,0x92,0x54,0xE1},
  {0x01,0x02,0x03,0x04,0x05,0x06},
  {0x12,0x34,0x56,0x78,0x9A,0xBC},
  {0xFC,0x00,0x01,0x87,0x78,0xF7},
  {0x65,0x68,0x70,0x69,0x63,0x75},
};

static MFRC522::MIFARE_Key g_foundKey;
static bool g_foundKeyIsB = false;
static byte g_authedSector = 0xFF;

// ---------------------------------------------------------------
// Bambu-KDF: HKDF-SHA256(salt=Master, IKM=UID, info="RFID-A\0", 16x6 Bytes)
// Nach Bambu-Research-Group/RFID-Tag-Guide (deriveKeys.py)
// ---------------------------------------------------------------
static const uint8_t BAMBU_MASTER[16] = {
  0x9a,0x75,0x9c,0xf2,0xc4,0xf7,0xca,0xff,0x22,0x2c,0xb9,0x76,0x9b,0x41,0xbc,0x96
};
static const char BAMBU_INFO[8] = { 'R', 'F', 'I', 'D', '-', 'A', '\0', 0 };
static const size_t BAMBU_INFO_LEN = 7;

// ---------------------------------------------------------------
// SHA-256 (FIPS 180-4) – fuer die Bambu-KDF noetig
// ---------------------------------------------------------------
struct Sha256Ctx {
  uint32_t h[8];
  uint64_t totalLen;
  uint8_t buf[64];
  size_t bufLen;
};

static const uint32_t K256[64] PROGMEM = {
  0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
  0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
  0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
  0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
  0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
  0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
  0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
  0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2
};

static uint32_t ror32(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

static void sha256Init(Sha256Ctx &c) {
  c.h[0] = 0x6a09e667; c.h[1] = 0xbb67ae85; c.h[2] = 0x3c6ef372; c.h[3] = 0xa54ff53a;
  c.h[4] = 0x510e527f; c.h[5] = 0x9b05688c; c.h[6] = 0x1f83d9ab; c.h[7] = 0x5be0cd19;
  c.totalLen = 0; c.bufLen = 0;
}

static void sha256Block(Sha256Ctx &c, const uint8_t *p) {
  uint32_t w[64];
  for (int i = 0; i < 16; i++)
    w[i] = ((uint32_t)p[4*i] << 24) | ((uint32_t)p[4*i+1] << 16) | ((uint32_t)p[4*i+2] << 8) | p[4*i+3];
  for (int i = 16; i < 64; i++) {
    uint32_t s0 = ror32(w[i-15], 7) ^ ror32(w[i-15], 18) ^ (w[i-15] >> 3);
    uint32_t s1 = ror32(w[i-2], 17) ^ ror32(w[i-2], 19) ^ (w[i-2] >> 10);
    w[i] = w[i-16] + s0 + w[i-7] + s1;
  }
  uint32_t a = c.h[0], b = c.h[1], cc = c.h[2], dd = c.h[3];
  uint32_t ee = c.h[4], ff = c.h[5], gg = c.h[6], hh = c.h[7];
  for (int i = 0; i < 64; i++) {
    uint32_t S1 = ror32(ee, 6) ^ ror32(ee, 11) ^ ror32(ee, 25);
    uint32_t ch = (ee & ff) ^ (~ee & gg);
    uint32_t t1 = hh + S1 + ch + pgm_read_dword(&K256[i]) + w[i];
    uint32_t S0 = ror32(a, 2) ^ ror32(a, 13) ^ ror32(a, 22);
    uint32_t maj = (a & b) ^ (a & cc) ^ (b & cc);
    uint32_t t2 = S0 + maj;
    hh = gg; gg = ff; ff = ee; ee = dd + t1;
    dd = cc; cc = b; b = a; a = t1 + t2;
  }
  c.h[0] += a; c.h[1] += b; c.h[2] += cc; c.h[3] += dd;
  c.h[4] += ee; c.h[5] += ff; c.h[6] += gg; c.h[7] += hh;
}

static void sha256Update(Sha256Ctx &c, const uint8_t *data, size_t len) {
  c.totalLen += len;
  while (len > 0) {
    size_t n = 64 - c.bufLen;
    if (n > len) n = len;
    memcpy(c.buf + c.bufLen, data, n);
    c.bufLen += n; data += n; len -= n;
    if (c.bufLen == 64) { sha256Block(c, c.buf); c.bufLen = 0; }
  }
}

static void sha256Final(Sha256Ctx &c, uint8_t out[32]) {
  uint64_t bits = c.totalLen * 8;
  uint8_t pad = 0x80;
  sha256Update(c, &pad, 1);
  uint8_t zero = 0x00;
  while (c.bufLen != 56) sha256Update(c, &zero, 1);
  uint8_t lenBytes[8];
  for (int i = 0; i < 8; i++) lenBytes[i] = (uint8_t)(bits >> (56 - 8 * i));
  sha256Update(c, lenBytes, 8);
  for (int i = 0; i < 8; i++) {
    out[4*i]   = (uint8_t)(c.h[i] >> 24);
    out[4*i+1] = (uint8_t)(c.h[i] >> 16);
    out[4*i+2] = (uint8_t)(c.h[i] >> 8);
    out[4*i+3] = (uint8_t)(c.h[i]);
  }
}

// WARNUNG: sha256Update veraendert bufLen/totalLen - Final nutzt padding,
// deshalb totalLen VOR Padding sichern (oben geschehen via lokale Kopie bits).
static void hmacSha256(const uint8_t *key, size_t keyLen,
                       const uint8_t *data, size_t dataLen, uint8_t out[32]) {
  uint8_t k[64];
  memset(k, 0, sizeof(k));
  if (keyLen > 64) {
    Sha256Ctx c; sha256Init(c);
    sha256Update(c, key, keyLen);
    sha256Final(c, k);
  } else {
    memcpy(k, key, keyLen);
  }
  uint8_t ipad[64], opad[64];
  for (int i = 0; i < 64; i++) { ipad[i] = k[i] ^ 0x36; opad[i] = k[i] ^ 0x5c; }

  uint8_t inner[32];
  Sha256Ctx c;
  sha256Init(c); sha256Update(c, ipad, 64); sha256Update(c, data, dataLen); sha256Final(c, inner);
  sha256Init(c); sha256Update(c, opad, 64); sha256Update(c, inner, 32); sha256Final(c, out);
}

// HKDF-Extract+Expand (RFC 5869), Ausgabe maximal 96 Bytes (16 Schluessel)
static void deriveBambuKeys(const uint8_t *uid, size_t uidLen, byte keys[16][6]) {
  uint8_t prk[32];
  hmacSha256(BAMBU_MASTER, 16, uid, uidLen, prk);

  uint8_t t[32];
  size_t tLen = 0;
  uint8_t out[96];
  size_t pos = 0;
  uint8_t counter = 1;
  while (pos < sizeof(out)) {
    uint8_t msg[32 + 8 + 1];
    memcpy(msg, t, tLen);
    memcpy(msg + tLen, BAMBU_INFO, BAMBU_INFO_LEN);
    msg[tLen + BAMBU_INFO_LEN] = counter++;
    hmacSha256(prk, 32, msg, tLen + BAMBU_INFO_LEN + 1, t);
    tLen = 32;
    size_t n = sizeof(out) - pos;
    if (n > 32) n = 32;
    memcpy(out + pos, t, n);
    pos += n;
  }
  for (int i = 0; i < 16; i++)
    for (int j = 0; j < 6; j++)
      keys[i][j] = out[i * 6 + j];
}

// ---------------------------------------------------------------------------
// Serielle Zeile lesen
// ---------------------------------------------------------------------------
// Input state per serial port
struct SerialIn {
  Stream *port;
  String buf;
  bool overflow; // drop input until next newline
};
static SerialIn g_inputs[] = {
  {&UART_PORT, String(), false},
#ifdef USB_PORT
  {&USB_PORT, String(), false},
#endif
};
static Stream *g_out = &UART_PORT; // reply to the requesting port

static LineResult readLine(String &out) {
  for (SerialIn &in : g_inputs) {
    while (in.port->available() > 0) {
      char c = (char)in.port->read();
      if (c == '\n') {
        g_out = in.port;
        if (in.overflow) { in.overflow = false; in.buf = ""; return LINE_TOO_LONG; }
        out = in.buf;
        in.buf = "";
        out.trim();
        if (out.length() > 0) return LINE_OK;
        continue;
      }
      if (in.overflow) continue;
      if (c != '\r') in.buf += c;
      if (in.buf.length() > MAX_LINE) { in.buf = ""; in.overflow = true; }
    }
  }
  return LINE_NONE;
}

// ---------------------------------------------------------------------------
// Hilfsfunktionen
// ---------------------------------------------------------------------------
static int hexVal(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

static String uidToHex() {
  String s;
  for (byte i = 0; i < mfrc522.uid.size; i++) {
    if (mfrc522.uid.uidByte[i] < 0x10) s += '0';
    s += String(mfrc522.uid.uidByte[i], HEX);
  }
  s.toUpperCase();
  return s;
}

static String keyToHex(const MFRC522::MIFARE_Key &k) {
  String s;
  for (byte i = 0; i < 6; i++) {
    if (k.keyByte[i] < 0x10) s += '0';
    s += String(k.keyByte[i], HEX);
  }
  s.toUpperCase();
  return s;
}

static String foundKeyToHex() { return keyToHex(g_foundKey); }

static const char *tagTypeName() {
  MFRC522::PICC_Type t = mfrc522.PICC_GetType(mfrc522.uid.sak);
  switch (t) {
    case MFRC522::PICC_TYPE_MIFARE_MINI: return "MIFARE_MINI";
    case MFRC522::PICC_TYPE_MIFARE_1K:   return "MIFARE_1K";
    case MFRC522::PICC_TYPE_MIFARE_4K:   return "MIFARE_4K";
    case MFRC522::PICC_TYPE_MIFARE_UL:   return "ULTRALIGHT_NTAG";
    default: return "UNKNOWN";
  }
}

static bool isMifareClassic() {
  MFRC522::PICC_Type t = mfrc522.PICC_GetType(mfrc522.uid.sak);
  return t == MFRC522::PICC_TYPE_MIFARE_MINI ||
         t == MFRC522::PICC_TYPE_MIFARE_1K ||
         t == MFRC522::PICC_TYPE_MIFARE_4K;
}

static bool fieldIsOn() {
  return (mfrc522.PCD_ReadRegister(MFRC522::TxControlReg) & 0x03) == 0x03;
}

// Tags need a few ms to power up
static void fieldOn() {
  if (fieldIsOn()) return;
  mfrc522.PCD_AntennaOn();
  delay(10);
}

static void fieldReset() {
  mfrc522.PCD_AntennaOff();
  delay(10);
  mfrc522.PCD_AntennaOn();
  delay(10);
}

static bool waitForCard(unsigned long timeoutMs) {
  fieldOn();
  unsigned long start = millis();
  while (millis() - start < timeoutMs) {
    // WUPA weckt auch angehaltene Karten (HaltA)
    mfrc522.PCD_WriteRegister(MFRC522::TxModeReg, 0x00);
    mfrc522.PCD_WriteRegister(MFRC522::RxModeReg, 0x00);
    mfrc522.PCD_WriteRegister(MFRC522::ModWidthReg, 0x26);
    byte atqa[2]; byte atqaSize = sizeof(atqa);
    MFRC522::StatusCode st = mfrc522.PICC_WakeupA(atqa, &atqaSize);
    if ((st == MFRC522::STATUS_OK || st == MFRC522::STATUS_COLLISION) && mfrc522.PICC_ReadCardSerial())
      return true;
    delay(30);
  }
  return false;
}

static byte sectorCount() {
  MFRC522::PICC_Type t = mfrc522.PICC_GetType(mfrc522.uid.sak);
  return (t == MFRC522::PICC_TYPE_MIFARE_1K) ? 16 : (t == MFRC522::PICC_TYPE_MIFARE_4K) ? 40 : 20;
}

static byte sectorOf(byte blockAddr) {
  return (blockAddr < 128) ? (blockAddr / 4) : (32 + (blockAddr - 128) / 16);
}

static void sendJson(JsonDocument &doc) {
  // Replies and events echo the request
  if (g_inRequest) {
    if (g_reqCmd[0] != '\0') doc[SP_KEY_CMD] = (const char *)g_reqCmd;
    if (g_reqId > 0) doc[SP_KEY_ID] = g_reqId;
  }
  String out;
  serializeJson(doc, out);
  g_out->println(out);
}

static void sendError(const char *code, const char *msg, bool withTag = false) {
  JsonDocument doc;
  doc[SP_KEY_STATUS] = SP_ST_ERROR;
  doc[SP_KEY_CODE] = code;
  doc[SP_KEY_ERROR] = msg;
  if (withTag) {
    doc[SP_KEY_UID] = uidToHex();
    doc[SP_KEY_TYPE] = tagTypeName();
  }
  sendJson(doc);
}

static void sendError(const char *code, const String &msg, bool withTag = false) {
  sendError(code, msg.c_str(), withTag);
}

static void sendProgress(int done, int total) {
  if (!g_progressOn) return;
  JsonDocument doc;
  doc[SP_KEY_STATUS] = SP_ST_EVENT;
  doc[SP_KEY_EVENT] = SP_EV_PROGRESS;
  doc[SP_KEY_DONE] = done;
  doc[SP_KEY_TOTAL] = total;
  sendJson(doc);
}

static String bytesToHex(const byte *data, size_t len);

// Chip name, e.g. "ESP32-S3"
static String mcuName() {
#if defined(ESP8266)
  return "ESP8266";
#elif defined(PICO_RP2350)
  return "RP2350";
#elif defined(ARDUINO_ARCH_RP2040)
  return "RP2040";
#else
  String s = CONFIG_IDF_TARGET;
  s.toUpperCase();
  if (s.length() > 5) s = s.substring(0, 5) + "-" + s.substring(5);
  return s;
#endif
}

// Fields of "ready" and the ping reply
static void addIdentity(JsonDocument &doc) {
  doc[SP_KEY_DEVICE] = "OmniSpool-" + mcuName();
  doc[SP_KEY_FW] = FW_VERSION;
  doc[SP_KEY_PROTO] = SP_PROTOCOL_VERSION;
  doc[SP_KEY_MCU] = mcuName();
  JsonArray cmds = doc[SP_KEY_CMDS].to<JsonArray>();
  for (const char *c : SUPPORTED_CMDS) cmds.add(c);
  JsonObject reader = doc[SP_KEY_READERS].to<JsonArray>().add<JsonObject>();
  reader[SP_KEY_CHIP] = "MFRC522";
  byte ver = mfrc522.PCD_ReadRegister(MFRC522::VersionReg);
  reader[SP_KEY_VER] = bytesToHex(&ver, 1);
  reader[SP_KEY_RF].to<JsonArray>().add(SP_RF_14A);
  JsonArray raw = reader[SP_KEY_RAW].to<JsonArray>();
  raw.add(SP_RAW_BITS);
  raw.add(SP_RAW_NOCRC);
  doc[SP_KEY_MAXLINE] = MAX_LINE;
  doc[SP_KEY_ENC].to<JsonArray>().add(SP_ENC_HEX);
  doc[SP_KEY_EVENTS].to<JsonArray>().add(SP_EV_PROGRESS);
  JsonArray opts = doc[SP_KEY_OPTS].to<JsonArray>();
  opts.add(SP_KEY_READER);
  opts.add(SP_KEY_TIMEOUT);
}

// ---------------------------------------------------------------------------
// Authentifizierung
// ---------------------------------------------------------------------------
static bool authWithKey(byte blockAddr, const MFRC522::MIFARE_Key &k, bool useKeyB = false) {
  MFRC522::MIFARE_Key keyCopy;
  memcpy(keyCopy.keyByte, k.keyByte, 6);
  MFRC522::StatusCode st = mfrc522.PCD_Authenticate(
      useKeyB ? MFRC522::PICC_CMD_MF_AUTH_KEY_B : MFRC522::PICC_CMD_MF_AUTH_KEY_A,
      blockAddr, &keyCopy, &(mfrc522.uid));
  if (st != MFRC522::STATUS_OK) { mfrc522.PCD_StopCrypto1(); return false; }
  g_foundKey = keyCopy;
  g_foundKeyIsB = useKeyB;
  g_authedSector = sectorOf(blockAddr);
  return true;
}

// Probefür alle Woerterbuch-Keys einen Authentifizierungsversuch am Block.
static bool tryKeys(byte blockAddr) {
  for (byte i = 0; i < KEY_COUNT; i++) {
    MFRC522::MIFARE_Key k;
    for (byte j = 0; j < 6; j++) k.keyByte[j] = pgm_read_byte(&KEYS[i][j]);

    if (mfrc522.PCD_Authenticate(MFRC522::PICC_CMD_MF_AUTH_KEY_A, blockAddr, &k, &(mfrc522.uid)) == MFRC522::STATUS_OK) {
      g_foundKey = k; g_foundKeyIsB = false;
      g_authedSector = sectorOf(blockAddr);
      return true;
    }
    mfrc522.PCD_StopCrypto1();

    if (mfrc522.PCD_Authenticate(MFRC522::PICC_CMD_MF_AUTH_KEY_B, blockAddr, &k, &(mfrc522.uid)) == MFRC522::STATUS_OK) {
      g_foundKey = k; g_foundKeyIsB = true;
      g_authedSector = sectorOf(blockAddr);
      return true;
    }
    mfrc522.PCD_StopCrypto1();
  }
  return false;
}

// Karte halt + wakeup + neu selektieren - noetig bei vielen Karten-Klonen,
// bevor ein NEUER Sektor authentifiziert werden kann.
static bool reselectCard() {
  mfrc522.PICC_HaltA();
  mfrc522.PCD_StopCrypto1();
  g_authedSector = 0xFF;
  byte atqa[2]; byte atqaSize = sizeof(atqa);
  if (mfrc522.PICC_WakeupA(atqa, &atqaSize) != MFRC522::STATUS_OK) return false;
  return mfrc522.PICC_ReadCardSerial();
}

// Sektor-Auth fuer Klon: Neu-Anwahl nach jedem Fehlversuch
static bool authClone(byte block, const MFRC522::MIFARE_Key &derived) {
  if (authWithKey(block, derived)) return true;
  MFRC522::MIFARE_Key transport;
  for (byte i = 0; i < 6; i++) transport.keyByte[i] = 0xFF;
  if (reselectCard() && authWithKey(block, transport)) return true;
  if (reselectCard() && authWithKey(block, derived)) return true;
  if (reselectCard() && tryKeys(block)) return true;
  return false;
}

static bool authBlock(byte blockAddr) {
  byte sector = sectorOf(blockAddr);
  if (g_authedSector == sector) return true;

  if (tryKeys(blockAddr)) return true;
  if (reselectCard() && tryKeys(blockAddr)) return true;
  return false;
}

static void resetAuth() {
  g_authedSector = 0xFF;
  mfrc522.PCD_StopCrypto1();
}

// ---------------------------------------------------------------------------
// Scan: je Sektor Key, Lesen, Schreiben melden
// ---------------------------------------------------------------------------
static bool probeBlock(byte blockAddr, byte *content, bool *readOk, bool *writeOk) {
  *readOk = false; *writeOk = false;
  for (int attempt = 0; attempt < 2; attempt++) {
    if (!authBlock(blockAddr)) return false;

    byte b[18]; byte bs = sizeof(b);
    if (mfrc522.MIFARE_Read(blockAddr, b, &bs) == MFRC522::STATUS_OK) {
      *readOk = true;
      memcpy(content, b, 16);
      if (mfrc522.MIFARE_Write(blockAddr, b, 16) == MFRC522::STATUS_OK) *writeOk = true;
      resetAuth();
      return true;
    }
    resetAuth();
    if (attempt == 0 && !reselectCard()) return false;
  }
  return false;
}

static void handleScan() {
  if (!waitForCard(g_cardTimeoutMs)) { sendError(SP_ERR_NO_TAG, "No tag detected (timeout)"); return; }
  if (!isMifareClassic()) { sendError(SP_ERR_WRONG_TAG, "Not a MIFARE Classic tag (sector scan)", true); mfrc522.PICC_HaltA(); return; }

  JsonDocument doc;
  doc[SP_KEY_STATUS] = SP_ST_SCAN;
  doc[SP_KEY_UID] = uidToHex();
  doc[SP_KEY_TYPE] = tagTypeName();
  JsonArray arr = doc[SP_KEY_SECTORS].to<JsonArray>();

  for (byte s = 1; s < sectorCount(); s++) {
    byte block = (s < 32) ? (s * 4) : (128 + (s - 32) * 16);
    byte content[16];
    bool readOk = false, writeOk = false;
    bool authOk = probeBlock(block, content, &readOk, &writeOk);
    JsonObject o = arr.add<JsonObject>();
    o[SP_KEY_SECTOR] = s;
    o[SP_KEY_KEY] = authOk ? foundKeyToHex() : String("-");
    o[SP_KEY_SLOT] = authOk ? (g_foundKeyIsB ? "B" : "A") : "-";
    o[SP_KEY_READ] = readOk;
    o[SP_KEY_WRITE] = writeOk;
    sendProgress(s, sectorCount() - 1);
  }

  mfrc522.PICC_HaltA();
  resetAuth();
  sendJson(doc);
}

// ---------------------------------------------------------------------------
// NTAG213/215/216 (NXP-Datenblatt Rev. 3.2)
// ---------------------------------------------------------------------------
static bool parseHex(const char *hex, byte *out, size_t len) {
  if (hex == nullptr || strlen(hex) != len * 2) return false;
  for (size_t i = 0; i < len; i++) {
    int hi = hexVal(hex[2 * i]), lo = hexVal(hex[2 * i + 1]);
    if (hi < 0 || lo < 0) return false;
    out[i] = (byte)((hi << 4) | lo);
  }
  return true;
}

static String bytesToHex(const byte *data, size_t len) {
  static const char digits[] = "0123456789ABCDEF";
  String s;
  s.reserve(len * 2);
  for (size_t i = 0; i < len; i++) {
    s += digits[data[i] >> 4];
    s += digits[data[i] & 0x0F];
  }
  return s;
}

// Befehl mit CRC senden, Antwort ohne CRC liefern
static bool ntagTransceive(const byte *cmd, byte len, byte *resp, byte respLen) {
  byte buf[8];
  memcpy(buf, cmd, len);
  if (mfrc522.PCD_CalculateCRC(buf, len, buf + len) != MFRC522::STATUS_OK) return false;
  byte back[20]; byte backLen = sizeof(back);
  if (mfrc522.PCD_TransceiveData(buf, len + 2, back, &backLen, nullptr, 0, true) != MFRC522::STATUS_OK)
    return false;
  if (backLen != respLen + 2) return false;
  memcpy(resp, back, respLen);
  return true;
}

static const NtagModel *ntagDetect() {
  byte cmd = NTAG_GET_VERSION;
  byte v[8];
  if (!ntagTransceive(&cmd, 1, v, sizeof(v))) return nullptr;
  if ((v[2] & 0x0F) != 0x04) return nullptr; // NTAG, any vendor (AN10833 Table 1)
  for (const NtagModel &m : NTAG_MODELS)
    if (m.storage == v[6]) return &m;
  return nullptr;
}

static bool ntagAuth(const byte pwd[4], byte pack[2]) {
  byte cmd[5] = { NTAG_PWD_AUTH, pwd[0], pwd[1], pwd[2], pwd[3] };
  return ntagTransceive(cmd, sizeof(cmd), pack, 2);
}

// READ liefert immer 4 Seiten
static bool ntagReadPages(byte start, int count, byte *out) {
  for (int i = 0; i < count; i += 4) {
    byte buf[18]; byte size = sizeof(buf);
    if (mfrc522.MIFARE_Read(start + i, buf, &size) != MFRC522::STATUS_OK) return false;
    int n = (count - i < 4) ? (count - i) : 4;
    memcpy(out + i * 4, buf, n * 4);
  }
  return true;
}

static bool ntagWritePage(byte page, const byte *data) {
  byte buf[4];
  memcpy(buf, data, 4);
  return mfrc522.MIFARE_Ultralight_Write(page, buf, 4) == MFRC522::STATUS_OK;
}

static const NtagModel *ntagFail(const char *code, const char *msg, bool withTag = false) {
  sendError(code, msg, withTag);
  mfrc522.PICC_HaltA();
  return nullptr;
}

static void ntagFail(const char *code, const String &msg) { ntagFail(code, msg.c_str()); }

// Gemeinsamer Start: Tag, Modell, UID-Abgleich, Passwort
static const NtagModel *ntagBegin(JsonDocument &req, bool needUid, bool needPwd) {
  const char *pwdHex = req[SP_KEY_PWD] | "";
  const char *uid = req[SP_KEY_UID] | "";
  byte pwd[4];
  bool hasPwd = strlen(pwdHex) > 0;
  if (hasPwd && !parseHex(pwdHex, pwd, 4)) { sendError(SP_ERR_INVALID_ARGUMENT, "Invalid password (expected 8 hex characters)"); return nullptr; }
  if (needPwd && !hasPwd) { sendError(SP_ERR_MISSING_ARGUMENT, "Password required"); return nullptr; }
  if (needUid && strlen(uid) == 0) { sendError(SP_ERR_MISSING_ARGUMENT, "UID required"); return nullptr; }
  if (!waitForCard(g_cardTimeoutMs)) { sendError(SP_ERR_NO_TAG, "No tag detected (timeout)"); return nullptr; }

  const NtagModel *m = nullptr;
  if (mfrc522.PICC_GetType(mfrc522.uid.sak) == MFRC522::PICC_TYPE_MIFARE_UL) m = ntagDetect();
  if (!m) return ntagFail(SP_ERR_WRONG_TAG, "Not an NTAG213/215/216 tag", true);
  if (strlen(uid) > 0 && !uidToHex().equalsIgnoreCase(uid)) return ntagFail(SP_ERR_TAG_MISMATCH, "Another tag is on the reader", true);
  byte pack[2];
  if (hasPwd && !ntagAuth(pwd, pack)) return ntagFail(SP_ERR_AUTH_FAILED, "Password authentication failed");
  return m;
}

static void sendNtagOk(const NtagModel *m) {
  JsonDocument doc;
  doc[SP_KEY_STATUS] = SP_ST_OK;
  doc[SP_KEY_UID] = uidToHex();
  doc[SP_KEY_TYPE] = m->name;
  sendJson(doc);
  mfrc522.PICC_HaltA();
}

static void handleNtagRead(JsonDocument &req) {
  const NtagModel *m = ntagBegin(req, false, false);
  if (!m) return;
  byte head[16];   // Seiten 0-3: UID, statische Sperre, CC
  byte cfg[16];    // dynamische Sperre, CFG0, CFG1, PWD
  static byte user[NTAG_MAX_BYTES];
  int userPages = m->lastUser - 3;
  if (!ntagReadPages(0, 4, head) || !ntagReadPages(4, userPages, user)
      || !ntagReadPages(m->dynLock, 4, cfg)) {
    ntagFail(SP_ERR_READ_FAILED, "Read failed (tag password-protected for reading?)");
    return;
  }
  byte lock[5] = { head[10], head[11], cfg[0], cfg[1], cfg[2] };

  JsonDocument doc;
  doc[SP_KEY_STATUS] = SP_ST_NTAG;
  doc[SP_KEY_UID] = uidToHex();
  doc[SP_KEY_TYPE] = m->name;
  doc[SP_KEY_PAGES] = m->cfg0 + 4;
  doc[SP_KEY_CC] = bytesToHex(head + 12, 4);
  doc[SP_KEY_LOCK] = bytesToHex(lock, sizeof(lock));
  doc[SP_KEY_AUTH0] = cfg[7];
  doc[SP_KEY_ACCESS] = cfg[8];
  doc[SP_KEY_DATA] = bytesToHex(user, userPages * 4);
  sendJson(doc);
  mfrc522.PICC_HaltA();
}

// Schreibt ab Seite 3 (CC) bis zur letzten Nutzerseite, prueft danach
static void handleNtagWrite(JsonDocument &req) {
  const char *hex = req[SP_KEY_DATA] | "";
  int page = req[SP_KEY_PAGE] | -1;
  size_t len = strlen(hex) / 2;
  static byte data[NTAG_MAX_BYTES];
  if (len == 0 || len % 4 != 0 || len > sizeof(data) || !parseHex(hex, data, len)) {
    sendError(SP_ERR_INVALID_ARGUMENT, "Invalid data (hex, multiple of 4 bytes)");
    return;
  }
  const NtagModel *m = ntagBegin(req, false, false);
  if (!m) return;
  int pages = len / 4;
  if (page < 3 || page + pages - 1 > m->lastUser) {
    ntagFail(SP_ERR_INVALID_ARGUMENT, String("Page range outside the user memory of the ") + m->name);
    return;
  }
  for (int i = 0; i < pages; i++) {
    if (!ntagWritePage(page + i, data + i * 4)) {
      ntagFail(SP_ERR_WRITE_FAILED, String("Write failed at page ") + (page + i) + " (write-protected or locked?)");
      return;
    }
  }
  for (int i = 0; i < pages; i += 4) {
    byte back[16];
    int n = (pages - i < 4) ? (pages - i) : 4;
    if (!ntagReadPages(page + i, n, back)) { ntagFail(SP_ERR_READ_FAILED, "Read-back failed"); return; }
    for (int j = 0; j < n * 4; j++) {
      byte want = data[i * 4 + j];
      // CC-Bits werden verodert (OTP)
      bool ok = (page + i + j / 4 == 3) ? ((back[j] & want) == want) : (back[j] == want);
      if (!ok) { ntagFail(SP_ERR_VERIFY_FAILED, String("Verification failed at page ") + (page + i + j / 4)); return; }
    }
  }
  JsonDocument doc;
  doc[SP_KEY_STATUS] = SP_ST_OK;
  doc[SP_KEY_UID] = uidToHex();
  doc[SP_KEY_TYPE] = m->name;
  doc[SP_KEY_BYTES] = (int)len;
  sendJson(doc);
  mfrc522.PICC_HaltA();
}

// PWD und PACK zuerst, AUTH0 zuletzt (Datenblatt 8.8)
static void handleNtagProtect(JsonDocument &req) {
  byte newPwd[4], pack[2];
  int auth0 = req[SP_KEY_AUTH0] | -1;
  if (!parseHex(req[SP_KEY_NEWPWD] | "", newPwd, 4) || !parseHex(req[SP_KEY_PACK] | "", pack, 2)
      || auth0 < 0 || auth0 > 255) {
    sendError(SP_ERR_INVALID_ARGUMENT, "Invalid newpwd, pack or auth0");
    return;
  }
  const NtagModel *m = ntagBegin(req, false, false);
  if (!m) return;
  byte cfg[8]; // CFG0, CFG1
  if (!ntagReadPages(m->cfg0, 2, cfg)) { ntagFail(SP_ERR_READ_FAILED, "Reading the configuration failed"); return; }
  if (cfg[4] & NTAG_ACCESS_CFGLCK) { ntagFail(SP_ERR_LOCKED, "Configuration is permanently locked (CFGLCK)"); return; }

  byte packPage[4] = { pack[0], pack[1], 0, 0 };
  byte cfg1[4] = { (byte)(cfg[4] & ~NTAG_ACCESS_PROT), 0, 0, 0 };
  byte cfg0[4] = { cfg[0], 0, cfg[2], (byte)auth0 };
  if (!ntagWritePage(m->cfg0 + 2, newPwd) || !ntagWritePage(m->cfg0 + 3, packPage)
      || !ntagWritePage(m->cfg0 + 1, cfg1) || !ntagWritePage(m->cfg0, cfg0)) {
    ntagFail(SP_ERR_WRITE_FAILED, "Writing the configuration failed (wrong password?)");
    return;
  }
  // Pruefen: neu anwaehlen, Passwort und PACK testen
  byte answer[2];
  if (!reselectCard() || !ntagAuth(newPwd, answer) || answer[0] != pack[0] || answer[1] != pack[1]) {
    ntagFail(SP_ERR_VERIFY_FAILED, "Verification of the new password failed");
    return;
  }
  sendNtagOk(m);
}

static void handleNtagUnprotect(JsonDocument &req) {
  const NtagModel *m = ntagBegin(req, false, true);
  if (!m) return;
  byte cfg[4];
  if (!ntagReadPages(m->cfg0, 1, cfg)) { ntagFail(SP_ERR_READ_FAILED, "Reading the configuration failed"); return; }
  byte cfg0[4] = { cfg[0], 0, cfg[2], 0xFF };
  if (!ntagWritePage(m->cfg0, cfg0)) {
    ntagFail(SP_ERR_WRITE_FAILED, "Writing the configuration failed (configuration locked?)");
    return;
  }
  sendNtagOk(m);
}

// Dauerhaft: CC schreibgeschuetzt, Sperrbits, CFGLCK
static void handleNtagLock(JsonDocument &req) {
  const NtagModel *m = ntagBegin(req, true, false);
  if (!m) return;
  byte cfg[8];
  if (!ntagReadPages(m->cfg0, 2, cfg)) { ntagFail(SP_ERR_READ_FAILED, "Reading the configuration failed"); return; }
  static const byte ccReadOnly[4] = { 0, 0, 0, 0x0F };
  static const byte staticLock[4] = { 0, 0, 0xFF, 0xFF };
  byte dynLock[4] = { m->dynBits[0], m->dynBits[1], m->dynBits[2], 0 };
  byte cfg1[4] = { (byte)(cfg[4] | NTAG_ACCESS_CFGLCK), 0, 0, 0 };
  if (!ntagWritePage(3, ccReadOnly) || !ntagWritePage(m->dynLock, dynLock)
      || !ntagWritePage(m->cfg0 + 1, cfg1) || !ntagWritePage(2, staticLock)) {
    ntagFail(SP_ERR_WRITE_FAILED, "Locking failed (password protected?)");
    return;
  }
  byte head[16], dyn[4];
  if (!ntagReadPages(0, 4, head) || !ntagReadPages(m->dynLock, 1, dyn)
      || head[10] != 0xFF || head[11] != 0xFF || (head[15] & 0x0F) != 0x0F
      || dyn[0] != m->dynBits[0] || dyn[1] != m->dynBits[1] || dyn[2] != m->dynBits[2]) {
    ntagFail(SP_ERR_VERIFY_FAILED, "Verification of the lock bits failed");
    return;
  }
  sendNtagOk(m);
}

// ---------------------------------------------------------------------------
// Bambu-Lab-Tags
// ---------------------------------------------------------------------------
static bool readBambuBlocks(byte keys[16][6], byte dump[64][16], String &err) {
  for (byte s = 0; s < 16; s++) {
    MFRC522::MIFARE_Key k;
    memcpy(k.keyByte, keys[s], 6);
    bool authed = authWithKey(s * 4, k);
    if (!authed && reselectCard()) authed = authWithKey(s * 4, k);
    if (!authed) {
      // Code stays read_failed, PROTOCOL.md compatibility
      resetAuth();
      err = String("Bambu key not accepted at sector ") + s + " (not an original Bambu tag?)";
      return false;
    }
    for (byte b = 0; b < 4; b++) {
      byte addr = s * 4 + b;
      byte buf[18]; byte bs = sizeof(buf);
      MFRC522::StatusCode st = mfrc522.MIFARE_Read(addr, buf, &bs);
      if (st != MFRC522::STATUS_OK) {
        resetAuth();
        if (reselectCard() && authWithKey(s * 4, k))
          st = mfrc522.MIFARE_Read(addr, buf, &bs);
      }
      if (st != MFRC522::STATUS_OK) {
        resetAuth();
        err = String("Read error at block ") + addr + " (sector " + s + ")";
        return false;
      }
      memcpy(dump[addr], buf, 16);
    }
    resetAuth();
    sendProgress(s + 1, 16);
  }
  return true;
}

static void handleBambuKdf(JsonDocument &req) {
  String uidHex = String((const char *)(req[SP_KEY_UID] | ""));
  byte uid[16];
  // Mehr als 16 Bytes wuerden uid ueberschreiben
  if (uidHex.length() < 4 || uidHex.length() > 2 * sizeof(uid) || uidHex.length() % 2 != 0) {
    sendError(SP_ERR_INVALID_ARGUMENT, "Invalid UID");
    return;
  }
  size_t uidLen = uidHex.length() / 2;
  for (size_t i = 0; i < uidLen; i++) {
    int hi = hexVal(uidHex[2 * i]), lo = hexVal(uidHex[2 * i + 1]);
    if (hi < 0 || lo < 0) { sendError(SP_ERR_INVALID_ARGUMENT, "Invalid UID"); return; }
    uid[i] = (byte)((hi << 4) | lo);
  }
  byte keys[16][6];
  deriveBambuKeys(uid, uidLen, keys);
  JsonDocument doc;
  doc[SP_KEY_STATUS] = SP_ST_BAMBU_KDF;
  doc[SP_KEY_UID] = uidHex;
  JsonArray arr = doc[SP_KEY_KEYS].to<JsonArray>();
  for (int i = 0; i < 16; i++) {
    MFRC522::MIFARE_Key k;
    memcpy(k.keyByte, keys[i], 6);
    arr.add(keyToHex(k));
  }
  sendJson(doc);
}

static void handleBambuRead() {
  if (!waitForCard(g_cardTimeoutMs)) { sendError(SP_ERR_NO_TAG, "No tag detected (timeout)"); return; }
  if (!isMifareClassic()) { sendError(SP_ERR_WRONG_TAG, "Not a MIFARE Classic tag", true); mfrc522.PICC_HaltA(); resetAuth(); return; }

  byte keys[16][6];
  deriveBambuKeys(mfrc522.uid.uidByte, mfrc522.uid.size, keys);

  static byte dump[64][16];
  String err;
  if (!readBambuBlocks(keys, dump, err)) {
    sendError(SP_ERR_READ_FAILED, err);
    mfrc522.PICC_HaltA();
    return;
  }

  mfrc522.PICC_HaltA();
  resetAuth();

  JsonDocument doc;
  doc[SP_KEY_STATUS] = SP_ST_BAMBU;
  doc[SP_KEY_UID] = uidToHex();
  JsonArray arr = doc[SP_KEY_BLOCKS].to<JsonArray>();
  for (int i = 0; i < 64; i++) {
    String hex;
    hex.reserve(32);
    for (int j = 0; j < 16; j++) {
      if (dump[i][j] < 0x10) hex += '0';
      hex += String(dump[i][j], HEX);
    }
    hex.toUpperCase();
    arr.add(hex);
  }
  sendJson(doc);
}

// Schreibt 64 Bloecke (Hex-String, 2048 Zeichen).
//   keepuid=false: kompletter Klon auf blankes Magic-CUID-Tag:
//     Block 0 (UID) zuerst mit Transport-Key schreiben, dann Karte neu
//     anwaehlen (neue UID!), Keys ableiten und alle Bloecke schreiben.
//   keepuid=true: nur Datenbloecke; Bambu-Trailer sperren das Schreiben.
static void handleBambuWrite(JsonDocument &req) {
  String blocksHex = String((const char *)(req[SP_KEY_BLOCKS] | ""));
  bool keepUid = req[SP_KEY_KEEPUID] | false;

  if (blocksHex.length() != 2048) { sendError(SP_ERR_INVALID_ARGUMENT, "Expected 64 blocks as 2048 hex characters"); return; }

  static byte dump[64][16];
  for (int i = 0; i < 64; i++) {
    for (int j = 0; j < 16; j++) {
      int hi = hexVal(blocksHex[i * 32 + 2 * j]);
      int lo = hexVal(blocksHex[i * 32 + 2 * j + 1]);
      if (hi < 0 || lo < 0) { sendError(SP_ERR_INVALID_ARGUMENT, "Invalid hex data"); return; }
      dump[i][j] = (byte)((hi << 4) | lo);
    }
  }

  if (!waitForCard(g_cardTimeoutMs)) { sendError(SP_ERR_NO_TAG, "No tag detected (timeout)"); return; }
  if (!isMifareClassic()) { sendError(SP_ERR_WRONG_TAG, "Not a MIFARE Classic tag", true); mfrc522.PICC_HaltA(); resetAuth(); return; }
  if (mfrc522.PICC_GetType(mfrc522.uid.sak) != MFRC522::PICC_TYPE_MIFARE_1K) {
    sendError(SP_ERR_WRONG_TAG, "A Bambu clone needs a MIFARE Classic 1K tag", true);
    mfrc522.PICC_HaltA(); resetAuth();
    return;
  }

  if (!keepUid) {
    // Block 0 (neue UID) auf blankes Magic-Tag schreiben
    MFRC522::MIFARE_Key transport;
    for (byte i = 0; i < 6; i++) transport.keyByte[i] = 0xFF;
    if (!authWithKey(0, transport) && !(reselectCard() && authWithKey(0, transport))) {
      sendError(SP_ERR_WRONG_TAG, "Target tag has no transport key - a full clone needs a blank Magic CUID card (Gen 2)", true);
      mfrc522.PICC_HaltA(); resetAuth();
      return;
    }
    if (mfrc522.MIFARE_Write(0, dump[0], 16) != MFRC522::STATUS_OK) {
      sendError(SP_ERR_WRONG_TAG, "Block 0 (UID) could not be written - the target is not a Magic CUID card", true);
      mfrc522.PICC_HaltA(); resetAuth();
      return;
    }
    resetAuth();
    if (!reselectCard()) { sendError(SP_ERR_TAG_LOST, "Card not reachable after the UID change"); return; }
  }

  // Keys fuer die (ggf. neue) UID ableiten
  byte keys[16][6];
  deriveBambuKeys(mfrc522.uid.uidByte, mfrc522.uid.size, keys);

  for (byte s = 0; s < 16; s++) {
    byte first = s * 4;
    MFRC522::MIFARE_Key k;
    memcpy(k.keyByte, keys[s], 6);

    // Auth mit Neu-Anwahl nach Fehlversuch
    if (!authClone(first, k)) {
      sendError(SP_ERR_AUTH_FAILED, String("Authentication failed at sector ") + s);
      mfrc522.PICC_HaltA(); resetAuth();
      return;
    }

    for (byte b = 0; b < 4; b++) {
      byte addr = first + b;
      bool isTrailer = (b == 3);
      if (keepUid && (addr == 0 || isTrailer)) continue; // UID+Keys des Originals bleiben
      MFRC522::StatusCode st = mfrc522.MIFARE_Write(addr, dump[addr], 16);
      if (st != MFRC522::STATUS_OK) {
        resetAuth();
        if (authClone(first, k))
          st = mfrc522.MIFARE_Write(addr, dump[addr], 16);
      }
      if (st != MFRC522::STATUS_OK) {
        sendError(SP_ERR_WRITE_FAILED, String("Write error at block ") + addr + " (sector " + s + ")");
        mfrc522.PICC_HaltA(); resetAuth();
        return;
      }
      if (isTrailer) resetAuth(); // Schluesselwechsel beendet die Session
    }
    resetAuth();
    sendProgress(s + 1, 16);
  }

  mfrc522.PICC_HaltA();
  resetAuth();

  JsonDocument doc;
  doc[SP_KEY_STATUS] = SP_ST_OK;
  doc[SP_KEY_UID] = uidToHex();
  doc[SP_KEY_MODE] = keepUid ? SP_MODE_DATA : SP_MODE_CLONE;
  sendJson(doc);
}

// ---------------------------------------------------------------------------
// Protocol 4: select, mfcread, mfcwrite, raw, field
// ---------------------------------------------------------------------------
static void sendErrorAt(const char *code, const String &msg, int block) {
  JsonDocument doc;
  doc[SP_KEY_STATUS] = SP_ST_ERROR;
  doc[SP_KEY_CODE] = code;
  doc[SP_KEY_ERROR] = msg;
  doc[SP_KEY_BLOCK] = block;
  sendJson(doc);
}

// PCD_TransceiveData with own timeout, no CRC check
static bool rawTransceive(const byte *tx, byte txLen, byte txBits, byte *rx, byte *rxLen,
                          byte *rxBits, uint32_t timeoutMs) {
  byte maxLen = *rxLen;
  *rxLen = 0;
  *rxBits = 0;
  uint32_t ticks = timeoutMs * 40;
  if (ticks > 0xFFFF) ticks = 0xFFFF;
  mfrc522.PCD_WriteRegister(MFRC522::TReloadRegH, (byte)(ticks >> 8));
  mfrc522.PCD_WriteRegister(MFRC522::TReloadRegL, (byte)ticks);
  mfrc522.PCD_WriteRegister(MFRC522::CommandReg, MFRC522::PCD_Idle);
  mfrc522.PCD_WriteRegister(MFRC522::ComIrqReg, 0x7F);
  mfrc522.PCD_WriteRegister(MFRC522::FIFOLevelReg, 0x80);
  mfrc522.PCD_WriteRegister(MFRC522::FIFODataReg, txLen, (byte *)tx);
  mfrc522.PCD_WriteRegister(MFRC522::BitFramingReg, txBits & 0x07);
  mfrc522.PCD_WriteRegister(MFRC522::CommandReg, MFRC522::PCD_Transceive);
  mfrc522.PCD_SetRegisterBitMask(MFRC522::BitFramingReg, 0x80);
  bool received = false;
  uint32_t start = millis();
  while (millis() - start < timeoutMs + 20) {
    byte irq = mfrc522.PCD_ReadRegister(MFRC522::ComIrqReg);
    if (irq & 0x30) { received = true; break; } // RxIRq, IdleIRq
    if (irq & 0x01) break;                       // timer: no answer
    yield();
  }
  mfrc522.PCD_WriteRegister(MFRC522::CommandReg, MFRC522::PCD_Idle);
  // Library default: 25 ms
  mfrc522.PCD_WriteRegister(MFRC522::TReloadRegH, 0x03);
  mfrc522.PCD_WriteRegister(MFRC522::TReloadRegL, 0xE8);
  if (!received) return true;
  if (mfrc522.PCD_ReadRegister(MFRC522::ErrorReg) & 0x13) return false; // BufferOvfl, Parity, Protocol
  byte n = mfrc522.PCD_ReadRegister(MFRC522::FIFOLevelReg);
  if (n > maxLen) return false;
  mfrc522.PCD_ReadRegister(MFRC522::FIFODataReg, n, rx, 0);
  *rxLen = n;
  *rxBits = mfrc522.PCD_ReadRegister(MFRC522::ControlReg) & 0x07;
  return true;
}

// Sends with CRC_A; reply length or -1
static int probeFrame(const byte *cmd, byte len, byte *rx, byte rxMax) {
  byte tx[8];
  memcpy(tx, cmd, len);
  if (mfrc522.PCD_CalculateCRC(tx, len, tx + len) != MFRC522::STATUS_OK) return -1;
  byte rxLen = rxMax, rxBits = 0;
  if (!rawTransceive(tx, len + 2, 0, rx, &rxLen, &rxBits, PROBE_MS)) return -1;
  if (rxLen < 3 || rxBits != 0) return -1;
  byte crc[2];
  if (mfrc522.PCD_CalculateCRC(rx, rxLen - 2, crc) != MFRC522::STATUS_OK) return -1;
  if (crc[0] != rx[rxLen - 2] || crc[1] != rx[rxLen - 1]) return -1;
  return rxLen - 2;
}

// Short frame without CRC; true on 4-bit ACK
static bool probeAck(byte cmd, byte bits) {
  byte rx[4], rxLen = sizeof(rx), rxBits = 0;
  if (!rawTransceive(&cmd, 1, bits, rx, &rxLen, &rxBits, PROBE_MS)) return false;
  return rxLen == 1 && rxBits == 4 && (rx[0] & 0x0F) == 0x0A;
}

static bool selectCard() {
  mfrc522.PCD_WriteRegister(MFRC522::TxModeReg, 0x00);
  mfrc522.PCD_WriteRegister(MFRC522::RxModeReg, 0x00);
  mfrc522.PCD_WriteRegister(MFRC522::ModWidthReg, 0x26);
  byte atqa[2]; byte atqaSize = sizeof(atqa);
  MFRC522::StatusCode st = mfrc522.PICC_WakeupA(atqa, &atqaSize);
  if (st != MFRC522::STATUS_OK && st != MFRC522::STATUS_COLLISION) return false;
  return mfrc522.PICC_ReadCardSerial();
}

// Known Gen 2 ATS (Proxmark3 mifarecmd.c:3571-3599)
static const byte GEN2_ATS_MFC4[] = { 0x09,0x78,0x00,0x91,0x02,0xDA,0xBC,0x19,0x10 };
static const byte GEN2_ATS_MFC7[] = { 0x0D,0x78,0x00,0x71,0x02,0x88,0x49,0xA1,0x30,0x20,0x15,0x06,0x08,0x56,0x3D };
static const byte GEN2_ATS_UL[] = { 0x0A,0x78,0x00,0x81,0x02,0xDB,0xA0,0xC1,0x19,0x40,0x2A,0xB5 };
static const byte GEN2_ATS_UL_EV1A[] = { 0x85,0x00,0x00,0xA0,0x00,0x00,0x0A,0xC3,0x00,0x04,0x03,0x01,0x01,0x00,0x0B,0x03,0x41,0xDF };
static const byte GEN2_ATS_UL_EV1B[] = { 0x85,0x00,0x00,0xA0,0x0A,0x00,0x0A,0xC3,0x00,0x04,0x03,0x01,0x01,0x00,0x0B,0x03,0x16,0xD7 };
static const byte GEN2_ATS_UL2[] = { 0x85,0x00,0x00,0xA0,0x0A,0x00,0x0A,0xB0,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x18,0x4D };
static const byte GEN2_ATS_NTAG213[] = { 0x85,0x00,0x00,0xA0,0x00,0x00,0x0A,0xA5,0x00,0x04,0x04,0x02,0x01,0x00,0x0F,0x03,0x79,0x0C };

struct KnownAts { const byte *ats; byte len; };
static const KnownAts GEN2_ATS[] = {
  { GEN2_ATS_MFC4, sizeof(GEN2_ATS_MFC4) }, { GEN2_ATS_MFC7, sizeof(GEN2_ATS_MFC7) },
  { GEN2_ATS_UL, sizeof(GEN2_ATS_UL) }, { GEN2_ATS_UL_EV1A, sizeof(GEN2_ATS_UL_EV1A) },
  { GEN2_ATS_UL_EV1B, sizeof(GEN2_ATS_UL_EV1B) }, { GEN2_ATS_UL2, sizeof(GEN2_ATS_UL2) },
  { GEN2_ATS_NTAG213, sizeof(GEN2_ATS_NTAG213) },
};

// Probes after Proxmark3 MifareCIdent(), see PROTOCOL.md
static void handleSelect() {
  mfrc522.PCD_WriteRegister(MFRC522::TxModeReg, 0x00);
  mfrc522.PCD_WriteRegister(MFRC522::RxModeReg, 0x00);
  mfrc522.PCD_WriteRegister(MFRC522::ModWidthReg, 0x26);
  fieldOn();
  byte atqa[2] = { 0, 0 };
  bool found = false;
  unsigned long start = millis();
  while (millis() - start < g_cardTimeoutMs) {
    byte atqaSize = sizeof(atqa);
    MFRC522::StatusCode st = mfrc522.PICC_WakeupA(atqa, &atqaSize);
    if ((st == MFRC522::STATUS_OK || st == MFRC522::STATUS_COLLISION) && mfrc522.PICC_ReadCardSerial()) { found = true; break; }
    delay(30);
  }
  if (!found) { sendError(SP_ERR_NO_TAG, "No tag detected (timeout)"); return; }

  MFRC522::Uid uid = mfrc522.uid;
  bool type2 = (uid.sak & 0x7F) == 0x00;
  bool classic = isMifareClassic();
  JsonDocument doc;
  doc[SP_KEY_STATUS] = SP_ST_OK;
  doc[SP_KEY_UID] = uidToHex();
  byte atqaMsbFirst[2] = { atqa[1], atqa[0] };
  doc[SP_KEY_ATQA] = bytesToHex(atqaMsbFirst, 2);
  doc[SP_KEY_SAK] = bytesToHex(&uid.sak, 1);
  doc[SP_KEY_TYPE] = tagTypeName();
  if (type2) {
    byte cmd = NTAG_GET_VERSION, v[8];
    if (ntagTransceive(&cmd, 1, v, sizeof(v))) doc[SP_KEY_GETVER] = bytesToHex(v, sizeof(v));
  }
  JsonArray magic = doc[SP_KEY_MAGIC].to<JsonArray>();
  byte rx[24];

  // Gen1 backdoor, without select
  fieldReset();
  if (probeAck(0x40, 7)) {
    magic.add(probeAck(0x43, 0) ? SP_MAGIC_GEN1A : SP_MAGIC_GEN1B);
    static const byte readCfg[] = { 0xE0, 0x00 };
    if (probeFrame(readCfg, 2, rx, sizeof(rx)) > 1) magic.add(SP_MAGIC_USCUID);
  }
  // Gen4 GTU: CC instead of C6
  fieldReset();
  if (selectCard()) {
    static const byte gtuVersion[] = { 0xCF, 0x00, 0x00, 0x00, 0x00, 0xCC };
    if (probeFrame(gtuVersion, sizeof(gtuVersion), rx, sizeof(rx)) >= 1) magic.add(SP_MAGIC_GEN4GTU);
  }
  // RATS: write-once UID and known Gen 2 ATS
  bool gen2 = false;
  fieldReset();
  if (selectCard()) {
    static const byte unfused[] = { 0xAA, 0x55, 0xC3, 0x96 };
    if (mfrc522.uid.size == 4 && memcmp(mfrc522.uid.uidByte, unfused, 4) == 0) magic.add(SP_MAGIC_FUID);
    static const byte rats[] = { 0xE0, 0x50 };
    int n = probeFrame(rats, 2, rx, sizeof(rx));
    if (n > 0) {
      doc[SP_KEY_ATS] = bytesToHex(rx, n);
      for (const KnownAts &k : GEN2_ATS)
        if (n >= k.len && memcmp(rx, k.ats, k.len) == 0) gen2 = true;
    }
  }
  if (type2) {
    fieldReset();
    static const byte readF0[] = { 0x30, 0xF0 };
    if (selectCard() && probeFrame(readF0, 2, rx, sizeof(rx)) == 16) magic.add(SP_MAGIC_NTAG21X);
  }
  if (classic) {
    static const byte read0[] = { 0x30, 0x00 };
    fieldReset();
    if (selectCard() && probeFrame(read0, 2, rx, sizeof(rx)) == 16) magic.add(SP_MAGIC_GEN3);
    static const byte gdmAuth[] = { 0x80, 0x00 };
    fieldReset();
    if (selectCard()) {
      byte nonce[8], len = sizeof(nonce), bits = 0;
      byte tx[4] = { gdmAuth[0], gdmAuth[1], 0, 0 };
      if (mfrc522.PCD_CalculateCRC(tx, 2, tx + 2) == MFRC522::STATUS_OK
          && rawTransceive(tx, 4, 0, nonce, &len, &bits, PROBE_MS) && len == 4)
        magic.add(SP_MAGIC_GDM);
    }
    // CUID: half WRITE on block 0, field off
    if (!gen2) {
      MFRC522::MIFARE_Key k;
      for (byte i = 0; i < 6; i++) k.keyByte[i] = 0xFF;
      for (int useB = 0; useB < 2 && !gen2; useB++) {
        fieldReset();
        if (!selectCard() || !authWithKey(0, k, useB == 1)) continue;
        byte cmd[2] = { 0xA0, 0x00 };
        MFRC522::StatusCode st = mfrc522.PCD_MIFARE_Transceive(cmd, 2, false);
        mfrc522.PCD_AntennaOff(); // no data part is ever sent
        if (st == MFRC522::STATUS_OK) gen2 = true;
        resetAuth();
      }
    }
  }
  if (gen2) magic.add(SP_MAGIC_GEN2);
  resetAuth();
  fieldReset();
  sendJson(doc);
}

static int mfcBlockCount() {
  MFRC522::PICC_Type t = mfrc522.PICC_GetType(mfrc522.uid.sak);
  return (t == MFRC522::PICC_TYPE_MIFARE_4K) ? 256 : (t == MFRC522::PICC_TYPE_MIFARE_1K) ? 64 : 20;
}

static bool isTrailer(int block) {
  return block < 128 ? (block % 4 == 3) : ((block - 128) % 16 == 15);
}

// MF1S50YYX_V1 Rev. 3.2, 8.7.1: inverted copies must match
static bool accessBitsValid(const byte *trailer) {
  byte b6 = trailer[6], b7 = trailer[7], b8 = trailer[8];
  return (b6 & 0x0F) == ((~b7 >> 4) & 0x0F) && (b6 >> 4) == (~b8 & 0x0F)
      && (b7 & 0x0F) == ((~b8 >> 4) & 0x0F);
}

// Checks arguments, tag, range; false after error
static bool mfcBegin(JsonDocument &req, MfcRequest &r, int count) {
  const char *keyHex = req[SP_KEY_KEY] | "";
  const char *uid = req[SP_KEY_UID] | "";
  JsonVariant block = req[SP_KEY_BLOCK];
  if (strlen(keyHex) == 0 || block.isNull()) { sendError(SP_ERR_MISSING_ARGUMENT, "block and key required"); return false; }
  if (!parseHex(keyHex, r.key.keyByte, 6)) { sendError(SP_ERR_INVALID_ARGUMENT, "Invalid key (expected 12 hex characters)"); return false; }
  if (!block.is<int32_t>() || block.as<int32_t>() < 0 || block.as<int32_t>() > 255) { sendError(SP_ERR_INVALID_ARGUMENT, "Invalid block (0-255)"); return false; }
  JsonVariant keyB = req[SP_KEY_KEYB];
  if (!keyB.isNull() && !keyB.is<bool>()) { sendError(SP_ERR_INVALID_ARGUMENT, "Invalid keyb (expected true or false)"); return false; }
  r.keyB = keyB | false;
  r.block = block.as<int32_t>();
  r.count = count;
  if (!waitForCard(g_cardTimeoutMs)) { sendError(SP_ERR_NO_TAG, "No tag detected (timeout)"); return false; }
  if (!isMifareClassic()) { sendError(SP_ERR_WRONG_TAG, "Not a MIFARE Classic tag", true); mfrc522.PICC_HaltA(); return false; }
  if (strlen(uid) > 0 && !uidToHex().equalsIgnoreCase(uid)) { sendError(SP_ERR_TAG_MISMATCH, "Another tag is on the reader", true); mfrc522.PICC_HaltA(); return false; }
  if (r.block + r.count > mfcBlockCount()) { sendError(SP_ERR_INVALID_ARGUMENT, "Block range outside the tag", true); mfrc522.PICC_HaltA(); return false; }
  resetAuth();
  return true;
}

static bool mfcAuth(const MfcRequest &r, int block) {
  if (authWithKey(block, r.key, r.keyB)) return true;
  return reselectCard() && authWithKey(block, r.key, r.keyB);
}

static int sectorsIn(int block, int count) {
  return sectorOf(block + count - 1) - sectorOf(block) + 1;
}

static void handleMfcRead(JsonDocument &req) {
  JsonVariant countVar = req[SP_KEY_COUNT];
  if (countVar.isNull()) { sendError(SP_ERR_MISSING_ARGUMENT, "count required"); return; }
  int count = countVar.is<int32_t>() ? countVar.as<int32_t>() : -1;
  if (count < 1 || count > MFC_MAX_BLOCKS) { sendError(SP_ERR_INVALID_ARGUMENT, "Invalid count (1-64)"); return; }
  MfcRequest r;
  if (!mfcBegin(req, r, count)) return;
  static byte out[MFC_MAX_BLOCKS * 16];
  int total = sectorsIn(r.block, r.count), done = 0;
  for (int i = 0; i < r.count; i++) {
    int b = r.block + i;
    if (i == 0 || sectorOf(b) != sectorOf(b - 1)) {
      if (i > 0) sendProgress(++done, total);
      resetAuth();
      if (!mfcAuth(r, b)) { sendErrorAt(SP_ERR_AUTH_FAILED, "Authentication failed", b); mfrc522.PICC_HaltA(); return; }
    }
    byte buf[18]; byte size = sizeof(buf);
    if (mfrc522.MIFARE_Read(b, buf, &size) != MFRC522::STATUS_OK) {
      resetAuth();
      size = sizeof(buf);
      if (!mfcAuth(r, b) || mfrc522.MIFARE_Read(b, buf, &size) != MFRC522::STATUS_OK) {
        sendErrorAt(SP_ERR_READ_FAILED, "Read failed", b);
        resetAuth(); mfrc522.PICC_HaltA();
        return;
      }
    }
    memcpy(out + i * 16, buf, 16);
  }
  if (total > 1) sendProgress(total, total);
  resetAuth();
  mfrc522.PICC_HaltA();
  JsonDocument doc;
  doc[SP_KEY_STATUS] = SP_ST_OK;
  doc[SP_KEY_UID] = uidToHex();
  doc[SP_KEY_TYPE] = tagTypeName();
  doc[SP_KEY_BLOCK] = r.block;
  doc[SP_KEY_DATA] = bytesToHex(out, r.count * 16);
  sendJson(doc);
}

// Half WRITE: ACK means writable, never sends data
static void handleMfcWProbe(JsonDocument &req) {
  MfcRequest r;
  if (!mfcBegin(req, r, 1)) return;
  if (!mfcAuth(r, r.block)) { sendErrorAt(SP_ERR_AUTH_FAILED, "Authentication failed", r.block); mfrc522.PICC_HaltA(); return; }
  byte cmd[2] = { 0xA0, (byte)r.block };
  MFRC522::StatusCode st = mfrc522.PCD_MIFARE_Transceive(cmd, 2, false);
  mfrc522.PCD_AntennaOff(); // no data part is ever sent
  resetAuth();
  fieldReset();
  if (st != MFRC522::STATUS_OK && st != MFRC522::STATUS_MIFARE_NACK) {
    sendErrorAt(SP_ERR_TAG_LOST, "No valid answer to the write probe", r.block);
    return;
  }
  JsonDocument doc;
  doc[SP_KEY_STATUS] = SP_ST_OK;
  doc[SP_KEY_UID] = uidToHex();
  doc[SP_KEY_TYPE] = tagTypeName();
  doc[SP_KEY_BLOCK] = r.block;
  doc[SP_KEY_WRITABLE] = (st == MFRC522::STATUS_OK);
  sendJson(doc);
}

// Per sector: data blocks, read-back, then trailer
static void handleMfcWrite(JsonDocument &req) {
  const char *hex = req[SP_KEY_DATA] | "";
  size_t len = strlen(hex) / 2;
  static byte data[MFC_MAX_BLOCKS * 16];
  if (len == 0 || strlen(hex) % 32 != 0 || len > sizeof(data) || !parseHex(hex, data, len)) {
    sendError(SP_ERR_INVALID_ARGUMENT, "Invalid data (hex, 1-64 blocks of 16 bytes)");
    return;
  }
  int count = len / 16;
  JsonVariant block = req[SP_KEY_BLOCK];
  if (block.is<int32_t>() && block.as<int32_t>() == 0) { sendError(SP_ERR_INVALID_ARGUMENT, "Block 0 is not written by mfcwrite"); return; }
  if (block.is<int32_t>()) {
    for (int i = 0; i < count; i++) {
      int b = block.as<int32_t>() + i;
      if (isTrailer(b) && !accessBitsValid(data + i * 16)) {
        sendErrorAt(SP_ERR_INVALID_ARGUMENT, "Inconsistent access bits (would block the sector for good)", b);
        return;
      }
    }
  }
  MfcRequest r;
  if (!mfcBegin(req, r, count)) return;
  int total = sectorsIn(r.block, r.count), done = 0;
  int i = 0;
  while (i < r.count) {
    int first = r.block + i;
    int end = i;
    while (end < r.count && sectorOf(r.block + end) == sectorOf(first)) end++;
    resetAuth();
    if (!mfcAuth(r, first)) { sendErrorAt(SP_ERR_AUTH_FAILED, "Authentication failed", first); mfrc522.PICC_HaltA(); return; }
    int trailer = -1;
    for (int j = i; j < end; j++) {
      int b = r.block + j;
      if (isTrailer(b)) { trailer = j; continue; }
      if (mfrc522.MIFARE_Write(b, data + j * 16, 16) != MFRC522::STATUS_OK) {
        sendErrorAt(SP_ERR_WRITE_FAILED, "Write failed", b);
        resetAuth(); mfrc522.PICC_HaltA();
        return;
      }
    }
    for (int j = i; j < end; j++) {
      int b = r.block + j;
      if (j == trailer) continue;
      byte buf[18]; byte size = sizeof(buf);
      if (mfrc522.MIFARE_Read(b, buf, &size) != MFRC522::STATUS_OK || memcmp(buf, data + j * 16, 16) != 0) {
        sendErrorAt(SP_ERR_VERIFY_FAILED, "Verification failed", b);
        resetAuth(); mfrc522.PICC_HaltA();
        return;
      }
    }
    if (trailer >= 0 && mfrc522.MIFARE_Write(r.block + trailer, data + trailer * 16, 16) != MFRC522::STATUS_OK) {
      sendErrorAt(SP_ERR_WRITE_FAILED, "Writing the sector trailer failed", r.block + trailer);
      resetAuth(); mfrc522.PICC_HaltA();
      return;
    }
    i = end;
    if (total > 1) sendProgress(++done, total);
  }
  resetAuth();
  mfrc522.PICC_HaltA();
  JsonDocument doc;
  doc[SP_KEY_STATUS] = SP_ST_OK;
  doc[SP_KEY_UID] = uidToHex();
  doc[SP_KEY_TYPE] = tagTypeName();
  doc[SP_KEY_BYTES] = (int)len;
  sendJson(doc);
}

static void handleRaw(JsonDocument &req) {
  const char *hex = req[SP_KEY_DATA] | "";
  size_t len = strlen(hex) / 2;
  byte tx[64];
  JsonVariant bitsVar = req[SP_KEY_BITS], crcVar = req[SP_KEY_CRC], wupaVar = req[SP_KEY_WUPA];
  if (strlen(hex) == 0) { sendError(SP_ERR_MISSING_ARGUMENT, "data required"); return; }
  if (strlen(hex) % 2 != 0 || len > 62 || !parseHex(hex, tx, len)) { sendError(SP_ERR_INVALID_ARGUMENT, "Invalid data (hex, 1-62 bytes)"); return; }
  int bits = bitsVar.isNull() ? 0 : (bitsVar.is<int32_t>() ? bitsVar.as<int32_t>() : -1);
  if (bits < 0 || bits > 7) { sendError(SP_ERR_INVALID_ARGUMENT, "Invalid bits (0-7)"); return; }
  if ((!crcVar.isNull() && !crcVar.is<bool>()) || (!wupaVar.isNull() && !wupaVar.is<bool>())) {
    sendError(SP_ERR_INVALID_ARGUMENT, "crc and wupa must be true or false");
    return;
  }
  bool crc = crcVar | false;
  if (crc && bits != 0) { sendError(SP_ERR_INVALID_ARGUMENT, "crc needs whole bytes (bits 0)"); return; }
  uint32_t waitMs = req[SP_KEY_TIMEOUT].isNull() ? RAW_DEFAULT_MS : g_cardTimeoutMs;
  if (waitMs > RAW_MAX_MS) waitMs = RAW_MAX_MS;
  mfrc522.PCD_StopCrypto1();
  g_authedSector = 0xFF;
  fieldOn();
  bool wupa = wupaVar | false;
  if (wupa) {
    mfrc522.PICC_HaltA();
    if (!selectCard()) { sendError(SP_ERR_NO_TAG, "No tag to select"); return; }
  }
  if (crc) {
    if (mfrc522.PCD_CalculateCRC(tx, len, tx + len) != MFRC522::STATUS_OK) { sendError(SP_ERR_INTERNAL, "CRC calculation failed"); return; }
    len += 2;
  }
  byte rx[64], rxLen = sizeof(rx), rxBits = 0;
  if (!rawTransceive(tx, len, bits, rx, &rxLen, &rxBits, waitMs)) { sendError(SP_ERR_READ_FAILED, "Receive error"); return; }
  JsonDocument doc;
  doc[SP_KEY_STATUS] = SP_ST_OK;
  doc[SP_KEY_DATA] = bytesToHex(rx, rxLen);
  doc[SP_KEY_BITS] = rxBits;
  if (wupa) doc[SP_KEY_UID] = uidToHex();
  sendJson(doc);
}

static void handleField(JsonDocument &req) {
  JsonVariant on = req[SP_KEY_ON];
  if (on.isNull()) { sendError(SP_ERR_MISSING_ARGUMENT, "on required"); return; }
  if (!on.is<bool>()) { sendError(SP_ERR_INVALID_ARGUMENT, "Invalid on (expected true or false)"); return; }
  resetAuth();
  if (on.as<bool>()) fieldOn();
  else mfrc522.PCD_AntennaOff();
  JsonDocument doc;
  doc[SP_KEY_STATUS] = SP_ST_OK;
  doc[SP_KEY_ON] = fieldIsOn();
  sendJson(doc);
}

// ---------------------------------------------------------------------------
void setup() {
  UART_PORT.begin(115200);
#if defined(ARDUINO_ARCH_RP2040)
  Serial.ignoreFlowControl(true); // send without DTR, e.g. Windows
#endif
#ifdef USB_PORT
  USB_PORT.setRxBufferSize(MAX_LINE + 2); // core drops bytes when full
  USB_PORT.begin();
#endif
  SPI.begin();
  mfrc522.PCD_Init();
  delay(50);

  JsonDocument doc;
  doc[SP_KEY_STATUS] = SP_ST_READY;
  addIdentity(doc);
  for (SerialIn &in : g_inputs) {
    g_out = in.port;
    sendJson(doc);
  }
  g_out = &UART_PORT;
}

// Events: only "progress" so far
static void handleSubscribe(JsonDocument &req) {
  JsonVariant events = req[SP_KEY_EVENTS];
  if (events.isNull()) { sendError(SP_ERR_MISSING_ARGUMENT, "events required (list of event names)"); return; }
  if (!events.is<JsonArray>()) { sendError(SP_ERR_INVALID_ARGUMENT, "events must be a list"); return; }
  bool progress = false;
  for (JsonVariant ev : events.as<JsonArray>()) {
    const char *name = ev | "";
    if (strcmp(name, SP_EV_PROGRESS) == 0) progress = true;
  }
  g_progressOn = progress;
  JsonDocument doc;
  doc[SP_KEY_STATUS] = SP_ST_OK;
  JsonArray active = doc[SP_KEY_EVENTS].to<JsonArray>();
  if (g_progressOn) active.add(SP_EV_PROGRESS);
  sendJson(doc);
}

// Options valid for every command; false after an error reply
static bool applyOptions(JsonDocument &req) {
  JsonVariant reader = req[SP_KEY_READER];
  if (!reader.isNull()) {
    if (!reader.is<int32_t>()) { sendError(SP_ERR_INVALID_ARGUMENT, "Invalid reader (expected an integer)"); return false; }
    if (reader.as<int32_t>() != 0) { sendError(SP_ERR_INVALID_ARGUMENT, "Unknown reader (this device has reader 0 only)"); return false; }
  }
  JsonVariant timeout = req[SP_KEY_TIMEOUT];
  if (!timeout.isNull()) {
    int32_t t = timeout.is<int32_t>() ? timeout.as<int32_t>() : -1;
    if (t < 100 || t > 60000) { sendError(SP_ERR_INVALID_ARGUMENT, "Invalid timeout (100-60000 ms)"); return false; }
    g_cardTimeoutMs = (uint32_t)t;
  }
  JsonVariant enc = req[SP_KEY_ENC];
  if (!enc.isNull()) {
    if (!enc.is<const char *>()) { sendError(SP_ERR_INVALID_ARGUMENT, "Invalid enc (expected a string)"); return false; }
    if (strcmp(enc.as<const char *>(), SP_ENC_HEX) != 0) { sendError(SP_ERR_NOT_SUPPORTED, "Encoding not supported"); return false; }
  }
  return true;
}

static void handleRequest(const String &line) {
  JsonDocument req;
  DeserializationError err = deserializeJson(req, line);
  if (err || !req.is<JsonObject>()) { sendError(SP_ERR_INVALID_JSON, "Invalid JSON command"); return; }

  const char *cmd = req[SP_KEY_CMD] | "";
  if (strlen(cmd) < sizeof(g_reqCmd)) strcpy(g_reqCmd, cmd);
  JsonVariant id = req[SP_KEY_ID];
  if (!id.isNull()) {
    int32_t v = id.is<int32_t>() ? id.as<int32_t>() : 0;
    if (v < 1) { sendError(SP_ERR_INVALID_ARGUMENT, "Invalid id (expected an integer 1-2147483647)"); return; }
    g_reqId = v;
  }
  if (!applyOptions(req)) return;

  if (strcmp(cmd, SP_CMD_PING) == 0) {
    JsonDocument doc;
    doc[SP_KEY_STATUS] = SP_ST_OK;
    addIdentity(doc);
    sendJson(doc);
  } else if (strcmp(cmd, SP_CMD_SUBSCRIBE) == 0) {
    handleSubscribe(req);
  } else if (strcmp(cmd, SP_CMD_SCAN) == 0) {
    handleScan();
  } else if (strcmp(cmd, SP_CMD_BAMBU_KDF) == 0) {
    handleBambuKdf(req);
  } else if (strcmp(cmd, SP_CMD_BAMBU_READ) == 0) {
    handleBambuRead();
  } else if (strcmp(cmd, SP_CMD_BAMBU_WRITE) == 0) {
    handleBambuWrite(req);
  } else if (strcmp(cmd, SP_CMD_NTAG_READ) == 0) {
    handleNtagRead(req);
  } else if (strcmp(cmd, SP_CMD_NTAG_WRITE) == 0) {
    handleNtagWrite(req);
  } else if (strcmp(cmd, SP_CMD_NTAG_PROTECT) == 0) {
    handleNtagProtect(req);
  } else if (strcmp(cmd, SP_CMD_NTAG_UNPROTECT) == 0) {
    handleNtagUnprotect(req);
  } else if (strcmp(cmd, SP_CMD_NTAG_LOCK) == 0) {
    handleNtagLock(req);
  } else if (strcmp(cmd, SP_CMD_SELECT) == 0) {
    handleSelect();
  } else if (strcmp(cmd, SP_CMD_MFC_READ) == 0) {
    handleMfcRead(req);
  } else if (strcmp(cmd, SP_CMD_MFC_WRITE) == 0) {
    handleMfcWrite(req);
  } else if (strcmp(cmd, SP_CMD_RAW) == 0) {
    handleRaw(req);
  } else if (strcmp(cmd, SP_CMD_FIELD) == 0) {
    handleField(req);
  } else if (strcmp(cmd, SP_CMD_MFC_WPROBE) == 0) {
    handleMfcWProbe(req);
  } else {
    sendError(SP_ERR_UNKNOWN_COMMAND, "Unknown command");
  }
}

void loop() {
  String line;
  LineResult r = readLine(line);
  if (r == LINE_NONE) { delay(10); return; }

  g_inRequest = true;
  g_reqId = 0;
  g_reqCmd[0] = '\0';
  g_cardTimeoutMs = CARD_TIMEOUT_MS;
  if (r == LINE_TOO_LONG) sendError(SP_ERR_LINE_TOO_LONG, "Line too long");
  else handleRequest(line);
  g_inRequest = false;
}
