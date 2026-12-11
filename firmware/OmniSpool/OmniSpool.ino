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
 *   {"cmd":"ping"}                       -> {"status":"ok","device":...,"fw":17,"proto":6,...}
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
 * RAM: one line buffer per port holds the request and, after
 * parsing, the tag data of the reply. Requests are parsed in
 * place, replies are written directly to the port.
 *
 * Benötigte Arduino-Bibliotheken (Bibliotheksverwalter):
 *   - MFRC522 (GithubCommunity)
 */

#include <Arduino.h>
#include <SPI.h>
#include <MFRC522.h>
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
static const int FW_VERSION = 17;
// Longest request: mfcwrite, 64 blocks, every key
static const size_t MAX_LINE = 2208; // announced as "maxline"
// Before all functions: Arduino inserts prototypes there
enum LineResult { LINE_NONE, LINE_OK, LINE_TOO_LONG };
// mfcread/mfcwrite arguments
struct MfcRequest {
  MFRC522::MIFARE_Key key;
  bool keyB;
  int block;
  int count;
};
// Request keys the firmware reads
enum ReqKey : uint8_t {
  RK_CMD, RK_ID, RK_READER, RK_TIMEOUT, RK_ENC, RK_UID, RK_PWD, RK_NEWPWD,
  RK_PACK, RK_AUTH0, RK_DATA, RK_PAGE, RK_BLOCKS, RK_KEEPUID, RK_BLOCK,
  RK_COUNT, RK_KEY, RK_KEYB, RK_BITS, RK_CRC, RK_WUPA, RK_ON, RK_EVENTS,
  RK_BLOCK0, RK_N
};
// JSON value types of a request
enum JType : uint8_t { JT_NONE, JT_STR, JT_INT, JT_NUM, JT_TRUE, JT_FALSE, JT_NULL, JT_ARR, JT_OBJ };
// Request value: string in the line, or integer
struct JVal {
  union { char *p; int32_t i; };
  uint16_t n;
  uint8_t t;
};

static const char *const REQ_KEYS[RK_N] = {
  SP_KEY_CMD, SP_KEY_ID, SP_KEY_READER, SP_KEY_TIMEOUT, SP_KEY_ENC, SP_KEY_UID,
  SP_KEY_PWD, SP_KEY_NEWPWD, SP_KEY_PACK, SP_KEY_AUTH0, SP_KEY_DATA, SP_KEY_PAGE,
  SP_KEY_BLOCKS, SP_KEY_KEEPUID, SP_KEY_BLOCK, SP_KEY_COUNT, SP_KEY_KEY,
  SP_KEY_KEYB, SP_KEY_BITS, SP_KEY_CRC, SP_KEY_WUPA, SP_KEY_ON, SP_KEY_EVENTS,
  SP_KEY_BLOCK0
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
static const uint8_t JSON_MAX_DEPTH = 10;  // nesting limit of firmware 16

// Context of the request being handled
static bool g_inRequest = false;
static int32_t g_reqId = 0;          // 0: request had no id
static char g_reqCmd[16] = "";
static uint32_t g_cardTimeoutMs = CARD_TIMEOUT_MS;
static bool g_progressOn = false;    // set by "subscribe"
static JVal g_req[RK_N];             // parsed request keys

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
  uint32_t totalLen;
  uint8_t buf[64];
  uint8_t bufLen;
};

// HMAC-SHA256: inner hash and padded key
struct HmacCtx {
  Sha256Ctx sha;
  uint8_t key[64];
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

// Message schedule as 16-word ring (FIPS 180-4 6.2.2)
static void sha256Block(Sha256Ctx &c, const uint8_t *p) {
  uint32_t w[16];
  for (int i = 0; i < 16; i++)
    w[i] = ((uint32_t)p[4*i] << 24) | ((uint32_t)p[4*i+1] << 16) | ((uint32_t)p[4*i+2] << 8) | p[4*i+3];
  uint32_t a = c.h[0], b = c.h[1], cc = c.h[2], dd = c.h[3];
  uint32_t ee = c.h[4], ff = c.h[5], gg = c.h[6], hh = c.h[7];
  for (int i = 0; i < 64; i++) {
    if (i >= 16) {
      uint32_t w15 = w[(i - 15) & 15], w2 = w[(i - 2) & 15];
      uint32_t s0 = ror32(w15, 7) ^ ror32(w15, 18) ^ (w15 >> 3);
      uint32_t s1 = ror32(w2, 17) ^ ror32(w2, 19) ^ (w2 >> 10);
      w[i & 15] += s0 + w[(i - 7) & 15] + s1;
    }
    uint32_t S1 = ror32(ee, 6) ^ ror32(ee, 11) ^ ror32(ee, 25);
    uint32_t ch = (ee & ff) ^ (~ee & gg);
    uint32_t t1 = hh + S1 + ch + pgm_read_dword(&K256[i]) + w[i & 15];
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
  uint64_t bits = (uint64_t)c.totalLen * 8;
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

// RFC 2104; keys here are 16 or 32 bytes
static void hmacInit(HmacCtx &h, const uint8_t *key, size_t keyLen) {
  memset(h.key, 0, sizeof(h.key));
  memcpy(h.key, key, keyLen);
  for (int i = 0; i < 64; i++) h.key[i] ^= 0x36;
  sha256Init(h.sha);
  sha256Update(h.sha, h.key, 64);
}

static void hmacFinal(HmacCtx &h, uint8_t out[32]) {
  uint8_t inner[32];
  sha256Final(h.sha, inner);
  for (int i = 0; i < 64; i++) h.key[i] ^= 0x36 ^ 0x5c;
  sha256Init(h.sha);
  sha256Update(h.sha, h.key, 64);
  sha256Update(h.sha, inner, 32);
  sha256Final(h.sha, out);
}

// HKDF-Extract+Expand (RFC 5869), Ausgabe maximal 96 Bytes (16 Schluessel)
static void deriveBambuKeys(const uint8_t *uid, size_t uidLen, byte keys[16][6]) {
  HmacCtx h;
  uint8_t prk[32], t[32];
  hmacInit(h, BAMBU_MASTER, 16);
  sha256Update(h.sha, uid, uidLen);
  hmacFinal(h, prk);
  uint8_t *out = &keys[0][0];
  size_t pos = 0;
  for (uint8_t counter = 1; pos < 96; counter++) {
    hmacInit(h, prk, 32);
    if (counter > 1) sha256Update(h.sha, t, 32);
    sha256Update(h.sha, (const uint8_t *)BAMBU_INFO, BAMBU_INFO_LEN);
    sha256Update(h.sha, &counter, 1);
    hmacFinal(h, t);
    size_t n = 96 - pos;
    if (n > 32) n = 32;
    memcpy(out + pos, t, n);
    pos += n;
  }
}

// ---------------------------------------------------------------------------
// Serielle Zeile lesen
// ---------------------------------------------------------------------------
#ifdef USB_PORT
static const byte PORT_COUNT = 2;
#else
static const byte PORT_COUNT = 1;
#endif
static char g_lineBufs[PORT_COUNT][MAX_LINE + 1];
// Input state per serial port
struct SerialIn {
  Stream *port;
  char *buf;
  size_t len;
  bool overflow; // drop input until next newline
};
static SerialIn g_inputs[PORT_COUNT] = {
  {&UART_PORT, g_lineBufs[0], 0, false},
#ifdef USB_PORT
  {&USB_PORT, g_lineBufs[1], 0, false},
#endif
};
static Stream *g_out = &UART_PORT; // reply to the requesting port
static char *g_line = g_lineBufs[0]; // request, then reply data
static char *g_reqText = g_lineBufs[0];
static size_t g_reqLen = 0;

static bool isSpace(char c) {
  return c == ' ' || c == '\t' || c == '\n' || c == '\v' || c == '\f' || c == '\r';
}

static LineResult readLine() {
  for (SerialIn &in : g_inputs) {
    while (in.port->available() > 0) {
      char c = (char)in.port->read();
      if (c == '\n') {
        g_out = in.port;
        size_t end = in.len, start = 0;
        in.len = 0;
        if (in.overflow) { in.overflow = false; return LINE_TOO_LONG; }
        // Trimmed like String::trim()
        while (end > 0 && isSpace(in.buf[end - 1])) end--;
        while (start < end && isSpace(in.buf[start])) start++;
        if (start == end) continue;
        in.buf[end] = '\0';
        g_line = in.buf;
        g_reqText = in.buf + start;
        g_reqLen = end - start;
        return LINE_OK;
      }
      if (in.overflow || c == '\r') continue;
      if (in.len >= MAX_LINE) { in.len = 0; in.overflow = true; continue; }
      in.buf[in.len++] = c;
    }
  }
  return LINE_NONE;
}

// ---------------------------------------------------------------------------
// JSON request, parsed in place; accepts what firmware 16 accepted
// ---------------------------------------------------------------------------
static char *g_jp;  // parse position
static char *g_je;  // end of input

static void jsonSkipSpace() {
  while (g_jp < g_je && (*g_jp == ' ' || *g_jp == '\t' || *g_jp == '\n' || *g_jp == '\r')) g_jp++;
}

static int hexVal(char c);

static bool jsonHex4(uint16_t &v) {
  v = 0;
  for (int i = 0; i < 4; i++) {
    if (g_jp >= g_je) return false;
    int d = hexVal(*g_jp++);
    if (d < 0) return false;
    v = (uint16_t)((v << 4) | d);
  }
  return true;
}

// Quoted string; with keep decoded in place, NUL-terminated
static bool jsonString(char **out, uint16_t *len, bool keep) {
  const char quote = *g_jp++;
  char *start = g_jp, *w = g_jp;
  uint16_t high = 0; // pending UTF-16 high surrogate
  while (g_jp < g_je) {
    char c = *g_jp++;
    if (c == quote) {
      if (keep) { *w = '\0'; *out = start; *len = (uint16_t)(w - start); }
      return true;
    }
    if (c == '\0') return false;
    if (c != '\\') { if (keep) *w++ = c; continue; }
    if (g_jp >= g_je) return false;
    c = *g_jp++;
    if (c == 'u') {
      uint16_t u;
      if (!jsonHex4(u)) return false;
      uint32_t cp = u;
      if (u >= 0xD800 && u < 0xDC00) { high = u; continue; }
      if (u >= 0xDC00 && u < 0xE000) {
        if (!high) continue;
        cp = 0x10000 + (((uint32_t)high - 0xD800) << 10) + (u - 0xDC00);
      }
      high = 0;
      if (!keep) continue;
      if (cp < 0x80) { *w++ = (char)cp; }
      else if (cp < 0x800) { *w++ = (char)(0xC0 | (cp >> 6)); *w++ = (char)(0x80 | (cp & 0x3F)); }
      else if (cp < 0x10000) {
        *w++ = (char)(0xE0 | (cp >> 12)); *w++ = (char)(0x80 | ((cp >> 6) & 0x3F));
        *w++ = (char)(0x80 | (cp & 0x3F));
      } else {
        *w++ = (char)(0xF0 | (cp >> 18)); *w++ = (char)(0x80 | ((cp >> 12) & 0x3F));
        *w++ = (char)(0x80 | ((cp >> 6) & 0x3F)); *w++ = (char)(0x80 | (cp & 0x3F));
      }
      continue;
    }
    // RFC 8259 escapes plus \'
    static const char ESC[] = "//''\"\"\\\\b\bf\fn\nr\rt\t";
    const char *e = ESC;
    while (*e && *e != c) e += 2;
    if (!*e) return false;
    if (keep) *w++ = e[1];
  }
  return false;
}

static bool jsonKeyword(const char *word) {
  size_t n = strlen(word);
  if ((size_t)(g_je - g_jp) < n || memcmp(g_jp, word, n) != 0) return false;
  g_jp += n;
  return true;
}

// Number; integer only without fraction or exponent
static bool jsonNumber(JVal *v) {
  char *s = g_jp;
  while (g_jp < g_je && (isdigit((unsigned char)*g_jp) || *g_jp == '-' || *g_jp == '+'
                         || *g_jp == '.' || *g_jp == 'e' || *g_jp == 'E'))
    g_jp++;
  char *p = s;
  bool neg = false;
  if (p < g_jp && (*p == '-' || *p == '+')) neg = *p++ == '-';
  int64_t mag = 0;
  bool digits = false, big = false, integer = true;
  while (p < g_jp && isdigit((unsigned char)*p)) {
    digits = true;
    if (mag <= 2147483648LL) mag = mag * 10 + (*p - '0');
    else big = true;
    p++;
  }
  if (p < g_jp && *p == '.') {
    integer = false;
    p++;
    while (p < g_jp && isdigit((unsigned char)*p)) { digits = true; p++; }
  }
  if (!digits) return false;
  if (p < g_jp && (*p == 'e' || *p == 'E')) {
    integer = false;
    p++;
    if (p < g_jp && (*p == '-' || *p == '+')) p++;
    if (p >= g_jp || !isdigit((unsigned char)*p)) return false;
    while (p < g_jp && isdigit((unsigned char)*p)) p++;
  }
  if (p != g_jp) return false;
  if (!v) return true;
  int64_t val = neg ? -mag : mag;
  if (integer && !big && val >= INT32_MIN && val <= INT32_MAX) {
    v->t = JT_INT;
    v->i = (int32_t)val;
  } else {
    v->t = JT_NUM;
  }
  return true;
}

static JVal *jsonMember(const char *key, uint16_t len) {
  for (byte k = 0; k < RK_N; k++)
    if (strlen(REQ_KEYS[k]) == len && memcmp(REQ_KEYS[k], key, len) == 0) return &g_req[k];
  return nullptr;
}

static bool isKeyChar(char c) {
  return (c >= '0' && c <= '9') || (c >= '_' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

// One value; containers deeper than JSON_MAX_DEPTH fail
static bool jsonValue(JVal *v, uint8_t depth) {
  jsonSkipSpace();
  if (g_jp >= g_je) return false;
  const char c = *g_jp;
  if (c == '{' || c == '[') {
    if (depth >= JSON_MAX_DEPTH) return false;
    char *start = g_jp++;
    const char close = (c == '{') ? '}' : ']';
    jsonSkipSpace();
    if (g_jp < g_je && *g_jp == close) {
      g_jp++;
    } else {
      for (;;) {
        JVal *target = nullptr;
        if (c == '{') {
          jsonSkipSpace();
          if (g_jp >= g_je) return false;
          char *key = g_jp;
          uint16_t keyLen = 0;
          if (*g_jp == '"' || *g_jp == '\'') {
            if (!jsonString(&key, &keyLen, depth == 0)) return false;
          } else {
            while (g_jp < g_je && isKeyChar(*g_jp)) g_jp++;
            keyLen = (uint16_t)(g_jp - key);
            if (keyLen == 0) return false;
          }
          jsonSkipSpace();
          if (g_jp >= g_je || *g_jp++ != ':') return false;
          // Members of the request object; the last one wins
          if (depth == 0) target = jsonMember(key, keyLen);
        }
        if (!jsonValue(target, depth + 1)) return false;
        jsonSkipSpace();
        if (g_jp >= g_je) return false;
        const char d = *g_jp++;
        if (d == close) break;
        if (d != ',') return false;
      }
    }
    if (v) { v->p = start; v->n = (uint16_t)(g_jp - start); v->t = (c == '{') ? JT_OBJ : JT_ARR; }
    return true;
  }
  if (c == '"' || c == '\'') {
    char *s = nullptr; uint16_t n = 0;
    if (!jsonString(&s, &n, v != nullptr)) return false;
    if (v) { v->p = s; v->n = n; v->t = JT_STR; }
    return true;
  }
  uint8_t t = JT_NONE;
  if (c == 't') { if (!jsonKeyword("true")) return false; t = JT_TRUE; }
  else if (c == 'f') { if (!jsonKeyword("false")) return false; t = JT_FALSE; }
  else if (c == 'n') { if (!jsonKeyword("null")) return false; t = JT_NULL; }
  else return jsonNumber(v);
  if (v) v->t = t;
  return true;
}

// Text after the object is ignored (firmware 16)
static bool parseRequest() {
  memset(g_req, 0, sizeof(g_req));
  g_jp = g_reqText;
  g_je = g_reqText + g_reqLen;
  jsonSkipSpace();
  if (g_jp >= g_je || *g_jp != '{') return false;
  return jsonValue(nullptr, 0);
}

static bool reqIsNull(ReqKey k) { return g_req[k].t == JT_NONE || g_req[k].t == JT_NULL; }
static bool reqIsInt(ReqKey k) { return g_req[k].t == JT_INT; }
static bool reqIsBool(ReqKey k) { return g_req[k].t == JT_TRUE || g_req[k].t == JT_FALSE; }
static int32_t reqInt(ReqKey k, int32_t def) { return reqIsInt(k) ? g_req[k].i : def; }
static bool reqBool(ReqKey k, bool def) { return reqIsBool(k) ? g_req[k].t == JT_TRUE : def; }
static const char *reqStr(ReqKey k) { return g_req[k].t == JT_STR ? g_req[k].p : ""; }

// ---------------------------------------------------------------------------
// JSON reply, written directly to the requesting port
// ---------------------------------------------------------------------------
static uint8_t g_jDepth = 0;
static uint16_t g_jFirst = 0; // bit per level: nothing written yet
static const char HEX_DIGITS[] = "0123456789ABCDEF";

static void jSep() {
  uint16_t bit = 1u << g_jDepth;
  if (g_jFirst & bit) g_jFirst &= ~bit;
  else g_out->write(',');
}

static void jOpen(char c) { g_out->write(c); g_jDepth++; g_jFirst |= 1u << g_jDepth; }
static void jClose(char c) { g_jDepth--; g_out->write(c); }

// Escapes as firmware 16; other controls as \u00XX
static void jQuote(const char *s) {
  g_out->write('"');
  for (; *s; s++) {
    const char c = *s;
    const char *esc = strchr("\"\\\b\f\n\r\t", c);
    if (c != '\0' && esc) {
      static const char LETTERS[] = "\"\\bfnrt";
      g_out->write('\\');
      g_out->write(LETTERS[esc - "\"\\\b\f\n\r\t"]);
    } else if ((unsigned char)c < 0x20) {
      g_out->print(F("\\u00"));
      g_out->write(HEX_DIGITS[(c >> 4) & 0x0F]);
      g_out->write(HEX_DIGITS[c & 0x0F]);
    } else {
      g_out->write(c);
    }
  }
  g_out->write('"');
}

static void hexOut(const byte *data, size_t len) {
  for (size_t i = 0; i < len; i++) {
    char pair[2] = { HEX_DIGITS[data[i] >> 4], HEX_DIGITS[data[i] & 0x0F] };
    g_out->write(pair, 2);
  }
}

static void jKey(const char *k) { jSep(); jQuote(k); g_out->write(':'); }
static void jStr(const char *k, const char *v) { jKey(k); jQuote(v); }
static void jInt(const char *k, long v) { jKey(k); g_out->print(v); }
static void jBool(const char *k, bool v) { jKey(k); g_out->print(v ? F("true") : F("false")); }
static void jHex(const char *k, const byte *d, size_t n) { jKey(k); g_out->write('"'); hexOut(d, n); g_out->write('"'); }
static void jArr(const char *k) { jKey(k); jOpen('['); }
static void jItem(const char *v) { jSep(); jQuote(v); }
static void jItemHex(const byte *d, size_t n) { jSep(); g_out->write('"'); hexOut(d, n); g_out->write('"'); }

static void jBegin(const char *status) {
  g_jDepth = 0;
  g_jFirst = 0;
  jOpen('{');
  jStr(SP_KEY_STATUS, status);
}

// Replies and events echo the request
static void jEnd() {
  if (g_inRequest) {
    if (g_reqCmd[0] != '\0') jStr(SP_KEY_CMD, g_reqCmd);
    if (g_reqId > 0) jInt(SP_KEY_ID, g_reqId);
  }
  jClose('}');
  g_out->println();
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

static void jUid(const MFRC522::Uid &uid) { jHex(SP_KEY_UID, uid.uidByte, uid.size); }

// Case-insensitive compare with the tag UID
static bool uidMatches(const char *hex) {
  if (strlen(hex) != (size_t)mfrc522.uid.size * 2) return false;
  for (byte i = 0; i < mfrc522.uid.size; i++) {
    int hi = hexVal(hex[2 * i]), lo = hexVal(hex[2 * i + 1]);
    if (hi < 0 || lo < 0 || ((hi << 4) | lo) != mfrc522.uid.uidByte[i]) return false;
  }
  return true;
}

static const char *typeName(byte sak) {
  MFRC522::PICC_Type t = mfrc522.PICC_GetType(sak);
  switch (t) {
    case MFRC522::PICC_TYPE_MIFARE_MINI: return "MIFARE_MINI";
    case MFRC522::PICC_TYPE_MIFARE_1K:   return "MIFARE_1K";
    case MFRC522::PICC_TYPE_MIFARE_4K:   return "MIFARE_4K";
    case MFRC522::PICC_TYPE_MIFARE_UL:   return "ULTRALIGHT_NTAG";
    default: return "UNKNOWN";
  }
}

static const char *tagTypeName() { return typeName(mfrc522.uid.sak); }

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

// Error reply up to the open message text
static void errorBegin(const char *code) {
  jBegin(SP_ST_ERROR);
  jStr(SP_KEY_CODE, code);
  jKey(SP_KEY_ERROR);
  g_out->write('"');
}

static void errorEnd(bool withTag) {
  g_out->write('"');
  if (withTag) {
    jUid(mfrc522.uid);
    jStr(SP_KEY_TYPE, tagTypeName());
  }
  jEnd();
}

static void sendError(const char *code, const __FlashStringHelper *msg, bool withTag = false) {
  errorBegin(code);
  g_out->print(msg);
  errorEnd(withTag);
}

// Message "<a><n1><b><n2><c>"; parts may be missing
static void sendErrorNum(const char *code, const __FlashStringHelper *a, long n1,
                         const __FlashStringHelper *b = nullptr, long n2 = 0,
                         const __FlashStringHelper *c = nullptr) {
  errorBegin(code);
  g_out->print(a);
  g_out->print(n1);
  if (b) { g_out->print(b); if (c) { g_out->print(n2); g_out->print(c); } }
  errorEnd(false);
}

static void sendErrorAt(const char *code, const __FlashStringHelper *msg, int block) {
  errorBegin(code);
  g_out->print(msg);
  g_out->write('"');
  jInt(SP_KEY_BLOCK, block);
  jEnd();
}

static void sendProgress(int done, int total) {
  if (!g_progressOn) return;
  jBegin(SP_ST_EVENT);
  jStr(SP_KEY_EVENT, SP_EV_PROGRESS);
  jInt(SP_KEY_DONE, done);
  jInt(SP_KEY_TOTAL, total);
  jEnd();
}

// Chip name, e.g. "ESP32-S3"
static void mcuName(char out[16]) {
#if defined(ESP8266)
  strcpy(out, "ESP8266");
#elif defined(PICO_RP2350)
  strcpy(out, "RP2350");
#elif defined(ARDUINO_ARCH_RP2040)
  strcpy(out, "RP2040");
#else
  size_t n = 0;
  for (const char *t = CONFIG_IDF_TARGET; *t && n < 14; t++) {
    if (n == 5) out[n++] = '-';
    out[n++] = (char)toupper((unsigned char)*t);
  }
  out[n] = '\0';
#endif
}

// Fields of "ready" and the ping reply
static void addIdentity() {
  char mcu[16];
  mcuName(mcu);
  jKey(SP_KEY_DEVICE);
  g_out->print(F("\"OmniSpool-"));
  g_out->print(mcu);
  g_out->write('"');
  jInt(SP_KEY_FW, FW_VERSION);
  jInt(SP_KEY_PROTO, SP_PROTOCOL_VERSION);
  jStr(SP_KEY_MCU, mcu);
  jArr(SP_KEY_CMDS);
  for (const char *c : SUPPORTED_CMDS) jItem(c);
  jClose(']');
  jArr(SP_KEY_READERS);
  jSep(); jOpen('{');
  jStr(SP_KEY_CHIP, "MFRC522");
  byte ver = mfrc522.PCD_ReadRegister(MFRC522::VersionReg);
  jHex(SP_KEY_VER, &ver, 1);
  jArr(SP_KEY_RF); jItem(SP_RF_14A); jClose(']');
  jArr(SP_KEY_RAW); jItem(SP_RAW_BITS); jItem(SP_RAW_NOCRC); jClose(']');
  jClose('}');
  jClose(']');
  jInt(SP_KEY_MAXLINE, MAX_LINE);
  jArr(SP_KEY_ENC); jItem(SP_ENC_HEX); jClose(']');
  jArr(SP_KEY_EVENTS); jItem(SP_EV_PROGRESS); jClose(']');
  jArr(SP_KEY_OPTS); jItem(SP_KEY_READER); jItem(SP_KEY_TIMEOUT); jItem(SP_KEY_BLOCK0); jClose(']');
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

// Result per sector, kept in the line buffer
struct ScanEntry {
  byte key[6];
  byte flags;
};
static const byte SCAN_AUTH = 1, SCAN_KEYB = 2, SCAN_READ = 4, SCAN_WRITE = 8;

static void handleScan() {
  if (!waitForCard(g_cardTimeoutMs)) { sendError(SP_ERR_NO_TAG, F("No tag detected (timeout)")); return; }
  if (!isMifareClassic()) { sendError(SP_ERR_WRONG_TAG, F("Not a MIFARE Classic tag (sector scan)"), true); mfrc522.PICC_HaltA(); return; }

  const MFRC522::Uid uid = mfrc522.uid;
  ScanEntry *res = (ScanEntry *)g_line;
  byte n = 0;
  for (byte s = 1; s < sectorCount(); s++) {
    byte block = (s < 32) ? (s * 4) : (128 + (s - 32) * 16);
    byte content[16];
    bool readOk = false, writeOk = false;
    bool authOk = probeBlock(block, content, &readOk, &writeOk);
    memcpy(res[n].key, g_foundKey.keyByte, 6);
    res[n].flags = (authOk ? SCAN_AUTH : 0) | (g_foundKeyIsB ? SCAN_KEYB : 0)
                 | (readOk ? SCAN_READ : 0) | (writeOk ? SCAN_WRITE : 0);
    n++;
    sendProgress(s, sectorCount() - 1);
  }

  mfrc522.PICC_HaltA();
  resetAuth();
  jBegin(SP_ST_SCAN);
  jUid(uid);
  jStr(SP_KEY_TYPE, typeName(uid.sak));
  jArr(SP_KEY_SECTORS);
  for (byte i = 0; i < n; i++) {
    const bool authOk = res[i].flags & SCAN_AUTH;
    jSep(); jOpen('{');
    jInt(SP_KEY_SECTOR, i + 1);
    if (authOk) jHex(SP_KEY_KEY, res[i].key, 6);
    else jStr(SP_KEY_KEY, "-");
    jStr(SP_KEY_SLOT, authOk ? ((res[i].flags & SCAN_KEYB) ? "B" : "A") : "-");
    jBool(SP_KEY_READ, res[i].flags & SCAN_READ);
    jBool(SP_KEY_WRITE, res[i].flags & SCAN_WRITE);
    jClose('}');
  }
  jClose(']');
  jEnd();
}

// ---------------------------------------------------------------------------
// NTAG213/215/216 (NXP-Datenblatt Rev. 3.2)
// ---------------------------------------------------------------------------
// out may be hex itself: byte i overwrites chars i/2
static bool parseHex(const char *hex, byte *out, size_t len) {
  if (hex == nullptr || strlen(hex) != len * 2) return false;
  for (size_t i = 0; i < len; i++) {
    int hi = hexVal(hex[2 * i]), lo = hexVal(hex[2 * i + 1]);
    if (hi < 0 || lo < 0) return false;
    out[i] = (byte)((hi << 4) | lo);
  }
  return true;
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

static const NtagModel *ntagFail(const char *code, const __FlashStringHelper *msg, bool withTag = false) {
  sendError(code, msg, withTag);
  mfrc522.PICC_HaltA();
  return nullptr;
}

// Gemeinsamer Start: Tag, Modell, UID-Abgleich, Passwort
static const NtagModel *ntagBegin(bool needUid, bool needPwd) {
  const char *pwdHex = reqStr(RK_PWD);
  const char *uid = reqStr(RK_UID);
  byte pwd[4];
  bool hasPwd = strlen(pwdHex) > 0;
  if (hasPwd && !parseHex(pwdHex, pwd, 4)) { sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid password (expected 8 hex characters)")); return nullptr; }
  if (needPwd && !hasPwd) { sendError(SP_ERR_MISSING_ARGUMENT, F("Password required")); return nullptr; }
  if (needUid && strlen(uid) == 0) { sendError(SP_ERR_MISSING_ARGUMENT, F("UID required")); return nullptr; }
  if (!waitForCard(g_cardTimeoutMs)) { sendError(SP_ERR_NO_TAG, F("No tag detected (timeout)")); return nullptr; }

  const NtagModel *m = nullptr;
  if (mfrc522.PICC_GetType(mfrc522.uid.sak) == MFRC522::PICC_TYPE_MIFARE_UL) m = ntagDetect();
  if (!m) return ntagFail(SP_ERR_WRONG_TAG, F("Not an NTAG213/215/216 tag"), true);
  if (strlen(uid) > 0 && !uidMatches(uid)) return ntagFail(SP_ERR_TAG_MISMATCH, F("Another tag is on the reader"), true);
  byte pack[2];
  if (hasPwd && !ntagAuth(pwd, pack)) return ntagFail(SP_ERR_AUTH_FAILED, F("Password authentication failed"));
  return m;
}

static void sendNtagOk(const NtagModel *m) {
  jBegin(SP_ST_OK);
  jUid(mfrc522.uid);
  jStr(SP_KEY_TYPE, m->name);
  jEnd();
  mfrc522.PICC_HaltA();
}

static void handleNtagRead() {
  const NtagModel *m = ntagBegin(false, false);
  if (!m) return;
  byte head[16];   // Seiten 0-3: UID, statische Sperre, CC
  byte cfg[16];    // dynamische Sperre, CFG0, CFG1, PWD
  byte *user = (byte *)g_line; // request no longer needed
  int userPages = m->lastUser - 3;
  if (!ntagReadPages(0, 4, head) || !ntagReadPages(4, userPages, user)
      || !ntagReadPages(m->dynLock, 4, cfg)) {
    ntagFail(SP_ERR_READ_FAILED, F("Read failed (tag password-protected for reading?)"));
    return;
  }
  byte lock[5] = { head[10], head[11], cfg[0], cfg[1], cfg[2] };

  jBegin(SP_ST_NTAG);
  jUid(mfrc522.uid);
  jStr(SP_KEY_TYPE, m->name);
  jInt(SP_KEY_PAGES, m->cfg0 + 4);
  jHex(SP_KEY_CC, head + 12, 4);
  jHex(SP_KEY_LOCK, lock, sizeof(lock));
  jInt(SP_KEY_AUTH0, cfg[7]);
  jInt(SP_KEY_ACCESS, cfg[8]);
  jHex(SP_KEY_DATA, user, userPages * 4);
  jEnd();
  mfrc522.PICC_HaltA();
}

// Schreibt ab Seite 3 (CC) bis zur letzten Nutzerseite, prueft danach
static void handleNtagWrite() {
  char *hex = (char *)reqStr(RK_DATA);
  int page = reqInt(RK_PAGE, -1);
  size_t len = strlen(hex) / 2;
  byte *data = (byte *)hex; // decoded in place
  if (len == 0 || len % 4 != 0 || len > (size_t)NTAG_MAX_BYTES || !parseHex(hex, data, len)) {
    sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid data (hex, multiple of 4 bytes)"));
    return;
  }
  const NtagModel *m = ntagBegin(false, false);
  if (!m) return;
  int pages = len / 4;
  if (page < 3 || page + pages - 1 > m->lastUser) {
    errorBegin(SP_ERR_INVALID_ARGUMENT);
    g_out->print(F("Page range outside the user memory of the "));
    g_out->print(m->name);
    errorEnd(false);
    mfrc522.PICC_HaltA();
    return;
  }
  for (int i = 0; i < pages; i++) {
    if (!ntagWritePage(page + i, data + i * 4)) {
      sendErrorNum(SP_ERR_WRITE_FAILED, F("Write failed at page "), page + i, F(" (write-protected or locked?)"));
      mfrc522.PICC_HaltA();
      return;
    }
  }
  for (int i = 0; i < pages; i += 4) {
    byte back[16];
    int n = (pages - i < 4) ? (pages - i) : 4;
    if (!ntagReadPages(page + i, n, back)) { ntagFail(SP_ERR_READ_FAILED, F("Read-back failed")); return; }
    for (int j = 0; j < n * 4; j++) {
      byte want = data[i * 4 + j];
      // CC-Bits werden verodert (OTP)
      bool ok = (page + i + j / 4 == 3) ? ((back[j] & want) == want) : (back[j] == want);
      if (!ok) {
        sendErrorNum(SP_ERR_VERIFY_FAILED, F("Verification failed at page "), page + i + j / 4);
        mfrc522.PICC_HaltA();
        return;
      }
    }
  }
  jBegin(SP_ST_OK);
  jUid(mfrc522.uid);
  jStr(SP_KEY_TYPE, m->name);
  jInt(SP_KEY_BYTES, (int)len);
  jEnd();
  mfrc522.PICC_HaltA();
}

// PWD und PACK zuerst, AUTH0 zuletzt (Datenblatt 8.8)
static void handleNtagProtect() {
  byte newPwd[4], pack[2];
  int auth0 = reqInt(RK_AUTH0, -1);
  if (!parseHex(reqStr(RK_NEWPWD), newPwd, 4) || !parseHex(reqStr(RK_PACK), pack, 2)
      || auth0 < 0 || auth0 > 255) {
    sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid newpwd, pack or auth0"));
    return;
  }
  const NtagModel *m = ntagBegin(false, false);
  if (!m) return;
  byte cfg[8]; // CFG0, CFG1
  if (!ntagReadPages(m->cfg0, 2, cfg)) { ntagFail(SP_ERR_READ_FAILED, F("Reading the configuration failed")); return; }
  if (cfg[4] & NTAG_ACCESS_CFGLCK) { ntagFail(SP_ERR_LOCKED, F("Configuration is permanently locked (CFGLCK)")); return; }

  byte packPage[4] = { pack[0], pack[1], 0, 0 };
  byte cfg1[4] = { (byte)(cfg[4] & ~NTAG_ACCESS_PROT), 0, 0, 0 };
  byte cfg0[4] = { cfg[0], 0, cfg[2], (byte)auth0 };
  if (!ntagWritePage(m->cfg0 + 2, newPwd) || !ntagWritePage(m->cfg0 + 3, packPage)
      || !ntagWritePage(m->cfg0 + 1, cfg1) || !ntagWritePage(m->cfg0, cfg0)) {
    ntagFail(SP_ERR_WRITE_FAILED, F("Writing the configuration failed (wrong password?)"));
    return;
  }
  // Pruefen: neu anwaehlen, Passwort und PACK testen
  byte answer[2];
  if (!reselectCard() || !ntagAuth(newPwd, answer) || answer[0] != pack[0] || answer[1] != pack[1]) {
    ntagFail(SP_ERR_VERIFY_FAILED, F("Verification of the new password failed"));
    return;
  }
  sendNtagOk(m);
}

static void handleNtagUnprotect() {
  const NtagModel *m = ntagBegin(false, true);
  if (!m) return;
  byte cfg[4];
  if (!ntagReadPages(m->cfg0, 1, cfg)) { ntagFail(SP_ERR_READ_FAILED, F("Reading the configuration failed")); return; }
  byte cfg0[4] = { cfg[0], 0, cfg[2], 0xFF };
  if (!ntagWritePage(m->cfg0, cfg0)) {
    ntagFail(SP_ERR_WRITE_FAILED, F("Writing the configuration failed (configuration locked?)"));
    return;
  }
  sendNtagOk(m);
}

// Dauerhaft: CC schreibgeschuetzt, Sperrbits, CFGLCK
static void handleNtagLock() {
  const NtagModel *m = ntagBegin(true, false);
  if (!m) return;
  byte cfg[8];
  if (!ntagReadPages(m->cfg0, 2, cfg)) { ntagFail(SP_ERR_READ_FAILED, F("Reading the configuration failed")); return; }
  static const byte ccReadOnly[4] = { 0, 0, 0, 0x0F };
  static const byte staticLock[4] = { 0, 0, 0xFF, 0xFF };
  byte dynLock[4] = { m->dynBits[0], m->dynBits[1], m->dynBits[2], 0 };
  byte cfg1[4] = { (byte)(cfg[4] | NTAG_ACCESS_CFGLCK), 0, 0, 0 };
  if (!ntagWritePage(3, ccReadOnly) || !ntagWritePage(m->dynLock, dynLock)
      || !ntagWritePage(m->cfg0 + 1, cfg1) || !ntagWritePage(2, staticLock)) {
    ntagFail(SP_ERR_WRITE_FAILED, F("Locking failed (password protected?)"));
    return;
  }
  byte head[16], dyn[4];
  if (!ntagReadPages(0, 4, head) || !ntagReadPages(m->dynLock, 1, dyn)
      || head[10] != 0xFF || head[11] != 0xFF || (head[15] & 0x0F) != 0x0F
      || dyn[0] != m->dynBits[0] || dyn[1] != m->dynBits[1] || dyn[2] != m->dynBits[2]) {
    ntagFail(SP_ERR_VERIFY_FAILED, F("Verification of the lock bits failed"));
    return;
  }
  sendNtagOk(m);
}

// ---------------------------------------------------------------------------
// Bambu-Lab-Tags
// ---------------------------------------------------------------------------
// Sends the error reply itself
static bool readBambuBlocks(byte keys[16][6], byte dump[64][16]) {
  for (byte s = 0; s < 16; s++) {
    MFRC522::MIFARE_Key k;
    memcpy(k.keyByte, keys[s], 6);
    bool authed = authWithKey(s * 4, k);
    if (!authed && reselectCard()) authed = authWithKey(s * 4, k);
    if (!authed) {
      // Code stays read_failed, PROTOCOL.md compatibility
      resetAuth();
      sendErrorNum(SP_ERR_READ_FAILED, F("Bambu key not accepted at sector "), s, F(" (not an original Bambu tag?)"));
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
        sendErrorNum(SP_ERR_READ_FAILED, F("Read error at block "), addr, F(" (sector "), s, F(")"));
        return false;
      }
      memcpy(dump[addr], buf, 16);
    }
    resetAuth();
    sendProgress(s + 1, 16);
  }
  return true;
}

static void handleBambuKdf() {
  const char *uidHex = reqStr(RK_UID);
  const size_t hexLen = strlen(uidHex);
  byte uid[16];
  // Mehr als 16 Bytes wuerden uid ueberschreiben
  if (hexLen < 4 || hexLen > 2 * sizeof(uid) || hexLen % 2 != 0) {
    sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid UID"));
    return;
  }
  size_t uidLen = hexLen / 2;
  if (!parseHex(uidHex, uid, uidLen)) { sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid UID")); return; }
  byte keys[16][6];
  deriveBambuKeys(uid, uidLen, keys);
  jBegin(SP_ST_BAMBU_KDF);
  jStr(SP_KEY_UID, uidHex);
  jArr(SP_KEY_KEYS);
  for (int i = 0; i < 16; i++) jItemHex(keys[i], 6);
  jClose(']');
  jEnd();
}

static void handleBambuRead() {
  if (!waitForCard(g_cardTimeoutMs)) { sendError(SP_ERR_NO_TAG, F("No tag detected (timeout)")); return; }
  if (!isMifareClassic()) { sendError(SP_ERR_WRONG_TAG, F("Not a MIFARE Classic tag"), true); mfrc522.PICC_HaltA(); resetAuth(); return; }

  byte keys[16][6];
  deriveBambuKeys(mfrc522.uid.uidByte, mfrc522.uid.size, keys);

  byte (*dump)[16] = (byte (*)[16])g_line;
  if (!readBambuBlocks(keys, dump)) {
    mfrc522.PICC_HaltA();
    return;
  }

  mfrc522.PICC_HaltA();
  resetAuth();

  jBegin(SP_ST_BAMBU);
  jUid(mfrc522.uid);
  jArr(SP_KEY_BLOCKS);
  for (int i = 0; i < 64; i++) jItemHex(dump[i], 16);
  jClose(']');
  jEnd();
}

// Schreibt 64 Bloecke (Hex-String, 2048 Zeichen).
//   keepuid=false: kompletter Klon auf blankes Magic-CUID-Tag:
//     Block 0 (UID) zuerst mit Transport-Key schreiben, dann Karte neu
//     anwaehlen (neue UID!), Keys ableiten und alle Bloecke schreiben.
//   keepuid=true: nur Datenbloecke; Bambu-Trailer sperren das Schreiben.
static void handleBambuWrite() {
  const char *blocksHex = reqStr(RK_BLOCKS);
  bool keepUid = reqBool(RK_KEEPUID, false);

  if (strlen(blocksHex) != 2048) { sendError(SP_ERR_INVALID_ARGUMENT, F("Expected 64 blocks as 2048 hex characters")); return; }

  byte (*dump)[16] = (byte (*)[16])blocksHex; // decoded in place
  if (!parseHex(blocksHex, dump[0], 1024)) { sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid hex data")); return; }

  if (!waitForCard(g_cardTimeoutMs)) { sendError(SP_ERR_NO_TAG, F("No tag detected (timeout)")); return; }
  if (!isMifareClassic()) { sendError(SP_ERR_WRONG_TAG, F("Not a MIFARE Classic tag"), true); mfrc522.PICC_HaltA(); resetAuth(); return; }
  if (mfrc522.PICC_GetType(mfrc522.uid.sak) != MFRC522::PICC_TYPE_MIFARE_1K) {
    sendError(SP_ERR_WRONG_TAG, F("A Bambu clone needs a MIFARE Classic 1K tag"), true);
    mfrc522.PICC_HaltA(); resetAuth();
    return;
  }

  if (!keepUid) {
    // Block 0 (neue UID) auf blankes Magic-Tag schreiben
    MFRC522::MIFARE_Key transport;
    for (byte i = 0; i < 6; i++) transport.keyByte[i] = 0xFF;
    if (!authWithKey(0, transport) && !(reselectCard() && authWithKey(0, transport))) {
      sendError(SP_ERR_WRONG_TAG, F("Target tag has no transport key - a full clone needs a blank Magic CUID card (Gen 2)"), true);
      mfrc522.PICC_HaltA(); resetAuth();
      return;
    }
    if (mfrc522.MIFARE_Write(0, dump[0], 16) != MFRC522::STATUS_OK) {
      sendError(SP_ERR_WRONG_TAG, F("Block 0 (UID) could not be written - the target is not a Magic CUID card"), true);
      mfrc522.PICC_HaltA(); resetAuth();
      return;
    }
    resetAuth();
    if (!reselectCard()) { sendError(SP_ERR_TAG_LOST, F("Card not reachable after the UID change")); return; }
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
      sendErrorNum(SP_ERR_AUTH_FAILED, F("Authentication failed at sector "), s);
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
        sendErrorNum(SP_ERR_WRITE_FAILED, F("Write error at block "), addr, F(" (sector "), s, F(")"));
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

  jBegin(SP_ST_OK);
  jUid(mfrc522.uid);
  jStr(SP_KEY_MODE, keepUid ? SP_MODE_DATA : SP_MODE_CLONE);
  jEnd();
}

// ---------------------------------------------------------------------------
// Protocol 4: select, mfcread, mfcwrite, raw, field
// ---------------------------------------------------------------------------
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
  if (!found) { sendError(SP_ERR_NO_TAG, F("No tag detected (timeout)")); return; }

  const MFRC522::Uid uid = mfrc522.uid;
  bool type2 = (uid.sak & 0x7F) == 0x00;
  bool classic = isMifareClassic();
  // Results first, the reply comes last
  byte getver[8];
  bool hasGetver = false;
  if (type2) {
    byte cmd = NTAG_GET_VERSION;
    hasGetver = ntagTransceive(&cmd, 1, getver, sizeof(getver));
  }
  const char *magic[9];
  byte magicCount = 0;
  byte rx[24];
  byte ats[24];
  int atsLen = 0;

  // Gen1 backdoor, without select
  fieldReset();
  if (probeAck(0x40, 7)) {
    magic[magicCount++] = probeAck(0x43, 0) ? SP_MAGIC_GEN1A : SP_MAGIC_GEN1B;
    static const byte readCfg[] = { 0xE0, 0x00 };
    if (probeFrame(readCfg, 2, rx, sizeof(rx)) > 1) magic[magicCount++] = SP_MAGIC_USCUID;
  }
  // Gen4 GTU: CC instead of C6
  fieldReset();
  if (selectCard()) {
    static const byte gtuVersion[] = { 0xCF, 0x00, 0x00, 0x00, 0x00, 0xCC };
    if (probeFrame(gtuVersion, sizeof(gtuVersion), rx, sizeof(rx)) >= 1) magic[magicCount++] = SP_MAGIC_GEN4GTU;
  }
  // RATS: write-once UID and known Gen 2 ATS
  bool gen2 = false;
  fieldReset();
  if (selectCard()) {
    static const byte unfused[] = { 0xAA, 0x55, 0xC3, 0x96 };
    if (mfrc522.uid.size == 4 && memcmp(mfrc522.uid.uidByte, unfused, 4) == 0) magic[magicCount++] = SP_MAGIC_FUID;
    static const byte rats[] = { 0xE0, 0x50 };
    int n = probeFrame(rats, 2, rx, sizeof(rx));
    if (n > 0) {
      memcpy(ats, rx, n);
      atsLen = n;
      for (const KnownAts &k : GEN2_ATS)
        if (n >= k.len && memcmp(rx, k.ats, k.len) == 0) gen2 = true;
    }
  }
  if (type2) {
    fieldReset();
    static const byte readF0[] = { 0x30, 0xF0 };
    if (selectCard() && probeFrame(readF0, 2, rx, sizeof(rx)) == 16) magic[magicCount++] = SP_MAGIC_NTAG21X;
  }
  if (classic) {
    static const byte read0[] = { 0x30, 0x00 };
    fieldReset();
    if (selectCard() && probeFrame(read0, 2, rx, sizeof(rx)) == 16) magic[magicCount++] = SP_MAGIC_GEN3;
    static const byte gdmAuth[] = { 0x80, 0x00 };
    fieldReset();
    if (selectCard()) {
      byte nonce[8], len = sizeof(nonce), bits = 0;
      byte tx[4] = { gdmAuth[0], gdmAuth[1], 0, 0 };
      if (mfrc522.PCD_CalculateCRC(tx, 2, tx + 2) == MFRC522::STATUS_OK
          && rawTransceive(tx, 4, 0, nonce, &len, &bits, PROBE_MS) && len == 4)
        magic[magicCount++] = SP_MAGIC_GDM;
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
  if (gen2) magic[magicCount++] = SP_MAGIC_GEN2;
  resetAuth();
  fieldReset();

  jBegin(SP_ST_OK);
  jUid(uid);
  byte atqaMsbFirst[2] = { atqa[1], atqa[0] };
  jHex(SP_KEY_ATQA, atqaMsbFirst, 2);
  jHex(SP_KEY_SAK, &uid.sak, 1);
  jStr(SP_KEY_TYPE, typeName(uid.sak));
  if (hasGetver) jHex(SP_KEY_GETVER, getver, sizeof(getver));
  jArr(SP_KEY_MAGIC);
  for (byte i = 0; i < magicCount; i++) jItem(magic[i]);
  jClose(']');
  if (atsLen > 0) jHex(SP_KEY_ATS, ats, atsLen);
  jEnd();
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
static bool mfcBegin(MfcRequest &r, int count) {
  const char *keyHex = reqStr(RK_KEY);
  const char *uid = reqStr(RK_UID);
  if (strlen(keyHex) == 0 || reqIsNull(RK_BLOCK)) { sendError(SP_ERR_MISSING_ARGUMENT, F("block and key required")); return false; }
  if (!parseHex(keyHex, r.key.keyByte, 6)) { sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid key (expected 12 hex characters)")); return false; }
  if (!reqIsInt(RK_BLOCK) || g_req[RK_BLOCK].i < 0 || g_req[RK_BLOCK].i > 255) { sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid block (0-255)")); return false; }
  if (!reqIsNull(RK_KEYB) && !reqIsBool(RK_KEYB)) { sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid keyb (expected true or false)")); return false; }
  r.keyB = reqBool(RK_KEYB, false);
  r.block = g_req[RK_BLOCK].i;
  r.count = count;
  if (!waitForCard(g_cardTimeoutMs)) { sendError(SP_ERR_NO_TAG, F("No tag detected (timeout)")); return false; }
  if (!isMifareClassic()) { sendError(SP_ERR_WRONG_TAG, F("Not a MIFARE Classic tag"), true); mfrc522.PICC_HaltA(); return false; }
  if (strlen(uid) > 0 && !uidMatches(uid)) { sendError(SP_ERR_TAG_MISMATCH, F("Another tag is on the reader"), true); mfrc522.PICC_HaltA(); return false; }
  if (r.block + r.count > mfcBlockCount()) { sendError(SP_ERR_INVALID_ARGUMENT, F("Block range outside the tag"), true); mfrc522.PICC_HaltA(); return false; }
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

static void handleMfcRead() {
  if (reqIsNull(RK_COUNT)) { sendError(SP_ERR_MISSING_ARGUMENT, F("count required")); return; }
  int count = reqInt(RK_COUNT, -1);
  if (count < 1 || count > MFC_MAX_BLOCKS) { sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid count (1-64)")); return; }
  MfcRequest r;
  if (!mfcBegin(r, count)) return;
  byte *out = (byte *)g_line; // request no longer needed
  int total = sectorsIn(r.block, r.count), done = 0;
  for (int i = 0; i < r.count; i++) {
    int b = r.block + i;
    if (i == 0 || sectorOf(b) != sectorOf(b - 1)) {
      if (i > 0) sendProgress(++done, total);
      resetAuth();
      if (!mfcAuth(r, b)) { sendErrorAt(SP_ERR_AUTH_FAILED, F("Authentication failed"), b); mfrc522.PICC_HaltA(); return; }
    }
    byte buf[18]; byte size = sizeof(buf);
    if (mfrc522.MIFARE_Read(b, buf, &size) != MFRC522::STATUS_OK) {
      resetAuth();
      size = sizeof(buf);
      if (!mfcAuth(r, b) || mfrc522.MIFARE_Read(b, buf, &size) != MFRC522::STATUS_OK) {
        sendErrorAt(SP_ERR_READ_FAILED, F("Read failed"), b);
        resetAuth(); mfrc522.PICC_HaltA();
        return;
      }
    }
    memcpy(out + i * 16, buf, 16);
  }
  if (total > 1) sendProgress(total, total);
  resetAuth();
  mfrc522.PICC_HaltA();
  jBegin(SP_ST_OK);
  jUid(mfrc522.uid);
  jStr(SP_KEY_TYPE, tagTypeName());
  jInt(SP_KEY_BLOCK, r.block);
  jHex(SP_KEY_DATA, out, r.count * 16);
  jEnd();
}

// Half WRITE: ACK means writable, never sends data
static void handleMfcWProbe() {
  MfcRequest r;
  if (!mfcBegin(r, 1)) return;
  if (!mfcAuth(r, r.block)) { sendErrorAt(SP_ERR_AUTH_FAILED, F("Authentication failed"), r.block); mfrc522.PICC_HaltA(); return; }
  byte cmd[2] = { 0xA0, (byte)r.block };
  MFRC522::StatusCode st = mfrc522.PCD_MIFARE_Transceive(cmd, 2, false);
  mfrc522.PCD_AntennaOff(); // no data part is ever sent
  resetAuth();
  fieldReset();
  if (st != MFRC522::STATUS_OK && st != MFRC522::STATUS_MIFARE_NACK) {
    sendErrorAt(SP_ERR_TAG_LOST, F("No valid answer to the write probe"), r.block);
    return;
  }
  jBegin(SP_ST_OK);
  jUid(mfrc522.uid);
  jStr(SP_KEY_TYPE, tagTypeName());
  jInt(SP_KEY_BLOCK, r.block);
  jBool(SP_KEY_WRITABLE, st == MFRC522::STATUS_OK);
  jEnd();
}

// Per sector: data blocks, read-back, then trailer
static void handleMfcWrite() {
  char *hex = (char *)reqStr(RK_DATA);
  size_t len = strlen(hex) / 2;
  byte *data = (byte *)hex; // decoded in place
  if (len == 0 || strlen(hex) % 32 != 0 || len > (size_t)MFC_MAX_BLOCKS * 16 || !parseHex(hex, data, len)) {
    sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid data (hex, 1-64 blocks of 16 bytes)"));
    return;
  }
  int count = len / 16;
  // Protocol 6: "block0" allows block 0 alone
  if (!reqIsNull(RK_BLOCK0) && !reqIsBool(RK_BLOCK0)) { sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid block0 (expected true or false)")); return; }
  const bool block0 = reqIsInt(RK_BLOCK) && g_req[RK_BLOCK].i == 0;
  if (block0 && !reqBool(RK_BLOCK0, false)) { sendError(SP_ERR_INVALID_ARGUMENT, F("Block 0 is not written by mfcwrite")); return; }
  if (block0 && count != 1) { sendError(SP_ERR_INVALID_ARGUMENT, F("Block 0 is written alone (one block)")); return; }
  // Proxmark3 hf mf wrbl: wrong BCC bricks Gen 2 cards
  if (block0 && (data[0] ^ data[1] ^ data[2] ^ data[3]) != data[4]) {
    sendErrorAt(SP_ERR_INVALID_ARGUMENT, F("Wrong BCC in block 0 (would make a magic card unusable)"), 0);
    return;
  }
  if (reqIsInt(RK_BLOCK)) {
    for (int i = 0; i < count; i++) {
      int b = g_req[RK_BLOCK].i + i;
      if (isTrailer(b) && !accessBitsValid(data + i * 16)) {
        sendErrorAt(SP_ERR_INVALID_ARGUMENT, F("Inconsistent access bits (would block the sector for good)"), b);
        return;
      }
    }
  }
  MfcRequest r;
  if (!mfcBegin(r, count)) return;
  if (block0 && mfrc522.uid.size != 4) {
    sendError(SP_ERR_WRONG_TAG, F("Block 0 is written only on tags with a 4-byte UID"), true);
    mfrc522.PICC_HaltA();
    return;
  }
  int total = sectorsIn(r.block, r.count), done = 0;
  int i = 0;
  while (i < r.count) {
    int first = r.block + i;
    int end = i;
    while (end < r.count && sectorOf(r.block + end) == sectorOf(first)) end++;
    resetAuth();
    if (!mfcAuth(r, first)) { sendErrorAt(SP_ERR_AUTH_FAILED, F("Authentication failed"), first); mfrc522.PICC_HaltA(); return; }
    int trailer = -1;
    for (int j = i; j < end; j++) {
      int b = r.block + j;
      if (isTrailer(b)) { trailer = j; continue; }
      if (mfrc522.MIFARE_Write(b, data + j * 16, 16) != MFRC522::STATUS_OK) {
        sendErrorAt(SP_ERR_WRITE_FAILED, F("Write failed"), b);
        resetAuth(); mfrc522.PICC_HaltA();
        return;
      }
    }
    for (int j = i; j < end; j++) {
      int b = r.block + j;
      if (j == trailer) continue;
      byte buf[18]; byte size = sizeof(buf);
      if (mfrc522.MIFARE_Read(b, buf, &size) != MFRC522::STATUS_OK || memcmp(buf, data + j * 16, 16) != 0) {
        sendErrorAt(SP_ERR_VERIFY_FAILED, F("Verification failed"), b);
        resetAuth(); mfrc522.PICC_HaltA();
        return;
      }
    }
    if (trailer >= 0 && mfrc522.MIFARE_Write(r.block + trailer, data + trailer * 16, 16) != MFRC522::STATUS_OK) {
      sendErrorAt(SP_ERR_WRITE_FAILED, F("Writing the sector trailer failed"), r.block + trailer);
      resetAuth(); mfrc522.PICC_HaltA();
      return;
    }
    i = end;
    if (total > 1) sendProgress(++done, total);
  }
  resetAuth();
  mfrc522.PICC_HaltA();
  jBegin(SP_ST_OK);
  jUid(mfrc522.uid);
  jStr(SP_KEY_TYPE, tagTypeName());
  jInt(SP_KEY_BYTES, (int)len);
  jEnd();
}

static void handleRaw() {
  const char *hex = reqStr(RK_DATA);
  size_t len = strlen(hex) / 2;
  byte tx[64];
  if (strlen(hex) == 0) { sendError(SP_ERR_MISSING_ARGUMENT, F("data required")); return; }
  if (strlen(hex) % 2 != 0 || len > 62 || !parseHex(hex, tx, len)) { sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid data (hex, 1-62 bytes)")); return; }
  int bits = reqIsNull(RK_BITS) ? 0 : reqInt(RK_BITS, -1);
  if (bits < 0 || bits > 7) { sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid bits (0-7)")); return; }
  if ((!reqIsNull(RK_CRC) && !reqIsBool(RK_CRC)) || (!reqIsNull(RK_WUPA) && !reqIsBool(RK_WUPA))) {
    sendError(SP_ERR_INVALID_ARGUMENT, F("crc and wupa must be true or false"));
    return;
  }
  bool crc = reqBool(RK_CRC, false);
  if (crc && bits != 0) { sendError(SP_ERR_INVALID_ARGUMENT, F("crc needs whole bytes (bits 0)")); return; }
  uint32_t waitMs = reqIsNull(RK_TIMEOUT) ? RAW_DEFAULT_MS : g_cardTimeoutMs;
  if (waitMs > RAW_MAX_MS) waitMs = RAW_MAX_MS;
  mfrc522.PCD_StopCrypto1();
  g_authedSector = 0xFF;
  fieldOn();
  bool wupa = reqBool(RK_WUPA, false);
  if (wupa) {
    mfrc522.PICC_HaltA();
    if (!selectCard()) { sendError(SP_ERR_NO_TAG, F("No tag to select")); return; }
  }
  if (crc) {
    if (mfrc522.PCD_CalculateCRC(tx, len, tx + len) != MFRC522::STATUS_OK) { sendError(SP_ERR_INTERNAL, F("CRC calculation failed")); return; }
    len += 2;
  }
  byte rx[64], rxLen = sizeof(rx), rxBits = 0;
  if (!rawTransceive(tx, len, bits, rx, &rxLen, &rxBits, waitMs)) { sendError(SP_ERR_READ_FAILED, F("Receive error")); return; }
  jBegin(SP_ST_OK);
  jHex(SP_KEY_DATA, rx, rxLen);
  jInt(SP_KEY_BITS, rxBits);
  if (wupa) jUid(mfrc522.uid);
  jEnd();
}

static void handleField() {
  if (reqIsNull(RK_ON)) { sendError(SP_ERR_MISSING_ARGUMENT, F("on required")); return; }
  if (!reqIsBool(RK_ON)) { sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid on (expected true or false)")); return; }
  resetAuth();
  if (reqBool(RK_ON, false)) fieldOn();
  else mfrc522.PCD_AntennaOff();
  jBegin(SP_ST_OK);
  jBool(SP_KEY_ON, fieldIsOn());
  jEnd();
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

  for (SerialIn &in : g_inputs) {
    g_out = in.port;
    jBegin(SP_ST_READY);
    addIdentity();
    jEnd();
  }
  g_out = &UART_PORT;
}

// Events: only "progress" so far
static void handleSubscribe() {
  if (reqIsNull(RK_EVENTS)) { sendError(SP_ERR_MISSING_ARGUMENT, F("events required (list of event names)")); return; }
  if (g_req[RK_EVENTS].t != JT_ARR) { sendError(SP_ERR_INVALID_ARGUMENT, F("events must be a list")); return; }
  bool progress = false;
  // Walk the list again, strings decoded in place
  g_jp = g_req[RK_EVENTS].p + 1;
  g_je = g_req[RK_EVENTS].p + g_req[RK_EVENTS].n - 1;
  for (;;) {
    JVal ev = {};
    if (!jsonValue(&ev, 1)) break;
    if (ev.t == JT_STR && strcmp(ev.p, SP_EV_PROGRESS) == 0) progress = true;
    jsonSkipSpace();
    if (g_jp >= g_je || *g_jp++ != ',') break;
  }
  g_progressOn = progress;
  jBegin(SP_ST_OK);
  jArr(SP_KEY_EVENTS);
  if (g_progressOn) jItem(SP_EV_PROGRESS);
  jClose(']');
  jEnd();
}

// Options valid for every command; false after an error reply
static bool applyOptions() {
  if (!reqIsNull(RK_READER)) {
    if (!reqIsInt(RK_READER)) { sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid reader (expected an integer)")); return false; }
    if (g_req[RK_READER].i != 0) { sendError(SP_ERR_INVALID_ARGUMENT, F("Unknown reader (this device has reader 0 only)")); return false; }
  }
  if (!reqIsNull(RK_TIMEOUT)) {
    int32_t t = reqInt(RK_TIMEOUT, -1);
    if (t < 100 || t > 60000) { sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid timeout (100-60000 ms)")); return false; }
    g_cardTimeoutMs = (uint32_t)t;
  }
  if (!reqIsNull(RK_ENC)) {
    if (g_req[RK_ENC].t != JT_STR) { sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid enc (expected a string)")); return false; }
    if (strcmp(g_req[RK_ENC].p, SP_ENC_HEX) != 0) { sendError(SP_ERR_NOT_SUPPORTED, F("Encoding not supported")); return false; }
  }
  return true;
}

static void handleRequest() {
  if (!parseRequest()) { sendError(SP_ERR_INVALID_JSON, F("Invalid JSON command")); return; }

  const char *cmd = reqStr(RK_CMD);
  if (strlen(cmd) < sizeof(g_reqCmd)) strcpy(g_reqCmd, cmd);
  if (!reqIsNull(RK_ID)) {
    int32_t v = reqInt(RK_ID, 0);
    if (v < 1) { sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid id (expected an integer 1-2147483647)")); return; }
    g_reqId = v;
  }
  if (!applyOptions()) return;

  if (strcmp(cmd, SP_CMD_PING) == 0) {
    jBegin(SP_ST_OK);
    addIdentity();
    jEnd();
  } else if (strcmp(cmd, SP_CMD_SUBSCRIBE) == 0) {
    handleSubscribe();
  } else if (strcmp(cmd, SP_CMD_SCAN) == 0) {
    handleScan();
  } else if (strcmp(cmd, SP_CMD_BAMBU_KDF) == 0) {
    handleBambuKdf();
  } else if (strcmp(cmd, SP_CMD_BAMBU_READ) == 0) {
    handleBambuRead();
  } else if (strcmp(cmd, SP_CMD_BAMBU_WRITE) == 0) {
    handleBambuWrite();
  } else if (strcmp(cmd, SP_CMD_NTAG_READ) == 0) {
    handleNtagRead();
  } else if (strcmp(cmd, SP_CMD_NTAG_WRITE) == 0) {
    handleNtagWrite();
  } else if (strcmp(cmd, SP_CMD_NTAG_PROTECT) == 0) {
    handleNtagProtect();
  } else if (strcmp(cmd, SP_CMD_NTAG_UNPROTECT) == 0) {
    handleNtagUnprotect();
  } else if (strcmp(cmd, SP_CMD_NTAG_LOCK) == 0) {
    handleNtagLock();
  } else if (strcmp(cmd, SP_CMD_SELECT) == 0) {
    handleSelect();
  } else if (strcmp(cmd, SP_CMD_MFC_READ) == 0) {
    handleMfcRead();
  } else if (strcmp(cmd, SP_CMD_MFC_WRITE) == 0) {
    handleMfcWrite();
  } else if (strcmp(cmd, SP_CMD_RAW) == 0) {
    handleRaw();
  } else if (strcmp(cmd, SP_CMD_FIELD) == 0) {
    handleField();
  } else if (strcmp(cmd, SP_CMD_MFC_WPROBE) == 0) {
    handleMfcWProbe();
  } else {
    sendError(SP_ERR_UNKNOWN_COMMAND, F("Unknown command"));
  }
}

void loop() {
  LineResult r = readLine();
  if (r == LINE_NONE) { delay(10); return; }

  g_inRequest = true;
  g_reqId = 0;
  g_reqCmd[0] = '\0';
  g_cardTimeoutMs = CARD_TIMEOUT_MS;
  if (r == LINE_TOO_LONG) sendError(SP_ERR_LINE_TOO_LONG, F("Line too long"));
  else handleRequest();
  g_inRequest = false;
}
