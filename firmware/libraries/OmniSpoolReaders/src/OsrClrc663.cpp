#include "OsrClrc663.h"

#if !defined(__AVR__)

#include <string.h>

namespace {
// Registers, data sheet Table 50
enum : uint8_t {
  Command = 0x00, FIFOControl = 0x02, FIFOLength = 0x04, FIFOData = 0x05, IRQ0 = 0x06,
  IRQ1 = 0x07, IRQ1En = 0x09, Error = 0x0A, Status = 0x0B, RxBitCtrl = 0x0C,
  TControl = 0x0E, T0Control = 0x0F, T0ReloadHi = 0x10, T0ReloadLo = 0x11, T1Control = 0x14,
  T1ReloadHi = 0x15, T1ReloadLo = 0x16, DrvMode = 0x28, TxDataNum = 0x2E, RxSofD = 0x34, RxThreshold = 0x37,
  TxDataCon = 0x4A, TxDataMod = 0x4B, RxMod = 0x5D, RxCorr = 0x5E, Version = 0x7F,
};
// Commands, Table 46
enum : uint8_t {
  CmdIdle = 0x00, CmdLoadKey = 0x02, CmdMFAuthent = 0x03, CmdTransceive = 0x07,
  CmdReadE2 = 0x0A, CmdLoadProtocol = 0x0D, CmdSoftReset = 0x1F,
};
// Protocols, Tables 47 and 48
const uint8_t Proto14A = 0, Proto15693 = 10; // 106 kBd; 1 of 4, 26 kbit/s
// 28h..39h for 14443-A (Table 278); quieter, measured
// Carrier 1000 mV below TVDD, CwMax off (9.8.2)
// MinLevel (Table 164) above the reader noise
// Above that of a saving tag, too (measured)
const uint8_t Antenna14A[18] = {
  0x8E, 0xD2, 0x31, 0x0A, 0x18, 0x18, 0x08, 0x21, 0x00,
  0xC0, 0x12, 0xCF, 0x00, 0x04, 0x90, 0xEC, 0x12, 0x0A,
};
// Table 288; chip CRC off, RxForceCrcWrite (Table 143).
// Measured: 51 dB, MinLevel above the noise
// Carrier as above: Wi-Fi disturbs the full one
// CollLevel off: else one SLIX2 seems several
const uint8_t Antenna15693[18] = {
  0x89, 0xD0, 0x01, 0x0A, 0x7A, 0xFA, 0x08, 0x00, 0x00,
  0x88, 0xA9, 0x0F, 0x00, 0x02, 0x9C, 0xC4, 0x13, 0x02,
};
const uint8_t Timers[5][2] = {
  { T0Control, 0x99 },  // StopRx, start after TX, auto restart, 211.875 kHz
  { T0ReloadHi, 0x00 },
  { T0ReloadLo, 211 },  // 212 ticks: 1 ms
  { T1Control, 0x92 },  // StopRx, start after TX, counts T0 underflows
  { IRQ1En, 0x02 },     // Timer1IRQ, pin off
};
// What LoadProtocol sets, Tables 259 and 269
const uint8_t Loaded[4][3] = {  // 14443-A, 15693
  { TxDataCon, 0x04, 0x83 },
  { TxDataMod, 0x50, 0x04 },
  { RxMod, 0x08, 0x24 },
  { RxCorr, 0x80, 0x60 },
};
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
  if (!configure(Proto14A, Antenna14A)) return false;
  product_ = id;
  return true;
}

uint8_t OsrClrc663::version() { return reg(Version); }

// DrvMode comes last: TxEn, field on (Table 132)
bool OsrClrc663::configure(uint8_t protocol, const uint8_t antenna[18]) {
  const uint8_t p[2] = { protocol, protocol };
  antenna_ = antenna;
  // Without CollLevel the ISO 15693 EOF is ProtErr
  fatal_ = protocol == Proto15693 ? 0x68 : 0x6A;
  for (uint8_t tries = 3; tries--;) {
    if (!command(CmdLoadProtocol, p, sizeof(p), 10)) return false;
    for (const uint8_t *t : Timers) reg(t[0], t[1]);
    for (uint8_t i = 18; i--;) reg((uint8_t)(DrvMode + i), antenna[i]);
    if (configured()) return true;
  }
  return false;
}

// The field can garble transfers on long wires
bool OsrClrc663::configured() {
  if (!antenna_) return false;
  for (const uint8_t *t : Timers)
    if (!holds(t[0], t[1])) return false;
  // A lost LoadProtocol leaves the one before
  for (const uint8_t *l : Loaded)
    if (!holds(l[0], l[antenna_ == Antenna15693 ? 2 : 1])) return false;
  for (uint8_t i = 0; i < 18; i++) {
    const uint8_t r = (uint8_t)(DrvMode + i);
    if (r == TxDataNum || r == RxSofD) continue; // set per frame, by the chip
    if (!holds(r, antenna_[i])) return false;
  }
  return true;
}

void OsrClrc663::field(bool on) {
  if (on) configure(Proto14A, Antenna14A);
  else
    for (uint8_t tries = 3; tries-- && (reg(DrvMode) & 0x08);) reg(DrvMode, reg(DrvMode) & ~0x08);
}

bool OsrClrc663::i15Field() {
  if (!i15()) return false;
  mfcStop();
  if (configure(Proto15693, Antenna15693) && fieldIsOn()) return true;
  field(false); // else it passes for ISO 14443-A
  return false;
}

// A wrong setting counts as off: field() repairs
bool OsrClrc663::fieldIsOn() { return configured() && holds(Command, CmdIdle); }

// T1 counts 1 ms ticks of T0
void OsrClrc663::timeout(uint16_t ms) {
  if (ms == 0) ms = 1;
  reg(TControl, 0x03); // stop T0, T1
  reg(T1ReloadHi, (uint8_t)((ms - 1) >> 8));
  reg(T1ReloadLo, (uint8_t)(ms - 1));
}

OsrStatus OsrClrc663::xfer(const uint8_t *tx, uint8_t txLen, uint8_t txBits, uint8_t *rx,
                           uint8_t *rxLen, uint8_t *rxBits, uint16_t timeoutMs, uint16_t airMs) {
  const uint8_t max = *rxLen;
  *rxLen = 0;
  *rxBits = 0;
  reg(Command, CmdIdle);
  reg(FIFOControl, 0x90);
  reg(IRQ0, 0x7F);
  reg(IRQ1, 0x7F);
  reg(TxDataNum, (uint8_t)(0x08 | (txBits & 0x07))); // DataEn, TxLastBits
  reg(RxBitCtrl, 0x00);                              // ValuesAfterColl 0, RxAlign 0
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
  if (err & fatal_) return OSR_ERROR; // FIFOWrErr, FIFOOvl, NoDataErr, ProtErr
  const bool coll = err & 0x04;     // CollDet
  if ((err & 0x01) && !coll) return OSR_ERROR; // IntegErr: parity or CRC
  if (!(irq0 & 0x04)) return OSR_TIMEOUT;
  const uint8_t n = reg(FIFOLength);
  if (n > max) return OSR_ERROR;
  if (n) bus_->read(FIFOData, rx, n);
  *rxLen = n;
  *rxBits = reg(RxBitCtrl) & 0x07; // RxLastBits
  return coll ? OSR_COLLISION : OSR_OK;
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
  timeout(OSR_SELECT_MS);
  bus_->write(FIFOData, buf, sizeof(buf));
  reg(Command, CmdMFAuthent);
  // Crypto1On stays set from an open session
  bool ended = false;
  const uint32_t start = bus_->ms();
  while (bus_->ms() - start < (uint32_t)OSR_SELECT_MS + 11) {
    if (reg(IRQ0) & 0x12) { ended = true; break; } // IdleIRQ, ErrIRQ
    if (reg(IRQ1) & 0x02) break;                   // Timer1IRQ: no answer
    bus_->sleep(0);
  }
  reg(Command, CmdIdle);
  reg(TControl, 0x03);
  return ended && !(reg(Error) & 0x02) && (reg(Status) & 0x20); // ProtErr, Crypto1On
}

void OsrClrc663::mfcStop() { reg(Status, reg(Status) & ~0x20); }

#endif // __AVR__
