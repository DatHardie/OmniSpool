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

// CollPos counts 1-31, 0 is bit 32
int8_t OsrMfrc522::collision() {
  const uint8_t coll = reg(CollReg);
  return (coll & 0x20) ? -1 : (int8_t)((coll - 1) & 0x1F); // CollPosNotValid
}

bool OsrMfrc522::wakeup(OsrTag &tag) {
  mfcStop();
  reg(TxModeReg, 0x00);
  reg(RxModeReg, 0x00);
  reg(ModWidthReg, 0x26);
  reg(CollReg, reg(CollReg) & 0x7F); // clear bits after a collision
  return activate(tag);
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
