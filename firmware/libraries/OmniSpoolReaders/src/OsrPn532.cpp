#include "OsrPn532.h"

#if !defined(__AVR__)

#include <string.h>

namespace {
// Commands, UM0701-02 chapter 7
const uint8_t CmdGetFirmwareVersion = 0x02;
const uint8_t CmdReadRegister = 0x06;
const uint8_t CmdWriteRegister = 0x08;
const uint8_t CmdSetParameters = 0x12;
const uint8_t CmdSamConfiguration = 0x14;
const uint8_t CmdRfConfiguration = 0x32;
const uint8_t CmdInDataExchange = 0x40;
const uint8_t CmdInCommunicateThru = 0x42;
const uint8_t CmdInDeselect = 0x44;
const uint8_t CmdInListPassiveTarget = 0x4A;
const uint8_t CmdInSelect = 0x54;

// CIU registers, PN532/C1 table 7.6
const uint16_t RegTxMode = 0x6302;
const uint16_t RegRxMode = 0x6303;
const uint16_t RegTxControl = 0x6304;
const uint16_t RegStatus2 = 0x6338;
const uint16_t RegControl = 0x633C;
const uint16_t RegBitFraming = 0x633D;

const uint8_t Ack[6] = { 0x00, 0x00, 0xFF, 0x00, 0xFF, 0x00 };
const uint16_t AckMs = 50;
const uint16_t ListMs = 200;  // one REQA try per target
const uint16_t FieldOffMs = 5; // tags lose power, also halted ones
} // namespace

bool OsrPn532::waitReady(uint16_t ms) {
  const uint32_t start = bus_->ms();
  while (!bus_->ready()) {
    if ((uint32_t)(bus_->ms() - start) >= ms) return false;
    bus_->sleep(1);
  }
  return true;
}

// Normal information frame, UM0701-02 6.2.1.1
int OsrPn532::cmd(const uint8_t *data, uint8_t len, uint8_t *resp, uint8_t respMax,
                  uint16_t timeoutMs) {
  uint8_t f[FRAME_MAX];
  if (!len || len + 8 > (int)sizeof(f)) return -1;
  f[0] = 0x00;
  f[1] = 0x00;
  f[2] = 0xFF;
  f[3] = (uint8_t)(len + 1); // TFI and data
  f[4] = (uint8_t)(0x100 - f[3]);
  f[5] = 0xD4;
  uint8_t sum = 0xD4;
  for (uint8_t i = 0; i < len; i++) {
    f[6 + i] = data[i];
    sum = (uint8_t)(sum + data[i]);
  }
  f[6 + len] = (uint8_t)(0x100 - sum);
  f[7 + len] = 0x00;
  // I2C address NACK: busy (UM0701-02 p. 42)
  for (uint8_t tries = 0; !bus_->write(f, (uint8_t)(len + 8)); tries++) {
    if (!ver_ || tries == 4) return -1;
    bus_->sleep(1);
  }

  uint8_t a[sizeof(Ack)];
  if (!waitReady(AckMs)) return -1;
  bus_->read(a, sizeof(a));
  if (memcmp(a, Ack, sizeof(Ack)) != 0) return -1;
  if (!waitReady(timeoutMs)) {
    bus_->write(Ack, sizeof(Ack)); // abort, UM0701-02 6.2.1.3
    return -1;
  }
  // 9 bytes around the data, one more preamble
  uint8_t r[FRAME_MAX] = {};
  bus_->read(r, respMax < FRAME_MAX - 10 ? (uint8_t)(respMax + 10) : FRAME_MAX);
  // Preamble: up to two 0x00 before the start code 00 FF
  uint8_t i = 0;
  while (i < 2 && !(r[i] == 0x00 && r[i + 1] == 0xFF)) i++;
  if (!(r[i] == 0x00 && r[i + 1] == 0xFF)) return -1;
  const uint8_t n = r[i + 2];
  if ((uint8_t)(n + r[i + 3]) != 0 || n < 2 || i + 5 + n > (int)sizeof(r)) return -1;
  const uint8_t *p = r + i + 4; // TFI
  if (p[0] != 0xD5 || p[1] != (uint8_t)(data[0] + 1)) return -1;
  uint8_t s = 0;
  for (uint8_t k = 0; k <= n; k++) s = (uint8_t)(s + p[k]); // up to DCS
  if (s != 0) return -1;
  const uint8_t got = (uint8_t)(n - 2);
  if (got > respMax) return -1;
  memcpy(resp, p + 2, got);
  return got;
}

bool OsrPn532::readRegs(const uint16_t *addr, uint8_t count, uint8_t *v) {
  uint8_t c[1 + 2 * 2];
  if (count > 2) return false;
  c[0] = CmdReadRegister;
  for (uint8_t i = 0; i < count; i++) {
    c[1 + 2 * i] = (uint8_t)(addr[i] >> 8);
    c[2 + 2 * i] = (uint8_t)addr[i];
  }
  return cmd(c, (uint8_t)(1 + 2 * count), v, count, AckMs) == count;
}

// pairs: address high, low, value
bool OsrPn532::writeRegs(const uint8_t *pairs, uint8_t count) {
  uint8_t c[1 + 3 * 4];
  if (count > 4) return false;
  c[0] = CmdWriteRegister;
  memcpy(c + 1, pairs, 3 * count);
  uint8_t r[1];
  return cmd(c, (uint8_t)(1 + 3 * count), r, sizeof(r), AckMs) == 0;
}

// fRetryTimeout: 100 us * 2^(n-1), UM0701-02 7.3.1
void OsrPn532::setTimeout(uint16_t ms) {
  uint8_t n = 1;
  uint32_t t = 1; // in 100 us
  while (n < 16 && t < (uint32_t)ms * 10) {
    t <<= 1;
    n++;
  }
  if (n == timeoutCode_) return;
  const uint8_t c[5] = { CmdRfConfiguration, 0x02, 0x00, 0x0B, n };
  uint8_t r[1];
  if (cmd(c, sizeof(c), r, sizeof(r), AckMs) == 0) timeoutCode_ = n;
}

bool OsrPn532::begin() {
  bus_->begin();
  ver_ = 0;
  timeoutCode_ = 0;
  login_ = true;
  uint8_t r[8];
  // Leaves LowVbat; first command after power-up (UM0701-02 7.2.10)
  const uint8_t sam[2] = { CmdSamConfiguration, 0x01 };
  if (cmd(sam, sizeof(sam), r, sizeof(r), AckMs) < 0 &&
      cmd(sam, sizeof(sam), r, sizeof(r), AckMs) < 0)
    return false;
  const uint8_t fw[1] = { CmdGetFirmwareVersion };
  if (cmd(fw, 1, r, sizeof(r), AckMs) != 4 || r[0] != 0x32) return false; // IC: PN532
  ver_ = (uint8_t)((r[1] << 4) | (r[2] & 0x0F));
  // No automatic RATS; ATS stays out of InListPassiveTarget
  const uint8_t par[2] = { CmdSetParameters, 0x24 };
  // MxRtyPassiveActivation 1: no endless search without a tag
  const uint8_t rty[5] = { CmdRfConfiguration, 0x05, 0xFF, 0x01, 0x01 };
  if (cmd(par, sizeof(par), r, sizeof(r), AckMs) < 0 ||
      cmd(rty, sizeof(rty), r, sizeof(r), AckMs) < 0)
    return false;
  setTimeout(OSR_FRAME_MS);
  return timeoutCode_ != 0;
}

void OsrPn532::field(bool on) {
  const uint8_t c[3] = { CmdRfConfiguration, 0x01, (uint8_t)(on ? 0x01 : 0x00) };
  uint8_t r[1];
  cmd(c, sizeof(c), r, sizeof(r), AckMs);
}

// The firmware switches the field itself: read TxControl
bool OsrPn532::fieldIsOn() {
  uint8_t v = 0;
  return readReg(RegTxControl, &v) && (v & 0x03);
}

// NbTg, then each: Tg SENS_RES(2, MSB first) SEL_RES NFCIDLength NFCID1
int OsrPn532::list(uint8_t maxTags, bool restart, uint8_t *resp, uint8_t respMax) {
  if (restart) { // wakes halted tags too
    field(false);
    bus_->sleep(FieldOffMs);
  }
  const uint8_t c[3] = { CmdInListPassiveTarget, maxTags, 0x00 }; // 106 kbps type A
  return cmd(c, sizeof(c), resp, respMax, ListMs);
}

bool OsrPn532::wakeup(OsrTag &tag) {
  uint8_t r[1 + 2 * 15];
  several_ = OSR_ONE;
  int n = list(2, true, r, sizeof(r));
  if (n < 0) { // two UIDs do not fit into a 32-byte Wire buffer
    if (list(1, true, r, sizeof(r)) >= 6 && r[0] == 1) several_ = OSR_MAYBE_SEVERAL;
    return false;
  }
  if (n < 6 || r[5] > 10) return false;
  const uint8_t one = (uint8_t)(5 + r[5]); // bytes of the first
  const bool twice = r[0] == 2;
  if (twice && (n < 1 + 2 * one || memcmp(r + 5, r + 5 + one, r[5] + 1) != 0)) {
    several_ = OSR_SEVERAL;
    return false;
  }
  // The search for a second put it to sleep (UM0701-02 7.3.5)
  const uint8_t sel[2] = { CmdInSelect, 0x01 };
  uint8_t st = 0xFF;
  if (twice || cmd(sel, sizeof(sel), &st, 1, ListMs) != 1 || (st & 0x3F)) {
    uint8_t first[11]; // length and UID
    memcpy(first, r + 5, r[5] + 1);
    // Listed twice it is awake: another one answers first
    n = twice ? list(1, false, r, sizeof(r)) : 0;
    if (n < 6 || r[0] != 1) n = list(1, true, r, sizeof(r));
    if (n < 6 || r[0] != 1) return false;
    if (first[1] != 0x08 && memcmp(first, r + 5, first[0] + 1) != 0) { // 08: random UID
      several_ = OSR_SEVERAL;
      return false;
    }
  }
  const uint8_t len = r[5];
  if ((len != 4 && len != 7 && len != 10) || n < 6 + len) return false;
  tag.atqa[0] = r[3]; // as received: LSB first
  tag.atqa[1] = r[2];
  tag.sak = r[4];
  tag.uidLen = len;
  memcpy(tag.uid, r + 6, len);
  return true;
}

// InDeselect sends HLTA to a MIFARE or type A target
void OsrPn532::halt() {
  const uint8_t c[2] = { CmdInDeselect, 0x01 };
  uint8_t r[1];
  cmd(c, sizeof(c), r, sizeof(r), AckMs);
}

int OsrPn532::exchange(const uint8_t *data, uint8_t len, uint8_t *resp, uint8_t respMax) {
  uint8_t c[2 + 22];
  if (len > sizeof(c) - 2) return -1;
  c[0] = CmdInDataExchange;
  c[1] = 0x01; // target 1
  memcpy(c + 2, data, len);
  setTimeout(OSR_FRAME_MS);
  const int n = cmd(c, (uint8_t)(len + 2), resp, respMax, 2 * OSR_FRAME_MS + AckMs);
  return n >= 1 && (resp[0] & 0x3F) == 0 ? n : -1; // status: error code bits 5..0
}

bool OsrPn532::mfcAuth(uint8_t block, const uint8_t key[6], bool keyB, const OsrTag &tag) {
  uint8_t d[12];
  d[0] = keyB ? 0x61 : 0x60;
  d[1] = block;
  memcpy(d + 2, key, 6);
  memcpy(d + 8, tag.uid + tag.uidLen - 4, 4);
  login_ = true;
  uint8_t r[1];
  return exchange(d, sizeof(d), r, sizeof(r)) == 1;
}

// No command for it: clear MFCrypto1On (PN532/C1 8.6.23.24)
void OsrPn532::mfcStop() {
  if (!login_) return;
  uint8_t v = 0;
  if (!readReg(RegStatus2, &v)) return;
  const uint8_t w[3] = { (uint8_t)(RegStatus2 >> 8), (uint8_t)RegStatus2, (uint8_t)(v & ~0x08) };
  if (writeRegs(w, 1)) login_ = false;
}

bool OsrPn532::read16(uint8_t addr, uint8_t out[16]) {
  const uint8_t d[2] = { 0x30, addr };
  uint8_t r[17];
  if (exchange(d, sizeof(d), r, sizeof(r)) != 17) return false;
  memcpy(out, r + 1, 16);
  return true;
}

// The PN532 sends both WRITE parts itself
bool OsrPn532::mfcWrite(uint8_t block, const uint8_t data[16]) {
  uint8_t d[18];
  d[0] = 0xA0;
  d[1] = block;
  memcpy(d + 2, data, 16);
  uint8_t r[1];
  return exchange(d, sizeof(d), r, sizeof(r)) == 1;
}

// InCommunicateThru; CRC_A by the host, CIU CRC off
OsrStatus OsrPn532::transceive(const uint8_t *tx, uint8_t txLen, uint8_t txBits, bool crc,
                               uint8_t *rx, uint8_t *rxLen, uint8_t *rxBits,
                               uint16_t timeoutMs) {
  const uint8_t room = *rxLen;
  *rxLen = 0;
  *rxBits = 0;
  uint8_t c[1 + 25]; // Gen 4 write with CRC
  if (!txLen || txBits > 7 || (crc && txBits) || txLen + (crc ? 2 : 0) > (int)sizeof(c) - 1)
    return OSR_ERROR;
  c[0] = CmdInCommunicateThru;
  memcpy(c + 1, tx, txLen);
  uint8_t n = (uint8_t)(1 + txLen);
  if (crc) {
    osrCrcA(tx, txLen, c + n);
    n = (uint8_t)(n + 2);
  }
  static const uint16_t modes[2] = { RegTxMode, RegRxMode };
  uint8_t mode[2] = {};
  if (!readRegs(modes, 2, mode)) return OSR_ERROR;
  const uint8_t txMode = mode[0], rxMode = mode[1];
  // TxCRCEn, RxCRCEn bit 7; TxLastBits 2..0 (PN532/C1 8.6.23)
  const uint8_t set[9] = {
    (uint8_t)(RegTxMode >> 8), (uint8_t)RegTxMode, (uint8_t)(txMode & ~0x80),
    (uint8_t)(RegRxMode >> 8), (uint8_t)RegRxMode, (uint8_t)(rxMode & ~0x80),
    (uint8_t)(RegBitFraming >> 8), (uint8_t)RegBitFraming, txBits,
  };
  if (!writeRegs(set, 3)) return OSR_ERROR;
  setTimeout(timeoutMs);
  // The chip rounds up, the host waits longer
  const uint16_t chipMs = (uint16_t)((1UL << (timeoutCode_ ? timeoutCode_ - 1 : 0)) / 10 + 1);
  uint8_t r[FRAME_MAX];
  const int got = cmd(c, n, r, room < FRAME_MAX ? (uint8_t)(room + 1) : FRAME_MAX,
                      (uint16_t)((chipMs > timeoutMs ? chipMs : timeoutMs) + AckMs));
  uint8_t control = 0;
  const bool bitsOk = got >= 1 && readReg(RegControl, &control);
  const uint8_t restore[9] = {
    (uint8_t)(RegTxMode >> 8), (uint8_t)RegTxMode, txMode,
    (uint8_t)(RegRxMode >> 8), (uint8_t)RegRxMode, rxMode,
    (uint8_t)(RegBitFraming >> 8), (uint8_t)RegBitFraming, 0,
  };
  writeRegs(restore, 3);
  if (got < 1) return OSR_ERROR;
  const uint8_t status = r[0] & 0x3F;
  if (status == 0x01) return OSR_TIMEOUT;
  if (status == 0x06) return OSR_COLLISION;
  if (status != 0 || !bitsOk) return OSR_ERROR;
  const uint8_t len = (uint8_t)(got - 1), bits = control & 0x07;
  if (len > room) return OSR_ERROR;
  memcpy(rx, r + 1, len);
  *rxLen = len;
  *rxBits = bits;
  if (!crc) return OSR_OK;
  if (len == 1 && bits == 4) return OSR_OK; // ACK or NAK
  if (len < 3 || bits) return OSR_ERROR;
  uint8_t chk[2];
  osrCrcA(rx, len - 2, chk);
  if (chk[0] != rx[len - 2] || chk[1] != rx[len - 1]) return OSR_ERROR;
  *rxLen = (uint8_t)(len - 2);
  return OSR_OK;
}

#endif // __AVR__
