#include "OsrMfrc522.h"

#include <string.h>

namespace {
// Registers, data sheet Table 20
enum : uint8_t {
  CommandReg = 0x01, ComIrqReg = 0x04, ErrorReg = 0x06, Status2Reg = 0x08,
  FIFODataReg = 0x09, FIFOLevelReg = 0x0A, ControlReg = 0x0C, BitFramingReg = 0x0D,
  CollReg = 0x0E, ModeReg = 0x11, TxModeReg = 0x12, RxModeReg = 0x13, TxControlReg = 0x14,
  TxASKReg = 0x15, ModWidthReg = 0x24, TModeReg = 0x2A, TPrescalerReg = 0x2B,
  TReloadRegH = 0x2C, TReloadRegL = 0x2D, VersionReg = 0x37,
};
// Commands, Table 149
enum : uint8_t { CmdIdle = 0x00, CmdTransceive = 0x0C, CmdMFAuthent = 0x0E, CmdSoftReset = 0x0F };
} // namespace

uint8_t OsrMfrc522::reg(uint8_t r) {
  uint8_t v = 0;
  bus_->read(r, &v, 1);
  return v;
}

void OsrMfrc522::reg(uint8_t r, uint8_t v) { bus_->write(r, &v, 1); }

bool OsrMfrc522::begin() {
  if (!bus_->begin()) {
    reg(CommandReg, CmdSoftReset);
    uint8_t n = 0;
    do bus_->sleep(50);
    while ((reg(CommandReg) & 0x10) && ++n < 3); // PowerDown
  }
  reg(TxModeReg, 0x00);
  reg(RxModeReg, 0x00);
  reg(ModWidthReg, 0x26);
  reg(TModeReg, 0x80);      // TAuto, 40 kHz timer
  reg(TPrescalerReg, 0xA9);
  reg(TReloadRegH, 0x03);   // 25 ms
  reg(TReloadRegL, 0xE8);
  reg(TxASKReg, 0x40);      // 100 % ASK
  reg(ModeReg, 0x3D);       // CRC preset 6363h
  field(true);
  const uint8_t v = version();
  return v != 0x00 && v != 0xFF && reg(TPrescalerReg) == 0xA9;
}

uint8_t OsrMfrc522::version() { return reg(VersionReg); }

void OsrMfrc522::field(bool on) {
  const uint8_t v = reg(TxControlReg);
  if (on && (v & 0x03) != 0x03) reg(TxControlReg, v | 0x03);
  if (!on) reg(TxControlReg, v & ~0x03);
}

bool OsrMfrc522::fieldIsOn() { return (reg(TxControlReg) & 0x03) == 0x03; }

// Runs a command; false if waitIrq never came
bool OsrMfrc522::run(uint8_t cmd, const uint8_t *tx, uint8_t txLen, uint8_t framing,
                     uint8_t waitIrq, uint16_t timeoutMs) {
  uint32_t ticks = (uint32_t)timeoutMs * 40; // 25 us per tick
  if (ticks > 0xFFFF) ticks = 0xFFFF;
  if (ticks == 0) ticks = 1;
  reg(TReloadRegH, (uint8_t)(ticks >> 8));
  reg(TReloadRegL, (uint8_t)ticks);
  reg(CommandReg, CmdIdle);
  reg(ComIrqReg, 0x7F);
  reg(FIFOLevelReg, 0x80);
  bus_->write(FIFODataReg, tx, txLen);
  reg(BitFramingReg, framing);
  reg(CommandReg, cmd);
  if (cmd == CmdTransceive) reg(BitFramingReg, framing | 0x80); // StartSend
  bool done = false;
  const uint32_t start = bus_->ms();
  while (bus_->ms() - start < (uint32_t)timeoutMs + 11) {
    const uint8_t irq = reg(ComIrqReg);
    if (irq & waitIrq) { done = true; break; }
    if (irq & 0x01) break; // TimerIRq: no answer
    bus_->sleep(0);
  }
  reg(CommandReg, CmdIdle);
  return done;
}

OsrStatus OsrMfrc522::xfer(const uint8_t *tx, uint8_t txLen, uint8_t txBits, uint8_t rxAlign,
                           uint8_t *rx, uint8_t *rxLen, uint8_t *rxBits, uint16_t timeoutMs) {
  const uint8_t max = *rxLen;
  *rxLen = 0;
  *rxBits = 0;
  if (!run(CmdTransceive, tx, txLen, (uint8_t)((rxAlign << 4) | (txBits & 0x07)), 0x30, timeoutMs))
    return OSR_TIMEOUT;
  const uint8_t err = reg(ErrorReg);
  if (err & 0x13) return OSR_ERROR; // BufferOvfl, Parity, Protocol
  const uint8_t n = reg(FIFOLevelReg);
  if (n > max) return OSR_ERROR;
  if (n) {
    const uint8_t known = rxAlign ? rx[0] : 0;
    bus_->read(FIFODataReg, rx, n);
    // First byte: keep the bits sent before rxAlign
    const uint8_t mask = (uint8_t)(0xFF << rxAlign);
    rx[0] = (uint8_t)((known & ~mask) | (rx[0] & mask));
  }
  *rxLen = n;
  *rxBits = reg(ControlReg) & 0x07;
  return (err & 0x08) ? OSR_COLLISION : OSR_OK;
}

OsrStatus OsrMfrc522::transceive(const uint8_t *tx, uint8_t txLen, uint8_t txBits, bool crc,
                                 uint8_t *rx, uint8_t *rxLen, uint8_t *rxBits,
                                 uint16_t timeoutMs) {
  uint8_t buf[64];
  if (crc) {
    if (txBits || txLen > sizeof(buf) - 2) {
      *rxLen = 0;
      *rxBits = 0;
      return OSR_ERROR;
    }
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

// One cascade level; buf[2..5] UID part, buf[6] SAK
bool OsrMfrc522::selectLevel(uint8_t level, uint8_t buf[9]) {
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
      const uint8_t coll = reg(CollReg);
      if (coll & 0x20) return false; // CollPosNotValid
      uint8_t pos = coll & 0x1F;
      if (pos == 0) pos = 32;
      if (pos <= known) return false;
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

bool OsrMfrc522::wakeup(OsrTag &tag) {
  mfcStop();
  reg(TxModeReg, 0x00);
  reg(RxModeReg, 0x00);
  reg(ModWidthReg, 0x26);
  reg(CollReg, reg(CollReg) & 0x7F); // clear bits after a collision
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

void OsrMfrc522::halt() {
  const uint8_t cmd[2] = { 0x50, 0x00 };
  uint8_t rx[4], n = sizeof(rx), bits = 0;
  transceive(cmd, 2, 0, true, rx, &n, &bits, OSR_FRAME_MS);
}

bool OsrMfrc522::mfcAuth(uint8_t block, const uint8_t key[6], bool keyB, const OsrTag &tag) {
  uint8_t buf[12];
  buf[0] = keyB ? 0x61 : 0x60;
  buf[1] = block;
  memcpy(buf + 2, key, 6);
  memcpy(buf + 8, tag.uid + tag.uidLen - 4, 4);
  if (!run(CmdMFAuthent, buf, sizeof(buf), 0, 0x10, OSR_FRAME_MS)) return false; // IdleIRq
  return !(reg(ErrorReg) & 0x13) && (reg(Status2Reg) & 0x08);              // MFCrypto1On
}

void OsrMfrc522::mfcStop() { reg(Status2Reg, reg(Status2Reg) & ~0x08); }
