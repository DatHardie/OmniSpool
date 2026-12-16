#include "OsrPn5180.h"

#if !defined(__AVR__)

#include <string.h>

namespace {
// Instructions, data sheet Table 5
enum : uint8_t {
  WriteReg = 0x00, OrReg = 0x01, AndReg = 0x02, ReadReg = 0x04, ReadEeprom = 0x07,
  SendData = 0x09, ReadData = 0x0A, MfcAuthenticate = 0x0C, LoadRfConfig = 0x11,
  RfOn = 0x16, RfOff = 0x17,
};
// Registers, Table 74
enum : uint8_t {
  SystemConfig = 0x00, IrqEnable = 0x01, IrqStatus = 0x02, IrqClear = 0x03,
  TransceiveControl = 0x04, Timer1Reload = 0x0C, Timer1Config = 0x0F, CrcRxConfig = 0x12,
  RxStatus = 0x13, CrcTxConfig = 0x19, RfStatus = 0x1D, EmdControl = 0x28,
};
// Stop on RX start, start after TX, 424 kHz (Table 89)
const uint32_t Timer1Cfg = 0x00100825;
const uint32_t TicksPerMs = 424;
const uint16_t CmdMs = 10; // own choice; BUSY times not documented
// LOAD_RF_CONFIG pairs, Table 32
const uint8_t Tx14A = 0x00, Rx14A = 0x80;   // 106 kBd
const uint8_t Tx15693 = 0x0D, Rx15693 = 0x8D; // ASK100, 26 kbit/s
} // namespace

bool OsrPn5180::waitIdle(uint16_t ms) {
  const uint32_t start = bus_->ms();
  while (!bus_->ready()) {
    if (bus_->ms() - start >= ms) return false;
    bus_->sleep(0);
  }
  return true;
}

// One instruction frame; done when BUSY is low again
bool OsrPn5180::send(const uint8_t *frame, uint8_t len, uint16_t ms) {
  return bus_->write(frame, len) && waitIdle(ms);
}

// Instruction, then the response frame
bool OsrPn5180::get(const uint8_t *frame, uint8_t len, uint8_t *out, uint8_t outLen,
                    uint16_t ms) {
  if (!send(frame, len, ms)) return false;
  bus_->read(out, outLen);
  return true;
}

bool OsrPn5180::reg(uint8_t op, uint8_t addr, uint32_t value) {
  const uint8_t f[6] = { op, addr, (uint8_t)value, (uint8_t)(value >> 8), (uint8_t)(value >> 16),
                         (uint8_t)(value >> 24) };
  return send(f, sizeof(f), CmdMs);
}

bool OsrPn5180::readReg(uint8_t addr, uint32_t *value) {
  const uint8_t f[2] = { ReadReg, addr };
  uint8_t b[4];
  if (!get(f, sizeof(f), b, sizeof(b), CmdMs)) return false;
  *value = (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
  return true;
}

// Repeated before RF on (section 11.8.9.2)
bool OsrPn5180::configure(uint8_t txConf, uint8_t rxConf) {
  const uint8_t load[3] = { LoadRfConfig, txConf, rxConf };
  return send(load, sizeof(load), CmdMs)
         && reg(AndReg, SystemConfig, 0xFFFFFFB8)   // Idle, Crypto1 off
         && reg(AndReg, CrcTxConfig, 0xFFFFFFFE)    // CRC by the host
         && reg(AndReg, CrcRxConfig, 0xFFFFFC3E)    // CRC, alignment, ValuesAfterColl
         && reg(AndReg, EmdControl, 0xFFFFFFFE)     // EMD drops 4-bit ACKs
         && reg(OrReg, TransceiveControl, 0x01)     // INITIATOR
         && reg(WriteReg, Timer1Config, Timer1Cfg);
}

bool OsrPn5180::begin() {
  ver_ = 0;
  bus_->begin(); // RESET_N pulse if wired
  if (!waitIdle(50)) return false; // BUSY high: send nothing
  // Read only until identified (Table 51)
  const uint8_t ee[3] = { ReadEeprom, 0x10, 0x06 };
  uint8_t v[6];
  if (!get(ee, sizeof(ee), v, sizeof(v), CmdMs)) return false;
  bool zero = true, ones = true;
  for (uint8_t b : v) {
    zero = zero && b == 0x00;
    ones = ones && b == 0xFF;
  }
  if (zero || ones || (v[3] != 0x03 && v[3] != 0x04)) return false; // firmware 3.x, 4.x
  if (!reg(WriteReg, IrqEnable, 0) || !configure(Tx14A, Rx14A)) return false;
  ver_ = (uint8_t)((v[3] << 4) | (v[2] & 0x0F));
  field(true);
  return true;
}

void OsrPn5180::field(bool on) {
  if (!on) {
    const uint8_t off[2] = { RfOff, 0x00 };
    send(off, sizeof(off), CmdMs);
    return;
  }
  if (!configure(Tx14A, Rx14A)) return;
  const uint8_t rfOn[2] = { RfOn, 0x00 }; // collision avoidance (Table 37)
  send(rfOn, sizeof(rfOn), CmdMs);
}

bool OsrPn5180::i15Field() {
  if (!configure(Tx15693, Rx15693)) return false;
  const uint8_t rfOn[2] = { RfOn, 0x00 };
  return send(rfOn, sizeof(rfOn), CmdMs) && fieldIsOn();
}

// RF_STATUS TX_RF_STATUS (Table 103)
bool OsrPn5180::fieldIsOn() {
  uint32_t v = 0;
  return readReg(RfStatus, &v) && (v & (1UL << 17));
}

OsrStatus OsrPn5180::xfer(const uint8_t *tx, uint8_t txLen, uint8_t txBits, uint8_t rxAlign,
                          uint8_t *rx, uint8_t *rxLen, uint8_t *rxBits, uint16_t timeoutMs,
                          uint16_t airMs) {
  const uint8_t max = *rxLen;
  *rxLen = 0;
  *rxBits = 0;
  collPos_ = -1;
  uint8_t f[2 + 64];
  if (txLen > sizeof(f) - 2) return OSR_ERROR;
  uint32_t ticks = (uint32_t)timeoutMs * TicksPerMs;
  if (ticks > 0xFFFFF) ticks = 0xFFFFF;
  if (!ticks) ticks = 1;
  if (!reg(AndReg, SystemConfig, 0xFFFFFFF8)        // Idle, keeps Crypto1
      || !reg(WriteReg, IrqClear, 0x000FFFFF)
      || !reg(AndReg, CrcRxConfig, 0xFFFFFE3F)      // RX_BIT_ALIGN
      || (rxAlign && !reg(OrReg, CrcRxConfig, (uint32_t)rxAlign << 6))
      || !reg(WriteReg, Timer1Reload, ticks)
      || !reg(OrReg, SystemConfig, 0x03))           // Transceive
    return OSR_ERROR;
  OsrStatus res = OSR_ERROR;
  uint32_t v = 0;
  f[0] = SendData;
  f[1] = txBits; // valid bits of the last byte (Table 16)
  memcpy(f + 2, tx, txLen);
  // SEND_DATA needs WaitTransmit (Table 103)
  if (readReg(RfStatus, &v) && ((v >> 24) & 0x07) == 1 && send(f, (uint8_t)(txLen + 2), CmdMs)) {
    uint32_t irq = 0;
    const uint32_t start = bus_->ms();
    while (bus_->ms() - start < (uint32_t)timeoutMs + airMs) {
      if (!readReg(IrqStatus, &irq)) break;
      if (irq & ((1UL << 0) | (1UL << 12) | (1UL << 17))) break; // RX, TIMER1, GENERAL_ERROR
      bus_->sleep(0);
    }
    res = OSR_TIMEOUT;
    if (irq & (1UL << 17)) {
      res = OSR_ERROR;
    } else if ((irq & 0x01) && readReg(RxStatus, &v)) {
      const uint16_t n = v & 0x1FF;
      const bool coll = v & (1UL << 18);
      if ((v & (1UL << 17)) || ((v & (1UL << 16)) && !coll) || n > max) { // protocol, parity/CRC
        res = OSR_ERROR;
      } else {
        res = coll ? OSR_COLLISION : OSR_OK;
        if (n) {
          const uint8_t known = rxAlign ? rx[0] : 0;
          const uint8_t rd[2] = { ReadData, 0x00 };
          if (!get(rd, sizeof(rd), rx, (uint8_t)n, CmdMs)) res = OSR_ERROR;
          // First byte: keep the bits sent before rxAlign
          const uint8_t mask = (uint8_t)(0xFF << rxAlign);
          rx[0] = (uint8_t)((known & ~mask) | (rx[0] & mask));
        }
        if (res != OSR_ERROR) {
          *rxLen = (uint8_t)n;
          *rxBits = (uint8_t)((v >> 13) & 0x07);
          if (coll) collPos_ = (int8_t)((v >> 19) & 0x7F); // 0-based: hardware test open
        }
      }
    }
  }
  reg(AndReg, SystemConfig, 0xFFFFFFF8); // stop: Idle
  return res;
}

// CRC_A by the host, chip CRC stays off
OsrStatus OsrPn5180::transceive(const uint8_t *tx, uint8_t txLen, uint8_t txBits, bool crc,
                                uint8_t *rx, uint8_t *rxLen, uint8_t *rxBits,
                                uint16_t timeoutMs) {
  uint8_t buf[64];
  if (!txLen || txBits > 7 || txLen > sizeof(buf) || (crc && (txBits || txLen > sizeof(buf) - 2))) {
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
OsrStatus OsrPn5180::i15Frame(const uint8_t *tx, uint8_t txLen, uint8_t *rx, uint8_t *rxLen,
                              uint16_t timeoutMs) {
  uint8_t buf[64], bits = 0;
  if (!txLen || txLen > sizeof(buf) - 2) {
    *rxLen = 0;
    return OSR_ERROR;
  }
  memcpy(buf, tx, txLen);
  osrCrc15(buf, txLen, buf + txLen);
  txLen += 2;
  // 302 us per byte (Tables 64, 65)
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
bool OsrPn5180::selectLevel(uint8_t level, uint8_t buf[9]) {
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
      if (collPos_ < 0) return false;
      // RX_COLL_POS includes RX_BIT_ALIGN (Table 93)
      const uint8_t pos = (uint8_t)(8 * (known / 8) + collPos_ + 1);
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
bool OsrPn5180::wakeup(OsrTag &tag) {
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

void OsrPn5180::halt() {
  const uint8_t cmd[2] = { 0x50, 0x00 };
  uint8_t rx[4], n = sizeof(rx), bits = 0;
  transceive(cmd, 2, 0, true, rx, &n, &bits, OSR_FRAME_MS);
}

// Key first, then type, block, UID (Table 25)
bool OsrPn5180::mfcAuth(uint8_t block, const uint8_t key[6], bool keyB, const OsrTag &tag) {
  uint8_t f[13];
  f[0] = MfcAuthenticate;
  memcpy(f + 1, key, 6);
  f[7] = keyB ? 0x61 : 0x60;
  f[8] = block;
  memcpy(f + 9, tag.uid + tag.uidLen - 4, 4);
  if (!reg(AndReg, SystemConfig, 0xFFFFFFF8)) return false;
  uint8_t status = 0xFF; // 0 ok, 1 failed, 2 timeout (Table 26)
  uint32_t sc = 0;
  return get(f, sizeof(f), &status, 1, OSR_FRAME_MS) && status == 0
         && readReg(SystemConfig, &sc) && (sc & 0x40); // MFC_CRYPTO_ON
}

void OsrPn5180::mfcStop() { reg(AndReg, SystemConfig, 0xFFFFFFBF); }

#endif // __AVR__
