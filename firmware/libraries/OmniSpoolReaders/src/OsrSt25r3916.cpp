#include "OsrSt25r3916.h"

#if !defined(__AVR__)

#include <string.h>

namespace {
// Space A registers, DS12484 Table 17
enum : uint8_t {
  IoConf1 = 0x00, IoConf2 = 0x01, OpControl = 0x02, Mode = 0x03, BitRate = 0x04, IsoA = 0x05,
  Aux = 0x0A, NoResp = 0x10, TimerCtl = 0x12, IrqMain = 0x1A, IrqError = 0x1C,
  FifoStatus = 0x1E, CollDisplay = 0x20, NumTx = 0x22, AdcOut = 0x25, RegCtl = 0x2C,
  AuxDisplay = 0x31, Identity = 0x3F,
};
// Bus modes and direct commands, Tables 11, 13
enum : uint8_t {
  FifoLoad = 0x80, FifoRead = 0x9F, SetDefault = 0xC1, StopAll = 0xC2, TxNoCrc = 0xC5,
  Wupa = 0xC7, ResetRxGain = 0xD5, AdjustReg = 0xD6, MeasureVdd = 0xDF, RcCal = 0xEA,
  Test = 0xFC,
};
// status() bits: main, timer, error (Tables 62-64)
const uint32_t Rxe = 0x10, Col = 0x04, Dct = 0x8000UL, Nre = 0x4000UL, Par = 0x400000UL,
               Err1 = 0x100000UL;
const uint8_t Quiet = 3;   // ms without a new FIFO byte
const uint8_t NoRxe = 50;  // ms for a missing I_rxe
} // namespace

uint8_t OsrSt25r3916::reg(uint8_t r) {
  uint8_t v = 0;
  bus_->read(r, &v, 1);
  return v;
}

void OsrSt25r3916::reg(uint8_t r, uint8_t v) { bus_->write(r, &v, 1); }

// Error register first: reading 1Ah clears it
uint32_t OsrSt25r3916::status() {
  uint8_t e = 0, m[2] = { 0, 0 };
  bus_->read(IrqError, &e, 1);
  bus_->read(IrqMain, m, 2);
  return (uint32_t)m[0] | (uint32_t)m[1] << 8 | (uint32_t)e << 16;
}

// fifo_b; flags: overflow, fifo_lb (Tables 66, 67)
uint16_t OsrSt25r3916::fifoCount(uint8_t *flags) {
  uint8_t b[2] = { 0, 0 };
  bus_->read(FifoStatus, b, 2);
  *flags = b[1];
  return (uint16_t)(b[0] | (uint16_t)(b[1] & 0xC0) << 2);
}

bool OsrSt25r3916::begin() {
  id_ = 0;
  crypto_ = false;
  bus_->begin();
  // Read only until identified (Table 117)
  uint8_t id = 0;
  for (uint8_t i = 0;; i++) {
    id = reg(Identity);
    if ((id >> 3) == 0x05 || (id >> 3) == 0x06) break;
    if (i == 2) return false;
    bus_->sleep(5);
  }
  reg(OpControl, 0x00); // Set Default keeps it (Table 21)
  cmd(SetDefault);
  if ((id >> 3) == 0x05) { // overheat protection (DS12484 4.1)
    const uint8_t t[2] = { 0x04, 0x10 };
    bus_->write(Test, t, 2);
  }
  reg(IoConf1, 0x07); // MCU_CLK off, I2C 100 kHz
  // I2C: drive level; SPI: MISO pull-downs (Table 20)
  const uint8_t io2 = bus_->i2c() ? 0x04 : 0x18;
  reg(IoConf2, io2);
  reg(OpControl, 0x80); // en: oscillator, regulators
  uint32_t start = bus_->ms();
  while (!(reg(AuxDisplay) & 0x10)) { // osc_ok
    if (bus_->ms() - start >= 50) return false;
    bus_->sleep(1);
  }
  status();
  // Supply at VDD/3, 23.4375 mV per step (4.4.16)
  const int8_t idle = bus_->irq();
  reg(RegCtl, 0x00);
  cmd(MeasureVdd);
  bus_->sleep(1);
  const int8_t raised = bus_->irq();
  const bool measured = (status() & Dct) != 0;
  // A wired IRQ line must follow I_dct
  if (idle >= 0 && (raised != 1 || bus_->irq() != 0)) return false;
  const uint8_t adc = reg(AdcOut);
  // sup3V only for 2.4-3.6 V (Table 20)
  if (measured && adc >= 103 && adc <= 153) reg(IoConf2, (uint8_t)(io2 | 0x80));
  reg(RegCtl, 0x80); // reg_s 1, then 0 (4.4.10)
  reg(RegCtl, 0x00);
  cmd(AdjustReg);
  bus_->sleep(6);
  status();
  if ((id >> 3) == 0x06) { // RC calibration (DS13541 4.1)
    cmd(RcCal);
    start = bus_->ms();
    do bus_->sleep(1);
    while (!(status() & Dct) && bus_->ms() - start < 10);
  }
  reg(Mode, 0x08);    // ISO 14443-A initiator, OOK
  reg(BitRate, 0x00); // 106 kbit/s both ways
  reg(IsoA, 0x00);
  reg(Aux, 0x80);     // no_crc_rx: CRC_A on the host
  field(true);
  if (reg(Mode) != 0x08 || reg(Identity) != id) return false;
  id_ = id;
  return true;
}

// en, rx_en, tx_en (Table 21)
void OsrSt25r3916::field(bool on) {
  if (!on) crypto_ = false;
  reg(OpControl, on ? 0xC8 : 0xC0);
}

bool OsrSt25r3916::fieldIsOn() { return (reg(OpControl) & 0x88) == 0x88; }

// Order of DS12484 4.2.13
OsrStatus OsrSt25r3916::xfer(const uint8_t *fifo, uint16_t bits, uint8_t isoA, uint8_t direct,
                             uint8_t rxAlign, bool rxPar, uint8_t *rx, uint8_t *rxLen,
                             uint8_t *rxBits, uint16_t timeoutMs) {
  const uint8_t max = *rxLen;
  *rxLen = 0;
  *rxBits = 0;
  cmd(StopAll); // FIFO, timers, interrupt bits
  cmd(ResetRxGain);
  reg(IsoA, isoA);
  // No-response timer: 64/fc or 4096/fc (Table 49)
  const uint32_t ms = (uint32_t)timeoutMs + 1;
  const bool coarse = ms > 309;
  uint32_t n = coarse ? (ms * 3311UL + 999) / 1000 : (ms * 211875UL + 999) / 1000;
  if (n > 0xFFFF) n = 0xFFFF;
  reg(TimerCtl, coarse ? 0x01 : 0x00);
  const uint8_t t[2] = { (uint8_t)(n >> 8), (uint8_t)n };
  bus_->write(NoResp, t, 2);
  // ntx, nbtx: the bit count (Tables 70, 71)
  const uint8_t num[2] = { (uint8_t)(bits >> 8), (uint8_t)bits };
  bus_->write(NumTx, num, 2);
  if (bits) bus_->write(FifoLoad, fifo, (uint8_t)((bits + 7) / 8));
  cmd(direct ? direct : (uint8_t)TxNoCrc);

  const uint32_t limit = (uint32_t)timeoutMs + 12; // frame time, timer start
  const uint32_t start = bus_->ms();
  uint32_t irq = 0;
  uint8_t flags = 0;
  uint16_t got = 0;
  if (bus_->irq() >= 0) {
    // IRQ line: status only while it is high
    uint32_t last = start;
    while (!(irq & (Rxe | Err1 | Nre)) && bus_->ms() - start < limit + NoRxe) {
      // I_col may be early, I_rxe missing
      if (!(irq & Col)) last = bus_->ms();
      else if (bus_->ms() - last >= Quiet) break;
      if (bus_->irq() > 0) irq |= status();
      else bus_->sleep(0);
    }
  } else {
    // No line: the frame leaves the FIFO, 9.44 us a bit
    // delay(n) may end 1 ms early
    const uint32_t send = (uint32_t)((bits + bits / 8) / 100 + 1);
    while (bus_->ms() - start <= send) bus_->sleep(0);
    // Then the FIFO level, status later (DS13541 4.3.1)
    while (!(got = fifoCount(&flags)) && bus_->ms() - start < limit) bus_->sleep(0);
    uint32_t last = bus_->ms();
    for (;;) {
      irq |= status();
      if (!got || (irq & Rxe)) break;
      bus_->sleep(0);
      const uint16_t now = fifoCount(&flags);
      if (now != got) {
        got = now;
        last = bus_->ms();
      } else if (bus_->ms() - last >= Quiet) {
        break; // I_rxe missing
      }
    }
  }
  got = fifoCount(&flags);
  const bool coll = (irq & Col) != 0;
  if ((flags & 0x10) || (irq & Err1)) return OSR_ERROR; // overflow, hard framing
  if (!got && !coll) return OSR_TIMEOUT;
  if (got > max) return OSR_ERROR;
  const uint8_t lastBits = (flags >> 1) & 0x07;
  // A 4-bit ACK has no parity bit
  if (rxPar && (irq & Par) && !coll && !(got == 1 && lastBits == 4)) return OSR_ERROR;
  if (got) {
    const uint8_t known = rxAlign ? rx[0] : 0;
    bus_->read(FifoRead, rx, (uint8_t)got);
    // First byte: keep the bits sent before rxAlign
    const uint8_t mask = (uint8_t)(0xFF << rxAlign);
    rx[0] = (uint8_t)((known & ~mask) | (rx[0] & mask));
  }
  *rxLen = (uint8_t)got;
  *rxBits = lastBits;
  return coll ? OSR_COLLISION : OSR_OK;
}

// no_tx_par: 9 bits per byte (Table 27)
OsrStatus OsrSt25r3916::stream(const uint8_t *data, const uint8_t *par, uint8_t len,
                               uint8_t lastBits, bool rxPar, uint8_t *rx, uint8_t *rxLen,
                               uint8_t *rxBits, uint16_t timeoutMs) {
  uint8_t fifo[48];
  memset(fifo, 0, sizeof(fifo));
  uint16_t pos = 0;
  for (uint8_t i = 0; i < len; i++) {
    const bool partial = lastBits && i + 1 == len;
    const uint8_t count = partial ? lastBits : 8;
    for (uint8_t b = 0; b < count; b++, pos++) {
      if ((data[i] >> b) & 1) fifo[pos >> 3] |= (uint8_t)(1 << (pos & 7));
    }
    if (partial) break;
    if (par[i]) fifo[pos >> 3] |= (uint8_t)(1 << (pos & 7));
    pos++;
  }
  return xfer(fifo, pos, 0x80, 0, 0, rxPar, rx, rxLen, rxBits, timeoutMs);
}

// CRC_A by the host; Crypto1 inside a session
OsrStatus OsrSt25r3916::transceive(const uint8_t *tx, uint8_t txLen, uint8_t txBits, bool crc,
                                   uint8_t *rx, uint8_t *rxLen, uint8_t *rxBits,
                                   uint16_t timeoutMs) {
  uint8_t buf[42], par[42];
  if (!txLen || txBits > 7 || (crc && txBits) || (crypto_ && txBits)
      || txLen > sizeof(buf) - (crc ? 2 : 0)) {
    *rxLen = 0;
    *rxBits = 0;
    return OSR_ERROR;
  }
  memcpy(buf, tx, txLen);
  if (crc) {
    osrCrcA(buf, txLen, buf + txLen);
    txLen += 2;
  }
  OsrStatus st;
  if (crypto_) {
    // Parity: next keystream bit, not consumed
    for (uint8_t i = 0; i < txLen; i++) {
      const uint8_t plain = buf[i];
      buf[i] = (uint8_t)(plain ^ c1_.step8(0, false));
      par[i] = (uint8_t)(osrOddParity(plain) ^ c1_.peek());
    }
    st = stream(buf, par, txLen, 0, false, rx, rxLen, rxBits, timeoutMs);
    if (st != OSR_OK) return st;
    if (*rxLen == 1 && *rxBits == 4) { // encrypted ACK or NAK
      uint8_t v = 0;
      for (uint8_t b = 0; b < 4; b++) v |= (uint8_t)((((rx[0] >> b) & 1) ^ c1_.step(0, false)) << b);
      rx[0] = v;
      return OSR_OK;
    }
    if (*rxBits) return OSR_ERROR;
    for (uint8_t i = 0; i < *rxLen; i++) rx[i] ^= c1_.step8(0, false);
  } else if (txBits) {
    for (uint8_t i = 0; i < txLen; i++) par[i] = osrOddParity(buf[i]);
    st = stream(buf, par, txLen, txBits, true, rx, rxLen, rxBits, timeoutMs);
  } else {
    st = xfer(buf, (uint16_t)(txLen * 8), 0x00, 0, 0, true, rx, rxLen, rxBits, timeoutMs);
  }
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
bool OsrSt25r3916::selectLevel(uint8_t level, uint8_t buf[9]) {
  memset(buf, 0, 9);
  buf[0] = (uint8_t)(0x93 + 2 * level);
  uint8_t known = 0; // UID bits known at this level
  for (uint8_t guard = 0; guard < 40; guard++) {
    uint8_t respLen = 3, rxBits = 0;
    if (known >= 32) {
      buf[1] = 0x70; // SELECT
      buf[6] = buf[2] ^ buf[3] ^ buf[4] ^ buf[5];
      osrCrcA(buf, 7, buf + 7);
      if (xfer(buf, 72, 0x00, 0, 0, true, buf + 6, &respLen, &rxBits, OSR_FRAME_MS) != OSR_OK
          || respLen != 3 || rxBits)
        return false;
      uint8_t c[2];
      osrCrcA(buf + 6, 1, c);
      return c[0] == buf[7] && c[1] == buf[8];
    }
    const uint8_t txBits = known % 8, idx = (uint8_t)(2 + known / 8);
    buf[1] = (uint8_t)((idx << 4) | txBits); // NVB
    respLen = (uint8_t)(9 - idx);
    // antcl: split byte without parity (Table 71)
    const OsrStatus st = xfer(buf, (uint16_t)(16 + known), 0x01, 0, txBits, true, buf + idx,
                              &respLen, &rxBits, OSR_FRAME_MS);
    if (st == OSR_COLLISION) {
      // Counted from SEL bit 0, as M5Unit-NFC 0.2.0
      const uint8_t c = reg(CollDisplay);
      const uint8_t pos = (uint8_t)(8 * (c >> 4) + ((c >> 1) & 0x07));
      if ((c & 0x01) || pos < 16 + known || pos >= 48) return false; // c_pb
      known = (uint8_t)(pos - 15); // take the tag with a 1 there
      buf[2 + (known - 1) / 8] |= (uint8_t)(1 << ((known - 1) % 8));
      continue;
    }
    if (st != OSR_OK || respLen != 7 - idx || rxBits) return false; // up to BCC
    if ((uint8_t)(buf[2] ^ buf[3] ^ buf[4] ^ buf[5]) != buf[6]) return false; // BCC
    known = 32;
  }
  return false;
}

// WUPA wakes halted tags too
bool OsrSt25r3916::wakeup(OsrTag &tag) {
  mfcStop();
  // Direct command; antcl for a collided ATQA
  uint8_t n = 2, bits = 0;
  const OsrStatus st = xfer(nullptr, 0, 0x01, Wupa, 0, true, tag.atqa, &n, &bits, OSR_FRAME_MS);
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

// HLTA: no answer within 1 ms
void OsrSt25r3916::halt() {
  const uint8_t hlta[2] = { 0x50, 0x00 };
  uint8_t rx[4], n = sizeof(rx), bits = 0;
  transceive(hlta, 2, 0, true, rx, &n, &bits, 2);
  crypto_ = false;
}

// Crypto1 on the host; nested inside a session
bool OsrSt25r3916::mfcAuth(uint8_t block, const uint8_t key[6], bool keyB, const OsrTag &tag) {
  const uint8_t *uid = tag.uid + tag.uidLen - 4;
  uint8_t auth[4] = { (uint8_t)(keyB ? 0x61 : 0x60), block, 0, 0 };
  osrCrcA(auth, 2, auth + 2);
  uint8_t nt[4], nr[4], ar[4], at[4], e[8], par[8], rx[8], n = sizeof(rx), bits = 0;
  const bool nested = crypto_;
  OsrStatus st;
  if (nested) {
    for (uint8_t i = 0; i < 4; i++) {
      e[i] = (uint8_t)(auth[i] ^ c1_.step8(0, false));
      par[i] = (uint8_t)(osrOddParity(auth[i]) ^ c1_.peek());
    }
    st = stream(e, par, 4, 0, false, rx, &n, &bits, OSR_FRAME_MS);
  } else {
    st = xfer(auth, 32, 0x00, 0, 0, true, rx, &n, &bits, OSR_FRAME_MS);
  }
  crypto_ = false;
  if (st != OSR_OK || n != 4 || bits) return false;
  c1_.init(key);
  for (uint8_t i = 0; i < 4; i++) {
    // Nested: nonce encrypted with the new key
    const uint8_t ks = c1_.step8((uint8_t)(uid[i] ^ rx[i]), nested);
    nt[i] = nested ? (uint8_t)(rx[i] ^ ks) : rx[i];
  }
  osrCrypto1Suc(nt, 64, ar);
  osrCrypto1Suc(nt, 96, at);
  // Reader nonce: any value, no secret
  seed_ = seed_ * 1664525UL + 1013904223UL + bus_->ms();
  for (uint8_t i = 0; i < 4; i++) {
    nr[i] = (uint8_t)((seed_ >> (8 * i)) ^ nt[i]);
    e[i] = (uint8_t)(nr[i] ^ c1_.step8(nr[i], false));
    par[i] = (uint8_t)(osrOddParity(nr[i]) ^ c1_.peek());
  }
  for (uint8_t i = 0; i < 4; i++) {
    e[4 + i] = (uint8_t)(ar[i] ^ c1_.step8(0, false));
    par[4 + i] = (uint8_t)(osrOddParity(ar[i]) ^ c1_.peek());
  }
  n = sizeof(rx);
  if (stream(e, par, 8, 0, false, rx, &n, &bits, OSR_FRAME_MS) != OSR_OK || n != 4 || bits)
    return false;
  for (uint8_t i = 0; i < 4; i++) {
    if ((uint8_t)(rx[i] ^ c1_.step8(0, false)) != at[i]) return false;
  }
  crypto_ = true;
  return true;
}

#endif // __AVR__
