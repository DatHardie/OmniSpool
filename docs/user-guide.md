# User guide

OmniSpool has a sidebar for the reader and one tab per tag system. First time?
Start with [Getting started](getting-started.md).

## Basics

- **Every write starts with a check.** If a tab cannot write the tag on the
  reader, it writes nothing and the log says why. A link in the log leads to
  [Reset tag](#reset-tag) if that helps.
- **One tag at a time**: with several NTAG or MIFARE Classic tags on the reader, OmniSpool says so and uses
  none of them. Of several NFC-V tags it takes one and names it in the log. An NFC-V tag beside NTAG or
  MIFARE Classic tags: only one kind is noticed, sometimes the one, sometimes the other.
- **Keep the tag on the reader** until the status bar shows that the action is
  finished. If it slips off, put it back within 5 seconds and the action goes on.
  A MIFARE Classic tag taken away while it is written can lose a sector for good.
- **Board and reader** are chosen in the sidebar. The search field finds boards
  by name, e.g. *Uno* or *Pico*.
- **Language**: English or German, *Language* menu, after a restart.
- **Scripts**: `omnispool-cli` does the same from the [command line](CLI.md).

## Spoolman

Links tags to spools on your [Spoolman](https://github.com/Donkie/Spoolman)
server (0.27.0 or newer). Only the tag's UID is used, nothing is written onto
the tag.

1. Enter the server address, e.g. `http://spoolman.local:7912`, with the base path
   if Spoolman runs behind a reverse proxy. **User name** and **password** are
   only needed if your proxy asks for them. Click **Refresh**: the list then shows your spools.
2. Lay the tag on the reader, pick a spool and click **Link the tag on the reader**.
   If the tag already belongs to another spool, OmniSpool asks before moving it.
3. **Find the spool of the tag** shows which spool or filament the tag on the reader belongs to,
   **Unlink the tag on the reader** removes it from its spool. Tag lost or broken? Right-click the
   spool and choose **Unlink the tags of this spool...**; this needs no reader.

OmniSpool warns before it sends the password over an unencrypted `http://`
connection. The password goes only to the server you entered it for: after you change the
address to another server, enter it again.

**Send server to the display device...** saves address and login on an
[LCDWIKI ES3C40P](hardware/lcdwiki-es3c40p.md#wi-fi-and-spoolman) connected over USB,
with its microSD card inserted. Confirm it on its screen.

## OpenSpool

![OpenSpool tab](screenshots/openspool.png)

Writes and reads filament data in the
[OpenSpool](https://github.com/spuder/OpenSpool) format.

1. Pick or type **brand**, **type**, **material** and **color**. OmniSpool fills
   in color code and nozzle temperatures from SpoolmanDB; you can change
   everything. The field beside a color code opens a color dialog. If neither
   SpoolmanDB nor the type has temperatures, enter them yourself. For some transparent colors it leaves the color code empty and
   says so in the log: enter it yourself.
2. Below the form you see what is missing or wrong, and which tags are too small for the data.
3. Choose the [write protection](#write-protection-and-passwords) and click
   **Write tag**. If the tag holds other data, OmniSpool asks before it overwrites them.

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

## OpenPrintTag

![OpenPrintTag tab](screenshots/openprinttag.png)

Writes and reads material data in the [OpenPrintTag](https://openprinttag.org) format on NFC-V
tags (ISO 15693), made for the ICODE SLIX2. Needs a [reader](hardware/README.md#reader-modules) for ISO 15693.

1. Pick or type **brand**, **material in the database** and **material name**. OmniSpool fills in
   what the OpenPrintTag database knows: color code, temperatures, density, diameter, weight, empty spool. If the
   list has several weights, enter the net weight; the empty spool follows. The **material type** is
   the coarse type of the OpenPrintTag list, for example PLA for PLA+ or PLA-CF. If the name does not
   show one, or two as in PC+ABS, it stays "not set": choose it yourself.
2. Fields that the form does not show: choose one under **Other fields**, click **Add field** and
   type the value; lists separated by commas.
3. Choose **Change these fields** or **New spool**, the
   [write protection](#write-protection-and-passwords), and click **Write tag**.

**Read tag** fills the form, other fields included.

- Empty fields of the form are removed from the tag; so is a row removed from **Other fields**.
  Fields that OmniSpool does not know stay on the tag, and so do fields whose value it does not
  accept, as long as you write the tag you read and leave them empty.
- **New spool** removes all other data first, the used amount included, and gives the spool a new
  ID. Use it when a tag moves to another spool. OmniSpool asks first if the tag holds data.
- A blank tag is set up for OpenPrintTag. A tag with other data is set up anew only after a
  question; its old content is lost.
- **Used in g** is also updated by printers. It stays writable on protected tags.
- At the bottom you see what is wrong, or that the data does not fit on an ICODE SLIX2.

## TigerTag

![TigerTag tab](screenshots/tigertag.png)

Writes and reads tags compatible with [TigerTag](https://github.com/TigerTag-Project/TigerTag-RFID-Guide) on NTAG213, NTAG215 and NTAG216.

- **TigerTag+**: pick **brand** and **product**. The tag gets the number of the product; its values are
  fixed, you add only what is left of the filament, the TD value and a message.
- **TigerTag**: choose **own values** as the product and enter them. Tag readers show a brand that TigerTag does
  not know as "Generic".

**Read tag** fills the form and says whether the tag is certified: only TigerTag can sign tags, so a tag you
write is never certified. If you write on a certified one, OmniSpool asks first, because its signature is lost for
good.

The products come from TigerTag's public [database](#databases). There is no write protection for TigerTags.

## Write protection and passwords

- **None**: everyone can write the tag. An existing password is removed if you have it; OmniSpool asks first.
- **Password**: everyone can read, writing needs the password. You can remove it again.
- **Lock permanently**: nobody can ever write the tag again. This **cannot be undone**; OmniSpool asks first.

A password has 12 hex characters and is generated or typed; `FFFFFFFF`, with which tags are
delivered, is not accepted. **Remember** is set: the password
goes into the system keychain and is used automatically the next time you write
that tag. If you switch it off, write all 12 characters down (**Show digits** shows them again): they are
gone when OmniSpool closes, and the tag cannot be written without them.

On OpenPrintTag tags only ICODE SLIX2 tags can be protected; the first 8 characters of the
password are used. The password also keeps others from switching the tag off for good.

The **Passwords** menu exports the remembered passwords to an encrypted file and
imports them again. **For the display device** makes a file the
[LCDWIKI ES3C40P](hardware/lcdwiki-es3c40p.md#tag-passwords) can import. That file is easier to crack than a
normal export: choose a long export password and delete the file after the import.
**Send to the display device** saves passwords on this board over USB, without a file.

## Bambu Lab

![Bambu Lab tab](screenshots/bambu.png)

- **Read Bambu tag** reads an original tag, shows material and color and saves the
  dump.
- **Write clone to magic tag** writes a dump of the selected filament and color,
  with its UID, onto a magic tag. A tag in use is emptied first, after a question. Some Gen 2/CUID tags with an
  older clone need [Reset tag](#reset-tag) first; the message says so.

  - **Gen 4 GTU**: can be rewritten.
  - **UFUID/USCUID**: sealed for good after writing, OmniSpool asks first. The AMS ignores unsealed tags.
  - **FUID**: the UID can be written only once, OmniSpool asks first. If writing stops, write the same filament
    and color again.
  - **Gen 2/CUID**: works, with a warning: the AMS can overwrite these tags and make them unusable
    ([issue #41](https://github.com/Bambu-Research-Group/RFID-Tag-Guide/issues/41)).
  - **Gen 1a/1b**: refused, the AMS rejects them.
  - **Gen 3, GDM**: not supported yet.

- **Check AMS safety** tests whether the AMS could overwrite the tag on the reader, without
  writing. It also runs after every clone.

The data on original tags is write-protected, and the AMS accepts only genuine data: your own
filament values do not work in this format.

## Databases

Brands, products and Bambu Lab dumps are shipped with OmniSpool. **Databases...** in the tabs OpenSpool, OpenPrintTag,
TigerTag and Bambu Lab shows how new they are.

- **Load from the web** loads what is newer. Nothing is loaded without your click.
- **Send to display** loads the newest data for an [LCDWIKI ES3C40P](hardware/lcdwiki-es3c40p.md#databases) and
  copies it onto its microSD card. It skips what is already there. Without internet it sends what it loaded before.

## Diagnostics

![Diagnostics tab](screenshots/diagnostics.png)

- **Analyse tag** writes nothing and shows:
  - chip, UID and magic tag type, and NTAG and ICODE SLIX2 tags that are no NXP original
  - content, keys and protection in plain text
  - which modes can use the tag, why others cannot, and whether a reset is possible
- **Sector scan** shows keys and access of every MIFARE Classic sector. It asks first, because it writes the
  first block of each sector back unchanged. With unknown keys it takes more than a minute.
- **NTAG details** shows type, protection, NDEF records and memory.
- **Tools → Reset tag**: see [below](#reset-tag).
- **Tools → Clone tag**: see [below](#clone-tag).
- **Tools → NFC-V tags** reads the memory and writes single blocks, only with a
  [reader](hardware/README.md#reader-modules) for ISO 15693.
- **Tools → Derive Bambu keys** shows the keys of a Bambu Lab tag from its UID, without reader and tag.
- **Raw console** sends [protocol](../firmware/PROTOCOL.md) commands by hand, without any check by OmniSpool.
  - It asks before the first command of a connection.
  - Tag passwords are shown as `***`, except inside `raw` frames.
  - Some commands lock or ruin a tag for good.

### Reset tag

Makes a used tag blank again: OpenSpool tags, clones on magic tags, NTAGs and NFC-V tags with
OpenPrintTag or other data. It shows what it will do and asks first. The UID always stays. An
interrupted reset continues when you start it again.

Not possible: permanently locked tags and tags with unknown keys or passwords.

Do not reset original Bambu Lab tags: without their own dump OmniSpool cannot restore them. It
asks an extra question before.

### Clone tag

Copies a tag onto another one of the same kind.

1. Lay the source on the reader and click **Read source**.
2. Lay the target on the reader and click **Write to target**. Several targets in
   a row are possible. A target that holds data is overwritten after a question;
   a certified TigerTag+ loses its signature for good.

The UID comes along only onto magic 1K tags, and a Bambu Lab tag is copied only
together with its UID. Locks and NTAG passwords are not copied.

## Where your data is

- **Own Bambu dumps**: `bambu_dumps/` in your user data folder, on Linux
  `~/.local/share/OmniSpool/OmniSpool/`. Updates never touch them.
  Dumps from the microSD card of an [LCDWIKI ES3C40P](hardware/lcdwiki-es3c40p.md#use) can be copied
  there.
- **Passwords**: in the system keychain.
- **Loaded [databases](#databases)**: `filament_db.json`, `openprinttag_db.json`, `bambu_dumps.bin` and `tigertag/`
  in the same user data folder. OmniSpool uses the newer one of these and the shipped data. `originals/` is only for
  **Send to display**; you may delete it.
