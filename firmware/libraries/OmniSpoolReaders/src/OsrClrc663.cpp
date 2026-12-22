#include "OsrClrc663.h"

#if !defined(__AVR__)

#include <string.h>

namespace {
// Registers, data sheet Table 50
enum : uint8_t {
  Command = 0x00, FIFOControl = 0x02, FIFOLength = 0x04, FIFOData = 0x05, IRQ0 = 0x06,
  IRQ1 = 0x07, IRQ1En = 0x09, Error = 0x0A, Status = 0x0B, RxBitCtrl = 0x0C, RxColl = 0x0D,
  TControl = 0x0E, T0Control = 0x0F, T0ReloadHi = 0x10, T0ReloadLo = 0x11, T1Control = 0x14,
  T1ReloadHi = 0x15, T1ReloadLo = 0x16, DrvMode = 0x28, TxDataNum = 0x2E, RxThreshold = 0x37,
  Version = 0x7F,
};
// Commands, Table 46
enum : uint8_t {
  CmdIdle = 0x00, CmdLoadKey = 0x02, CmdMFAuthent = 0x03, CmdTransceive = 0x07,
  CmdReadE2 = 0x0A, CmdLoadProtocol = 0x0D, CmdSoftReset = 0x1F,
};
// Protocols, Tables 47 and 48
const uint8_t Proto14A = 0, Proto15693 = 10; // 106 kBd; 1 of 4, 26 kbit/s
// Tables 278 and 288 with less noise (measured):
// carrier 1000 mV below TVDD, CwMax off (9.8.2);
// MinLevel above the noise (Table 164)
// 28h..39h for 14443-A
const uint8_t Antenna14A[18] = {
  0x8E, 0xD2, 0x31, 0x0A, 0x18, 0x18, 0x08, 0x21, 0x00,
  0xC0, 0x12, 0xCF, 0x00, 0x04, 0x90, 0x8C, 0x12, 0x0A,
};
// Chip CRC off, RxForceCrcWrite (Table 143)
const uint8_t Antenna15693[18] = {
  0x89, 0xD0, 0x01, 0x0A, 0x7A, 0xFA, 0x08, 0x00, 0x00,
  0x88, 0xA9, 0x0F, 0x00, 0x02, 0x9C, 0x94, 0x12, 0x07,
};
const uint8_t ThresholdWrite = 0xCC; // no noise from Ch, ACK up to Fh (measured)
const uint8_t T0Ticks = 211; // 212 ticks of 211.875 kHz: 1 ms
} // namespace

uint8_t OsrClrc663::reg(uint8_t r) {
  uint8_t v = 0;
  bus_->read(r, &v, 1);
  return v;
}

void OsrClrc663::reg(uint8_t r, uint8_t v) { bus_->write(r, &v, 1); }

// 18h CLRC66301/02, 1Ah CLRC66303 (Table 248)
bool OsrClrc663::knownVersion() {
  const uint8_t v = reg(Version);
  return v == 0x18 || v == 0x1A;
}

// Non-RF command; ends when Command is Idle again
bool OsrClrc663::command(uint8_t cmd, const uint8_t *fifo, uint8_t len, uint16_t ms) {
  reg(Command, CmdIdle);
  reg(FIFOControl, 0x90); // flush, 255-byte FIFO
  reg(IRQ0, 0x7F);
  if (len) bus_->write(FIFOData, fifo, len);
  reg(Command, cmd);
  const uint32_t start = bus_->ms();
  while (reg(Command) & 0x1F) {
    if (bus_->ms() - start >= ms) {
      reg(Command, CmdIdle);
      return false;
    }
    bus_->sleep(0);
  }
  return true;
}

bool OsrClrc663::begin() {
  product_ = 0;
  const bool reset = bus_->begin(); // PDOWN pulse if wired
  // Read only until identified: shares addresses with others
  const uint32_t start = bus_->ms();
  while (!knownVersion()) {
    if (!reset || bus_->ms() - start >= 50) return false;
    bus_->sleep(1);
  }
  reg(Command, CmdSoftReset);
  const uint32_t soft = bus_->ms();
  while (reg(Command) != 0x40 && bus_->ms() - soft < 50) bus_->sleep(1); // reset value
  if (!knownVersion()) return false;
  reg(Command, CmdIdle); // clears ModemOff (Table 52)
  // Product ID in EEPROM 0001h (Table 37)
  const uint8_t e2[3] = { 0x00, 0x01, 0x01 };
  if (!command(CmdReadE2, e2, sizeof(e2), 10) || reg(FIFOLength) != 1) return false;
  const uint8_t id = reg(FIFOData);
  if (id != 0x01 && id != 0x80 && id != 0xC0) return false; // SLRC610: no 14443-A
  reg(T0Control, 0x99); // StopRx, start after TX, auto restart, 211.875 kHz
  reg(T0ReloadHi, 0x00);
  reg(T0ReloadLo, T0Ticks);
  reg(T1Control, 0x92); // StopRx, start after TX, counts T0 underflows
  reg(IRQ1En, 0x02);    // Timer1IRQ, pin off
  if (!configure(Proto14A, Antenna14A) || reg(T0ReloadLo) != T0Ticks) return false;
  product_ = id;
  return true;
}

uint8_t OsrClrc663::version() { return reg(Version); }

// DrvMode comes last: TxEn, field on (Table 132)
bool OsrClrc663::configure(uint8_t protocol, const uint8_t antenna[18]) {
  const uint8_t p[2] = { protocol, protocol };
  if (!command(CmdLoadProtocol, p, sizeof(p), 10)) return false;
  for (uint8_t i = 18; i--;) reg((uint8_t)(DrvMode + i), antenna[i]);
  return true;
}

void OsrClrc663::field(bool on) {
  if (on) configure(Proto14A, Antenna14A);
  else reg(DrvMode, reg(DrvMode) & ~0x08);
}

bool OsrClrc663::i15Field() {
  if (!i15()) return false;
  mfcStop();
  return configure(Proto15693, Antenna15693) && fieldIsOn();
}

bool OsrClrc663::fieldIsOn() { return (reg(DrvMode) & 0x08) && !(reg(Command) & 0xC0); }

// T1 counts 1 ms ticks of T0
void OsrClrc663::timeout(uint16_t ms) {
  if (ms == 0) ms = 1;
  reg(TControl, 0x03); // stop T0, T1
  reg(T1ReloadHi, (uint8_t)((ms - 1) >> 8));
  reg(T1ReloadLo, (uint8_t)(ms - 1));
}

OsrStatus OsrClrc663::xfer(const uint8_t *tx, uint8_t txLen, uint8_t txBits, uint8_t rxAlign,
                           uint8_t *rx, uint8_t *rxLen, uint8_t *rxBits, uint16_t timeoutMs,
                           uint16_t airMs) {
  const uint8_t max = *rxLen;
  *rxLen = 0;
  *rxBits = 0;
  reg(Command, CmdIdle);
  reg(FIFOControl, 0x90);
  reg(IRQ0, 0x7F);
  reg(IRQ1, 0x7F);
  reg(TxDataNum, (uint8_t)(0x08 | (txBits & 0x07))); // DataEn, TxLastBits
  reg(RxBitCtrl, (uint8_t)(rxAlign << 4));           // ValuesAfterColl 0
  timeout(timeoutMs);
  bus_->write(FIFOData, tx, txLen);
  reg(Command, CmdTransceive);
  uint8_t irq0 = 0;
  const uint32_t start = bus_->ms();
  while (bus_->ms() - start < (uint32_t)timeoutMs + airMs) {
    irq0 = reg(IRQ0);
    if (irq0 & 0x04) break;           // RxIRQ; ErrIRQ may come earlier
    if (reg(IRQ1) & 0x02) break;      // Timer1IRQ: no answer
    bus_->sleep(0);
  }
  reg(Command, CmdIdle);
  reg(TControl, 0x03);
  const uint8_t err = reg(Error);
  if (err & 0x6A) return OSR_ERROR; // FIFOWrErr, FIFOOvl, NoDataErr, ProtErr
  const bool coll = err & 0x04;     // CollDet
  if ((err & 0x01) && !coll) return OSR_ERROR; // IntegErr: parity or CRC
  if (!(irq0 & 0x04)) return OSR_TIMEOUT;
  const uint8_t n = reg(FIFOLength);
  if (n > max) return OSR_ERROR;
  if (n) {
    const uint8_t known = rxAlign ? rx[0] : 0;
    bus_->read(FIFOData, rx, n);
    // First byte: keep the bits sent before rxAlign
    const uint8_t mask = (uint8_t)(0xFF << rxAlign);
    rx[0] = (uint8_t)((known & ~mask) | (rx[0] & mask));
  }
  *rxLen = n;
  *rxBits = reg(RxBitCtrl) & 0x07; // RxLastBits
  return coll ? OSR_COLLISION : OSR_OK;
}

// CRC_A by the host, chip CRC stays off
OsrStatus OsrClrc663::transceive(const uint8_t *tx, uint8_t txLen, uint8_t txBits, bool crc,
                                 uint8_t *rx, uint8_t *rxLen, uint8_t *rxBits,
                                 uint16_t timeoutMs) {
  uint8_t buf[64];
  if (!txLen || txBits > 7 || (crc && (txBits || txLen > sizeof(buf) - 2))) {
    *rxLen = 0;
    *rxBits = 0;
    return OSR_ERROR;
  }
  if (crc) {
    memcpy(buf, tx, txLen);
    osrCrcA(buf, txLen, buf + txLen);
    tx = buf;
    txLen += 2;
  }
  const OsrStatus st = xfer(tx, txLen, txBits, 0, rx, rxLen, rxBits, timeoutMs);
  if (st != OSR_OK || !crc) return st;
  if (*rxLen == 1 && *rxBits == 4) return OSR_OK; // ACK or NAK
  if (*rxLen < 3 || *rxBits) return OSR_ERROR;
  uint8_t c[2];
  osrCrcA(rx, *rxLen - 2, c);
  if (c[0] != rx[*rxLen - 2] || c[1] != rx[*rxLen - 1]) return OSR_ERROR;
  *rxLen -= 2;
  return OSR_OK;
}

// CRC by the host, as for ISO 14443-A
OsrStatus OsrClrc663::i15Frame(const uint8_t *tx, uint8_t txLen, uint8_t *rx, uint8_t *rxLen,
                               uint16_t timeoutMs) {
  uint8_t buf[64], bits = 0;
  if (!txLen || txLen > sizeof(buf) - 2) {
    *rxLen = 0;
    return OSR_ERROR;
  }
  memcpy(buf, tx, txLen);
  osrCrc15(buf, txLen, buf + txLen);
  txLen += 2;
  // 37.76 us per bit (Table 12)
  const uint16_t airMs = 11 + ((uint16_t)txLen + *rxLen) / 3;
  const OsrStatus st = xfer(buf, txLen, 0, 0, rx, rxLen, &bits, timeoutMs, airMs);
  if (st != OSR_OK) return st;
  if (*rxLen < 3 || bits) return OSR_ERROR;
  uint8_t c[2];
  osrCrc15(rx, *rxLen - 2, c);
  if (c[0] != rx[*rxLen - 2] || c[1] != rx[*rxLen - 1]) return OSR_ERROR;
  *rxLen -= 2;
  return OSR_OK;
}

// One cascade level; buf[2..5] UID part, buf[6] SAK
bool OsrClrc663::selectLevel(uint8_t level, uint8_t buf[9]) {
  memset(buf, 0, 9);
  buf[0] = (uint8_t)(0x93 + 2 * level);
  uint8_t known = 0; // UID bits known at this level
  for (uint8_t guard = 0; guard < 40; guard++) {
    uint8_t txBits, used, respLen, rxBits = 0, *resp;
    if (known >= 32) {
      buf[1] = 0x70; // SELECT
      buf[6] = buf[2] ^ buf[3] ^ buf[4] ^ buf[5];
      osrCrcA(buf, 7, buf + 7);
      txBits = 0;
      used = 9;
      resp = buf + 6;
      respLen = 3;
    } else {
      txBits = known % 8;
      const uint8_t idx = 2 + known / 8;
      buf[1] = (uint8_t)((idx << 4) | txBits); // NVB
      used = idx + (txBits ? 1 : 0);
      resp = buf + idx;
      respLen = 9 - idx;
    }
    const OsrStatus st = xfer(buf, used, txBits, txBits, resp, &respLen, &rxBits, OSR_FRAME_MS);
    if (st == OSR_COLLISION) {
      const uint8_t coll = reg(RxColl);
      if (!(coll & 0x80)) return false; // CollPosValid
      // 0-based, counts from bit 0 of resp[0] (Table 78)
      const uint8_t pos = (uint8_t)(8 * (known / 8) + (coll & 0x7F) + 1);
      if (pos <= known || pos > 32) return false;
      known = pos; // take the tag with a 1 there
      buf[1 + known / 8 + (known % 8 ? 1 : 0)] |= (uint8_t)(1 << ((known - 1) % 8));
      continue;
    }
    if (st != OSR_OK) return false;
    if (known < 32) {
      known = 32;
      continue;
    }
    if (respLen != 3 || rxBits) return false;
    uint8_t c[2];
    osrCrcA(buf + 6, 1, c);
    return c[0] == buf[7] && c[1] == buf[8];
  }
  return false;
}

// WUPA wakes halted tags too
bool OsrClrc663::wakeup(OsrTag &tag) {
  mfcStop();
  const uint8_t wupa = 0x52;
  uint8_t n = 2, bits = 0;
  const OsrStatus st = xfer(&wupa, 1, 7, 0, tag.atqa, &n, &bits, OSR_FRAME_MS);
  if (st != OSR_COLLISION && (st != OSR_OK || n != 2 || bits)) return false;
  uint8_t buf[9];
  for (uint8_t level = 0; level < 3; level++) {
    if (!selectLevel(level, buf)) return false;
    const bool ct = buf[2] == 0x88; // cascade tag
    memcpy(tag.uid + 3 * level, buf + (ct ? 3 : 2), ct ? 3 : 4);
    if (!(buf[6] & 0x04)) { // UID complete
      tag.sak = buf[6];
      tag.uidLen = (uint8_t)(3 * level + 4);
      return true;
    }
  }
  return false;
}

void OsrClrc663::halt() {
  const uint8_t cmd[2] = { 0x50, 0x00 };
  uint8_t rx[4], n = sizeof(rx), bits = 0;
  transceive(cmd, 2, 0, true, rx, &n, &bits, OSR_FRAME_MS);
}

// LoadKey, then MFAuthent (section 8.10.3.3, 8.10.3.4)
bool OsrClrc663::mfcAuth(uint8_t block, const uint8_t key[6], bool keyB, const OsrTag &tag) {
  if (!command(CmdLoadKey, key, 6, 10)) return false;
  uint8_t buf[6];
  buf[0] = keyB ? 0x61 : 0x60;
  buf[1] = block;
  memcpy(buf + 2, tag.uid + tag.uidLen - 4, 4);
  reg(FIFOControl, 0x90);
  reg(IRQ0, 0x7F);
  reg(IRQ1, 0x7F);
  timeout(OSR_FRAME_MS);
  bus_->write(FIFOData, buf, sizeof(buf));
  reg(Command, CmdMFAuthent);
  const uint32_t start = bus_->ms();
  while (bus_->ms() - start < (uint32_t)OSR_FRAME_MS + 11) {
    if (reg(IRQ0) & 0x12) break;      // IdleIRQ, ErrIRQ
    if (reg(IRQ1) & 0x02) break;      // Timer1IRQ: no answer
    bus_->sleep(0);
  }
  reg(Command, CmdIdle);
  reg(TControl, 0x03);
  return !(reg(Error) & 0x02) && (reg(Status) & 0x20); // ProtErr, Crypto1On
}

bool OsrClrc663::ulWrite(uint8_t page, const uint8_t data[4]) {
  const uint8_t cmd[6] = { 0xA2, page, data[0], data[1], data[2], data[3] };
  const uint8_t normal = reg(RxThreshold);
  reg(RxThreshold, ThresholdWrite);
  bool ok = ack(cmd, 6) == 1;
  if (!ok) { // disturbed: once more, harmless with same data
    bus_->sleep(OSR_FRAME_MS); // until the tag is done
    ok = ack(cmd, 6) == 1;
  }
  reg(RxThreshold, normal);
  return ok;
}

void OsrClrc663::mfcStop() { reg(Status, reg(Status) & ~0x20); }

#endif // __AVR__
