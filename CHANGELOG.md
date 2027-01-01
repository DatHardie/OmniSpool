# Changelog

## 0.0.1 (not released yet)

First release. Reader firmware 65, protocol 24, command line level 27. LCDWIKI ES3C40P: firmware 1062.
The program needs reader firmware 32 or newer and offers the update after connecting.
What we have tried on real hardware: [test status](docs/test-status.md).

**Tags**
- **Spoolman**: write the tag of a spool and link it, find the spool by its tag, create a new spool from its tag,
  save what is left by weighing, set the location, put empty spools into the archive
- **OpenSpool** on NTAG213, NTAG215, NTAG216 and MIFARE Classic 1K/4K: read and write, with password or
  permanent lock
- **OpenPrintTag** on NFC-V tags: read and write, with password or permanent lock on ICODE SLIX2
- **TigerTag** and TigerTag+ on NTAG213, NTAG215 and NTAG216: read and write; the signature of certified tags
  is checked
- **Bambu Lab**: read original tags, clone dumps onto Gen 2/CUID, Gen 4, FUID and UFUID tags, check whether
  the AMS could overwrite a clone
- **Tools**: tag info and analysis, reset, clone a tag onto another one of the same kind, sector scan, single
  NFC-V blocks, raw console

**Writing safely**
- Every tag is analysed before a write; what cannot be written is refused without a write attempt
- A question before everything that loses data or cannot be undone; scripts answer it with `--confirm`
- Writes, resets and clones that stopped half way can be continued, and so can a permanent lock
- NTAG and ICODE SLIX2: tags that are no NXP original are named
- Tag passwords are kept in the system keychain and can be exported and imported as an encrypted file

**Readers**
- Firmware for ESP8266, the ESP32 family, Raspberry Pi Pico and Pico 2, Arduino Uno, Nano, Mega 2560, Leonardo,
  Nano Every and Uno R4 and for six toolhead boards with an RP2040, flashed from the app
- Reader modules: RC522, M5Stack RFID2, PN532, CLRC663, MFRC630, MFRC631, PN5180, PN7150, PN7160, ST25R3916
- ESP boards also work over Wi-Fi and take firmware updates over USB or Wi-Fi without a boot button
- **LCDWIKI ES3C40P**, a reader with a touch display that works without a PC: writes OpenSpool, OpenPrintTag
  and TigerTag, clones Bambu Lab dumps from a microSD card, resets tags, works with the spools of a
  Spoolman server, protects tags with saved passwords; the app sends it the tag passwords and the Spoolman
  server

**Programs**
- App for Windows, Linux and macOS, in English and German, dark or light, with pages only for the tags you use
- Packages with everything inside: installer and `.zip` for Windows, AppImage and `.tar.gz` for Linux, `.dmg` for macOS
- `omnispool-cli` with JSON output for scripts and other programs ([CLI.md](docs/CLI.md))
- Filament data built in: SpoolmanDB, the OpenPrintTag database, the TigerTag products and Bambu Lab tag dumps, as
  files of the original projects. App and LCDWIKI ES3C40P load newer ones from there, later only what changed; the
  display also gets them from the app
