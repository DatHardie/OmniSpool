#include "OsrPn71xx.h"

#if !defined(__AVR__)

#include <string.h>

namespace {
const uint16_t RspMs = 1000; // control response (NCI 1.0 3.2.1)
const uint16_t RfMs = 100;   // activation, authentication: own choice
const uint16_t NciMs = 20;   // bus and chip time per exchange: own choice
const uint16_t PollMs = 50;  // poll phase after the period: own choice
const uint8_t MaxTx = 28;    // data packets fit 32-byte Wire buffers

const uint8_t Reset[] = { 0x20, 0x00, 0x01, 0x00 };          // keep configuration
const uint8_t Init1[] = { 0x20, 0x01, 0x00 };                // NCI 1.0
// NCI 2.0 format: Electronic Cats PN7150 3.1.1, Electroniccats_PN7150.cpp:222
const uint8_t Init2[] = { 0x20, 0x01, 0x02, 0x00, 0x00 };
const uint8_t PropAct[] = { 0x2F, 0x02, 0x00 };              // NCI_PROPRIETARY_ACT_CMD
const uint8_t GetTotal[] = { 0x20, 0x03, 0x02, 0x01, 0x00 }; // TOTAL_DURATION
// MIFARE Classic needs TAG-CMD (UM10936 Table 27)
const uint8_t Map[] = { 0x21, 0x00, 0x0A, 0x03, 0x02, 0x01, 0x01, 0x04, 0x01, 0x01,
                        0x80, 0x01, 0x80 };
// Technology and mode, with NCI 2.0 values
// Source: Linux include/net/nfc/nci.h, NCI_NFC_V_PASSIVE_POLL_MODE
const uint8_t PollA = 0x00, PollV = 0x06;
const uint8_t ToIdle[] = { 0x21, 0x06, 0x01, 0x00 };
const uint8_t ToSleep[] = { 0x21, 0x06, 0x01, 0x01 };
const uint8_t ToDiscovery[] = { 0x21, 0x06, 0x01, 0x03 };
} // namespace

// 1 packet, 0 unusable, -1 none
// rx: payload of a data packet
int8_t OsrPn71xx::recv(uint8_t *p, uint16_t ms, uint8_t *rx, uint8_t room) {
  const uint32_t start = bus_->ms();
  while (!bus_->ready()) {
    if ((uint32_t)(bus_->ms() - start) >= ms) return -1;
    bus_->sleep(0);
  }
  bus_->read(p, 3);
  if (p[0] == 0xFF && p[1] == 0xFF && p[2] == 0xFF) return -1; // read failed
  uint8_t left = p[2];
  const bool data = rx && p[0] == 0x00;
  const bool fits = left <= (data ? room : PKT - 3);
  if (fits && left) bus_->read(data ? rx : p + 3, left);
  uint8_t skip[16];
  while (!fits && left) {
    const uint8_t n = left < sizeof(skip) ? left : (uint8_t)sizeof(skip);
    bus_->read(skip, n);
    left = (uint8_t)(left - n);
  }
  // MT 100b-111b RFU; PBF: segments not used here
  return fits && !(p[0] & 0x90) ? 1 : 0;
}

// No write while IRQ is active (UM10936 3.4)
void OsrPn71xx::pump() {
  uint8_t p[PKT];
  for (uint8_t guard = 0; guard < 8 && bus_->ready(); guard++) {
    const int8_t r = recv(p, 0);
    if (r < 0) return;
    if (r > 0) async(p);
  }
}

// RF_INTF_ACTIVATED_NTF (NCI 1.0 Tables 54, 61)
// PN7160: same offsets, Electronic Cats Electroniccats_PN7150.cpp:1308-1317
void OsrPn71xx::activated(const uint8_t *p) {
  const uint8_t n = p[2];
  st_ = Active;
  used_ = true; // until understood
  authed_ = false;
  tag_.uidLen = 0;
  credit_ = false;
  if (n < 12 || p[6] != (i15_ ? PollV : PollA)) return; // as asked for
  const uint8_t k = p[12];
  if (!i15_ && ((k != 4 && k != 7 && k != 10) || n < (uint8_t)(12 + k) || p[13 + k] != 1)) return;
  id_ = p[3];
  intf_ = p[4];
  proto_ = p[5];
  credit_ = p[8] != 0;
  if (i15_) {
    tStart_ = bus_->ms();
    return;
  }
  tag_.atqa[0] = p[10]; // SENS_RES as on air
  tag_.atqa[1] = p[11];
  memcpy(tag_.uid, p + 13, k);
  tag_.uidLen = k;
  tag_.sak = p[14 + k];
  used_ = false;
}

// Watchdog, temperature: begin() comes next
void OsrPn71xx::lost() {
  st_ = Idle;
  authed_ = false;
  restarted_ = true;
}

// Notifications and stray packets
void OsrPn71xx::async(const uint8_t *p) {
  const uint8_t n = p[2];
  if (p[0] == 0x60) {
    if (p[1] == 0x00) lost();                                        // CORE_RESET_NTF
    else if (p[1] == 0x06) credit_ = true;                            // CORE_CONN_CREDITS_NTF
    else if (p[1] == 0x07 && n >= 1 && p[3] == 0xA1) failed_ = true;  // activation failed
    else if (p[1] == 0x08 && n >= 1) ifErr_ = p[3];                   // CORE_INTERFACE_ERROR_NTF
    return;
  }
  if (p[0] != 0x61) return;
  if (p[1] == 0x05) {
    activated(p);
  } else if (p[1] == 0x03 && n >= 4 && st_ == Disc) { // RF_DISCOVER_NTF: several tags
    // T2T or MIFARE Classic before ISO-DEP
    const bool wanted = p[4] == 0x02 || p[4] == 0x80;
    if (i15_) {
      // Flags, DSFID, UID (UM10936 Table 64)
      if (p[5] == PollV && n >= 15 && p[6] == 10 && nListed_ < 2) {
        if (!proto_) id_ = p[3];
        proto_ = p[4];
        intf_ = 0x01;
        memcpy(listed_[nListed_++], p + 9, 8);
      }
    } else if (p[5] == PollA) {
      // A tag may list two protocols: compare UIDs
      const uint8_t k = p[9];
      if (k <= sizeof(tag_.uid) && n >= (uint8_t)(7 + k)) {
        others_ = others_ || (tag_.uidLen && (k != tag_.uidLen || memcmp(tag_.uid, p + 10, k) != 0));
        memcpy(tag_.uid, p + 10, k);
        tag_.uidLen = k;
      }
      if ((wanted || p[4] == 0x04) && (!proto_ || (wanted && proto_ == 0x04))) {
        id_ = p[3];
        proto_ = p[4];
        intf_ = proto_ == 0x80 ? 0x80 : 0x01;
      }
    }
    if (p[2 + n] != 0x02) st_ = Select; // last notification
  } else if (p[1] == 0x06 && n >= 1 && st_ == Active) { // RF_DEACTIVATE_NTF
    authed_ = false;
    if (p[3] == 0x01 || p[3] == 0x02) {
      st_ = Select; // tag sleeps, stays selectable
    } else if (p[3] == 0x03) {
      st_ = Disc;
      forget();
    } else {
      st_ = Idle;
    }
  }
}

// Control command; rsp: the whole response packet
bool OsrPn71xx::command(const uint8_t *cmd, uint8_t len, uint8_t *rsp) {
  pump();
  // Resend whole packet (UM10936 3.3, UM11495 4.3.3)
  if (!bus_->write(cmd, len)) {
    bus_->sleep(5);
    pump(); // the chip held a packet
    if (!bus_->write(cmd, len)) return false;
  }
  const uint32_t start = bus_->ms();
  for (uint8_t guard = 0; guard < 32; guard++) {
    const uint32_t age = bus_->ms() - start;
    if (age >= RspMs) return false;
    const int8_t r = recv(rsp, (uint16_t)(RspMs - age));
    if (r < 0) return false;
    if (r == 0) continue;
    if (rsp[0] == (uint8_t)(cmd[0] ^ 0x60) && rsp[1] == cmd[1]) return rsp[2] >= 1;
    async(rsp);
  }
  return false;
}

bool OsrPn71xx::ok(const uint8_t *cmd, uint8_t len) {
  uint8_t r[PKT];
  return command(cmd, len, r) && r[3] == 0x00;
}

bool OsrPn71xx::discover() {
  const uint8_t cmd[] = { 0x21, 0x03, 0x03, 0x01, i15_ ? PollV : PollA, 0x01 };
  if (!ok(cmd, sizeof(cmd))) return false;
  st_ = Disc;
  forget();
  return true;
}

// A new search knows no tag yet
void OsrPn71xx::forget() {
  proto_ = nListed_ = tag_.uidLen = 0;
  failed_ = others_ = false;
  tStart_ = bus_->ms();
}

// Back to a new discovery
void OsrPn71xx::restart() {
  ok(ToIdle, sizeof(ToIdle));
  st_ = Idle;
  authed_ = false;
  discover();
}

bool OsrPn71xx::begin() {
  st_ = Idle;
  model_ = 0;
  ver_ = 0;
  proto_ = 0;
  tag_.uidLen = 0;
  nci2_ = used_ = authed_ = failed_ = credit_ = restarted_ = i15_ = false;
  bus_->begin(); // VEN pulse: also clears what other probes sent
  uint8_t r[PKT];
  for (uint8_t guard = 0; guard < 8 && bus_->ready(); guard++)
    if (recv(r, 0) < 0) return false;
  if (!command(Reset, sizeof(Reset), r) || r[3] != 0x00) return false;
  uint8_t model = 0, ver = 0;
  if (r[2] == 3) {
    // NCI 1.0: response carries the version
    if (!command(Init1, sizeof(Init1), r) || r[3] != 0x00) return false;
    const uint8_t n = r[8];
    // Manufacturer info: hardware, ROM, firmware major, minor
    if (n > 8 || r[2] < (uint8_t)(17 + n) || r[17 + n] != 0x10) return false; // ROM 10h: PN7150
    model = 0x50;
    ver = r[19 + n];
  } else if (r[2] == 1) {
    // NCI 2.0: CORE_RESET_NTF names model and firmware
    const uint32_t start = bus_->ms();
    for (uint8_t guard = 0; guard < 8 && !model; guard++) {
      const uint32_t age = bus_->ms() - start;
      if (age >= RspMs || recv(r, (uint16_t)(RspMs - age)) < 0) return false;
      if (r[0] == 0x60 && r[1] == 0x00 && r[2] >= 9 && (r[8] == 0x61 || r[8] == 0x71)) {
        model = r[8]; // PN7160, PN7161 (data sheet 6.1)
        ver = r[11];
      }
    }
    if (!model || !command(Init2, sizeof(Init2), r) || r[3] != 0x00) return false;
    nci2_ = true;
  } else {
    return false;
  }
  if (!ok(PropAct, sizeof(PropAct))) return false;
  // Discovery period is read, never written (EEPROM cycles)
  uint16_t period = 1000; // PN7150 default (UM10936 Table 8)
  if (command(GetTotal, sizeof(GetTotal), r) && r[3] == 0x00 && r[2] >= 6 && r[5] == 0x00
      && r[6] == 2)
    period = (uint16_t)(r[7] | r[8] << 8);
  if (period > 3000) period = 3000;
  tFirst_ = (uint16_t)(period + PollMs);
  if (!ok(Map, sizeof(Map))) return false;
  model_ = model;
  ver_ = ver;
  restarted_ = false; // a late notification of this start
  return discover();
}

// Idle: field off (NCI 1.0 5.2)
void OsrPn71xx::field(bool on) {
  pump();
  if (on) {
    if (restarted_ && begin()) return;
    if (i15_) field(false);
    i15_ = false;
    if (st_ == Idle) discover();
    return;
  }
  if (st_ == Idle) return;
  ok(ToIdle, sizeof(ToIdle));
  st_ = Idle;
  authed_ = false;
}

// First poll: one period late (UM10936 9.6.2)
void OsrPn71xx::waitFirstPoll() {
  uint8_t p[PKT];
  const uint32_t start = tStart_; // restart() sets a new one
  for (uint8_t guard = 0; guard < 16 && st_ == Disc; guard++) {
    const uint32_t age = bus_->ms() - start;
    if (age >= tFirst_) return;
    const int8_t r = recv(p, (uint16_t)(tFirst_ - age));
    if (r < 0) return;
    if (r > 0) async(p);
    if (failed_ && st_ == Disc) restart(); // a tag, garbled: no whole period
  }
}

// RF_DISCOVER_SELECT_CMD: the chip wakes and selects the tag
bool OsrPn71xx::select() {
  const uint8_t sel[] = { 0x21, 0x04, 0x03, id_, proto_, intf_ };
  // A new search may take a whole period
  for (uint8_t tries = OSR_TRIES; tries--;) {
    failed_ = false;
    if (!proto_ || !ok(sel, sizeof(sel))) break;
    tStart_ = bus_->ms();
    uint8_t p[PKT];
    for (uint8_t guard = 0; guard < 16 && st_ == Select && !failed_; guard++) {
      const uint32_t age = bus_->ms() - tStart_;
      if (age >= RfMs) break;
      const int8_t r = recv(p, (uint16_t)(RfMs - age));
      if (r < 0) break;
      if (r > 0) async(p);
    }
    if (st_ == Active) return true;
    if (st_ != Select || !failed_) break;
  }
  restart(); // tag gone (status A1) or no answer
  return false;
}

bool OsrPn71xx::wakeup(OsrTag &tag) {
  several_ = OSR_ONE;
  pump();
  if ((restarted_ && !begin()) || i15_) return false;
  for (uint8_t round = 0; round < 3; round++) {
    if (st_ == Idle) return false;
    if (st_ == Disc) waitFirstPoll();
    if (st_ == Select && others_) {
      restart();
      several_ = OSR_SEVERAL;
      return false;
    }
    if (st_ == Select && !select()) return false;
    if (st_ != Active) return false;
    if (!tag_.uidLen) { // notification not understood
      restart();
      return false;
    }
    // An unused, recent activation needs no check
    if (!used_ && (uint32_t)(bus_->ms() - tStart_) <= tFirst_) {
      tag = tag_;
      return true;
    }
    halt(); // presence check, resets the tag state
  }
  return false;
}

// RF_DEACTIVATE(Sleep); the PN7150 halts the tag itself
void OsrPn71xx::halt() {
  pump();
  if (st_ != Active) return;
  uint8_t r[PKT];
  const uint8_t hlta[3] = { 0x10, 0x50, 0x00 }; // TAG-CMD: XCHG_DATA first
  const uint8_t head = intf_ == 0x80 ? 1 : 0;
  authed_ = false;
  // NCI 2.0 sleep: state machine only (UM11495 5.5)
  if (nci2_) {
    uint8_t n = sizeof(r);
    exchange(hlta + 1 - head, (uint8_t)(2 + head), r, &n, 5);
  }
  bool sent = command(ToSleep, sizeof(ToSleep), r) && r[3] == 0x00;
  if (!sent) {
    // Rejected: HLTA, then discovery (UM10936 Fig 32)
    if (!nci2_ && head) {
      uint8_t n = sizeof(r);
      exchange(hlta, sizeof(hlta), r, &n, 5);
    }
    sent = command(ToDiscovery, sizeof(ToDiscovery), r) && r[3] == 0x00;
  }
  // The notification names the new state
  const uint32_t start = bus_->ms();
  for (uint8_t guard = 0; sent && guard < 16 && st_ == Active; guard++) {
    const uint32_t age = bus_->ms() - start;
    if (age >= RfMs) break;
    const int8_t g = recv(r, (uint16_t)(RfMs - age));
    if (g < 0) break;
    if (g > 0) async(r);
  }
  if (st_ == Active) restart();       // no notification
  else if (st_ == Idle) discover();   // sleep procedure failed
}

// Data packet out and in; rx: payload
OsrStatus OsrPn71xx::exchange(const uint8_t *tx, uint8_t txLen, uint8_t *rx, uint8_t *rxLen,
                              uint16_t timeoutMs) {
  const uint8_t max = *rxLen;
  *rxLen = 0;
  uint8_t p[PKT];
  pump();
  if (st_ != Active) return OSR_TIMEOUT;
  // One credit per packet (NCI 1.0 4.4.4)
  for (uint8_t guard = 0; guard < 8 && !credit_; guard++) {
    const int8_t r = recv(p, NciMs);
    if (r < 0) return OSR_ERROR;
    if (r > 0) async(p);
  }
  if (!credit_ || st_ != Active) return OSR_ERROR;
  p[0] = 0x00; // data, static RF connection
  p[1] = 0x00;
  p[2] = txLen;
  memcpy(p + 3, tx, txLen);
  bool taken = bus_->write(p, (uint8_t)(txLen + 3));
  if (!taken) {
    bus_->sleep(5);
    pump(); // the chip held a packet
    taken = st_ == Active && bus_->write(p, (uint8_t)(txLen + 3));
  }
  if (taken || i15_) credit_ = false; // without it i15Frame() searches again
  if (!taken) return OSR_ERROR;
  ifErr_ = 0;
  used_ = true;
  // No answer: chip stays mute (NCI 8.2.3.4)
  const uint32_t limit = (uint32_t)timeoutMs + NciMs;
  const uint32_t start = bus_->ms();
  for (uint8_t guard = 0; guard < 16; guard++) {
    const uint32_t age = bus_->ms() - start;
    if (age >= limit) break;
    const int8_t r = recv(p, (uint16_t)(limit - age), rx, max);
    if (r < 0) break;
    if ((p[0] & 0xEF) == 0x00) { // data
      if (r == 0) return OSR_ERROR; // too long or a segment
      *rxLen = p[2];
      return OSR_OK;
    }
    if (r == 0) continue;
    async(p);
    if (ifErr_) return ifErr_ == 0xB2 ? OSR_TIMEOUT : OSR_ERROR;
    if (st_ != Active) break;
  }
  return OSR_TIMEOUT;
}

// Chip adds, checks CRC_A; no bit frames
OsrStatus OsrPn71xx::transceive(const uint8_t *tx, uint8_t txLen, uint8_t txBits, bool crc,
                                uint8_t *rx, uint8_t *rxLen, uint8_t *rxBits,
                                uint16_t timeoutMs) {
  const uint8_t room = *rxLen;
  *rxLen = 0;
  *rxBits = 0;
  if (!txLen || txBits) return OSR_ERROR;
  if (!crc) {
    // Frame must end in CRC_A; stripped
    uint8_t c[2];
    if (txLen < 3) return OSR_ERROR;
    osrCrcA(tx, txLen - 2, c);
    if (c[0] != tx[txLen - 2] || c[1] != tx[txLen - 1]) return OSR_ERROR;
    txLen = (uint8_t)(txLen - 2);
  }
  if (txLen > MaxTx) return OSR_ERROR;
  const uint8_t head = intf_ == 0x80 ? 1 : 0; // TAG-CMD: XCHG_DATA 10h
  uint8_t out[1 + MaxTx], in[PKT];
  out[0] = 0x10;
  memcpy(out + 1, tx, txLen);
  uint8_t got = PKT - 3;
  const OsrStatus st = exchange(head ? out : out + 1, (uint8_t)(txLen + head), in, &got,
                                timeoutMs);
  if (st != OSR_OK) return st;
  // Frame RF: data, status; TAG-CMD: 10h, data, status
  if (got < head + 1 || (head && in[0] != 0x10)) return OSR_ERROR;
  const uint8_t status = in[got - 1];
  const uint8_t len = (uint8_t)(got - head - 1);
  // One byte: 4-bit ACK/NAK (NCI 8.2.1.2)
  const bool nibble = len == 1;
  if (status == 0xB2) return OSR_TIMEOUT;
  // PN7160 short frame status 14h: Electronic Cats ISO14443-3A_write_block.ino:50
  if ((status != 0x00 && !(nci2_ && nibble && status == 0x14)) || !len) return OSR_ERROR;
  const uint8_t need = (uint8_t)(len + (!crc && !nibble ? 2 : 0));
  if (need > room) return OSR_ERROR;
  memcpy(rx, in + head, len);
  if (!crc && !nibble) osrCrcA(rx, len, rx + len); // as the caller expects it
  *rxLen = need;
  *rxBits = nibble ? 4 : 0;
  return OSR_OK;
}

// MFC_Authenticate_REQ, key in request (UM10936 Table 38)
bool OsrPn71xx::mfcAuth(uint8_t block, const uint8_t key[6], bool keyB, const OsrTag &) {
  if (st_ != Active || intf_ != 0x80) return false;
  uint8_t out[9], in[8], got = sizeof(in);
  out[0] = 0x40;
  out[1] = (uint8_t)(block < 128 ? block / 4 : 32 + (block - 128) / 16); // sector
  out[2] = keyB ? 0x90 : 0x10;
  memcpy(out + 3, key, 6);
  authed_ = exchange(out, sizeof(out), in, &got, RfMs) == OSR_OK && got == 2 && in[0] == 0x40
            && in[1] == 0x00;
  return authed_;
}

// Crypto1 ends only with a new activation
void OsrPn71xx::mfcStop() {
  if (authed_) halt();
}

bool OsrPn71xx::i15Field() {
  pump();
  if (restarted_ && !begin()) return false;
  if (!i15_) field(false);
  i15_ = true;
  return st_ != Idle || discover();
}

// Frame RF is transparent: any request, any tag.
// Chip adds, checks the CRC (UM10936 6.4.3)
OsrStatus OsrPn71xx::i15Frame(const uint8_t *tx, uint8_t txLen, uint8_t *rx, uint8_t *rxLen,
                              uint16_t timeoutMs) {
  uint8_t got = *rxLen;
  *rxLen = 0;
  if (!txLen || txLen > PKT - 3) return OSR_ERROR;
  pump();
  if (!i15_ || (restarted_ && !i15Field())) return OSR_TIMEOUT;
  if (st_ == Disc) waitFirstPoll();
  if (st_ == Select && !select()) return OSR_TIMEOUT;
  if (st_ != Active) return OSR_TIMEOUT;
  // Listed tags may be quiet: RESET TO READY
  while (nListed_) {
    uint8_t ready[10] = { 0x22, 0x26 }, r[4], n = sizeof(r);
    memcpy(ready + 2, listed_[--nListed_], 8);
    exchange(ready, sizeof(ready), r, &n, 10);
  }
  // 26 kbit/s: 3.3 bytes per ms
  const uint16_t airMs = (uint16_t)(2 + ((uint16_t)txLen + got) / 3);
  const OsrStatus st = exchange(tx, txLen, rx, &got, (uint16_t)(timeoutMs + airMs));
  if (st == OSR_OK) {
    tStart_ = bus_->ms();
    // Status last; 02: damaged, perhaps several tags
    if (got < 2 || rx[got - 1] != 0x00) return OSR_ERROR;
    *rxLen = (uint8_t)(got - 1);
    return OSR_OK;
  }
  if (credit_ && (uint32_t)(bus_->ms() - tStart_) < tFirst_) return st;
  // No credit or mute for long (UM10936 6.4.4)
  restart();
  return OSR_TIMEOUT;
}

#endif // __AVR__
