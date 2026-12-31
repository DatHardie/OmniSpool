# LCDWIKI ES3C40P: reader with a display

An ESP32-S3 board with a 4.0" touch display that works without a PC: it shows what is
on a tag, writes OpenSpool, OpenPrintTag and TigerTag tags, clones Bambu Lab tags, works with your spools in
Spoolman and resets tags. Plugged into a PC it is also a normal reader for OmniSpool.

What is tested on this board, and with which reader: [test status](../test-status.md#lcdwiki-es3c40p).

| Start screen | OpenSpool | Spool in Spoolman |
|---|---|---|
| ![Start screen with a tag](../screenshots/device-start.png) | ![OpenSpool form](../screenshots/device-openspool.png) | ![Spool with its tag](../screenshots/device-spoolman.png) |

You need the board and a [reader module](readers.md). A microSD card keeps Wi-Fi and Spoolman server over a
restart and holds the [databases](#databases); tag passwords work only with the card in the board. It needs FAT32;
cards over 32 GB are usually sold with exFAT. The [first start](#use) can format it.

## Connect the reader

Over I²C or SPI. Plug it in before you switch the board on. Do not
take a PN7150 or PN7160 for use without a PC: the board does not find them by itself, only after you
picked them in OmniSpool, and forgets that at every restart.

| I²C | Board |
|---|---|
| SDA | IIC connector, IO16 |
| SCL | IIC connector, IO15 |
| IRQ (PN7150, PN7160) | other connector, IO3 |
| VEN (PN7150, PN7160) | other connector, IO2 |
| 3.3 V, GND | IIC connector |

| SPI | Board |
|---|---|
| SS (NSS, SDA) | IO21 |
| SCK (SCL) | IO14 |
| MOSI | IO2 |
| MISO | IO3 |
| 3.3 V, GND | IIC connector |

- With SPI, 3.3 V and GND from the IIC connector are not tested. The connector with IO2 to IO21 carries only signals.
- Connect RST of an RC522 to 3.3 V.
- The PN5180 does not fit this board, and the PN7160 fits only over I²C.

Then flash it as in [Getting started](../getting-started.md#3-flash-the-firmware). On the reader page pick
*ESP32-S3 (LCDWIKI ES3C40P)*, **never** *ESP32-S3*: the general firmware would drive pins of the display and
the audio codec. OmniSpool refuses it only when the board already runs its own firmware.

## Use

The first start asks for the language, checks the microSD card, then asks for Wi-Fi and the tags you use, and offers to
load their [databases](#databases). After the language you can skip each step; the gear has all but the card later. **Format** deletes
everything on the card; only the key to passwords the board has saved stays.

Lay a tag on the reader: the start screen shows chip and filament, a tap on it the details. They stay after you take the
tag away, until the next one; the × clears them. **To a new tag** writes these values onto another tag, also in another
format; the first one stays as it is. Tap what you want to do. The board checks the tag first and
says why if it cannot do it. With more than four tiles the names are shorter, for example **Reset**.

- **OpenSpool, OpenPrintTag**: choose brand, material and color from the [database](#databases), or
  enter your own values. Write protection is none, a permanent lock or a [saved password](#tag-passwords).
  OpenPrintTag needs a [reader for NFC-V](README.md#reader-modules), without a PC that is the CLRC663; writing replaces everything on the tag.
- **TigerTag**: choose a brand and one of its [products](#databases), or **Own values ...** at the
  end of a list. TigerTag knows no write protection. The board has no clock, so the tag gets no date.
- **Spoolman**: with a tag on the reader the tile names its spool, a tap opens it. For that, the display sends the UID of
  each tag you place, and its own network name, to your server. Without a spool the tile opens the list, with buttons
  for its order and for the spools **Without tag**. Open a spool, then:
  - **Write** fills in its data as OpenSpool, TigerTag or OpenPrintTag, whatever fits the tag. After writing, the tag
    is linked to the spool. OpenPrintTag and TigerTag also get what is left on the spool; to write a full one,
    choose its weight again.
  - **Link** and **Unlink** change only Spoolman, not the tag.
  - **Location**: a tap changes where the spool is.
  - **Weigh**: put the spool on a scale and enter the weight. Spoolman gets what is left without the empty spool.
  - **Spool empty** puts the spool into the archive with 0 g left and unlinks its tags.

  A tag without a spool: tap it on the start screen, then **New spool** creates its spool in Spoolman and links the tag.
  You choose the filament first, or a fitting spool that has no tag yet. Bambu Lab spools have a tag on each side: for
  the second one, choose the spool that has the first.
- **Bambu Lab** writes a clone onto a [magic tag](../user-guide.md#bambu-lab), after a question also onto one
  in use, and needs an RC522, a PN532 or a CLRC663. Choose material and color from the [database](#databases), or one of your own scans.
  For each clone the board picks one of the saved tags of this color at random; a few colors have
  only one, so their clones share the UID. To save an original tag as your own scan, lay it on the reader, tap it on the start
  screen and tap **Save scan**: the card gets `OmniSpool/bambu_scans/<UID>.json`, which the app uses once you copy
  it into your [own dumps](../user-guide.md#where-your-data-is).
- **Reset tag** makes a used tag blank again. Do not reset original Bambu Lab tags: without
  their own scan OmniSpool cannot restore them.

If a question comes up, you may lift the tag to answer; put it back within 10 seconds.

The gear opens the settings: Wi-Fi, Spoolman, tag passwords, databases, which tiles the start screen shows, brightness,
when the display turns off (30 seconds as delivered), tones and the language, English or German. A touch or a new tag
wakes the display; that touch does nothing else.

### Tones

The 2-pin connector takes a speaker, 8 Ω with 1.5 W or 4 Ω with 2 W. While the board works on a tag, a sound
runs: hold the tag still until it ends. It also stops during a question.
When the tag slips away, a tone sounds and the screen asks for it: hold it to the reader again within
5 seconds, and the work goes on. Short tones also tell a placed tag, success, a refusal or an error, and a
question. Choose each sound, or none,
and the volume under gear → **Tones**; volume **Off** silences them all. Commands from the PC make no sound, and reading on the start screen
makes only the tone for the placed tag.

### Databases

The filaments to choose from are on the microSD card. Gear → **Databases** shows them for the tags you
use, that is for the tiles under gear → **Start screen**. Tap one to load it over Wi-Fi, or **Load** for all of them,
later **Update**. The display loads nothing on its own; when you turn on a tile whose database is missing, it
asks. The first time takes about 2 minutes for all four, later only changed files are loaded.
**incomplete** means that loading was interrupted: load it again to get the rest.

From a PC, over USB or Wi-Fi: open the **Settings** of OmniSpool and click **Send to the display → Databases**. It
sends only those for the tags you use.

| Database | Without it |
|---|---|
| OpenSpool | list built into the firmware |
| OpenPrintTag | list of OpenSpool |
| TigerTag | only your own values |
| Bambu Lab | only your own scans |

Without the TigerTag database the start screen shows brand and material of a TigerTag+, but not its name.

### Wi-Fi and Spoolman

Wi-Fi: 2.4 GHz, open or with WPA2 or WPA3. Spoolman: version 0.27.0 or newer. With the microSD card in the board,
connect it over USB, click **Send to the display → Spoolman server** in the **Settings** of OmniSpool and confirm on the display. The
password goes over the cable in clear text: confirm only what you have just started yourself.

Without a PC, enter the server under gear → **Spoolman**, the address with `http://` or `https://` and port, for example
`http://spoolman.local:7912`.

- Both are saved encrypted. The key is on the card in `OmniSpool/device-key.txt`: keep a copy in a safe
  place, without it everything saved is lost. The board needs the card at every start. If you enter them
  without a card, it forgets them at the next start.
- Whoever has the board and the card can read the saved passwords, and so can malware on a PC the board is
  plugged into.
- With `http://` a login goes over the network unencrypted; the display asks first. The password goes only to
  the server you entered it for: after you change the address to another server, enter it again.
- For `https://` with a certificate of your own, save that certificate, or the one of your authority, as
  `OmniSpool/ca.pem` (PEM, at most 8 KB) on the card. The board does not notice expired or revoked
  certificates.

### Firmware

Gear → **Firmware** loads the latest OmniSpool release over Wi-Fi, once a release exists. If the new firmware does not start, the board
returns to the one before. Your own firmware file goes to the board from the app, over USB or Wi-Fi: **Flash
firmware → Other file...**.

### Tag passwords

They are saved encrypted in the same way. To protect a tag, choose **Write protection → Password (reversible)** and a
saved password or a new random one. The display never shows the digits. A tag with a password can be written
and reset if the board has saved the password for this tag. With write protection **None**, writing removes
the password after a question.

**Export new passwords.** If the board is lost, or the card without a copy of its key file, these tags stay
read-only for good.

- **Export** (gear → **Tag passwords**) writes `OmniSpool/passwords/omnispool-passwords-001.json` (then 002
  and so on), which OmniSpool and other boards can import. The export password needs 12 characters; the
  display can suggest one.
- **Import**: in the **Settings** of OmniSpool click **Tag passwords → Export**, tick **For the display device (LCDWIKI ES3C40P)** and
  copy the file to `OmniSpool/passwords` on the card. On the display tap gear → **Tag passwords** →
  **Import**, choose the file and enter its export password. Then delete the file, on the display or the PC.
- **From the PC over USB**: in the **Settings** of OmniSpool click **Send to the display → Passwords**, then
  confirm on the display. The passwords go over the cable in clear text: confirm only what you have just started
  yourself.

There is room for 47 passwords with one tag each, more with short names.

## Together with a PC

Over USB, or without a cable once the display is in your Wi-Fi network: choose the connection **Wi-Fi** in
OmniSpool; the name of the board is on the display under gear → **Wi-Fi** → the connected network. An access password for the network is
set in OmniSpool over USB under **Wi-Fi...** ([more](../getting-started.md#5-use-the-reader-over-wi-fi)).

The PC and the display share the reader, first come, first served: during a process on the display the PC
gets the error `busy`. The display waits while the PC uses the reader and goes on 3 seconds after the last
command, even if the PC still shows a question: finish there first.

Updating the firmware from the PC keeps what is saved on the board.
