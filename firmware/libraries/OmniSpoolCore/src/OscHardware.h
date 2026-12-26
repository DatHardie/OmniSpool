#ifndef OSC_HARDWARE_H
#define OSC_HARDWARE_H

#include "OscFeatures.h"
#include "OscJson.h"
#include "OscText.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#if OSC_FEATURE_BOARD_TABLES

// Known controllers, readers and board pins
namespace osc::hw {

// GPIO by role, e.g. "SDA / SS"
using Pins = std::map<std::string, int>;

// Chip maker, first sidebar list
struct Vendor
{
    std::string id;
    std::string name;
    std::string boards;  // hint, e.g. Arduino boards
};

struct Mcu
{
    std::string id;
    std::string name;
    std::string vendor;  // Vendor::id
    bool wifi;       // of the chip, or of one beside it
    bool bluetooth;
    bool experimental = false; // not tested on hardware
};

// Buses of a reader module (flags)
enum ReaderBus { BusSpi = 1, BusI2c = 2 };

struct Reader
{
    std::string id;
    std::string name;
    bool supported;
    bool pcDevice;   // directly on the PC, no controller
    int buses = BusSpi;
    std::vector<int> i2cAddresses = {}; // choices, first is the default
    bool experimental = false;    // driver not tested on hardware
    bool preferI2c = false;       // usual module: I2C
};

struct BoardPin
{
    std::string label;   // board label, e.g. "D8"
    int gpio;
    char strap;      // boot level 'L'/'H', 0 = free
};

struct PinRole
{
    std::string role;    // e.g. "SDA / SS"
    int defaultGpio;
    bool fixed;      // hardware SPI, cannot be chosen
    bool optional = false; // may stay unused (-1)
};

const std::vector<Vendor> &vendors();
const std::vector<Mcu> &mcus();
const std::vector<Reader> &readers();
std::vector<BoardPin> boardPins(const std::string &mcuId);
// bus 0: the reader's first bus
std::vector<PinRole> readerPins(const std::string &mcuId, const std::string &readerId, int bus = 0);
std::string pinLabel(const std::string &mcuId, int gpio);
// 8-bit AVR: no cfgset, always default pins
bool hasFixedPins(const std::string &mcuId);
// The firmware joins a network, is found there
bool hasNetwork(const std::string &mcuId);
// cfgset value; pins by role; empty if none
std::string readerSetting(const std::string &mcuId, const std::string &readerId, int bus, int i2cAddress,
                      const Pins &pins);
// cfgset with a readerSetting() value
JsonObject settingCommand(const std::string &value);
// Reader ids for a reported chip, usual first
std::vector<std::string> readersForChip(const std::string &chip, int bus);
// "mcu" of ready/ping; USB IDs tell boards apart
// Fitting boards; a reported "board" only
std::vector<std::string> mcuCandidates(const std::string &reported, std::uint16_t usbProductId = 0,
                          std::uint16_t usbVendorId = 0, const std::string &board = {});
// Reported "board" if known and fitting, else empty
std::string boardImage(const std::string &reported, const std::string &board);

// Toolhead boards: what the reader connector offers
enum BoardFlag {
    Needs24V = 1,    // USB alone does not power the board
    SolderPads = 2,  // reader pins are pads, no connector
    FanBoard = 4,    // I2C on the fan board header
    Logic5V = 8,     // level shifter, 5 V signals
    DisplayBoard = 512,    // I2C shared with touch, SPI header without supply
    BoardImage = 1024      // firmware for this board only
};
struct BoardInfo
{
    int supplyMv = 0;  // supply at the reader connector, 0: none
    int flags = 0;     // BoardFlag
    std::string usbJumper; // jumper for USB power, empty: none needed
};
// Empty for boards without notes
BoardInfo boardInfo(const std::string &mcuId);
// Wiring, supply and switches; pins: role to GPIO
std::vector<Text> wiringNotes(const std::string &mcuId, const std::string &readerId, int bus, const Pins &pins);
// Native USB boards that send only with DTR
bool needsDtr(std::uint16_t usbVendorId, std::uint16_t usbProductId);

} // namespace osc::hw

#endif // OSC_FEATURE_BOARD_TABLES

#endif // OSC_HARDWARE_H
