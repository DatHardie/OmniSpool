# User guide

OmniSpool has a sidebar for the reader and one tab per tag system. First time?
Start with [Getting started](getting-started.md).

## Basics

- **Every write starts with a check.** If a tab cannot write the tag on the
  reader, it writes nothing and the log says why. A link in the log leads to
  [Reset tag](#reset-tag) if that helps.
- **Keep the tag on the reader** until the status bar shows that the action is
  finished. A MIFARE Classic tag taken away while it is written can lose a
  sector for good.
- **Board and reader** are chosen in the sidebar. The search field finds boards
  by name, e.g. *Uno*, *Pico* or *XIAO*.
- **Language**: English or German, *Language* menu, after a restart.
- **Scripts**: `omnispool-cli` does the same from the [command line](CLI.md).

## Spoolman

Links tags to spools on your [Spoolman](https://github.com/Donkie/Spoolman)
server (0.27.0 or newer). Only the tag's UID is used, nothing is written onto
the tag.

1. Enter the server address, e.g. `http://spoolman.local:7912`, with the base path
   if Spoolman runs behind a reverse proxy. **User name** and **password** are
   only needed if your proxy asks for them.
2. Pick a spool and click **Read tag UID**, then **Link tag to selected spool**.
   If the tag already belongs to another spool, OmniSpool asks before moving it.
3. **Find spool by tag** shows which spool or filament a tag belongs to,
   **Unlink tag** removes the tags of the selected spool.

OmniSpool warns before it sends the password over an unencrypted `http://`
connection. The password goes only to the server you entered it for: after you change the
address to another server, enter it again.

## OpenSpool

![OpenSpool tab](screenshots/openspool.png)

Writes and reads filament data in the
[OpenSpool](https://github.com/spuder/OpenSpool) format.

1. Pick or type **brand**, **type**, **material** and **color**. OmniSpool fills
   in color code and nozzle temperatures from SpoolmanDB; you can change
   everything.
2. Below the buttons you see which tags the data fits on, or what is missing.
3. Choose the [write protection](#write-protection-and-passwords) and click
   **Write tag**.

**Read tag** fills the form from a tag.

- Printers choose their profile by the **type**. If type and material do not go
  together, OmniSpool asks which one to keep.
- If you change the code of a listed color, OmniSpool asks for a name and saves it
  as your own color. The trash button deletes it.
- Use NTAG215 or NTAG216. On an NTAG213 the data usually does not fit. MIFARE
  Classic tags work too, but of the known OpenSpool readers only OpenSpool's
  ESPHome firmware reads them.
- A blank MIFARE Classic tag is formatted first. Tags with foreign keys or data of
  other applications are left alone.

## Write protection and passwords

| Choice | Effect | Reversible |
|--------|--------|------------|
| None | Everyone can write the tag. Removes an existing password if you have it. | – |
| Password | Everyone can read, writing needs the password. | yes |
| Lock permanently | Nobody can ever write the tag again. OmniSpool asks first. | **no** |

A password has 12 hex characters and is generated or typed. With **Remember** it
goes into the system keychain and is used automatically the next time you write
that tag. Without it, write all 12 characters down: they are gone when OmniSpool
closes, and the tag cannot be written without them.

The **Passwords** menu exports the remembered passwords to an encrypted file and
imports them again.

## Bambu Lab

![Bambu Lab tab](screenshots/bambu.png)

- **Read Bambu tag** reads an original tag, shows material and color and saves the
  dump.
- **Write clone to magic card** writes a dump of the selected filament and color,
  with its UID, onto a blank magic card:

  | Card | Result |
  |------|--------|
  | Gen 4 GTU | Clone, can be rewritten. |
  | UFUID / USCUID | Clone, then sealed for good (asks first); the AMS ignores unsealed cards. |
  | FUID | Clone, the UID can be written only once (asks first). |
  | Gen 2 / CUID | Clone with a warning: the AMS can overwrite these cards and make them unusable ([issue #41](https://github.com/Bambu-Research-Group/RFID-Tag-Guide/issues/41)). |
  | Gen 1a/1b | Refused, the AMS rejects them. |
  | Gen 3, GDM | Not supported yet. |

- **Check AMS safety** tests whether the AMS could overwrite the card, without
  writing. It also runs after every clone.

The data on original tags is write-protected, and the AMS accepts only genuine data: your own
filament values do not work in this format.

## Diagnostics

![Diagnostics tab](screenshots/diagnostics.png)

| Function | What it does |
|---|---|
| **Tag info and magic card detection** | Chip, UID, magic card type, NTAGs that are no NXP original, and which tabs can use the tag |
| **Analyse tag** | Content, keys and protection in plain text, and whether a reset is possible; writes nothing |
| **Sector scan** | Keys and access of every MIFARE Classic sector; with unknown keys it takes more than a minute |
| **NTAG details** | Type, protection, NDEF records and memory |
| **Tools → Reset tag** | See [below](#reset-tag) |
| **Tools → Clone tag** | See [below](#clone-tag) |
| **Tools → NFC-V tags** | Reads the memory and writes single blocks; only with a [reader](hardware/readers.md) for ISO 15693 |
| **Device** | Checks the reader, derives Bambu keys from a UID |
| **Raw console** | Sends [protocol](../firmware/PROTOCOL.md) commands by hand |

### Reset tag

Makes a used tag blank again: OpenSpool tags, clones on magic cards, NTAGs. It
shows what it will do and asks first. The UID always stays. An interrupted reset
continues when you start it again.

Not possible: permanently locked tags, tags with unknown keys or passwords, and
original Bambu tags that are not in the collection.

### Clone tag

Copies a tag onto another one of the same kind.

1. Lay the source on the reader and click **Read source**.
2. Lay the target on the reader and click **Write to target**. Several targets in
   a row are possible. A target that holds data is overwritten after a question.

The UID comes along only onto magic 1K cards. Locks and NTAG passwords are not
copied.

## Where your data is

- **Own Bambu dumps**: `bambu_dumps/` in your user data folder, on Linux
  `~/.local/share/OmniSpool/OmniSpool/`. Updates never touch them.
- **Passwords**: in the system keychain.
- **Filament list**: shipped with the program; **Load SpoolmanDB from the web** in
  the OpenSpool tab saves the newest one as `filament_db.json` in the same user
  data folder. OmniSpool uses the newer of the two, so a program update with
  newer data replaces an older download.
