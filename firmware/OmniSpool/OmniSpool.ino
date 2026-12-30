// OmniSpool reader firmware: serial bridge to the app
// JSON lines, 115200 baud: ../PROTOCOL.md
// Names: library OmniSpoolProtocol
// Boards and pins: ../../docs/hardware
// 5 V boards: level shifter for the RC522
// Other platforms: ../README.md
//
// RAM: one line buffer per port
// It holds the request, then the reply data
// Requests are parsed in place
// Replies are written directly to the port
//
// Reader drivers: ../libraries/OmniSpoolReaders
// Found on 32-bit boards: MFRC522 on I2C (0x28)
// Also PN532 on SPI or I2C (0x24)
// Also CLRC663 on SPI or I2C (0x28-0x2B)
// PN5180, PN7150, PN7160: only by cfgset
// cfgset sets the pins of all of them

#include <Arduino.h>
#include <SPI.h>
#ifdef OMNISPOOL_BOARD_ES3C40P
// SPI3 for the reader, the display uses SPI2
static SPIClass g_spi3(HSPI);
#define SPI g_spi3
#endif
#include <OmniSpoolProtocol.h>
#include <OsrMfrc522.h>
#include <OsrSpiBus.h>
// 8-bit AVR: flash full, RC522 on SPI only
#if !defined(ARDUINO_ARCH_AVR) && !defined(ARDUINO_ARCH_MEGAAVR)
#define WITH_CFG 1
#include <OsrI2cBus.h>
#include <OsrPn532Bus.h>
#include <OsrClrc663.h>
#include <OsrClrc663Bus.h>
#include <OsrPn5180.h>
#include <OsrPn5180Bus.h>
#include <OsrPn71xx.h>
#include <OsrPn71xxBus.h>
#include <OsrSt25r3916.h>
#include <OsrSt25r3916Bus.h>
#include <OsrI15.h>
#endif

// Toolhead boards: one image each (FQBN+define)
// OMNI_LOW: driven low (heater MOSFET gates)
#if defined(OMNISPOOL_BOARD_SB2040_V3)   // Mellow Fly SB2040 (Pro) V3
#define OMNI_BOARD "rp2040_mellow_sb2040_v3"
#define OMNI_NO_SPI  // SPI lines carry 100 nF
#define SS_PIN  -1
#define RST_PIN -1
#define OMNI_SDA 6   // JP12-3
#define OMNI_SCL 7   // JP12-2
#define OMNI_LOW { 23 }       // heater
#define UART_PORT Serial      // USB CDC
#elif defined(OMNISPOOL_BOARD_SB2040_V1)   // Mellow Fly SB2040 V1/V2/Pro
#define OMNI_BOARD "rp2040_mellow_sb2040_v1"
#define OMNI_NO_SPI
#define SS_PIN  -1
#define RST_PIN -1
#define OMNI_SDA 16  // JP7-2
#define OMNI_SCL 17  // JP7-1
#define OMNI_LOW { 6 }        // heater
#define UART_PORT Serial      // USB CDC
#elif defined(OMNISPOOL_BOARD_SHT36_V3)    // Mellow Fly SHT36 V3
#define OMNI_BOARD "rp2040_mellow_sht36_v3"
#define OMNI_NO_SPI
#define SS_PIN  -1
#define RST_PIN -1
#define OMNI_SDA 18  // CN2-3
#define OMNI_SCL 19  // CN2-2
#define OMNI_LOW { 23 }       // heater
#define UART_PORT Serial      // USB CDC
#elif defined(OMNISPOOL_BOARD_NITEHAWK_SB_V1) // LDO Nitehawk-SB V1
#define OMNI_BOARD "rp2040_ldo_nitehawk_sb_v1"
#define OMNI_NO_SPI
#define SS_PIN  -1
#define RST_PIN -1
#define OMNI_SDA 2   // IO port pad SU
#define OMNI_SCL 3   // IO port pad FS
#define OMNI_LOW { 9 }        // heater
#define UART_PORT Serial      // USB CDC
#elif defined(OMNISPOOL_BOARD_SB2209_USB)  // BTT EBB SB2209 USB
#define OMNI_BOARD "rp2040_btt_sb2209_usb"
#define OMNI_NO_SPI
#define SS_PIN  -1
#define RST_PIN -1
#define OMNI_SDA 28  // P9-4, via TXS0102
#define OMNI_SCL 29  // P9-3, via TXS0102
#define OMNI_LOW { 7 }        // heater
#define UART_PORT Serial      // USB CDC
#elif defined(OMNISPOOL_BOARD_MKS_THR)     // MKS THR36/THR42, pads
#define OMNI_BOARD "rp2040_mks_thr"
#define SS_PIN  17   // T2
#define RST_PIN 22   // T5
#define OMNI_SCK 18  // T3
#define OMNI_MISO 16 // T1
#define OMNI_MOSI 19 // T4
#define OMNI_SDA 22  // T5
#define OMNI_SCL 23  // T6
#define OMNI_LOW { 0 }        // heater
#define UART_PORT Serial      // USB CDC
#elif defined(OMNISPOOL_BOARD_ES3C40P)     // LCDWIKI ES3C40P, ESP32-S3 N16R8
#if !defined(CONFIG_IDF_TARGET_ESP32S3) || !ARDUINO_USB_MODE
#error "ES3C40P: use the FQBN from cmake/firmware.cmake"
#endif
#define OMNI_BOARD "esp32s3_lcdwiki_es3c40p" // sent as board
#define FW_VERSION_ESP32S3_LCDWIKI_ES3C40P 1059 // own count
#define OMNI_FW_VERSION FW_VERSION_ESP32S3_LCDWIKI_ES3C40P
#define OMNI_NO_PN5180    // no pins left for BUSY, RST
#define OMNI_SHARED_WIRE  // touch and codec share it
#define SS_PIN  21   // header with IO2, IO3, IO14, IO21
#define RST_PIN -1
#define OMNI_SCK 14
#define OMNI_MISO 3
#define OMNI_MOSI 2
#define OMNI_SDA 16  // IIC_SDA, also touch and codec
#define OMNI_SCL 15  // IIC_SCL
#define OMNI_PINS { 2, 3, 14, 21 } // free header pins
#define OMNI_I2C_TAKEN { 0x18, 0x38 } // ES8311 codec, FT6336U touch
#define OMNI_DISPLAY               // OmniSpoolDevice: screen and touch
#define UART_PORT Serial0          // P2 header, TXD0/RXD0
#include <hal/usb_serial_jtag_ll.h>
#define USB_PORT HWCDCSerial       // Type-C, USB-Serial/JTAG
#if !ARDUINO_USB_CDC_ON_BOOT
HWCDC HWCDCSerial;                 // core defines it only with CDC on boot
#endif
#elif defined(ESP8266)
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
#include <hal/usb_serial_jtag_ll.h>
#define USB_PORT HWCDCSerial // USB-Serial/JTAG next to UART0
#if !ARDUINO_USB_CDC_ON_BOOT
HWCDC HWCDCSerial;           // core defines it only with CDC on boot
#endif
#endif
#elif defined(ARDUINO_ARCH_RP2040)
#define SS_PIN  PIN_SPI0_SS // GP17, core default
#define RST_PIN 20
#define UART_PORT Serial    // USB CDC
#elif defined(ARDUINO_AVR_MEGA2560)
#define SS_PIN  53   // MFRC522 library pin table
#define RST_PIN 5
#define UART_PORT Serial
#elif defined(ARDUINO_ARCH_AVR) || defined(ARDUINO_ARCH_MEGAAVR) || \
    defined(ARDUINO_ARCH_RENESAS_UNO)
#define SS_PIN  10   // Uno layout, also Leonardo
#define RST_PIN 9
#define UART_PORT Serial
#else
#error "Unsupported platform"
#endif
#if defined(OMNI_DISPLAY)
#include <OmniSpoolDevice.h>
#endif
#if defined(ARDUINO_ARCH_ESP32) || defined(ESP8266)
#define WITH_UPDATE 1 // boards that may need a boot button else
#include <OmniSpoolUpdate.h>
#include <OscOnline.h>
#include <OsuStation.h>
#if defined(OSU_STATION)
#define WITH_WIFI 1 // joins the network, not the screens
#endif
#if defined(OSU_WIFI)
#define WITH_NET 1 // apps in the network
#include <OsuNet.h>
#endif
#endif
#if defined(OMNI_LOW)
static const int8_t g_low[] = OMNI_LOW;
#endif
#if defined(OMNI_BOARD)
static const char BOARD_ID[] PROGMEM = OMNI_BOARD; // sent as "board"
#endif
#if defined(OMNI_PINS)
static const int8_t g_pins[] = OMNI_PINS;
#endif
#if defined(OMNI_I2C_TAKEN)
static const uint8_t g_i2cTaken[] = OMNI_I2C_TAKEN;
#endif
#if defined(OMNI_SHARED_WIRE) && !(defined(ARDUINO_ARCH_ESP32) && defined(OMNI_SDA))
#error "OMNI_SHARED_WIRE needs ESP32 and OMNI_SDA"
#endif

static OsrSpiBus g_spiBus(SS_PIN, RST_PIN);
#if WITH_CFG
static OsrI2cBus g_i2cBus(Wire, 0x28, -1); // M5Stack RFID2 address
static OsrPn532Spi g_pnSpi(SS_PIN, RST_PIN);
static OsrPn532I2c g_pnI2c(Wire, -1);
static OsrPn532 g_pn532(&g_pnSpi);
static OsrClrc663Spi g_clSpi(SS_PIN, -1);
static OsrClrc663I2c g_clI2c(Wire, 0x2B, -1);
static OsrClrc663 g_clrc(&g_clSpi);
static OsrPn5180Spi g_p5Spi(SS_PIN, -1, -1);
static OsrPn5180 g_pn5180(&g_p5Spi);
static OsrPn71xxI2c g_ncI2c(Wire, 0x28, -1, -1);
static OsrPn71xxSpi g_ncSpi(SS_PIN, -1, -1);
static OsrPn71xx g_pn71(&g_ncI2c);
static OsrSt25rSpi g_stSpi(SS_PIN, -1);
static OsrSt25rI2c g_stI2c(Wire, -1);
static OsrSt25r3916 g_st25(&g_stSpi);
#endif
static OsrMfrc522 g_mfrc(&g_spiBus);
static OsrReader *rdr = nullptr; // nullptr: no reader chip found
static OsrTag g_tag;               // last selected tag

static const uint32_t CARD_TIMEOUT_MS = 10000;
#if defined(OMNI_FW_VERSION)
static const int FW_VERSION = OMNI_FW_VERSION; // board image: own count
#else
static const int FW_VERSION = 64;
#endif
// Longest request: mfcwrite of one 1K sector
static const size_t MAX_LINE = 300; // announced as "maxline"
#if WITH_UPDATE
// Lines of a running fwupdate: hex blocks
#if defined(ESP8266)
static const size_t UPDATE_BLOCK = 1024;
#else
static const size_t UPDATE_BLOCK = 2048;
#endif
static const size_t UPDATE_LINE = 2 * UPDATE_BLOCK + 140;
#endif
#if WITH_UPDATE && !defined(OMNI_DISPLAY)
static const size_t LINE_BUF = UPDATE_LINE;
#else
static const size_t LINE_BUF = MAX_LINE; // display: fwupdate only from the network
#endif
// Before all functions: Arduino inserts prototypes there
enum LineResult { LINE_NONE, LINE_OK, LINE_TOO_LONG };
enum PiccType : byte { PT_UNKNOWN, PT_MINI, PT_1K, PT_4K, PT_UL };
// One page of a multi-page write
struct NtagStep {
  byte page;
  const byte *data;
};
// mfcread/mfcwrite arguments
struct MfcRequest {
  byte key[6];
  bool keyB;
  int block;
  int count;
};
#if WITH_CFG
// Reader setting (cfgset "reader")
enum ReaderChip : uint8_t {
  CHIP_MFRC522, CHIP_PN532, CHIP_CLRC663, CHIP_PN5180, CHIP_PN7150, CHIP_PN7160, CHIP_ST25R3916
};
struct ReaderCfg {
  bool autoFind;              // default pins: SPI, then I2C
  bool i2c;
  int8_t ss, rst, sda, scl;   // -1: none or core default
  uint8_t addr;
  uint8_t chip;               // ReaderChip
  int8_t busy;                // PN5180 BUSY, PN71xx or ST25R3916 IRQ; -1: none
};
#if defined(OMNI_NO_SPI)
static const ReaderCfg DEFAULT_CFG = { true, true, SS_PIN, RST_PIN, -1, -1, 0x28, CHIP_MFRC522, -1 };
#else
static const ReaderCfg DEFAULT_CFG = { true, false, SS_PIN, RST_PIN, -1, -1, 0x28, CHIP_MFRC522, -1 };
#endif
static ReaderCfg g_cfg = DEFAULT_CFG;
static const char *const CHIP_NAMES[] PROGMEM = { SP_CHIP_MFRC522, SP_CHIP_PN532, SP_CHIP_CLRC663,
                                                  SP_CHIP_PN5180, SP_CHIP_PN7150, SP_CHIP_PN7160,
                                                  SP_CHIP_ST25R3916 };
#endif
// Request keys the firmware reads
enum ReqKey : uint8_t {
  RK_CMD, RK_ID, RK_READER, RK_TIMEOUT, RK_UID, RK_PWD, RK_NEWPWD,
  RK_PACK, RK_AUTH0, RK_DATA, RK_PAGE, RK_BLOCK,
  RK_COUNT, RK_KEY, RK_KEYB, RK_BITS, RK_CRC, RK_WUPA, RK_ON, RK_EVENTS,
  RK_BLOCK0, RK_KEYS, RK_ANYTYPE,
#if WITH_CFG
  RK_END, RK_NAME, RK_VALUE, RK_FLAGS,
#endif
#if WITH_UPDATE
  RK_SIZE, RK_MD5, RK_BAUD, RK_OFFSET,
#endif
#if WITH_WIFI
  RK_SSID, RK_PASSWORD, RK_URL, RK_FW,
#endif
#if WITH_NET
  RK_SALT, RK_ROUNDS, RK_PROOF,
#endif
#if defined(OMNI_DISPLAY)
  RK_INDEX, RK_URL, RK_USER, RK_PASSWORD, RK_PACKED, RK_SHA256,
#endif
  RK_N
};
// JSON value types of a request
enum JType : uint8_t { JT_NONE, JT_STR, JT_INT, JT_NUM, JT_TRUE, JT_FALSE, JT_NULL, JT_ARR, JT_OBJ };
// Request value: string in the line, or integer
struct JVal {
  union { char *p; int32_t i; };
  uint16_t n;
  uint8_t t;
};

static const char *const REQ_KEYS[RK_N] PROGMEM = {
  SP_KEY_CMD, SP_KEY_ID, SP_KEY_READER, SP_KEY_TIMEOUT, SP_KEY_UID,
  SP_KEY_PWD, SP_KEY_NEWPWD, SP_KEY_PACK, SP_KEY_AUTH0, SP_KEY_DATA, SP_KEY_PAGE,
  SP_KEY_BLOCK, SP_KEY_COUNT, SP_KEY_KEY,
  SP_KEY_KEYB, SP_KEY_BITS, SP_KEY_CRC, SP_KEY_WUPA, SP_KEY_ON, SP_KEY_EVENTS,
  SP_KEY_BLOCK0, SP_KEY_KEYS, SP_KEY_ANYTYPE,
#if WITH_CFG
  SP_KEY_END, SP_KEY_NAME, SP_KEY_VALUE, SP_KEY_FLAGS,
#endif
#if WITH_UPDATE
  SP_KEY_SIZE, SP_KEY_MD5, SP_KEY_BAUD, SP_KEY_OFFSET,
#endif
#if WITH_WIFI
  SP_KEY_SSID, SP_KEY_PASSWORD, SP_KEY_URL, SP_KEY_FW,
#endif
#if WITH_NET
  SP_KEY_SALT, SP_KEY_ROUNDS, SP_KEY_PROOF,
#endif
#if defined(OMNI_DISPLAY)
  SP_KEY_INDEX, SP_KEY_URL, SP_KEY_USER, SP_KEY_PASSWORD, SP_KEY_PACKED, SP_KEY_SHA256,
#endif
};

// Commands listed in "cmds"
static const char *const SUPPORTED_CMDS[] PROGMEM = {
  SP_CMD_PING, SP_CMD_SUBSCRIBE, SP_CMD_SCAN, SP_CMD_NTAG_READ, SP_CMD_NTAG_WRITE,
  SP_CMD_NTAG_PROTECT, SP_CMD_NTAG_UNPROTECT, SP_CMD_NTAG_LOCK,
  SP_CMD_SELECT, SP_CMD_MFC_READ, SP_CMD_MFC_WRITE, SP_CMD_RAW, SP_CMD_FIELD,
  SP_CMD_MFC_WPROBE,
#if WITH_CFG
  SP_CMD_CFG_GET, SP_CMD_CFG_SET, SP_CMD_I15_INV, SP_CMD_I15_XFER,
#endif
#if defined(OMNI_DISPLAY)
  SP_CMD_PWD_SAVE, SP_CMD_SPOOL_SAVE, SP_CMD_DATA_GET, SP_CMD_DATA_SAVE,
#endif
#if WITH_UPDATE
  SP_CMD_FW_UPDATE,
#endif
#if WITH_WIFI
  SP_CMD_WIFI_SET, SP_CMD_FW_CHECK, SP_CMD_FW_LOAD,
#endif
#if WITH_NET
  SP_CMD_WIFI_GET, SP_CMD_WIFI_PWD,
#endif
};

// Raw frame wait times
static const uint32_t RAW_DEFAULT_MS = 100;
static const uint32_t RAW_MAX_MS = 1600;   // 16-bit timer at 25 us
static const uint32_t PROBE_MS = 30;
static const byte MFC_MAX_BLOCKS = 64;     // per mfcread/mfcwrite
static const uint8_t JSON_MAX_DEPTH = 10;  // nesting limit of a request

// Context of the request being handled
static bool g_inRequest = false;
static int32_t g_reqId = 0;          // 0: request had no id
static char g_reqCmd[16] = "";
static uint32_t g_cardTimeoutMs = CARD_TIMEOUT_MS;
static bool g_progressOn = false;    // set by "subscribe"
static JVal g_req[RK_N];             // parsed request keys

// NTAG213/215/216 (NXP data sheet Rev. 3.2)
struct NtagModel {
  const char *name; // in flash
  byte storage;     // GET_VERSION byte 6
  byte lastUser;    // last user page
  byte dynLock;     // page of the dynamic lock bytes
  byte cfg0;        // CFG0, then CFG1, PWD, PACK
  byte dynBits[3];  // lock values, RFUI bits stay 0
};

static const char NTAG213_NAME[] PROGMEM = "NTAG213";
static const char NTAG215_NAME[] PROGMEM = "NTAG215";
static const char NTAG216_NAME[] PROGMEM = "NTAG216";
static const NtagModel NTAG_MODELS[3] = {
  { NTAG213_NAME, 0x0F, 0x27, 0x28, 0x29, { 0xFF, 0x0F, 0x3F } },
  { NTAG215_NAME, 0x11, 0x81, 0x82, 0x83, { 0xFF, 0x00, 0x0F } },
  { NTAG216_NAME, 0x13, 0xE1, 0xE2, 0xE3, { 0xFF, 0x3F, 0x7F } },
};

static const byte NTAG_GET_VERSION = 0x60;
static const byte NTAG_PWD_AUTH = 0x1B;
static const byte NTAG_READ_SIG = 0x3C;
static const byte NTAG_ACCESS_PROT = 0x80;
static const byte NTAG_ACCESS_CFGLCK = 0x40;
static const byte NTAG_ACCESS_AUTHLIM = 0x07;
static const int NTAG_MAX_BYTES = 892; // CC + 888 user bytes

// ---------------------------------------------------------------
// Key dictionary for MIFARE Classic tags
// Sources: THIRD_PARTY_NOTICES.md, MIFARE Classic keys
// ---------------------------------------------------------------
static const byte KEY_COUNT = 46;
static const byte KEYS[KEY_COUNT][6] PROGMEM = {
  {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF}, // MIFARE transport key
  {0xA0,0xA1,0xA2,0xA3,0xA4,0xA5}, // MAD
  {0xD3,0xF7,0xD3,0xF7,0xD3,0xF7}, // NDEF (AN1304)
  // Default keys of mfoc, src/mfoc.c:100-109
  {0x00,0x00,0x00,0x00,0x00,0x00},
  {0xB0,0xB1,0xB2,0xB3,0xB4,0xB5},
  {0x4D,0x3A,0x99,0xC3,0x51,0xDD},
  {0x1A,0x98,0x2C,0x7E,0x45,0x9A},
  {0xAA,0xBB,0xCC,0xDD,0xEE,0xFF},
  {0x71,0x4C,0x5C,0x88,0x6E,0x97},
  {0x58,0x7E,0xE5,0xF9,0x35,0x0F},
  {0xA0,0x47,0x8C,0xC3,0x90,0x91},
  {0x53,0x3C,0xB6,0xC7,0x23,0xF6},
  {0x8F,0xD0,0xA4,0xF2,0x56,0xE9},
  // Proxmark3 mfc_default_keys.dic
  {0xB5,0xFF,0x67,0xCB,0xA9,0x51},
  // No source known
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
  // Proxmark3 mfc_default_keys.dic
  {0x01,0x02,0x03,0x04,0x05,0x06},
  {0x12,0x34,0x56,0x78,0x9A,0xBC},
  {0xFC,0x00,0x01,0x87,0x78,0xF7},
  // No source known
  {0x65,0x68,0x70,0x69,0x63,0x75},
};

static byte g_foundKey[6];
static bool g_foundKeyIsB = false;
static bool g_session = false; // authenticated since the last select
static bool g_lost = false;    // no or another tag after a reselect
static OsrSeveral g_several = OSR_ONE; // of the last selection
#if !defined(__AVR__)
static bool g_garbled = false; // a selection had to be repeated
static byte g_missed = 0;      // probes without the tag, per round
// Bad contact: commands left with more tries
static byte g_shaky = 0;
static OsrTag g_lastTag;
static bool g_refused = false; // an NTAG sent an intact NAK
static byte g_refusals = 0;    // of one NTAG step
static byte g_pwd[4];          // NTAG password the tag took
static bool g_loggedIn = false; // with it, in this command
static int g_fitSector = -1;   // opened by the key of this command
#endif

// ---------------------------------------------------------------------------
// Read a serial line
// ---------------------------------------------------------------------------
#if defined(OMNI_DISPLAY)
static const byte BUF_COUNT = 3; // screens as well
#elif defined(USB_PORT)
static const byte BUF_COUNT = 2;
#else
static const byte BUF_COUNT = 1;
#endif
static char g_lineBufs[BUF_COUNT][LINE_BUF + 1];
// Input state per port
struct SerialIn {
  Stream *port;
  char *buf;
  size_t len;
  bool overflow; // drop input until next newline
  size_t limit;  // longest line, more during fwupdate, datasave
#if defined(USB_PORT)
  uint32_t last = 0; // time of the last character
#endif
};
static SerialIn g_inputs[] = {
  {&UART_PORT, g_lineBufs[0], 0, false, MAX_LINE},
#ifdef USB_PORT
  {&USB_PORT, g_lineBufs[1], 0, false, MAX_LINE},
#endif
#if defined(OMNI_DISPLAY)
  {&osd::link(), g_lineBufs[2], 0, false, MAX_LINE},
#endif
#if WITH_NET
  {&osu::net::port(), nullptr, 0, false, MAX_LINE}, // buffer comes with an app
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
#if WITH_NET
    // Endless network data must not stop the rest
    size_t left = in.port == &osu::net::port() ? UPDATE_LINE + 2 : SIZE_MAX;
#endif
#if defined(USB_PORT)
    int ready = 0; // asking for each byte is slow
    bool heard = false;
    for (;;) {
#if WITH_NET
      if (left-- == 0) break;
#endif
      if (ready == 0) ready = in.port->available();
      if (ready <= 0) break;
      ready--;
      heard = true;
#elif WITH_NET
    while (left-- > 0 && in.port->available() > 0) {
#else
    while (in.port->available() > 0) {
#endif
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
      if (in.len >= in.limit) { in.len = 0; in.overflow = true; continue; }
      in.buf[in.len++] = c;
    }
#if defined(USB_PORT)
    if (heard) in.last = millis();
    // The core dropped the end of the line
    if (in.overflow && in.port == &USB_PORT && millis() - in.last > 500) {
      in.overflow = false;
      g_out = in.port;
      return LINE_TOO_LONG;
    }
#endif
  }
  return LINE_NONE;
}

// ---------------------------------------------------------------------------
// JSON request, parsed in place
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
  g_jp++;
  char *start = g_jp, *w = g_jp;
  uint16_t high = 0; // pending UTF-16 high surrogate
  while (g_jp < g_je) {
    char c = *g_jp++;
    if (c == '"') {
      if (keep) { *w = '\0'; *out = start; *len = (uint16_t)(w - start); }
      return true;
    }
    if (c == '\0') return false;
    if (c != '\\') { if (keep) *w++ = c; continue; }
    if (g_jp >= g_je) return false;
    c = *g_jp++;
    if (c == 'u') {
      uint16_t u;
      if (!jsonHex4(u) || u == 0) return false; // 0 would cut the text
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
    // RFC 8259 escapes
    static const char ESC[] = "//\"\"\\\\b\bf\fn\nr\rt\t";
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
  if (p < g_jp && *p == '-') { neg = true; p++; }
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
  for (byte k = 0; k < RK_N; k++) {
    PGM_P rk = (PGM_P)pgm_read_ptr(&REQ_KEYS[k]);
    if (strlen_P(rk) == len && memcmp_P(key, rk, len) == 0) return &g_req[k];
  }
  return nullptr;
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
          if (g_jp >= g_je || *g_jp != '"') return false;
          char *key = nullptr;
          uint16_t keyLen = 0;
          if (!jsonString(&key, &keyLen, depth == 0)) return false;
          jsonSkipSpace();
          if (g_jp >= g_je || *g_jp++ != ':') return false;
          // Members of the request; the last one wins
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
  if (c == '"') {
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

// One object, nothing after it
static bool parseRequest() {
  memset(g_req, 0, sizeof(g_req));
  g_jp = g_reqText;
  g_je = g_reqText + g_reqLen;
  jsonSkipSpace();
  if (g_jp >= g_je || *g_jp != '{') return false;
  if (!jsonValue(nullptr, 0)) return false;
  jsonSkipSpace();
  return g_jp == g_je;
}

static bool reqIsNull(ReqKey k) { return g_req[k].t == JT_NONE || g_req[k].t == JT_NULL; }
static bool reqIsInt(ReqKey k) { return g_req[k].t == JT_INT; }
static bool reqIsBool(ReqKey k) { return g_req[k].t == JT_TRUE || g_req[k].t == JT_FALSE; }
static int32_t reqInt(ReqKey k, int32_t def) { return reqIsInt(k) ? g_req[k].i : def; }
// Pages, blocks, counts: 0-255, else -1
static int reqByte(ReqKey k) { return reqIsInt(k) && (uint32_t)g_req[k].i <= 255 ? (int)g_req[k].i : -1; }
static bool reqBool(ReqKey k, bool def) { return reqIsBool(k) ? g_req[k].t == JT_TRUE : def; }
static const char *reqStr(ReqKey k) { return g_req[k].t == JT_STR ? g_req[k].p : ""; }

// ---------------------------------------------------------------------------
// JSON reply, written directly to the requesting port
// ---------------------------------------------------------------------------
static uint8_t g_jDepth = 0;
static uint16_t g_jFirst = 0; // bit per level: nothing written yet
static const char HEX_DIGITS[] PROGMEM = "0123456789ABCDEF";

static void jSep() {
  uint16_t bit = 1u << g_jDepth;
  if (g_jFirst & bit) g_jFirst &= ~bit;
  else g_out->write(',');
}

static void jOpen(char c) { g_out->write(c); g_jDepth++; g_jFirst |= 1u << g_jDepth; }
static void jClose(char c) { g_jDepth--; g_out->write(c); }

// Short escapes; other controls as \u00XX
static void jQuoteAny(const char *s, bool flash) {
  g_out->write('"');
  for (char c; (c = flash ? (char)pgm_read_byte(s) : *s) != '\0'; s++) {
    static const char ESCAPED[] = "\"\\\b\f\n\r\t";
    const char *esc = strchr(ESCAPED, c);
    if (c != '\0' && esc) {
      static const char LETTERS[] = "\"\\bfnrt";
      g_out->write('\\');
      g_out->write(LETTERS[esc - ESCAPED]);
    } else if ((unsigned char)c < 0x20) {
      g_out->print(F("\\u00"));
      g_out->write(pgm_read_byte(&HEX_DIGITS[(c >> 4) & 0x0F]));
      g_out->write(pgm_read_byte(&HEX_DIGITS[c & 0x0F]));
    } else {
      g_out->write(c);
    }
  }
  g_out->write('"');
}

static void hexOut(const byte *data, size_t len) {
  for (size_t i = 0; i < len; i++) {
    char pair[2] = { (char)pgm_read_byte(&HEX_DIGITS[data[i] >> 4]),
                     (char)pgm_read_byte(&HEX_DIGITS[data[i] & 0x0F]) };
    g_out->write(pair, 2);
  }
}

static void jQuote(const char *s) { jQuoteAny(s, false); }
static void jQuoteP(PGM_P s) { jQuoteAny(s, true); } // string in flash
static void jKey(PGM_P k) { jSep(); jQuoteP(k); g_out->write(':'); }
static void jStr(PGM_P k, const char *v) { jKey(k); jQuote(v); }
static void jStrP(PGM_P k, PGM_P v) { jKey(k); jQuoteP(v); }
static void jInt(PGM_P k, long v) { jKey(k); g_out->print(v); }
static void jBool(PGM_P k, bool v) { jKey(k); g_out->print(v ? F("true") : F("false")); }
static void jHex(PGM_P k, const byte *d, size_t n) { jKey(k); g_out->write('"'); hexOut(d, n); g_out->write('"'); }
static void jArr(PGM_P k) { jKey(k); jOpen('['); }
static void jItem(PGM_P v) { jSep(); jQuoteP(v); }

static void jBegin(const char *status) {
  g_jDepth = 0;
  g_jFirst = 0;
  jOpen('{');
  jStrP(SP_KEY_STATUS, status);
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
// Helpers
// ---------------------------------------------------------------------------
static int hexVal(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

static void jUid(const OsrTag &t) { jHex(SP_KEY_UID, t.uid, t.uidLen); }

// Case-insensitive compare with the tag UID
static bool uidMatches(const char *hex) {
  if (strlen(hex) != (size_t)g_tag.uidLen * 2) return false;
  for (byte i = 0; i < g_tag.uidLen; i++) {
    int hi = hexVal(hex[2 * i]), lo = hexVal(hex[2 * i + 1]);
    if (hi < 0 || lo < 0 || ((hi << 4) | lo) != g_tag.uid[i]) return false;
  }
  return true;
}

// SAK to type (NXP AN10833 Table 6)
static PiccType piccType(byte sak) {
  switch (sak & 0x7F) {
    case 0x09: return PT_MINI;
    case 0x08: return PT_1K;
    case 0x18: return PT_4K;
    case 0x00: return PT_UL;
    default: return PT_UNKNOWN;
  }
}

// Type name, string in flash
static const char *typeName(byte sak) {
  switch (piccType(sak)) {
    case PT_MINI: return PSTR("MIFARE_MINI");
    case PT_1K:   return PSTR("MIFARE_1K");
    case PT_4K:   return PSTR("MIFARE_4K");
    case PT_UL:   return PSTR("ULTRALIGHT_NTAG");
    default: return PSTR("UNKNOWN");
  }
}

static const char *tagTypeName() { return typeName(g_tag.sak); }

static bool classicSak(byte sak) {
  PiccType t = piccType(sak);
  return t == PT_MINI || t == PT_1K || t == PT_4K;
}

static bool isMifareClassic() { return classicSak(g_tag.sak); }

static bool fieldIsOn() { return rdr->fieldIsOn(); }

#if WITH_CFG
// Magic probes need short frames without CRC
static bool fullRaw() {
  return !rdr || (rdr->raw() & (OSR_RAW_BITS | OSR_RAW_NOCRC)) == (OSR_RAW_BITS | OSR_RAW_NOCRC);
}

static PGM_P chipName() {
  if (rdr == &g_pn532) return PSTR("PN532");
  if (rdr == &g_pn5180) return PSTR("PN5180");
  if (rdr == &g_st25) return g_st25.isB() ? PSTR("ST25R3916B") : PSTR("ST25R3916");
  // Model from the chip's reset answer
  if (rdr == &g_pn71)
    return g_pn71.model() == 0x50 ? PSTR("PN7150") : g_pn71.model() == 0x71 ? PSTR("PN7161") : PSTR("PN7160");
  if (rdr != &g_clrc) return PSTR("MFRC522");
  // EEPROM product ID (data sheet Table 37)
  return g_clrc.product() == 0x80 ? PSTR("MFRC630") : g_clrc.product() == 0xC0 ? PSTR("MFRC631") : PSTR("CLRC663");
}
#else
static bool fullRaw() { return true; } // MFRC522 only
static PGM_P chipName() { return PSTR("MFRC522"); }
#endif

// Tags need a few ms to power up
static void fieldOn() {
  if (fieldIsOn()) return;
  rdr->field(true);
  delay(10);
}

static void fieldReset() {
  rdr->field(false);
  delay(10);
  rdr->field(true);
  delay(10);
}

// WUPA also wakes halted tags
static bool selectCard() {
  g_session = false;
#if defined(OMNI_DISPLAY) && defined(OSD_SCRIPT)
  if (osd::isTagAway()) return false;
#endif
  const bool ok = rdr->wakeup(g_tag);
  g_several = rdr->several();
  if (g_several) rdr->halt(); // else no answer to the next WUPA
  return ok;
}

// Display boards: no sound without the tag
static inline void tagWait(bool waits) {
#if defined(OMNI_DISPLAY)
  osd::waitsForTag(waits);
#else
  (void)waits;
#endif
}

static bool isTag(const OsrTag &tag) {
  return g_tag.uidLen == tag.uidLen && memcmp(g_tag.uid, tag.uid, tag.uidLen) == 0;
}

#if WITH_CFG
static bool g_i15 = false; // the field runs with ISO 15693

static bool i15Start() {
  rdr->field(false);
  delay(10);
  const bool on = rdr->i15Field();
  delay(10); // tags ignore the first ms (DS13519 Table 103)
  return on;
}

// An NFC-V tag garbles this search too
static bool isNfcV() {
  if (!rdr->i15()) return false;
  OsrI15Tag tag;
  bool found = false;
  if (i15Start())
    for (byte i = 0; i < 3 && !found; i++) found = osrI15Inventory(*rdr, &tag, 1);
  rdr->field(false);
  delay(10);
  fieldOn();
  return found;
}
#endif

#if defined(__AVR__)
// Many tries: nearing tags answer cut
static bool selectSure(uint16_t = 0) {
  for (byte i = 0; i < 60; i++) {
    if (selectCard()) return true;
    if (g_several != OSR_MAYBE_SEVERAL) return false;
    delay(20);
  }
#else
// One badly placed tag answers cut too
static const uint16_t SEVERAL_MS = 1500;

// Garbled frames are repeated; nearing tags answer cut
// silentMs: how long a tag may miss them
static bool selectSure(uint16_t silentMs = 100) {
  const uint32_t start = millis();
  OsrTag first;
  bool seen = false, cut = false;
  byte lastCut = 0;
  int moved = 0; // cut elsewhere than before
  while (!cut || millis() - start < SEVERAL_MS) {
    if (selectCard()) {
      // One of several may have missed the WUPA
      if (!cut || (seen && isTag(first))) return true;
      if (seen) {
        g_several = OSR_SEVERAL;
        return false;
      }
      first = g_tag;
      seen = true;
      rdr->halt();
      continue;
    }
    g_garbled = true;
    if (g_several == OSR_SEVERAL) return false;
    if (g_several) {
      cut = true;
      const byte at = rdr->atqaCut();
      if (at && lastCut) moved += at == lastCut ? -1 : 1;
      if (at) lastCut = at;
      delay(10);
    } else if (millis() - start >= silentMs) {
      return false;
    }
  }
#endif
#if !defined(__AVR__)
  // A collision always cuts at the same bit
  if (moved > 0) g_several = OSR_ONE;
#endif
#if WITH_CFG
  if (isNfcV()) g_several = OSR_ONE;
#endif
  return false;
}

// After a field reset; 08: new random UID
static bool selectProbe(const OsrTag &tag) {
#if defined(__AVR__)
  if (g_several || !selectSure()) return false;
#else
  if (g_several || g_lost) return false;
  if (!selectSure(150 * rdr->patience)) {
    // Twice: no search at further probes
    if (++g_missed == 2) g_lost = true;
    return false;
  }
#endif
  if (tag.uid[0] != 0x08 && !isTag(tag)) g_several = OSR_SEVERAL;
  return !g_several;
}

// No more waiting for a tag then
static bool isAppGone() {
#if WITH_NET
  return g_out == &osu::net::port() && !osu::net::isConnected();
#else
  return false;
#endif
}

#if WITH_CFG
static const uint32_t READER_CHECK_MS = 5000;

// Nothing found: chip gone or restarted without settings
static void checkReader() {
  static uint32_t checked = 0 - READER_CHECK_MS;
  if (isAppGone() || millis() - checked < READER_CHECK_MS) return;
  checked = millis();
  g_i15 = false;
  if (!rdr->begin()) rdr = nullptr; // the next command searches
}
#endif

#if !defined(__AVR__)
// Often garbled: four times the tries
static void setShaky(byte n) {
  g_shaky = n;
  rdr->patience = n >= 8 ? 4 : 1;
}

static byte patient(byte tries) { return tries * rdr->patience; }

static void noteGarbled() {
  g_garbled = true;
  // One alone is forgotten after four commands
  if (g_shaky <= 16) setShaky(g_shaky + 4);
}
#endif

// After false: sendNoTag(), rdr may be gone
static bool waitForCard(unsigned long timeoutMs) {
  g_lost = false;
  g_several = OSR_ONE;
  fieldOn();
  const uint32_t start = millis();
  for (byte misses = 1; !g_several && millis() - start < timeoutMs && !isAppGone(); misses++) {
    if (selectSure(0)) {
      tagWait(false);
#if !defined(__AVR__)
      setShaky(!isTag(g_lastTag) || !g_shaky ? 0 : g_shaky - 1);
      g_lastTag = g_tag;
#endif
      return true;
    }
    tagWait(true);
    // A silent tag, or settings no check covers
#if defined(__AVR__)
    if (misses % 3 == 0 && !g_several) fieldReset();
    else delay(30);
#else
    // Bad contact: many tries in a short time
    if (misses % (g_shaky ? 16 : 3) == 0 && !g_several) fieldReset();
    else delay(g_shaky ? 2 : 30);
#endif
  }
  // No tagWait(false): the screens search on
#if WITH_CFG
  if (!g_several) checkReader();
#else
  if (!g_several) rdr->begin(); // the chip may have restarted
#endif
  return false;
}

static byte sectorCount() {
  PiccType t = piccType(g_tag.sak);
  return (t == PT_1K) ? 16 : (t == PT_4K) ? 40 : 5;
}

static byte sectorOf(byte blockAddr) {
  return (blockAddr < 128) ? (blockAddr / 4) : (32 + (blockAddr - 128) / 16);
}

// Error reply up to the open message text
static void errorBegin(const char *code) {
  jBegin(SP_ST_ERROR);
  jStrP(SP_KEY_CODE, code);
  jKey(SP_KEY_ERROR);
  g_out->write('"');
}

static void errorEnd(bool withTag) {
  g_out->write('"');
  if (withTag) {
    jUid(g_tag);
    jStrP(SP_KEY_TYPE, tagTypeName());
  }
  jEnd();
}

static void sendError(const char *code, const __FlashStringHelper *msg, bool withTag = false) {
  errorBegin(code);
  g_out->print(msg);
  errorEnd(withTag);
}

// Reply last: AVR holds 64 bytes meanwhile
static void refuseTag(const char *code, const __FlashStringHelper *msg) {
  rdr->halt();
  sendError(code, msg, true);
}

// After waitForCard() or selectCard()
static void sendNoTag() {
#if WITH_CFG
  if (!rdr) { sendError(SP_ERR_NO_READER, F("No reader chip found (check the wiring)")); return; }
#endif
  if (g_several) sendError(SP_ERR_SEVERAL_TAGS, F("Several tags on the reader, leave only one"));
  else sendError(SP_ERR_NO_TAG, F("No tag detected (timeout)"));
}

// Check before reusing the line buffer
static bool wrongUid() {
  const char *uid = reqStr(RK_UID);
  if (!uid[0] || uidMatches(uid)) return false;
  refuseTag(SP_ERR_TAG_MISMATCH, F("Another tag is on the reader"));
  return true;
}

// Message "<a><n1><b><n2><c>"; parts may be missing
// Unused n2, c: 240 bytes less on AVR
static void sendErrorNum(const char *code, const __FlashStringHelper *a, long n1,
                         const __FlashStringHelper *b = nullptr, long n2 = 0,
                         const __FlashStringHelper *c = nullptr) {
  errorBegin(code);
  g_out->print(a);
  g_out->print(n1);
  if (b) { g_out->print(b); if (c) { g_out->print(n2); g_out->print(c); } }
  errorEnd(false);
}

static void sendErrorAt(const char *code, const __FlashStringHelper *msg, int at,
                        const char *key = SP_KEY_BLOCK) {
  errorBegin(code);
  g_out->print(msg);
  g_out->write('"');
  jInt(key, at);
  jEnd();
}

static void sendProgress(int done, int total) {
#if defined(OMNI_DISPLAY)
  if (!g_progressOn && g_out != &osd::link()) return;
#else
  if (!g_progressOn) return;
#endif
  jBegin(SP_ST_EVENT);
  jStrP(SP_KEY_EVENT, SP_EV_PROGRESS);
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
#elif defined(__AVR_ATmega328P__)
  strcpy_P(out, PSTR("ATMEGA328P"));
#elif defined(__AVR_ATmega2560__)
  strcpy_P(out, PSTR("ATMEGA2560"));
#elif defined(__AVR_ATmega32U4__)
  strcpy_P(out, PSTR("ATMEGA32U4"));
#elif defined(__AVR_ATmega4809__)
  strcpy_P(out, PSTR("ATMEGA4809"));
#elif defined(ARDUINO_ARCH_RENESAS_UNO)
  strcpy(out, "RA4M1");
#else
  size_t n = 0;
  for (const char *t = CONFIG_IDF_TARGET; *t && n < 14; t++) {
    if (n == 5) out[n++] = '-';
    out[n++] = (char)toupper((unsigned char)*t);
  }
  out[n] = '\0';
#endif
}

#if WITH_NET
static bool isFromNet() {
  return g_out == &osu::net::port();
}

static std::string netAddress() {
#if defined(OMNI_DISPLAY)
  return osd::joined().address;
#else
  return osu::station::address();
#endif
}

// The app keeps it: found behind routers too
static void addNetwork() {
  jStr(SP_KEY_NAME, osu::net::name().c_str());
  const std::string address = netAddress();
  if (!address.empty()) jStr(SP_KEY_ADDRESS, address.c_str());
}

// Reply of all commands about the network
static void handleWifiGet() {
#if defined(OMNI_DISPLAY)
  const std::string ssid = osd::joined().ssid;
#else
  const std::string ssid = osu::station::network();
#endif
  jBegin(SP_ST_OK);
  jStr(SP_KEY_SSID, ssid.c_str());
  addNetwork();
  jBool(SP_KEY_PROTECTED, osu::net::isProtected());
  jEnd();
}

// Not everything over every connection; cmd in flash
static bool isAllowedHere(PGM_P cmd) {
  const bool secret = cmd == SP_CMD_WIFI_SET || cmd == SP_CMD_WIFI_PWD
#if defined(OMNI_DISPLAY)
      || cmd == SP_CMD_PWD_SAVE || cmd == SP_CMD_SPOOL_SAVE
#endif
      ;
  if (secret) return !isFromNet(); // lines are not encrypted there
#if defined(OMNI_DISPLAY)
  if (cmd == SP_CMD_FW_UPDATE) return isFromNet(); // USB: esptool
#endif
  return true;
}
#endif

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
#if defined(OMNI_BOARD)
  jStrP(SP_KEY_BOARD, BOARD_ID); // app flashes only this image
#endif
  jArr(SP_KEY_CMDS);
  for (const char *const &c : SUPPORTED_CMDS) {
#if WITH_NET
    if (!isAllowedHere((PGM_P)pgm_read_ptr(&c))) continue;
#endif
    jItem((PGM_P)pgm_read_ptr(&c));
  }
  jClose(']');
  jArr(SP_KEY_READERS);
  jSep(); jOpen('{'); // slot 0; without "chip": none found
  if (rdr) {
    jStrP(SP_KEY_CHIP, chipName());
    byte ver = rdr->version();
    jHex(SP_KEY_VER, &ver, 1);
    jArr(SP_KEY_RF); jItem(SP_RF_14A);
#if WITH_CFG
    if (rdr->i15()) jItem(SP_RF_15693);
#endif
    jClose(']');
#if WITH_CFG
    const uint8_t raw = rdr->raw();
#else
    const uint8_t raw = OSR_RAW_BITS | OSR_RAW_NOCRC;
#endif
    jArr(SP_KEY_RAW); jItem(SP_RAW_CRC);
    if (raw & OSR_RAW_BITS) jItem(SP_RAW_BITS);
    if (raw & OSR_RAW_NOCRC) jItem(SP_RAW_NOCRC);
    jClose(']');
#if WITH_CFG
    jStrP(SP_KEY_BUS, g_cfg.i2c ? SP_BUS_I2C : SP_BUS_SPI);
#endif
  }
  jClose('}');
  jClose(']');
#if WITH_CFG
  jArr(SP_KEY_CHIPS);
  for (byte i = 0; i < sizeof(CHIP_NAMES) / sizeof(CHIP_NAMES[0]); i++) {
#if defined(OMNI_NO_SPI) || defined(OMNI_NO_PN5180)
    if (i == CHIP_PN5180) continue; // SPI only
#endif
    jItem((PGM_P)pgm_read_ptr(&CHIP_NAMES[i]));
  }
  jClose(']');
#endif
  jInt(SP_KEY_MAXLINE, MAX_LINE);
  jInt(SP_KEY_MAXDATA, MAX_LINE);
  jArr(SP_KEY_EVENTS); jItem(SP_EV_PROGRESS); jClose(']');
#if WITH_NET
  addNetwork();
#endif
}

// ---------------------------------------------------------------------------
// Authentication
// ---------------------------------------------------------------------------
#if defined(__AVR__)
#define TO_TAG(send) (send)
#else
// Every write, lock, password and key frame
// None goes out once the tag was lost
#define TO_TAG(send) (!g_lost && (send))
#endif

static bool authWithKey(byte blockAddr, const byte *k, bool useKeyB = false) {
  if (!TO_TAG(rdr->mfcAuth(blockAddr, k, useKeyB, g_tag))) { rdr->mfcStop(); return false; }
  memcpy(g_foundKey, k, 6);
  g_foundKeyIsB = useKeyB;
  g_session = true;
  return true;
}

static bool reselectCard();

// Key as A, then B; g_lost: card gone
static bool tryKeyAB(byte blockAddr, const byte *k) {
  for (byte useB = 0; useB < 2;) {
    const bool used = g_session; // an older session spoils this try
    if (authWithKey(blockAddr, k, useB == 1)) return true;
    // A failed auth drops the card (found 2026-12-10)
    if (!reselectCard()) return false;
    if (!used) useB++;
  }
  return false;
}

// First key, then the dictionary
static bool tryKeys(byte blockAddr, const byte *first) {
  byte k[6];
#if !defined(__AVR__)
  // Bad contact: the right key may have failed
  for (byte round = 0; round < (g_shaky ? OSR_LOGINS : 1); round++) {
#endif
  if (first) {
    if (tryKeyAB(blockAddr, first)) return true;
    if (g_lost) return false;
  }
  for (byte i = 0; i < KEY_COUNT; i++) {
    for (byte j = 0; j < 6; j++) k[j] = pgm_read_byte(&KEYS[i][j]);
    if (tryKeyAB(blockAddr, k)) return true;
    if (g_lost) return false;
  }
#if !defined(__AVR__)
  }
#endif
  return false;
}

// Halt, wake up and select the tag again
// Many clones need it before another sector
// Only the same UID counts
static bool reselectCard() {
  const OsrTag before = g_tag;
#if defined(__AVR__)
  rdr->halt();
  rdr->mfcStop();
  if (selectCard() && isTag(before)) return true;
#else
  // One garbled frame is no lost tag
  const uint32_t start = millis();
  rdr->halt();
  for (uint16_t tries = 0; tries < 3 || millis() - start < rdr->searchMs(); tries++) {
    if (selectCard()) {
      if (isTag(before)) return true;
      break;
    }
    if (!tries) noteGarbled(); // once per search
    fieldOn(); // repairs garbled settings
    delay(1);  // PN71xx: until its next poll
  }
  // Another tag may have missed the HLTA
  fieldReset();
#endif
  g_tag = before;
  g_lost = true;
  return false;
}

static void resetAuth() {
  rdr->mfcStop();
}

// Ends a tag command with an error
static void failAt(const char *code, const __FlashStringHelper *msg, int at, const char *key) {
  if (g_lost || !reselectCard()) {
    code = SP_ERR_TAG_LOST;
    msg = F("Tag lost");
  }
  resetAuth();
  rdr->halt();
  // Last, as in refuseTag()
  if (at < 0) sendError(code, msg);
  else sendErrorAt(code, msg, at, key);
}

static void mfcFail(const char *code, const __FlashStringHelper *msg, int block) {
  failAt(code, msg, block, SP_KEY_BLOCK);
}

// ---------------------------------------------------------------------------
// Scan: key, reading, writing per sector
// ---------------------------------------------------------------------------
#if !defined(__AVR__)
// With the key found; a refusal ends it
static bool scanRead(byte blockAddr, byte *buf) {
  byte key[6];
  memcpy(key, g_foundKey, 6);
  for (byte tries = 0; !rdr->read16(blockAddr, buf);) {
    if (rdr->isRefused() || ++tries >= patient(OSR_TRIES)) return false;
    noteGarbled();
    byte logins = patient(OSR_LOGINS);
    do {
      if (!logins-- || !reselectCard()) return false;
    } while (!authWithKey(blockAddr, key, g_foundKeyIsB));
  }
  return true;
}
#endif

static bool probeBlock(byte blockAddr, const byte *first, bool *readOk, bool *writeOk) {
  *readOk = false; *writeOk = false;
  for (int attempt = 0; attempt < 2; attempt++) {
    if (!tryKeys(blockAddr, first)) return false;

    byte b[16];
#if defined(__AVR__)
    if (rdr->read16(blockAddr, b)) {
#else
    if (scanRead(blockAddr, b)) {
#endif
      *readOk = true;
      *writeOk = TO_TAG(rdr->mfcWrite(blockAddr, b));
#if !defined(__AVR__)
      if (!*writeOk) { // the answer may be lost only
        byte key[6];
        memcpy(key, g_foundKey, 6);
        delay(OSR_FRAME_MS);
        *writeOk = reselectCard() && authWithKey(blockAddr, key, g_foundKeyIsB) && TO_TAG(rdr->mfcWrite(blockAddr, b));
      }
#endif
      resetAuth();
      // A refused write drops the card too
      if (!*writeOk) reselectCard();
      return true;
    }
    resetAuth();
    if (g_lost || !reselectCard()) return false;
  }
  return true; // the key fits, the access bits deny reading
}

// Result per sector, kept in the line buffer
struct ScanEntry {
  byte key[6];
  byte flags;
};
static const byte SCAN_AUTH = 1, SCAN_KEYB = 2, SCAN_READ = 4, SCAN_WRITE = 8;
static_assert(39 * sizeof(ScanEntry) <= MAX_LINE + 1, "scan results: 4K, 39 sectors");
static bool parseHex(const char *hex, byte *out, size_t len);
// Keys for sectors 0-15 at the line end
static const byte SCAN_MAX_KEYS = 16;
static_assert(SCAN_MAX_KEYS * sizeof(ScanEntry) <= MAX_LINE + 1 - SCAN_MAX_KEYS * 6,
              "results reach the keys only after their last use");

static void handleScan() {
  // Checked before the tag is touched
  if (!uidArgOk(true)) return;
  char *keyHex = (char *)reqStr(RK_KEYS);
  const size_t keyCount = strlen(keyHex) / 12;
  if (!reqIsNull(RK_KEYS)
      && (g_req[RK_KEYS].t != JT_STR || keyCount == 0 || keyCount > SCAN_MAX_KEYS
          || strlen(keyHex) != keyCount * 12 || !parseHex(keyHex, (byte *)keyHex, keyCount * 6))) {
    sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid keys (12 hex characters per sector, 1-16 sectors)"));
    return;
  }
  if (!waitForCard(g_cardTimeoutMs)) { sendNoTag(); return; }
  if (!isMifareClassic()) { refuseTag(SP_ERR_WRONG_TAG, F("Not a MIFARE Classic tag")); return; }
  if (wrongUid()) return;
  // Moved behind the results, request no longer needed
  byte *keys = (byte *)g_line + (MAX_LINE + 1) - SCAN_MAX_KEYS * 6;
  if (keyCount) memmove(keys, keyHex, keyCount * 6);

  const OsrTag tag = g_tag;
  ScanEntry *res = (ScanEntry *)g_line;
  byte n = 0;
  for (byte s = 1; s < sectorCount(); s++) {
    byte block = (s < 32) ? (s * 4) : (128 + (s - 32) * 16);
    bool readOk = false, writeOk = false;
    bool authOk = probeBlock(block, s < keyCount ? keys + 6 * s : nullptr, &readOk, &writeOk);
    if (g_lost) { mfcFail(nullptr, nullptr, block); return; }
    memcpy(res[n].key, g_foundKey, 6);
    res[n].flags = (authOk ? SCAN_AUTH : 0) | (g_foundKeyIsB ? SCAN_KEYB : 0)
                 | (readOk ? SCAN_READ : 0) | (writeOk ? SCAN_WRITE : 0);
    n++;
    sendProgress(s, sectorCount() - 1);
  }

  rdr->halt();
  resetAuth();
  jBegin(SP_ST_OK);
  jUid(tag);
  jStrP(SP_KEY_TYPE, typeName(tag.sak));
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
// NTAG213/215/216 (NXP data sheet Rev. 3.2)
// ---------------------------------------------------------------------------
// out may be hex: byte i overwrites i/2
static bool parseHex(const char *hex, byte *out, size_t len) {
  if (hex == nullptr || strlen(hex) != len * 2) return false;
  for (size_t i = 0; i < len; i++) {
    int hi = hexVal(hex[2 * i]), lo = hexVal(hex[2 * i + 1]);
    if (hi < 0 || lo < 0) return false;
    out[i] = (byte)((hi << 4) | lo);
  }
  return true;
}

// Sends with CRC, returns the answer without
static bool ntagTransceive(const byte *cmd, byte len, byte *resp, byte respLen) {
  byte back[16], n = sizeof(back), bits = 0;
#if defined(__AVR__)
  if (rdr->transceive(cmd, len, 0, true, back, &n, &bits, OSR_FRAME_MS) != OSR_OK || bits
      || n != respLen)
    return false;
#else
  const OsrStatus st = rdr->transceive(cmd, len, 0, true, back, &n, &bits, OSR_FRAME_MS);
  g_refused = st == OSR_OK && OsrReader::isRefusal(back, n, bits);
  if (st != OSR_OK || bits || n != respLen) return false;
#endif
  memcpy(resp, back, respLen);
  return true;
}

#if !defined(__AVR__)
// Bad contact: a NAK may mean noise
static bool isRefusedTwice(bool refused) {
  if (refused) g_refusals++;
  return g_refusals >= 2 && !g_shaky;
}
#endif

static const NtagModel *ntagDetect() {
  byte cmd = NTAG_GET_VERSION;
  byte v[8];
#if defined(__AVR__)
  if (!ntagTransceive(&cmd, 1, v, sizeof(v))) return nullptr;
#else
  g_refusals = 0;
  for (byte tries = 0; !ntagTransceive(&cmd, 1, v, sizeof(v));)
    if (++tries >= patient(OSR_TRIES) || isRefusedTwice(g_refused) || !reselectCard()) return nullptr;
#endif
  if ((v[2] & 0x0F) != 0x04) return nullptr; // NTAG, any vendor (AN10833 Table 1)
  for (const NtagModel &m : NTAG_MODELS)
    if (m.storage == v[6]) return &m;
  return nullptr;
}

static bool ntagAuth(const byte pwd[4], byte pack[2]) {
  byte cmd[5] = { NTAG_PWD_AUTH, pwd[0], pwd[1], pwd[2], pwd[3] };
  return TO_TAG(ntagTransceive(cmd, sizeof(cmd), pack, 2));
}

#if defined(__AVR__)
static bool ntagRead16(byte page, byte *buf) { return rdr->read16(page, buf); }
#else
// A garbled frame ends selection and login
// (data sheet 8.4.4, 8.4.5)
static bool ntagAgain() {
  byte pack[2];
  for (byte tries = patient(OSR_TRIES); tries--;) {
    if (!reselectCard()) return false;
    if (!g_loggedIn || ntagAuth(g_pwd, pack)) return true;
  }
  return false;
}

static bool ntagAgainIn(uint16_t ms) {
  delay(ms);
  return ntagAgain();
}

// For ulWriteSure(), after a failed ulWrite()
static bool ntagWriteAgain(uint16_t ms) {
  if (!rdr->isRefused()) noteGarbled();
  return !isRefusedTwice(rdr->isRefused()) && ntagAgainIn(ms);
}

static bool ntagRead16(byte page, byte *buf, byte tries = OSR_TRIES) {
  g_refusals = 0;
  byte done = 0;
  bool sees = rdr->seesNak();
  // Repeated as a plain frame: shows the NAK
  for (; !(sees ? rdr->OsrReader::read16(page, buf) : rdr->read16(page, buf)); sees = true) {
    if (!rdr->isRefused()) noteGarbled();
    const bool ends = isRefusedTwice(rdr->isRefused() && sees);
    if (!ntagAgain() || ++done >= patient(tries) || ends) return false;
  }
  return true;
}

// Repeated only if the tag counts no failures
// Two NAKs: 4 bits carry no checksum
static bool ntagLogin(const NtagModel *m, const byte pwd[4]) {
  byte cfg[16], pack[2];
  const bool counts = !ntagRead16(m->cfg0, cfg, 3) || (cfg[4] & NTAG_ACCESS_AUTHLIM);
  byte refusals = 0;
  for (byte tries = counts ? 1 : OSR_LOGINS; !ntagAuth(pwd, pack);) {
    refusals += g_refused;
    if (!--tries || refusals == 2 || !reselectCard()) return false;
  }
  memcpy(g_pwd, pwd, sizeof(g_pwd));
  g_loggedIn = true;
  return true;
}
#endif

// READ always returns 4 pages
static bool ntagReadPages(byte start, int count, byte *out) {
  for (int i = 0; i < count; i += 4) {
    byte buf[16];
    if (!ntagRead16(start + i, buf)) return false;
    int n = (count - i < 4) ? (count - i) : 4;
    memcpy(out + i * 4, buf, n * 4);
  }
  return true;
}

static bool ntagWritePage(byte page, const byte *data) {
#if defined(__AVR__)
  return TO_TAG(rdr->ulWrite(page, data));
#else
  g_refusals = 0;
  return TO_TAG(rdr->ulWriteSure(page, data, ntagWriteAgain, patient(OSR_TRIES)));
#endif
}

static void ntagFailAt(const char *code, const __FlashStringHelper *msg, int page) {
  failAt(code, msg, page, SP_KEY_PAGE);
}

// Returns the failed page or -1
static int ntagSteps(const NtagStep *s, byte n) {
  for (byte i = 0; i < n; i++)
    if (!ntagWritePage(s[i].page, s[i].data)) return s[i].page;
  return -1;
}

static const NtagModel *ntagFail(const char *code, const __FlashStringHelper *msg) {
  failAt(code, msg, -1, nullptr);
  return nullptr;
}

// CFG0 and CFG1; false after an error reply
static bool ntagReadCfg(const NtagModel *m, byte cfg[8]) {
  if (ntagReadPages(m->cfg0, 2, cfg)) return true;
  ntagFail(SP_ERR_READ_FAILED, F("Reading the configuration failed"));
  return false;
}

// False after an error reply naming the key
static bool need(ReqKey k) {
  if (!reqIsNull(k)) return true;
  errorBegin(SP_ERR_MISSING_ARGUMENT);
  g_out->print((const __FlashStringHelper *)pgm_read_ptr(&REQ_KEYS[k]));
  g_out->print(F(" required"));
  errorEnd(false);
  return false;
}

// Empty or null uid: never "any tag"
static bool uidArgOk(bool required) {
  if (g_req[RK_UID].t == JT_NONE) return !required || need(RK_UID);
  const char *u = reqStr(RK_UID);
  const size_t n = strlen(u);
  size_t k = 0;
  while (k < n && hexVal(u[k]) >= 0) k++;
  if (k == n && (n == 8 || n == 14 || n == 20)) return true;
  sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid uid"));
  return false;
}

// Common start: tag, model, UID check, password
static const NtagModel *ntagBegin(bool needUid, bool needPwd) {
  if (!uidArgOk(needUid)) return nullptr;
  byte pwd[4];
  const bool hasPwd = !reqIsNull(RK_PWD);
  if (hasPwd && !parseHex(reqStr(RK_PWD), pwd, 4)) { sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid password (expected 8 hex characters)")); return nullptr; }
  if (needPwd && !hasPwd) { sendError(SP_ERR_MISSING_ARGUMENT, F("Password required")); return nullptr; }
  if (!waitForCard(g_cardTimeoutMs)) { sendNoTag(); return nullptr; }

  const NtagModel *m = nullptr;
#if !defined(__AVR__)
  g_loggedIn = false;
#endif
  if (piccType(g_tag.sak) == PT_UL) m = ntagDetect();
#if !defined(__AVR__)
  if (g_lost) return ntagFail(nullptr, nullptr);
#endif
  if (!m && !reselectCard()) return ntagFail(nullptr, nullptr);
  if (!m) { refuseTag(SP_ERR_WRONG_TAG, F("Not an NTAG213/215/216 tag")); return nullptr; }
  if (wrongUid()) return nullptr;
#if defined(__AVR__)
  byte pack[2];
  if (hasPwd && !ntagAuth(pwd, pack))
#else
  if (hasPwd && !ntagLogin(m, pwd))
#endif
    return ntagFail(SP_ERR_AUTH_FAILED, F("Password authentication failed"));
  return m;
}

// Some tags apply a configuration after power-up only
static bool ntagRestart() {
  fieldReset();
#if !defined(__AVR__)
  g_loggedIn = false;
#endif
  if (reselectCard()) return true;
  ntagFail(nullptr, nullptr);
  return false;
}

static void sendNtagOk(const NtagModel *m) {
  rdr->halt();
  jBegin(SP_ST_OK);
  jUid(g_tag);
  jStrP(SP_KEY_TYPE, tagTypeName());
  jStrP(SP_KEY_MODEL, m->name);
  jEnd();
}

// Optional page range
static void handleNtagRead() {
  const bool ranged = !reqIsNull(RK_PAGE) || !reqIsNull(RK_COUNT);
  const int maxPages = (MAX_LINE + 1) / 4; // reply data in the line buffer
  if (ranged && (reqIsNull(RK_PAGE) || reqIsNull(RK_COUNT))) {
    sendError(SP_ERR_MISSING_ARGUMENT, F("page and count required together"));
    return;
  }
  const int first = ranged ? reqByte(RK_PAGE) : 4;
  const int count = ranged ? reqByte(RK_COUNT) : 0;
  if (ranged && (count < 1 || count > maxPages)) {
    sendErrorNum(SP_ERR_INVALID_ARGUMENT, F("Invalid count (1-"), maxPages, F(")"));
    return;
  }
  if (ranged && first < 4) { sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid page (4 or higher)")); return; }
  const NtagModel *m = ntagBegin(false, false);
  if (!m) return;
  byte head[16];   // pages 0-3: UID, static lock, CC
  byte cfg[16];    // dynamic lock, CFG0, CFG1, PWD
  byte *user = (byte *)g_line; // request no longer needed
  const int userPages = ranged ? count : m->lastUser - 3;
  if (ranged && first + count - 1 > m->lastUser) {
    rdr->halt();
    errorBegin(SP_ERR_INVALID_ARGUMENT);
    g_out->print(F("Page range outside the user memory of the "));
    g_out->print((const __FlashStringHelper *)m->name);
    errorEnd(false);
    return;
  }
  if (userPages > maxPages) {
    ntagFail(SP_ERR_NOT_SUPPORTED, F("Too much data for one reply; read with page and count"));
    return;
  }
  if (!ntagReadPages(0, 4, head) || !ntagReadPages(first, userPages, user)
      || !ntagReadPages(m->dynLock, 4, cfg)) {
    ntagFail(SP_ERR_READ_FAILED, F("Read failed (tag password-protected for reading?)"));
    return;
  }
  byte lock[5] = { head[10], head[11], cfg[0], cfg[1], cfg[2] };

  rdr->halt();
  jBegin(SP_ST_OK);
  jUid(g_tag);
  jStrP(SP_KEY_TYPE, tagTypeName());
  jStrP(SP_KEY_MODEL, m->name);
  jInt(SP_KEY_PAGES, m->cfg0 + 4);
  jHex(SP_KEY_CC, head + 12, 4);
  jHex(SP_KEY_LOCK, lock, sizeof(lock));
  jInt(SP_KEY_AUTH0, cfg[7]);
  jInt(SP_KEY_ACCESS, cfg[8]);
  if (ranged) jInt(SP_KEY_PAGE, first);
  jHex(SP_KEY_DATA, user, userPages * 4);
  jEnd();
}

// Page 3 (CC) to last user page, verified
static void handleNtagWrite() {
  if (!need(RK_PAGE) || !need(RK_DATA)) return;
  char *hex = (char *)reqStr(RK_DATA);
  int page = reqByte(RK_PAGE);
  size_t len = strlen(hex) / 2;
  byte *data = (byte *)hex; // decoded in place
  if (len == 0 || len % 4 != 0 || len > (size_t)NTAG_MAX_BYTES || !parseHex(hex, data, len)) {
    sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid data (hex, multiple of 4 bytes)"));
    return;
  }
  if (page < 3) { sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid page")); return; }
  int pages = len / 4;
  int last = page + pages - 1;
#if WITH_CFG
  // Split writes: range of the whole write
  if (!reqIsNull(RK_END)) {
    const int end = reqByte(RK_END);
    if (end < last) { sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid end")); return; }
    last = end;
  }
#endif
  const NtagModel *m = ntagBegin(true, false);
  if (!m) return;
  if (last > m->lastUser) {
    rdr->halt();
    errorBegin(SP_ERR_INVALID_ARGUMENT);
    g_out->print(F("Page range outside the user memory of the "));
    g_out->print((const __FlashStringHelper *)m->name);
    errorEnd(false);
    return;
  }
  for (int i = 0; i < pages; i++) {
    if (!ntagWritePage(page + i, data + i * 4)) {
      ntagFailAt(SP_ERR_WRITE_FAILED, F("Write failed"), page + i);
      return;
    }
  }
  for (int i = 0; i < pages; i += 4) {
    byte back[16];
    int n = (pages - i < 4) ? (pages - i) : 4;
    if (!ntagReadPages(page + i, n, back)) { ntagFailAt(SP_ERR_READ_FAILED, F("Read-back failed"), page + i); return; }
    for (int j = 0; j < n * 4; j++) {
      byte want = data[i * 4 + j];
      // CC bits are ORed (OTP)
      bool ok = (page + i + j / 4 == 3) ? ((back[j] & want) == want) : (back[j] == want);
      if (!ok) {
        ntagFailAt(SP_ERR_VERIFY_FAILED, F("Verification failed"), page + i + j / 4);
        return;
      }
    }
  }
  rdr->halt();
  jBegin(SP_ST_OK);
  jUid(g_tag);
  jStrP(SP_KEY_TYPE, tagTypeName());
  jStrP(SP_KEY_MODEL, m->name);
  jInt(SP_KEY_BYTES, (int)len);
  jEnd();
}

// True after an error reply
static bool ntagCfgLocked(const byte cfg[8]) {
  if (!(cfg[4] & NTAG_ACCESS_CFGLCK)) return false;
  ntagFail(SP_ERR_LOCKED, F("Configuration is permanently locked (CFGLCK)"));
  return true;
}

// False after an error reply
static bool ntagConfigure(const NtagStep *s, byte n) {
  const int bad = ntagSteps(s, n);
  if (bad >= 0) ntagFailAt(SP_ERR_WRITE_FAILED, F("Writing the configuration failed"), bad);
  return bad < 0;
}

#if !defined(__AVR__)
// Behind AUTH0 FFh: off after a field reset.
// Never logs in: the password may have changed
static bool ntagWriteOpen(const NtagModel *m, const NtagStep &s) {
  const byte most = patient(OSR_TRIES); // a dead page stays at six
  for (byte tries = 0; !TO_TAG(rdr->ulWrite(s.page, s.data));) {
    if (!rdr->isRefused()) noteGarbled();
    if (g_lost || ++tries >= most) return false;
    delay(OSR_FRAME_MS); // until the tag is done
    fieldReset();
    g_loggedIn = false;
    if (!reselectCard()) return false;
    // The new AUTH0 refuses a second write
    byte now[16];
    if (s.page == m->cfg0 && ntagRead16(s.page, now) && now[0] == s.data[0] && now[2] == s.data[2] && now[3] == s.data[3])
      return true;
  }
  return true;
}
#endif

// PWD, PACK first, AUTH0 last (data sheet 8.8)
static void handleNtagProtect() {
  if (!need(RK_NEWPWD) || !need(RK_PACK) || !need(RK_AUTH0)) return;
  byte newPwd[4], pack[2];
  int auth0 = reqByte(RK_AUTH0);
  if (!parseHex(reqStr(RK_NEWPWD), newPwd, 4) || !parseHex(reqStr(RK_PACK), pack, 2)
      || auth0 < 0) {
    sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid newpwd, pack or auth0"));
    return;
  }
  const NtagModel *m = ntagBegin(true, false);
  if (!m) return;
  byte cfg[8];
  if (!ntagReadCfg(m, cfg) || ntagCfgLocked(cfg)) return;

  byte packPage[4] = { pack[0], pack[1], 0, 0 };
  byte cfg1[4] = { (byte)(cfg[4] & ~NTAG_ACCESS_PROT), 0, 0, 0 };
  byte cfg0[4] = { cfg[0], 0, cfg[2], (byte)auth0 };
  // Off first: a torn PWD page locks it
  byte off[4] = { cfg[0], 0, cfg[2], 0xFF };
  const NtagStep steps[5] = { { m->cfg0, off }, { (byte)(m->cfg0 + 2), newPwd },
                              { (byte)(m->cfg0 + 3), packPage }, { (byte)(m->cfg0 + 1), cfg1 }, { m->cfg0, cfg0 } };
#if defined(__AVR__)
  if (!ntagConfigure(steps, 5)) return;
#else
  if (!ntagConfigure(steps, 1)) return;
  for (byte i = 1; i < 5; i++) {
    if (ntagWriteOpen(m, steps[i])) continue;
    ntagFailAt(SP_ERR_WRITE_FAILED, F("Writing the configuration failed"), steps[i].page);
    return;
  }
#endif
  if (!ntagRestart()) return;
  // Without password the tag must refuse
  const int test = auth0 < 4 ? 4 : auth0;
  if (test <= m->lastUser) {
    byte same[4];
    if (!ntagReadPages(test, 1, same)) { ntagFail(SP_ERR_READ_FAILED, F("Read failed")); return; }
#if defined(__AVR__)
    if (ntagWritePage(test, same)) {
#else
    if (TO_TAG(rdr->ulWriteSure(test, same, ntagAgainIn, 3))) {
#endif
      ntagFail(SP_ERR_VERIFY_FAILED, F("Password protection has no effect"));
      return;
    }
  }
  // Verify: select again, test password and PACK
  byte answer[2];
#if defined(__AVR__)
  const bool fits = reselectCard() && ntagAuth(newPwd, answer);
#else
  // As in ntagLogin()
  bool fits = false;
  for (byte tries = (cfg[4] & NTAG_ACCESS_AUTHLIM) ? 1 : OSR_LOGINS; tries-- && !fits && reselectCard();)
    fits = ntagAuth(newPwd, answer);
#endif
  if (!fits || answer[0] != pack[0] || answer[1] != pack[1]) {
    ntagFail(SP_ERR_VERIFY_FAILED, F("Verification of the new password failed"));
    return;
  }
  sendNtagOk(m);
}

static void handleNtagUnprotect() {
  const NtagModel *m = ntagBegin(true, true);
  if (!m) return;
  byte cfg[8];
  if (!ntagReadCfg(m, cfg) || ntagCfgLocked(cfg)) return;
  byte cfg0[4] = { cfg[0], 0, cfg[2], 0xFF };
  const NtagStep off = { m->cfg0, cfg0 };
  if (!ntagConfigure(&off, 1)) return;
  if (!ntagRestart()) return;
  sendNtagOk(m);
}

static bool ntagLockBitsSet(const NtagModel *m) {
  byte head[16], dyn[4];
  return ntagReadPages(0, 4, head) && ntagReadPages(m->dynLock, 1, dyn)
      && head[10] == 0xFF && head[11] == 0xFF && (head[15] & 0x0F) == 0x0F
      && dyn[0] == m->dynBits[0] && dyn[1] == m->dynBits[1] && dyn[2] == m->dynBits[2];
}

#if !defined(__AVR__)
static bool ntagHasBits(const NtagStep &s) {
  byte now[16];
  if (!ntagRead16(s.page, now)) return false;
  for (byte i = 0; i < 4; i++)
    if ((now[i] & s.data[i]) != s.data[i]) return false;
  return true;
}

// Written twice at most, then read
static bool ntagLockPage(const NtagStep &s) {
  const bool had = ntagHasBits(s);
  if (TO_TAG(rdr->ulWriteSure(s.page, s.data, ntagAgainIn))) return true;
  return !had && ntagAgain() && ntagHasBits(s);
}
#endif

// Permanent: CC read-only, lock bits, CFGLCK
static void handleNtagLock() {
  const NtagModel *m = ntagBegin(true, false);
  if (!m) return;
  byte cfg[8];
  if (!ntagReadCfg(m, cfg)) return;
  static const byte ccReadOnly[4] = { 0, 0, 0, 0x0F };
  static const byte staticLock[4] = { 0, 0, 0xFF, 0xFF };
  byte dynLock[4] = { m->dynBits[0], m->dynBits[1], m->dynBits[2], 0 };
  byte cfg1[4] = { (byte)(cfg[4] | NTAG_ACCESS_CFGLCK), 0, 0, 0 };
  NtagStep steps[4] = { { 3, ccReadOnly }, { m->dynLock, dynLock },
                        { (byte)(m->cfg0 + 1), cfg1 }, { 2, staticLock } };
  byte n = 4;
  // Set by a stopped lock: CFG1 is read-only
  if (cfg[4] & NTAG_ACCESS_CFGLCK) steps[2] = steps[--n];
#if defined(__AVR__)
  const int bad = ntagSteps(steps, n);
#else
  int bad = -1;
  for (byte i = 0; i < n && bad < 0; i++)
    if (!ntagLockPage(steps[i])) bad = steps[i].page;
#endif
  if (bad >= 0) {
    ntagFailAt(SP_ERR_WRITE_FAILED, F("Locking failed (password protected?)"), bad);
    return;
  }
  if (!ntagLockBitsSet(m)) {
    ntagFail(SP_ERR_VERIFY_FAILED, F("Verification of the lock bits failed"));
    return;
  }
  if (!ntagRestart()) return; // CFGLCK applies after power-up
  sendNtagOk(m);
}

// ---------------------------------------------------------------------------
// select, mfcread, mfcwrite, mfcwprobe, raw, field
// ---------------------------------------------------------------------------
// Frame as sent, no CRC check; empty: none
static bool rawTransceive(const byte *tx, byte txLen, byte txBits, byte *rx, byte *rxLen,
                          byte *rxBits, uint32_t timeoutMs) {
  OsrStatus st = rdr->transceive(tx, txLen, txBits, false, rx, rxLen, rxBits, (uint16_t)timeoutMs);
  return st == OSR_OK || st == OSR_COLLISION || st == OSR_TIMEOUT;
}

// Sends with CRC_A; reply length or -1
static int probeFrame(const byte *cmd, byte len, byte *rx, byte rxMax) {
  byte n = rxMax, bits = 0;
  if (rdr->transceive(cmd, len, 0, true, rx, &n, &bits, PROBE_MS) != OSR_OK || bits || n < 1)
    return -1;
  return n;
}

// Short frame without CRC; true on 4-bit ACK
static bool probeAck(byte cmd, byte bits) {
  byte rx[4], rxLen = sizeof(rx), rxBits = 0;
  if (!rawTransceive(&cmd, 1, bits, rx, &rxLen, &rxBits, PROBE_MS)) return false;
  return rxLen == 1 && rxBits == 4 && (rx[0] & 0x0F) == 0x0A;
}

// Gen 1 backdoor, without select
static bool probeBackdoor() {
#if defined(__AVR__)
  fieldReset();
  return probeAck(0x40, 7);
#else
  // Noise looks like an ACK at times
  byte acks = 0;
  for (byte tries = 6; tries && acks < 3; tries--) {
    fieldReset();
    if (probeAck(0x40, 7)) acks++;
    else if (!acks) return false;
  }
  return acks == 3;
#endif
}

// Known Gen 2 ATS (Proxmark3 mifarecmd.c:3571-3599)
static const byte GEN2_ATS_MFC4[] PROGMEM = { 0x09,0x78,0x00,0x91,0x02,0xDA,0xBC,0x19,0x10 };
static const byte GEN2_ATS_MFC7[] PROGMEM = { 0x0D,0x78,0x00,0x71,0x02,0x88,0x49,0xA1,0x30,0x20,0x15,0x06,0x08,0x56,0x3D };
static const byte GEN2_ATS_UL[] PROGMEM = { 0x0A,0x78,0x00,0x81,0x02,0xDB,0xA0,0xC1,0x19,0x40,0x2A,0xB5 };
static const byte GEN2_ATS_UL_EV1A[] PROGMEM = { 0x85,0x00,0x00,0xA0,0x00,0x00,0x0A,0xC3,0x00,0x04,0x03,0x01,0x01,0x00,0x0B,0x03,0x41,0xDF };
static const byte GEN2_ATS_UL_EV1B[] PROGMEM = { 0x85,0x00,0x00,0xA0,0x0A,0x00,0x0A,0xC3,0x00,0x04,0x03,0x01,0x01,0x00,0x0B,0x03,0x16,0xD7 };
static const byte GEN2_ATS_UL2[] PROGMEM = { 0x85,0x00,0x00,0xA0,0x0A,0x00,0x0A,0xB0,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x18,0x4D };
static const byte GEN2_ATS_NTAG213[] PROGMEM = { 0x85,0x00,0x00,0xA0,0x00,0x00,0x0A,0xA5,0x00,0x04,0x04,0x02,0x01,0x00,0x0F,0x03,0x79,0x0C };

struct KnownAts { const byte *ats; byte len; }; // ats in flash
static const KnownAts GEN2_ATS[] = {
  { GEN2_ATS_MFC4, sizeof(GEN2_ATS_MFC4) }, { GEN2_ATS_MFC7, sizeof(GEN2_ATS_MFC7) },
  { GEN2_ATS_UL, sizeof(GEN2_ATS_UL) }, { GEN2_ATS_UL_EV1A, sizeof(GEN2_ATS_UL_EV1A) },
  { GEN2_ATS_UL_EV1B, sizeof(GEN2_ATS_UL_EV1B) }, { GEN2_ATS_UL2, sizeof(GEN2_ATS_UL2) },
  { GEN2_ATS_NTAG213, sizeof(GEN2_ATS_NTAG213) },
};

static const uint16_t PROBES_MS = 4000; // no new round later

// Probes after Proxmark3 MifareCIdent(), see PROTOCOL.md
static void handleSelect() {
  if (!waitForCard(g_cardTimeoutMs)) { sendNoTag(); return; }

  const OsrTag tag = g_tag;
  bool type2 = (tag.sak & 0x7F) == 0x00;
  bool classic = isMifareClassic();
  // Results first, the reply comes last
  byte getver[8];
  bool hasGetver = false;
#if !defined(__AVR__)
  g_garbled = false;
  const byte shaky = g_shaky;
#endif
  if (type2) {
    byte cmd = NTAG_GET_VERSION;
    hasGetver = ntagTransceive(&cmd, 1, getver, sizeof(getver));
#if !defined(__AVR__)
    g_refusals = 0;
    for (byte tries = OSR_TRIES - 1; tries && !hasGetver && !isRefusedTwice(g_refused) && reselectCard(); tries--)
      hasGetver = ntagTransceive(&cmd, 1, getver, sizeof(getver));
#endif
  }
#if WITH_CFG
  // NTAG: originality signature (data sheet 8.9)
  byte sig[34], sigLen = sizeof(sig), sigBits = 0; // with CRC
  bool ntag = hasGetver && (getver[2] & 0x0F) == 0x04;
  if (ntag) {
    const byte cmd[2] = { NTAG_READ_SIG, 0x00 };
    // Clones have none: fewer tries
    OsrStatus st = OSR_ERROR;
    for (byte tries = OSR_LOGINS; tries && (st != OSR_OK || sigLen != 32); tries--) {
      if (tries < OSR_LOGINS && !reselectCard()) break;
      sigLen = sizeof(sig);
      st = rdr->transceive(cmd, 2, 0, true, sig, &sigLen, &sigBits, OSR_FRAME_MS);
    }
    // Broken answer: unknown, not "no answer"
    ntag = st == OSR_OK || st == OSR_TIMEOUT;
  }
#endif
#if !defined(__AVR__)
  // It would read as another type
  if (g_lost) { sendError(SP_ERR_TAG_LOST, F("Tag lost")); return; }
#endif
  const char *magic[9];
  byte magicCount = 0;
  byte rx[24];
  byte ats[24];
  int atsLen = 0;
  const bool probe = fullRaw(); // else no "magic" in the reply

#if defined(__AVR__)
#define found(name) magic[magicCount++] = (name)
#else
  const auto found = [&magic, &magicCount](const char *name) {
    for (byte i = 0; i < magicCount; i++) {
      // Gen 1b was Gen 1a, half heard
      if (magic[i] == name || (magic[i] == SP_MAGIC_GEN1A && name == SP_MAGIC_GEN1B)) return;
      if (magic[i] == SP_MAGIC_GEN1B && name == SP_MAGIC_GEN1A) { magic[i] = name; return; }
    }
    magic[magicCount++] = name;
  };
#endif
  if (probe) {
  bool gen2 = false;
#if !defined(__AVR__)
  bool whole = false; // a round without a missed probe
  // Bad contact hides a magic tag: ask again
  const uint32_t start = millis();
  bool gone = false;
  for (byte round = 0; round < (g_garbled || !whole ? OSR_LOGINS : 1); round++) {
  if (g_lost) {
    // Slipped: the probes start again
    if (millis() - start >= PROBES_MS) break;
    gone = !selectSure(1000) || !isTag(tag);
    if (gone) break;
    g_lost = false;
  }
  g_missed = 0;
#endif
  if (probeBackdoor()) {
    found(probeAck(0x43, 0) ? SP_MAGIC_GEN1A : SP_MAGIC_GEN1B);
    static const byte readCfg[] = { 0xE0, 0x00 };
    if (probeFrame(readCfg, 2, rx, sizeof(rx)) > 1) found(SP_MAGIC_USCUID);
  }
  // Gen4 GTU: CC instead of C6
  fieldReset();
  if (selectProbe(tag)) {
    static const byte gtuVersion[] = { 0xCF, 0x00, 0x00, 0x00, 0x00, 0xCC };
    if (probeFrame(gtuVersion, sizeof(gtuVersion), rx, sizeof(rx)) >= 1) found(SP_MAGIC_GEN4GTU);
  }
  // RATS: write-once UID and known Gen 2 ATS
  fieldReset();
  if (selectProbe(tag)) {
    static const byte unfused[] = { 0xAA, 0x55, 0xC3, 0x96 };
    if (g_tag.uidLen == 4 && memcmp(g_tag.uid, unfused, 4) == 0) found(SP_MAGIC_FUID);
    static const byte rats[] = { 0xE0, 0x50 };
    int n = probeFrame(rats, 2, rx, sizeof(rx));
    if (n > 0) {
      memcpy(ats, rx, n);
      atsLen = n;
      for (const KnownAts &k : GEN2_ATS)
        if (n >= k.len && memcmp_P(rx, k.ats, k.len) == 0) gen2 = true;
    }
  }
  if (type2) {
    fieldReset();
    static const byte readF0[] = { 0x30, 0xF0 };
    if (selectProbe(tag) && probeFrame(readF0, 2, rx, sizeof(rx)) == 16) found(SP_MAGIC_NTAG21X);
  }
  if (classic) {
    static const byte read0[] = { 0x30, 0x00 };
    fieldReset();
    if (selectProbe(tag) && probeFrame(read0, 2, rx, sizeof(rx)) == 16) found(SP_MAGIC_GEN3);
    static const byte gdmAuth[] = { 0x80, 0x00 };
    fieldReset();
    if (selectProbe(tag)) {
      byte nonce[8], len = sizeof(nonce), bits = 0;
      byte tx[4] = { gdmAuth[0], gdmAuth[1], 0, 0 };
      osrCrcA(tx, 2, tx + 2);
      if (rawTransceive(tx, 4, 0, nonce, &len, &bits, PROBE_MS) && len == 4)
        found(SP_MAGIC_GDM);
    }
    // CUID: half WRITE on block 0, field off
    if (!gen2) {
      static const byte k[6] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
#if defined(__AVR__)
      for (int useB = 0; useB < 2 && !gen2; useB++) {
#else
      // One login may fail: twice each key
      byte refused = 0;
      for (int i = 0; i < 4 && refused < 2 && !gen2; i++) {
        const int useB = i % 2;
#endif
        fieldReset();
        if (!selectProbe(tag) || !authWithKey(0, k, useB == 1)) continue;
        static const byte cmd[2] = { 0xA0, 0x00 };
        int8_t answer = rdr->ack(cmd, 2);
        rdr->field(false); // no data part is ever sent
        if (answer == 1) gen2 = true;
#if !defined(__AVR__)
        if (answer < 0) g_garbled = true; // other tags send a NAK
        refused += answer == 0;
#endif
        resetAuth();
      }
    }
  }
#if !defined(__AVR__)
  whole = whole || (!g_missed && !g_lost);
  }
  // Back after a whole round: its result counts
  if (whole && g_lost && !gone && !g_several) g_lost = !selectSure(1000) || !isTag(tag);
  if (!whole) g_lost = true;
#endif
  if (gen2) found(SP_MAGIC_GEN2);
  }
  resetAuth();
  fieldReset();
  // The probes may have met another tag
  if (g_several) { sendNoTag(); return; }
#if !defined(__AVR__)
  if (g_garbled && g_shaky <= shaky) noteGarbled(); // else counted
  // Skipped probes would read as "no features"
  if (g_lost) { sendError(SP_ERR_TAG_LOST, F("Tag lost")); return; }
#endif

  jBegin(SP_ST_OK);
  jUid(tag);
  byte atqaMsbFirst[2] = { tag.atqa[1], tag.atqa[0] };
  jHex(SP_KEY_ATQA, atqaMsbFirst, 2);
  jHex(SP_KEY_SAK, &tag.sak, 1);
  jStrP(SP_KEY_TYPE, typeName(tag.sak));
  if (hasGetver) jHex(SP_KEY_GETVER, getver, sizeof(getver));
#if WITH_CFG
  if (ntag) jHex(SP_KEY_SIG, sig, sigLen == 32 && !sigBits ? 32 : 0); // empty: no answer
#endif
  if (probe) {
    jArr(SP_KEY_MAGIC);
    for (byte i = 0; i < magicCount; i++) jItem(magic[i]);
    jClose(']');
  }
  if (atsLen > 0) jHex(SP_KEY_ATS, ats, atsLen);
  jEnd();
}

static int mfcBlockCount() {
  PiccType t = piccType(g_tag.sak);
  return (t == PT_4K) ? 256 : (t == PT_1K) ? 64 : 20;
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
static bool mfcBegin(MfcRequest &r, int count, bool needUid = false, bool withEnd = false) {
  if (!uidArgOk(needUid)) return false;
  if (!need(RK_BLOCK) || !need(RK_KEY)) return false;
  if (!parseHex(reqStr(RK_KEY), r.key, 6)) { sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid key (expected 12 hex characters)")); return false; }
  if (!reqIsInt(RK_BLOCK) || g_req[RK_BLOCK].i < 0 || g_req[RK_BLOCK].i > 255) { sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid block (0-255)")); return false; }
  if (!reqIsNull(RK_KEYB) && !reqIsBool(RK_KEYB)) { sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid keyb (expected true or false)")); return false; }
  // Reach a magic tag with a wrong SAK
  if (!reqIsNull(RK_ANYTYPE) && !reqIsBool(RK_ANYTYPE)) { sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid anytype (expected true or false)")); return false; }
  r.keyB = reqBool(RK_KEYB, false);
  r.block = g_req[RK_BLOCK].i;
  r.count = count;
  int last = r.block + r.count - 1;
#if WITH_CFG
  // Split writes: range of the whole write
  if (withEnd && !reqIsNull(RK_END)) {
    const int end = reqByte(RK_END);
    if (end < last) { sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid end")); return false; }
    last = end;
  }
#else
  (void)withEnd;
#endif
  if (!waitForCard(g_cardTimeoutMs)) { sendNoTag(); return false; }
  if (!reqBool(RK_ANYTYPE, false) && !isMifareClassic()) { refuseTag(SP_ERR_WRONG_TAG, F("Not a MIFARE Classic tag")); return false; }
  if (wrongUid()) return false;
  if (last >= mfcBlockCount()) { refuseTag(SP_ERR_INVALID_ARGUMENT, F("Block range outside the tag")); return false; }
  resetAuth();
#if !defined(__AVR__)
  g_fitSector = -1;
#endif
  return true;
}

#if defined(__AVR__)
static const byte WPROBE_TRIES = 1; // no flash left
static bool mfcAuth(const MfcRequest &r, int block) {
  if (authWithKey(block, r.key, r.keyB)) return true;
  return reselectCard() && authWithKey(block, r.key, r.keyB);
}
#else
#define WPROBE_TRIES patient(OSR_TRIES)
static const uint16_t UNKNOWN_KEY_MS = 400; // for one wrong key at bad contact
// Goes on in the session, else new tries
static bool mfcAuth(const MfcRequest &r, int block) {
  const int sector = sectorOf(block);
  const uint32_t start = millis();
  for (byte tries = 1;; tries++) {
    const bool used = g_session;
    if (authWithKey(block, r.key, r.keyB)) {
      if (tries > 1) noteGarbled();
      g_fitSector = sector;
      return true;
    }
    if (used) tries--;
    // Good contact: two refusals mean a wrong key
    const bool fits = sector == g_fitSector;
    if (tries >= (fits ? patient(2 * OSR_LOGINS) : g_shaky ? patient(OSR_LOGINS) : 2)
        || (!fits && tries >= OSR_LOGINS && millis() - start >= UNKNOWN_KEY_MS) || !reselectCard()) return false;
  }
}
#endif
// A garbled answer is no refusal
static bool mfcReadSure(const MfcRequest &r, int block, byte *buf) {
#if defined(__AVR__)
  return rdr->read16(block, buf) || (mfcAuth(r, block) && rdr->read16(block, buf));
#else
  byte refusals = 0;
  for (byte tries = 0; !rdr->read16(block, buf);) {
    if (rdr->isRefused()) refusals++;
    else noteGarbled();
    if (++tries >= patient(OSR_TRIES) || refusals == OSR_REFUSALS || !reselectCard() || !mfcAuth(r, block)) return false;
  }
  return true;
#endif
}

static int sectorsIn(int block, int count) {
  return sectorOf(block + count - 1) - sectorOf(block) + 1;
}

static void handleMfcRead() {
  if (!need(RK_COUNT)) return;
  int count = reqByte(RK_COUNT);
  // Reply data in the line buffer
  const int maxBlocks = min((int)MFC_MAX_BLOCKS, (int)(MAX_LINE + 1) / 16);
  if (count < 1 || count > maxBlocks) {
    sendErrorNum(SP_ERR_INVALID_ARGUMENT, F("Invalid count (1-"), maxBlocks, F(")"));
    return;
  }
  MfcRequest r;
  if (!mfcBegin(r, count)) return;
  byte *out = (byte *)g_line; // request no longer needed
  int total = sectorsIn(r.block, r.count), done = 0;
  for (int i = 0; i < r.count; i++) {
    int b = r.block + i;
    if (i == 0 || sectorOf(b) != sectorOf(b - 1)) {
      if (i > 0) sendProgress(++done, total);
      if (!mfcAuth(r, b)) { mfcFail(SP_ERR_AUTH_FAILED, F("Authentication failed"), b); return; }
    }
    byte buf[16];
    if (!mfcReadSure(r, b, buf)) {
      mfcFail(SP_ERR_READ_FAILED, F("Read failed"), b);
      return;
    }
    memcpy(out + i * 16, buf, 16);
  }
  if (total > 1) sendProgress(total, total);
  resetAuth();
  rdr->halt();
  jBegin(SP_ST_OK);
  jUid(g_tag);
  jStrP(SP_KEY_TYPE, tagTypeName());
  jInt(SP_KEY_BLOCK, r.block);
  jHex(SP_KEY_DATA, out, r.count * 16);
  jEnd();
}

// Half WRITE: ACK means writable, never sends data
static void handleMfcWProbe() {
  if (!fullRaw()) { sendError(SP_ERR_NOT_SUPPORTED, F("Write probe not tested on this reader chip")); return; }
  MfcRequest r;
  if (!mfcBegin(r, 1)) return;
  byte cmd[2] = { 0xA0, (byte)r.block };
  int8_t answer = 0;
#if defined(__AVR__)
  for (byte tries = WPROBE_TRIES; tries-- && answer != 1;) {
#else
  // Three NAKs: 4 bits carry no checksum
  byte refused = 0;
  for (byte tries = WPROBE_TRIES; tries-- && answer != 1 && refused < 3;) {
#endif
    if (!mfcAuth(r, r.block)) { mfcFail(SP_ERR_AUTH_FAILED, F("Authentication failed"), r.block); return; }
    answer = rdr->ack(cmd, 2);
    rdr->field(false); // no data part is ever sent
    resetAuth();
    fieldReset();
#if !defined(__AVR__)
    refused += answer == 0;
#endif
  }
  if (answer < 0) {
    sendErrorAt(SP_ERR_TAG_LOST, F("No valid answer to the write probe"), r.block);
    return;
  }
  jBegin(SP_ST_OK);
  jUid(g_tag);
  jStrP(SP_KEY_TYPE, tagTypeName());
  jInt(SP_KEY_BLOCK, r.block);
  jBool(SP_KEY_WRITABLE, answer == 1);
  jEnd();
}

// A lost answer is no refusal
static bool mfcWriteSure(const MfcRequest &r, int block, const byte *data) {
  if (TO_TAG(rdr->mfcWrite(block, data))) return true;
#if defined(__AVR__)
  (void)r;
  return false; // no flash left
#else
  return TO_TAG(rdr->mfcWriteAgain(block, data, r.key, r.keyB, g_tag, [](uint16_t ms) { delay(ms); }));
#endif
}

// Block 0 may have changed the UID
static bool mfcReadBack(const MfcRequest &r, int block, const byte *data, byte *buf) {
#if !defined(__AVR__)
  if (block == 0 && !rdr->read16(0, buf)) {
    const OsrTag old = g_tag;
    memcpy(g_tag.uid, data, 4);
    if (reselectCard() && mfcAuth(r, 0) && mfcReadSure(r, 0, buf)) {
      g_tag = old; // the reply names the tag asked for
      return true;
    }
    if (!g_lost) return false;
    g_lost = false;
    g_tag = old;
    return reselectCard() && mfcAuth(r, 0) && mfcReadSure(r, 0, buf);
  }
  if (block == 0) return true;
#else
  (void)data;
#endif
  return mfcReadSure(r, block, buf);
}

// Per sector: data blocks, read-back, then trailer
static void handleMfcWrite() {
  if (!need(RK_DATA)) return;
  char *hex = (char *)reqStr(RK_DATA);
  size_t len = strlen(hex) / 2;
  byte *data = (byte *)hex; // decoded in place
  if (len == 0 || strlen(hex) % 32 != 0 || len > (size_t)MFC_MAX_BLOCKS * 16 || !parseHex(hex, data, len)) {
    sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid data (hex, 1-64 blocks of 16 bytes)"));
    return;
  }
  int count = len / 16;
  // "block0" allows block 0 alone
  if (!reqIsNull(RK_BLOCK0) && !reqIsBool(RK_BLOCK0)) { sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid block0 (expected true or false)")); return; }
  const bool block0 = reqIsInt(RK_BLOCK) && g_req[RK_BLOCK].i == 0;
  if (block0 && !reqBool(RK_BLOCK0, false)) { sendError(SP_ERR_INVALID_ARGUMENT, F("Block 0 is not written by mfcwrite")); return; }
  if (block0 && count != 1) { sendError(SP_ERR_INVALID_ARGUMENT, F("Block 0 is written alone (one block)")); return; }
  // Proxmark3 wrbl: a wrong BCC bricks Gen 2
  if (block0 && (data[0] ^ data[1] ^ data[2] ^ data[3]) != data[4]) {
    sendErrorAt(SP_ERR_INVALID_ARGUMENT, F("Wrong BCC in block 0 (would make a magic card unusable)"), 0);
    return;
  }
  // Gen 2: SAK and ATQA from block 0
  if (block0 && (!classicSak(data[5]) || (data[6] & 0xC0) != 0)) {
    sendErrorAt(SP_ERR_INVALID_ARGUMENT, F("SAK or ATQA in block 0 not MIFARE Classic with a 4-byte UID (would make a magic card unusable)"), 0);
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
  if (!mfcBegin(r, count, true, true)) return;
  if (block0 && g_tag.uidLen != 4) {
    refuseTag(SP_ERR_WRONG_TAG, F("Block 0 is written only on tags with a 4-byte UID"));
    return;
  }
  int total = sectorsIn(r.block, r.count), done = 0;
  int i = 0;
  while (i < r.count) {
    int first = r.block + i;
    int end = i;
    while (end < r.count && sectorOf(r.block + end) == sectorOf(first)) end++;
    if (!mfcAuth(r, first)) { mfcFail(SP_ERR_AUTH_FAILED, F("Authentication failed"), first); return; }
    int trailer = -1;
    for (int j = i; j < end; j++) {
      int b = r.block + j;
      if (isTrailer(b)) { trailer = j; continue; }
      if (!mfcWriteSure(r, b, data + j * 16)) {
        mfcFail(SP_ERR_WRITE_FAILED, F("Write failed"), b);
        return;
      }
    }
    for (int j = i; j < end; j++) {
      int b = r.block + j;
      if (j == trailer) continue;
      byte buf[16];
      if (!mfcReadBack(r, b, data + j * 16, buf) || memcmp(buf, data + j * 16, 16) != 0) {
        mfcFail(SP_ERR_VERIFY_FAILED, F("Verification failed"), b);
        return;
      }
    }
    if (trailer >= 0 && !mfcWriteSure(r, r.block + trailer, data + trailer * 16)) {
      mfcFail(SP_ERR_WRITE_FAILED, F("Writing the sector trailer failed"), r.block + trailer);
      return;
    }
    i = end;
    if (total > 1) sendProgress(++done, total);
  }
  resetAuth();
  rdr->halt();
  jBegin(SP_ST_OK);
  jUid(g_tag);
  jStrP(SP_KEY_TYPE, tagTypeName());
  jInt(SP_KEY_BYTES, (int)len);
  jEnd();
}

static void handleRaw() {
  const char *hex = reqStr(RK_DATA);
  size_t len = strlen(hex) / 2;
  byte tx[64];
  if (!need(RK_DATA)) return;
  if (len == 0 || strlen(hex) % 2 != 0 || len > 62 || !parseHex(hex, tx, len)) { sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid data (hex, 1-62 bytes)")); return; }
  int bits = reqIsNull(RK_BITS) ? 0 : reqByte(RK_BITS);
  if (bits < 0 || bits > 7) { sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid bits (0-7)")); return; }
  if ((!reqIsNull(RK_CRC) && !reqIsBool(RK_CRC)) || (!reqIsNull(RK_WUPA) && !reqIsBool(RK_WUPA))) {
    sendError(SP_ERR_INVALID_ARGUMENT, F("crc and wupa must be true or false"));
    return;
  }
  bool crc = reqBool(RK_CRC, false);
  if (crc && bits != 0) { sendError(SP_ERR_INVALID_ARGUMENT, F("crc needs whole bytes (bits 0)")); return; }
#if WITH_CFG
  if ((bits && !(rdr->raw() & OSR_RAW_BITS)) || (!crc && !(rdr->raw() & OSR_RAW_NOCRC))) {
    sendError(SP_ERR_NOT_SUPPORTED, F("This reader chip sends only whole bytes with crc"));
    return;
  }
#endif
  uint32_t waitMs = reqIsNull(RK_TIMEOUT) ? RAW_DEFAULT_MS : g_cardTimeoutMs;
  if (waitMs > RAW_MAX_MS) waitMs = RAW_MAX_MS;
  rdr->mfcStop();
  fieldOn();
  bool wupa = reqBool(RK_WUPA, false);
  if (wupa) {
    rdr->halt();
    bool found = selectSure();
    if (!found && !g_several) {
      fieldReset(); // nothing is sent yet
      found = selectSure();
    }
    if (!found) { sendNoTag(); return; }
  }
  if (crc) {
    osrCrcA(tx, len, tx + len);
    len += 2;
  }
  byte rx[64], rxLen = sizeof(rx), rxBits = 0;
  if (!rawTransceive(tx, len, bits, rx, &rxLen, &rxBits, waitMs)) { sendError(SP_ERR_READ_FAILED, F("Receive error")); return; }
  jBegin(SP_ST_OK);
  jHex(SP_KEY_DATA, rx, rxLen);
  jInt(SP_KEY_BITS, rxBits);
  if (wupa) jUid(g_tag);
  jEnd();
}

static void handleField() {
  if (!need(RK_ON)) return;
  if (!reqIsBool(RK_ON)) { sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid on (expected true or false)")); return; }
  resetAuth();
  if (reqBool(RK_ON, false)) fieldOn();
  else rdr->field(false);
  jBegin(SP_ST_OK);
  jBool(SP_KEY_ON, fieldIsOn());
  jEnd();
}

#if WITH_CFG
// ---------------------------------------------------------------------------
// ISO 15693 (NFC-V)
// ---------------------------------------------------------------------------
static bool i15On() {
  if (!rdr->i15()) { sendError(SP_ERR_NOT_SUPPORTED, F("This reader chip has no ISO 15693")); return false; }
  if (g_i15 && fieldIsOn()) return true;
  g_i15 = i15Start();
  if (!g_i15) sendError(SP_ERR_INTERNAL, F("Switching to ISO 15693 failed"));
  return g_i15;
}

// Other tag commands start with the field off
static void i15Off() {
  if (!g_i15) return;
  g_i15 = false;
  rdr->field(false);
  delay(10);
}

// Printed order: E0 first, on the air last
static void jI15Uid(const uint8_t uid[8]) {
  byte b[8];
  for (byte i = 0; i < 8; i++) b[i] = uid[7 - i];
  jHex(SP_KEY_UID, b, 8);
}

static void i15NoTag() {
  g_several = OSR_ONE;
  checkReader();
  sendNoTag();
}

static void handleI15Inv() {
  if (!i15On()) return;
  OsrI15Tag tags[8];
  byte n;
  const uint32_t start = millis();
  while ((n = osrI15Inventory(*rdr, tags, 8)) == 0 && millis() - start < g_cardTimeoutMs && !isAppGone()) {
    tagWait(true);
    delay(30);
  }
  if (!n) { i15NoTag(); return; }
  tagWait(false);
  if (!rdr->i15Collisions()) g_i15 = i15Start(); // they are quiet
  jBegin(SP_ST_OK);
  jArr(SP_KEY_TAGS);
  for (byte i = 0; i < n; i++) {
    jSep(); jOpen('{');
    jI15Uid(tags[i].uid);
    jHex(SP_KEY_DSFID, &tags[i].dsfid, 1);
    jClose('}');
  }
  jClose(']');
  jEnd();
}

// Error reply naming an ISO 15693 tag
static void i15Error(const char *code, const __FlashStringHelper *msg, const uint8_t uid[8],
                     const byte *tagCode = nullptr) {
  errorBegin(code);
  g_out->print(msg);
  if (tagCode) hexOut(tagCode, 1);
  g_out->write('"');
  if (tagCode) jHex(SP_KEY_TAGCODE, tagCode, 1);
  jI15Uid(uid);
  jEnd();
}

// Waits for the tag; uid: wanted or found
static bool i15Wait(uint8_t uid[8], bool given) {
  const uint32_t start = millis();
  for (;;) {
    OsrI15Tag t;
    if (given && osrI15Present(*rdr, uid)) { tagWait(false); return true; }
    if (osrI15Inventory(*rdr, &t, 1)) {
      tagWait(false);
      if (given && memcmp(t.uid, uid, 8) != 0) {
        i15Error(SP_ERR_TAG_MISMATCH, F("Another tag is on the reader"), t.uid);
        return false;
      }
      memcpy(uid, t.uid, 8);
      return true;
    }
    if (millis() - start >= g_cardTimeoutMs || isAppGone()) break;
    tagWait(true);
    delay(30);
  }
  i15NoTag();
  return false;
}

static void handleI15Xfer() {
  if (!need(RK_DATA)) return;
  const char *hex = reqStr(RK_DATA);
  const size_t len = strlen(hex) / 2;
  byte tx[OSR_I15_MAX_DATA];
  if (len == 0 || strlen(hex) % 2 != 0 || len > sizeof(tx) || !parseHex(hex, tx, len)) {
    sendErrorNum(SP_ERR_INVALID_ARGUMENT, F("Invalid data (hex, 1-"), sizeof(tx), F(" bytes)"));
    return;
  }
  if (tx[0] == 0 || tx[0] == OSR_I15_INVENTORY || tx[0] == OSR_I15_STAY_QUIET
      || (tx[0] >= OSR_I15_CUSTOM && len < 2)) {
    sendError(SP_ERR_INVALID_ARGUMENT, F("Not a request with an answer"));
    return;
  }
  const bool readOnly = osrI15ReadOnly(tx[0]);
  const int flags = reqIsNull(RK_FLAGS) ? 0 : reqByte(RK_FLAGS);
  // Option bit: writes wait for another EOF
  if (flags != 0 && (flags != 0x40 || !readOnly)) {
    sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid flags (0, or 64 to read)"));
    return;
  }
  uint8_t uid[8];
  const bool given = g_req[RK_UID].t != JT_NONE;
  if (!given && !readOnly) { need(RK_UID); return; }
  if (given) {
    byte printed[8];
    if (!parseHex(reqStr(RK_UID), printed, 8)) { sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid uid")); return; }
    for (byte i = 0; i < 8; i++) uid[i] = printed[7 - i];
  }
  if (!i15On() || !i15Wait(uid, given)) return;

  byte *rx = (byte *)g_line; // request no longer needed
  byte n;
  OsrStatus st = OSR_ERROR;
  // Only reading is repeated
  for (byte i = 0; i < (readOnly ? OSR_TRIES : 1) && st != OSR_OK; i++) {
    n = 255;
    st = osrI15Request(*rdr, uid, tx, (byte)len, flags != 0, rx, &n);
  }
  if (st != OSR_OK) {
    if (!osrI15Present(*rdr, uid)) i15Error(SP_ERR_TAG_LOST, F("Tag lost"), uid);
    else if (readOnly) i15Error(SP_ERR_READ_FAILED, F("No valid answer"), uid);
    else i15Error(SP_ERR_WRITE_FAILED, F("No valid answer, the tag may have changed"), uid);
    return;
  }
  // DS13519 Tables 101, 102
  if (rx[0] & 0x01) {
    i15Error(SP_ERR_TAG_ERROR, F("The tag refused the request, error "), uid, n > 1 ? rx + 1 : nullptr);
    return;
  }
  jBegin(SP_ST_OK);
  jI15Uid(uid);
  jHex(SP_KEY_DATA, rx + 1, n - 1);
  jEnd();
}
#endif

// ---------------------------------------------------------------------------
// Reader chip: found at boot, set by cfgset
// ---------------------------------------------------------------------------
#if WITH_CFG
static TwoWire *g_wire = &Wire;
static bool g_wireOn = false;

#if defined(ARDUINO_ARCH_ESP32)
// As the app's chipPins(): flash, PSRAM, USB, UART0
#if defined(CONFIG_IDF_TARGET_ESP32)
static const uint8_t ESP_RESERVED[] = {1, 3, 6, 7, 8, 9, 10, 11, 16, 17, 20, 24, 28, 29,
                                       30, 31, 34, 35, 36, 37, 38, 39};
#elif defined(CONFIG_IDF_TARGET_ESP32S2)
static const uint8_t ESP_RESERVED[] = {19, 20, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32,
                                       43, 44, 46};
#elif defined(CONFIG_IDF_TARGET_ESP32S3)
static const uint8_t ESP_RESERVED[] = {19, 20, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32,
                                       33, 34, 35, 36, 37, 43, 44};
#elif defined(CONFIG_IDF_TARGET_ESP32C3)
static const uint8_t ESP_RESERVED[] = {12, 13, 14, 15, 16, 17, 18, 19, 20, 21};
#elif defined(CONFIG_IDF_TARGET_ESP32C5)
static const uint8_t ESP_RESERVED[] = {11, 12, 13, 14, 16, 17, 18, 19, 20, 21, 22};
#elif defined(CONFIG_IDF_TARGET_ESP32C6)
static const uint8_t ESP_RESERVED[] = {12, 13, 14, 16, 17, 24, 25, 26, 27, 28, 29, 30};
#elif defined(CONFIG_IDF_TARGET_ESP32H2)
static const uint8_t ESP_RESERVED[] = {7, 15, 16, 17, 18, 19, 20, 21, 23, 24, 26, 27};
#elif defined(CONFIG_IDF_TARGET_ESP32P4)
static const uint8_t ESP_RESERVED[] = {24, 25, 37, 38};
#elif defined(CONFIG_IDF_TARGET_ESP32S31)
static const uint8_t ESP_RESERVED[] = {26, 27, 28, 29, 30, 31, 32, 41, 58, 59};
#else
#error "ESP_RESERVED missing for this chip"
#endif

static bool espReserved(long p) {
  for (uint8_t r : ESP_RESERVED)
    if (p == r) return true;
  return false;
}
#endif

// Usable as SS, RST, SDA or SCL
static bool pinOk(long p) {
#if defined(OMNI_PINS)
  bool listed = p == OMNI_SDA || p == OMNI_SCL;
  for (int8_t f : g_pins) listed = listed || p == f;
  if (!listed) return false; // display, touch, SD, audio
#endif
#if defined(OMNI_LOW)
  for (int8_t l : g_low)
    if (p == l) return false; // heater gate
#endif
#if defined(ESP8266)
  return p >= 0 && p <= 16 && (p < 6 || p > 11) && p != 1 && p != 3; // flash, UART0
#elif defined(ARDUINO_ARCH_ESP32)
  return p >= 0 && p < 64 && digitalPinCanOutput(p) && !espReserved(p) && p != TX && p != RX;
#elif defined(NUM_DIGITAL_PINS)
  return p >= 0 && p < (long)NUM_DIGITAL_PINS;
#else
  return p >= 0 && p < 64;
#endif
}

// SDA/SCL pair the core can route
static bool i2cPinsOk(long sda, long scl) {
#if defined(ARDUINO_ARCH_RP2040)
  // RP2040 Table 280: I2C0 SDA 4n, I2C1 4n+2
  return sda <= 29 && scl <= 29 && sda % 2 == 0 && scl % 4 == sda % 4 + 1;
#elif defined(ESP8266) || defined(ARDUINO_ARCH_ESP32)
  return sda != scl;
#else
  (void)sda; (void)scl;
  return false; // pins fixed by the core
#endif
}

// SPI bus pin: another role stops SPI
static bool spiPin(long p) {
#if defined(OMNI_NO_SPI)
  (void)p;
  return false;
#else
#if defined(OMNI_SCK)
  const long pins[] = { OMNI_SCK, OMNI_MISO, OMNI_MOSI };
#elif defined(ARDUINO_ARCH_RP2040)
  const long pins[] = { PIN_SPI0_SCK, PIN_SPI0_MISO, PIN_SPI0_MOSI };
#elif defined(ESP8266) || defined(ARDUINO_ARCH_ESP32)
  const long pins[] = { SCK, MISO, MOSI };
#else
  const long pins[] = { PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI };
#endif
  for (long s : pins) {
    if (p == s) return true;
  }
  return false;
#endif
}

#if defined(OMNI_SHARED_WIRE)
// Wire runs from setup() on: touch shares it
// SPI when used only: pins may be IRQ/VEN
static void wireEnd() {
  SPI.begin(OMNI_SCK, OMNI_MISO, OMNI_MOSI, -1);
  // Weakest edges: stronger ones garbled commands (measured)
  for (int pin : { OMNI_SCK, OMNI_MOSI, SS_PIN })
    gpio_set_drive_capability((gpio_num_t)pin, GPIO_DRIVE_CAP_0);
  g_clSpi.hz = 6700000u; // slower and faster got garbled (measured)
}
static bool wireBegin() {
  SPI.end();
  g_wire = &Wire;
  return g_wireOn;
}
#else
static void wireEnd() {
#if defined(ARDUINO_ARCH_ESP32) || defined(ARDUINO_ARCH_RP2040)
  if (g_wireOn) g_wire->end();
#endif
#if !defined(OMNI_NO_SPI)
  if (g_wireOn) { // I2C setting may have used SPI pins
#if defined(ARDUINO_ARCH_ESP32)
    SPI.end(); // begin() alone skips a running bus
#endif
    SPI.begin();
  }
#endif
  g_wireOn = false;
}

// Wire on the configured pins; false if impossible
static bool wireBegin() {
  wireEnd();
  g_wire = &Wire;
#if defined(OMNI_SDA)
  // Board connector pins unless set
  const int8_t sda = g_cfg.sda >= 0 ? g_cfg.sda : OMNI_SDA;
  const int8_t scl = g_cfg.sda >= 0 ? g_cfg.scl : OMNI_SCL;
#else
  const int8_t sda = g_cfg.sda, scl = g_cfg.scl;
#endif
#if defined(ESP8266)
  if (sda >= 0) Wire.begin(sda, scl);
  else Wire.begin();
#elif defined(ARDUINO_ARCH_ESP32)
  if (sda >= 0 ? !Wire.begin(sda, scl) : !Wire.begin()) return false;
#elif defined(ARDUINO_ARCH_RP2040)
  if (sda >= 0) {
    g_wire = (sda % 4 == 0) ? &Wire : &Wire1;
    g_wire->setSDA(sda);
    g_wire->setSCL(scl);
  }
  g_wire->begin();
#else
  (void)sda; (void)scl; // core pins only
  Wire.begin();
#endif
  g_wire->setClock(100000u);
  g_wireOn = true;
  return true;
}
#endif
#endif

// Reader at the configured pins
static bool findReader() {
  rdr = nullptr;
#if WITH_CFG
  g_i15 = false;
  if (g_cfg.i2c) {
    if (!wireBegin()) return false;
    g_i2cBus.setPins(*g_wire, g_cfg.addr, g_cfg.rst);
    g_mfrc.setBus(&g_i2cBus);
    g_pnI2c.setPins(*g_wire, g_cfg.rst);
    g_pn532.setBus(&g_pnI2c);
    g_clI2c.setPins(*g_wire, g_cfg.addr, g_cfg.rst);
    g_clrc.setBus(&g_clI2c);
  } else {
    wireEnd();
    g_spiBus.setPins(g_cfg.ss, g_cfg.rst);
    g_mfrc.setBus(&g_spiBus);
    g_pnSpi.setPins(g_cfg.ss, g_cfg.rst);
    g_pn532.setBus(&g_pnSpi);
    g_clSpi.setPins(g_cfg.ss, g_cfg.rst);
    g_clrc.setBus(&g_clSpi);
  }
  if (g_cfg.chip == CHIP_CLRC663) {
    if (g_clrc.begin()) rdr = &g_clrc;
    return rdr != nullptr;
  }
  if (g_cfg.chip == CHIP_PN7150 || g_cfg.chip == CHIP_PN7160) {
    if (g_cfg.i2c) {
      g_ncI2c.setPins(*g_wire, g_cfg.addr, g_cfg.busy, g_cfg.rst);
      g_pn71.setBus(&g_ncI2c);
    } else { // PN7160B, PN7161B
      g_ncSpi.setPins(g_cfg.ss, g_cfg.busy, g_cfg.rst);
      g_pn71.setBus(&g_ncSpi);
    }
    if (g_pn71.begin()) rdr = &g_pn71;
    return rdr != nullptr;
  }
  if (g_cfg.chip == CHIP_PN5180) { // SPI only, parse refuses I2C
    g_p5Spi.setPins(g_cfg.ss, g_cfg.busy, g_cfg.rst);
    if (g_pn5180.begin()) rdr = &g_pn5180;
    return rdr != nullptr;
  }
  if (g_cfg.chip == CHIP_PN532) {
#if !defined(OMNI_SHARED_WIRE)
    // Fast mode (UM0701-02 6.2.4) if the wires can
    if (g_cfg.i2c) {
      g_wire->setClock(400000u);
      if (g_pn532.begin()) { rdr = &g_pn532; return true; }
      g_wire->setClock(100000u);
    }
#endif
    if (g_pn532.begin()) rdr = &g_pn532;
    return rdr != nullptr;
  }
  if (g_cfg.chip == CHIP_ST25R3916) { // no reset pin, IRQ optional
    if (g_cfg.i2c) {
      g_stI2c.setPins(*g_wire, g_cfg.busy);
      g_st25.setBus(&g_stI2c);
    } else {
      g_stSpi.setPins(g_cfg.ss, g_cfg.busy);
      g_st25.setBus(&g_stSpi);
    }
    if (g_st25.begin()) rdr = &g_st25;
    return rdr != nullptr;
  }
#endif
  if (g_mfrc.begin()) rdr = &g_mfrc;
  return rdr != nullptr;
}

#if WITH_CFG
// CLRC663 first: its probe only reads
static bool findEither() {
  const ReaderCfg c = g_cfg;
  g_cfg.chip = CHIP_CLRC663;
  g_cfg.rst = -1; // PDOWN only by cfgset
  for (uint8_t a = 0x2B; a >= 0x28; a--) {
    g_cfg.addr = a;
    if (findReader()) return true;
    if (!g_cfg.i2c) break;
  }
  g_cfg = c;
  g_cfg.chip = CHIP_MFRC522;
  if (findReader()) return true;
  g_cfg.chip = CHIP_PN532;
  g_cfg.addr = OsrPn532I2c::ADDR;
  g_cfg.rst = -1; // modules leave RSTPD_N open
  if (findReader()) return true;
  // Last: its probe byte writes to an MFRC522
  g_cfg.chip = CHIP_ST25R3916;
  g_cfg.addr = OsrSt25rI2c::ADDR;
  return findReader();
}
#endif

// Boot and "auto": SPI, then I2C
static bool autoFind() {
#if WITH_CFG
  g_cfg = DEFAULT_CFG;
#if defined(OMNI_SHARED_WIRE)
  g_cfg.i2c = true; // first: SPI drives header pins
  if (findEither()) return true;
  g_cfg = DEFAULT_CFG;
#elif !defined(OMNI_NO_SPI)
  if (findEither()) return true;
  g_cfg = DEFAULT_CFG;
  g_cfg.i2c = true;
  g_cfg.rst = -1;
#endif
  if (findEither()) return true;
  g_cfg = DEFAULT_CFG;
  wireEnd();
  return false;
#else
  return findReader();
#endif
}

static bool refindReader() {
#if WITH_CFG
  if (!g_cfg.autoFind) return findReader();
#endif
  return autoFind();
}

#if WITH_CFG
// "mfrc522,spi,ss=15,rst=0"; value split in place
static bool parseReaderCfg(char *v, ReaderCfg &c, bool &supported) {
  supported = true;
  if (strcmp_P(v, SP_CFG_AUTO) == 0) { c = DEFAULT_CFG; return true; }
  c = DEFAULT_CFG;
  c.autoFind = false;
  char *tok = strtok(v, ",");
  if (!tok) return false;
  if (strcmp_P(tok, SP_CHIP_PN532) == 0) { c.chip = CHIP_PN532; c.rst = -1; }
  else if (strcmp_P(tok, SP_CHIP_CLRC663) == 0) { c.chip = CHIP_CLRC663; c.rst = -1; }
#if !defined(OMNI_NO_PN5180)
  else if (strcmp_P(tok, SP_CHIP_PN5180) == 0) c.chip = CHIP_PN5180;
#endif
  else if (strcmp_P(tok, SP_CHIP_PN7150) == 0) c.chip = CHIP_PN7150;
  else if (strcmp_P(tok, SP_CHIP_PN7160) == 0) c.chip = CHIP_PN7160;
  else if (strcmp_P(tok, SP_CHIP_ST25R3916) == 0) { c.chip = CHIP_ST25R3916; c.rst = -1; }
  else if (strcmp_P(tok, SP_CHIP_MFRC522) != 0) return supported = false;
  tok = strtok(nullptr, ",");
  if (!tok) return false;
  const bool nci = c.chip == CHIP_PN7150 || c.chip == CHIP_PN7160;
  if (nci) c.rst = -1; // VEN must be named
  if (strcmp_P(tok, SP_BUS_I2C) == 0) {
    c.i2c = true;
    c.rst = -1;
    if (c.chip == CHIP_PN532) c.addr = OsrPn532I2c::ADDR;
    if (c.chip == CHIP_CLRC663) c.addr = 0x2B; // Elechouse module default
    if (c.chip == CHIP_ST25R3916) c.addr = OsrSt25rI2c::ADDR;
  }
#if defined(OMNI_NO_SPI)
  else { // no SPI at the connectors
    supported = strcmp_P(tok, SP_BUS_SPI) != 0;
    return false;
  }
#else
  else if (strcmp_P(tok, SP_BUS_SPI) != 0) return false;
#endif
  while ((tok = strtok(nullptr, ",")) != nullptr) {
    char *eq = strchr(tok, '=');
    if (!eq) return false;
    *eq = '\0';
    char *end;
    const long n = strtol(eq + 1, &end, 10);
    if (*end || end == eq + 1) return false;
    if (strcmp_P(tok, PSTR("rst")) == 0 && (n == -1 || pinOk(n))) c.rst = n;
    else if (strcmp_P(tok, PSTR("busy")) == 0 && c.chip == CHIP_PN5180 && pinOk(n)) c.busy = n;
    else if (strcmp_P(tok, PSTR("irq")) == 0 && (nci || c.chip == CHIP_ST25R3916) && pinOk(n)) c.busy = n;
    else if (strcmp_P(tok, PSTR("ss")) == 0 && !c.i2c && pinOk(n)) c.ss = n;
    else if (strcmp_P(tok, PSTR("sda")) == 0 && c.i2c && pinOk(n)) c.sda = n;
    else if (strcmp_P(tok, PSTR("scl")) == 0 && c.i2c && pinOk(n)) c.scl = n;
    else if (strcmp_P(tok, PSTR("addr")) == 0 && c.i2c && n >= 0x08 && n <= 0x77
             && (c.chip != CHIP_PN532 || n == OsrPn532I2c::ADDR)       // PN532: fixed
             && (c.chip != CHIP_ST25R3916 || n == OsrSt25rI2c::ADDR)   // ST25R3916: fixed
             && ((c.chip != CHIP_CLRC663 && !nci) || (n >= 0x28 && n <= 0x2B))) c.addr = n; // 01010xx
    else return false;
  }
  if ((c.sda < 0) != (c.scl < 0) || (c.sda >= 0 && !i2cPinsOk(c.sda, c.scl))) return false;
#if defined(OMNI_SHARED_WIRE)
  // Shared bus: its own pins, no GPIO role
  if (c.sda >= 0 && (c.sda != OMNI_SDA || c.scl != OMNI_SCL)) return false;
  if (c.rst == OMNI_SDA || c.rst == OMNI_SCL || c.busy == OMNI_SDA || c.busy == OMNI_SCL) return false;
  if (!c.i2c && (c.ss == OMNI_SDA || c.ss == OMNI_SCL)) return false;
#if defined(OMNI_I2C_TAKEN)
  for (uint8_t a : g_i2cTaken)
    if (c.i2c && c.addr == a) return false; // board chip, not a reader
#endif
#endif
  // PN5180: SPI with BUSY and RST, all distinct
  if (c.chip == CHIP_PN5180
      && (c.i2c || c.busy < 0 || c.rst < 0 || c.busy == c.ss || c.busy == c.rst))
    return false;
  // PN71xx: IRQ, VEN (rst) distinct; SPI: PN7160 only
  if (nci && (c.busy < 0 || c.rst < 0 || c.busy == c.rst
              || (c.i2c ? c.busy == c.sda || c.busy == c.scl
                        : c.chip != CHIP_PN7160 || c.busy == c.ss)))
    return false;
  // ST25R3916: no reset pin, IRQ off the bus
  if (c.chip == CHIP_ST25R3916
      && (c.rst >= 0 || (c.busy >= 0 && (c.i2c ? c.busy == c.sda || c.busy == c.scl : c.busy == c.ss))))
    return false;
  // SPI setting: no other role on its bus
  if (!c.i2c && (spiPin(c.ss) || (c.rst >= 0 && spiPin(c.rst)) || (c.busy >= 0 && spiPin(c.busy))))
    return false;
  return c.i2c ? (c.rst < 0 || (c.rst != c.sda && c.rst != c.scl)) : c.rst != c.ss;
}

static void printReaderCfg() {
  if (g_cfg.autoFind && !rdr) { g_out->print((const __FlashStringHelper *)SP_CFG_AUTO); return; }
  g_out->print((const __FlashStringHelper *)pgm_read_ptr(&CHIP_NAMES[g_cfg.chip]));
  g_out->write(',');
  if (g_cfg.i2c) {
    g_out->print(F("i2c"));
    if (g_cfg.sda >= 0) {
      g_out->print(F(",sda=")); g_out->print(g_cfg.sda);
      g_out->print(F(",scl=")); g_out->print(g_cfg.scl);
    }
    g_out->print(F(",addr=")); g_out->print(g_cfg.addr);
    if (g_cfg.chip == CHIP_PN7150 || g_cfg.chip == CHIP_PN7160) {
      g_out->print(F(",irq=")); g_out->print(g_cfg.busy);
    }
  } else {
    g_out->print(F("spi,ss=")); g_out->print(g_cfg.ss);
    if (g_cfg.chip == CHIP_PN5180) { g_out->print(F(",busy=")); g_out->print(g_cfg.busy); }
    if (g_cfg.chip == CHIP_PN7160) { g_out->print(F(",irq=")); g_out->print(g_cfg.busy); }
  }
  if (g_cfg.chip == CHIP_ST25R3916 && g_cfg.busy >= 0) { g_out->print(F(",irq=")); g_out->print(g_cfg.busy); }
  g_out->print(F(",rst=")); g_out->print(g_cfg.rst);
}

static bool cfgName() {
  if (!need(RK_NAME)) return false;
  if (strcmp_P(reqStr(RK_NAME), SP_CFG_READER) != 0) { sendError(SP_ERR_INVALID_ARGUMENT, F("Unknown setting (known: reader)")); return false; }
  return true;
}

static void sendCfg() {
  jBegin(SP_ST_OK);
  jStrP(SP_KEY_NAME, SP_CFG_READER);
  jKey(SP_KEY_VALUE);
  g_out->write('"');
  printReaderCfg();
  g_out->write('"');
  jEnd();
}

static void handleCfgGet() {
  if (cfgName()) sendCfg();
}

// Applies at once; not kept over a restart
static void handleCfgSet() {
  if (!cfgName()) return;
  if (!need(RK_VALUE)) return;
  ReaderCfg c;
  bool supported = true;
  if (g_req[RK_VALUE].t != JT_STR || !parseReaderCfg(g_req[RK_VALUE].p, c, supported)) {
    if (!supported) { sendError(SP_ERR_NOT_SUPPORTED, F("Reader chip or bus not supported")); return; }
    sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid reader setting (e.g. mfrc522,spi,ss=15,rst=0)"));
    return;
  }
  if (c.autoFind) autoFind();
  else { g_cfg = c; findReader(); }
  if (!rdr) { sendError(SP_ERR_NO_READER, F("No reader chip answers with this setting")); return; }
  sendCfg();
}
#endif

#if defined(OMNI_DISPLAY)
// True after an error reply
static bool saveFailed(const std::string &code, const std::string &message) {
  if (code.empty()) return false;
  jBegin(SP_ST_ERROR);
  jStr(SP_KEY_CODE, code.c_str());
  jStr(SP_KEY_ERROR, message.c_str());
  jEnd();
  return true;
}

// Saves tag passwords, asked on the screen
static void handlePwdSave() {
  if (!need(RK_NAME) || !need(RK_PWD) || !need(RK_PACK)) {
    osd::dropPasswords();
    return;
  }
  byte pwd[4], pack[2];
  const int32_t count = reqIsNull(RK_COUNT) ? 1 : reqInt(RK_COUNT, -1);
  const int32_t index = reqIsNull(RK_INDEX) ? 0 : reqInt(RK_INDEX, -1);
  if (g_req[RK_NAME].t != JT_STR || !parseHex(reqStr(RK_PWD), pwd, 4)
      || !parseHex(reqStr(RK_PACK), pack, 2) || (!reqIsNull(RK_UID) && !reqStr(RK_UID)[0])) {
    osd::dropPasswords();
    sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid name, pwd, pack or uid"));
    return;
  }
  const osd::SaveReply reply = osd::savePassword(index, count, reqStr(RK_NAME), pwd, pack, reqStr(RK_UID),
                                                 g_cardTimeoutMs, *g_out);
  memset(pwd, 0, sizeof pwd);
  memset(pack, 0, sizeof pack);
  if (saveFailed(reply.code, reply.message)) return;
  jBegin(SP_ST_OK);
  if (reply.saved) {
    jInt(SP_KEY_ADDED, reply.added);
    jInt(SP_KEY_RENAMED, reply.renamed);
  } else {
    jInt(SP_KEY_INDEX, index);
  }
  jEnd();
}

// Saves the Spoolman server, asked on the screen
static void handleSpoolSave() {
  if (!need(RK_URL)) return;
  const auto good = [](ReqKey k) { return reqIsNull(k) || g_req[k].t == JT_STR; };
  if (!good(RK_URL) || !good(RK_USER) || !good(RK_PASSWORD)) {
    sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid url, user or password"));
    return;
  }
  const osd::SaveReply reply = osd::saveServer(reqStr(RK_URL), reqStr(RK_USER), reqStr(RK_PASSWORD),
                                               g_cardTimeoutMs, *g_out);
  if (saveFailed(reply.code, reply.message)) return;
  jBegin(SP_ST_OK);
  jEnd();
}
#endif

#if WITH_UPDATE
static const uint32_t UPDATE_GAP_MS = 10000; // then given up
static uint32_t g_updateSize = 0; // 0: none is running
static uint32_t g_updateGot = 0;
static uint32_t g_updateMs = 0;
static bool g_updateFast = false; // UART_PORT has another speed

static void updateEnd() {
  osu::cancel();
  g_updateSize = 0;
  for (SerialIn &in : g_inputs) in.limit = MAX_LINE;
#if defined(OMNI_DISPLAY)
  osd::showUpdate(0, 0);
#endif
  if (g_updateFast) {
    UART_PORT.flush(); // the reply, still fast
    UART_PORT.updateBaudRate(115200);
  }
  g_updateFast = false;
}

#if defined(OMNI_DISPLAY)
static Stream *g_dataPort = nullptr; // sends a file now, null: none
static uint32_t g_dataMs = 0;

// Its interrupt must not meet the queue changing.
// It changes the same register, on this core.
static bool usbRoom(size_t bytes) {
  static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
  portENTER_CRITICAL(&lock);
  usb_serial_jtag_ll_disable_intr_mask(USB_SERIAL_JTAG_INTR_SERIAL_OUT_RECV_PKT);
  portEXIT_CRITICAL(&lock);
  const bool ok = USB_PORT.setRxBufferSize(bytes) != 0;
  if (!ok) USB_PORT.setRxBufferSize(LINE_BUF + 2);
  portENTER_CRITICAL(&lock);
  usb_serial_jtag_ll_ena_intr_mask(USB_SERIAL_JTAG_INTR_SERIAL_OUT_RECV_PKT);
  portEXIT_CRITICAL(&lock);
  return ok;
}

// Room for blocks at g_dataPort; false: no memory
static bool dataLines(bool on) {
  static char *longBuf = nullptr; // PSRAM, kept
  for (SerialIn &in : g_inputs) {
    if (in.port != g_dataPort) continue;
    if (in.port != &osu::net::port()) { // else it has the room
      if (on && !longBuf) longBuf = (char *)ps_malloc(UPDATE_LINE + 1);
      if (on && !longBuf) return false;
      if (in.port == &USB_PORT && !usbRoom((on ? UPDATE_LINE : LINE_BUF) + 2)) return false;
      in.buf = on ? longBuf : g_lineBufs[&in - g_inputs];
      in.len = 0; // a line cut off may be longer
    }
    in.limit = on ? UPDATE_LINE : MAX_LINE;
  }
  return true;
}

// Saved or given up
static void dataEnd() {
  osd::dropData();
  if (g_dataPort) dataLines(false);
  g_dataPort = nullptr;
}

static void handleDataGet() {
  osd::DataDate dates[osd::DataKinds];
  std::string noCard;
  if (!osd::dataDates(dates, &noCard)) { saveFailed(SP_ERR_NO_STORAGE, noCard); return; }
  jBegin(SP_ST_OK);
  bool anyUnused = false;
  for (const osd::DataDate &d : dates) { jStr(d.key, d.date.c_str()); anyUnused |= !d.isUsed; }
  if (anyUnused) {
    jArr(SP_KEY_UNUSED);
    for (const osd::DataDate &d : dates) if (!d.isUsed) { jSep(); jQuote(d.key); }
    jClose(']');
  }
  jEnd();
}

// Without "data": start; then one block per line
static void handleDataSave() {
  if (reqIsNull(RK_DATA)) {
    if (reqIsInt(RK_PACKED) && g_req[RK_PACKED].i == 0) { // the app gave up
      dataEnd();
      jBegin(SP_ST_OK);
      jEnd();
      return;
    }
    if (!need(RK_NAME) || !need(RK_SIZE) || !need(RK_PACKED) || !need(RK_SHA256)) return;
    if (g_req[RK_NAME].t != JT_STR || g_req[RK_SHA256].t != JT_STR || reqInt(RK_SIZE, -1) < 1 || reqInt(RK_PACKED, -1) < 1) {
      sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid name, size, packed or sha256"));
      return;
    }
    if (g_updateSize) { sendError(SP_ERR_BUSY, F("An update is running")); return; }
    dataEnd();
    const osd::DataAnswer answer = osd::beginData(reqStr(RK_NAME), reqInt(RK_SIZE, 0), reqInt(RK_PACKED, 0), reqStr(RK_SHA256));
    if (saveFailed(answer.code, answer.message)) return;
    g_dataPort = g_out;
    g_dataMs = millis();
    if (!dataLines(true)) {
      dataEnd();
      sendError(SP_ERR_INTERNAL, F("Not enough memory"));
      return;
    }
    jBegin(SP_ST_OK);
    jInt(SP_KEY_OFFSET, 0);
    jInt(SP_KEY_MAXLINE, UPDATE_LINE);
    jEnd();
    return;
  }
  if (g_dataPort != g_out) { sendError(SP_ERR_INVALID_ARGUMENT, F("No file is being sent")); return; }
  g_dataMs = millis();
  if (!need(RK_OFFSET)) return;
  const size_t len = g_req[RK_DATA].t == JT_STR ? g_req[RK_DATA].n / 2 : 0;
  byte *data = (byte *)g_req[RK_DATA].p;
  if (reqInt(RK_OFFSET, -1) < 0 || len == 0 || len > UPDATE_BLOCK || !parseHex(reqStr(RK_DATA), data, len)) {
    sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid offset or data"));
    return;
  }
  const osd::DataAnswer answer = osd::addData(reqInt(RK_OFFSET, 0), data, len);
  if (!osd::isTakingData()) dataEnd(); // the next request may follow at once
  if (saveFailed(answer.code, answer.message)) return;
  jBegin(SP_ST_OK);
  jInt(SP_KEY_OFFSET, osd::dataOffset());
  jEnd();
}
#endif

static void restartIntoUpdate() {
  g_out->flush();
  delay(100);
#if WITH_NET
  osu::net::end(); // the app notices it at once
#endif
#if defined(OMNI_DISPLAY)
  osd::prepareRestart();
#endif
  ESP.restart();
}

// Without "data": start; then one block per line
static void handleFwUpdate() {
  g_updateMs = millis();
  if (reqIsNull(RK_DATA)) {
    const int32_t size = reqInt(RK_SIZE, -1);
    const int32_t baud = reqIsNull(RK_BAUD) ? 115200 : reqInt(RK_BAUD, -1);
    if (size == 0) { // the app gave up
      jBegin(SP_ST_OK);
      jEnd();
      updateEnd();
      return;
    }
    byte md5[16];
    if (!need(RK_SIZE) || !need(RK_MD5)) return;
    if (size < 0 || !parseHex(reqStr(RK_MD5), md5, sizeof(md5)) || baud < 115200 || baud > 921600) {
      sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid size, md5 or baud (115200-921600)"));
      return;
    }
    if (g_updateSize) updateEnd();
#if defined(OMNI_DISPLAY)
    dataEnd();
#endif
    const osu::Begun begun = osu::begin(size, reqStr(RK_MD5));
    if (begun != osu::Begun::Yes) {
      if (begun == osu::Begun::NoRoom) sendError(SP_ERR_NO_STORAGE, F("No room for a second firmware"));
      else sendError(SP_ERR_WRITE_FAILED, F("Press RST or unplug the board once, then try again"));
      return;
    }
    g_updateSize = size;
    g_updateGot = 0;
    for (SerialIn &in : g_inputs)
      if (in.port == g_out) in.limit = UPDATE_LINE;
#if defined(OMNI_DISPLAY)
    osd::showUpdate(0, size);
#endif
    g_updateFast = g_out == &UART_PORT && baud != 115200;
    jBegin(SP_ST_OK);
    jInt(SP_KEY_OFFSET, 0);
    jInt(SP_KEY_MAXLINE, UPDATE_LINE);
    if (g_updateFast) jInt(SP_KEY_BAUD, baud);
    jEnd();
    if (g_updateFast) {
      UART_PORT.flush();
      UART_PORT.updateBaudRate(baud);
    }
    return;
  }
  if (!g_updateSize) { sendError(SP_ERR_INVALID_ARGUMENT, F("No update is running")); return; }
  if (!need(RK_OFFSET) || !need(RK_MD5)) return;
  if (!reqIsInt(RK_OFFSET)) { sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid offset")); return; }
  const size_t len = g_req[RK_DATA].t == JT_STR ? g_req[RK_DATA].n / 2 : 0;
  byte *data = (byte *)g_req[RK_DATA].p;
  if (len == 0 || len > g_updateSize - g_updateGot || !parseHex(reqStr(RK_DATA), data, len)) {
    sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid data"));
    return;
  }
  if (!osu::isIntact(data, len, reqStr(RK_MD5))) { // the app sends it again
    sendError(SP_ERR_INVALID_ARGUMENT, F("The data arrived damaged"));
    return;
  }
  // Twice or missing: the reply says where
  if (g_req[RK_OFFSET].i == (int32_t)g_updateGot) {
    const osu::Written written = osu::write(data, len);
    if (written != osu::Written::Yes) {
      if (written == osu::Written::WrongChip) sendError(SP_ERR_NOT_SUPPORTED, F("This firmware is not for this chip"));
      else sendError(SP_ERR_WRITE_FAILED, F("Writing the new firmware failed"));
      updateEnd();
      return;
    }
    g_updateGot += len;
#if defined(OMNI_DISPLAY)
    osd::showUpdate(g_updateGot, g_updateSize);
#endif
  }
  const bool done = g_updateGot == g_updateSize;
  if (done && !osu::finish()) {
    sendError(SP_ERR_VERIFY_FAILED, F("The new firmware arrived damaged"));
    updateEnd();
    return;
  }
  jBegin(SP_ST_OK);
  jInt(SP_KEY_OFFSET, g_updateGot);
  jEnd();
  if (done) restartIntoUpdate();
}
#endif

#if WITH_WIFI
// Any input ends it, even an empty line
static bool wifiStopped() {
  return g_out->available() > 0;
}

// false after an error reply
static bool wifiDone(const osu::station::Result &result) {
  using Kind = osu::station::Result::Kind;
  if (result.kind == Kind::Good) return true;
  if (result.kind == Kind::Stopped) { sendError(SP_ERR_CANCELLED, F("Cancelled")); return false; }
  jBegin(SP_ST_ERROR);
  jStrP(SP_KEY_CODE, result.kind == Kind::Wifi ? SP_ERR_WIFI_FAILED
                     : result.kind == Kind::Download ? SP_ERR_DOWNLOAD_FAILED : SP_ERR_UPDATE_REFUSED);
  jStr(SP_KEY_ERROR, result.text.render().c_str());
  jEnd();
  return false;
}

// Empty name: forget the network
static void handleWifiSet() {
  if (!need(RK_SSID)) return;
  const bool good = g_req[RK_SSID].t == JT_STR && (reqIsNull(RK_PASSWORD) || g_req[RK_PASSWORD].t == JT_STR);
  if (!good) { sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid ssid or password")); return; }
  const std::string ssid = reqStr(RK_SSID);
  std::string password = reqStr(RK_PASSWORD);
  if (!ssid.empty() && !osc::wifiEntryError(ssid, password).isEmpty()) {
    osc::wipe(&password);
    sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid ssid or password"));
    return;
  }
  if (ssid.empty()) {
    osu::station::forget();
  } else {
    const osu::station::Result result = osu::station::store(ssid, password, wifiStopped);
    osc::wipe(&password);
    if (!wifiDone(result)) return;
  }
  handleWifiGet();
}

// With install the next start runs it
static void handleFwFromWeb(bool install) {
  const bool good = (reqIsNull(RK_URL) || g_req[RK_URL].t == JT_STR)
      && (reqIsNull(RK_FW) || reqInt(RK_FW, 0) > 0);
  const std::string address = reqStr(RK_URL);
  if (!good || (!address.empty() && !osc::release::addressError(address).isEmpty())) {
    sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid url (http or https, ends with .bin) or fw"));
    return;
  }
  const int version = reqInt(RK_FW, 0);
  if (g_updateSize) updateEnd();
  osc::release::Offer offer;
  int percent = -1;
  const osu::station::Result result = install
      ? osu::station::install(address, version, wifiStopped, [&percent](uint32_t bytes, uint32_t all) {
          const int now = (uint64_t)bytes * 100 / all;
          if (now != percent) sendProgress(bytes, all);
          percent = now;
        }, &offer)
      : osu::station::look(address, wifiStopped, &offer);
  if (!wifiDone(result)) return;
  jBegin(SP_ST_OK);
  if (offer.version) jInt(SP_KEY_FW, offer.version);
  if (offer.size) jInt(SP_KEY_SIZE, offer.size);
  jEnd();
  if (install) restartIntoUpdate();
}
#endif

#if WITH_NET
// Key of the network password for apps
static void handleWifiPwd() {
  osc::access::Access access;
  byte salt[osc::access::SaltSize], key[osc::access::KeySize];
  if (!reqIsNull(RK_KEY)) {
    const int32_t rounds = reqInt(RK_ROUNDS, 0);
    const bool good = parseHex(reqStr(RK_SALT), salt, sizeof(salt)) && parseHex(reqStr(RK_KEY), key, sizeof(key));
    if (good) {
      access.salt.assign((const char *)salt, sizeof(salt));
      access.key.assign((const char *)key, sizeof(key));
      access.rounds = rounds > 0 ? rounds : 0;
    }
    if (!access.isGood()) { sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid key, salt or rounds")); return; }
  }
  if (!osu::net::protect(access)) { sendError(SP_ERR_NO_STORAGE, F("The password could not be saved")); return; }
  handleWifiGet();
}

static void sendLoginNeeded(const __FlashStringHelper *text) {
  const osu::net::Challenge c = osu::net::challenge();
  jBegin(SP_ST_ERROR);
  jStrP(SP_KEY_CODE, SP_ERR_LOGIN_NEEDED);
  jKey(SP_KEY_ERROR); g_out->write('"'); g_out->print(text); g_out->write('"');
  jHex(SP_KEY_SALT, (const byte *)c.salt.data(), c.salt.size());
  jInt(SP_KEY_ROUNDS, c.rounds);
  jHex(SP_KEY_NONCE, (const byte *)c.nonce.data(), c.nonce.size());
  addNetwork();
  jEnd();
}

static void handleLogin() {
  byte proof[osc::access::KeySize];
  const bool good = parseHex(reqStr(RK_PROOF), proof, sizeof(proof));
  if (!osu::net::login(good ? osc::Bytes((const char *)proof, sizeof(proof)) : osc::Bytes())) {
    sendLoginNeeded(F("The password is wrong"));
    return;
  }
  jBegin(SP_ST_READY);
  addIdentity();
  jEnd();
}

// The app gets the first line without asking
static void greetApp() {
  g_out = &osu::net::port();
  for (SerialIn &in : g_inputs) {
    if (in.port != g_out) continue;
    in.buf = osu::net::lineBuffer();
    in.len = 0;
    in.overflow = false;
    in.limit = MAX_LINE;
  }
  if (osu::net::needsLogin()) { sendLoginNeeded(F("This reader needs a password")); return; }
  jBegin(SP_ST_READY);
  addIdentity();
  jEnd();
}

static void serveNet() {
#if WITH_WIFI
  osu::station::tick();
  const bool joined = osu::station::isJoined();
#else
  const bool joined = osd::isJoined();
#endif
  if (osu::net::tick(joined)) greetApp();
}
#endif

// Its name in flash; nullptr: unknown
static PGM_P knownCmd(const char *cmd) {
  for (const char *const &c : SUPPORTED_CMDS)
    if (strcmp_P(cmd, (PGM_P)pgm_read_ptr(&c)) == 0) return (PGM_P)pgm_read_ptr(&c);
  return nullptr;
}

#if WITH_NET
// A tag process takes several commands: one PC
static const uint32_t OWNER_MS = 3000;
static Stream *g_owner = nullptr;
static uint32_t g_ownerMs = 0;

static bool ownReader() {
#if defined(OMNI_DISPLAY)
  if (g_out == &osd::link()) return true; // osd::admit() decides
#endif
  bool sending = g_updateSize != 0;
#if defined(OMNI_DISPLAY)
  sending = sending || g_dataPort;
#endif
  if (g_owner && g_owner != g_out && (sending || millis() - g_ownerMs < OWNER_MS)) return false;
  g_owner = g_out;
  g_ownerMs = millis();
  return true;
}
#endif

#if defined(USB_PORT)
// HWCDC::begin() forgets a packet that came before it.
// Unread, it blocks all others until power off.
static void usbDrain() {
  uint8_t early[64];
  if (usb_serial_jtag_ll_rxfifo_data_available()) usb_serial_jtag_ll_read_rxfifo(early, sizeof(early));
}
#endif

// ---------------------------------------------------------------------------
void setup() {
#if defined(OMNI_LOW)
  for (int8_t l : g_low) {
    pinMode(l, OUTPUT);
    digitalWrite(l, LOW); // heater off
  }
#endif
#if WITH_UPDATE
  UART_PORT.setRxBufferSize(LINE_BUF + 2); // fast blocks must fit
#endif
  UART_PORT.begin(115200);
#if defined(ARDUINO_ARCH_RP2040)
  Serial.ignoreFlowControl(true); // send without DTR, e.g. Windows
#endif
#if defined(USB_PORT)
  USB_PORT.setRxBufferSize(LINE_BUF + 2); // core drops bytes when full
  USB_PORT.begin();
  usbDrain();
#endif
#if defined(OMNI_SCK) && defined(ARDUINO_ARCH_RP2040)
  SPI.setSCK(OMNI_SCK);
  SPI.setRX(OMNI_MISO);
  SPI.setTX(OMNI_MOSI);
#endif
#if !defined(OMNI_NO_SPI) && !defined(OMNI_SHARED_WIRE)
  SPI.begin();
#endif
#if defined(OMNI_SHARED_WIRE)
  g_wireOn = Wire.begin(OMNI_SDA, OMNI_SCL); // once; touch uses it too
#endif
#if defined(OMNI_DISPLAY)
  osd::begin(FW_VERSION, OMNI_BOARD); // UI task on core 0
#endif
  autoFind();
  delay(50);

  for (SerialIn &in : g_inputs) {
    g_out = in.port;
#if defined(ESP8266)
    g_out->write('\n'); // ends the boot ROM's output
#endif
    jBegin(SP_ST_READY);
    addIdentity();
    jEnd();
  }
  g_out = &UART_PORT;
#if WITH_NET
  char mcu[16];
  mcuName(mcu);
  osu::net::Board board;
  board.mcu = mcu;
#if defined(OMNI_BOARD)
  board.board = BOARD_ID;
#endif
  board.firmware = FW_VERSION;
  board.protocol = SP_PROTOCOL_VERSION;
  board.lineBytes = UPDATE_LINE;
#if defined(OMNI_DISPLAY)
  board.used = osd::holdRadio;
#endif
  osu::net::begin(board);
#if WITH_WIFI
  osu::station::begin();
#endif
#endif
}

// Events: only "progress" so far
static void handleSubscribe() {
  if (!need(RK_EVENTS)) return;
  if (g_req[RK_EVENTS].t != JT_ARR) { sendError(SP_ERR_INVALID_ARGUMENT, F("events must be a list")); return; }
  bool progress = false;
  // Walk the list again, strings decoded in place
  g_jp = g_req[RK_EVENTS].p + 1;
  g_je = g_req[RK_EVENTS].p + g_req[RK_EVENTS].n - 1;
  for (;;) {
    JVal ev;
    memset(&ev, 0, sizeof(ev));
    if (!jsonValue(&ev, 1)) break;
    if (ev.t == JT_STR && strcmp_P(ev.p, SP_EV_PROGRESS) == 0) progress = true;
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

// Options of every command; false: error reply sent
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
#if defined(OMNI_DISPLAY)
  g_cardTimeoutMs = osd::searchMs(g_out, g_cardTimeoutMs);
#endif
  return true;
}

static void handleRequest() {
  if (!parseRequest()) { sendError(SP_ERR_INVALID_JSON, F("Invalid JSON command")); return; }

  const char *cmd = reqStr(RK_CMD);
  size_t n = min(strlen(cmd), sizeof(g_reqCmd) - 1);
  while (n > 0 && ((byte)cmd[n] & 0xC0) == 0x80) n--; // whole UTF-8 characters
  memcpy(g_reqCmd, cmd, n);
  g_reqCmd[n] = '\0';
  if (!reqIsNull(RK_ID)) {
    int32_t v = reqInt(RK_ID, 0);
    if (v < 1) { sendError(SP_ERR_INVALID_ARGUMENT, F("Invalid id (expected an integer 1-2147483647)")); return; }
    g_reqId = v;
  }
  if (!applyOptions()) return;
#if WITH_NET
  if (isFromNet() && strcmp_P(cmd, SP_CMD_LOGIN) == 0) { handleLogin(); return; }
  if (isFromNet() && osu::net::needsLogin()) { sendLoginNeeded(F("This reader needs a password")); return; }
  if (PGM_P known = knownCmd(cmd)) {
    if (!isAllowedHere(known)) {
      sendError(SP_ERR_NOT_SUPPORTED, isFromNet() ? F("Only over USB") : F("Only over Wi-Fi"));
      return;
    }
  }
#endif
  // Every tag command needs a reader chip
  const bool general = strcmp_P(cmd, SP_CMD_PING) == 0 || strcmp_P(cmd, SP_CMD_SUBSCRIBE) == 0
#if WITH_CFG
      || strcmp_P(cmd, SP_CMD_CFG_GET) == 0 || strcmp_P(cmd, SP_CMD_CFG_SET) == 0
#endif
#if defined(OMNI_DISPLAY)
      || strcmp_P(cmd, SP_CMD_PWD_SAVE) == 0 || strcmp_P(cmd, SP_CMD_SPOOL_SAVE) == 0
      || strcmp_P(cmd, SP_CMD_DATA_GET) == 0 || strcmp_P(cmd, SP_CMD_DATA_SAVE) == 0
#endif
#if WITH_UPDATE
      || strcmp_P(cmd, SP_CMD_FW_UPDATE) == 0
#endif
#if WITH_WIFI
      || strcmp_P(cmd, SP_CMD_WIFI_SET) == 0
      || strcmp_P(cmd, SP_CMD_FW_CHECK) == 0 || strcmp_P(cmd, SP_CMD_FW_LOAD) == 0
#endif
#if WITH_NET
      || strcmp_P(cmd, SP_CMD_WIFI_GET) == 0 || strcmp_P(cmd, SP_CMD_WIFI_PWD) == 0
#endif
      ;
#if WITH_NET
  const bool changes = !general || strcmp_P(cmd, SP_CMD_CFG_SET) == 0 || strcmp_P(cmd, SP_CMD_FW_UPDATE) == 0
      || strcmp_P(cmd, SP_CMD_WIFI_PWD) == 0
#if WITH_WIFI // the last two end a network connection
      || strcmp_P(cmd, SP_CMD_FW_LOAD) == 0 || strcmp_P(cmd, SP_CMD_FW_CHECK) == 0
      || strcmp_P(cmd, SP_CMD_WIFI_SET) == 0
#endif
#if defined(OMNI_DISPLAY)
      || strcmp_P(cmd, SP_CMD_PWD_SAVE) == 0 || strcmp_P(cmd, SP_CMD_SPOOL_SAVE) == 0
      || strcmp_P(cmd, SP_CMD_DATA_SAVE) == 0
#endif
      ;
  if (changes && knownCmd(cmd) && !ownReader()) {
    sendError(SP_ERR_BUSY, F("The reader is in use over its other connection"));
    return;
  }
#endif
#if defined(OMNI_DISPLAY)
  // Shared with the screens: first come, first served
  if (changes && knownCmd(cmd) && !osd::admit(g_out)) {
    sendError(SP_ERR_BUSY, F("The reader is in use on the screen of this device"));
    return;
  }
#endif
  if (!general && knownCmd(cmd) && !rdr && !refindReader()) {
    sendError(SP_ERR_NO_READER, F("No reader chip found (check the wiring)"));
    return;
  }
#if WITH_CFG
  if (!general && knownCmd(cmd) && strncmp_P(cmd, PSTR("i15"), 3) != 0) i15Off();
#endif

  if (strcmp_P(cmd, SP_CMD_PING) == 0) {
    jBegin(SP_ST_OK);
    addIdentity();
    jEnd();
  } else if (strcmp_P(cmd, SP_CMD_SUBSCRIBE) == 0) {
    handleSubscribe();
  } else if (strcmp_P(cmd, SP_CMD_SCAN) == 0) {
    handleScan();
  } else if (strcmp_P(cmd, SP_CMD_NTAG_READ) == 0) {
    handleNtagRead();
  } else if (strcmp_P(cmd, SP_CMD_NTAG_WRITE) == 0) {
    handleNtagWrite();
  } else if (strcmp_P(cmd, SP_CMD_NTAG_PROTECT) == 0) {
    handleNtagProtect();
  } else if (strcmp_P(cmd, SP_CMD_NTAG_UNPROTECT) == 0) {
    handleNtagUnprotect();
  } else if (strcmp_P(cmd, SP_CMD_NTAG_LOCK) == 0) {
    handleNtagLock();
  } else if (strcmp_P(cmd, SP_CMD_SELECT) == 0) {
    handleSelect();
  } else if (strcmp_P(cmd, SP_CMD_MFC_READ) == 0) {
    handleMfcRead();
  } else if (strcmp_P(cmd, SP_CMD_MFC_WRITE) == 0) {
    handleMfcWrite();
  } else if (strcmp_P(cmd, SP_CMD_RAW) == 0) {
    handleRaw();
  } else if (strcmp_P(cmd, SP_CMD_FIELD) == 0) {
    handleField();
  } else if (strcmp_P(cmd, SP_CMD_MFC_WPROBE) == 0) {
    handleMfcWProbe();
#if WITH_CFG
  } else if (strcmp_P(cmd, SP_CMD_CFG_GET) == 0) {
    handleCfgGet();
  } else if (strcmp_P(cmd, SP_CMD_CFG_SET) == 0) {
    handleCfgSet();
  } else if (strcmp_P(cmd, SP_CMD_I15_INV) == 0) {
    handleI15Inv();
  } else if (strcmp_P(cmd, SP_CMD_I15_XFER) == 0) {
    handleI15Xfer();
#endif
#if defined(OMNI_DISPLAY)
  } else if (strcmp_P(cmd, SP_CMD_PWD_SAVE) == 0) {
    handlePwdSave();
  } else if (strcmp_P(cmd, SP_CMD_SPOOL_SAVE) == 0) {
    handleSpoolSave();
  } else if (strcmp_P(cmd, SP_CMD_DATA_GET) == 0) {
    handleDataGet();
  } else if (strcmp_P(cmd, SP_CMD_DATA_SAVE) == 0) {
    handleDataSave();
#endif
#if WITH_UPDATE
  } else if (strcmp_P(cmd, SP_CMD_FW_UPDATE) == 0) {
    handleFwUpdate();
#endif
#if WITH_WIFI
  } else if (strcmp_P(cmd, SP_CMD_WIFI_SET) == 0) {
    handleWifiSet();
  } else if (strcmp_P(cmd, SP_CMD_FW_CHECK) == 0) {
    handleFwFromWeb(false);
  } else if (strcmp_P(cmd, SP_CMD_FW_LOAD) == 0) {
    handleFwFromWeb(true);
#endif
#if WITH_NET
  } else if (strcmp_P(cmd, SP_CMD_WIFI_GET) == 0) {
    handleWifiGet();
  } else if (strcmp_P(cmd, SP_CMD_WIFI_PWD) == 0) {
    handleWifiPwd();
#endif
  } else {
    sendError(SP_ERR_UNKNOWN_COMMAND, F("Unknown command"));
  }
}

#if WITH_NET
// Requests may hold passwords, refused ones too
static void wipeLine() {
  if (isFromNet() && !osu::net::lineBuffer()) return; // freed with the connection
  for (SerialIn &in : g_inputs)
    if (in.port == g_out) memset(in.buf, 0, in.limit);
}
#endif

void loop() {
#if WITH_NET
  serveNet();
#endif
  LineResult r = readLine();
#if WITH_UPDATE && !defined(OMNI_DISPLAY) // its screens decide
  // Good: it hears the app or keeps running
  if (r != LINE_NONE || millis() > UPDATE_GAP_MS) osu::confirm();
#endif
  if (r == LINE_NONE) {
#if WITH_UPDATE
    if (g_updateSize) {
      bool gone = millis() - g_updateMs > UPDATE_GAP_MS;
#if WITH_NET
      gone = gone || (g_owner == &osu::net::port() && !osu::net::lineBuffer());
#endif
      if (gone) {
        updateEnd();
#if defined(OMNI_DISPLAY)
        osd::done(&osu::net::port());
#endif
      }
      delay(1);
      return;
    }
#endif
#if defined(OMNI_DISPLAY)
    if (g_dataPort) {
      if (millis() - g_dataMs > UPDATE_GAP_MS || (g_dataPort == &osu::net::port() && !osu::net::lineBuffer())) {
        const Stream *port = g_dataPort;
        dataEnd();
        osd::done(port);
      }
      delay(1);
      return;
    }
#endif
    // AVR: 115 bytes in 10 ms
#if defined(OMNI_DISPLAY)
    delay(2); // the screens wait for every answer
#elif WITH_NET
    delay(osu::net::lineBuffer() ? 1 : 10);
#elif !defined(__AVR__)
    delay(10);
#endif
    return;
  }
#if defined(OMNI_DISPLAY) && defined(OSD_SCRIPT)
  if (r == LINE_OK && osd::script(g_reqText, g_out, USB_PORT)) return;
#endif

  g_inRequest = true;
  g_reqId = 0;
  g_reqCmd[0] = '\0';
  g_cardTimeoutMs = CARD_TIMEOUT_MS;
  if (r == LINE_TOO_LONG) sendError(SP_ERR_LINE_TOO_LONG, F("Line too long"));
  else handleRequest();
  g_inRequest = false;
#if WITH_NET
  wipeLine();
  if (g_owner == g_out) g_ownerMs = millis();
#endif
#if defined(OMNI_DISPLAY)
  if (!g_updateSize && !g_dataPort) osd::done(g_out); // else at its end
#endif
}
