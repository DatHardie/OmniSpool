# User guide

OmniSpool has one page per tag system, one with tools and one with the settings. The reader is at the bottom
left: a click opens its page. First time? Start with [Getting started](getting-started.md).

## Basics

- **Every write starts with a check.** If a page cannot write the tag on the
  reader, it writes nothing and the line at the bottom says why. A link beside it leads to
  [Reset tag](#reset-tag) if that helps. **History** shows all messages.
- **One tag at a time**: with several NTAG or MIFARE Classic tags on the reader, OmniSpool says so and uses
  none of them. Of several NFC-V tags it takes one and names it in the history. An NFC-V tag beside NTAG or
  MIFARE Classic tags: only one kind is noticed, sometimes the one, sometimes the other.
- **Keep the tag on the reader** until the line at the bottom shows that the action is
  finished. If it slips off, put it back within 5 seconds and the action goes on.
  A MIFARE Classic tag taken away while it is written can lose a sector for good.
- **Colors** are tiles: click one. OpenSpool and OpenPrintTag also have **Own color** for one that is not there.
- **Scripts**: `omnispool-cli` does the same from the [command line](CLI.md).

## Which tag for which printer

As of December 2026, from the makers and projects, not tested by us. Which chip to buy:
[supported tags](supported-tags.md#which-tag-to-choose).

- **Bambu Lab AMS**: only [Bambu Lab](#bambu-lab) tags and clones of them; [OpenSpool](#openspool) with its
  [own reader](https://github.com/spuder/OpenSpool).
- **Prusa CORE One, CORE One L** (without INDX or MMU): [OpenPrintTag](#openprinttag) with Prusa's
  [reader](https://help.prusa3d.com/article/prusa-openprinttag-upgrade-for-core-one-l_1246289) and firmware
  9.2.0 or newer; older ones can crash on some tags.
- **Snapmaker U1**: its own reader takes OpenSpool on an NTAG or, with **OpenRFID** switched on, [TigerTag](#tigertag),
  both only with the [extended firmware](https://github.com/paxx12-snapmaker-u1/SnapmakerU1-Extended-Firmware),
  which is not from Snapmaker.
- **Creality CFS, ELEGOO**: tags of their own, which OmniSpool does not write.
- **Bambu Lab (only in LAN mode with Developer mode), Creality, FlashForge, Anycubic, Snapmaker U1**: TigerTag with
  the reader [TigerSpool](https://github.com/TigerTag-Project/TigerSpool-RFID) and a TigerTag account.

## Spoolman

Works with the spools of your [Spoolman](https://github.com/Donkie/Spoolman)
server (0.27.0 or newer): writes their tags, links tags to them and saves how much is left.

![Page Spoolman](screenshots/spoolman.png)

1. Click **Enter server...** and enter the address, e.g. `http://spoolman.local:7912`, with the base path
   if Spoolman runs behind a reverse proxy. **User name** and **password** are
   only needed if your proxy asks for them. The list then shows your spools; the button beside **Archived spools**
   loads it again. **Without tag** leaves only the spools that still need one. Later you change the server in the
   [settings](#settings).
2. Pick a spool, then:
   - **Write tag** fills in its data as OpenSpool, OpenPrintTag or TigerTag. Look it over and write it; the tag
     is then linked to the spool. The × above the form or another filament ends that.
   - **Link tag** links the tag on the reader by its UID and writes nothing onto it. If the tag already belongs to
     another spool, OmniSpool asks before moving it. Spools with a tag have a tag symbol.
   - The pencil beside **Location** changes where the spool is.
   - **Weigh...**: put the spool on a scale and enter the weight. Spoolman gets what is left without the empty spool.
   - **Spool empty...** puts the spool into the archive with 0 g left and unlinks its tags.
3. **New spool...** creates the spool of the tag on the reader in Spoolman and links the tag. You choose the filament
   first; if Spoolman already has a fitting spool without a tag, you can link that one instead. Bambu Lab spools
   have a tag on each side: for the second one, choose the spool that has the first.
4. **Find by tag** shows which spool or filament the tag on the reader belongs to,
   **Unlink tag** removes it from its spool. Tag lost or broken? Right-click the
   spool and choose **Unlink the tags of this spool...**; this needs no reader.

OmniSpool warns before it sends the password over an unencrypted `http://`
connection. The password goes only to the server you entered it for: after you change the
address to another server, enter it again.

## OpenSpool

![Page OpenSpool](screenshots/openspool.png)

Writes and reads filament data in the
[OpenSpool](https://github.com/spuder/OpenSpool) format.

1. Pick or type **brand** and **material** and click a color. OmniSpool fills
   in filament type, color code and nozzle temperatures from SpoolmanDB; you can change
   everything. The field beside a color code opens a color dialog. If neither
   SpoolmanDB nor the type has temperatures, enter them yourself. For some transparent colors it leaves the color code
   empty and says so: enter it yourself.
2. Below the form you see what is missing or wrong, and which tags are too small for the data.
3. Choose the [write protection](#write-protection-and-passwords) and click
   **Write tag**. If the tag holds other data, OmniSpool asks before it overwrites them.

**Read tag** fills the form from a tag.

- Printers choose their profile by the **filament type**. If type and material do not go
  together, OmniSpool asks whether to keep both or adjust the other one.
- **Own color** takes a name and a code; OmniSpool keeps the color once you have written a tag with it. To change the
  code of a listed color, click the color, then **Own color**: OmniSpool asks for a name and saves it as your own color.
  The trash button deletes it.
- Data that other programs added to the tag stay when you write the same filament to it again.
- Use NTAG215 or NTAG216. On an NTAG213 the data usually does not fit. MIFARE
  Classic tags work too, but of the known OpenSpool readers only OpenSpool's
  ESPHome firmware reads them.
- A blank MIFARE Classic tag is formatted first. Tags with foreign keys or data of
  other applications are left alone.

## OpenPrintTag

![Page OpenPrintTag](screenshots/openprinttag.png)

Writes and reads material data in the [OpenPrintTag](https://openprinttag.org) format on NFC-V
tags (ISO 15693), made for the ICODE SLIX2. Needs a [reader](hardware/README.md#reader-modules) for ISO 15693.

1. Pick or type **brand** and **material** and click a color. OmniSpool fills in
   what the OpenPrintTag database knows: color code, temperatures, density, diameter, weight, empty spool. Below the
   colors you open a line to see and change its values. If the
   list has several weights, enter the net weight; the empty spool follows. The **material type** is
   the coarse type of the OpenPrintTag list, for example PLA for PLA+ or PLA-CF. If the name does not
   show one, or two as in PC+ABS, it stays "not set": choose it yourself.
2. Fields that the form does not show: choose one under **Other fields**, click **Add field** and
   type the value; lists separated by commas.
3. Under **When writing** choose **Change these fields** or **New spool**, at the right the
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

![Page TigerTag](screenshots/tigertag.png)

Writes and reads tags compatible with [TigerTag](https://github.com/TigerTag-Project/TigerTag-RFID-Guide) on NTAG213, NTAG215 and NTAG216.

- **TigerTag+**: pick **brand** and **series** and click a product. The tag gets the number of the product; its values are
  fixed, you add only what is left of the filament, the TD value and a message.
- **TigerTag**: click **Own values** and enter them. Tag readers show a brand that TigerTag does
  not know as "Generic".

**Read tag** fills the form and says whether the tag is certified: only TigerTag can sign tags, so a tag you
write is never certified. If you write on a certified one, OmniSpool asks first, because its signature is lost for
good.

The products come from TigerTag's public [database](#databases). There is no write protection for TigerTags.

## Write protection and passwords

- **None**: everyone can write the tag. An existing password is removed if you have it; OmniSpool asks first.
- **Password (reversible)**: everyone can read, writing needs the password. You can remove it again.
- **Lock permanently**: nobody can ever write the tag again. This **cannot be undone**; OmniSpool asks first.

A password has 12 hex characters and is generated or typed; `FFFFFFFF`, with which tags are
delivered, is not accepted. **Remember** is set: the password
goes into the system keychain and is used automatically the next time you write
that tag. If you switch it off, write all 12 characters down (**Show digits** shows them again): they are
gone when OmniSpool closes, and the tag cannot be written without them.

On OpenPrintTag tags only ICODE SLIX2 tags can be protected; the first 8 characters of the
password are used. The password also keeps others from switching the tag off for good.

The [settings](#settings) list the remembered passwords. **Export** writes them to an encrypted file, **Import**
reads it again. **For the display device (LCDWIKI ES3C40P)** makes a file the
[LCDWIKI ES3C40P](hardware/lcdwiki-es3c40p.md#tag-passwords) can import. That file is easier to crack than a
normal export: choose a long export password and delete the file after the import.
**Send to the display → Passwords** saves passwords on this board over USB, without a file.

## Bambu Lab

![Page Bambu Lab](screenshots/bambu.png)

- **Read tag** reads an original tag, shows material, color and print values and saves the
  dump.
- **Write clone** writes a dump of the selected filament and color,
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

Brands, products and Bambu Lab dumps are shipped with OmniSpool. The [settings](#settings) show how new they are.

- **Update databases** loads what is newer from the original projects, for the tags you use. Nothing is loaded
  without your click.
- **Send to the display → Databases** copies what is newer onto the microSD card of an
  [LCDWIKI ES3C40P](hardware/lcdwiki-es3c40p.md#databases), for the tags you use here and there. It loads newer data
  first, unless the display has it already. Without internet it sends what OmniSpool has.

## Settings

![Settings](screenshots/settings.png)

- **Tags I use**: a tag type that is off has no page, and its database is neither updated nor sent. If you turn one on
  whose database is missing, OmniSpool asks whether to load it.
- **Appearance**: dark, light or as your system. **Language**: English or German, after a restart.
- **Check for new version** asks GitHub for the latest release. OmniSpool never does that on its own.
- **Spoolman server**: address and login. **Tag passwords**: see [above](#write-protection-and-passwords).
- **Send to the display** saves [databases](#databases), the Spoolman server or tag passwords on an
  [LCDWIKI ES3C40P](hardware/lcdwiki-es3c40p.md), with its microSD card inserted. Server and passwords go over USB only,
  and you confirm them on its screen.

## Tools

![Tools](screenshots/tools.png)

- **Analyse tag** writes nothing and shows:
  - chip, UID and magic tag type, and NTAG and ICODE SLIX2 tags that are no NXP original
  - content, keys and protection in plain text
  - which modes can use the tag, why others cannot, and whether a reset is possible
- **Sector scan** shows keys and access of every MIFARE Classic sector. It asks first, because it writes the
  first block of each sector back unchanged. With unknown keys it takes more than a minute.
- **NTAG details** shows type, protection, NDEF records and memory.
- **Reset tag**: see [below](#reset-tag).
- **Clone tag**: see [below](#clone-tag).
- **NFC-V memory** reads the memory and writes single blocks, only with a
  [reader](hardware/README.md#reader-modules) for ISO 15693.
- **Bambu keys from UID** shows the keys of a Bambu Lab tag from its UID, without reader and tag.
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
- **Loaded [databases](#databases)**: `originals/` in the same user data folder. OmniSpool uses the newer one of these
  and the shipped data; you may delete it.
