// PN7150, PN7160, PN7161 (NCI): UM10936, UM11495, NCI 1.0
// PN7160 sources beyond NXP: see OsrPn71xx.cpp
#ifndef OSR_PN71XX_H
#define OSR_PN71XX_H

#include "OsrPn532.h" // OsrFrameBus

// 8-bit AVR: no PN71xx (flash)
#if !defined(__AVR__)

// Bus: write packet, ready = IRQ, read parts
class OsrPn71xx : public OsrReader {
public:
  explicit OsrPn71xx(OsrFrameBus *bus) : bus_(bus) {}
  void setBus(OsrFrameBus *bus) { bus_ = bus; }
  uint32_t now() override { return bus_->ms(); }
  // Two periods: a garbled poll is no absence
  // 100 ms: halt and failed selection before them
  uint16_t searchMs() const override { return (uint16_t)(2 * tFirst_ + 100); }

  bool begin() override;
  uint8_t version() override { return ver_; }
  // NCI: chip adds parity and CRC
  uint8_t raw() const override { return 0; }
  void field(bool on) override;
  bool fieldIsOn() override { return st_ != Idle; }
  bool wakeup(OsrTag &tag) override;
  void halt() override;
  OsrStatus transceive(const uint8_t *tx, uint8_t txLen, uint8_t txBits, bool crc, uint8_t *rx,
                       uint8_t *rxLen, uint8_t *rxBits, uint16_t timeoutMs) override;
  bool mfcAuth(uint8_t block, const uint8_t key[6], bool keyB, const OsrTag &tag) override;
  void mfcStop() override;
  bool i15() const override { return true; }
  bool i15Field() override;
  OsrStatus i15Frame(const uint8_t *tx, uint8_t txLen, uint8_t *rx, uint8_t *rxLen,
                     uint16_t timeoutMs) override;

  // 0x50 PN7150, 0x61 PN7160, 0x71 PN7161; 0: none
  uint8_t model() const { return model_; }

  static const uint8_t PKT = 80; // longest packet kept

private:
  enum State : uint8_t { Idle, Disc, Select, Active };

  int8_t recv(uint8_t *p, uint16_t ms, uint8_t *rx = nullptr, uint8_t room = 0);
  void pump();
  void async(const uint8_t *p);
  void activated(const uint8_t *p);
  bool command(const uint8_t *cmd, uint8_t len, uint8_t *rsp);
  bool ok(const uint8_t *cmd, uint8_t len);
  bool discover();
  void forget();
  void restart();
  void lost();
  bool select();
  void waitFirstPoll();
  OsrStatus exchange(const uint8_t *tx, uint8_t txLen, uint8_t *rx, uint8_t *rxLen,
                     uint16_t timeoutMs);

  OsrFrameBus *bus_;
  OsrTag tag_;            // valid while Active; before: last UID listed
  uint32_t tStart_ = 0;   // last discover or select command, ISO 15693 answer
  uint16_t tFirst_ = 0;   // wait for the first poll, ms
  State st_ = Idle;
  uint8_t model_ = 0, ver_ = 0;
  uint8_t id_ = 0, proto_ = 0, intf_ = 0; // activation; candidate while selecting
  uint8_t ifErr_ = 0;     // CORE_INTERFACE_ERROR_NTF status
  bool credit_ = false;   // a data packet may be sent
  bool nci2_ = false;     // PN7160, PN7161
  bool used_ = false;     // activation spent: re-activate first
  bool authed_ = false;   // Crypto1 on in the chip
  bool failed_ = false;   // activation failed (status A1)
  bool others_ = false;   // RF_DISCOVER_NTF named several UIDs
  bool restarted_ = false; // the chip restarted by itself
  bool i15_ = false;      // polls for ISO 15693
  uint8_t nListed_ = 0;   // ISO 15693 tags of RF_DISCOVER_NTF
  uint8_t listed_[2][8];
};

#endif // __AVR__

#endif
