<?xml version="1.0" encoding="utf-8"?>
<!DOCTYPE TS>
<TS version="2.1" language="de" sourcelanguage="en">
<context>
    <name>Access</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAccess.cpp" line="9"/>
        <source>The access password needs %1 to %2 bytes (umlauts count twice).</source>
        <translation>Das Zugriffspasswort braucht %1 bis %2 Bytes (Umlaute zählen doppelt).</translation>
    </message>
</context>
<context>
    <name>BambuClone</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="483"/>
        <source>Write Bambu clone (UFUID)</source>
        <translation>Bambu-Klon schreiben (UFUID)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="490"/>
        <source>Write Bambu clone (Gen 4)</source>
        <translation>Bambu-Klon schreiben (Gen 4)</translation>
    </message>
    <message>
        <location filename="../src/core/sectorscan.cpp" line="62"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="423"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTigerTagFlow.cpp" line="123"/>
        <source>Cancelled.</source>
        <translation>Abgebrochen.</translation>
    </message>
    <message>
        <location filename="../src/core/bambuclone.cpp" line="121"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="498"/>
        <source>Write Bambu clone</source>
        <translation>Bambu-Klon schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="518"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="530"/>
        <source>Sealing failed: %1</source>
        <translation>Versiegeln fehlgeschlagen: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="478"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="543"/>
        <source>Writing the clone failed: %1</source>
        <translation>Schreiben des Klons fehlgeschlagen: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="125"/>
        <source>Block 0 saved for tag %1 does not describe a MIFARE Classic tag with a 4-byte UID (SAK %2, ATQA %3); writing it would make the tag unusable.</source>
        <translation>Der zu Tag %1 gespeicherte Block 0 beschreibt kein MIFARE-Classic-Tag mit 4-Byte-UID (SAK %2, ATQA %3); ihn zu schreiben würde das Tag unbrauchbar machen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="134"/>
        <source>The data saved for tag %1 is incomplete or belongs to another UID.</source>
        <extracomment>%1 = UID</extracomment>
        <translation>Die zu Tag %1 gespeicherten Daten sind unvollständig oder gehören zu einer anderen UID.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="139"/>
        <source>Block 0 saved for tag %1 has a wrong check byte (BCC); writing it would make the tag unusable.</source>
        <extracomment>%1 = UID, BCC = check byte of the UID</extracomment>
        <translation>Der zu Tag %1 gespeicherte Block 0 hat ein falsches Prüfbyte (BCC); ihn zu schreiben würde das Tag unbrauchbar machen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="147"/>
        <source>The data saved for tag %1 has invalid access bits in sector %2; written to a tag, they would block that sector for good.</source>
        <extracomment>%1 = UID, %2 = sector number</extracomment>
        <translation>Die zu Tag %1 gespeicherten Daten haben ungültige Zugriffsbits in Sektor %2; auf ein Tag geschrieben, würden sie diesen Sektor dauerhaft sperren.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="531"/>
        <source>Check sealing</source>
        <translation>Versiegelung prüfen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="381"/>
        <source>The %1 cannot write clones yet.</source>
        <extracomment>%1 = reader chip, e.g. PN5180</extracomment>
        <translation>Der %1 kann noch keine Klone schreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="49"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="189"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="640"/>
        <source>This is no Bambu Lab tag or clone.</source>
        <translation>Das ist kein Bambu-Lab-Tag und kein Klon davon.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="219"/>
        <source>The tag holds a stopped clone with the UID %1, which is now completed.</source>
        <extracomment>%1 = UID</extracomment>
        <translation>Auf dem Tag liegt ein abgebrochener Klon mit der UID %1; er wird jetzt fertiggestellt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="384"/>
        <source>Gen 2 tag (CUID)</source>
        <translation>Gen-2-Tag (CUID)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="385"/>
        <source>The AMS can make Gen 2 (CUID) tags unusable. Gen 4, FUID and UFUID tags work.

Write the clone anyway?</source>
        <translation>Das AMS kann Gen-2-Tags (CUID) unbrauchbar machen. Gen-4-, FUID- und UFUID-Tags funktionieren.

Klon trotzdem schreiben?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="391"/>
        <source>FUID tag</source>
        <translation>FUID-Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="392"/>
        <source>A FUID tag takes a UID only once. After this write it keeps UID %1 for good.

Write the clone?</source>
        <translation>Ein FUID-Tag nimmt eine UID nur einmal an. Danach behält es die UID %1 für immer.

Klon schreiben?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="400"/>
        <source>This reader cannot write UFUID tags.</source>
        <translation>Dieser Reader kann UFUID-Tags nicht beschreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="401"/>
        <source>After writing, the tag is sealed: its content and UID can then never be changed again. The AMS ignores unsealed tags.

Write and seal?</source>
        <translation>Nach dem Schreiben wird das Tag versiegelt: Inhalt und UID lassen sich dann nie wieder ändern. Das AMS ignoriert unversiegelte Tags.

Schreiben und versiegeln?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="404"/>
        <source>UFUID tag</source>
        <translation>UFUID-Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="545"/>
        <source>Verify Bambu clone</source>
        <translation>Bambu-Klon prüfen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="555"/>
        <source>The clone is written, but could not be checked: %1</source>
        <extracomment>%1 = reason</extracomment>
        <translation>Der Klon ist geschrieben, ließ sich aber nicht prüfen: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="561"/>
        <source>The clone was not written correctly.</source>
        <translation>Der Klon wurde nicht richtig geschrieben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="563"/>
        <source>Seal UFUID tag</source>
        <translation>UFUID-Tag versiegeln</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="566"/>
        <source>Bambu clone written and checked.</source>
        <translation>Bambu-Klon geschrieben und geprüft.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="575"/>
        <source>No or another tag is on the reader; the clone may not be sealed.</source>
        <translation>Kein oder ein anderes Tag liegt auf dem Reader; der Klon ist vielleicht nicht versiegelt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="579"/>
        <source>The tag may not be sealed.</source>
        <translation>Das Tag ist vielleicht nicht versiegelt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="581"/>
        <source>Bambu clone written, checked and sealed.</source>
        <translation>Bambu-Klon geschrieben, geprüft und versiegelt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="613"/>
        <source>This reader cannot check for AMS safety.</source>
        <translation>Dieser Reader kann die AMS-Sicherheit nicht prüfen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="642"/>
        <source>AMS check without result.</source>
        <translation>AMS-Prüfung ohne Ergebnis.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="647"/>
        <source>Do not put this tag into the AMS: it overwrites such tags and makes them unusable.</source>
        <translation>Dieses Tag nicht ins AMS legen: Es überschreibt solche Tags und macht sie unbrauchbar.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="655"/>
        <source>The AMS cannot overwrite this tag.</source>
        <translation>Das AMS kann dieses Tag nicht überschreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="179"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="627"/>
        <source>Check AMS safety</source>
        <translation>AMS-Sicherheit prüfen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="649"/>
        <source>Warning: %1</source>
        <translation>Warnung: %1</translation>
    </message>
</context>
<context>
    <name>BambuRead</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="36"/>
        <source>Read Bambu tag</source>
        <translation>Bambu-Tag lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="38"/>
        <source>Reading the Bambu tag ... (place it on the reader)</source>
        <translation>Lese das Bambu-Tag ... (auf den Reader legen)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="60"/>
        <source>Unexpected Bambu response (block data).</source>
        <translation>Unerwartete Bambu-Antwort (Blockdaten).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambu.cpp" line="227"/>
        <source>This tag is already saved.</source>
        <translation>Dieses Tag ist schon gespeichert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambu.cpp" line="229"/>
        <source>Warning: the tag differs from the saved data of tag %1; the saved file is kept.</source>
        <translation>Warnung: Das Tag weicht von den gespeicherten Daten zu Tag %1 ab; die gespeicherte Datei bleibt unverändert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambu.cpp" line="232"/>
        <source>The stored file for tag %1 cannot be read or belongs to another tag. It stays; the tag was not saved.</source>
        <translation>Die gespeicherte Datei zu Tag %1 ist nicht lesbar oder gehört zu einem anderen Tag. Sie bleibt; das Tag wurde nicht gespeichert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambu.cpp" line="240"/>
        <source>The tag could not be saved in %1.</source>
        <translation>Das Tag konnte nicht in %1 gespeichert werden.</translation>
    </message>
    <message>
        <location filename="../src/core/bamburead.cpp" line="77"/>
        <source>Tag saved: %1</source>
        <translation>Tag gespeichert: %1</translation>
    </message>
</context>
<context>
    <name>BambuTab</name>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="77"/>
        <source>Material</source>
        <translation>Material</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="78"/>
        <source>Type</source>
        <translation>Sorte</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="83"/>
        <source>Color</source>
        <translation>Farbe</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="88"/>
        <source>Write clone</source>
        <translation>Klon schreiben</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="90"/>
        <source>Onto a magic tag: an original cannot be changed.</source>
        <translation>Auf ein Magic-Tag: Ein Original lässt sich nicht ändern.</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="91"/>
        <source>Read tag</source>
        <translation>Tag lesen</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="93"/>
        <source>Check AMS safety</source>
        <translation>AMS-Sicherheit prüfen</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="123"/>
        <source>Select material, type and color first.</source>
        <translation>Erst Material, Sorte und Farbe auswählen.</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="242"/>
        <source>Nozzle</source>
        <translation>Düse</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="243"/>
        <source>Drying</source>
        <translation>Trocknen</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="244"/>
        <source>Weight</source>
        <translation>Gewicht</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="245"/>
        <source>Diameter</source>
        <translation>Durchmesser</translation>
    </message>
    <message>
        <location filename="../src/core/bambudumpstore.cpp" line="336"/>
        <source>No dump available for this material and filament/color.</source>
        <translation>Für dieses Material und diese Sorte/Farbe gibt es keinen Dump.</translation>
    </message>
    <message>
        <location filename="../src/core/bambudumpstore.cpp" line="355"/>
        <source>Bambu dump could not be loaded: %1</source>
        <translation>Bambu-Dump konnte nicht geladen werden: %1</translation>
    </message>
    <message>
        <location filename="../src/core/bambudumpstore.cpp" line="357"/>
        <source>Randomly chosen dump: UID %1 (%2 / %3, %4 of %5)</source>
        <translation>Zufällig gewählter Dump: UID %1 (%2 / %3, %4 von %5)</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="95"/>
        <source>Checks whether the AMS could make the clone unusable.</source>
        <translation>Prüft, ob das AMS den Klon unbrauchbar machen könnte.</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="128"/>
        <source>AMS check</source>
        <translation>AMS-Prüfung</translation>
    </message>
</context>
<context>
    <name>Cli</name>
    <message>
        <location filename="../src/cli/cli.cpp" line="340"/>
        <source>Answer y for yes: </source>
        <translation>Mit j bestätigen: </translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="344"/>
        <source>y</source>
        <translation>j</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="785"/>
        <source>Command-line interface of OmniSpool. Commands:</source>
        <translation>Kommandozeile von OmniSpool. Befehle:</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="787"/>
        <source>Show this help.</source>
        <translation>Diese Hilfe zeigen.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="791"/>
        <source>name</source>
        <translation>Name</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="792"/>
        <source>Print the result as one JSON object.</source>
        <translation>Ergebnis als ein JSON-Objekt ausgeben.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="795"/>
        <location filename="../src/cli/cli.cpp" line="797"/>
        <source>ms</source>
        <translation>ms</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="799"/>
        <source>hex</source>
        <translation>hex</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="800"/>
        <source>Do not save the dump (bambu read).</source>
        <translation>Dump nicht speichern (bambu read).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="801"/>
        <source>Answer yes to this question (ID, repeatable).</source>
        <translation>Diese Frage mit Ja beantworten (ID, mehrfach möglich).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="802"/>
        <source>id</source>
        <translation>id</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="807"/>
        <source>Read the Spoolman password from stdin.</source>
        <translation>Spoolman-Passwort von stdin lesen.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="808"/>
        <source>Include archived spools.</source>
        <translation>Archivierte Spulen einschließen.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="809"/>
        <source>Create a random password (passwords add).</source>
        <translation>Zufälliges Passwort erzeugen (passwords add).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="811"/>
        <source>Read the export password from stdin (passwords export/import).</source>
        <translation>Export-Passwort von stdin lesen (passwords export/import).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="813"/>
        <source>A file the display device can import (passwords export).</source>
        <translation>Eine Datei, die das Display-Gerät importieren kann (passwords export).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="814"/>
        <source>Every saved password (passwords send).</source>
        <translation>Jedes gespeicherte Passwort (passwords send).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="817"/>
        <source>The firmware of the latest release on GitHub; the reader loads it over Wi-Fi (firmware check/flash).</source>
        <translation>Die Firmware des neuesten Releases auf GitHub; der Reader lädt sie über WLAN (firmware check/flash).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="820"/>
        <source>Read the Wi-Fi password from stdin; without: an open network (wifi join).</source>
        <translation>WLAN-Passwort von stdin lesen; ohne: offenes Netz (wifi join).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="822"/>
        <source>Read the access password of a reader in the network from the first line of stdin; for wifi protect the new one.</source>
        <translation>Zugriffspasswort eines Readers im Netz aus der ersten Zeile von stdin lesen; bei wifi protect das neue.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="829"/>
        <source>Filament type (OpenSpool &quot;type&quot;).</source>
        <translation>Filamenttyp (OpenSpool „type“).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="832"/>
        <source>Lowest nozzle temperature in °C.</source>
        <translation>Niedrigste Düsentemperatur in °C.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="833"/>
        <source>Highest nozzle temperature in °C.</source>
        <translation>Höchste Düsentemperatur in °C.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="834"/>
        <source>Color name.</source>
        <translation>Farbname.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="835"/>
        <source>SpoolmanDB material (openspool write) or Bambu material (bambu clone).</source>
        <translation>SpoolmanDB-Material (openspool write) oder Bambu-Material (bambu clone).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="836"/>
        <source>Weight in g.</source>
        <translation>Gewicht in g.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="837"/>
        <source>Diameter in mm.</source>
        <translation>Durchmesser in mm.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="838"/>
        <source>Note.</source>
        <translation>Notiz.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="839"/>
        <source>keep (default), none, password or lock.</source>
        <translation>keep (Voreinstellung), none, password oder lock.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="840"/>
        <source>Name of a saved password.</source>
        <translation>Name eines gespeicherten Passworts.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="842"/>
        <source>UID of the Bambu dump to clone.</source>
        <translation>UID des zu klonenden Bambu-Dumps.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="843"/>
        <source>Spoolman server; default: as saved by the app.</source>
        <translation>Spoolman-Server; Standard: wie in der App gespeichert.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="844"/>
        <source>Spoolman user name; default: as saved by the app.</source>
        <translation>Spoolman-Benutzername; Standard: wie in der App gespeichert.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="845"/>
        <source>Spoolman spool ID.</source>
        <translation>Spoolman-Spulen-ID.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="847"/>
        <source>Firmware file instead of the shipped one.</source>
        <translation>Firmware-Datei statt der mitgelieferten.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="848"/>
        <source>Address of a firmware file (.bin); the reader loads it over Wi-Fi (firmware check/flash).</source>
        <translation>Adresse einer Firmware-Datei (.bin); der Reader lädt sie über WLAN (firmware check/flash).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="849"/>
        <source>Name of the Wi-Fi network (wifi join).</source>
        <translation>Name des WLANs (wifi join).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="850"/>
        <source>UID in hex: read only this tag as the source (tag clone).</source>
        <translation>UID in Hex: nur dieses Tag als Quelle lesen (tag clone).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="851"/>
        <source>Block number (type5 write).</source>
        <translation>Blocknummer (type5 write).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="852"/>
        <source>New bytes of the block in hex (type5 write).</source>
        <translation>Neue Bytes des Blocks in Hex (type5 write).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="858"/>
        <source>value</source>
        <translation>Wert</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="860"/>
        <source>One of the commands above.</source>
        <translation>Einer der Befehle oben.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="861"/>
        <source>Name, file or JSON command, if the command takes one.</source>
        <translation>Name, Datei oder JSON-Befehl, falls der Befehl eines braucht.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="915"/>
        <source>Give either --%1 or --%2.</source>
        <translation>Entweder --%1 oder --%2 angeben.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="931"/>
        <source>Unknown question ID: %1</source>
        <translation>Unbekannte Frage-ID: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="954"/>
        <source>Invalid timeout: %1</source>
        <translation>Ungültige Wartezeit: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1944"/>
        <source>The %1 data is missing. Load it with &quot;database update %2&quot;.</source>
        <extracomment>%1 = tag type, %2 = name of its database</extracomment>
        <translation>Die Daten für %1 fehlen. Lade sie mit „database update %2“.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2097"/>
        <source>%1: as of %2</source>
        <extracomment>%1 = name, %2 = date</extracomment>
        <translation>%1: Stand %2</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2116"/>
        <source>Unknown database %1; available: %2.</source>
        <extracomment>%2 = names, e.g. tigertag, all</extracomment>
        <translation>Unbekannte Datenbank: %1. Möglich: %2.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2157"/>
        <source>Loading %1 ...</source>
        <translation>Lade %1 ...</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2205"/>
        <source>The display is up to date.</source>
        <extracomment>%1 = tag types, e.g. OpenSpool, Bambu Lab</extracomment>
        <translation>Das Display ist aktuell.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2205"/>
        <source>Sent: %1</source>
        <translation>Gesendet: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2914"/>
        <source>Unknown board: %1. Possible: %2</source>
        <extracomment>%2 = board IDs, e.g. esp8266_d1mini</extracomment>
        <translation>Unbekanntes Board: %1. Möglich: %2</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="3233"/>
        <source>JSON command</source>
        <translation>JSON-Befehl</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="891"/>
        <source>No command given; see --help.</source>
        <translation>Kein Befehl angegeben; siehe --help.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="815"/>
        <source>New spool: empty main and aux first (openprinttag write).</source>
        <translation>Neue Spule: main und aux vorher leeren (openprinttag write).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="894"/>
        <source>Unknown command: %1</source>
        <translation>Unbekannter Befehl: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="919"/>
        <source>Unexpected argument: %1</source>
        <translation>Unerwartetes Argument: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="997"/>
        <source>Error: %1</source>
        <translation>Fehler: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1014"/>
        <location filename="../src/cli/cli.cpp" line="2989"/>
        <source>This command needs --port; &quot;ports&quot; lists the serial ports.</source>
        <translation>Dieser Befehl braucht --port; „ports“ listet die seriellen Ports.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1034"/>
        <source>Reader setting</source>
        <translation>Reader-Einstellung</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1203"/>
        <source>OmniSpool %1, command-line interface level %2, reader protocol %3</source>
        <translation>OmniSpool %1, Kommandozeilen-Stufe %2, Reader-Protokoll %3</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1247"/>
        <source>No serial ports found.</source>
        <translation>Keine seriellen Ports gefunden.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1256"/>
        <source>Reader %1, firmware v%2, protocol %3, %4</source>
        <translation>Reader %1, Firmware v%2, Protokoll %3, %4</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1273"/>
        <location filename="../src/cli/cli.cpp" line="1365"/>
        <source>Tag info</source>
        <translation>Tag-Info</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReaderInfo.cpp" line="57"/>
        <source>The reader chip %1 has no NFC-V support (ISO 15693) in this firmware.</source>
        <translation>Der Reader-Chip %1 kann mit dieser Firmware kein NFC-V (ISO 15693).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1404"/>
        <source>type5 write needs --block and --hex.</source>
        <translation>type5 write braucht --block und --hex.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1409"/>
        <source>Invalid block: %1</source>
        <translation>Ungültiger Block: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1413"/>
        <source>--hex expects hex digits, two per byte: %1</source>
        <translation>--hex erwartet Hex-Ziffern, zwei je Byte: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1521"/>
        <source>Not confirmed: %1. Confirm with --confirm %1.</source>
        <translation>Nicht bestätigt: %1. Mit --confirm %1 bestätigen.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1529"/>
        <source>Hint: &quot;tag reset&quot; shows what is on the tag and resets it where possible.</source>
        <translation>Hinweis: „tag reset“ zeigt, was auf dem Tag ist, und setzt es zurück, wo es geht.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1533"/>
        <source>Hint: &quot;tag reset&quot; shows what is on tag %1 and resets it where possible.</source>
        <translation>Hinweis: „tag reset“ zeigt, was auf Tag %1 steht, und setzt es zurück, wo möglich.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1535"/>
        <source>Hint: &quot;tag analyse&quot; shows what is on the tag.</source>
        <translation>Hinweis: „tag analyse“ zeigt, was auf dem Tag steht.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1747"/>
        <source>Cannot read %1: %2</source>
        <translation>%1 lässt sich nicht lesen: %2</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1756"/>
        <source>--data is not a JSON object.</source>
        <translation>--data ist kein JSON-Objekt.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1573"/>
        <source>--password-stdin expects 12 hex digits (PWD and PACK), or 8 with PACK 0000.</source>
        <translation>--password-stdin erwartet 12 Hex-Ziffern (PWD und PACK) oder 8 mit PACK 0000.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1610"/>
        <source>--protect must be keep, none, password or lock.</source>
        <translation>--protect muss keep, none, password oder lock sein.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1787"/>
        <location filename="../src/cli/cli.cpp" line="1807"/>
        <source>--data: %1 must be an object.</source>
        <extracomment>%1 = key</extracomment>
        <translation>--data: %1 muss ein Objekt sein.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1796"/>
        <source>--data: unknown region %1 (expected main or aux).</source>
        <extracomment>%1 = key.region</extracomment>
        <translation>--data: unbekannter Bereich %1 (erwartet: main oder aux).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1806"/>
        <source>--data: %1 must be a list of field names.</source>
        <extracomment>%1 = key.region</extracomment>
        <translation>--data: %1 muss eine Liste von Feldnamen sein.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1834"/>
        <source>openprinttag write needs --data.</source>
        <translation>openprinttag write braucht --data.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1775"/>
        <source>--data: unknown key %1 (expected data, unknown_fields, remove).</source>
        <extracomment>%1 = key</extracomment>
        <translation>--data: unbekannter Schlüssel %1 (erwartet: data, unknown_fields, remove).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2252"/>
        <source>Now swap the tags: take the source away and place the target (waiting up to %1 s) ...</source>
        <translation>Jetzt die Tags wechseln: Quelle wegnehmen und Ziel auflegen (wartet bis zu %1 s) ...</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2267"/>
        <source>Wait for the target</source>
        <translation>Auf das Ziel warten</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2298"/>
        <source>No target tag was placed; nothing written.</source>
        <translation>Es wurde kein Ziel-Tag aufgelegt; nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2299"/>
        <source>The source tag is still on the reader; nothing written.</source>
        <translation>Das Quell-Tag liegt noch auf dem Reader; nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2329"/>
        <source>Reading the source tag ...</source>
        <translation>Lese das Quell-Tag ...</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2443"/>
        <source>Spoolman password</source>
        <translation>Spoolman-Passwort</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2447"/>
        <source>Use --spoolman-password-stdin.</source>
        <translation>Mit --spoolman-password-stdin angeben.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2139"/>
        <location filename="../src/cli/cli.cpp" line="2461"/>
        <location filename="../src/cli/cli.cpp" line="2613"/>
        <source>No answer within the time limit.</source>
        <translation>Keine Antwort innerhalb der Zeitgrenze.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2683"/>
        <source>The address has firmware v%1.</source>
        <translation>Unter der Adresse liegt Firmware v%1.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2684"/>
        <source>There is firmware at the address. It tells no version.</source>
        <translation>Unter der Adresse liegt eine Firmware ohne Versionsangabe.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2855"/>
        <source>--url needs an address.</source>
        <translation>--url braucht eine Adresse.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2921"/>
        <source>Several boards fit (%1); give --board.</source>
        <translation>Mehrere Boards passen (%1); bitte --board angeben.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2922"/>
        <source>The reader does not report its microcontroller; give --board.</source>
        <translation>Der Reader meldet seinen Mikrocontroller nicht; bitte --board angeben.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2933"/>
        <source>firmware flash needs --board, or --port of a reader that reports its microcontroller.</source>
        <translation>firmware flash braucht --board oder --port eines Readers, der seinen Mikrocontroller meldet.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="3058"/>
        <source>Expected on stdin: 12 hex digits (PWD and PACK), or 8 with PACK 0000; or use --generate.</source>
        <translation>Auf stdin erwartet: 12 Hex-Ziffern (PWD und PACK) oder 8 mit PACK 0000; oder --generate verwenden.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1579"/>
        <location filename="../src/cli/cli.cpp" line="3088"/>
        <location filename="../src/cli/cli.cpp" line="3194"/>
        <source>Unknown password: %1</source>
        <translation>Unbekanntes Passwort: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="794"/>
        <source>Milliseconds to wait for each reader reply, besides the wait for a tag (default 120000).</source>
        <translation>Wartezeit in Millisekunden auf jede Antwort des Readers, zusätzlich zum Warten auf ein Tag (Standard 120000).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="796"/>
        <source>Milliseconds to wait for a tag, 100 to 60000 (default 10000).</source>
        <translation>Wartezeit in Millisekunden auf ein Tag, 100 bis 60000 (Standard 10000).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="798"/>
        <source>UID in hex: only this tag, any other one is refused.</source>
        <translation>UID in Hex: nur dieses Tag, jedes andere wird abgelehnt.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="804"/>
        <source>Read a password from stdin (12 hex: PWD and PACK, or 8 with PACK 0000).</source>
        <translation>Ein Passwort von stdin lesen (12 Hex-Ziffern: PWD und PACK, oder 8 mit PACK 0000).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="831"/>
        <source>Color code, 6 hex digits.</source>
        <translation>Farbcode, 6 Hex-Ziffern.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="846"/>
        <source>Board ID, e.g. esp8266_d1mini; default: as the reader reports.</source>
        <translation>Board-ID, z. B. esp8266_d1mini; Standard: wie vom Reader gemeldet.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="853"/>
        <source>Reader chip, bus and pins before the command, e.g. mfrc522,i2c,addr=40.</source>
        <translation>Reader-Chip, Bus und Pins vor dem Befehl, z. B. mfrc522,i2c,addr=40.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="902"/>
        <source>%1 does not use --%2.</source>
        <extracomment>%1 = command, %2 = option</extracomment>
        <translation>%1 verwendet --%2 nicht.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="923"/>
        <source>%1 needs %2.</source>
        <extracomment>%1 = command, %2 = argument, e.g. &lt;file&gt;</extracomment>
        <translation>%1 braucht %2.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="959"/>
        <source>Invalid wait time (100 to 60000 ms): %1</source>
        <translation>Ungültige Wartezeit (100 bis 60000 ms): %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1033"/>
        <source>This board takes no reader setting (8-bit AVR).</source>
        <translation>Dieses Board nimmt keine Reader-Einstellung an (8-Bit-AVR).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1506"/>
        <source>bambu keys needs --uid.</source>
        <translation>bambu keys braucht --uid.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1627"/>
        <location filename="../src/cli/cli.cpp" line="1837"/>
        <source>--data - and --password-stdin cannot both read stdin.</source>
        <translation>--data - und --password-stdin können nicht beide von stdin lesen.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1590"/>
        <source>--protect password needs --password or --password-stdin.</source>
        <translation>--protect password braucht --password oder --password-stdin.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1645"/>
        <location filename="../src/cli/cli.cpp" line="1891"/>
        <source>Warning: %1</source>
        <translation>Warnung: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2229"/>
        <source>Analysing tag before the reset ...</source>
        <translation>Analysiere das Tag vor dem Zurücksetzen ...</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2371"/>
        <source>Unknown dump: %1</source>
        <translation>Unbekannter Dump: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2381"/>
        <source>bambu clone needs --dump, or --material and --variant.</source>
        <translation>bambu clone braucht --dump oder --material und --variant.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="936"/>
        <location filename="../src/cli/cli.cpp" line="2309"/>
        <location filename="../src/cli/cli.cpp" line="2368"/>
        <source>Invalid UID: %1</source>
        <translation>Ungültige UID: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="789"/>
        <source>Serial port of the reader, e.g. /dev/ttyUSB0 or COM3; wifi, wifi:NAME or wifi:ADDRESS for a reader in the network.</source>
        <translation>Serieller Port des Readers, z. B. /dev/ttyUSB0 oder COM3; wifi, wifi:NAME oder wifi:ADRESSE für einen Reader im Netz.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="828"/>
        <source>OpenSpool, OpenPrintTag or TigerTag data as JSON file, - for stdin.</source>
        <translation>OpenSpool-, OpenPrintTag- oder TigerTag-Daten als JSON-Datei, - für stdin.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="830"/>
        <source>Brand; for tigertag products as listed by tigertag lists.</source>
        <translation>Marke; bei tigertag products wie von tigertag lists aufgelistet.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="841"/>
        <source>Bambu type and color as in the app, e.g. &quot;PLA Basic / Black&quot;.</source>
        <translation>Bambu-Sorte und Farbe wie in der App, z. B. &quot;PLA Basic / Black&quot;.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="964"/>
        <source>Access password of the reader</source>
        <translation>Zugriffspasswort des Readers</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1042"/>
        <source>No reader chip answers with this setting.</source>
        <translation>Mit dieser Einstellung antwortet kein Reader-Chip.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1056"/>
        <location filename="../src/cli/cli.cpp" line="2776"/>
        <source>No reader found in the network.</source>
        <translation>Kein Reader im Netz gefunden.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1060"/>
        <source>Several readers are in the network; give one as --port: %1</source>
        <extracomment>%1 = ports, e.g. wifi:omnispool-1a2b3c</extracomment>
        <translation>Mehrere Reader sind im Netz; einen davon mit --port angeben: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1077"/>
        <source>The access password of %1 is wrong.</source>
        <translation>Das Zugriffspasswort von %1 ist falsch.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1078"/>
        <source>%1 needs its access password; give it with --reader-password-stdin.</source>
        <translation>%1 braucht sein Zugriffspasswort; mit --reader-password-stdin angeben.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1119"/>
        <source>Repeat the password</source>
        <translation>Passwort wiederholen</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1299"/>
        <source>Analysing tag ...</source>
        <translation>Analysiere das Tag ...</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1520"/>
        <source>Question ID &quot;%1&quot; is missing in questionIds().</source>
        <translation>Die Frage-ID „%1“ fehlt in questionIds().</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1570"/>
        <location filename="../src/cli/cli.cpp" line="3055"/>
        <source>Tag password (12 or 8 hex digits)</source>
        <translation>Passwort des Tags (12 oder 8 Hex-Ziffern)</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1951"/>
        <source>tigertag write needs --data.</source>
        <translation>tigertag write braucht --data.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2004"/>
        <source>tigertag products needs --brand.</source>
        <translation>tigertag products braucht --brand.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2013"/>
        <source>Unknown brand %1.</source>
        <translation>Unbekannte Marke %1.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2028"/>
        <source>No products.</source>
        <translation>Keine Produkte.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2094"/>
        <source>%1: %2 products, as of %3</source>
        <extracomment>%1 = name, %2 = number of products, %3 = date</extracomment>
        <translation>%1: %2 Produkte, Stand %3</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2316"/>
        <source>Clone tag</source>
        <translation>Tag klonen</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2422"/>
        <source>Read tag UID</source>
        <translation>Tag-UID lesen</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="919"/>
        <location filename="../src/ui/spoolmantab.cpp" line="1077"/>
        <location filename="../src/cli/cli.cpp" line="2432"/>
        <source>Tag UID read: %1</source>
        <translation>Tag-UID gelesen: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2479"/>
        <source>%1 needs --spool.</source>
        <translation>%1 braucht --spool.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2486"/>
        <source>Invalid spool ID: %1</source>
        <translation>Ungültige Spulen-ID: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2529"/>
        <source>No spools.</source>
        <translation>Keine Spulen.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2554"/>
        <location filename="../src/cli/cli.cpp" line="2582"/>
        <source>No spool with ID %1.</source>
        <translation>Keine Spule mit der ID %1.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2693"/>
        <source>The reader runs v%1, this program ships v%2: no update needed.</source>
        <translation>Der Reader hat v%1, dieses Programm liefert v%2 mit: kein Update nötig.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2706"/>
        <location filename="../src/cli/cli.cpp" line="2788"/>
        <source>This works only over USB.</source>
        <translation>Das geht nur über USB.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2725"/>
        <source>The reader is busy.</source>
        <translation>Der Reader ist beschäftigt.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2746"/>
        <source>The reader has no Wi-Fi network.</source>
        <translation>Der Reader hat kein WLAN.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2747"/>
        <source>Wi-Fi network of the reader: %1</source>
        <translation>WLAN des Readers: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2750"/>
        <source>In the network it is %1 (%2).</source>
        <extracomment>%1 = name, %2 = address</extracomment>
        <translation>Im Netz heißt er %1 (%2).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2752"/>
        <source>Programs in the network need its access password.</source>
        <translation>Programme im Netz brauchen sein Zugriffspasswort.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2784"/>
        <source>wifi protect needs --reader-password-stdin.</source>
        <translation>wifi protect braucht --reader-password-stdin.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2802"/>
        <source>Programs in the network need the access password now.</source>
        <translation>Programme im Netz brauchen jetzt das Zugriffspasswort.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2814"/>
        <source>Every program in the network can use the reader now.</source>
        <translation>Jedes Programm im Netz kann den Reader jetzt benutzen.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2822"/>
        <source>wifi join needs --ssid.</source>
        <translation>wifi join braucht --ssid.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2823"/>
        <source>Wi-Fi password</source>
        <translation>WLAN-Passwort</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2835"/>
        <source>Joined %1 as %2. The reader keeps the network and its password.</source>
        <extracomment>%1 = network, %2 = address</extracomment>
        <translation>Mit %1 verbunden, Adresse %2. Der Reader behält das Netz und sein Passwort.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2846"/>
        <source>The reader has no Wi-Fi network any more.</source>
        <translation>Der Reader hat kein WLAN mehr.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2951"/>
        <source>OmniSpool cannot flash the %1.</source>
        <translation>OmniSpool kann den %1 nicht flashen.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2956"/>
        <location filename="../src/cli/cli.cpp" line="3156"/>
        <source>Cannot read %1</source>
        <translation>%1 kann nicht gelesen werden</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="3043"/>
        <source>No saved passwords.</source>
        <translation>Keine gespeicherten Passwörter.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="3065"/>
        <source>No system password store available; the password cannot be saved.</source>
        <translation>Kein System-Passwortspeicher verfügbar; das Passwort kann nicht gespeichert werden.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="3079"/>
        <source>Password &quot;%1&quot; saved in the system password store.</source>
        <translation>Passwort „%1“ im Passwortspeicher des Systems gespeichert.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="3107"/>
        <source>Password &quot;%1&quot; deleted.</source>
        <translation>Passwort „%1“ gelöscht.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="3118"/>
        <source>%1 already exists.</source>
        <translation>%1 gibt es schon.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="3121"/>
        <source>passwords export needs --passphrase-stdin.</source>
        <translation>passwords export braucht --passphrase-stdin.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="3129"/>
        <location filename="../src/cli/cli.cpp" line="3160"/>
        <source>Export password</source>
        <translation>Export-Passwort</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="3159"/>
        <source>passwords import needs --passphrase-stdin.</source>
        <translation>passwords import braucht --passphrase-stdin.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="3187"/>
        <source>passwords send needs --password or --all.</source>
        <translation>passwords send braucht --password oder --all.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="3221"/>
        <source>The password store did not answer.</source>
        <translation>Der Passwortspeicher hat nicht geantwortet.</translation>
    </message>
    <message>
        <location filename="../src/core/rawcommand.cpp" line="18"/>
        <source>Not a JSON object: %1</source>
        <translation>Kein JSON-Objekt: %1</translation>
    </message>
    <message>
        <location filename="../src/core/rawcommand.cpp" line="24"/>
        <source>Raw command</source>
        <translation>Rohbefehl</translation>
    </message>
    <message>
        <location filename="../src/core/rawcommand.cpp" line="25"/>
        <source>Send %1 to the reader as it is? Raw commands skip every check of OmniSpool and can change or lock tags.</source>
        <translation>%1 unverändert an den Reader senden? Rohbefehle umgehen jede Prüfung von OmniSpool und können Tags ändern oder sperren.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2691"/>
        <source>The reader does not report its firmware version; this program ships v%1.</source>
        <translation>Der Reader meldet seine Firmware-Version nicht; dieses Programm liefert v%1 mit.</translation>
    </message>
</context>
<context>
    <name>CommandSequence</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSequence.cpp" line="233"/>
        <source>Tag %1 is on the reader instead of tag %2; nothing written.</source>
        <extracomment>%1 = UID on the reader, %2 = expected UID</extracomment>
        <translation>Auf dem Reader liegt Tag %1 statt Tag %2; nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSequence.cpp" line="234"/>
        <source>Tag %1 is on the reader instead of tag %2; stopped.</source>
        <translation>Auf dem Reader liegt Tag %1 statt Tag %2; abgebrochen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSequence.cpp" line="272"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSequence.cpp" line="282"/>
        <source>The tag gave an unexpected answer.</source>
        <translation>Das Tag hat unerwartet geantwortet.</translation>
    </message>
</context>
<context>
    <name>Database</name>
    <message>
        <location filename="../src/core/databaseupdate.cpp" line="163"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscDatabase.cpp" line="65"/>
        <source>The data could not be saved.</source>
        <translation>Die Daten konnten nicht gespeichert werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscDatabase.cpp" line="67"/>
        <source>The data on the internet is incomplete. Try again later.</source>
        <translation>Die Daten im Internet sind unvollständig. Später erneut versuchen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscDatabase.cpp" line="81"/>
        <source>too many downloads, try again later</source>
        <translation>zu viele Downloads, später noch einmal versuchen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscDatabase.cpp" line="107"/>
        <source>about %1 s left</source>
        <translation>noch etwa %1 s</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscDatabase.cpp" line="108"/>
        <source>about %1 min left</source>
        <translation>noch etwa %1 min</translation>
    </message>
</context>
<context>
    <name>DatabaseRow</name>
    <message>
        <location filename="../src/ui/databaserow.cpp" line="13"/>
        <source>Without its database there are no filaments to choose from.</source>
        <translation>Ohne die Datenbank gibt es keine Filamente zur Auswahl.</translation>
    </message>
    <message>
        <location filename="../src/ui/databaserow.cpp" line="15"/>
        <source>Load database</source>
        <translation>Datenbank laden</translation>
    </message>
</context>
<context>
    <name>DatabaseSender</name>
    <message>
        <location filename="../src/core/databasesender.cpp" line="66"/>
        <source>Connect a display with current firmware first.</source>
        <translation>Zuerst ein Display mit aktueller Firmware verbinden.</translation>
    </message>
    <message>
        <location filename="../src/core/databasesender.cpp" line="88"/>
        <location filename="../src/core/databasesender.cpp" line="134"/>
        <source>Send databases</source>
        <translation>Datenbanken senden</translation>
    </message>
    <message>
        <location filename="../src/core/databasesender.cpp" line="149"/>
        <source>Sending</source>
        <translation>Sende</translation>
    </message>
    <message>
        <location filename="../src/core/databasesender.cpp" line="153"/>
        <source>The data on this computer could not be read.</source>
        <translation>Die Daten auf diesem Computer konnten nicht gelesen werden.</translation>
    </message>
    <message>
        <location filename="../src/core/databasesender.cpp" line="279"/>
        <source>The display has no usable microSD card.</source>
        <translation>Das Display hat keine nutzbare microSD-Karte.</translation>
    </message>
    <message>
        <location filename="../src/core/databasesender.cpp" line="281"/>
        <source>The microSD card of the display is full or cannot be written.</source>
        <translation>Die microSD-Karte des Displays ist voll oder nicht beschreibbar.</translation>
    </message>
    <message>
        <location filename="../src/core/databasesender.cpp" line="283"/>
        <source>The data arrived damaged. Try again.</source>
        <translation>Die Daten kamen beschädigt an. Erneut versuchen.</translation>
    </message>
</context>
<context>
    <name>DatabaseTransfer</name>
    <message>
        <location filename="../src/core/databasetransfer.cpp" line="18"/>
        <source>Preparing ...</source>
        <translation>Vorbereiten ...</translation>
    </message>
    <message>
        <location filename="../src/core/databasetransfer.cpp" line="22"/>
        <source>%1 of %2 MB</source>
        <extracomment>%1 = moved, %2 = all, in megabytes</extracomment>
        <translation>%1 von %2 MB</translation>
    </message>
    <message>
        <location filename="../src/core/databasetransfer.cpp" line="69"/>
        <source>Cancelled.</source>
        <translation>Abgebrochen.</translation>
    </message>
</context>
<context>
    <name>DatabaseUpdate</name>
    <message>
        <location filename="../src/core/databaseupdate.cpp" line="115"/>
        <source>Another OmniSpool program is loading or sending databases. Try again later.</source>
        <translation>Ein anderes OmniSpool-Programm lädt oder sendet gerade Datenbanken. Später erneut versuchen.</translation>
    </message>
    <message>
        <location filename="../src/core/databaseupdate.cpp" line="159"/>
        <source>Loading %1</source>
        <extracomment>%1 = tag type</extracomment>
        <translation>Lade %1</translation>
    </message>
    <message>
        <location filename="../src/core/databaseupdate.cpp" line="189"/>
        <source>%1 data updated, as of %2.</source>
        <extracomment>%1 = tag type, %2 = date</extracomment>
        <translation>Daten für %1 aktualisiert, Stand %2.</translation>
    </message>
    <message>
        <location filename="../src/core/databaseupdate.cpp" line="189"/>
        <source>The %1 data is up to date, as of %2.</source>
        <translation>Die Daten für %1 sind aktuell, Stand %2.</translation>
    </message>
</context>
<context>
    <name>DiagnosticsTab</name>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="52"/>
        <source>Tools</source>
        <translation>Werkzeuge</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="217"/>
        <source>Raw console</source>
        <translation>Rohkonsole</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="181"/>
        <source>Analyse tag</source>
        <translation>Tag analysieren</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="183"/>
        <source>Reads the tag with the known keys: content, keys, access bits in plain text and whether it can be reset. Never writes.</source>
        <translation>Liest das Tag mit den bekannten Schlüsseln: Inhalt, Schlüssel, Zugriffsbits im Klartext und ob es sich zurücksetzen lässt. Schreibt nie.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="189"/>
        <source>NTAG details</source>
        <translation>NTAG-Details</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="123"/>
        <source>Read NFC-V memory</source>
        <translation>NFC-V-Speicher lesen</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="191"/>
        <source>Type, protection, lock bits and memory of an NTAG213/215/216.</source>
        <translation>Typ, Schutz, Sperrbits und Speicher eines NTAG213/215/216.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="194"/>
        <source>Reset tag</source>
        <translation>Tag zurücksetzen</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="195"/>
        <source>Deletes data, keys and passwords. The UID stays.</source>
        <translation>Löscht Daten, Schlüssel und Passwörter. Die UID bleibt.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="198"/>
        <source>Reset</source>
        <translation>Zurücksetzen</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="207"/>
        <source>Bambu keys from UID</source>
        <translation>Bambu-Schlüssel aus UID</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="210"/>
        <source>UID, e.g. 4DD364F4</source>
        <translation>UID, z. B. 4DD364F4</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="214"/>
        <source>Needs no tag.</source>
        <translation>Braucht kein Tag.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="239"/>
        <source>Clone tag</source>
        <translation>Tag klonen</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="246"/>
        <source>Read source</source>
        <translation>Quelle lesen</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="248"/>
        <source>Reads the whole tag with the known keys. Never writes.</source>
        <translation>Liest das ganze Tag mit den bekannten Schlüsseln. Schreibt nie.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="249"/>
        <source>Write to target</source>
        <translation>Auf Ziel schreiben</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="251"/>
        <source>Checks whether the tag on the reader fits and can be written, asks, writes and compares. The UID is copied only onto magic tags.</source>
        <translation>Prüft, ob das Tag auf dem Reader passt und beschreibbar ist, fragt nach, schreibt und vergleicht. Die UID kommt nur auf Magic-Tags mit.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="260"/>
        <source>Source: %1. Place a target tag; several in a row are possible.</source>
        <translation>Quelle: %1. Ziel-Tag auflegen; mehrere nacheinander sind möglich.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="262"/>
        <source>Only between tags of the same kind: MIFARE Classic, NTAG213/215/216, NFC-V.</source>
        <translation>Nur zwischen Tags derselben Art: MIFARE Classic, NTAG213/215/216, NFC-V.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="510"/>
        <source>Tag analysed.</source>
        <translation>Tag analysiert.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="270"/>
        <source>Read memory</source>
        <translation>Speicher lesen</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="272"/>
        <source>All blocks with their lock status. Never writes.</source>
        <translation>Alle Blöcke mit ihrem Sperrstatus. Schreibt nie.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="282"/>
        <source>Write block</source>
        <translation>Block schreiben</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="284"/>
        <source>Checks the tag, asks, writes one block and reads it back. Locked blocks are refused.</source>
        <translation>Prüft das Tag, fragt nach, schreibt einen Block und liest ihn zurück. Gesperrte Blöcke werden abgelehnt.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="276"/>
        <source>Block</source>
        <translation>Block</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="330"/>
        <source>Reading the NFC-V memory ...</source>
        <translation>NFC-V-Speicher wird gelesen ...</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="280"/>
        <source>Enter the new bytes as hex digits, two per byte.</source>
        <translation>Die neuen Bytes als Hex-Ziffern eingeben, zwei je Byte.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="212"/>
        <source>Derive keys</source>
        <translation>Schlüssel ableiten</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="222"/>
        <source>Send</source>
        <translation>Senden</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="390"/>
        <source>Reading NTAG ...</source>
        <translation>Lese NTAG ...</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="463"/>
        <source>Analysing tag before the reset ...</source>
        <translation>Analysiere das Tag vor dem Zurücksetzen ...</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="338"/>
        <location filename="../src/ui/diagnosticstab.cpp" line="380"/>
        <location filename="../src/ui/diagnosticstab.cpp" line="383"/>
        <location filename="../src/ui/diagnosticstab.cpp" line="503"/>
        <location filename="../src/ui/diagnosticstab.cpp" line="541"/>
        <source>Error: %1</source>
        <translation>Fehler: %1</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="62"/>
        <source>Result</source>
        <translation>Ergebnis</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="62"/>
        <source>Console</source>
        <translation>Konsole</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="180"/>
        <source>Examine tag</source>
        <translation>Tag untersuchen</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="185"/>
        <source>Sector scan</source>
        <translation>Sektor-Scan</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="187"/>
        <source>MIFARE Classic: tests keys, read and write access for every sector. Writes one block of each sector back unchanged.</source>
        <translation>MIFARE Classic: prüft je Sektor Schlüssel, Lese- und Schreibzugriff. Schreibt je Sektor einen Block unverändert zurück.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="267"/>
        <source>NFC-V memory</source>
        <translation>NFC-V-Speicher</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="279"/>
        <source>New bytes, e.g. 01 02 03 04</source>
        <translation>Neue Bytes, z. B. 01 02 03 04</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="348"/>
        <source>NFC-V memory read.</source>
        <translation>NFC-V-Speicher gelesen.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="359"/>
        <source>Scanning tag ...</source>
        <translation>Scanne das Tag ...</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="368"/>
        <source>Sector scan finished.</source>
        <translation>Sektor-Scan fertig.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="399"/>
        <source>NTAG read.</source>
        <translation>NTAG gelesen.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="382"/>
        <source>No answer from the reader; see the history.</source>
        <translation>Keine Antwort vom Reader; Näheres im Verlauf.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="445"/>
        <source>Analysing tag ...</source>
        <translation>Analysiere das Tag ...</translation>
    </message>
</context>
<context>
    <name>DialogAsker</name>
    <message>
        <location filename="../src/ui/dialogasker.cpp" line="30"/>
        <source>Tick the box above first.</source>
        <translation>Erst das Kästchen darüber ankreuzen.</translation>
    </message>
</context>
<context>
    <name>FilamentChecks</name>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="142"/>
        <source>Own color, saved on this computer</source>
        <translation>Eigene Farbe, auf diesem Computer gespeichert</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="242"/>
        <source>Material %1 left out: it does not fit the filament type %2.</source>
        <extracomment>%1 = material, %2 = filament type</extracomment>
        <translation>Material %1 weggelassen: passt nicht zum Filamenttyp %2.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="252"/>
        <source>The tag has the color code %1 for %2; the color list has %3.</source>
        <extracomment>%1 = color code, %2 = color, %3 = color code in the list</extracomment>
        <translation>Das Tag hat den Farbcode %1 für %2; die Farbliste hat %3.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="283"/>
        <location filename="../src/ui/filamentchecks.cpp" line="321"/>
        <source>Tag readers choose the printer profile by the filament type.</source>
        <translation>Tag-Leser wählen das Druckerprofil nach dem Filamenttyp.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="285"/>
        <location filename="../src/ui/filamentchecks.cpp" line="324"/>
        <source>Filament type and material</source>
        <extracomment>%1 = material
----------
%1 = filament type</extracomment>
        <translation>Filamenttyp und Material</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="286"/>
        <source>Use material %1</source>
        <translation>Material %1 verwenden</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="313"/>
        <source>No filament type known for &quot;%1&quot;: choose one.</source>
        <translation>Kein Filamenttyp für „%1“ bekannt: bitte einen wählen.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="318"/>
        <source>The material %1 does not fit the filament type %2.</source>
        <extracomment>%1 = material, %2 = filament type</extracomment>
        <translation>Das Material %1 passt nicht zum Filamenttyp %2.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="325"/>
        <source>Use filament type %1</source>
        <translation>Filamenttyp %1 verwenden</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="371"/>
        <source>Enter the color code for %1 yourself: the list has none.</source>
        <extracomment>%1 = color</extracomment>
        <translation>Farbcode für %1 bitte selbst eingeben: Die Liste hat keinen.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="374"/>
        <source>Enter the color code for %1 yourself: the list has only %2, with unclear transparency.</source>
        <extracomment>%1 = color, %2 = color code with 8 digits</extracomment>
        <translation>Farbcode für %1 bitte selbst eingeben: Die Liste hat nur %2, mit unklarer Transparenz.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="456"/>
        <source>Delete the own color %1 of %2 %3?</source>
        <translation>Eigene Farbe %1 von %2 %3 löschen?</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="484"/>
        <source>Only own colors can be deleted.</source>
        <translation>Nur eigene Farben lassen sich löschen.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="509"/>
        <source>Name of the new color:</source>
        <translation>Name der neuen Farbe:</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="526"/>
        <source>%1 is already in the list; choose another name.</source>
        <translation>%1 steht schon in der Liste; bitte einen anderen Namen wählen.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="383"/>
        <source>Color and color code</source>
        <translation>Farbe und Farbcode</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="384"/>
        <source>Use color code %1</source>
        <translation>Farbcode %1 verwenden</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="443"/>
        <source>&quot;%1&quot; is a color code; it was moved to the color code field.</source>
        <extracomment>%1 = typed text</extracomment>
        <translation>„%1“ ist ein Farbcode; er wurde ins Feld Farbcode übernommen.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="455"/>
        <source>Delete own color</source>
        <extracomment>%1 = color name, %2 = brand, %3 = material</extracomment>
        <translation>Eigene Farbe löschen</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="458"/>
        <source>Delete</source>
        <translation>Löschen</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="495"/>
        <location filename="../src/ui/filamentchecks.cpp" line="513"/>
        <source>Keep both</source>
        <translation>Beide behalten</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="511"/>
        <source>New color</source>
        <translation>Neue Farbe</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="512"/>
        <source>Save as own color</source>
        <translation>Als eigene Farbe speichern</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="524"/>
        <source>Enter a name.</source>
        <translation>Namen eingeben.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="552"/>
        <source>No brand is chosen, so there is no SpoolmanDB material list.</source>
        <translation>Keine Marke gewählt, daher gibt es keine SpoolmanDB-Materialliste.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="554"/>
        <source>SpoolmanDB lists no material of %1 that fits the filament type %2.</source>
        <extracomment>%1 = brand, %2 = filament type</extracomment>
        <translation>SpoolmanDB führt kein Material von %1, das zum Filamenttyp %2 passt.</translation>
    </message>
</context>
<context>
    <name>FirmwareFlasher</name>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="437"/>
        <source>If no drive appears: hold BOOT while connecting USB, or hold BOOT and press RESET.</source>
        <translation>Erscheint kein Laufwerk: BOOT beim Anschließen von USB gedrückt halten, oder BOOT gedrückt halten und RESET drücken.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="440"/>
        <source>Hold BOOTSEL while plugging the board in.</source>
        <translation>Beim Einstecken des Boards BOOTSEL gedrückt halten.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="441"/>
        <source>If no drive appears, hold BOOTSEL while plugging the board in.</source>
        <translation>Erscheint kein Laufwerk, beim Einstecken des Boards BOOTSEL gedrückt halten.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="555"/>
        <source>Connect to the controller</source>
        <translation>Mit dem Controller verbinden</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="557"/>
        <source>Detect the chip</source>
        <translation>Chip erkennen</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="559"/>
        <source>Start the flasher stub</source>
        <translation>Flash-Hilfsprogramm (Stub) starten</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="561"/>
        <source>Change the transfer speed</source>
        <translation>Übertragungsgeschwindigkeit umstellen</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="563"/>
        <source>Configure the flash memory</source>
        <translation>Flash-Speicher einstellen</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="565"/>
        <location filename="../src/core/firmwareflasher.cpp" line="582"/>
        <source>Erase the flash memory</source>
        <translation>Flash-Speicher löschen</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="567"/>
        <location filename="../src/core/firmwareflasher.cpp" line="578"/>
        <location filename="../src/core/firmwareflasher.cpp" line="793"/>
        <source>Write the firmware</source>
        <translation>Firmware schreiben</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="569"/>
        <location filename="../src/core/firmwareflasher.cpp" line="580"/>
        <source>Verify the written data</source>
        <translation>Geschriebene Daten prüfen</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="571"/>
        <location filename="../src/core/firmwareflasher.cpp" line="833"/>
        <location filename="../src/core/firmwareflasher.cpp" line="1033"/>
        <source>Wait for the chip to reconnect</source>
        <translation>Warten, bis sich der Chip wieder meldet</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="574"/>
        <source>Restart the controller</source>
        <translation>Controller neu starten</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="590"/>
        <source>This microcontroller is not flashed with UF2 files.</source>
        <translation>Dieser Mikrocontroller wird nicht mit UF2-Dateien geflasht.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="592"/>
        <location filename="../src/core/firmwareflasher.cpp" line="599"/>
        <source>Not a UF2 file.</source>
        <translation>Keine UF2-Datei.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="603"/>
        <location filename="../src/core/firmwareflasher.cpp" line="606"/>
        <source>The UF2 file is not for the %1.</source>
        <translation>Die UF2-Datei ist nicht für den %1.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="613"/>
        <source>%1 could not be read: %2</source>
        <translation>%1 konnte nicht gelesen werden: %2</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="736"/>
        <source>Boot loader drive %1 belongs to another board than the one on %2; it is not used.</source>
        <extracomment>%1 = drive, %2 = serial port</extracomment>
        <translation>Bootloader-Laufwerk %1 gehört zu einem anderen Board als dem an %2; es wird nicht benutzt.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="740"/>
        <location filename="../src/core/firmwareflasher.cpp" line="929"/>
        <source>Restart the controller into its boot loader</source>
        <translation>Controller in seinen Bootloader neu starten</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="744"/>
        <location filename="../src/core/firmwareflasher.cpp" line="931"/>
        <source>%1 could not be opened for the boot loader reset: %2</source>
        <translation>%1 ließ sich für den Neustart in den Bootloader nicht öffnen: %2</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="747"/>
        <source>Wait for the boot loader drive</source>
        <translation>Auf das Bootloader-Laufwerk warten</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="762"/>
        <source>Several boot loader drives fit: %1. Leave only the board to be flashed in its boot loader.</source>
        <extracomment>%1 = drives</extracomment>
        <translation>Mehrere Bootloader-Laufwerke passen: %1. Nur das Board, das beschrieben werden soll, im Bootloader lassen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="774"/>
        <source>No boot loader drive of the %1 found. Hold BOOT while connecting USB, or hold BOOT and press RESET, wait until its drive appears (on Linux it must be mounted) and flash again.</source>
        <translation>Kein Bootloader-Laufwerk des %1 gefunden. BOOT beim Anschließen von USB gedrückt halten oder BOOT gedrückt halten und RESET drücken, warten, bis sein Laufwerk erscheint (unter Linux muss es eingehängt sein), und erneut flashen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="778"/>
        <source>No boot loader drive of the %1 found. Hold BOOTSEL while plugging the board in, wait until its drive appears (on Linux it must be mounted) and flash again.</source>
        <translation>Kein Bootloader-Laufwerk des %1 gefunden. BOOTSEL beim Einstecken des Boards gedrückt halten, warten, bis sein Laufwerk erscheint (unter Linux muss es eingehängt sein), und erneut flashen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="784"/>
        <source>If the drive is there: allow OmniSpool to use it under System Settings → Privacy &amp; Security → Files &amp; Folders.</source>
        <translation>Falls das Laufwerk da ist: Erlaube OmniSpool den Zugriff unter Systemeinstellungen → Datenschutz &amp; Sicherheit → Dateien &amp; Ordner.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="792"/>
        <source>Boot loader drive: %1</source>
        <translation>Bootloader-Laufwerk: %1</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="802"/>
        <location filename="../src/core/firmwareflasher.cpp" line="817"/>
        <source>Writing to %1 failed: %2</source>
        <translation>Schreiben nach %1 fehlgeschlagen: %2</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="828"/>
        <source>The drive reported an error after the last block; the board may already have restarted.</source>
        <translation>Das Laufwerk meldete nach dem letzten Block einen Fehler; das Board ist womöglich schon neu gestartet.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="853"/>
        <source>The drive reported an error after the last block and the board did not come back; the firmware is probably not written.</source>
        <translation>Das Laufwerk meldete nach dem letzten Block einen Fehler, und das Board hat sich nicht wieder gemeldet; die Firmware ist wahrscheinlich nicht geschrieben.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="858"/>
        <location filename="../src/core/firmwareflasher.cpp" line="987"/>
        <source>The reader did not come back as a serial port; connect it manually.</source>
        <translation>Der Reader hat sich nicht wieder als serieller Port gemeldet; bitte von Hand verbinden.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="909"/>
        <source>No files can be written to the temporary folder %1.</source>
        <extracomment>%1 = folder</extracomment>
        <translation>In den Ordner für temporäre Dateien %1 kann nicht geschrieben werden.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="962"/>
        <source>No boot loader port appeared; trying %1.</source>
        <translation>Es erschien kein Bootloader-Port; versuche %1.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="967"/>
        <source>Boot loader port: %1</source>
        <translation>Bootloader-Port: %1</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="444"/>
        <source>Hold BOOT (FLASH on NodeMCU boards), press and release EN or RST, release BOOT and flash again.</source>
        <translation>BOOT gedrückt halten (bei NodeMCU-Boards FLASH), EN oder RST drücken und loslassen, BOOT loslassen und erneut flashen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="436"/>
        <source>Hold BOOT while connecting USB, or hold BOOT and press RESET.</source>
        <translation>BOOT beim Anschließen von USB gedrückt halten, oder BOOT gedrückt halten und RESET drücken.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="974"/>
        <source>%1 could not be started.</source>
        <translation>%1 konnte nicht gestartet werden.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="1014"/>
        <location filename="../src/core/firmwareflasher.cpp" line="1016"/>
        <location filename="../src/core/firmwareflasher.cpp" line="1075"/>
        <source>Cancelled.</source>
        <translation>Abgebrochen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="1077"/>
        <source>%1 crashed.</source>
        <translation>%1 ist abgestürzt.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="1081"/>
        <source>%1 ended with code %2.</source>
        <translation>%1 endete mit Code %2.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="1087"/>
        <source>%1 failed (%2); trying the older boot loader settings.</source>
        <translation>%1 fehlgeschlagen (%2); versuche die Einstellungen des älteren Bootloaders.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="1101"/>
        <source>%1 could not be started: %2</source>
        <translation>%1 konnte nicht gestartet werden: %2</translation>
    </message>
</context>
<context>
    <name>FirmwareSender</name>
    <message>
        <location filename="../src/core/firmwaresender.cpp" line="103"/>
        <source>The file is not a complete firmware image.</source>
        <translation>Die Datei ist kein vollständiges Firmware-Image.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwaresender.cpp" line="109"/>
        <source>Flash it over USB instead.</source>
        <translation>Stattdessen über USB flashen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwaresender.cpp" line="142"/>
        <location filename="../src/core/firmwaresender.cpp" line="196"/>
        <location filename="../src/core/firmwaresender.cpp" line="246"/>
        <source>Cancelled.</source>
        <translation>Abgebrochen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwaresender.cpp" line="174"/>
        <location filename="../src/core/firmwaresender.cpp" line="215"/>
        <location filename="../src/core/firmwaresender.cpp" line="225"/>
        <source>The reader does not take the firmware.</source>
        <translation>Der Reader nimmt die Firmware nicht an.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwaresender.cpp" line="208"/>
        <source>The board has no room for a second firmware.</source>
        <translation>Auf dem Board ist kein Platz für eine zweite Firmware.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwaresender.cpp" line="173"/>
        <source>Flash firmware</source>
        <translation>Firmware flashen</translation>
    </message>
</context>
<context>
    <name>FirmwareUpdate</name>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="184"/>
        <source>Your file manager may open a window for the boot loader drive; you can close it.</source>
        <translation>Der Dateimanager öffnet dabei vielleicht ein Fenster für das Bootloader-Laufwerk; es kann geschlossen werden.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="337"/>
        <source>Nothing written.</source>
        <translation>Nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="235"/>
        <location filename="../src/core/firmwareupdate.cpp" line="236"/>
        <source>No serial port selected.</source>
        <translation>Kein serieller Port gewählt.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="174"/>
        <source>This firmware is only for the %1; on another board it may drive pins that are wired differently.</source>
        <extracomment>%1 = board, e.g. ESP32-S3 (LCDWIKI ES3C40P)</extracomment>
        <translation>Diese Firmware ist nur für %1; auf einem anderen Board kann sie Pins ansteuern, die dort anders verdrahtet sind.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="225"/>
        <source>The firmware of this reader takes no update over Wi-Fi; connect it over USB.</source>
        <translation>Die Firmware dieses Readers nimmt kein Update über WLAN an; ihn über USB verbinden.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="348"/>
        <source>The reader runs firmware for the %1, not for the %2; choose the %1 to update it.</source>
        <extracomment>%1 = reader firmware board, %2 = chosen board</extracomment>
        <translation>Der Reader hat Firmware für %1, nicht für %2; zum Aktualisieren %1 wählen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="355"/>
        <source>The reader reports the board %1, which this program does not know or which does not fit its chip.</source>
        <extracomment>%1 = board id the reader firmware reports</extracomment>
        <translation>Der Reader meldet das Board %1, das dieses Programm nicht kennt oder das nicht zu seinem Chip passt.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="364"/>
        <location filename="../src/core/firmwareupdate.cpp" line="477"/>
        <source>The firmware is already being written.</source>
        <translation>Die Firmware wird schon geschrieben.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="143"/>
        <source>The reader cannot update itself over Wi-Fi.</source>
        <translation>Der Reader kann sich nicht über WLAN aktualisieren.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="387"/>
        <source>%1 is not used to flash the %2.</source>
        <extracomment>%1 = serial port, %2 = board</extracomment>
        <translation>%1 wird zum Flashen des %2 nicht benutzt.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="395"/>
        <location filename="../src/core/firmwareupdate.cpp" line="405"/>
        <source>Cancelled.</source>
        <translation>Abgebrochen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="138"/>
        <location filename="../src/core/firmwareupdate.cpp" line="467"/>
        <location filename="../src/core/firmwareupdate.cpp" line="471"/>
        <location filename="../src/core/firmwareupdate.cpp" line="564"/>
        <location filename="../src/core/firmwareupdate.cpp" line="587"/>
        <location filename="../src/core/firmwareupdate.cpp" line="627"/>
        <location filename="../src/core/firmwareupdate.cpp" line="640"/>
        <source>Flash firmware</source>
        <translation>Firmware flashen</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="138"/>
        <source>Flash</source>
        <translation>Flashen</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="446"/>
        <source>%1 holds only the program, not the whole flash memory. Take the file ending in .merged.bin.</source>
        <extracomment>%1 = file name</extracomment>
        <translation>%1 enthält nur das Programm, nicht den ganzen Flash-Speicher. Nimm die Datei, die auf .merged.bin endet.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="466"/>
        <location filename="../src/core/firmwareupdate.cpp" line="470"/>
        <location filename="../src/core/firmwareupdate.cpp" line="590"/>
        <location filename="../src/core/firmwareupdate.cpp" line="631"/>
        <source>Flashing ...</source>
        <translation>Flashe ...</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="484"/>
        <source>Flashing could not be started.</source>
        <translation>Das Flashen ließ sich nicht starten.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="493"/>
        <location filename="../src/core/firmwareupdate.cpp" line="648"/>
        <location filename="../src/core/firmwareupdate.cpp" line="722"/>
        <location filename="../src/core/firmwareupdate.cpp" line="723"/>
        <source>Flashing cancelled.</source>
        <translation>Flashen abgebrochen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="148"/>
        <source>Flashing cancelled. The board may have no working firmware now; flash it again.</source>
        <translation>Flashen abgebrochen. Das Board hat jetzt womöglich keine lauffähige Firmware; bitte erneut flashen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="483"/>
        <location filename="../src/core/firmwareupdate.cpp" line="546"/>
        <location filename="../src/core/firmwareupdate.cpp" line="661"/>
        <location filename="../src/core/firmwareupdate.cpp" line="726"/>
        <source>Flashing failed.</source>
        <translation>Flashen fehlgeschlagen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="485"/>
        <location filename="../src/core/firmwareupdate.cpp" line="552"/>
        <location filename="../src/core/firmwareupdate.cpp" line="727"/>
        <source>Flashing failed: %1</source>
        <translation>Flashen fehlgeschlagen: %1</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="514"/>
        <location filename="../src/core/firmwareupdate.cpp" line="702"/>
        <source>Firmware written.</source>
        <translation>Firmware geschrieben.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="155"/>
        <source>firmware v%1</source>
        <translation>Firmware v%1</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="155"/>
        <source>firmware that tells no version</source>
        <translation>Firmware ohne Versionsangabe</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="315"/>
        <source>The reader firmware v%1 is older than this program.

Write firmware v%2 for the %3 now?</source>
        <extracomment>%1, %2 = versions, %3 = name of the board</extracomment>
        <translation>Die Reader-Firmware v%1 ist älter als dieses Programm.

Jetzt Firmware v%2 für %3 schreiben?</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="317"/>
        <source>The reader firmware v%1 is too old for this program.

Write firmware v%2 for the %3 now?</source>
        <extracomment>%1, %2 = versions, %3 = name of the board</extracomment>
        <translation>Die Reader-Firmware v%1 ist zu alt für dieses Programm.

Jetzt Firmware v%2 für %3 schreiben?</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="515"/>
        <source>Firmware written. Connect the reader to check its version.</source>
        <translation>Firmware geschrieben. Reader verbinden, um die Version zu prüfen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="520"/>
        <source>Firmware written. Connecting to %1 ...</source>
        <translation>Firmware geschrieben. Verbinde mit %1 ...</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="535"/>
        <source>The reader has not reported yet. If the controller did not restart after flashing, press EN or RST once.</source>
        <translation>Der Reader hat sich noch nicht gemeldet. Ist der Controller nach dem Flashen nicht neu gestartet, einmal EN oder RST drücken.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="628"/>
        <source>Load the firmware over Wi-Fi</source>
        <translation>Firmware über WLAN laden</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="693"/>
        <source>Firmware written; the reader restarts with it. Do not unplug it now, connect again in a moment.</source>
        <translation>Firmware geschrieben; der Reader startet damit neu. Jetzt nicht abziehen, gleich wieder verbinden.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="687"/>
        <location filename="../src/core/firmwareupdate.cpp" line="752"/>
        <source>It is not known whether it has the new firmware.</source>
        <translation>Ob er die neue Firmware hat, ist nicht bekannt.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="157"/>
        <source>Install %1 on the %2?</source>
        <extracomment>%1 = firmware v42, %2 = board</extracomment>
        <translation>%1 auf dem %2 installieren?</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="159"/>
        <source>Source: %1</source>
        <extracomment>%1 = address of the file</extracomment>
        <translation>Quelle: %1</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="161"/>
        <source>the OmniSpool firmware v%1</source>
        <translation>OmniSpool-Firmware v%1</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="166"/>
        <source>Write %1 to the %2?</source>
        <translation>%1 auf den %2 schreiben?</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="167"/>
        <source>Write %1 to the %2 on %3?</source>
        <translation>%1 auf den %2 an %3 schreiben?</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="170"/>
        <source>The firmware on the controller is replaced.</source>
        <translation>Die Firmware auf dem Controller wird ersetzt.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="260"/>
        <source>esptool not found. Install esptool 5 or newer.</source>
        <translation>esptool nicht gefunden. esptool 5 oder neuer installieren.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="252"/>
        <source>%1 not found. Install %1.</source>
        <extracomment>%1 = avrdude, dfu-util or bossac</extracomment>
        <translation>%1 nicht gefunden. %1 installieren.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="266"/>
        <source>This program has no firmware for the %1.</source>
        <extracomment>%1 = board</extracomment>
        <translation>Dieses Programm bringt keine Firmware für %1 mit.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="269"/>
        <source>Missing: %1. A build with -DOMNISPOOL_BUILD_FIRMWARE=ON adds it if arduino-cli and the Arduino core of the board are installed.</source>
        <extracomment>%1 = files</extracomment>
        <translation>Es fehlen: %1. Ein Build mit -DOMNISPOOL_BUILD_FIRMWARE=ON erzeugt sie, wenn arduino-cli und der Arduino-Core des Boards installiert sind.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="773"/>
        <source>The reader reports firmware v%1 as before. If the new file did not start, the old one still runs.</source>
        <translation>Der Reader meldet wie zuvor Firmware v%1. Ist die neue Datei nicht gestartet, läuft noch die alte.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="775"/>
        <location filename="../src/core/firmwareupdate.cpp" line="780"/>
        <source>The reader restarted with firmware v%1.</source>
        <translation>Der Reader ist mit Firmware v%1 neu gestartet.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="784"/>
        <source>OK: the reader runs the new firmware v%1.</source>
        <translation>OK: Der Reader läuft mit der neuen Firmware v%1.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="789"/>
        <source>Warning: the reader reports firmware v%1, expected v%2.</source>
        <translation>Warnung: Der Reader meldet Firmware v%1, erwartet v%2.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="306"/>
        <source>Firmware update available: the reader runs v%1, this program ships v%2.</source>
        <translation>Firmware-Update verfügbar: Der Reader hat v%1, dieses Programm liefert v%2 mit.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="630"/>
        <source>The reader loads the firmware over Wi-Fi ...</source>
        <translation>Der Reader lädt die Firmware über WLAN ...</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="723"/>
        <location filename="../src/core/firmwareupdate.cpp" line="727"/>
        <location filename="../src/core/firmwareupdate.cpp" line="751"/>
        <source>The reader keeps its firmware.</source>
        <translation>Der Reader behält seine Firmware.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="593"/>
        <location filename="../src/core/firmwareupdate.cpp" line="642"/>
        <source>The reader does not take the firmware.</source>
        <translation>Der Reader nimmt die Firmware nicht an.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="565"/>
        <source>Ask the running firmware</source>
        <translation>Laufende Firmware fragen</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="591"/>
        <source>Write the firmware</source>
        <translation>Firmware schreiben</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="615"/>
        <source>Restart the controller</source>
        <translation>Controller neu starten</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="576"/>
        <source>%1 could not be read: %2</source>
        <translation>%1 konnte nicht gelesen werden: %2</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="694"/>
        <source>Firmware written, but the reader has not reported yet. Unplug it, plug it in again and connect.</source>
        <translation>Firmware geschrieben, aber der Reader hat sich noch nicht gemeldet. Einmal abziehen, wieder anstecken und verbinden.</translation>
    </message>
</context>
<context>
    <name>Hints</name>
    <message>
        <location filename="../src/ui/uihelpers.cpp" line="417"/>
        <source>Reset the tag if possible: %1</source>
        <extracomment>%1 = link to the reset</extracomment>
        <translation>Tag zurücksetzen, falls möglich: %1</translation>
    </message>
    <message>
        <location filename="../src/ui/uihelpers.cpp" line="418"/>
        <source>Tools → Reset tag</source>
        <translation>Werkzeuge → Tag zurücksetzen</translation>
    </message>
    <message>
        <location filename="../src/ui/uihelpers.cpp" line="455"/>
        <source>Tools → Analyse tag</source>
        <translation>Werkzeuge → Tag analysieren</translation>
    </message>
    <message>
        <location filename="../src/ui/uihelpers.cpp" line="454"/>
        <source>What is on the tag: %1</source>
        <extracomment>%1 = link to the analysis</extracomment>
        <translation>Was auf dem Tag ist: %1</translation>
    </message>
</context>
<context>
    <name>LocationDialog</name>
    <message>
        <location filename="../src/ui/locationdialog.cpp" line="19"/>
        <source>Location of spool %1</source>
        <translation>Lagerort von Spule %1</translation>
    </message>
    <message>
        <location filename="../src/ui/locationdialog.cpp" line="29"/>
        <source>none</source>
        <extracomment>no location</extracomment>
        <translation>keiner</translation>
    </message>
    <message>
        <location filename="../src/ui/locationdialog.cpp" line="34"/>
        <source>Location</source>
        <translation>Lagerort</translation>
    </message>
    <message>
        <location filename="../src/ui/locationdialog.cpp" line="35"/>
        <source>Choose one or type a new name.</source>
        <translation>Auswählen oder einen neuen Namen eintippen.</translation>
    </message>
</context>
<context>
    <name>MainWindow</name>
    <message>
        <location filename="../src/mainwindow.cpp" line="133"/>
        <source>Reader disconnected.</source>
        <translation>Reader getrennt.</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="66"/>
        <source>OmniSpool %1</source>
        <extracomment>%1 = version number, e.g. 0.0.1</extracomment>
        <translation>OmniSpool %1</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="97"/>
        <source>Reader connected.</source>
        <translation>Reader verbunden.</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="115"/>
        <source>Tools</source>
        <translation>Werkzeuge</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="116"/>
        <source>Settings</source>
        <translation>Einstellungen</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="95"/>
        <source>Reader ready.</source>
        <translation>Reader bereit.</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="255"/>
        <source>&quot;%1&quot; is still running. A tag or firmware it is writing stays incomplete if you close now.

Close anyway?</source>
        <extracomment>%1 = what runs, e.g. Flash firmware</extracomment>
        <translation>„%1“ läuft noch. Ein Tag oder eine Firmware, die gerade geschrieben wird, bleibt unvollständig, wenn du jetzt schließt.

Trotzdem schließen?</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="257"/>
        <source>Close OmniSpool</source>
        <translation>OmniSpool schließen</translation>
    </message>
</context>
<context>
    <name>MessageLine</name>
    <message>
        <location filename="../src/ui/messageline.cpp" line="90"/>
        <source>Cancel</source>
        <translation>Abbrechen</translation>
    </message>
    <message>
        <location filename="../src/ui/messageline.cpp" line="93"/>
        <source>History</source>
        <translation>Verlauf</translation>
    </message>
</context>
<context>
    <name>MfcNdefJob</name>
    <message>
        <location filename="../src/core/mfcndefjob.cpp" line="26"/>
        <source>Another MIFARE Classic action is still running.</source>
        <translation>Eine andere MIFARE-Classic-Aktion läuft noch.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="58"/>
        <source>NDEF needs a MIFARE Classic 1K or 4K tag.</source>
        <translation>NDEF braucht ein MIFARE-Classic-1K- oder -4K-Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="71"/>
        <source>Key B must have 6 bytes.</source>
        <translation>Schlüssel B muss 6 Bytes haben.</translation>
    </message>
    <message>
        <location filename="../src/core/mfcndefjob.cpp" line="51"/>
        <source>Read MIFARE Classic tag</source>
        <translation>MIFARE-Classic-Tag lesen</translation>
    </message>
    <message>
        <location filename="../src/core/mfcndefjob.cpp" line="53"/>
        <source>Write MIFARE Classic tag</source>
        <translation>MIFARE-Classic-Tag schreiben</translation>
    </message>
    <message>
        <location filename="../src/core/mfcndefjob.cpp" line="55"/>
        <source>Change MIFARE Classic protection</source>
        <translation>MIFARE-Classic-Schutz ändern</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="137"/>
        <source>Sectors %1–%2</source>
        <extracomment>%1 = first sector, %2 = last sector</extracomment>
        <translation>Sektoren %1–%2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="140"/>
        <source>Sector %1</source>
        <extracomment>%1 = sector</extracomment>
        <translation>Sektor %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="144"/>
        <source>Read the application directory (MAD)</source>
        <translation>Anwendungsverzeichnis (MAD) lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="146"/>
        <source>Read the second application directory (MAD2)</source>
        <translation>Zweites Anwendungsverzeichnis (MAD2) lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="149"/>
        <source>%1: check whether the tag is blank</source>
        <extracomment>%1 = &quot;Sector 1&quot; or &quot;Sectors 1–15&quot;</extracomment>
        <translation>%1: prüfen, ob das Tag leer ist</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="152"/>
        <source>%1: check the format</source>
        <extracomment>%1 = &quot;Sector 1&quot; or &quot;Sectors 1–15&quot;</extracomment>
        <translation>%1: Format prüfen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="155"/>
        <source>%1: read the NDEF data</source>
        <extracomment>%1 = &quot;Sector 1&quot; or &quot;Sectors 1–15&quot;</extracomment>
        <translation>%1: NDEF-Daten lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="158"/>
        <source>Read the access bits</source>
        <translation>Zugriffsbits lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="161"/>
        <source>Find key B: try key %1 of %2</source>
        <extracomment>%1 = key number, %2 = number of keys</extracomment>
        <translation>Schlüssel B suchen: Schlüssel %1 von %2 probieren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="164"/>
        <source>%1: write</source>
        <translation>%1: schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="164"/>
        <source>%1: lock</source>
        <extracomment>%1 = &quot;Sector 1&quot; or &quot;Sectors 1–15&quot;</extracomment>
        <translation>%1: sperren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="266"/>
        <source>The tag holds no OpenSpool data.</source>
        <translation>Das Tag enthält keine OpenSpool-Daten.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="236"/>
        <source>Another application uses this tag; OmniSpool does not overwrite it.</source>
        <translation>Eine andere Anwendung benutzt dieses Tag; OmniSpool überschreibt es nicht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="238"/>
        <source>The tag is formatted differently; OmniSpool cannot write it.</source>
        <translation>Das Tag ist anders formatiert; OmniSpool kann es nicht beschreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="403"/>
        <source>OmniSpool cannot format this tag: sector %1 is in use.</source>
        <extracomment>%1 = sector number</extracomment>
        <translation>OmniSpool kann dieses Tag nicht formatieren: Sektor %1 ist belegt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="455"/>
        <source>OmniSpool cannot format this tag: sector %1 has an unknown key.</source>
        <extracomment>%1 = sector number</extracomment>
        <translation>OmniSpool kann dieses Tag nicht formatieren: Sektor %1 hat einen unbekannten Schlüssel.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="467"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="548"/>
        <source>This tag is write-protected and cannot be written.</source>
        <translation>Dieses Tag ist schreibgeschützt und lässt sich nicht beschreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="574"/>
        <source>OmniSpool cannot write this tag: a key of sector %1 is not known.</source>
        <extracomment>%1 = sector number</extracomment>
        <translation>OmniSpool kann dieses Tag nicht beschreiben: Ein Schlüssel von Sektor %1 ist unbekannt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="685"/>
        <source>The data is written completely, but locking stopped at sector %1: %2 Sectors locked before it stay locked for good, the others are still writable. The tag stays readable. Write the same data with the permanent lock again to finish it.</source>
        <extracomment>%1 = sector number, %2 = reason</extracomment>
        <translation>Die Daten sind vollständig geschrieben, aber das Sperren brach bei Sektor %1 ab: %2 Davor gesperrte Sektoren bleiben dauerhaft gesperrt, die übrigen sind noch beschreibbar. Das Tag bleibt lesbar. Dieselben Daten noch einmal mit dauerhafter Sperre schreiben, um sie abzuschließen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="270"/>
        <source>MAD2 (sector 16) does not accept the MAD key.</source>
        <translation>MAD2 (Sektor 16) nimmt den MAD-Schlüssel nicht an.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="290"/>
        <source>Sector %1 does not accept the NDEF key.</source>
        <translation>Sektor %1 nimmt den NDEF-Schlüssel nicht an.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="291"/>
        <source>An NDEF sector does not accept the NDEF key.</source>
        <translation>Ein NDEF-Sektor nimmt den NDEF-Schlüssel nicht an.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="294"/>
        <source>OmniSpool cannot read this tag: it uses other keys.</source>
        <translation>OmniSpool kann dieses Tag nicht lesen: Es benutzt andere Schlüssel.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="357"/>
        <source>No NDEF message on the tag.</source>
        <translation>Keine NDEF-Nachricht auf dem Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="42"/>
        <source>The tag is locked (read-only) for good.</source>
        <translation>Das Tag ist dauerhaft gesperrt (nur lesbar).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="551"/>
        <source>The tag is protected with a password that is not known. Enter the tag password.</source>
        <translation>Das Tag ist mit einem unbekannten Passwort geschützt. Bitte das Tag-Passwort angeben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="695"/>
        <source>The sector does not accept the key.</source>
        <translation>Der Sektor nimmt den Schlüssel nicht an.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="316"/>
        <source>The reader reported an unexpected block.</source>
        <translation>Der Reader hat einen unerwarteten Block gemeldet.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="697"/>
        <source>Sector %1 does not accept the key. The tag may be partly written; write it again.</source>
        <extracomment>%1 = sector number</extracomment>
        <translation>Sektor %1 nimmt den Schlüssel nicht an. Das Tag ist eventuell teilweise beschrieben; bitte erneut schreiben.</translation>
    </message>
</context>
<context>
    <name>MfcResetJob</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="57"/>
        <source>Invalid reset request (UID or keys).</source>
        <translation>Ungültiger Auftrag zum Zurücksetzen (UID oder Schlüssel).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="87"/>
        <source>Sector %1: reset keys and access bits with key A %2 of %3</source>
        <extracomment>%1 = sector, %2 = key number, %3 = number of keys</extracomment>
        <translation>Sektor %1: Schlüssel und Zugriffsbits mit Schlüssel A %2 von %3 zurücksetzen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="92"/>
        <source>Sector %1: reset the access bits with key B %2 of %3</source>
        <extracomment>%1 = sector, %2 = key number, %3 = number of keys</extracomment>
        <translation>Sektor %1: Zugriffsbits mit Schlüssel B %2 von %3 zurücksetzen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="97"/>
        <source>Sector %1: reset the keys</source>
        <extracomment>%1 = sector</extracomment>
        <translation>Sektor %1: Schlüssel zurücksetzen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="100"/>
        <source>Sector %1: clear the data blocks</source>
        <extracomment>%1 = sector</extracomment>
        <translation>Sektor %1: Datenblöcke löschen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="104"/>
        <source>Sector %1: check the transport state</source>
        <extracomment>%1 = sector</extracomment>
        <translation>Sektor %1: Transportzustand prüfen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="106"/>
        <source>Check whether the tag is still on the reader</source>
        <translation>Prüfen, ob das Tag noch auf dem Reader liegt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="224"/>
        <source>Sector %1: the key for changing the protection is not known. A tag never returns it; it has to come from saved tag data.</source>
        <extracomment>%1 = sector number</extracomment>
        <translation>Sektor %1: Der Schlüssel zum Ändern des Schutzes ist nicht bekannt. Ein Tag gibt ihn nie heraus; er muss aus gespeicherten Tag-Daten kommen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="271"/>
        <source>Sector %1 opens with none of the known keys A.</source>
        <extracomment>%1 = sector number</extracomment>
        <translation>Sektor %1 öffnet sich mit keinem der bekannten Schlüssel A.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="321"/>
        <source>Sector %1 does not read back in the transport state.</source>
        <extracomment>%1 = sector number</extracomment>
        <translation>Sektor %1 liest sich nicht im Transportzustand zurück.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="349"/>
        <source>Tag %1 was removed during the reset.</source>
        <extracomment>%1 = tag UID</extracomment>
        <translation>Tag %1 wurde während des Zurücksetzens entfernt.</translation>
    </message>
</context>
<context>
    <name>NetworkLink</name>
    <message>
        <location filename="../src/core/networklink.cpp" line="73"/>
        <source>no answer</source>
        <translation>keine Antwort</translation>
    </message>
    <message>
        <location filename="../src/core/networklink.cpp" line="89"/>
        <source>%1 was not found in the network. Is it switched on? If its address changed, connect it once over USB.</source>
        <extracomment>%1 = name of the reader in the network</extracomment>
        <translation>%1 wurde im Netz nicht gefunden. Ist er eingeschaltet? Hat sich seine Adresse geändert, ihn einmal über USB verbinden.</translation>
    </message>
    <message>
        <location filename="../src/core/networklink.cpp" line="143"/>
        <source>This is no reader in the network.</source>
        <translation>Das ist kein Reader im Netz.</translation>
    </message>
    <message>
        <location filename="../src/core/networklink.cpp" line="195"/>
        <source>no OmniSpool reader</source>
        <translation>kein OmniSpool-Reader</translation>
    </message>
    <message>
        <location filename="../src/core/networklink.cpp" line="186"/>
        <source>Could not connect to %1: %2</source>
        <extracomment>%1 = reader, %2 = reason</extracomment>
        <translation>Verbindung mit %1 nicht möglich: %2</translation>
    </message>
    <message>
        <location filename="../src/core/networklink.cpp" line="201"/>
        <source>another reader answers</source>
        <translation>ein anderer Reader antwortet</translation>
    </message>
    <message>
        <location filename="../src/core/networklink.cpp" line="214"/>
        <source>The access password saved on %1 cannot be read. Set it again over USB.</source>
        <extracomment>%1 = name of the reader in the network</extracomment>
        <translation>Das auf %1 gespeicherte Zugriffspasswort ist nicht lesbar. Bitte über USB neu setzen.</translation>
    </message>
    <message>
        <location filename="../src/core/networklink.cpp" line="243"/>
        <source>%1 asks for the password in an unknown or unsafe way.</source>
        <translation>%1 fragt das Passwort auf unbekannte oder unsichere Weise ab.</translation>
    </message>
</context>
<context>
    <name>NewPasswordDialog</name>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="33"/>
        <source>e.g. Workshop</source>
        <translation>z. B. Werkstatt</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="38"/>
        <source>Random</source>
        <translation>Zufällig</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="43"/>
        <source>Name:</source>
        <translation>Name:</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="44"/>
        <source>Password (12 hex digits):</source>
        <translation>Passwort (12 Hex-Ziffern):</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagKeys.cpp" line="109"/>
        <source>The password needs 12 hex digits; with 8 the last four count as 0000.</source>
        <translation>Das Passwort braucht 12 Hex-Ziffern; bei 8 zählen die letzten vier als 0000.</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="98"/>
        <source>Not remembered: write down all digits. Without them a protected tag cannot be changed any more.</source>
        <translation>Nicht gemerkt: Alle Ziffern aufschreiben. Ohne sie lässt sich ein geschütztes Tag nicht mehr ändern.</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="47"/>
        <source>Remember in the system password store</source>
        <translation>Im Passwortspeicher des Systems merken</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="28"/>
        <source>New tag password</source>
        <translation>Neues Tag-Passwort</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="53"/>
        <source>No system password store available in this build.</source>
        <translation>In diesem Build ist kein System-Passwortspeicher verfügbar.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagKeys.cpp" line="99"/>
        <source>Enter a name.</source>
        <translation>Namen eingeben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagKeys.cpp" line="101"/>
        <source>This name is already used.</source>
        <translation>Dieser Name ist schon vergeben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagKeys.cpp" line="112"/>
        <source>Tags come with the password FFFFFFFF; it protects nothing. Choose other digits.</source>
        <translation>Tags haben ab Werk das Passwort FFFFFFFF; es schützt nichts. Bitte andere Ziffern wählen.</translation>
    </message>
</context>
<context>
    <name>NewSpoolDialog</name>
    <message>
        <location filename="../src/ui/newspooldialog.cpp" line="169"/>
        <source>New spool</source>
        <translation>Neue Spule</translation>
    </message>
    <message>
        <location filename="../src/ui/newspooldialog.cpp" line="194"/>
        <source>%1, from the tag on the reader</source>
        <extracomment>%1 = &quot;Prusament PETG&quot;</extracomment>
        <translation>%1, vom aufgelegten Tag</translation>
    </message>
    <message>
        <location filename="../src/ui/newspooldialog.cpp" line="207"/>
        <source>Filament in Spoolman</source>
        <translation>Filament in Spoolman</translation>
    </message>
    <message>
        <location filename="../src/ui/newspooldialog.cpp" line="215"/>
        <source>Weight</source>
        <translation>Gewicht</translation>
    </message>
    <message>
        <location filename="../src/ui/newspooldialog.cpp" line="274"/>
        <source>in Spoolman</source>
        <extracomment>the filament</extracomment>
        <translation>vorhanden</translation>
    </message>
    <message>
        <location filename="../src/ui/newspooldialog.cpp" line="281"/>
        <source>Spool %1, %2 g left</source>
        <extracomment>%1 = spool number, %2 = grams</extracomment>
        <translation>Spule %1, noch %2 g</translation>
    </message>
    <message>
        <location filename="../src/ui/newspooldialog.cpp" line="281"/>
        <source>Spool %1</source>
        <translation>Spule %1</translation>
    </message>
    <message>
        <location filename="../src/ui/newspooldialog.cpp" line="283"/>
        <source>second tag</source>
        <extracomment>the spool gets this one, too</extracomment>
        <translation>zweites Tag</translation>
    </message>
    <message>
        <location filename="../src/ui/newspooldialog.cpp" line="286"/>
        <source>Spool %1 without a tag, %2 g left</source>
        <extracomment>%1 = spool number, %2 = grams</extracomment>
        <translation>Spule %1 ohne Tag, noch %2 g</translation>
    </message>
    <message>
        <location filename="../src/ui/newspooldialog.cpp" line="287"/>
        <source>Spool %1 without a tag</source>
        <translation>Spule %1 ohne Tag</translation>
    </message>
    <message>
        <location filename="../src/ui/newspooldialog.cpp" line="289"/>
        <source>only link</source>
        <extracomment>the spool to the tag</extracomment>
        <translation>nur verknüpfen</translation>
    </message>
    <message>
        <location filename="../src/ui/newspooldialog.cpp" line="294"/>
        <source>new</source>
        <extracomment>the filament</extracomment>
        <translation>neu</translation>
    </message>
    <message>
        <location filename="../src/ui/newspooldialog.cpp" line="302"/>
        <source>Other filament in Spoolman...</source>
        <translation>Anderes Filament in Spoolman...</translation>
    </message>
    <message>
        <location filename="../src/ui/newspooldialog.cpp" line="345"/>
        <source>Try again</source>
        <translation>Erneut versuchen</translation>
    </message>
    <message>
        <location filename="../src/ui/newspooldialog.cpp" line="345"/>
        <source>Link</source>
        <translation>Verknüpfen</translation>
    </message>
    <message>
        <location filename="../src/ui/newspooldialog.cpp" line="345"/>
        <source>Create</source>
        <translation>Anlegen</translation>
    </message>
    <message>
        <location filename="../src/ui/newspooldialog.cpp" line="346"/>
        <source>Choose a filament first.</source>
        <translation>Zuerst ein Filament auswählen.</translation>
    </message>
    <message>
        <location filename="../src/ui/newspooldialog.cpp" line="353"/>
        <source>Saving in Spoolman ...</source>
        <translation>Speichere in Spoolman ...</translation>
    </message>
    <message>
        <location filename="../src/ui/newspooldialog.cpp" line="361"/>
        <source>%1 g left, from the tag</source>
        <extracomment>%1 = grams</extracomment>
        <translation>noch %1 g laut Tag</translation>
    </message>
    <message>
        <location filename="../src/ui/newspooldialog.cpp" line="370"/>
        <source>Other filament</source>
        <translation>Anderes Filament</translation>
    </message>
    <message>
        <location filename="../src/ui/newspooldialog.cpp" line="374"/>
        <source>Search</source>
        <translation>Suchen</translation>
    </message>
    <message>
        <location filename="../src/ui/newspooldialog.cpp" line="379"/>
        <source>Choose</source>
        <translation>Auswählen</translation>
    </message>
    <message>
        <location filename="../src/ui/newspooldialog.cpp" line="400"/>
        <source>No filament found</source>
        <translation>Kein Filament gefunden</translation>
    </message>
</context>
<context>
    <name>NtagProtectionBox</name>
    <message>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="28"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="871"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="185"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="815"/>
        <source>Write protection</source>
        <translation>Schreibschutz</translation>
    </message>
    <message>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="24"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="817"/>
        <source>None</source>
        <translation>Keiner</translation>
    </message>
    <message>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="25"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="819"/>
        <source>Password (reversible)</source>
        <translation>Passwort (wieder entfernbar)</translation>
    </message>
    <message>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="26"/>
        <source>Lock permanently</source>
        <translation>Dauerhaft sperren</translation>
    </message>
    <message>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="27"/>
        <source>The tag can never be changed again.</source>
        <translation>Das Tag lässt sich nie wieder ändern.</translation>
    </message>
    <message>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="34"/>
        <source>No password yet</source>
        <translation>Noch kein Passwort</translation>
    </message>
    <message>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="37"/>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="43"/>
        <source>Password</source>
        <translation>Passwort</translation>
    </message>
    <message>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="39"/>
        <source>New password...</source>
        <translation>Neues Passwort ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="820"/>
        <source>Lock permanently (can never be changed again)</source>
        <translation>Dauerhaft sperren (nie wieder änderbar)</translation>
    </message>
    <message>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="38"/>
        <source>Used to protect the tag and to write already protected tags.</source>
        <translation>Zum Schützen des Tags und zum Beschreiben schon geschützter Tags.</translation>
    </message>
    <message>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="51"/>
        <source>Remove password from tag</source>
        <translation>Passwort vom Tag entfernen</translation>
    </message>
    <message>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="160"/>
        <source>Show digits</source>
        <translation>Ziffern zeigen</translation>
    </message>
    <message>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="161"/>
        <source>This password is only kept until OmniSpool is closed.</source>
        <translation>Dieses Passwort bleibt nur bis zum Beenden von OmniSpool erhalten.</translation>
    </message>
    <message>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="156"/>
        <source>Passwords are only kept until OmniSpool is closed.</source>
        <translation>Passwörter bleiben nur bis zum Beenden von OmniSpool erhalten.</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="419"/>
        <source>Delete password</source>
        <translation>Passwort löschen</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="420"/>
        <source>Delete the saved password &quot;%1&quot;? Tags protected with it can then only be changed if you know the password.</source>
        <translation>Gespeichertes Passwort „%1“ löschen? Damit geschützte Tags lassen sich danach nur noch ändern, wenn du das Passwort kennst.</translation>
    </message>
</context>
<context>
    <name>NtagRead</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscNtagRead.cpp" line="66"/>
        <source>This is no NTAG213/215/216 tag: %1</source>
        <extracomment>%1 = what the tag is</extracomment>
        <translation>Das ist kein NTAG213/215/216-Tag: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscNtagRead.cpp" line="56"/>
        <source>NTAG details</source>
        <translation>NTAG-Details</translation>
    </message>
</context>
<context>
    <name>Online</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="25"/>
        <source>The network could not be saved in the flash memory of the reader.</source>
        <translation>Das Netz konnte nicht im Flash-Speicher des Readers gespeichert werden.</translation>
    </message>
</context>
<context>
    <name>OpenPrintTagRead</name>
    <message>
        <location filename="../src/core/openprinttagread.cpp" line="20"/>
        <source>OpenPrintTag: read the tag</source>
        <translation>OpenPrintTag: Tag lesen</translation>
    </message>
    <message>
        <location filename="../src/core/openprinttagread.cpp" line="39"/>
        <source>Reading the tag ... (place the tag on the reader)</source>
        <translation>Tag wird gelesen ... (Tag auf den Reader legen)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="106"/>
        <source>OpenPrintTag needs an NFC-V tag such as ICODE SLIX2.</source>
        <translation>OpenPrintTag braucht ein NFC-V-Tag wie ICODE SLIX2.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="132"/>
        <source>OpenPrintTag data read.</source>
        <translation>OpenPrintTag-Daten gelesen.</translation>
    </message>
</context>
<context>
    <name>OpenPrintTagTab</name>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="113"/>
        <source>%1: not a date (YYYY-MM-DD).</source>
        <extracomment>%1 = field</extracomment>
        <translation>%1: kein Datum (JJJJ-MM-TT).</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="187"/>
        <source>Brand</source>
        <translation>Marke</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="188"/>
        <location filename="../src/ui/openprinttagtab.cpp" line="220"/>
        <source>Material</source>
        <translation>Material</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="193"/>
        <source>Color</source>
        <translation>Farbe</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="194"/>
        <source>Own color</source>
        <translation>Eigene Farbe</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="196"/>
        <source>Choose brand and material to see their colors.</source>
        <translation>Marke und Material auswählen, dann erscheinen ihre Farben.</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="235"/>
        <location filename="../src/ui/openprinttagtab.cpp" line="811"/>
        <location filename="../src/ui/openprinttagtab.cpp" line="821"/>
        <location filename="../src/ui/openprinttagtab.cpp" line="830"/>
        <source>not set</source>
        <translation>nicht gesetzt</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="241"/>
        <source>Name</source>
        <translation>Name</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="242"/>
        <source>Color code</source>
        <translation>Farbcode</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="244"/>
        <source>Material class</source>
        <translation>Materialklasse</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="243"/>
        <source>Material type</source>
        <translation>Materialtyp</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="246"/>
        <source>Temperatures</source>
        <translation>Temperaturen</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="248"/>
        <source>Nozzle in °C</source>
        <translation>Düse in °C</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="252"/>
        <source>Bed in °C</source>
        <translation>Bett in °C</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="256"/>
        <source>Preheating in °C</source>
        <translation>Vorheizen in °C</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="258"/>
        <source>Amount</source>
        <translation>Menge</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="260"/>
        <source>Net weight in g</source>
        <translation>Nettogewicht in g</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="264"/>
        <source>Length in mm</source>
        <translation>Länge in mm</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="268"/>
        <source>Empty spool in g</source>
        <translation>Leere Spule in g</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="276"/>
        <source>Used in g</source>
        <translation>Verbraucht in g</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="278"/>
        <location filename="../src/ui/openprinttagtab.cpp" line="281"/>
        <source>Properties</source>
        <translation>Eigenschaften</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="292"/>
        <source>Manufacture and size</source>
        <translation>Herstellung und Maße</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="294"/>
        <source>Density in g/cm³</source>
        <translation>Dichte in g/cm³</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="295"/>
        <source>Diameter in mm</source>
        <translation>Durchmesser in mm</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="296"/>
        <source>GTIN</source>
        <translation>GTIN</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="297"/>
        <source>Manufactured</source>
        <translation>Hergestellt</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="299"/>
        <source>Other fields</source>
        <translation>Weitere Felder</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="330"/>
        <source>When writing</source>
        <translation>Beim Schreiben</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="230"/>
        <source>e.g. FF8800 or FF8800CC</source>
        <translation>z. B. FF8800 oder FF8800CC</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="249"/>
        <location filename="../src/ui/openprinttagtab.cpp" line="253"/>
        <source>min</source>
        <translation>min</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="250"/>
        <location filename="../src/ui/openprinttagtab.cpp" line="254"/>
        <source>max</source>
        <translation>max</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="295"/>
        <source>not set (1.75)</source>
        <translation>nicht gesetzt (1,75)</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="261"/>
        <location filename="../src/ui/openprinttagtab.cpp" line="265"/>
        <source>nominal</source>
        <translation>Nennwert</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="262"/>
        <location filename="../src/ui/openprinttagtab.cpp" line="266"/>
        <source>actual</source>
        <translation>tatsächlich</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="297"/>
        <source>YYYY-MM-DD</source>
        <translation>JJJJ-MM-TT</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="348"/>
        <source>Only on ICODE SLIX2 tags. The used amount stays writable.</source>
        <translation>Nur bei ICODE-SLIX2-Tags. Der Verbrauch bleibt beschreibbar.</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="391"/>
        <source>Select a field in the table first.</source>
        <translation>Erst ein Feld in der Tabelle auswählen.</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="453"/>
        <source>Color code: 6 or 8 hex digits, e.g. FF8800.</source>
        <translation>Farbcode: 6 oder 8 Hex-Ziffern, z. B. FF8800.</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="842"/>
        <source>%1 of %2 g</source>
        <translation>%1 von %2 g</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="866"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="63"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="134"/>
        <source>Protected with a password.</source>
        <translation>Mit Passwort geschützt.</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="868"/>
        <source>Locked for good. The used amount can still be changed.</source>
        <translation>Dauerhaft gesperrt. Der Verbrauch lässt sich noch ändern.</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="303"/>
        <location filename="../src/ui/openprinttagtab.cpp" line="317"/>
        <source>Field</source>
        <translation>Feld</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="223"/>
        <source>Delete own color</source>
        <translation>Eigene Farbe löschen</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="303"/>
        <source>Value</source>
        <translation>Wert</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="318"/>
        <source>Add field</source>
        <translation>Feld hinzufügen</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="320"/>
        <source>Remove field</source>
        <translation>Feld entfernen</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="332"/>
        <source>Change these fields, keep the others</source>
        <translation>Diese Felder ändern, die übrigen behalten</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="335"/>
        <source>New spool: remove all other data first</source>
        <translation>Neue Spule: alle übrigen Daten vorher entfernen</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="350"/>
        <source>Write tag</source>
        <translation>Tag beschreiben</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="352"/>
        <source>On an NFC-V tag such as ICODE SLIX2, with a PN5180, CLRC663, PN7150 or PN7160.</source>
        <translation>Auf ein NFC-V-Tag wie ICODE SLIX2, mit PN5180, CLRC663, PN7150 oder PN7160.</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="353"/>
        <source>Read tag</source>
        <translation>Tag lesen</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="771"/>
        <source>remaining %1 g</source>
        <extracomment>%1 = grams</extracomment>
        <translation>%1 g übrig</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="807"/>
        <source>color code missing</source>
        <translation>Farbcode fehlt</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="809"/>
        <source>nozzle %1</source>
        <extracomment>%1 = temperature or range, as the next two</extracomment>
        <translation>Düse %1</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="809"/>
        <source>bed %1</source>
        <translation>Bett %1</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="810"/>
        <source>preheating %1</source>
        <translation>Vorheizen %1</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="816"/>
        <source>%1 g used</source>
        <extracomment>%1 = grams</extracomment>
        <translation>%1 g verbraucht</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="820"/>
        <source>empty spool %1</source>
        <extracomment>%1 = weight with its unit</extracomment>
        <translation>leere Spule %1</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="827"/>
        <source>none chosen</source>
        <translation>keine gewählt</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="834"/>
        <source>none</source>
        <translation>keine</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="839"/>
        <source>Nozzle</source>
        <translation>Düse</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="840"/>
        <source>Bed</source>
        <translation>Bett</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="842"/>
        <source>Weight</source>
        <extracomment>grams</extracomment>
        <translation>Gewicht</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="876"/>
        <source>A check changed the form; check it and write again.</source>
        <translation>Eine Prüfung hat das Formular geändert; bitte prüfen und erneut schreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="1151"/>
        <source>Too much data for an ICODE SLIX2 tag.</source>
        <translation>Zu viele Daten für ein ICODE-SLIX2-Tag.</translation>
    </message>
</context>
<context>
    <name>OpenPrintTagWrite</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="109"/>
        <source>Choose or create a password first.</source>
        <translation>Erst ein Passwort auswählen oder anlegen.</translation>
    </message>
    <message>
        <location filename="../src/core/openprinttagwrite.cpp" line="91"/>
        <source>Remove tag password</source>
        <translation>Tag-Passwort entfernen</translation>
    </message>
    <message>
        <location filename="../src/core/openprinttagwrite.cpp" line="91"/>
        <source>Write OpenPrintTag tag</source>
        <translation>OpenPrintTag-Tag beschreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTigerTagFlow.cpp" line="54"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="283"/>
        <source>Overwrite tag</source>
        <translation>Tag überschreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTigerTagFlow.cpp" line="57"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="284"/>
        <source>Overwrite</source>
        <translation>Überschreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="116"/>
        <source>Cancelled; nothing written.</source>
        <translation>Abgebrochen; nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="196"/>
        <source>Lock tag permanently</source>
        <translation>Tag dauerhaft sperren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="161"/>
        <source>The tag is password-protected. Choose its password and try again.</source>
        <translation>Das Tag ist passwortgeschützt. Sein Passwort auswählen und erneut versuchen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="168"/>
        <source>The tag is set up anew. Its OpenPrintTag data stays, all other data on it is lost.</source>
        <translation>Das Tag wird neu eingerichtet. Seine OpenPrintTag-Daten bleiben erhalten, alle anderen Daten darauf gehen verloren.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="245"/>
        <source>It could not be saved which password the tag gets; nothing written.</source>
        <translation>Es ließ sich nicht speichern, welches Passwort das Tag bekommt; nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="320"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="621"/>
        <source>Get a random number</source>
        <translation>Zufallszahl holen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="321"/>
        <source>Send the password</source>
        <translation>Passwort senden</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="339"/>
        <source>Write a new password</source>
        <translation>Neues Passwort schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="355"/>
        <source>Read back</source>
        <translation>Zurücklesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="371"/>
        <source>Remove the page protection</source>
        <translation>Seitenschutz entfernen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="386"/>
        <source>Set AFI to 0</source>
        <translation>AFI auf 0 setzen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="388"/>
        <source>Set DSFID to 0</source>
        <translation>DSFID auf 0 setzen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="393"/>
        <source>Write block %1</source>
        <translation>Block %1 schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="416"/>
        <source>Protect blocks 0 to %1 against writing</source>
        <translation>Blöcke 0 bis %1 gegen Schreiben schützen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="418"/>
        <source>Check the page protection</source>
        <translation>Seitenschutz prüfen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="424"/>
        <source>Lock block %1</source>
        <translation>Block %1 sperren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="427"/>
        <source>Lock AFI</source>
        <translation>AFI sperren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="429"/>
        <source>Lock DSFID</source>
        <translation>DSFID sperren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="431"/>
        <source>Switch EAS off</source>
        <translation>EAS ausschalten</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="432"/>
        <source>Lock EAS</source>
        <translation>EAS sperren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="470"/>
        <source>Erasing the data</source>
        <translation>Löschen der Daten</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="584"/>
        <source>Block %1 and the following are not erased.</source>
        <extracomment>%1 = first block</extracomment>
        <translation>Block %1 und die folgenden sind nicht gelöscht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="757"/>
        <source>The old password of the tag could not be removed.</source>
        <translation>Das alte Passwort des Tags ließ sich nicht entfernen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="847"/>
        <source>The tag already holds this data; nothing written.</source>
        <translation>Das Tag enthält diese Daten schon; nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="848"/>
        <source>OpenPrintTag data written.</source>
        <translation>OpenPrintTag-Daten geschrieben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="456"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="240"/>
        <source>Keep the tag on the reader until writing is done.</source>
        <translation>Das Tag liegen lassen, bis das Schreiben fertig ist.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="581"/>
        <source>Block %1 and the following read back other data than written; write the tag again.</source>
        <extracomment>%1 = first block</extracomment>
        <translation>Block %1 und die folgenden lesen sich anders zurück als geschrieben; das Tag erneut beschreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="591"/>
        <source>The data is written, but the tag does not report the page protection.</source>
        <translation>Die Daten sind geschrieben, aber das Tag meldet den Seitenschutz nicht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="716"/>
        <source>The password does not fit; trying the next known one.</source>
        <translation>Das Passwort passt nicht; das nächste bekannte wird versucht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="732"/>
        <source>%1: left out, or the present value would stay for good.</source>
        <extracomment>%1 = step, e.g. &quot;Lock EAS&quot;</extracomment>
        <translation>%1: ausgelassen, sonst bliebe der jetzige Wert für immer.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="312"/>
        <source>Switch the RF field off</source>
        <translation>HF-Feld ausschalten</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="450"/>
        <source>The privacy and destroy passwords stay as they are; choose a password to change them.</source>
        <translation>Privacy- und Destroy-Passwort bleiben, wie sie sind; zum Ändern ein Passwort wählen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="758"/>
        <source>The privacy and destroy passwords could not be changed.</source>
        <translation>Privacy- und Destroy-Passwort konnten nicht geändert werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="764"/>
        <source>The password does not fit this tag.</source>
        <translation>Das Passwort passt nicht zu diesem Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="784"/>
        <source>%1 failed: %2</source>
        <extracomment>%1 = step, %2 = reason</extracomment>
        <translation>%1 fehlgeschlagen: %2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="58"/>
        <source>Preparing the tag stopped half way; run it again. %1</source>
        <translation>Vorbereiten des Tags auf halbem Weg abgebrochen; erneut ausführen. %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="282"/>
        <source>The tag holds other data (%1). It will be lost.</source>
        <extracomment>%1 = content</extracomment>
        <translation>Das Tag enthält andere Daten (%1). Sie gehen verloren.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="172"/>
        <source>Writing replaces all OpenPrintTag data on the tag. What the new data does not contain is lost.</source>
        <translation>Beim Schreiben werden alle OpenPrintTag-Daten auf dem Tag ersetzt. Was in den neuen Daten fehlt, geht verloren.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="193"/>
        <source>After writing, the material data can never be changed again. Only usage data such as the used weight stays writable. Continue?</source>
        <translation>Nach dem Schreiben lassen sich die Materialdaten nie wieder ändern. Nur Verbrauchsdaten wie das verbrauchte Gewicht bleiben änderbar. Fortfahren?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="464"/>
        <source>Checking the password</source>
        <translation>Passwort prüfen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="466"/>
        <source>Locking the tag</source>
        <translation>Tag sperren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="467"/>
        <source>Changing the protection</source>
        <translation>Schutz ändern</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="469"/>
        <source>Checking the data</source>
        <translation>Daten prüfen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="470"/>
        <source>Writing the data</source>
        <translation>Daten schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="742"/>
        <source>The tag refused (error %1).</source>
        <extracomment>%1 = error code of the tag, hex</extracomment>
        <translation>Das Tag hat abgelehnt (Fehler %1).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="795"/>
        <source>Preparing the tag failed; no data written. %1</source>
        <translation>Vorbereiten des Tags fehlgeschlagen; keine Daten geschrieben. %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="800"/>
        <source>Writing failed; the tag may be partly written, write it again. %1</source>
        <translation>Schreiben fehlgeschlagen; das Tag kann teilweise beschrieben sein, es erneut beschreiben. %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="808"/>
        <source>The data is written; the permanent lock stopped half way: %1</source>
        <translation>Die Daten sind geschrieben; das dauerhafte Sperren brach auf halbem Weg ab: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="63"/>
        <source>The data is written, the protection is not: %1 Write the tag again.</source>
        <translation>Die Daten sind geschrieben, der Schutz nicht: %1 Das Tag erneut beschreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="823"/>
        <source>Tag protected with password &quot;%1&quot; (saved).</source>
        <translation>Tag mit Passwort „%1“ geschützt (gespeichert).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="826"/>
        <source>Tag protected with password &quot;%1&quot;. It is not saved: write down its first 8 digits.</source>
        <translation>Tag mit Passwort „%1“ geschützt. Es ist nicht gespeichert: seine ersten 8 Ziffern notieren.</translation>
    </message>
</context>
<context>
    <name>OpenSpoolRead</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="38"/>
        <source>Identify tag</source>
        <translation>Tag erkennen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="40"/>
        <source>Checking the tag ... (place the tag on the reader)</source>
        <translation>Prüfe das Tag ... (Tag auf den Reader legen)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="61"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="137"/>
        <source>Locked for good.</source>
        <translation>Dauerhaft gesperrt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="67"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="148"/>
        <source>The tag holds no OpenSpool data.</source>
        <translation>Das Tag enthält keine OpenSpool-Daten.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="80"/>
        <source>Read OpenSpool tag</source>
        <translation>OpenSpool-Tag lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="101"/>
        <source>OpenSpool needs a MIFARE Classic tag with 1K or 4K.</source>
        <translation>OpenSpool braucht ein MIFARE-Classic-Tag mit 1K oder 4K.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="102"/>
        <source>OpenSpool needs an NTAG21x or a MIFARE Classic 1K/4K tag.</source>
        <translation>OpenSpool braucht ein NTAG21x- oder MIFARE-Classic-1K/4K-Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="159"/>
        <source>OpenSpool data read.</source>
        <translation>OpenSpool-Daten gelesen.</translation>
    </message>
</context>
<context>
    <name>OpenSpoolTab</name>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="55"/>
        <location filename="../src/ui/tigertagtab.cpp" line="140"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="23"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="905"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="1155"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="1228"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="18"/>
        <source>not set</source>
        <translation>nicht gesetzt</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="101"/>
        <source>Delete own color</source>
        <translation>Eigene Farbe löschen</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="80"/>
        <source>Tag readers choose the printer profile by it.</source>
        <translation>Danach wählen Tag-Leser das Druckerprofil.</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="83"/>
        <location filename="../src/ui/tigertagtab.cpp" line="155"/>
        <source>Brand</source>
        <translation>Marke</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="84"/>
        <location filename="../src/ui/tigertagtab.cpp" line="209"/>
        <source>Material</source>
        <translation>Material</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="85"/>
        <source>Filament type</source>
        <translation>Filamenttyp</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="91"/>
        <source>Color</source>
        <translation>Farbe</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="92"/>
        <source>Own color</source>
        <translation>Eigene Farbe</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="94"/>
        <source>Choose brand and material to see their colors.</source>
        <translation>Marke und Material auswählen, dann erscheinen ihre Farben.</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="108"/>
        <location filename="../src/ui/tigertagtab.cpp" line="183"/>
        <source>e.g. FF8800</source>
        <translation>z. B. FF8800</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="113"/>
        <source>Name of the color</source>
        <translation>Name der Farbe</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="114"/>
        <source>Color code</source>
        <translation>Farbcode</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="126"/>
        <location filename="../src/ui/tigertagtab.cpp" line="233"/>
        <source>optional</source>
        <translation>optional</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="128"/>
        <location filename="../src/ui/tigertagtab.cpp" line="213"/>
        <source>Nozzle temperature</source>
        <translation>Düsentemperatur</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="129"/>
        <source>Weight in g</source>
        <translation>Gewicht in g</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="130"/>
        <source>Diameter in mm</source>
        <translation>Durchmesser in mm</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="131"/>
        <source>Note</source>
        <translation>Notiz</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="143"/>
        <location filename="../src/ui/tigertagtab.cpp" line="246"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="395"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="415"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscQuestion.h" line="42"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="273"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdCloneMode.cpp" line="110"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="370"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="212"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="155"/>
        <source>Write tag</source>
        <translation>Tag beschreiben</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="145"/>
        <source>On NTAG215, NTAG216 or MIFARE Classic 1K/4K.</source>
        <translation>Auf NTAG215, NTAG216 oder MIFARE Classic 1K/4K.</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="146"/>
        <location filename="../src/ui/tigertagtab.cpp" line="249"/>
        <source>Read tag</source>
        <translation>Tag lesen</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="442"/>
        <source>The tag has fields of other programs. They stay when you write the same filament to it again: %1</source>
        <extracomment>%1 = names of fields</extracomment>
        <translation>Das Tag enthält Angaben anderer Programme. Sie bleiben erhalten, wenn du dasselbe Filament wieder darauf schreibst: %1</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="451"/>
        <source>A check changed the form; check it and write again.</source>
        <translation>Eine Prüfung hat das Formular geändert; bitte prüfen und erneut schreiben.</translation>
    </message>
    <message>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="100"/>
        <source>Saved password for this tag: &quot;%1&quot;.</source>
        <extracomment>%1 = name of the password</extracomment>
        <translation>Gespeichertes Passwort für dieses Tag: „%1“.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="342"/>
        <source>Too much data for %1.</source>
        <extracomment>%1 = list of tag types</extracomment>
        <translation>Zu viele Daten für %1.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="348"/>
        <source>Too much data for readers with OpenSpool&apos;s own firmware.</source>
        <translation>Zu viele Daten für Reader mit der Firmware von OpenSpool.</translation>
    </message>
    <message>
        <location filename="../src/ui/uihelpers.cpp" line="288"/>
        <source>Choose a color</source>
        <translation>Farbe wählen</translation>
    </message>
</context>
<context>
    <name>OpenSpoolWrite</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="209"/>
        <source>Choose or create a password first.</source>
        <translation>Erst ein Passwort auswählen oder anlegen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="343"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="851"/>
        <source>Lock tag permanently</source>
        <translation>Tag dauerhaft sperren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="331"/>
        <source>After writing, the tag is locked permanently and can never be changed again. Continue?</source>
        <translation>Nach dem Schreiben wird das Tag dauerhaft gesperrt und lässt sich nie wieder ändern. Fortfahren?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="375"/>
        <source>Cancelled.</source>
        <translation>Abgebrochen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="387"/>
        <source>Fields of other programs are left out: %1</source>
        <extracomment>%1 = names of fields</extracomment>
        <translation>Angaben anderer Programme entfallen: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="389"/>
        <source>Identify tag</source>
        <translation>Tag erkennen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="528"/>
        <source>The data is written and the tag is read-only from now on, but its lock could not be confirmed: %1 Analyse the tag to check it.</source>
        <extracomment>%1 = reason</extracomment>
        <translation>Die Daten sind geschrieben und das Tag ist ab jetzt schreibgeschützt, seine Sperre ließ sich aber nicht bestätigen: %1 Das Tag analysieren, um sie zu prüfen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="536"/>
        <source>The data is written and the tag is read-only from now on, but its lock could not be confirmed: %1 Write the same data with the permanent lock again to finish it. If it is then refused as locked, the lock is complete.</source>
        <extracomment>%1 = reason</extracomment>
        <translation>Die Daten sind geschrieben und das Tag ist ab jetzt schreibgeschützt, aber seine Sperre ließ sich nicht bestätigen: %1 Dieselben Daten noch einmal mit Dauersperre schreiben, um sie abzuschließen. Wird das dann als gesperrt abgelehnt, ist die Sperre vollständig.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="550"/>
        <source>The data is written, but the tag left while it was locked: %1 It may be locked partly or completely. Write the same data with the permanent lock again to finish it. If it is then refused as locked, the lock is complete.</source>
        <extracomment>%1 = reason</extracomment>
        <translation>Die Daten sind geschrieben, aber das Tag wurde während des Sperrens entfernt: %1 Es ist vielleicht teilweise oder ganz gesperrt. Dieselben Daten noch einmal mit der dauerhaften Sperre schreiben, um sie zu vollenden. Wird das Tag dann als gesperrt abgelehnt, ist die Sperre vollständig.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="606"/>
        <source>OpenSpool needs a MIFARE Classic tag with 1K or 4K.</source>
        <translation>OpenSpool braucht ein MIFARE-Classic-Tag mit 1K oder 4K.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="807"/>
        <source>The password does not fit this tag; nothing written.</source>
        <translation>Das Passwort passt nicht zu diesem Tag; nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="514"/>
        <source>Writing failed. The tag may be partly written; write it again.</source>
        <translation>Schreiben fehlgeschlagen. Das Tag ist eventuell nur teilweise beschrieben; erneut schreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="335"/>
        <source>This is a magic tag: its UID can still be changed after locking.</source>
        <translation>Das ist ein Magic-Tag: Seine UID lässt sich auch nach dem Sperren noch ändern.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="506"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="727"/>
        <source>OpenSpool data written.</source>
        <translation>OpenSpool-Daten geschrieben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="568"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="740"/>
        <source>Tag locked permanently.</source>
        <translation>Tag dauerhaft gesperrt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="843"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="569"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="725"/>
        <source>Password protection removed from the tag.</source>
        <translation>Passwortschutz vom Tag entfernt.</translation>
    </message>
    <message>
        <location filename="../src/core/openspoolwrite.cpp" line="68"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="592"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="820"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="855"/>
        <source>Remove tag password</source>
        <translation>Tag-Passwort entfernen</translation>
    </message>
    <message>
        <location filename="../src/core/openspoolwrite.cpp" line="68"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="593"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="835"/>
        <source>Write OpenSpool tag</source>
        <translation>OpenSpool-Tag schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="599"/>
        <source>Note: this tag has a 7-byte UID. OpenSpool&apos;s firmware reads such MIFARE Classic tags only if it is built with ESPHome 2026.10.0 or newer.</source>
        <translation>Hinweis: Dieses Tag hat eine 7-Byte-UID. Die OpenSpool-Firmware liest solche MIFARE-Classic-Tags nur, wenn sie mit ESPHome 2026.10.0 oder neuer gebaut ist.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="607"/>
        <source>OpenSpool needs an NTAG21x or a MIFARE Classic 1K/4K tag.</source>
        <translation>OpenSpool braucht ein NTAG21x- oder MIFARE-Classic-1K/4K-Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="741"/>
        <source>Data sectors locked permanently. The directory (MAD) is not locked: its key B is not known.</source>
        <translation>Datensektoren dauerhaft gesperrt. Das Verzeichnis (MAD) ist nicht gesperrt: Sein Schlüssel B ist nicht bekannt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="802"/>
        <source>The tag is password-protected. Choose its password and try again.</source>
        <translation>Das Tag ist passwortgeschützt. Sein Passwort auswählen und erneut versuchen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="681"/>
        <source>Protect tag with password</source>
        <translation>Tag mit Passwort schützen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="718"/>
        <source>Password removed. The directory of the tag could not be changed and keeps its key.</source>
        <translation>Passwort entfernt. Das Verzeichnis des Tags ließ sich nicht ändern und behält seinen Schlüssel.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="812"/>
        <source>It could not be saved which password the tag gets; nothing written.</source>
        <translation>Es ließ sich nicht speichern, welches Passwort das Tag bekommt; nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="869"/>
        <source>Tag protected with password &quot;%1&quot; (saved).</source>
        <translation>Tag mit Passwort „%1“ geschützt (gespeichert).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="872"/>
        <source>Tag protected with password &quot;%1&quot;. It is not saved: write down all 12 digits.</source>
        <translation>Tag mit Passwort „%1“ geschützt. Es ist nicht gespeichert: alle 12 Ziffern aufschreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="880"/>
        <source>The data is written, but locking stopped half way: %1 The tag is read-only from now on, but its lock is not complete. Write the same data with the permanent lock again to finish it.</source>
        <extracomment>%1 = reason</extracomment>
        <translation>Die Daten sind geschrieben, aber das Sperren brach auf halbem Weg ab: %1 Das Tag ist ab jetzt schreibgeschützt, seine Sperre ist aber nicht vollständig. Dieselben Daten noch einmal mit der dauerhaften Sperre schreiben, um sie zu vollenden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="891"/>
        <source>The data is written, but the protection could not be changed: %1</source>
        <extracomment>%1 = reason</extracomment>
        <translation>Die Daten sind geschrieben, aber der Schutz konnte nicht geändert werden: %1</translation>
    </message>
</context>
<context>
    <name>OptLabel</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="678"/>
        <source>Brand</source>
        <translation>Marke</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="679"/>
        <source>Material name</source>
        <translation>Materialname</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="680"/>
        <source>Color code</source>
        <translation>Farbcode</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="681"/>
        <source>Material class</source>
        <translation>Materialklasse</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="682"/>
        <source>Material type</source>
        <translation>Materialtyp</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="683"/>
        <source>Material properties</source>
        <translation>Materialeigenschaften</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="684"/>
        <source>Nozzle temperature (min)</source>
        <translation>Düsentemperatur (min.)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="685"/>
        <source>Nozzle temperature (max)</source>
        <translation>Düsentemperatur (max.)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="686"/>
        <source>Preheat temperature</source>
        <translation>Vorheiztemperatur</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="687"/>
        <source>Bed temperature (min)</source>
        <translation>Betttemperatur (min.)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="688"/>
        <source>Bed temperature (max)</source>
        <translation>Betttemperatur (max.)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="689"/>
        <source>Density</source>
        <translation>Dichte</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="690"/>
        <source>Diameter</source>
        <translation>Durchmesser</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="691"/>
        <source>Net weight (nominal)</source>
        <translation>Nettogewicht (Nennwert)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="692"/>
        <source>Net weight (actual)</source>
        <translation>Nettogewicht (tatsächlich)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="693"/>
        <source>Length (nominal)</source>
        <translation>Länge (Nennwert)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="694"/>
        <source>Length (actual)</source>
        <translation>Länge (tatsächlich)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="695"/>
        <source>Empty spool</source>
        <translation>Leere Spule</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="696"/>
        <source>GTIN</source>
        <translation>GTIN</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="697"/>
        <source>Manufactured</source>
        <translation>Hergestellt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="699"/>
        <source>Spool UUID</source>
        <translation>UUID der Spule</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="700"/>
        <source>Package UUID</source>
        <translation>UUID der Packung</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="701"/>
        <source>Material UUID</source>
        <translation>UUID des Materials</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="702"/>
        <source>Brand UUID</source>
        <translation>UUID der Marke</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="703"/>
        <source>Spool ID of the brand</source>
        <translation>Spulennummer der Marke</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="704"/>
        <source>Package ID of the brand</source>
        <translation>Packungsnummer der Marke</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="705"/>
        <source>Material ID of the brand</source>
        <translation>Materialnummer der Marke</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="706"/>
        <source>Material abbreviation</source>
        <translation>Materialkürzel</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="707"/>
        <source>Write protection</source>
        <translation>Schreibschutz</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="708"/>
        <source>Country of origin</source>
        <translation>Herkunftsland</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="709"/>
        <source>Expiration date</source>
        <translation>Haltbar bis</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="710"/>
        <source>Color (L*a*b*)</source>
        <translation>Farbe (L*a*b*)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="711"/>
        <source>Color (RAL)</source>
        <translation>Farbe (RAL)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="712"/>
        <source>Secondary color 1</source>
        <translation>Weitere Farbe 1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="713"/>
        <source>Secondary color 2</source>
        <translation>Weitere Farbe 2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="714"/>
        <source>Secondary color 3</source>
        <translation>Weitere Farbe 3</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="715"/>
        <source>Secondary color 4</source>
        <translation>Weitere Farbe 4</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="716"/>
        <source>Secondary color 5</source>
        <translation>Weitere Farbe 5</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="717"/>
        <source>Transmission distance (TD)</source>
        <translation>Lichtdurchlass (TD)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="718"/>
        <source>Certifications</source>
        <translation>Zertifizierungen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="719"/>
        <source>Hardness (Shore A)</source>
        <translation>Härte (Shore A)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="720"/>
        <source>Hardness (Shore D)</source>
        <translation>Härte (Shore D)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="721"/>
        <source>Nozzle diameter (min)</source>
        <translation>Düsendurchmesser (min.)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="722"/>
        <source>Chamber temperature (min)</source>
        <translation>Kammertemperatur (min.)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="723"/>
        <source>Chamber temperature (max)</source>
        <translation>Kammertemperatur (max.)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="724"/>
        <source>Chamber temperature</source>
        <translation>Kammertemperatur</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="725"/>
        <source>Spool width</source>
        <translation>Spulenbreite</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="726"/>
        <source>Spool outer diameter</source>
        <translation>Außendurchmesser der Spule</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="727"/>
        <source>Spool inner diameter</source>
        <translation>Innendurchmesser der Spule</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="728"/>
        <source>Spool hole diameter</source>
        <translation>Lochdurchmesser der Spule</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="729"/>
        <source>Viscosity at 18 °C</source>
        <translation>Viskosität bei 18 °C</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="730"/>
        <source>Viscosity at 25 °C</source>
        <translation>Viskosität bei 25 °C</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="731"/>
        <source>Viscosity at 40 °C</source>
        <translation>Viskosität bei 40 °C</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="732"/>
        <source>Viscosity at 60 °C</source>
        <translation>Viskosität bei 60 °C</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="733"/>
        <source>Container volume</source>
        <translation>Behältervolumen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="734"/>
        <source>Curing wavelength</source>
        <translation>Wellenlänge zum Aushärten</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="735"/>
        <source>Drying temperature</source>
        <translation>Trocknungstemperatur</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="736"/>
        <source>Drying time</source>
        <translation>Trocknungszeit</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="737"/>
        <source>Workgroup</source>
        <translation>Arbeitsgruppe</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="738"/>
        <source>User of the general purpose range</source>
        <translation>Nutzer des freien Bereichs</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="739"/>
        <source>Last stirred</source>
        <translation>Zuletzt gerührt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="740"/>
        <source>Storage location</source>
        <translation>Lagerort</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="741"/>
        <source>Purchased</source>
        <translation>Gekauft</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="742"/>
        <source>Purchase price</source>
        <translation>Kaufpreis</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="743"/>
        <source>Purchase currency</source>
        <translation>Währung des Kaufpreises</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="745"/>
        <source>Used</source>
        <translation>Verbraucht</translation>
    </message>
</context>
<context>
    <name>OsdHttp</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/port/OsdHttp.cpp" line="138"/>
        <source>connection refused</source>
        <translation>Verbindung abgelehnt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="33"/>
        <source>computer not reachable</source>
        <translation>Rechner nicht erreichbar</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/port/OsdHttp.cpp" line="143"/>
        <source>no connection (code %1)</source>
        <translation>keine Verbindung (Code %1)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/port/OsdHttp.cpp" line="150"/>
        <source>its certificate is not trusted. With an authority of your own, save its certificate as %1 on the microSD card</source>
        <translation>sein Zertifikat ist nicht vertrauenswürdig. Bei einer eigenen Zertifizierungsstelle deren Zertifikat als %1 auf der microSD-Karte speichern</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/port/OsdHttp.cpp" line="153"/>
        <source>its certificate is for another address or not accepted</source>
        <translation>sein Zertifikat gilt für eine andere Adresse oder wird nicht akzeptiert</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="35"/>
        <source>no encrypted connection (code %1)</source>
        <translation>keine verschlüsselte Verbindung (Code %1)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="31"/>
        <source>host not found</source>
        <translation>Rechner nicht gefunden</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/port/OsdHttp.cpp" line="276"/>
        <source>the file %1 on the microSD card is not a certificate</source>
        <translation>die Datei %1 auf der microSD-Karte ist kein Zertifikat</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="41"/>
        <source>out of memory</source>
        <translation>zu wenig Speicher</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="43"/>
        <source>connection lost</source>
        <translation>Verbindung abgebrochen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="45"/>
        <source>the server sends the download on too often or to an unsafe address</source>
        <translation>der Server leitet den Download zu oft oder zu einer unsicheren Adresse weiter</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="39"/>
        <source>no answer</source>
        <translation>keine Antwort</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="37"/>
        <source>no answer within %1 seconds</source>
        <translation>keine Antwort innerhalb von %1 Sekunden</translation>
    </message>
</context>
<context>
    <name>OsdMode</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdCloneMode.cpp" line="25"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="120"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="235"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="336"/>
        <source>Write</source>
        <translation>Schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="160"/>
        <source>The keys saved for tag %1 do not belong to its UID; a clone of it could not be checked.</source>
        <extracomment>%1 = UID</extracomment>
        <translation>Die zu Tag %1 gespeicherten Schlüssel gehören nicht zu seiner UID; ein Klon davon ließe sich nicht prüfen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="414"/>
        <source>Tag is not empty</source>
        <translation>Tag ist nicht leer</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="439"/>
        <source>The clone replaces all data and the UID of tag %1.</source>
        <extracomment>%1 = UID</extracomment>
        <translation>Der Klon ersetzt alle Daten und die UID von Tag %1.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdCloneMode.cpp" line="53"/>
        <source>The tag of the stopped clone may already have this UID. Go back and write again: this tag then gets another one.</source>
        <translation>Das Tag des abgebrochenen Klons hat diese UID vielleicht schon. Zurückgehen und neu schreiben: Dieses Tag bekommt dann eine andere.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdCloneMode.cpp" line="104"/>
        <source>A FUID tag takes the UID only once: it keeps UID %1 for good.

Do not swap the tag now.</source>
        <extracomment>%1 = UID</extracomment>
        <translation>Ein FUID-Tag nimmt die UID nur einmal an: Es behält UID %1 für immer.

Das Tag jetzt nicht tauschen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="396"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="475"/>
        <source>I know that the tag keeps this UID for good.</source>
        <translation>Mir ist klar, dass das Tag diese UID für immer behält.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="199"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscQuestion.h" line="48"/>
        <source>Write and lock</source>
        <translation>Schreiben und sperren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscQuestion.h" line="49"/>
        <source>I know that this tag can never be changed again.</source>
        <translation>Mir ist klar, dass sich dieses Tag nie wieder ändern lässt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdOpenPasswords.h" line="93"/>
        <source>The tag refused the saved password “%1”. It counts wrong passwords and locks itself for good after too many of them.</source>
        <translation>Das Tag hat das gespeicherte Passwort „%1“ abgelehnt. Es zählt falsche Passwörter und sperrt sich nach zu vielen endgültig.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdOpenPasswords.h" line="96"/>
        <source>The next try uses “%1”.</source>
        <translation>Der nächste Versuch nimmt „%1“.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscQuestion.h" line="36"/>
        <source>This tag is not formatted yet. Writing formats it; this cannot be undone.</source>
        <translation>Dieses Tag ist noch nicht formatiert. Beim Schreiben wird es formatiert; das lässt sich nicht rückgängig machen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscQuestion.h" line="41"/>
        <source>Format tag</source>
        <translation>Tag formatieren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscQuestion.h" line="42"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="159"/>
        <source>I know that this cannot be undone.</source>
        <translation>Mir ist klar, dass sich das nicht rückgängig machen lässt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="270"/>
        <source>The password “%1” protects this tag. Write protection is set to none: writing removes the password, then anyone can change the tag.</source>
        <translation>Das Passwort „%1“ schützt dieses Tag. Als Schreibschutz ist „keiner“ gewählt: Beim Schreiben wird das Passwort entfernt, danach kann jeder das Tag ändern.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="272"/>
        <source>Remove password?</source>
        <translation>Passwort entfernen?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdOpenPasswords.h" line="68"/>
        <source>This password is not saved in the device.</source>
        <translation>Dieses Passwort ist nicht im Gerät gespeichert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdOpenPasswords.h" line="75"/>
        <source>Only this device has the password “%1”. Export it in the settings.</source>
        <translation>Nur dieses Gerät kennt das Passwort „%1“. In den Einstellungen exportieren.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="268"/>
        <source>A password protects this tag. Write protection is set to none: writing removes the password, then anyone can change the tag.</source>
        <translation>Ein Passwort schützt dieses Tag. Als Schreibschutz ist „keiner“ gewählt: Beim Schreiben wird das Passwort entfernt, danach kann jeder das Tag ändern.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="174"/>
        <source>Replace data</source>
        <translation>Daten ersetzen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="177"/>
        <source>Replace</source>
        <translation>Ersetzen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="845"/>
        <source>The data on the tag is now locked permanently.</source>
        <translation>Die Daten auf dem Tag sind jetzt dauerhaft gesperrt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="175"/>
        <source>In front of the OpenPrintTag data the tag holds other data; it stays.</source>
        <translation>Vor den OpenPrintTag-Daten stehen andere Daten auf dem Tag; sie bleiben erhalten.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="200"/>
        <source>I know that this data can never be changed again.</source>
        <translation>Mir ist klar, dass sich diese Daten nie wieder ändern lassen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="197"/>
        <source>In front of the OpenPrintTag data the tag holds other data; it stays and is locked too.</source>
        <translation>Vor den OpenPrintTag-Daten stehen andere Daten auf dem Tag; sie bleiben erhalten und werden mitgesperrt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdDumps.h" line="94"/>
        <source>No microSD card found. Insert a card formatted with FAT32.</source>
        <translation>Keine microSD-Karte gefunden. Eine mit FAT32 formatierte Karte einlegen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdDumps.h" line="96"/>
        <source>The microSD card cannot be read. This device needs FAT32; cards over 32 GB come with exFAT.</source>
        <translation>Die microSD-Karte ist nicht lesbar. Dieses Gerät braucht FAT32; Karten über 32 GB haben ab Werk exFAT.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="392"/>
        <source>Save</source>
        <translation>Speichern</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="429"/>
        <source>Sectors %1 could not be read; the scan was not saved.</source>
        <translation>Sektoren %1 nicht lesbar; der Scan wurde nicht gespeichert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="443"/>
        <source>The microSD card is full; the scan was not saved.</source>
        <translation>Die microSD-Karte ist voll; der Scan wurde nicht gespeichert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="441"/>
        <source>Saved under &quot;Own scans&quot;.</source>
        <translation>Unter „Eigene Scans“ gespeichert.</translation>
    </message>
</context>
<context>
    <name>OsdPasswords</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdPasswordFiles.cpp" line="30"/>
        <source>This file is for a computer; the device has too little memory for it. Export the passwords in OmniSpool again, for the display device.</source>
        <translation>Diese Datei ist für einen Computer; das Gerät hat dafür zu wenig Speicher. Die Passwörter in OmniSpool neu exportieren, für das Display-Gerät.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdPasswordFiles.cpp" line="62"/>
        <source>The folder %1 cannot be read.</source>
        <translation>Der Ordner %1 ist nicht lesbar.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdPasswordFiles.cpp" line="96"/>
        <source>The device is still busy. Try again in some seconds.</source>
        <translation>Das Gerät ist noch beschäftigt. In einigen Sekunden erneut versuchen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdPasswordFiles.cpp" line="114"/>
        <source>Not enough free memory. Restart the device and try again.</source>
        <translation>Nicht genug freier Speicher. Gerät neu starten und erneut versuchen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdPasswordFiles.cpp" line="131"/>
        <source>The file %1 cannot be read.</source>
        <translation>Die Datei %1 ist nicht lesbar.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdPasswordFiles.cpp" line="173"/>
        <source>The passwords of this file do not fit into the device; none was imported.</source>
        <translation>Die Passwörter dieser Datei passen nicht in das Gerät; keines wurde importiert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdPasswordFiles.cpp" line="179"/>
        <source>New passwords: %1, %2 of them renamed</source>
        <translation>Neue Passwörter: %1, davon %2 umbenannt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdPasswordFiles.cpp" line="180"/>
        <source>New passwords: %1</source>
        <translation>Neue Passwörter: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdPasswordFiles.cpp" line="247"/>
        <source>Exported passwords: %1</source>
        <translation>Exportierte Passwörter: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdPasswordFiles.cpp" line="249"/>
        <source>The microSD card is full; nothing was exported.</source>
        <translation>Die microSD-Karte ist voll; nichts wurde exportiert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdPasswordFiles.cpp" line="251"/>
        <source>The file could not be saved on the microSD card.</source>
        <translation>Die Datei konnte nicht auf der microSD-Karte gespeichert werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdPasswords.cpp" line="421"/>
        <source>This microSD card has another key than the saved tag passwords. Insert the right card.</source>
        <translation>Diese microSD-Karte enthält einen anderen Schlüssel als den der gespeicherten Tag-Passwörter. Die richtige Karte einlegen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdPasswords.cpp" line="424"/>
        <source>This microSD card does not have the key of the saved tag passwords. Insert the right card, or copy your key file to %1.</source>
        <translation>Diese microSD-Karte enthält nicht den Schlüssel der gespeicherten Tag-Passwörter. Die richtige Karte einlegen oder die eigene Schlüsseldatei nach %1 kopieren.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdPasswords.cpp" line="427"/>
        <source>The saved tag passwords are damaged.</source>
        <translation>Die gespeicherten Tag-Passwörter sind beschädigt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdPasswords.cpp" line="429"/>
        <source>The tag passwords could not be saved in the device.</source>
        <translation>Die Tag-Passwörter konnten nicht im Gerät gespeichert werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdPasswords.cpp" line="431"/>
        <source>The device has no more room for tag passwords. Delete some you do not need.</source>
        <translation>Das Gerät hat keinen Platz mehr für Tag-Passwörter. Nicht mehr gebrauchte löschen.</translation>
    </message>
</context>
<context>
    <name>OsdSecrets</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSecrets.cpp" line="287"/>
        <source>This microSD card does not have the key of the saved password. Insert the right card or enter the password again.</source>
        <translation>Diese microSD-Karte enthält nicht den Schlüssel des gespeicherten Passworts. Die richtige Karte einlegen oder das Passwort neu eingeben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSecrets.cpp" line="290"/>
        <source>The key file %1 cannot be read. Restore it from your copy.</source>
        <translation>Die Schlüsseldatei %1 ist nicht lesbar. Bitte aus der Kopie wiederherstellen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSecrets.cpp" line="292"/>
        <source>The microSD card could not be read. Try again.</source>
        <translation>Die microSD-Karte konnte nicht gelesen werden. Erneut versuchen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSecrets.cpp" line="294"/>
        <source>Saved by a newer firmware.</source>
        <translation>Von einer neueren Firmware gespeichert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSecrets.cpp" line="296"/>
        <source>The saved password is damaged. Enter it again.</source>
        <translation>Das gespeicherte Passwort ist beschädigt. Bitte neu eingeben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSecrets.cpp" line="298"/>
        <source>The key could not be saved on the microSD card.</source>
        <translation>Der Schlüssel konnte nicht auf der microSD-Karte gespeichert werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSecrets.cpp" line="300"/>
        <source>No secure random numbers. Restart the device and try again.</source>
        <translation>Keine sicheren Zufallszahlen. Gerät neu starten und erneut versuchen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSecrets.cpp" line="303"/>
        <source>The password could not be saved in the device.</source>
        <translation>Das Passwort konnte nicht im Gerät gespeichert werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSecrets.cpp" line="305"/>
        <source>The memory of the device cannot be read. Restart the device.</source>
        <translation>Der Speicher des Geräts ist nicht lesbar. Gerät neu starten.</translation>
    </message>
</context>
<context>
    <name>OsdSession</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSession.cpp" line="334"/>
        <source>A password protects the tag, and it counts wrong ones. The saved password is only tried when writing or resetting.</source>
        <translation>Ein Passwort schützt das Tag, und es zählt falsche Passwörter. Das gespeicherte wird erst beim Schreiben oder Zurücksetzen versucht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdArbiter.h" line="11"/>
        <source>The PC is using the reader. Try again when it is done.</source>
        <translation>Der PC benutzt den Reader. Erneut versuchen, wenn er fertig ist.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdCard.cpp" line="48"/>
        <source>Protected by Bambu Lab.</source>
        <translation>Von Bambu Lab geschützt.</translation>
    </message>
</context>
<context>
    <name>OsdSpoolman</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSpoolman.cpp" line="25"/>
        <source>The saved server needs the microSD card with its key. Insert the card and try again.</source>
        <translation>Der gespeicherte Server braucht die microSD-Karte mit seinem Schlüssel. Karte einlegen und erneut versuchen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSpoolman.cpp" line="444"/>
        <source>The certificate file %1 cannot be read. It may have up to 8 KB.</source>
        <translation>Die Zertifikatsdatei %1 lässt sich nicht lesen. Sie darf höchstens 8 KB haben.</translation>
    </message>
</context>
<context>
    <name>OsdTiger</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdDatabases.cpp" line="82"/>
        <source>The microSD card is full.</source>
        <translation>Die microSD-Karte ist voll.</translation>
    </message>
</context>
<context>
    <name>OsdUi</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="22"/>
        <source>Never</source>
        <translation>Nie</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="24"/>
        <source>%1 s</source>
        <translation>%1 s</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="25"/>
        <source>%1 min</source>
        <translation>%1 min</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="49"/>
        <source>Empty tag</source>
        <translation>Leeres Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="53"/>
        <source>Other NDEF data</source>
        <translation>Andere NDEF-Daten</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="57"/>
        <source>Partly erased tag</source>
        <translation>Teilweise gelöschtes Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="63"/>
        <source>Unknown content</source>
        <translation>Unbekannter Inhalt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="511"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="668"/>
        <source>Looking for the reader</source>
        <translation>Suche den Reader</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="514"/>
        <source>No reader</source>
        <translation>Kein Reader</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="389"/>
        <source>no tag</source>
        <translation>kein Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="671"/>
        <source>No reader found</source>
        <translation>Kein Reader gefunden</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="517"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="676"/>
        <source>The PC is using the reader</source>
        <translation>Der PC benutzt den Reader</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="738"/>
        <source>fits</source>
        <translation>passt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="738"/>
        <source>does not fit</source>
        <translation>passt nicht</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="983"/>
        <source>Write OpenSpool</source>
        <translation>OpenSpool schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="520"/>
        <source>Reader ready</source>
        <translation>Reader bereit</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="622"/>
        <source>Reset</source>
        <translation>Zurücksetzen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="987"/>
        <source>Write OpenPrintTag</source>
        <translation>OpenPrintTag schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="989"/>
        <source>Write TigerTag</source>
        <translation>TigerTag schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="672"/>
        <source>Connect one or check its wiring.</source>
        <translation>Einen anschließen oder Verdrahtung prüfen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="681"/>
        <source>Place a tag on the reader</source>
        <translation>Tag auf den Reader legen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="684"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="1163"/>
        <source>Reading the tag</source>
        <translation>Lese das Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="690"/>
        <source>The tag could not be read</source>
        <translation>Tag nicht lesbar</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="721"/>
        <source>no longer on the reader</source>
        <translation>nicht mehr aufgelegt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="754"/>
        <source>All modes are turned off in the settings.</source>
        <translation>In den Einstellungen sind alle Modi ausgeschaltet.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="755"/>
        <source>This reader does not support the modes that are turned on.</source>
        <translation>Dieser Reader unterstützt die eingeschalteten Modi nicht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="838"/>
        <source>Tag</source>
        <translation>Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="842"/>
        <source>No longer on the reader</source>
        <translation>Nicht mehr aufgelegt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="851"/>
        <source>To a new tag</source>
        <extracomment>button: its values onto another tag</extracomment>
        <translation>Auf neues Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="856"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="847"/>
        <source>New spool</source>
        <extracomment>button and title: adds it in Spoolman</extracomment>
        <translation>Neue Spule</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="865"/>
        <source>Warning</source>
        <translation>Warnung</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="869"/>
        <source>Reset not possible</source>
        <translation>Zurücksetzen nicht möglich</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="874"/>
        <source>Chip</source>
        <translation>Chip</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="877"/>
        <source>Content</source>
        <translation>Inhalt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="878"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="454"/>
        <source>Details</source>
        <translation>Einzelheiten</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="880"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="115"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="438"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="123"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="327"/>
        <source>Material</source>
        <translation>Material</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="883"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="166"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="475"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="625"/>
        <source>Color</source>
        <translation>Farbe</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="884"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="469"/>
        <source>Nozzle temperature</source>
        <translation>Düsentemperatur</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="885"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="196"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="791"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="139"/>
        <source>Diameter</source>
        <translation>Durchmesser</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="887"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="193"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="753"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="779"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="904"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="1021"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="134"/>
        <source>Weight</source>
        <translation>Gewicht</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="922"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="294"/>
        <source>Settings</source>
        <translation>Einstellungen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="926"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="292"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="93"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="163"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="230"/>
        <source>Wi-Fi</source>
        <translation>WLAN</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="933"/>
        <source>Saved server</source>
        <translation>Gespeicherter Server</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="939"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="94"/>
        <source>Tag passwords</source>
        <extracomment>tag passwords</extracomment>
        <translation>Tag-Passwörter</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="940"/>
        <source>saved</source>
        <translation>gespeichert</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="940"/>
        <source>none saved</source>
        <translation>keine</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="951"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="1001"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiDatabases.cpp" line="143"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiDatabases.cpp" line="161"/>
        <source>Start screen</source>
        <translation>Startseite</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="953"/>
        <source>%1 of %2</source>
        <extracomment>modes on the start screen: 2 of 5</extracomment>
        <translation>%1 von %2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="956"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="1022"/>
        <source>Brightness</source>
        <translation>Helligkeit</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="959"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="1036"/>
        <source>Display off after</source>
        <translation>Display aus nach</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="963"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSounds.cpp" line="48"/>
        <source>Tones</source>
        <translation>Töne</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="966"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="1051"/>
        <source>Language</source>
        <translation>Sprache</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="1158"/>
        <source>Place another tag</source>
        <translation>Anderes Tag auflegen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="1159"/>
        <source>Place the tag</source>
        <translation>Tag auflegen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="1160"/>
        <source>Hold the tag to the reader again</source>
        <translation>Tag wieder an den Reader halten</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="1161"/>
        <source>Writing</source>
        <translation>Schreibe</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="1162"/>
        <source>Checking the tag</source>
        <translation>Prüfe das Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="1169"/>
        <source>The tag the values come from is still on the reader.</source>
        <translation>Auf dem Reader liegt noch das Tag, von dem die Werte stammen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="1180"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="1235"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiDatabases.cpp" line="145"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="850"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="914"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="1089"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="106"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="115"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="120"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="253"/>
        <source>Cancel</source>
        <translation>Abbrechen</translation>
    </message>
    <message>
        <location filename="../src/ui/widgets.cpp" line="277"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="1190"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="454"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="590"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="1064"/>
        <source>Done</source>
        <translation>Fertig</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="1192"/>
        <source>Clone this tag</source>
        <translation>Dieses Tag klonen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="1201"/>
        <source>Next tag</source>
        <translation>Nächstes Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="1207"/>
        <source>Nothing written</source>
        <translation>Nichts geschrieben</translation>
    </message>
    <message>
        <location filename="../src/ui/widgets.cpp" line="278"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="1206"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="455"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="288"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="1065"/>
        <source>Not done</source>
        <translation>Nicht erledigt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="879"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="173"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="382"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="402"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="566"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="121"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="208"/>
        <source>Brand</source>
        <translation>Marke</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="847"/>
        <source>Save scan</source>
        <translation>Scan speichern</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="945"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiDatabases.cpp" line="119"/>
        <source>Databases</source>
        <translation>Datenbanken</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="991"/>
        <source>Write Bambu Lab</source>
        <translation>Bambu Lab schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="1195"/>
        <source>Link to %1</source>
        <extracomment>the tag just written; %1 = &quot;spool #17&quot;</extracomment>
        <translation>Mit %1 verknüpfen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="1208"/>
        <source>Not saved</source>
        <translation>Nicht gespeichert</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="1214"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="477"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="618"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="867"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="1093"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="253"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="261"/>
        <source>Back</source>
        <translation>Zurück</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="1218"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="102"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="338"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="113"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="213"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="292"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="319"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSetup.cpp" line="120"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="296"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="619"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="1095"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="129"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="265"/>
        <source>Try again</source>
        <translation>Erneut versuchen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="1235"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="144"/>
        <source>No</source>
        <translation>Nein</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="1238"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="144"/>
        <source>Yes</source>
        <translation>Ja</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="134"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="887"/>
        <source>Choose filament</source>
        <translation>Filament wählen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="175"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="591"/>
        <source>Filament type</source>
        <translation>Filamenttyp</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="180"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="696"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="126"/>
        <source>Nozzle temp.</source>
        <extracomment>short: a range like 190–230 °C stands beside it</extracomment>
        <translation>Düsentemperatur</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="187"/>
        <source>“%1”</source>
        <extracomment>%1 = name of a password</extracomment>
        <translation>„%1“</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="872"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="188"/>
        <source>permanent</source>
        <translation>dauerhaft</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="189"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="464"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="735"/>
        <source>none</source>
        <translation>keiner</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="199"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="660"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="468"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="142"/>
        <source>Color code</source>
        <translation>Farbcode</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="73"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="204"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="682"/>
        <source>Color name</source>
        <translation>Farbname</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="233"/>
        <source>Without a filament type, the material is not on the tag.</source>
        <translation>Ohne Filamenttyp steht das Material nicht auf dem Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="246"/>
        <source>Not for the tag on the reader:</source>
        <translation>Nicht für das Tag auf dem Reader:</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="397"/>
        <source>last used</source>
        <translation>zuletzt benutzt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="394"/>
        <source>Other brand ...</source>
        <translation>Andere Marke ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="462"/>
        <source>Other color ...</source>
        <translation>Andere Farbe ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="514"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="522"/>
        <source>Search</source>
        <translation>Suchen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="567"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="683"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="253"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="773"/>
        <source>Name</source>
        <translation>Name</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="634"/>
        <source>Black</source>
        <translation>Schwarz</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="634"/>
        <source>White</source>
        <translation>Weiß</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="635"/>
        <source>Grey</source>
        <translation>Grau</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="635"/>
        <source>Silver</source>
        <translation>Silber</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="636"/>
        <source>Red</source>
        <translation>Rot</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="636"/>
        <source>Orange</source>
        <translation>Orange</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="637"/>
        <source>Yellow</source>
        <translation>Gelb</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="637"/>
        <source>Green</source>
        <translation>Grün</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="638"/>
        <source>Blue</source>
        <translation>Blau</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="638"/>
        <source>Purple</source>
        <translation>Violett</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="639"/>
        <source>Pink</source>
        <translation>Pink</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="639"/>
        <source>Brown</source>
        <translation>Braun</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="652"/>
        <source>Other color (hex code)</source>
        <translation>Andere Farbe (Hex-Code)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="702"/>
        <source>from</source>
        <translation>von</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="703"/>
        <source>to</source>
        <translation>bis</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="772"/>
        <source>Other weight ...</source>
        <translation>Anderes Gewicht ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="780"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="1022"/>
        <source>Grams without the spool</source>
        <translation>Gramm ohne Spule</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="26"/>
        <source>Save this server?</source>
        <translation>Server speichern?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="28"/>
        <source>The key for it is saved on the microSD card: %1. Copy this file to a safe place; without it, saved passwords are lost.

Without the card, the server is not known after a restart. Anyone who has the device and the card can read the password.</source>
        <extracomment>%1 = file on the microSD card</extracomment>
        <translation>Der Schlüssel dafür kommt auf die microSD-Karte: %1. Diese Datei an einen sicheren Ort kopieren; ohne sie sind gespeicherte Passwörter verloren.

Ohne die Karte ist der Server nach einem Neustart unbekannt. Wer Gerät und Karte hat, kann das Passwort lesen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="42"/>
        <source>spool %1</source>
        <translation>Spule %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="272"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="350"/>
        <source>Loading spools ...</source>
        <translation>Lade Spulen ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="362"/>
        <source>Archived spools, too</source>
        <translation>Auch archivierte Spulen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="150"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="376"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="455"/>
        <source>archived</source>
        <translation>archiviert</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="312"/>
        <source>Without tag</source>
        <extracomment>spools without one, short</extracomment>
        <translation>Ohne Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="323"/>
        <source>Order</source>
        <extracomment>of the spools in the list</extracomment>
        <translation>Reihenfolge</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="81"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="393"/>
        <source>filament %1</source>
        <translation>Filament %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="62"/>
        <source>Spool %1 without a tag</source>
        <translation>Spule %1 ohne Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="62"/>
        <source>Spool %1</source>
        <extracomment>%1 = &quot;#17&quot;</extracomment>
        <translation>Spule %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="64"/>
        <source>only link</source>
        <translation>nur verknüpfen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="67"/>
        <source>second tag</source>
        <extracomment>the spool gets this one, too</extracomment>
        <translation>zweites Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="69"/>
        <source>%1 g left</source>
        <translation>noch %1 g</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="85"/>
        <source>in Spoolman</source>
        <extracomment>a filament that is there already</extracomment>
        <translation>vorhanden</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="88"/>
        <source>create new</source>
        <extracomment>a filament that is not there yet</extracomment>
        <translation>neu anlegen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="395"/>
        <source>not linked</source>
        <translation>nicht verknüpft</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="396"/>
        <source>is being checked ...</source>
        <translation>wird geprüft ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="397"/>
        <source>not checked</source>
        <translation>nicht geprüft</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="451"/>
        <source>Tag on the reader</source>
        <translation>Tag auf dem Reader</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="452"/>
        <source>linked to this spool</source>
        <translation>mit dieser Spule verknüpft</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="461"/>
        <source>Remaining</source>
        <translation>Rest</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="463"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="728"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="772"/>
        <source>Location</source>
        <extracomment>where the spool is kept</extracomment>
        <translation>Lagerort</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="1066"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="22"/>
        <source>Connecting ...</source>
        <translation>Verbinde ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="588"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="1067"/>
        <source>Saving in Spoolman ...</source>
        <translation>Speichere in Spoolman ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="324"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="482"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="533"/>
        <source>Write</source>
        <extracomment>short: writes a tag for this spool</extracomment>
        <translation>Beschreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="483"/>
        <source>Unlink</source>
        <translation>Lösen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="483"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="917"/>
        <source>Link</source>
        <translation>Verknüpfen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="487"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="658"/>
        <source>Weigh</source>
        <translation>Wiegen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="488"/>
        <source>Spool empty</source>
        <translation>Spule leer</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="550"/>
        <source>Will be linked to %1</source>
        <extracomment>a tag that is still to be written; %1 = &quot;spool #17&quot;</extracomment>
        <translation>Wird mit %1 verknüpft</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="589"/>
        <source>Not linked</source>
        <translation>Nicht verknüpft</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="603"/>
        <source>%1 written and verified.</source>
        <extracomment>%1 = &quot;OpenSpool&quot;</extracomment>
        <translation>%1 geschrieben und geprüft.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="609"/>
        <source>Tag linked to %1.</source>
        <translation>Tag mit %1 verknüpft.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="610"/>
        <source>Tag not linked to %1.</source>
        <translation>Tag nicht mit %1 verknüpft.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="659"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="707"/>
        <source>Grams</source>
        <translation>Gramm</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="661"/>
        <source>Spool with its filament on the scale</source>
        <translation>Spule mit Filament auf der Waage</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="664"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="705"/>
        <source>Empty spool</source>
        <translation>Leere Spule</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="688"/>
        <source>Remaining so far: %1 g</source>
        <translation>Rest bisher: %1 g</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="694"/>
        <source>Remaining: %1 g, before %2 g</source>
        <translation>Rest: %1 g, bisher %2 g</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="695"/>
        <source>Remaining: %1 g</source>
        <translation>Rest: %1 g</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="710"/>
        <source>Spool without filament on the scale</source>
        <translation>Spule ohne Filament auf der Waage</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="731"/>
        <source>Other location ...</source>
        <translation>Anderer Lagerort ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="849"/>
        <source>Looking in Spoolman ...</source>
        <translation>Suche in Spoolman ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="860"/>
        <source>Already in Spoolman</source>
        <extracomment>the tag has a spool or filament there</extracomment>
        <translation>Schon in Spoolman</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="920"/>
        <source>Create</source>
        <extracomment>button: a new spool in Spoolman</extracomment>
        <translation>Anlegen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="946"/>
        <source>Other filament ...</source>
        <translation>Anderes Filament ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="947"/>
        <source>search in Spoolman</source>
        <translation>in Spoolman suchen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="989"/>
        <source>No filament found</source>
        <translation>Kein Filament gefunden</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="1072"/>
        <source>The server is not saved; it is needed again after the next start.</source>
        <translation>Der Server ist nicht gespeichert und muss nach dem nächsten Start neu eingegeben werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="1159"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="1213"/>
        <source>Address</source>
        <translation>Adresse</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="1163"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="1227"/>
        <source>User name</source>
        <translation>Benutzername</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="1175"/>
        <source>No usable microSD card: the server is kept only until the next start.</source>
        <translation>Keine nutzbare microSD-Karte: Der Server bleibt nur bis zum nächsten Start erhalten.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="1178"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="1201"/>
        <source>Forget server</source>
        <translation>Server vergessen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="1182"/>
        <source>Connect</source>
        <translation>Verbinden</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="1199"/>
        <source>Forget server?</source>
        <translation>Server vergessen?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="1200"/>
        <source>Address and login are deleted from the device.</source>
        <translation>Adresse und Anmeldung werden vom Gerät gelöscht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="1216"/>
        <source>With http:// or https:// and port, e.g. http://spoolman.local:7912</source>
        <extracomment>keep the example address</extracomment>
        <translation>Mit http:// oder https:// und Port, z. B. http://spoolman.local:7912</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="1229"/>
        <source>Only if a proxy in front of Spoolman asks for a login.</source>
        <translation>Nur nötig, wenn ein Proxy vor Spoolman eine Anmeldung verlangt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="1264"/>
        <source>Spoolman from the PC</source>
        <translation>Spoolman vom PC</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="1266"/>
        <source>Save this Spoolman server on the device?</source>
        <translation>Diesen Spoolman-Server auf dem Gerät speichern?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="24"/>
        <source>Connected</source>
        <translation>Verbunden</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="288"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="351"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="26"/>
        <source>No connection</source>
        <translation>Keine Verbindung</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="933"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="137"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="28"/>
        <source>not set up</source>
        <translation>nicht eingerichtet</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="34"/>
        <source>Saved network</source>
        <translation>Gespeichertes Netz</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="40"/>
        <source>Save this network?</source>
        <translation>Netz speichern?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="108"/>
        <source>open</source>
        <translation>offen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="111"/>
        <source>Hidden network ...</source>
        <translation>Verstecktes Netz ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="141"/>
        <source>Searching for networks ...</source>
        <translation>Netze werden gesucht ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="142"/>
        <source>The search failed.</source>
        <translation>Die Suche ist fehlgeschlagen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="164"/>
        <source>Network name</source>
        <translation>Netzname</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="191"/>
        <source>Hidden network</source>
        <translation>Verstecktes Netz</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="872"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="875"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="210"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="1166"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="1242"/>
        <source>Password</source>
        <translation>Passwort</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="42"/>
        <source>The key for it is saved on the microSD card: %1. Copy this file to a safe place; without it, saved passwords are lost.

Without the card, the device does not connect after a restart. Anyone who has the device and the card can read the password.</source>
        <extracomment>%1 = file on the microSD card</extracomment>
        <translation>Der Schlüssel dafür kommt auf die microSD-Karte: %1. Diese Datei an einen sicheren Ort kopieren; ohne sie sind gespeicherte Passwörter verloren.

Ohne die Karte verbindet sich das Gerät nach einem Neustart nicht. Wer Gerät und Karte hat, kann das Passwort lesen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="143"/>
        <source>Only 2.4 GHz networks</source>
        <translation>Nur 2,4-GHz-Netze</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="194"/>
        <source>No usable microSD card: the password is kept only until the next start.</source>
        <translation>Keine nutzbare microSD-Karte: Das Passwort bleibt nur bis zum nächsten Start.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="195"/>
        <source>8 to 63 characters, empty for an open network</source>
        <translation>8 bis 63 Zeichen, leer bei offenem Netz</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="196"/>
        <source>8 to 63 characters</source>
        <translation>8 bis 63 Zeichen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="237"/>
        <source>Name in the app: %1</source>
        <translation>Name in der App: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="245"/>
        <source>Forget network</source>
        <translation>Netz vergessen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="423"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="1113"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="1269"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="259"/>
        <source>Save</source>
        <translation>Speichern</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="263"/>
        <source>Enter password</source>
        <translation>Passwort eingeben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="94"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="369"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="277"/>
        <source>Reading the card ...</source>
        <translation>Karte wird gelesen ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="95"/>
        <source>No collection</source>
        <translation>Keine Sammlung</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="98"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="109"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="223"/>
        <source>Own scans</source>
        <translation>Eigene Scans</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="134"/>
        <source>Type</source>
        <translation>Sorte</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="183"/>
        <source>Place an original tag on the reader, tap it on the start screen and save the scan.</source>
        <translation>Ein originales Tag auflegen, auf der Startseite antippen und den Scan speichern.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="269"/>
        <source>This scan is missing on the microSD card.</source>
        <translation>Dieser Scan fehlt auf der microSD-Karte.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="271"/>
        <source>This scan on the microSD card cannot be read.</source>
        <translation>Dieser Scan auf der microSD-Karte ist nicht lesbar.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="185"/>
        <source>The own scans on the microSD card cannot be read.</source>
        <translation>Die eigenen Scans auf der microSD-Karte sind nicht lesbar.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="29"/>
        <source>The Bambu Lab data on the microSD card is damaged. Load it again.</source>
        <translation>Die Bambu-Lab-Daten auf der microSD-Karte sind beschädigt. Bitte neu laden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="64"/>
        <source>The Bambu Lab data is not on the microSD card yet.</source>
        <translation>Die Bambu-Lab-Daten sind noch nicht auf der microSD-Karte.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="240"/>
        <source>not readable</source>
        <translation>nicht lesbar</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="332"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="278"/>
        <source>Not possible</source>
        <translation>Nicht möglich</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="365"/>
        <source>Produced</source>
        <translation>Hergestellt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="22"/>
        <source>Save tag passwords?</source>
        <translation>Tag-Passwörter speichern?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="24"/>
        <source>The tag passwords are encrypted with a new key. The key is saved on the microSD card: %1. Copy this file to a safe place; without it, saved passwords are lost.

Without the card, the device cannot use them. Anyone who has the device and the card can read them.</source>
        <extracomment>%1 = file on the microSD card</extracomment>
        <translation>Die Tag-Passwörter werden mit einem neuen Schlüssel verschlüsselt. Er wird auf der microSD-Karte gespeichert: %1. Diese Datei an einen sicheren Ort kopieren; ohne sie sind gespeicherte Passwörter verloren.

Ohne die Karte kann das Gerät sie nicht benutzen. Wer Gerät und Karte hat, kann sie lesen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="53"/>
        <source>The saved tag passwords still need the card used so far. Keep it.</source>
        <translation>Die gespeicherten Tag-Passwörter brauchen weiter die bisherige Karte. Diese aufheben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="96"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="305"/>
        <source>Import</source>
        <translation>Importieren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="227"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="102"/>
        <source>None saved</source>
        <translation>Keine gespeichert</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="227"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="102"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="201"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="312"/>
        <source>Not available</source>
        <translation>Nicht verfügbar</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="316"/>
        <source>Export the passwords in OmniSpool for the display device and copy the file to %1 on the microSD card.</source>
        <extracomment>%1 = folder on the microSD card</extracomment>
        <translation>Die Passwörter in OmniSpool für das Display-Gerät exportieren und die Datei nach %1 auf die microSD-Karte kopieren.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="109"/>
        <source>Delete all</source>
        <translation>Alle löschen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="77"/>
        <source>Tags: %1</source>
        <translation>Tags: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="78"/>
        <source>Tags: %1 · not exported yet</source>
        <translation>Tags: %1 · noch nicht exportiert</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="132"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="360"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="382"/>
        <source>Export</source>
        <translation>Exportieren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="142"/>
        <source>Tags</source>
        <extracomment>tags that have this password</extracomment>
        <translation>Tags</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="145"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="153"/>
        <source>Delete</source>
        <translation>Löschen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="155"/>
        <source>Delete all?</source>
        <translation>Alle löschen?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="156"/>
        <source>Deletes all tag passwords saved in this device. Tags with one of them stay protected: nobody can write or reset them without the password.</source>
        <translation>Löscht alle Tag-Passwörter in diesem Gerät. Tags mit einem davon bleiben geschützt: Ohne das Passwort kann sie niemand beschreiben oder zurücksetzen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="160"/>
        <source>I do not have the right card or key file any more.</source>
        <translation>Ich habe die richtige Karte oder Schlüsseldatei nicht mehr.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="163"/>
        <source>Delete password?</source>
        <translation>Passwort löschen?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="164"/>
        <source>“%1”, known tags: %2. Tags with this password stay protected: nobody can write or reset them without it.</source>
        <translation>„%1“, bekannte Tags: %2. Tags mit diesem Passwort bleiben geschützt: Ohne das Passwort kann sie niemand beschreiben oder zurücksetzen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="143"/>
        <source>Exported</source>
        <translation>Exportiert</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="105"/>
        <source>Connect the display to the PC with the USB cable. In OmniSpool open the settings and click “Passwords” under “Send to the display”.</source>
        <translation>Das Display mit dem USB-Kabel an den PC anschließen. In OmniSpool in den Einstellungen unter „An das Display senden“ auf „Passwörter“ klicken.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="167"/>
        <source>This password has not been exported yet.</source>
        <translation>Dieses Passwort wurde noch nicht exportiert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="168"/>
        <source>I have this password elsewhere or do not need it.</source>
        <translation>Ich habe das Passwort anderswo oder brauche es nicht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="218"/>
        <source>New random password ...</source>
        <translation>Neues Zufallspasswort ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="232"/>
        <source>Password %1</source>
        <extracomment>default name, %1 = number</extracomment>
        <translation>Passwort %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="252"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="290"/>
        <source>New password</source>
        <translation>Neues Passwort</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="255"/>
        <source>This name is taken.</source>
        <translation>Dieser Name ist vergeben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="312"/>
        <source>No export file</source>
        <translation>Keine Exportdatei</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="325"/>
        <source>Export file</source>
        <translation>Exportdatei</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="349"/>
        <source>Export password of this file</source>
        <translation>Export-Passwort dieser Datei</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="362"/>
        <source>Export password, at least 12 characters. Without it, nobody can open the file.</source>
        <translation>Export-Passwort, mindestens 12 Zeichen. Ohne es kann niemand die Datei öffnen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="364"/>
        <source>Suggest one to write down</source>
        <translation>Vorschlag zum Aufschreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="387"/>
        <source>Not the same export password. Correct it or go back.</source>
        <translation>Nicht dasselbe Export-Passwort. Berichtigen oder zurückgehen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="388"/>
        <source>Enter the export password again</source>
        <translation>Export-Passwort noch einmal eingeben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="44"/>
        <source>Saved Wi-Fi and Spoolman data still need the card used so far.</source>
        <translation>Gespeicherte WLAN- und Spoolman-Daten brauchen weiter die bisherige Karte.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="256"/>
        <source>The device does not show the password. Export it later, so that there is a copy.</source>
        <translation>Das Gerät zeigt das Passwort nicht an. Später exportieren, damit es eine Kopie gibt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="416"/>
        <source>Passwords from the PC</source>
        <translation>Passwörter vom PC</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="417"/>
        <source>Save this tag password on the device?</source>
        <translation>Dieses Tag-Passwort auf dem Gerät speichern?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="418"/>
        <source>Save these %1 tag passwords on the device?</source>
        <translation>Diese %1 Tag-Passwörter auf dem Gerät speichern?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="59"/>
        <source>Only accept this if you have just started it in OmniSpool on the PC.</source>
        <translation>Nur annehmen, wenn du das gerade selbst in OmniSpool am PC gestartet hast.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="456"/>
        <source>Encrypting ...</source>
        <translation>Wird verschlüsselt ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="457"/>
        <source>Decrypting ...</source>
        <translation>Wird entschlüsselt ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="461"/>
        <source>File on the microSD card: %1. Copy it to a safe place.</source>
        <extracomment>%1 = path of a file</extracomment>
        <translation>Datei auf der microSD-Karte: %1. An einen sicheren Ort kopieren.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="470"/>
        <source>Delete the file</source>
        <translation>Datei löschen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="471"/>
        <source>The file is deleted.</source>
        <translation>Die Datei ist gelöscht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="472"/>
        <source>The file could not be deleted.</source>
        <translation>Die Datei konnte nicht gelöscht werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="478"/>
        <source>Enter again</source>
        <translation>Neu eingeben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="28"/>
        <source>%1 of %2 MB</source>
        <translation>%1 von %2 MB</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="73"/>
        <source>Installed</source>
        <translation>Installiert</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="91"/>
        <source>version not told</source>
        <translation>ohne Versionsangabe</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="97"/>
        <source>Checking the new version. Leave the device switched on.</source>
        <translation>Die neue Version wird geprüft. Das Gerät eingeschaltet lassen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiDatabases.cpp" line="75"/>
        <source>Load now?</source>
        <translation>Jetzt laden?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiDatabases.cpp" line="76"/>
        <source>Database not loaded yet: %1</source>
        <translation>Datenbank noch nicht geladen: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiDatabases.cpp" line="103"/>
        <source>built in</source>
        <translation>eingebaut</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiDatabases.cpp" line="125"/>
        <source>From the PC</source>
        <translation>Vom PC</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiDatabases.cpp" line="133"/>
        <source>loading ...</source>
        <translation>lädt ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiDatabases.cpp" line="156"/>
        <source>Loaded.</source>
        <translation>Geladen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="99"/>
        <source>The update worked.</source>
        <translation>Das Update hat geklappt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiDatabases.cpp" line="165"/>
        <source>Later</source>
        <translation>Später</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiDatabases.cpp" line="166"/>
        <source>Update</source>
        <translation>Aktualisieren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiDatabases.cpp" line="180"/>
        <source>%1: %2 of %3 MB</source>
        <translation>%1: %2 von %3 MB</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="101"/>
        <source>The new firmware did not finish its first start. The device went back to %1.</source>
        <translation>Die neue Firmware hat ihren ersten Start nicht geschafft. Das Gerät ist zu %1 zurückgekehrt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="90"/>
        <source>Latest release</source>
        <translation>Neuestes Release</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="28"/>
        <source>Own values ...</source>
        <translation>Eigene Werte ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiDatabases.cpp" line="106"/>
        <source>incomplete</source>
        <translation>unvollständig</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="124"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="350"/>
        <source>Finish</source>
        <translation>Oberfläche</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="146"/>
        <source>Products</source>
        <translation>Produkte</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiDatabases.cpp" line="105"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="146"/>
        <source>not loaded</source>
        <translation>nicht geladen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="76"/>
        <source>TigerTag does not know this brand. Tag readers show &quot;%1&quot;.</source>
        <extracomment>%1 = name TigerTag has for it</extracomment>
        <translation>TigerTag kennt diese Marke nicht. Lesegeräte zeigen „%1“.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="271"/>
        <source>Product</source>
        <translation>Produkt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="281"/>
        <source>The products on the microSD card cannot be read.</source>
        <translation>Die Produkte auf der microSD-Karte lassen sich nicht lesen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="105"/>
        <source>Looking for an update ...</source>
        <translation>Nach einem Update wird gesucht ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiDatabases.cpp" line="156"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="110"/>
        <source>No update needed.</source>
        <translation>Kein Update nötig.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="100"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="336"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiDatabases.cpp" line="166"/>
        <source>Load</source>
        <translation>Laden</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="111"/>
        <source>Look again</source>
        <translation>Erneut suchen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="116"/>
        <source>Install</source>
        <translation>Installieren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="87"/>
        <source>Leave the device switched on.</source>
        <translation>Das Gerät eingeschaltet lassen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="114"/>
        <source>Settings and saved passwords stay.</source>
        <translation>Einstellungen und gespeicherte Passwörter bleiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="122"/>
        <source>New firmware from the PC</source>
        <translation>Neue Firmware vom PC</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="126"/>
        <source>Installed. The device restarts ...</source>
        <translation>Installiert. Das Gerät startet neu ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSounds.cpp" line="15"/>
        <source>Click</source>
        <extracomment>name of a tone</extracomment>
        <translation>Klick</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSounds.cpp" line="17"/>
        <source>Rising</source>
        <extracomment>name of a tone</extracomment>
        <translation>Aufsteigend</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSounds.cpp" line="19"/>
        <source>Low, twice</source>
        <extracomment>name of a tone</extracomment>
        <translation>Tief, zweimal</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSounds.cpp" line="21"/>
        <source>Bell</source>
        <extracomment>name of a tone</extracomment>
        <translation>Glocke</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSounds.cpp" line="23"/>
        <source>Falling</source>
        <extracomment>name of a tone</extracomment>
        <translation>Absteigend</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSounds.cpp" line="25"/>
        <source>Three tones</source>
        <extracomment>name of a tone</extracomment>
        <translation>Drei Töne</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSounds.cpp" line="27"/>
        <source>Double beep</source>
        <extracomment>name of a tone</extracomment>
        <translation>Doppelpiep</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSounds.cpp" line="36"/>
        <source>Off</source>
        <extracomment>no tone</extracomment>
        <translation>Aus</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSounds.cpp" line="45"/>
        <source>Electric arc</source>
        <extracomment>sound while reading or writing</extracomment>
        <translation>Lichtbogen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSounds.cpp" line="47"/>
        <source>Humming</source>
        <extracomment>sound while reading or writing</extracomment>
        <translation>Summen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSounds.cpp" line="49"/>
        <source>Ticking</source>
        <extracomment>sound while reading or writing</extracomment>
        <translation>Ticken</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSounds.cpp" line="51"/>
        <source>Crackling</source>
        <extracomment>sound while reading or writing</extracomment>
        <translation>Knacken</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSounds.cpp" line="18"/>
        <source>Tag placed</source>
        <extracomment>tone when a tag is placed</extracomment>
        <translation>Tag aufgelegt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSounds.cpp" line="20"/>
        <source>Success</source>
        <extracomment>tone when reading or writing worked</extracomment>
        <translation>Erfolg</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSounds.cpp" line="22"/>
        <source>Refused or error</source>
        <extracomment>tone when a tag is refused or an error occurs</extracomment>
        <translation>Fehlschlag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSounds.cpp" line="24"/>
        <source>Question</source>
        <extracomment>tone when the device asks something</extracomment>
        <translation>Frage</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSounds.cpp" line="26"/>
        <source>Contact lost</source>
        <extracomment>tone when the tag slips away while reading or writing</extracomment>
        <translation>Kontakt verloren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSounds.cpp" line="28"/>
        <source>In progress</source>
        <extracomment>sound while reading or writing</extracomment>
        <translation>Vorgang läuft</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSounds.cpp" line="50"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSounds.cpp" line="90"/>
        <source>Volume</source>
        <translation>Lautstärke</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="368"/>
        <source>Needs a magic tag: Gen 4, FUID, UFUID or Gen 2 (CUID).</source>
        <translation>Braucht ein Magic-Tag: Gen 4, FUID, UFUID oder Gen 2 (CUID).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSetup.cpp" line="142"/>
        <source>Your tags</source>
        <translation>Deine Tags</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSetup.cpp" line="143"/>
        <source>Which ones do you use?</source>
        <translation>Welche nutzt du?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSetup.cpp" line="156"/>
        <source>You can change this in the settings.</source>
        <translation>Das kannst du in den Einstellungen ändern.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSetup.cpp" line="128"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSetup.cpp" line="159"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="126"/>
        <source>Next</source>
        <translation>Weiter</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSetup.cpp" line="93"/>
        <source>Format</source>
        <translation>Formatieren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSetup.cpp" line="97"/>
        <source>Format the card?</source>
        <translation>Karte formatieren?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSetup.cpp" line="98"/>
        <source>Everything on it will be deleted.</source>
        <translation>Alles darauf wird gelöscht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSetup.cpp" line="104"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSetup.cpp" line="109"/>
        <source>microSD card</source>
        <translation>microSD-Karte</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSetup.cpp" line="105"/>
        <source>Formatting ...</source>
        <translation>Wird formatiert ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSetup.cpp" line="106"/>
        <source>Leave the card in.</source>
        <translation>Karte nicht herausnehmen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSetup.cpp" line="112"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSetup.cpp" line="159"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="126"/>
        <source>Skip</source>
        <translation>Überspringen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSetup.cpp" line="116"/>
        <source>The card could not be formatted.</source>
        <translation>Die Karte ließ sich nicht formatieren.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSetup.cpp" line="116"/>
        <source>Insert a microSD card.</source>
        <translation>microSD-Karte einstecken.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSetup.cpp" line="118"/>
        <source>Databases and passwords are saved on it.</source>
        <translation>Darauf liegen Datenbanken und Passwörter.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSetup.cpp" line="122"/>
        <source>The card must be formatted.</source>
        <translation>Die Karte muss formatiert werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSetup.cpp" line="126"/>
        <source>The card is ready.</source>
        <translation>Die Karte ist bereit.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdFormat.cpp" line="35"/>
        <source>%1 of %2 g</source>
        <extracomment>%1 = grams left, %2 = grams of the full spool</extracomment>
        <translation>%1 von %2 g</translation>
    </message>
</context>
<context>
    <name>OsdUpdate</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="47"/>
        <source>The address must start with http:// or https://, end with .bin and have at most 200 characters, without spaces, special letters or a user name.</source>
        <translation>Die Adresse muss mit http:// oder https:// beginnen, mit .bin enden und höchstens 200 Zeichen haben, ohne Leerzeichen, Umlaute und Benutzernamen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="50"/>
        <source>The address cannot be reached: %1.</source>
        <translation>Die Adresse ist nicht erreichbar: %1.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="56"/>
        <source>There is no firmware at this address.</source>
        <translation>Unter dieser Adresse liegt keine Firmware.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="58"/>
        <source>The server does not tell the size of the file.</source>
        <translation>Der Server nennt die Größe der Datei nicht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="60"/>
        <source>The address has another version now. Nothing was changed.</source>
        <translation>Unter der Adresse liegt jetzt eine andere Version. Es wurde nichts geändert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="66"/>
        <source>The flash memory does not accept the update.</source>
        <translation>Der Flash-Speicher nimmt das Update nicht an.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="68"/>
        <source>Press RST or unplug the board once, then try again.</source>
        <translation>Einmal RST drücken oder das Board kurz vom Strom trennen, dann erneut versuchen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="70"/>
        <source>Writing the update failed. The firmware did not change.</source>
        <translation>Schreiben des Updates fehlgeschlagen. Die Firmware ist unverändert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="72"/>
        <source>The download is damaged. The firmware did not change.</source>
        <translation>Der Download ist beschädigt. Die Firmware ist unverändert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="74"/>
        <source>The update is not usable. The firmware did not change.</source>
        <translation>Das Update ist nicht brauchbar. Die Firmware ist unverändert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdUpdate.h" line="19"/>
        <source>The last download still ends. Try again in a moment.</source>
        <translation>Der letzte Download wird noch beendet. Gleich noch einmal versuchen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="62"/>
        <source>The update is not for this device.</source>
        <translation>Das Update ist nicht für dieses Gerät.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="64"/>
        <source>The update is too large for this device.</source>
        <translation>Das Update ist zu groß für dieses Gerät.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="9"/>
        <source>No Wi-Fi connection.</source>
        <translation>Keine WLAN-Verbindung.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdUpdate.cpp" line="61"/>
        <source>The update from the PC was broken off. The firmware did not change.</source>
        <translation>Das Update vom PC wurde abgebrochen. Die Firmware ist unverändert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="52"/>
        <source>The download failed: %1. The firmware did not change.</source>
        <translation>Der Download ist fehlgeschlagen: %1. Die Firmware ist unverändert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="54"/>
        <source>The server answered with code %1.</source>
        <translation>Der Server hat mit Code %1 geantwortet.</translation>
    </message>
</context>
<context>
    <name>OsdWifi</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="11"/>
        <source>The password is probably wrong. A weak signal can cause this too.</source>
        <translation>Das Passwort ist wahrscheinlich falsch. Auch ein schwaches Signal kann die Ursache sein.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="13"/>
        <source>Network not found. It may be out of reach or use 5 GHz only.</source>
        <translation>Netz nicht gefunden. Es ist vielleicht außer Reichweite oder nutzt nur 5 GHz.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="15"/>
        <source>The network was found, but its protection does not match the entry.</source>
        <translation>Das Netz wurde gefunden, aber seine Verschlüsselung passt nicht zur Eingabe.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="17"/>
        <source>The network gave no address (DHCP).</source>
        <translation>Das Netz hat keine Adresse vergeben (DHCP).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="23"/>
        <source>Wi-Fi did not start.</source>
        <translation>Das WLAN ist nicht gestartet.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="27"/>
        <source>The name of the network must have 1 to 32 bytes.</source>
        <translation>Der Name des Netzes muss 1 bis 32 Bytes lang sein.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="29"/>
        <source>The password must have 8 to 63 characters, or none for an open network.</source>
        <translation>Das Passwort muss 8 bis 63 Zeichen haben oder bei einem offenen Netz leer sein.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdWifi.cpp" line="377"/>
        <source>The saved password needs the microSD card with its key. Insert the card and try again.</source>
        <translation>Für das gespeicherte Passwort wird die microSD-Karte mit seinem Schlüssel gebraucht. Karte einlegen und erneut versuchen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdWifi.cpp" line="385"/>
        <source>The password is not saved; it is needed again after the next start.</source>
        <translation>Das Passwort ist nicht gespeichert; nach dem nächsten Start wird es erneut gebraucht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSecrets.cpp" line="273"/>
        <source>Not saved: the key file %1 is from a newer firmware.</source>
        <extracomment>%1 = file name</extracomment>
        <translation>Nicht gespeichert: Die Schlüsseldatei %1 stammt von einer neueren Firmware.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="19"/>
        <source>The router accepts no more devices.</source>
        <translation>Der Router nimmt keine weiteren Geräte an.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="21"/>
        <source>The connection failed. Try again closer to the router.</source>
        <translation>Die Verbindung ist fehlgeschlagen. Näher am Router erneut versuchen.</translation>
    </message>
</context>
<context>
    <name>PassphraseDialog</name>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="126"/>
        <source>Export tag passwords</source>
        <translation>Tag-Passwörter exportieren</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="127"/>
        <source>Import tag passwords</source>
        <translation>Tag-Passwörter importieren</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="133"/>
        <source>Export password:</source>
        <translation>Export-Passwort:</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="138"/>
        <source>Repeat:</source>
        <translation>Wiederholen:</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="140"/>
        <source>For the display device (LCDWIKI ES3C40P)</source>
        <translation>Für das Display-Gerät (LCDWIKI ES3C40P)</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="180"/>
        <source>Enter the export password.</source>
        <translation>Das Export-Passwort eingeben.</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="184"/>
        <source>Copy the file to the folder %1 of the microSD card. It is easier to crack than a normal export: choose a long password and delete the file after the import.</source>
        <extracomment>%1 = folder on the microSD card</extracomment>
        <translation>Die Datei in den Ordner %1 der microSD-Karte kopieren. Sie ist leichter zu knacken als ein normaler Export: ein langes Passwort wählen und die Datei nach dem Import löschen.</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="187"/>
        <source>Without this password the export file cannot be opened.</source>
        <translation>Ohne dieses Passwort lässt sich die Exportdatei nicht öffnen.</translation>
    </message>
</context>
<context>
    <name>PasswordStore</name>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="175"/>
        <source>Tag passwords exported (encrypted): %1</source>
        <extracomment>%1 = file</extracomment>
        <translation>Tag-Passwörter exportiert (verschlüsselt): %1</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="182"/>
        <source>Tag passwords imported: %1 new.</source>
        <extracomment>%1 = new entries</extracomment>
        <translation>Tag-Passwörter importiert: %1 neu.</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="184"/>
        <source>Tag passwords imported: %1 new, %2 of them renamed (name already used).</source>
        <extracomment>%1 = new entries, %2 = of them renamed</extracomment>
        <translation>Tag-Passwörter importiert: %1 neu, davon %2 umbenannt (Name schon vergeben).</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="191"/>
        <source>Invalid password entry.</source>
        <translation>Ungültiger Passworteintrag.</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="195"/>
        <source>A password named &quot;%1&quot; already exists.</source>
        <translation>Ein Passwort namens „%1“ gibt es schon.</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="207"/>
        <location filename="../src/core/passwordstore.cpp" line="229"/>
        <source>Saving in the password store failed: %1</source>
        <translation>Speichern im Passwortspeicher fehlgeschlagen: %1</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="212"/>
        <source>The system password store already holds another password named &quot;%1&quot; for OmniSpool. Choose another name; it stays unchanged.</source>
        <translation>Im Passwortspeicher des Systems gibt es für OmniSpool schon ein anderes Passwort namens „%1“. Bitte einen anderen Namen wählen; es bleibt unverändert.</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="241"/>
        <source>No saved password named &quot;%1&quot;.</source>
        <translation>Kein gespeichertes Passwort namens „%1“.</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="250"/>
        <location filename="../src/core/passwordstore.cpp" line="518"/>
        <source>Reading &quot;%1&quot; from the password store failed: %2</source>
        <translation>Lesen von „%1“ aus dem Passwortspeicher fehlgeschlagen: %2</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="251"/>
        <source>invalid entry</source>
        <translation>ungültiger Eintrag</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="267"/>
        <source>Deleting from the password store failed: %1</source>
        <translation>Löschen aus dem Passwortspeicher fehlgeschlagen: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscPasswordExport.cpp" line="181"/>
        <source>The display device cannot store the name &quot;%1&quot;: longer than %2 bytes or with control characters.</source>
        <extracomment>%1 = name, %2 = number of bytes</extracomment>
        <translation>Das Display-Gerät kann den Namen „%1“ nicht speichern: länger als %2 Bytes oder mit Steuerzeichen.</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="379"/>
        <location filename="../src/core/passwordstore.cpp" line="387"/>
        <source>Writing %1 failed: %2</source>
        <translation>Schreiben von %1 fehlgeschlagen: %2</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="164"/>
        <source>No saved passwords to export.</source>
        <translation>Keine gespeicherten Passwörter zum Exportieren.</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="169"/>
        <source>The passwords do not match.</source>
        <translation>Die Passwörter stimmen nicht überein.</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="476"/>
        <source>Reading %1 failed: %2</source>
        <translation>Lesen von %1 fehlgeschlagen: %2</translation>
    </message>
</context>
<context>
    <name>PasswordTransfer</name>
    <message>
        <location filename="../src/core/passwordtransfer.cpp" line="31"/>
        <source>No saved passwords to send.</source>
        <translation>Keine gespeicherten Passwörter zum Senden.</translation>
    </message>
    <message>
        <location filename="../src/core/passwordtransfer.cpp" line="38"/>
        <source>Passwords saved on the device: %1 new.</source>
        <extracomment>%1 = new entries</extracomment>
        <translation>Passwörter auf dem Gerät gespeichert: %1 neu.</translation>
    </message>
    <message>
        <location filename="../src/core/passwordtransfer.cpp" line="40"/>
        <source>Passwords saved on the device: %1 new, %2 of them renamed (name already used).</source>
        <extracomment>%1 = new entries, %2 = of them renamed</extracomment>
        <translation>Passwörter auf dem Gerät gespeichert: %1 neu, davon %2 umbenannt (Name schon vergeben).</translation>
    </message>
    <message>
        <location filename="../src/core/passwordtransfer.cpp" line="47"/>
        <source>Passwords go over USB in clear text. The device saves them encrypted, the key is on its microSD card: anyone who has the device and the card can read them.</source>
        <translation>Passwörter gehen im Klartext über USB. Das Gerät speichert sie verschlüsselt, der Schlüssel liegt auf seiner microSD-Karte: Wer Gerät und Karte hat, kann sie lesen.</translation>
    </message>
    <message numerus="yes">
        <location filename="../src/core/passwordtransfer.cpp" line="54"/>
        <source>Send %n saved password(s) to the display device?</source>
        <translation>
            <numerusform>%n gespeichertes Passwort an das Display-Gerät senden?</numerusform>
            <numerusform>%n gespeicherte Passwörter an das Display-Gerät senden?</numerusform>
        </translation>
    </message>
    <message>
        <location filename="../src/core/passwordtransfer.cpp" line="60"/>
        <source>Confirm it on the screen of the device (%1 seconds).</source>
        <extracomment>%1 = seconds</extracomment>
        <translation>Am Bildschirm des Geräts bestätigen (%1 Sekunden).</translation>
    </message>
    <message>
        <location filename="../src/core/passwordtransfer.cpp" line="93"/>
        <source>The connected reader cannot save passwords. This needs a display device (LCDWIKI ES3C40P) with current firmware, connected over USB.</source>
        <translation>Der verbundene Reader kann keine Passwörter speichern. Dafür ist ein Display-Gerät (LCDWIKI ES3C40P) mit aktueller Firmware nötig, verbunden über USB.</translation>
    </message>
    <message>
        <location filename="../src/core/passwordtransfer.cpp" line="104"/>
        <source>No password selected.</source>
        <translation>Kein Passwort ausgewählt.</translation>
    </message>
    <message>
        <location filename="../src/core/passwordtransfer.cpp" line="53"/>
        <location filename="../src/core/passwordtransfer.cpp" line="120"/>
        <location filename="../src/core/passwordtransfer.cpp" line="172"/>
        <source>Send passwords</source>
        <translation>Passwörter senden</translation>
    </message>
    <message>
        <location filename="../src/core/passwordtransfer.cpp" line="151"/>
        <source>Too many passwords and tags for one transfer (%1 of %2). Select fewer passwords.</source>
        <translation>Zu viele Passwörter und Tags für eine Übertragung (%1 von %2). Weniger Passwörter auswählen.</translation>
    </message>
    <message>
        <location filename="../src/core/passwordtransfer.cpp" line="65"/>
        <source>Confirm on the screen of the device</source>
        <translation>Am Bildschirm des Geräts bestätigen</translation>
    </message>
</context>
<context>
    <name>ReaderConnection</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="62"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSplitter.cpp" line="342"/>
        <source>No tag on the reader.</source>
        <translation>Kein Tag auf dem Reader.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="66"/>
        <source>The tag was lost during the command.</source>
        <translation>Das Tag ging während des Befehls verloren.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="68"/>
        <source>Authentication failed.</source>
        <translation>Authentifizierung fehlgeschlagen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="70"/>
        <source>Reading failed.</source>
        <translation>Lesen fehlgeschlagen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="72"/>
        <source>Writing failed.</source>
        <translation>Schreiben fehlgeschlagen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="74"/>
        <source>Reading back after writing failed.</source>
        <translation>Zurücklesen nach dem Schreiben fehlgeschlagen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="76"/>
        <source>Another tag is on the reader.</source>
        <translation>Auf dem Reader liegt ein anderes Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="78"/>
        <source>The reader is in use on its own screen or by another program.</source>
        <translation>Der Reader wird gerade an seinem eigenen Display oder von einem anderen Programm benutzt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="80"/>
        <source>Not confirmed on the screen of the device; nothing was saved.</source>
        <translation>Am Bildschirm des Geräts nicht bestätigt; nichts wurde gespeichert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="85"/>
        <source>The device could not save it: %1</source>
        <translation>Das Gerät konnte es nicht speichern: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="106"/>
        <source>The reader did not answer.</source>
        <translation>Der Reader hat nicht geantwortet.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="111"/>
        <source>The reader did not accept the command.</source>
        <translation>Der Reader hat den Befehl nicht angenommen.</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="230"/>
        <source>The reader has not identified itself yet; try again in a moment (is the firmware flashed?).</source>
        <translation>Der Reader hat sich noch nicht gemeldet; bitte gleich noch einmal versuchen (ist die Firmware geflasht?).</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="241"/>
        <source>The reader runs firmware %1; OmniSpool needs version %2 or newer. Please flash the current firmware first.</source>
        <translation>Auf dem Reader läuft Firmware %1; OmniSpool braucht Version %2 oder neuer. Bitte zuerst die aktuelle Firmware flashen.</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="49"/>
        <location filename="../src/core/readerconnection.cpp" line="403"/>
        <location filename="../src/core/readerconnection.cpp" line="654"/>
        <location filename="../src/core/readerconnection.cpp" line="664"/>
        <source>Reader check</source>
        <translation>Reader-Prüfung</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="158"/>
        <source>The connection to the reader was lost.</source>
        <translation>Die Verbindung zum Reader ist abgebrochen.</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="163"/>
        <source>The reader restarted.</source>
        <translation>Der Reader hat neu gestartet.</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="232"/>
        <source>The reader has not identified itself yet; try again in a moment.</source>
        <translation>Der Reader hat sich noch nicht gemeldet; gleich noch einmal versuchen.</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="249"/>
        <source>Connect to the reader first.</source>
        <translation>Erst mit dem Reader verbinden.</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="267"/>
        <source>Could not open %1: %2</source>
        <translation>%1 konnte nicht geöffnet werden: %2</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="276"/>
        <source>You may not use this port yet: add your user to the group %1, then log out and in again.</source>
        <extracomment>%1 = group of the serial ports, e.g. dialout</extracomment>
        <translation>Du darfst diesen Anschluss noch nicht verwenden: Nimm deinen Benutzer in die Gruppe %1 auf, melde dich dann ab und wieder an.</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="286"/>
        <source>Another action is still running (%1).</source>
        <translation>Es läuft noch eine andere Aktion (%1).</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="295"/>
        <source>Cancelled; no further command is sent.</source>
        <translation>Abgebrochen; es wird kein weiterer Befehl gesendet.</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="608"/>
        <source>The board does not start: it cannot read firmware from its flash memory. Is a wire on a pin of the flash chip (ESP32: CMD, CLK, SD0 to SD3 or D0 to D3)? Unplug USB and move it. Otherwise flash the firmware again.</source>
        <translation>Das Board startet nicht: Es kann keine Firmware aus seinem Flash-Speicher lesen. Steckt eine Leitung auf einem Pin des Flash-Chips (ESP32: CMD, CLK, SD0 bis SD3 oder D0 bis D3)? USB abziehen und die Leitung umstecken. Sonst die Firmware neu flashen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSplitter.cpp" line="182"/>
        <source>The command is too long for this reader (%1 of %2 characters).</source>
        <translation>Der Befehl ist für diesen Reader zu lang (%1 von %2 Zeichen).</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="518"/>
        <source>The reader sent a line longer than 1 MiB; it was discarded.</source>
        <translation>Der Reader hat eine Zeile mit mehr als 1 MiB gesendet; sie wurde verworfen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSplitter.cpp" line="302"/>
        <source>Tag %1 is on the reader instead of tag %2.</source>
        <extracomment>%1 = UID on the reader, %2 = expected UID</extracomment>
        <translation>Auf dem Reader liegt Tag %1 statt Tag %2.</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="170"/>
        <source>Reader error: %1</source>
        <translation>Fehler vom Reader: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSplitter.cpp" line="358"/>
        <source>%1 NFC-V tags are on the reader; using %2.</source>
        <extracomment>%1 = number of tags, %2 = UID</extracomment>
        <translation>%1 NFC-V-Tags liegen auf dem Reader; %2 wird benutzt.</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="764"/>
        <source>Timeout: %1 (is the reader responding, is the firmware flashed?)</source>
        <translation>Zeitüberschreitung: %1 (antwortet der Reader, ist die Firmware geflasht?)</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="777"/>
        <source>The reader restarted; stopped: %1</source>
        <extracomment>%1 = action, e.g. Write OpenSpool tag</extracomment>
        <translation>Der Reader ist neu gestartet; abgebrochen: %1</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="81"/>
        <location filename="../src/core/readerconnection.cpp" line="786"/>
        <source>Reader disconnected: %1</source>
        <translation>Reader getrennt: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="64"/>
        <source>Several tags on the reader. Leave only one.</source>
        <translation>Mehrere Tags auf dem Reader. Bitte nur eines auflegen.</translation>
    </message>
</context>
<context>
    <name>ReaderPanel</name>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="130"/>
        <source>Reader</source>
        <translation>Reader</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="143"/>
        <source>e.g. Uno, Pico, D1 mini</source>
        <translation>z. B. Uno, Pico, D1 mini</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="201"/>
        <location filename="../src/ui/readerpanel.cpp" line="1320"/>
        <source>Flash firmware</source>
        <translation>Firmware flashen</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="199"/>
        <location filename="../src/ui/readerpanel.cpp" line="1012"/>
        <source>Connect</source>
        <translation>Verbinden</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="214"/>
        <location filename="../src/ui/readerpanel.cpp" line="773"/>
        <location filename="../src/ui/readerpanel.cpp" line="922"/>
        <location filename="../src/ui/readerpanel.cpp" line="981"/>
        <location filename="../src/ui/readerpanel.cpp" line="1081"/>
        <source>Not connected</source>
        <translation>Nicht verbunden</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="929"/>
        <source>No reader selected.</source>
        <translation>Kein Reader ausgewählt.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1317"/>
        <source>Update firmware: v%1 → v%2</source>
        <extracomment>%1 = version of the reader, %2 = newer version</extracomment>
        <translation>Firmware aktualisieren: v%1 → v%2</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="205"/>
        <source>Wi-Fi...</source>
        <translation>WLAN ...</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1040"/>
        <source>Network of the reader, its access password and new firmware from the web.</source>
        <translation>Netz des Readers, sein Zugriffspasswort und neue Firmware aus dem Internet.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="422"/>
        <location filename="../src/ui/readerpanel.cpp" line="1058"/>
        <source>Flashing: %1 %</source>
        <translation>Flashen: %1 %</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="161"/>
        <source>Search</source>
        <translation>Suche</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="162"/>
        <source>Manufacturer</source>
        <translation>Hersteller</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="164"/>
        <source>Microcontroller</source>
        <translation>Mikrocontroller</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="165"/>
        <source>RFID reader</source>
        <translation>RFID-Reader</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="166"/>
        <source>Bus</source>
        <translation>Bus</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="167"/>
        <source>I²C address</source>
        <translation>I²C-Adresse</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="170"/>
        <source>Board and reader</source>
        <translation>Board und Reader</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="180"/>
        <source>Over</source>
        <translation>Über</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="181"/>
        <location filename="../src/ui/readerpanel.cpp" line="794"/>
        <source>Port</source>
        <translation>Port</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="186"/>
        <source>Connection</source>
        <translation>Verbindung</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="245"/>
        <source>Change pins</source>
        <translation>Pins ändern</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="253"/>
        <source>Wiring</source>
        <translation>Verdrahtung</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="555"/>
        <location filename="../src/ui/readerpanel.cpp" line="571"/>
        <source>%1 (experimental)</source>
        <translation>%1 (experimentell)</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="560"/>
        <source>Experimental: the firmware is not tested on hardware yet.</source>
        <translation>Experimentell: Die Firmware ist auf Hardware noch nicht getestet.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="639"/>
        <source>Wi-Fi</source>
        <translation>WLAN</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="670"/>
        <source>not used</source>
        <translation>nicht belegt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscHardware.cpp" line="633"/>
        <source>%1 and %2 use the same pin.</source>
        <translation>%1 und %2 nutzen denselben Pin.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscHardware.cpp" line="639"/>
        <source>%1 is a boot pin and must be LOW at power-up.</source>
        <translation>%1 ist ein Boot-Pin und muss beim Einschalten LOW sein.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscHardware.cpp" line="642"/>
        <source>%1 is a boot pin and must be HIGH at power-up.</source>
        <translation>%1 ist ein Boot-Pin und muss beim Einschalten HIGH sein.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscHardware.cpp" line="654"/>
        <source>SDA and SCL must belong to the same I²C block: SDA on GPIO 0, 4, 8 … with SCL on GPIO 1, 5, 9 …, or SDA on GPIO 2, 6, 10 … with SCL on GPIO 3, 7, 11 …</source>
        <translation>SDA und SCL müssen zum selben I²C-Block gehören: SDA an GPIO 0, 4, 8 … mit SCL an GPIO 1, 5, 9 … oder SDA an GPIO 2, 6, 10 … mit SCL an GPIO 3, 7, 11 …</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscHardware.cpp" line="658"/>
        <source>The usual RC522 module is wired for SPI; I²C needs changes on the module.</source>
        <translation>Das übliche RC522-Modul ist für SPI verdrahtet; für I²C muss das Modul umgebaut werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscHardware.cpp" line="662"/>
        <source>PN532 module switches: 1 ON, 2 OFF for I²C.</source>
        <translation>Schalter am PN532-Modul: 1 ON, 2 OFF für I²C.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscHardware.cpp" line="663"/>
        <source>PN532 module switches: 1 OFF, 2 ON for SPI.</source>
        <translation>Schalter am PN532-Modul: 1 OFF, 2 ON für SPI.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscHardware.cpp" line="665"/>
        <source>Modules with the switches SET0 and SET1: SET0 on H, SET1 on L for I²C.</source>
        <translation>Module mit den Schaltern SET0 und SET1: SET0 auf H, SET1 auf L für I²C.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscHardware.cpp" line="666"/>
        <source>Modules with the switches SET0 and SET1: SET0 on L, SET1 on H for SPI.</source>
        <translation>Module mit den Schaltern SET0 und SET1: SET0 auf L, SET1 auf H für SPI.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscHardware.cpp" line="667"/>
        <source>On boards with 3.3 V signals, supply the PN532 with 3.3 V.</source>
        <translation>An Boards mit 3,3-V-Signalen den PN532 mit 3,3 V versorgen.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="763"/>
        <source>Looking for readers in the network ...</source>
        <translation>Suche nach Readern im Netz ...</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="777"/>
        <source>Access password</source>
        <translation>Zugriffspasswort</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="779"/>
        <source>Password of the reader %1:</source>
        <extracomment>%1 = name of the reader in the network</extracomment>
        <translation>Passwort des Readers %1:</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="780"/>
        <source>The password is wrong.</source>
        <translation>Das Passwort ist falsch.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="784"/>
        <location filename="../src/ui/readerpanel.cpp" line="961"/>
        <location filename="../src/ui/readerpanel.cpp" line="1068"/>
        <location filename="../src/ui/readerpanel.cpp" line="1078"/>
        <source>Connecting ...</source>
        <translation>Verbinde ...</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="929"/>
        <source>No reader found in the network yet.</source>
        <translation>Noch kein Reader im Netz gefunden.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1012"/>
        <source>Cancel</source>
        <translation>Abbrechen</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1155"/>
        <source>No firmware</source>
        <translation>Keine Firmware</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1158"/>
        <source>Choose file...</source>
        <translation>Datei auswählen ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscHardware.cpp" line="671"/>
        <source>CLRC663 module switches: 1 ON, 2 ON for I²C; address 0x2B unless J1 or J2 is bridged.</source>
        <translation>Schalter am CLRC663-Modul: 1 ON, 2 ON für I²C; Adresse 0x2B, solange J1 und J2 offen sind.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="575"/>
        <source>Experimental: the driver is not tested on hardware yet.</source>
        <translation>Experimentell: Der Treiber ist auf Hardware noch nicht getestet.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscHardware.cpp" line="673"/>
        <source>CLRC663 module switches: 1 OFF, 2 OFF for SPI.</source>
        <translation>Schalter am CLRC663-Modul: 1 OFF, 2 OFF für SPI.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscHardware.cpp" line="675"/>
        <source>CLRC663 modules with a pin SD: connect SD to GND.</source>
        <translation>CLRC663-Module mit einem Pin SD: SD mit GND verbinden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscHardware.cpp" line="681"/>
        <source>The connector with IO2 to IO21 carries only signals: GND and 3.3 V are on the IIC connector.</source>
        <translation>Der Stecker mit IO2 bis IO21 führt nur Signale: GND und 3,3 V liegen am IIC-Stecker.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscHardware.cpp" line="684"/>
        <source>Connect RST of the RC522 to 3.3 V.</source>
        <translation>RST des RC522 mit 3,3 V verbinden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscHardware.cpp" line="687"/>
        <source>The connector supplies 5 V; a 3.3 V reader needs a 3.3 V regulator.</source>
        <translation>Der Stecker liefert 5 V; ein 3,3-V-Reader braucht einen 3,3-V-Regler.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscHardware.cpp" line="689"/>
        <source>The connector supplies 3.3 V for the reader.</source>
        <translation>Der Stecker liefert 3,3 V für den Reader.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscHardware.cpp" line="691"/>
        <source>The pads carry no supply voltage; take 5 V from another connector through a 3.3 V regulator.</source>
        <translation>Die Lötpads führen keine Versorgungsspannung; 5 V von einem anderen Stecker über einen 3,3-V-Regler nehmen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscHardware.cpp" line="694"/>
        <source>The reader pins are solder pads without a connector.</source>
        <translation>Die Reader-Pins sind Lötpads ohne Stecker.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscHardware.cpp" line="696"/>
        <source>The I²C pins are on the fan board header; remove the fan board first.</source>
        <translation>Die I²C-Pins liegen am Stecker der Lüfterplatine; die Lüfterplatine vorher abnehmen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscHardware.cpp" line="699"/>
        <source>A level shifter on the board puts 5 V signals on the I²C connector.</source>
        <translation>Ein Pegelwandler auf dem Board legt 5-V-Signale an den I²C-Stecker.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscHardware.cpp" line="702"/>
        <source>The board runs only with 24 V at its power input; USB alone does not power it.</source>
        <translation>Das Board läuft nur mit 24 V am Versorgungseingang; USB allein versorgt es nicht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscHardware.cpp" line="706"/>
        <source>Powered over USB only with the jumper %1 set.</source>
        <extracomment>%1 = jumper name on the board, e.g. &quot;J1 USBPWR&quot;</extracomment>
        <translation>Versorgung über USB nur mit gestecktem Jumper %1.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscHardware.cpp" line="709"/>
        <source>ST25R3916 on I²C: M5Stack NFC Unit (5 V, no IRQ pin), or the Elechouse module with its solder pad I2C closed.</source>
        <translation>ST25R3916 an I²C: M5Stack NFC Unit (5 V, kein IRQ-Pin) oder das Elechouse-Modul mit geschlossenem Lötpad I2C.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscHardware.cpp" line="711"/>
        <source>ST25R3916 on SPI: the Elechouse module as delivered.</source>
        <translation>ST25R3916 an SPI: das Elechouse-Modul im Lieferzustand.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscHardware.cpp" line="712"/>
        <source>The Elechouse module needs 5 V; its signals are 3.3 V.</source>
        <translation>Das Elechouse-Modul braucht 5 V; seine Signale haben 3,3 V.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscHardware.cpp" line="728"/>
        <source>The PN7160 module has no I²C pull-ups: 2.2 kΩ from SDA and SCL to 3.3 V.</source>
        <translation>Das PN7160-Modul hat keine I²C-Pull-ups: 2,2 kΩ von SDA und SCL nach 3,3 V.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="928"/>
        <source>No serial port selected.</source>
        <translation>Kein serieller Port gewählt.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1012"/>
        <source>Disconnect</source>
        <translation>Trennen</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="980"/>
        <source>Connected to %1</source>
        <translation>Verbunden mit %1</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="637"/>
        <source>USB</source>
        <translation>USB</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="713"/>
        <source>This reader does not work with this microcontroller yet.</source>
        <translation>Dieser Reader funktioniert mit diesem Mikrocontroller noch nicht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscHardware.cpp" line="648"/>
        <source>Leave the pins CMD, CLK and SD0 to SD3 (D0 to D3) free, otherwise the ESP32 does not start.</source>
        <translation>Die Pins CMD, CLK und SD0 bis SD3 (D0 bis D3) frei lassen, sonst startet der ESP32 nicht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscHardware.cpp" line="674"/>
        <source>Pin 3V3 of the CLRC663 module may be an output: connect only 5 V and measure it before wiring it.</source>
        <translation>Pin 3V3 des CLRC663-Moduls ist vielleicht ein Ausgang: nur 5 V anschließen und ihn vor dem Verdrahten messen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscHardware.cpp" line="713"/>
        <source>IRQ may stay unconnected.</source>
        <translation>IRQ darf offen bleiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscHardware.cpp" line="717"/>
        <source>The PN5180 module needs 5 V (up to 250 mA) and 3.3 V (about 40 mA); its signals are 3.3 V.</source>
        <translation>Das PN5180-Modul braucht 5 V (bis 250 mA) und 3,3 V (etwa 40 mA); seine Signale haben 3,3 V.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscHardware.cpp" line="721"/>
        <source>IRQ and VEN must both be connected.</source>
        <translation>IRQ und VEN müssen beide angeschlossen sein.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscHardware.cpp" line="723"/>
        <source>PN7150 module: VBAT 3 to 5 V, PVDD 3.3 V.</source>
        <translation>PN7150-Modul: VBAT 3 bis 5 V, PVDD 3,3 V.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscHardware.cpp" line="725"/>
        <source>PN7160 module: VDD 3.3 V, VANT 3.3 V or 5 V, DWL left open. Before 5 V on VANT check that VDD and VANT are not connected (bridge R25).</source>
        <translation>PN7160-Modul: VDD 3,3 V, VANT 3,3 V oder 5 V, DWL offen lassen. Vor 5 V an VANT prüfen, dass VDD und VANT nicht verbunden sind (Brücke R25).</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="764"/>
        <source>No reader found. Connect it once over USB and enter your network under &quot;Wi-Fi...&quot;, on a reader with a screen in its settings.</source>
        <translation>Kein Reader gefunden. Ihn einmal über USB verbinden und das Netz unter „WLAN ...“ eintragen, bei einem Reader mit Bildschirm in dessen Einstellungen.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="794"/>
        <source>Device</source>
        <translation>Gerät</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1058"/>
        <source>Flashing ...</source>
        <translation>Flashe ...</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1064"/>
        <source>Reader ready</source>
        <translation>Reader bereit</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1071"/>
        <source>Connected</source>
        <translation>Verbunden</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1072"/>
        <source>No answer from the reader</source>
        <translation>Keine Antwort vom Reader</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1073"/>
        <source>No RFID reader found</source>
        <translation>Kein RFID-Reader gefunden</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1074"/>
        <source>Firmware too old</source>
        <translation>Firmware zu alt</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1082"/>
        <source>Set up reader</source>
        <translation>Reader einrichten</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1106"/>
        <source>The board is now %1; please confirm again.</source>
        <extracomment>%1 = microcontroller, e.g. ESP32-S3</extracomment>
        <translation>Das Board ist jetzt %1; bitte erneut bestätigen.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1119"/>
        <source>Choose firmware file</source>
        <extracomment>%1 = file pattern, e.g. *.bin</extracomment>
        <translation>Firmware-Datei wählen</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1127"/>
        <source>Other file...</source>
        <translation>Andere Datei ...</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1307"/>
        <source>The reader firmware is older than this program. Flash the current firmware.</source>
        <translation>Die Reader-Firmware ist älter als dieses Programm. Die aktuelle Firmware flashen.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1335"/>
        <source>Check the board first: other boards report the same chip. The firmware of another board can leave outputs such as a heater switched on. If yours is a different one, choose &quot;Later&quot;, disconnect and pick it on the reader page.</source>
        <translation>Zuerst das Board prüfen: Andere Boards melden denselben Chip. Die Firmware eines anderen Boards kann Ausgänge wie eine Heizung eingeschaltet lassen. Bei einem anderen Board „Später“ wählen, trennen und es auf der Reader-Seite einstellen.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1380"/>
        <source>Firmware: v%1</source>
        <translation>Firmware: v%1</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1120"/>
        <source>Firmware (%1)</source>
        <translation>Firmware (%1)</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1263"/>
        <source>This board cannot use the %1.</source>
        <extracomment>%1 = reader, e.g. PN5180</extracomment>
        <translation>Dieses Board kann den %1 nicht nutzen.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1273"/>
        <source>Reader setting</source>
        <translation>Reader-Einstellung</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1338"/>
        <source>Firmware update needed</source>
        <translation>Firmware-Update nötig</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1342"/>
        <source>Update now</source>
        <translation>Jetzt aktualisieren</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1343"/>
        <source>Later</source>
        <translation>Später</translation>
    </message>
</context>
<context>
    <name>ReaderWifi</name>
    <message>
        <location filename="../src/core/readerwifi.cpp" line="74"/>
        <source>Choose the network in the settings of the reader.</source>
        <translation>Das Netzwerk wird in den Einstellungen des Readers gewählt.</translation>
    </message>
    <message>
        <location filename="../src/core/readerwifi.cpp" line="75"/>
        <source>The firmware of this reader offers no Wi-Fi.</source>
        <translation>Die Firmware dieses Readers bietet kein WLAN.</translation>
    </message>
    <message>
        <location filename="../src/core/readerwifi.cpp" line="76"/>
        <source>Choose the network in the settings of the reader. Its access password can be changed only over USB.</source>
        <translation>Das Netzwerk wird in den Einstellungen des Readers gewählt. Sein Zugriffspasswort lässt sich nur über USB ändern.</translation>
    </message>
    <message>
        <location filename="../src/core/readerwifi.cpp" line="77"/>
        <source>Network and access password can be changed only over USB.</source>
        <translation>Netzwerk und Zugriffspasswort lassen sich nur über USB ändern.</translation>
    </message>
    <message>
        <location filename="../src/core/readerwifi.cpp" line="92"/>
        <source>Wi-Fi network</source>
        <translation>WLAN</translation>
    </message>
    <message>
        <location filename="../src/core/readerwifi.cpp" line="97"/>
        <source>Join Wi-Fi network</source>
        <translation>WLAN verbinden</translation>
    </message>
    <message>
        <location filename="../src/core/readerwifi.cpp" line="106"/>
        <source>Forget Wi-Fi network</source>
        <translation>WLAN vergessen</translation>
    </message>
    <message>
        <location filename="../src/core/readerwifi.cpp" line="123"/>
        <location filename="../src/core/readerwifi.cpp" line="135"/>
        <source>Access password</source>
        <translation>Zugriffspasswort</translation>
    </message>
    <message>
        <location filename="../src/core/readerwifi.cpp" line="127"/>
        <source>The reader does something else; try again.</source>
        <translation>Der Reader macht gerade etwas anderes; noch einmal versuchen.</translation>
    </message>
    <message>
        <location filename="../src/core/readerwifi.cpp" line="143"/>
        <source>Look for new firmware</source>
        <translation>Nach neuer Firmware suchen</translation>
    </message>
    <message>
        <location filename="../src/core/readerwifi.cpp" line="149"/>
        <location filename="../src/core/readerwifi.cpp" line="177"/>
        <source>Cancelled.</source>
        <translation>Abgebrochen.</translation>
    </message>
</context>
<context>
    <name>ReleaseCheck</name>
    <message>
        <location filename="../src/core/releasecheck.cpp" line="57"/>
        <source>There is no release yet.</source>
        <translation>Es gibt noch kein Release.</translation>
    </message>
    <message>
        <location filename="../src/core/releasecheck.cpp" line="76"/>
        <source>The latest release tells no version.</source>
        <translation>Das neueste Release nennt keine Version.</translation>
    </message>
    <message>
        <location filename="../src/core/releasecheck.cpp" line="79"/>
        <source>Version %1 is available.</source>
        <extracomment>%1 = version number, e.g. 0.1.0</extracomment>
        <translation>Version %1 ist verfügbar.</translation>
    </message>
    <message>
        <location filename="../src/core/releasecheck.cpp" line="82"/>
        <source>The latest release is version %1: no update needed.</source>
        <extracomment>%1 = version number, e.g. 0.0.1</extracomment>
        <translation>Das neueste Release ist Version %1: kein Update nötig.</translation>
    </message>
</context>
<context>
    <name>SecretBackend</name>
    <message>
        <location filename="../src/core/secretbackend.cpp" line="13"/>
        <source>Entry not found.</source>
        <translation>Eintrag nicht gefunden.</translation>
    </message>
</context>
<context>
    <name>SectorScan</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSectorScan.cpp" line="42"/>
        <source>Trying the Bambu keys derived from UID %1 first.</source>
        <translation>Probiere zuerst die aus UID %1 abgeleiteten Bambu-Schlüssel.</translation>
    </message>
    <message>
        <location filename="../src/core/sectorscan.cpp" line="45"/>
        <location filename="../src/core/sectorscan.cpp" line="76"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSectorScan.cpp" line="22"/>
        <source>Sector scan</source>
        <translation>Sektor-Scan</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSectorScan.cpp" line="23"/>
        <source>The scan tries keys on every sector and writes the first block of each sector back unchanged to see whether writing works.</source>
        <translation>Der Scan probiert Schlüssel an jedem Sektor und schreibt den ersten Block jedes Sektors unverändert zurück, um zu sehen, ob das Schreiben klappt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSectorScan.cpp" line="25"/>
        <source>Start scan</source>
        <translation>Scan starten</translation>
    </message>
</context>
<context>
    <name>SendPasswordsDialog</name>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="197"/>
        <source>Send passwords to the display device</source>
        <translation>Passwörter an das Display-Gerät senden</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="212"/>
        <source>Select all</source>
        <translation>Alle auswählen</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="217"/>
        <source>Send</source>
        <translation>Senden</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="248"/>
        <source>Select a password in the list first.</source>
        <translation>Erst ein Passwort in der Liste auswählen.</translation>
    </message>
</context>
<context>
    <name>SettingsPage</name>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="97"/>
        <source>Settings</source>
        <translation>Einstellungen</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="156"/>
        <source>Tags I use</source>
        <translation>Tags, die ich nutze</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="164"/>
        <source>Spools from your server</source>
        <translation>Spulen von deinem Server</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="166"/>
        <source>Update databases</source>
        <translation>Datenbanken aktualisieren</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="175"/>
        <source>Send to the display</source>
        <translation>Ans Display senden</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="176"/>
        <source>Databases</source>
        <translation>Datenbanken</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="178"/>
        <source>Passwords</source>
        <translation>Passwörter</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="192"/>
        <source>Program</source>
        <translation>Programm</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="195"/>
        <source>System</source>
        <translation>System</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="195"/>
        <source>Light</source>
        <translation>Hell</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="195"/>
        <source>Dark</source>
        <translation>Dunkel</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="198"/>
        <source>Appearance</source>
        <translation>Aussehen</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="207"/>
        <location filename="../src/ui/settingspage.cpp" line="212"/>
        <location filename="../src/ui/settingspage.cpp" line="220"/>
        <source>Language</source>
        <translation>Sprache</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="208"/>
        <source>System language</source>
        <translation>Systemsprache</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="220"/>
        <source>The new language is used after restarting OmniSpool.</source>
        <translation>Die neue Sprache gilt nach einem Neustart von OmniSpool.</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="228"/>
        <source>Change</source>
        <translation>Ändern</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="230"/>
        <source>Spoolman server</source>
        <translation>Spoolman-Server</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="237"/>
        <source>Check for new version</source>
        <translation>Nach neuer Version suchen</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="240"/>
        <source>Version %1</source>
        <extracomment>%1 = version number, e.g. 0.0.1</extracomment>
        <translation>Version %1</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="249"/>
        <source>Tag passwords</source>
        <translation>Tag-Passwörter</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="253"/>
        <source>New...</source>
        <translation>Neu ...</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="255"/>
        <source>Export</source>
        <translation>Exportieren</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="257"/>
        <source>Import</source>
        <translation>Importieren</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="268"/>
        <source>Not available: built without libsodium.</source>
        <translation>Nicht verfügbar: ohne libsodium gebaut.</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="292"/>
        <source>Load now?</source>
        <translation>Jetzt laden?</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="294"/>
        <source>The database of %1 is not loaded yet.</source>
        <extracomment>%1 = tag type, e.g. TigerTag</extracomment>
        <translation>Die Datenbank von %1 ist noch nicht geladen.</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="295"/>
        <source>Load</source>
        <translation>Laden</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="350"/>
        <source>The display is up to date.</source>
        <translation>Das Display ist aktuell.</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="350"/>
        <source>The databases are up to date.</source>
        <translation>Die Datenbanken sind aktuell.</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="353"/>
        <source>Databases sent: %1</source>
        <extracomment>%1 = tag types, e.g. OpenSpool, Bambu Lab</extracomment>
        <translation>Datenbanken gesendet: %1</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="353"/>
        <source>Databases loaded: %1</source>
        <translation>Datenbanken geladen: %1</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="376"/>
        <source>Database not loaded</source>
        <translation>Datenbank nicht geladen</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="375"/>
        <source>Database of %1</source>
        <extracomment>%1 = date</extracomment>
        <translation>Datenbank vom %1</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="400"/>
        <source>Delete password</source>
        <translation>Passwort löschen</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="408"/>
        <source>Only until OmniSpool closes</source>
        <translation>Nur bis OmniSpool beendet wird</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="412"/>
        <source>None saved yet.</source>
        <translation>Noch keine gespeichert.</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="430"/>
        <source>Not entered yet</source>
        <translation>Noch nicht eingetragen</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="457"/>
        <source>Asking GitHub for the latest release ...</source>
        <translation>Frage GitHub nach dem neuesten Release ...</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="466"/>
        <source>The browser did not open: %1</source>
        <extracomment>%1 = address</extracomment>
        <translation>Der Browser ließ sich nicht öffnen: %1</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="475"/>
        <source>Open download page</source>
        <translation>Download-Seite öffnen</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="486"/>
        <source>Export tag passwords</source>
        <translation>Tag-Passwörter exportieren</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="487"/>
        <location filename="../src/ui/settingspage.cpp" line="504"/>
        <source>Password export (*.json)</source>
        <translation>Passwort-Export (*.json)</translation>
    </message>
    <message>
        <location filename="../src/ui/settingspage.cpp" line="503"/>
        <source>Import tag passwords</source>
        <translation>Tag-Passwörter importieren</translation>
    </message>
</context>
<context>
    <name>SpoolBanner</name>
    <message>
        <location filename="../src/ui/spoolbanner.cpp" line="28"/>
        <source>Do not link the tag</source>
        <translation>Tag nicht verknüpfen</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolbanner.cpp" line="76"/>
        <source>For spool %1. The tag is linked to it after writing.</source>
        <translation>Für Spule %1. Das Tag wird nach dem Schreiben mit ihr verknüpft.</translation>
    </message>
</context>
<context>
    <name>SpoolmanClient</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="516"/>
        <source>Enter the address of the Spoolman server.</source>
        <translation>Bitte die Adresse des Spoolman-Servers eingeben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="509"/>
        <source>The server address must start with http:// or https:// and name a host.</source>
        <translation>Die Serveradresse muss mit http:// oder https:// beginnen und einen Host nennen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="523"/>
        <source>Enter the user name and password in their own fields, not in the server address.</source>
        <translation>Benutzername und Passwort bitte in ihre eigenen Felder eingeben, nicht in die Serveradresse.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="526"/>
        <source>The server address must not contain &quot;?&quot; or &quot;#&quot;.</source>
        <translation>Die Serveradresse darf kein „?“ oder „#“ enthalten.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="579"/>
        <source>%1 only works on the computer itself. Enter the name or address the computer has in the network.</source>
        <extracomment>%1 = localhost or 127.0.0.1</extracomment>
        <translation>%1 funktioniert nur auf dem Computer selbst. Gib den Namen oder die Adresse ein, die der Computer im Netzwerk hat.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="802"/>
        <source>The Spoolman server did not answer within %1 s.</source>
        <translation>Der Spoolman-Server hat nicht innerhalb von %1 s geantwortet.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="806"/>
        <source>The Spoolman server cannot be reached: %1</source>
        <translation>Der Spoolman-Server ist nicht erreichbar: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="809"/>
        <source>The Spoolman server redirects to %1. Check the server address (http or https, base path).</source>
        <translation>Der Spoolman-Server leitet auf %1 um. Bitte die Serveradresse prüfen (http oder https, Basispfad).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="819"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="920"/>
        <source>The Spoolman server answered with HTTP %1.</source>
        <translation>Der Spoolman-Server antwortete mit HTTP %1.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="820"/>
        <source>The Spoolman server answered with HTTP %1: %2</source>
        <translation>Der Spoolman-Server antwortete mit HTTP %1: %2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1040"/>
        <source>Tag %1 is now not linked to anything: %2</source>
        <translation>Tag %1 ist jetzt mit nichts verknüpft: %2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="44"/>
        <source>Unexpected reply from the Spoolman server.</source>
        <translation>Unerwartete Antwort vom Spoolman-Server.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="902"/>
        <source>Spoolman %1 or newer is needed (this server: %2).</source>
        <translation>Spoolman %1 oder neuer wird benötigt (dieser Server: %2).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="904"/>
        <source>unknown</source>
        <translation>unbekannt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="759"/>
        <source>Invalid tag UID: %1</source>
        <translation>Ungültige Tag-UID: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="39"/>
        <source>Invalid tag UID or spool: %1, %2</source>
        <translation>Ungültige Tag-UID oder Spule: %1, %2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="568"/>
        <source>Server address, user name or password is too long for the device.</source>
        <translation>Serveradresse, Benutzername oder Passwort ist zu lang für das Gerät.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1024"/>
        <source>Tag %1 is already linked to spool %2.</source>
        <translation>Tag %1 ist schon mit Spule %2 verknüpft.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1027"/>
        <source>Tag %1 is already linked to filament %2.</source>
        <translation>Tag %1 ist schon mit Filament %2 verknüpft.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="986"/>
        <source>spool %1</source>
        <translation>Spule %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="987"/>
        <source>filament %1</source>
        <translation>Filament %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="989"/>
        <source>Unlinking tag %1 from %2 failed: %3</source>
        <translation>Lösen von Tag %1 von %2 fehlgeschlagen: %3</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="765"/>
        <source>Spool %1 has no linked tag.</source>
        <translation>Spule %1 hat kein verknüpftes Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="996"/>
        <source>Tag %1 was no longer linked to spool %2.</source>
        <translation>Tag %1 war schon nicht mehr mit Spule %2 verknüpft.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="998"/>
        <source>Unlinking tag %1 from spool %2 failed: %3</source>
        <translation>Lösen von Tag %1 von Spule %2 fehlgeschlagen: %3</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1002"/>
        <source>Tag %1 unlinked from spool %2.</source>
        <translation>Tag %1 von Spule %2 gelöst.</translation>
    </message>
</context>
<context>
    <name>SpoolmanLink</name>
    <message>
        <location filename="../src/core/spoolmanlink.cpp" line="71"/>
        <source>No password is saved for this Spoolman server; no login is sent.</source>
        <translation>Für diesen Spoolman-Server ist kein Passwort gespeichert; es wird keine Anmeldung gesendet.</translation>
    </message>
    <message>
        <location filename="../src/core/spoolmanlink.cpp" line="73"/>
        <source>The saved Spoolman password belongs to %1; no login is sent to this server.</source>
        <extracomment>%1 = server address</extracomment>
        <translation>Das gespeicherte Spoolman-Passwort gehört zu %1; an diesen Server wird keine Anmeldung gesendet.</translation>
    </message>
    <message>
        <location filename="../src/core/spoolmanlink.cpp" line="108"/>
        <source>Reading the saved Spoolman password failed: %1</source>
        <translation>Lesen des gespeicherten Spoolman-Passworts fehlgeschlagen: %1</translation>
    </message>
    <message>
        <location filename="../src/core/spoolmanlink.cpp" line="126"/>
        <source>Another Spoolman request is still running.</source>
        <translation>Eine andere Spoolman-Anfrage läuft noch.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1616"/>
        <source>Unencrypted connection</source>
        <translation>Unverschlüsselte Verbindung</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1617"/>
        <source>%1 uses http:// without encryption. The user name and password can be read on the way to the server.

Send them anyway? An https:// address (e.g. through a reverse proxy) avoids this.</source>
        <translation>%1 nutzt http:// ohne Verschlüsselung. Benutzername und Passwort können auf dem Weg zum Server mitgelesen werden.

Trotzdem senden? Eine https://-Adresse (z. B. über einen Reverse Proxy) vermeidet das.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1644"/>
        <source>Nothing sent: the password goes over http:// only after you confirm the warning.</source>
        <translation>Nichts gesendet: Über http:// geht das Passwort erst nach Bestätigung der Warnung raus.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1818"/>
        <source>Connected to Spoolman %1.</source>
        <translation>Mit Spoolman %1 verbunden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1819"/>
        <source>Connected to Spoolman %1. Linking tags needs Spoolman %2 or newer.</source>
        <translation>Mit Spoolman %1 verbunden. Zum Verknüpfen von Tags wird Spoolman %2 oder neuer benötigt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1826"/>
        <source>Tag %1 linked to spool %2.</source>
        <translation>Tag %1 mit Spule %2 verknüpft.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1596"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1745"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1753"/>
        <source>spool %1</source>
        <translation>Spule %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1331"/>
        <source>Density or diameter of this filament is unknown, and Spoolman needs both for a new one. Choose another filament or create it in Spoolman first.</source>
        <translation>Dichte oder Durchmesser dieses Filaments ist unbekannt, und Spoolman braucht für ein neues beides. Anderes Filament wählen oder es zuerst in Spoolman anlegen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1357"/>
        <source>Bambu Lab spools have two tags. If this is the second one, choose its spool, else the filament.</source>
        <translation>Bambu-Lab-Spulen haben zwei Tags. Ist das hier das zweite, die Spule wählen, sonst das Filament.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1746"/>
        <source>filament %1</source>
        <translation>Filament %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1749"/>
        <source>Move tag</source>
        <translation>Tag umhängen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1576"/>
        <source>Unlink tag</source>
        <translation>Tag lösen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="264"/>
        <source>Lighter than the empty spool</source>
        <translation>Leichter als die leere Spule</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="267"/>
        <source>Nothing left: use &quot;Spool empty&quot;</source>
        <translation>Nichts übrig: „Spule leer“ nehmen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="294"/>
        <source>By number</source>
        <translation>Nach Nummer</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="295"/>
        <source>Newest first</source>
        <translation>Neueste zuerst</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="296"/>
        <source>Last used first</source>
        <translation>Zuletzt benutzt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="297"/>
        <source>By brand</source>
        <translation>Nach Marke</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="298"/>
        <source>By material</source>
        <translation>Nach Material</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="299"/>
        <source>By location</source>
        <translation>Nach Lagerort</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="300"/>
        <source>Least left first</source>
        <translation>Wenig übrig zuerst</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="419"/>
        <source>No spool found</source>
        <translation>Keine Spule gefunden</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="420"/>
        <source>No spool without tag found</source>
        <translation>Keine Spule ohne Tag gefunden</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="421"/>
        <source>Every spool has a tag</source>
        <translation>Jede Spule hat ein Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1565"/>
        <source>There is no filament data on this tag.</source>
        <translation>Auf diesem Tag stehen keine Filamentdaten.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1595"/>
        <source>Is the spool empty?</source>
        <translation>Ist die Spule leer?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1600"/>
        <source>This puts %1 into the archive of Spoolman with 0 g left.</source>
        <extracomment>%1 = &quot;spool 5 (Prusament PLA Galaxy Black)&quot;</extracomment>
        <translation>%1 kommt in Spoolman ins Archiv, Rest 0 g.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1602"/>
        <source>This puts %1 into the archive of Spoolman with 0 g left. Its tags can then be linked to new spools.</source>
        <translation>%1 kommt in Spoolman ins Archiv, Rest 0 g. Ihre Tags werden frei für neue Spulen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1604"/>
        <source>This puts %1 into the archive of Spoolman with 0 g left. Its tag can then be linked to a new spool.</source>
        <translation>%1 kommt in Spoolman ins Archiv, Rest 0 g. Ihr Tag wird frei für eine neue Spule.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1606"/>
        <source>Spool is empty</source>
        <translation>Spule ist leer</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1751"/>
        <source>Tag %1 is linked to %2. Unlink it there and link it to %3?</source>
        <extracomment>%1 = tag UID, %2 and %3 = &quot;spool 5 (Prusament PLA Galaxy Black)&quot;</extracomment>
        <translation>Tag %1 ist mit %2 verknüpft. Dort lösen und mit %3 verknüpfen?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1760"/>
        <source>Spool #%1 was created, but the tag is not linked: %2</source>
        <extracomment>%1 = spool number, %2 = reason</extracomment>
        <translation>Spule #%1 ist angelegt, aber das Tag ist nicht verknüpft: %2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1825"/>
        <source>Spool #%1 created and linked to the tag.</source>
        <translation>Spule #%1 angelegt und mit dem Tag verknüpft.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1830"/>
        <source>Tag %1 belongs to spool %2.</source>
        <translation>Tag %1 gehört zu Spule %2.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1837"/>
        <source>No spool or filament is linked to tag %1.</source>
        <translation>Mit Tag %1 ist keine Spule und kein Filament verknüpft.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1841"/>
        <source>Tag %1 belongs to filament %2.</source>
        <translation>Tag %1 gehört zu Filament %2.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1842"/>
        <source>Tag %1 belongs to filament %2 (%3).</source>
        <translation>Tag %1 gehört zu Filament %2 (%3).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1848"/>
        <source>Spool %1: %2 g left.</source>
        <extracomment>%2 = grams</extracomment>
        <translation>Spule %1: Rest %2 g.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1851"/>
        <source>Spool %1 is in the archive.</source>
        <translation>Spule %1 ist im Archiv.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1854"/>
        <source>Spool %1 has no location now.</source>
        <translation>Spule %1 hat jetzt keinen Lagerort.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1856"/>
        <source>Location of spool %1: %2</source>
        <extracomment>%1 = spool number, %2 = its place</extracomment>
        <translation>Lagerort von Spule %1: %2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1578"/>
        <source>Unlink tag %1 from spool %2 in Spoolman? The data on the tag stays.</source>
        <translation>Tag %1 in Spoolman von Spule %2 lösen? Die Daten auf dem Tag bleiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="1585"/>
        <source>Unlink these tags from spool %1 in Spoolman? The data on the tags stays.

%2</source>
        <extracomment>%1 = spool number, %2 = tag UIDs, one per line</extracomment>
        <translation>Diese Tags in Spoolman von Spule %1 lösen? Die Daten auf den Tags bleiben.

%2</translation>
    </message>
</context>
<context>
    <name>SpoolmanTab</name>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="384"/>
        <source>e.g. http://spoolman.local:7912</source>
        <translation>z. B. http://spoolman.local:7912</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="387"/>
        <source>only if the server asks for a login</source>
        <translation>nur wenn der Server eine Anmeldung verlangt</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="274"/>
        <source>Links a tag to a spool in Spoolman. Nothing is written onto the tag, so any tag works.</source>
        <translation>Verknüpft ein Tag mit einer Spule in Spoolman. Auf das Tag wird nichts geschrieben, deshalb geht jedes Tag.</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="307"/>
        <source>Find by tag</source>
        <translation>Tag suchen</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="309"/>
        <source>Weigh...</source>
        <translation>Wiegen...</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="388"/>
        <source>Clearing the user name also deletes the saved password.</source>
        <translation>Benutzername leeren löscht auch das gespeicherte Passwort.</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="393"/>
        <source>Saved in the system keychain and never shown.</source>
        <translation>Wird im System-Schlüsselbund gespeichert und nie angezeigt.</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="394"/>
        <source>Kept only until OmniSpool closes (no system keychain).</source>
        <translation>Wird nur bis zum Beenden von OmniSpool behalten (kein System-Schlüsselbund).</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="261"/>
        <source>Refresh</source>
        <translation>Aktualisieren</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="727"/>
        <source>Remaining</source>
        <translation>Rest</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="557"/>
        <source>Select a spool in the list first.</source>
        <translation>Erst eine Spule in der Liste auswählen.</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="525"/>
        <source>Another Spoolman request is still running; try again afterwards.</source>
        <translation>Eine andere Spoolman-Anfrage läuft noch; danach erneut versuchen.</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="904"/>
        <source>Read tag UID</source>
        <translation>Tag-UID lesen</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="243"/>
        <source>Search</source>
        <translation>Suche</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="249"/>
        <location filename="../src/ui/spoolmantab.cpp" line="250"/>
        <source>Order</source>
        <translation>Reihenfolge</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="257"/>
        <source>Without tag</source>
        <translation>Ohne Tag</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="259"/>
        <source>Archived spools</source>
        <translation>Archivierte Spulen</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="278"/>
        <source>Enter server...</source>
        <translation>Server eintragen ...</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="293"/>
        <source>Change location</source>
        <translation>Lagerort ändern</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="298"/>
        <location filename="../src/ui/spoolmantab.cpp" line="729"/>
        <source>Location</source>
        <translation>Lagerort</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="299"/>
        <source>Write tag</source>
        <translation>Tag beschreiben</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="301"/>
        <source>Link tag</source>
        <translation>Tag verknüpfen</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="303"/>
        <source>New spool...</source>
        <translation>Neue Spule...</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="305"/>
        <source>Unlink tag</source>
        <translation>Tag lösen</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="311"/>
        <source>Spool empty...</source>
        <translation>Spule leer...</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="323"/>
        <location filename="../src/ui/spoolmantab.cpp" line="379"/>
        <source>Spoolman server</source>
        <translation>Spoolman-Server</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="371"/>
        <source>Read tag</source>
        <translation>Tag lesen</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="397"/>
        <source>Address</source>
        <translation>Adresse</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="399"/>
        <source>User name</source>
        <translation>Benutzername</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="400"/>
        <source>Password</source>
        <translation>Passwort</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="482"/>
        <source>Saved Spoolman password deleted.</source>
        <translation>Gespeichertes Spoolman-Passwort gelöscht.</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="483"/>
        <source>Deleting the saved Spoolman password failed: %1</source>
        <translation>Löschen des gespeicherten Spoolman-Passworts fehlgeschlagen: %1</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="500"/>
        <source>Saving the Spoolman password failed: %1</source>
        <translation>Speichern des Spoolman-Passworts fehlgeschlagen: %1</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="502"/>
        <source>Spoolman password saved.</source>
        <translation>Spoolman-Passwort gespeichert.</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="534"/>
        <source>If it needs one, enter it in the settings under Spoolman server.</source>
        <translation>Falls er eins braucht, in den Einstellungen unter Spoolman-Server eintragen.</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="560"/>
        <source>Shows the spool the tag is linked to.</source>
        <translation>Zeigt die Spule, mit der das Tag verknüpft ist.</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="570"/>
        <source>The spool is in the archive already.</source>
        <translation>Die Spule ist schon im Archiv.</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="577"/>
        <source>Creates the spool of the tag on the reader in Spoolman.</source>
        <translation>Legt die Spule des Tags auf dem Reader in Spoolman an.</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="670"/>
        <source>used %1</source>
        <extracomment>%1 = date</extracomment>
        <translation>benutzt %1</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="672"/>
        <source>archived</source>
        <translation>archiviert</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="725"/>
        <source>%1 of %2 g</source>
        <translation>%1 von %2 g</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="728"/>
        <source>Tag</source>
        <translation>Tag</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="728"/>
        <source>none</source>
        <translation>keins</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="728"/>
        <source>linked</source>
        <translation>verknüpft</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="729"/>
        <source>none</source>
        <comment>location</comment>
        <translation>keiner</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="905"/>
        <location filename="../src/ui/spoolmantab.cpp" line="1066"/>
        <source>Place the tag on the reader ...</source>
        <translation>Tag auf den Reader legen ...</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="504"/>
        <source>The Spoolman password is kept only until OmniSpool closes (no system keychain).</source>
        <translation>Das Spoolman-Passwort wird nur bis zum Beenden von OmniSpool behalten (kein System-Schlüsselbund).</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="652"/>
        <source>%1 g</source>
        <translation>%1 g</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="660"/>
        <source>Archived</source>
        <translation>Archiviert</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="961"/>
        <source>The tag is written, but not linked to spool %1.</source>
        <translation>Das Tag ist beschrieben, aber nicht mit Spule %1 verknüpft.</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="988"/>
        <source>Only links to spools can be removed here; this link stays.</source>
        <translation>Hier lassen sich nur Verknüpfungen mit Spulen lösen; diese bleibt bestehen.</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="1018"/>
        <source>Unlink the tags of this spool...</source>
        <translation>Tags dieser Spule lösen ...</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="1025"/>
        <source>No tag is linked to this spool.</source>
        <translation>Mit dieser Spule ist kein Tag verknüpft.</translation>
    </message>
</context>
<context>
    <name>SpoolmanTransfer</name>
    <message>
        <location filename="../src/core/spoolmantransfer.cpp" line="25"/>
        <source>Save the Spoolman server %1 on the display device? It replaces the server and login saved there.</source>
        <extracomment>%1 = server address</extracomment>
        <translation>Den Spoolman-Server %1 auf dem Display-Gerät speichern? Er ersetzt den dort gespeicherten Server samt Anmeldung.</translation>
    </message>
    <message>
        <location filename="../src/core/spoolmantransfer.cpp" line="28"/>
        <source>No login is sent.</source>
        <translation>Es wird keine Anmeldung gesendet.</translation>
    </message>
    <message>
        <location filename="../src/core/spoolmantransfer.cpp" line="31"/>
        <location filename="../src/core/spoolmantransfer.cpp" line="158"/>
        <location filename="../src/core/spoolmantransfer.cpp" line="161"/>
        <source>Send the Spoolman server</source>
        <translation>Spoolman-Server senden</translation>
    </message>
    <message>
        <location filename="../src/core/spoolmantransfer.cpp" line="53"/>
        <source>The connected reader cannot save a Spoolman server. This needs a display device (LCDWIKI ES3C40P) with current firmware, connected over USB.</source>
        <translation>Der verbundene Reader kann keinen Spoolman-Server speichern. Dafür ist ein Display-Gerät (LCDWIKI ES3C40P) mit aktueller Firmware nötig, verbunden über USB.</translation>
    </message>
    <message>
        <location filename="../src/core/spoolmantransfer.cpp" line="59"/>
        <source>Spoolman server saved on the device.</source>
        <translation>Spoolman-Server auf dem Gerät gespeichert.</translation>
    </message>
    <message>
        <location filename="../src/core/spoolmantransfer.cpp" line="64"/>
        <source>The password goes over USB in clear text. The device saves it encrypted, the key is on its microSD card: anyone who has the device and the card can read it.</source>
        <translation>Das Passwort geht im Klartext über USB. Das Gerät speichert es verschlüsselt, der Schlüssel liegt auf seiner microSD-Karte: Wer Gerät und Karte hat, kann es lesen.</translation>
    </message>
</context>
<context>
    <name>TagAnalyzer</name>
    <message>
        <location filename="../src/core/taganalyzer.cpp" line="38"/>
        <source>Another tag analysis is still running.</source>
        <translation>Es läuft noch eine andere Tag-Analyse.</translation>
    </message>
    <message>
        <location filename="../src/core/taganalyzer.cpp" line="48"/>
        <location filename="../src/core/taganalyzer.cpp" line="75"/>
        <source>Analyse tag</source>
        <translation>Tag analysieren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="134"/>
        <source>Sector %1: try key %4 %2 of %3</source>
        <extracomment>%1 = sector, %2 = key number, %3 = number of keys, %4 = A or B</extracomment>
        <translation>Sektor %1: Schlüssel %4 %2 von %3 probieren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="130"/>
        <source>Identify the tag</source>
        <translation>Tag erkennen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="143"/>
        <source>Sector %1: read the access bits</source>
        <extracomment>%1 = sector</extracomment>
        <translation>Sektor %1: Zugriffsbits lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="147"/>
        <source>Check whether block 0 is writable (nothing is written)</source>
        <translation>Prüfen, ob Block 0 beschreibbar ist (schreibt nichts)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="149"/>
        <source>Check for a MIFARE Classic magic tag with a wrong SAK (nothing is written)</source>
        <translation>Auf ein MIFARE-Classic-Magic-Tag mit falschem SAK prüfen (es wird nichts geschrieben)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="152"/>
        <source>Read the NTAG memory</source>
        <translation>NTAG-Speicher lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="154"/>
        <source>Read the NTAG memory with password %1 of %2</source>
        <extracomment>%1 = password number, %2 = number of passwords</extracomment>
        <translation>NTAG-Speicher mit Passwort %1 von %2 lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="162"/>
        <source>Read the NFC-V memory</source>
        <translation>NFC-V-Speicher lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="164"/>
        <source>Read the tag memory</source>
        <translation>Speicher des Tags lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="166"/>
        <source>Read the page protection (ICODE SLIX2)</source>
        <translation>Seitenschutz lesen (ICODE SLIX2)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="168"/>
        <source>Read the NXP signature (ICODE SLIX2)</source>
        <translation>NXP-Signatur lesen (ICODE SLIX2)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="640"/>
        <source>The tag reports %1 blocks; this device reads at most %2.</source>
        <extracomment>%1 = blocks of the tag, %2 = limit</extracomment>
        <translation>Das Tag meldet %1 Blöcke; dieses Gerät liest höchstens %2.</translation>
    </message>
    <message>
        <location filename="../src/core/taganalyzer.cpp" line="139"/>
        <source>Fetch the stored tag password</source>
        <translation>Gespeichertes Tag-Passwort holen</translation>
    </message>
</context>
<context>
    <name>TagCloneFlow</name>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="63"/>
        <source>Read the tag to clone</source>
        <translation>Quell-Tag lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="506"/>
        <source>Read the tag to clone first.</source>
        <translation>Zuerst das Quell-Tag lesen.</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="91"/>
        <source>Clone</source>
        <translation>Klonen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="484"/>
        <source>The tag could not be read: %1</source>
        <translation>Das Tag ließ sich nicht lesen: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="489"/>
        <source>%1 cannot be cloned: %2</source>
        <extracomment>%1 = tag, %2 = reasons</extracomment>
        <translation>%1 lässt sich nicht klonen: %2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="493"/>
        <source>Ready to clone: %1.</source>
        <extracomment>%1 = tag</extracomment>
        <translation>Bereit zum Klonen: %1.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="606"/>
        <source>OK: clone written and compared, UID %1.</source>
        <translation>OK: Klon geschrieben und verglichen, UID %1.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="610"/>
        <source>The clone does not read back as written. Place the tag again and repeat writing; only what differs is written.</source>
        <translation>Der Klon liest sich nicht so zurück wie geschrieben. Tag neu auflegen und das Schreiben wiederholen; geschrieben wird nur, was abweicht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="612"/>
        <source>The clone was written but could not be read back: %1</source>
        <translation>Der Klon wurde geschrieben, ließ sich aber nicht zurücklesen: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="536"/>
        <source>Tag %1 already holds exactly this content; nothing written. Is the tag you cloned still on the reader?</source>
        <extracomment>%1 = UID</extracomment>
        <translation>Tag %1 hat schon genau diesen Inhalt; nichts geschrieben. Liegt noch das Quell-Tag auf dem Reader?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="432"/>
        <source>Write the clone of %1 onto tag %2?</source>
        <extracomment>%1 = tag that was read, %2 = tag on the reader</extracomment>
        <translation>Den Klon von %1 auf Tag %2 schreiben?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="440"/>
        <source>The tag is not empty (content: %1); it is overwritten.</source>
        <extracomment>%1 = content, e.g. OpenSpool</extracomment>
        <translation>Das Tag ist nicht leer (Inhalt: %1); es wird überschrieben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="444"/>
        <source>The UID is copied, too: the tag gets UID %1.</source>
        <translation>Die UID kommt mit: Das Tag bekommt die UID %1.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="446"/>
        <source>Only the content is copied: the tag keeps its UID %1.</source>
        <translation>Nur der Inhalt wird kopiert: Das Tag behält seine UID %1.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="450"/>
        <source>A FUID tag takes the UID only once and keeps it for good.</source>
        <translation>Ein FUID-Tag nimmt die UID nur einmal an und behält sie für immer.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="452"/>
        <source>The AMS writes to block 0 of Gen 2 (CUID) tags and can make them unusable (Bambu Research Group RFID Tag Guide, issue #41).</source>
        <translation>Das AMS schreibt auf Block 0 von Gen-2-Tags (CUID) und kann sie unbrauchbar machen (Bambu Research Group RFID Tag Guide, Issue #41).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="603"/>
        <source>OK: clone written and compared, UID %1. The tag is not sealed, and the AMS ignores unsealed UFUID tags.</source>
        <extracomment>%1 = UID</extracomment>
        <translation>OK: Klon geschrieben und verglichen, UID %1. Das Tag ist nicht versiegelt, und das AMS ignoriert unversiegelte UFUID-Tags.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="471"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="557"/>
        <source>Clone tag</source>
        <translation>Tag klonen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="473"/>
        <source>Write</source>
        <translation>Schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="558"/>
        <source>Writing the clone onto tag %1 ...</source>
        <translation>Schreibe den Klon auf Tag %1 ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="580"/>
        <source>Writing the clone stopped: %1 Place the tag again and repeat writing to continue.</source>
        <translation>Das Schreiben des Klons ist abgebrochen: %1 Zum Fortsetzen das Tag neu auflegen und noch einmal schreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="587"/>
        <source>Compare the clone</source>
        <translation>Klon vergleichen</translation>
    </message>
</context>
<context>
    <name>TagResetFlow</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="109"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="224"/>
        <source>Reset not possible: %1</source>
        <translation>Zurücksetzen nicht möglich: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="145"/>
        <source>Reset cancelled; the tag was not changed.</source>
        <translation>Zurücksetzen abgebrochen; das Tag wurde nicht verändert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="169"/>
        <source>Resetting tag %1 ...</source>
        <translation>Setze Tag %1 zurück ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="249"/>
        <source>Reset of tag %1 stopped: %2 Place the tag again and repeat the reset to continue.</source>
        <translation>Zurücksetzen von Tag %1 abgebrochen: %2 Tag erneut auflegen und das Zurücksetzen wiederholen, um fortzufahren.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="79"/>
        <source>Reset tag</source>
        <translation>Tag zurücksetzen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="74"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="273"/>
        <source>Reset</source>
        <translation>Zurücksetzen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="102"/>
        <source>Tag %1 is on the reader instead of tag %2; nothing was reset.</source>
        <extracomment>%1 = UID on the reader, %2 = UID of the tag to reset</extracomment>
        <translation>Auf dem Reader liegt Tag %1 statt Tag %2; nichts zurückgesetzt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="260"/>
        <source>Tag reset.</source>
        <translation>Tag zurückgesetzt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="271"/>
        <source>%1

The UID stays.</source>
        <extracomment>%1 = what is erased</extracomment>
        <translation>%1

Die UID bleibt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="275"/>
        <source>I know what I am doing and want to erase this tag.</source>
        <translation>Ich weiß, was ich tue, und will dieses Tag löschen.</translation>
    </message>
</context>
<context>
    <name>TagResetJob</name>
    <message>
        <location filename="../src/core/tagreset.cpp" line="66"/>
        <source>Another reset is still running.</source>
        <translation>Es läuft noch ein anderes Zurücksetzen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="17"/>
        <source>Nothing to reset.</source>
        <translation>Nichts zurückzusetzen.</translation>
    </message>
    <message>
        <location filename="../src/core/tagreset.cpp" line="60"/>
        <source>Reset tag</source>
        <translation>Tag zurücksetzen</translation>
    </message>
</context>
<context>
    <name>TigerTag</name>
    <message>
        <location filename="../src/core/tigertag.cpp" line="207"/>
        <source>--data: %1 has no usable value.</source>
        <extracomment>%1 = key</extracomment>
        <translation>--data: %1 hat keinen brauchbaren Wert.</translation>
    </message>
    <message>
        <location filename="../src/core/tigertag.cpp" line="225"/>
        <source>--data: product %1 is not in the TigerTag data.</source>
        <extracomment>%1 = product number</extracomment>
        <translation>--data: Produkt %1 steht nicht in den TigerTag-Daten.</translation>
    </message>
    <message>
        <location filename="../src/core/tigertag.cpp" line="331"/>
        <source>--data: unknown key %1.</source>
        <extracomment>%1 = key</extracomment>
        <translation>--data: unbekannter Schlüssel %1.</translation>
    </message>
</context>
<context>
    <name>TigerTagDb</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdDatabases.cpp" line="61"/>
        <source>Download failed: %1</source>
        <translation>Download fehlgeschlagen: %1</translation>
    </message>
</context>
<context>
    <name>TigerTagRead</name>
    <message>
        <location filename="../src/core/tigertagread.cpp" line="15"/>
        <source>TigerTag: read the tag</source>
        <translation>TigerTag: Tag lesen</translation>
    </message>
    <message>
        <location filename="../src/core/tigertagread.cpp" line="28"/>
        <source>Reading the tag ... (place the tag on the reader)</source>
        <translation>Tag wird gelesen ... (Tag auf den Reader legen)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTigerTagFlow.cpp" line="45"/>
        <source>TigerTags are NFC Forum Type 2 tags such as NTAG213.</source>
        <translation>TigerTags sind NFC-Forum-Type-2-Tags wie NTAG213.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTigerTagFlow.cpp" line="47"/>
        <source>The tag holds no TigerTag data.</source>
        <translation>Auf dem Tag sind keine TigerTag-Daten.</translation>
    </message>
</context>
<context>
    <name>TigerTagTab</name>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="223"/>
        <source>full spool</source>
        <translation>volle Spule</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="156"/>
        <source>Series</source>
        <translation>Serie</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="161"/>
        <source>Product</source>
        <translation>Produkt</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="162"/>
        <source>Own values</source>
        <translation>Eigene Werte</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="164"/>
        <source>Choose a brand to see its products, or enter your own values.</source>
        <translation>Marke auswählen, dann erscheinen ihre Produkte, oder eigene Werte eingeben.</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="210"/>
        <source>Finish</source>
        <translation>Oberfläche</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="211"/>
        <source>Second finish</source>
        <translation>Zweite Oberfläche</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="212"/>
        <source>Color codes</source>
        <translation>Farbcodes</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="214"/>
        <source>Bed temperature</source>
        <translation>Betttemperatur</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="215"/>
        <location filename="../src/ui/tigertagtab.cpp" line="663"/>
        <source>Drying</source>
        <translation>Trocknen</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="216"/>
        <location filename="../src/ui/tigertagtab.cpp" line="665"/>
        <source>Weight</source>
        <translation>Gewicht</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="217"/>
        <source>Diameter in mm</source>
        <translation>Durchmesser in mm</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="235"/>
        <source>Remaining</source>
        <translation>Rest</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="236"/>
        <source>Transmission distance (TD)</source>
        <translation>Lichtdurchlass (TD)</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="237"/>
        <source>Message</source>
        <translation>Nachricht</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="248"/>
        <source>On NTAG213, NTAG215 or NTAG216.</source>
        <translation>Auf NTAG213, NTAG215 oder NTAG216.</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="338"/>
        <source>none</source>
        <translation>keine</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="661"/>
        <source>Nozzle</source>
        <translation>Düse</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="662"/>
        <source>Bed</source>
        <translation>Bett</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="664"/>
        <source>Diameter</source>
        <translation>Durchmesser</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="666"/>
        <source>SKU</source>
        <translation>Artikelnr.</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="683"/>
        <source>Enter the color as 6 hex digits, e.g. FF8800.</source>
        <translation>Gib die Farbe mit 6 Hexziffern ein, z. B. FF8800.</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="727"/>
        <source>No filament: %1, %2</source>
        <extracomment>%1 = material, %2 = brand</extracomment>
        <translation>Kein Filament: %1, %2</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="734"/>
        <source>The tag is prepared for TigerTag, but holds no data yet.</source>
        <translation>Das Tag ist für TigerTag vorbereitet, enthält aber noch keine Daten.</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="736"/>
        <source>This product is not in the list. Update the databases in the settings.</source>
        <translation>Dieses Produkt steht nicht in der Liste. Aktualisiere die Datenbanken in den Einstellungen.</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="738"/>
        <source>Certified by the manufacturer.</source>
        <translation>Vom Hersteller zertifiziert.</translation>
    </message>
</context>
<context>
    <name>TigerTagWrite</name>
    <message>
        <location filename="../src/core/tigertagwrite.cpp" line="48"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTigerTagFlow.cpp" line="132"/>
        <source>Write TigerTag</source>
        <translation>TigerTag schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTigerTagFlow.cpp" line="16"/>
        <source>Only TigerTag and TigerTag+ can be written.</source>
        <translation>Nur TigerTag und TigerTag+ lassen sich schreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTigerTagFlow.cpp" line="18"/>
        <source>Choose a product.</source>
        <translation>Wähle ein Produkt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTigerTagFlow.cpp" line="20"/>
        <source>OmniSpool writes filament only.</source>
        <translation>OmniSpool schreibt nur Filament.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTigerTagFlow.cpp" line="22"/>
        <source>Choose a material.</source>
        <translation>Wähle ein Material.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTigerTagFlow.cpp" line="24"/>
        <source>Choose a diameter.</source>
        <translation>Wähle einen Durchmesser.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTigerTagFlow.cpp" line="27"/>
        <source>The lowest temperature is above the highest.</source>
        <translation>Die niedrigste Temperatur liegt über der höchsten.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTigerTagFlow.cpp" line="29"/>
        <source>The weight is too large.</source>
        <translation>Das Gewicht ist zu groß.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTigerTagFlow.cpp" line="31"/>
        <source>The TD must be between %1 and %2.</source>
        <translation>Der TD-Wert muss zwischen %1 und %2 liegen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTigerTagFlow.cpp" line="35"/>
        <source>The message is too long.</source>
        <translation>Die Nachricht ist zu lang.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTigerTagFlow.cpp" line="37"/>
        <source>More is left than the spool weighs.</source>
        <translation>Der Rest ist größer als das Gewicht der Spule.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTigerTagFlow.cpp" line="55"/>
        <source>This is a certified TigerTag+ of the manufacturer. Writing deletes its signature, and it cannot be restored.</source>
        <translation>Das ist ein zertifiziertes TigerTag+ des Herstellers. Beim Schreiben geht seine Signatur verloren und lässt sich nicht wiederherstellen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTigerTagFlow.cpp" line="57"/>
        <source>Delete the signature</source>
        <translation>Signatur löschen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTigerTagFlow.cpp" line="153"/>
        <source>TigerTag written and checked.</source>
        <translation>TigerTag geschrieben und geprüft.</translation>
    </message>
</context>
<context>
    <name>Type5Write</name>
    <message>
        <location filename="../src/core/type5write.cpp" line="59"/>
        <source>NFC-V block</source>
        <translation>NFC-V-Block</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscType5Flow.cpp" line="68"/>
        <source>Write block</source>
        <translation>Block schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscType5Flow.cpp" line="65"/>
        <source>Write block %1 of tag %2?

Now: %3
New: %4</source>
        <extracomment>%1 = block, %2 = UID, %3 = old bytes, %4 = new bytes</extracomment>
        <translation>Block %1 von Tag %2 schreiben?

Jetzt: %3
Neu: %4</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscType5Flow.cpp" line="70"/>
        <source>Write</source>
        <translation>Schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscType5Flow.cpp" line="80"/>
        <source>Write NFC-V block</source>
        <translation>NFC-V-Block schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscType5Flow.cpp" line="125"/>
        <source>The tag refused to write block %1 (error %2).</source>
        <extracomment>%1 = block, %2 = error code of the tag, hex</extracomment>
        <translation>Das Tag hat das Schreiben von Block %1 abgelehnt (Fehler %2).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscType5Flow.cpp" line="126"/>
        <source>Writing block %1 failed; it may be damaged, write it again.</source>
        <translation>Schreiben von Block %1 fehlgeschlagen; er kann beschädigt sein, bitte neu schreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscType5Flow.cpp" line="119"/>
        <source>Read NFC-V block</source>
        <translation>NFC-V-Block lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscType5Flow.cpp" line="136"/>
        <source>Block %1 was written but could not be read back.</source>
        <translation>Block %1 wurde geschrieben, ließ sich aber nicht zurücklesen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscType5Flow.cpp" line="139"/>
        <source>Block %1 reads back as %2, not as written.</source>
        <extracomment>%1 = block, %2 = bytes on the tag</extracomment>
        <translation>Block %1 enthält danach %2, nicht das Geschriebene.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscType5Flow.cpp" line="143"/>
        <source>Block %1 of tag %2 written and read back: %3.</source>
        <extracomment>%1 = block, %2 = UID, %3 = bytes</extracomment>
        <translation>Block %1 von Tag %2 geschrieben und zurückgelesen: %3.</translation>
    </message>
</context>
<context>
    <name>WebFetch</name>
    <message>
        <location filename="../src/core/webfetch.cpp" line="62"/>
        <source>Download failed: %1</source>
        <translation>Download fehlgeschlagen: %1</translation>
    </message>
</context>
<context>
    <name>WeighDialog</name>
    <message>
        <location filename="../src/ui/weighdialog.cpp" line="56"/>
        <source>Weigh spool %1</source>
        <translation>Spule %1 wiegen</translation>
    </message>
    <message>
        <location filename="../src/ui/weighdialog.cpp" line="68"/>
        <source>Weight on the scale</source>
        <translation>Gewicht auf der Waage</translation>
    </message>
    <message>
        <location filename="../src/ui/weighdialog.cpp" line="69"/>
        <source>Empty spool</source>
        <translation>Davon leere Spule</translation>
    </message>
    <message>
        <location filename="../src/ui/weighdialog.cpp" line="111"/>
        <source>Remaining: %1 g</source>
        <extracomment>%1 = grams</extracomment>
        <translation>Rest: %1 g</translation>
    </message>
    <message>
        <location filename="../src/ui/weighdialog.cpp" line="112"/>
        <source>before: %1 g</source>
        <translation>bisher %1 g</translation>
    </message>
</context>
<context>
    <name>WifiDialog</name>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="29"/>
        <source>Wi-Fi of the reader</source>
        <translation>WLAN des Readers</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="40"/>
        <source>Network</source>
        <translation>Netz</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="56"/>
        <source>empty for an open network</source>
        <translation>leer bei einem offenen Netz</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="57"/>
        <source>Name:</source>
        <translation>Name:</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="57"/>
        <source>Password:</source>
        <translation>Passwort:</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="68"/>
        <source>Connect and save</source>
        <translation>Verbinden und speichern</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="70"/>
        <source>Forget network</source>
        <translation>Netz vergessen</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="78"/>
        <source>Access password (optional)</source>
        <translation>Zugriffspasswort (freiwillig)</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="86"/>
        <source>new password</source>
        <translation>neues Passwort</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="87"/>
        <source>Set password</source>
        <translation>Passwort setzen</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="89"/>
        <source>Remove password</source>
        <translation>Passwort entfernen</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="97"/>
        <source>Firmware</source>
        <translation>Firmware</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="147"/>
        <source>Setting the access password ...</source>
        <translation>Setze das Zugriffspasswort ...</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="157"/>
        <source>The reader asks for the latest release ...</source>
        <translation>Der Reader fragt nach dem neuesten Release ...</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="173"/>
        <source>The latest release tells no version.</source>
        <translation>Das neueste Release nennt keine Version.</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="230"/>
        <source>Saved network: %1. The reader is not connected to it now.</source>
        <translation>Gespeichertes Netz: %1. Der Reader ist gerade nicht damit verbunden.</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="65"/>
        <source>The reader stores the password unencrypted: anyone who has the board can read it.</source>
        <translation>Der Reader speichert das Passwort unverschlüsselt: Wer das Board hat, kann es auslesen.</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="102"/>
        <source>Check for new firmware</source>
        <translation>Nach neuer Firmware suchen</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="104"/>
        <location filename="../src/ui/wifidialog.cpp" line="279"/>
        <location filename="../src/ui/wifidialog.cpp" line="294"/>
        <source>Install</source>
        <translation>Installieren</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="115"/>
        <source>Cancel</source>
        <translation>Abbrechen</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="136"/>
        <source>The reader joins %1 ...</source>
        <translation>Der Reader verbindet sich mit %1 ...</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="174"/>
        <source>Firmware v%1 is available.</source>
        <translation>Firmware v%1 ist verfügbar.</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="175"/>
        <source>The reader runs v%1, the latest release has v%2: no update needed.</source>
        <translation>Der Reader läuft mit v%1, das neueste Release hat v%2: kein Update nötig.</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="185"/>
        <source>The reader loads the firmware: %1 %</source>
        <translation>Der Reader lädt die Firmware: %1 %</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="228"/>
        <location filename="../src/ui/wifidialog.cpp" line="258"/>
        <source>The reader has no network yet.</source>
        <translation>Der Reader hat noch kein Netz.</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="232"/>
        <source>Connected to %1 as %2 (%3).</source>
        <extracomment>%1 = network, %2 = name of the reader, %3 = its address</extracomment>
        <translation>Verbunden mit %1 als %2 (%3).</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="235"/>
        <source>Choose the connection &quot;Wi-Fi&quot; to use the reader without a cable.</source>
        <translation>Mit der Verbindung „WLAN“ lässt sich der Reader ohne Kabel benutzen.</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="239"/>
        <source>A password is set.</source>
        <translation>Ein Passwort ist gesetzt.</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="240"/>
        <source>Everyone in your network can use this reader and change its firmware. A password prevents that, but does not encrypt the data.</source>
        <translation>Jeder im Netz kann diesen Reader benutzen und seine Firmware ändern. Ein Passwort verhindert das, verschlüsselt die Daten aber nicht.</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="274"/>
        <source>No password is set.</source>
        <translation>Es ist kein Passwort gesetzt.</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="278"/>
        <source>Check for new firmware first.</source>
        <translation>Erst nach neuer Firmware suchen.</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="279"/>
        <source>Install v%1</source>
        <translation>v%1 installieren</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="282"/>
        <source>The reader runs firmware v%1.</source>
        <translation>Der Reader läuft mit Firmware v%1.</translation>
    </message>
</context>
<context>
    <name>WriteGate</name>
    <message>
        <location filename="../src/core/writegate.cpp" line="27"/>
        <source>%1: checking the tag</source>
        <extracomment>%1 = mode, e.g. OpenSpool</extracomment>
        <translation>%1: Tag wird geprüft</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscGate.cpp" line="40"/>
        <source>%1: checking the tag ... (place it on the reader)</source>
        <extracomment>%1 = mode, e.g. OpenSpool</extracomment>
        <translation>%1: Prüfe das Tag ... (auf den Reader legen)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscGate.cpp" line="51"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscGate.cpp" line="61"/>
        <source>%1: nothing written. %2</source>
        <extracomment>%1 = mode, %2 = reason
----------
%1 = mode, %2 = reasons</extracomment>
        <translation>%1: Nichts geschrieben. %2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscGate.cpp" line="80"/>
        <source>The tag changed after the check; nothing written.</source>
        <translation>Nach der Prüfung liegt ein anderes Tag auf dem Reader; nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscGate.cpp" line="114"/>
        <source>Keep the tag on the reader until writing is done.</source>
        <translation>Das Tag liegen lassen, bis das Schreiben fertig ist.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscGate.cpp" line="115"/>
        <source>Keep the tag on the reader until writing is done. Removed too early, it can become unusable for good.</source>
        <translation>Das Tag liegen lassen, bis das Schreiben fertig ist. Zu früh entfernt, kann es dauerhaft unbrauchbar werden.</translation>
    </message>
</context>
<context>
    <name>exportcrypto</name>
    <message>
        <location filename="../src/core/exportcrypto.cpp" line="78"/>
        <location filename="../src/core/exportcrypto.cpp" line="116"/>
        <source>The encryption library could not be initialized.</source>
        <translation>Die Verschlüsselungsbibliothek ließ sich nicht initialisieren.</translation>
    </message>
    <message>
        <location filename="../src/core/exportcrypto.cpp" line="69"/>
        <source>The export password needs at least %1 characters.</source>
        <translation>Das Export-Passwort braucht mindestens %1 Zeichen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscPasswordExport.cpp" line="162"/>
        <source>For the display device, the export password needs %1 to %2 characters: only a–z, A–Z, digits and ASCII symbols.</source>
        <translation>Für das Display-Gerät braucht das Export-Passwort %1 bis %2 Zeichen: nur a–z, A–Z, Ziffern und ASCII-Zeichen.</translation>
    </message>
    <message>
        <location filename="../src/core/exportcrypto.cpp" line="92"/>
        <location filename="../src/core/exportcrypto.cpp" line="130"/>
        <source>Not enough memory to derive the key.</source>
        <translation>Nicht genug Arbeitsspeicher, um den Schlüssel abzuleiten.</translation>
    </message>
    <message>
        <location filename="../src/core/exportcrypto.cpp" line="61"/>
        <source>This build has no encryption support (libsodium).</source>
        <translation>Dieser Build hat keine Verschlüsselung (libsodium).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscPasswordExport.cpp" line="65"/>
        <source>The file is not an OmniSpool password export.</source>
        <translation>Die Datei ist kein OmniSpool-Passwort-Export.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscPasswordExport.cpp" line="68"/>
        <source>The password export is damaged.</source>
        <translation>Der Passwort-Export ist beschädigt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscPasswordExport.cpp" line="75"/>
        <source>Wrong export password or damaged file.</source>
        <translation>Falsches Export-Passwort oder beschädigte Datei.</translation>
    </message>
</context>
<context>
    <name>filamentcheck</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="152"/>
        <source>The filament type %1 does not fit the material %2.</source>
        <extracomment>%1 = filament type, %2 = material</extracomment>
        <translation>Der Filamenttyp %1 passt nicht zum Material %2.</translation>
    </message>
    <message>
        <location filename="../src/core/filamentcheck.cpp" line="20"/>
        <source>The color code %1 does not fit the color %2 (%3).</source>
        <extracomment>%1 = color code, %2 = color, %3 = its color code</extracomment>
        <translation>Der Farbcode %1 passt nicht zur Farbe %2 (%3).</translation>
    </message>
</context>
<context>
    <name>magicclone</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMagicClone.cpp" line="21"/>
        <source>Switch the field on</source>
        <translation>Feld einschalten</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMagicClone.cpp" line="21"/>
        <source>Switch the field off</source>
        <translation>Feld ausschalten</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMagicClone.cpp" line="57"/>
        <source>Block %1: start writing</source>
        <extracomment>%1 = block number</extracomment>
        <translation>Block %1: Schreiben beginnen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMagicClone.cpp" line="61"/>
        <source>Block %1: send the data</source>
        <extracomment>%1 = block number</extracomment>
        <translation>Block %1: Daten senden</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMagicClone.cpp" line="39"/>
        <source>Unlock the tag (Gen 1, command 40)</source>
        <translation>Tag entsperren (Gen 1, Befehl 40)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMagicClone.cpp" line="40"/>
        <source>Unlock the tag (Gen 1, command 43)</source>
        <translation>Tag entsperren (Gen 1, Befehl 43)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMagicClone.cpp" line="71"/>
        <source>Seal the tag, step 1 of 2</source>
        <translation>Tag versiegeln, Schritt 1 von 2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMagicClone.cpp" line="73"/>
        <source>Seal the tag, step 2 of 2</source>
        <translation>Tag versiegeln, Schritt 2 von 2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMagicClone.cpp" line="97"/>
        <source>Block 0: write UID %1</source>
        <extracomment>%1 = UID</extracomment>
        <translation>Block 0: UID %1 schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMagicClone.cpp" line="112"/>
        <source>Blocks %1 to %2: write and read back</source>
        <extracomment>%1 = first block, %2 = last block</extracomment>
        <translation>Blöcke %1 bis %2: schreiben und zurücklesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMagicClone.cpp" line="127"/>
        <source>Block %1: write (Gen 4)</source>
        <extracomment>%1 = block number</extracomment>
        <translation>Block %1: schreiben (Gen 4)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="444"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMagicClone.cpp" line="42"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMagicClone.cpp" line="153"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="155"/>
        <source>Check that the same tag is on the reader</source>
        <translation>Prüfen, ob dasselbe Tag auf dem Reader liegt</translation>
    </message>
</context>
<context>
    <name>mfc</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="191"/>
        <source>MAD: unexpected length.</source>
        <translation>MAD: unerwartete Länge.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="195"/>
        <source>MAD: checksum wrong.</source>
        <translation>MAD: Prüfsumme falsch.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="203"/>
        <source>MAD2 (sector 16): checksum wrong.</source>
        <translation>MAD2 (Sektor 16): Prüfsumme falsch.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="227"/>
        <source>MAD: no NDEF sector.</source>
        <translation>MAD: kein NDEF-Sektor.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="248"/>
        <source>The data does not fit on the MIFARE Classic tag: %1 bytes needed, %2 available.</source>
        <extracomment>%1 = needed bytes, %2 = available bytes</extracomment>
        <translation>Die Daten passen nicht auf das MIFARE-Classic-Tag: %1 Bytes nötig, %2 vorhanden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="319"/>
        <source>read A|B, write A|B (transport)</source>
        <translation>Lesen A|B, Schreiben A|B (Transportzustand)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="321"/>
        <source>read A|B, write never, decrement A|B (value block)</source>
        <translation>Lesen A|B, Schreiben nie, Verringern A|B (Wertblock)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="323"/>
        <source>read A|B, write never</source>
        <translation>Lesen A|B, Schreiben nie</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="325"/>
        <source>read B, write B</source>
        <translation>Lesen B, Schreiben B</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="327"/>
        <source>read A|B, write B</source>
        <translation>Lesen A|B, Schreiben B</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="329"/>
        <source>read B, write never</source>
        <translation>Lesen B, Schreiben nie</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="331"/>
        <source>read A|B, write B, increment B, decrement A|B (value block)</source>
        <translation>Lesen A|B, Schreiben B, Erhöhen B, Verringern A|B (Wertblock)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="333"/>
        <source>read never, write never</source>
        <translation>Lesen nie, Schreiben nie</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="342"/>
        <source>key A write A; access bits read A, write never; key B read A, write A</source>
        <translation>Schlüssel A Schreiben A; Zugriffsbits Lesen A, Schreiben nie; Schlüssel B Lesen A, Schreiben A</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="344"/>
        <source>key A write A; access bits read A, write A; key B read A, write A (transport)</source>
        <translation>Schlüssel A Schreiben A; Zugriffsbits Lesen A, Schreiben A; Schlüssel B Lesen A, Schreiben A (Transportzustand)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="346"/>
        <source>keys never writable; access bits read A, write never; key B read A</source>
        <translation>Schlüssel nie beschreibbar; Zugriffsbits Lesen A, Schreiben nie; Schlüssel B Lesen A</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="348"/>
        <source>key A write B; access bits read A|B, write B; key B write B</source>
        <translation>Schlüssel A Schreiben B; Zugriffsbits Lesen A|B, Schreiben B; Schlüssel B Schreiben B</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="350"/>
        <source>key A write B; access bits read A|B, write never; key B write B</source>
        <translation>Schlüssel A Schreiben B; Zugriffsbits Lesen A|B, Schreiben nie; Schlüssel B Schreiben B</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="352"/>
        <source>keys never writable; access bits read A|B, write B</source>
        <translation>Schlüssel nie beschreibbar; Zugriffsbits Lesen A|B, Schreiben B</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="355"/>
        <source>keys and access bits never writable (locked for good)</source>
        <translation>Schlüssel und Zugriffsbits nie beschreibbar (dauerhaft gesperrt)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="410"/>
        <source>NDEF needs a MIFARE Classic 1K or 4K tag.</source>
        <translation>NDEF braucht ein MIFARE-Classic-1K- oder -4K-Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="415"/>
        <source>Key B must have 6 bytes.</source>
        <translation>Schlüssel B muss 6 Bytes haben.</translation>
    </message>
</context>
<context>
    <name>ntag</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscNtag.cpp" line="91"/>
        <source>Unexpected answer from the reader (NTAG data).</source>
        <translation>Unerwartete Antwort vom Reader (NTAG-Daten).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscNtag.cpp" line="102"/>
        <source>The tag is locked (read-only) and cannot be written.</source>
        <translation>Das Tag ist gesperrt (nur lesbar) und lässt sich nicht beschreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscNtag.cpp" line="107"/>
        <source>Unsupported NDEF version in the capability container (%1).</source>
        <translation>Nicht unterstützte NDEF-Version im Capability Container (%1).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscNtag.cpp" line="116"/>
        <source>The tag is not NDEF formatted (capability container %1).</source>
        <translation>Das Tag ist nicht NDEF-formatiert (Capability Container %1).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscNtag.cpp" line="123"/>
        <source>The data does not fit on the %1: %2 bytes needed, %3 available.</source>
        <extracomment>%1 = tag type, %2 = needed bytes, %3 = available bytes</extracomment>
        <translation>Die Daten passen nicht auf das %1: %2 Bytes nötig, %3 vorhanden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscNtag.cpp" line="205"/>
        <source>none</source>
        <translation>keiner</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscNtag.cpp" line="207"/>
        <source>locked (read-only)</source>
        <translation>gesperrt (nur lesbar)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscNtag.cpp" line="210"/>
        <source>password for reading and writing (from page %1)</source>
        <translation>Passwort für Lesen und Schreiben (ab Seite %1)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscNtag.cpp" line="211"/>
        <source>password for writing (from page %1)</source>
        <translation>Passwort für Schreiben (ab Seite %1)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscNtag.cpp" line="213"/>
        <source>%1, UID %2, NDEF memory %3 bytes, protection: %4</source>
        <extracomment>%1 = type, %2 = UID, %3 = bytes, %4 = protection</extracomment>
        <translation>%1, UID %2, NDEF-Speicher %3 Bytes, Schutz: %4</translation>
    </message>
</context>
<context>
    <name>openspool</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="229"/>
        <source>Brand is missing.</source>
        <translation>Marke fehlt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="231"/>
        <source>Filament type is missing.</source>
        <translation>Filamenttyp fehlt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="222"/>
        <source>Color code must have 6 hex digits (RRGGBB, e.g. FF8800).</source>
        <translation>Der Farbcode braucht 6 Hex-Ziffern (RRGGBB, z. B. FF8800).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="235"/>
        <source>Enter both nozzle temperatures, the lower one first, at most %1 °C.</source>
        <translation>Beide Düsentemperaturen angeben, die niedrigere zuerst, höchstens %1 °C.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="238"/>
        <source>Weight must be a positive whole number (grams).</source>
        <translation>Das Gewicht muss eine positive ganze Zahl sein (Gramm).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="241"/>
        <source>Diameter must be a positive number (mm).</source>
        <translation>Der Durchmesser muss eine positive Zahl sein (mm).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="384"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="440"/>
        <source>This is not an OpenSpool tag.</source>
        <translation>Das ist kein OpenSpool-Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="427"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="435"/>
        <source>The OpenSpool data on the tag is damaged.</source>
        <translation>Die OpenSpool-Daten auf dem Tag sind beschädigt.</translation>
    </message>
</context>
<context>
    <name>opt</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="124"/>
        <source>%1: unknown value %2.</source>
        <extracomment>%1 = field, %2 = value</extracomment>
        <translation>%1: unbekannter Wert %2.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="133"/>
        <source>%1: %2 is outside %3 to %4.</source>
        <extracomment>%1 = field, %2 = value, %3 = lowest, %4 = highest</extracomment>
        <translation>%1: %2 liegt außerhalb von %3 bis %4.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="178"/>
        <source>%1 expects %2.</source>
        <extracomment>%1 = field, %2 = what it expects</extracomment>
        <translation>%1 erwartet %2.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="187"/>
        <source>a whole number</source>
        <translation>eine ganze Zahl</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="193"/>
        <source>a number</source>
        <translation>eine Zahl</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="199"/>
        <source>a text</source>
        <translation>einen Text</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="213"/>
        <source>a list</source>
        <translation>eine Liste</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="216"/>
        <source>%1: at most %2 items.</source>
        <extracomment>%1 = field, %2 = items allowed</extracomment>
        <translation>%1: höchstens %2 Einträge.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="233"/>
        <source>a color as #RRGGBB or #RRGGBBAA</source>
        <translation>eine Farbe als #RRGGBB oder #RRGGBBAA</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="240"/>
        <source>three numbers [L*, a*, b*]</source>
        <translation>drei Zahlen [L*, a*, b*]</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="243"/>
        <source>L* from 0 to 100, a* and b* from -150 to 150</source>
        <translation>L* von 0 bis 100, a* und b* von -150 bis 150</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="252"/>
        <source>a UUID</source>
        <translation>eine UUID</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="257"/>
        <source>true or false</source>
        <translation>true oder false</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="830"/>
        <source>The property %1 is set, but the property %2 it implies is not.</source>
        <extracomment>%1, %2 = material properties</extracomment>
        <translation>Die Eigenschaft %1 ist gesetzt, die daraus folgende Eigenschaft %2 aber nicht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="859"/>
        <source>OmniSpool cannot read tags of this size.</source>
        <translation>OmniSpool kann Tags dieser Größe nicht lesen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="860"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="868"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="910"/>
        <source>The tag holds no OpenPrintTag data.</source>
        <translation>Das Tag enthält keine OpenPrintTag-Daten.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="897"/>
        <source>OmniSpool cannot read this OpenPrintTag data (split record).</source>
        <translation>OmniSpool kann diese OpenPrintTag-Daten nicht lesen (geteilter Eintrag).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="1165"/>
        <source>Too much data: %1 bytes, at most %2 are possible.</source>
        <extracomment>%1 = bytes needed, %2 = bytes possible</extracomment>
        <translation>Zu viele Daten: %1 Bytes, höchstens %2 sind möglich.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="1171"/>
        <source>The data does not fit on this tag: %1 bytes needed, %2 available.</source>
        <extracomment>%1 = bytes needed, %2 = bytes on the tag</extracomment>
        <translation>Die Daten passen nicht auf dieses Tag: %1 Bytes nötig, %2 vorhanden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="635"/>
        <source>unknown_fields.%1.%2</source>
        <extracomment>%1 = region, %2 = key in hex</extracomment>
        <translation>unknown_fields.%1.%2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="642"/>
        <source>%1: the key is not one CBOR item in hex.</source>
        <translation>%1: der Schlüssel ist kein einzelnes CBOR-Element in Hex.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="646"/>
        <source>%1: the value is not one CBOR item in hex.</source>
        <translation>%1: der Wert ist kein einzelnes CBOR-Element in Hex.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="655"/>
        <source>Unknown field %1.%2.</source>
        <extracomment>%1 = region, %2 = field</extracomment>
        <translation>Unbekanntes Feld %1.%2.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="447"/>
        <source>%1 (%2) is greater than %3 (%4).</source>
        <extracomment>%1, %3 = fields, %2, %4 = values</extracomment>
        <translation>%1 (%2) ist größer als %3 (%4).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="202"/>
        <source>%1 is too long: %3 bytes, at most %2 (umlauts count twice).</source>
        <extracomment>%1 = field, %2 = bytes allowed, %3 = bytes given</extracomment>
        <translation>%1 ist zu lang: %3 Bytes, höchstens %2 (Umlaute zählen doppelt).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="457"/>
        <source>The OpenPrintTag data on the tag is damaged.</source>
        <translation>Die OpenPrintTag-Daten auf dem Tag sind beschädigt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="766"/>
        <source>%1 must be greater than 0.</source>
        <extracomment>%1 = field</extracomment>
        <translation>%1 muss größer als 0 sein.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="767"/>
        <source>%1 must not be negative.</source>
        <translation>%1 darf nicht negativ sein.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="1056"/>
        <source>Invalid tag size %1.</source>
        <translation>Ungültige Tag-Größe %1.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="1071"/>
        <source>The tag is too small for OpenPrintTag.</source>
        <translation>Das Tag ist zu klein für OpenPrintTag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="1081"/>
        <source>Unable to fill the NDEF message for tag size %1.</source>
        <translation>Die NDEF-Nachricht lässt sich für die Tag-Größe %1 nicht füllen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="1111"/>
        <source>NDEF message size %1, expected %2.</source>
        <translation>NDEF-Nachricht hat %1 Bytes, erwartet %2.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="1160"/>
        <source>The tag has no %1 region.</source>
        <translation>Das Tag hat keinen %1-Bereich.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="182"/>
        <source>OpenPrintTag needs an NFC-V tag (ISO 15693).</source>
        <translation>OpenPrintTag braucht ein NFC-V-Tag (ISO 15693).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="236"/>
        <source>The field material_class is required.</source>
        <translation>Das Feld material_class ist Pflicht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="245"/>
        <source>Recommended fields missing: %1.</source>
        <extracomment>%1 = field names</extracomment>
        <translation>Empfohlene Felder fehlen: %1.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="274"/>
        <source>The tag is too small for OpenPrintTag (%1 bytes of user memory).</source>
        <extracomment>%1 = bytes</extracomment>
        <translation>Das Tag ist zu klein für OpenPrintTag (%1 Bytes Nutzerspeicher).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="306"/>
        <source>Blocks that cannot be written: %1. %2</source>
        <extracomment>%1 = block list, %2 = first reason</extracomment>
        <translation>Nicht beschreibbare Blöcke: %1. %2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="331"/>
        <source>Only ICODE SLIX2 tags can be protected.</source>
        <translation>Nur ICODE-SLIX2-Tags lassen sich schützen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="332"/>
        <source>OmniSpool cannot protect this tag: its data is laid out differently. Reset it first.</source>
        <translation>OmniSpool kann das Tag nicht schützen: Seine Daten sind anders angeordnet. Setze es zuerst zurück.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="334"/>
        <source>The protection of this tag can never be changed again.</source>
        <translation>Der Schutz dieses Tags lässt sich nie mehr ändern.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="381"/>
        <source>The page protection does not end where the aux region starts.</source>
        <translation>Der Seitenschutz endet nicht dort, wo der aux-Bereich beginnt.</translation>
    </message>
</context>
<context>
    <name>taganalysis</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="66"/>
        <source>per sector</source>
        <translation>je Sektor</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="86"/>
        <source>invalid</source>
        <translation>ungültig</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="93"/>
        <source>block %1: %2</source>
        <translation>Block %1: %2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="97"/>
        <source>data: %1</source>
        <translation>Daten: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="99"/>
        <source>trailer: %1</source>
        <translation>Trailer: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="116"/>
        <source>no known key fits</source>
        <translation>kein bekannter Schlüssel passt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagAnalysis.cpp" line="274"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="119"/>
        <source>unknown</source>
        <translation>unbekannt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="127"/>
        <source>Sector</source>
        <translation>Sektor</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="127"/>
        <source>Key A</source>
        <translation>Schlüssel A</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="128"/>
        <source>Key B</source>
        <translation>Schlüssel B</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="129"/>
        <source>Access bits</source>
        <translation>Zugriffsbits</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="150"/>
        <source>Access bits:</source>
        <translation>Zugriffsbits:</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagAnalysis.cpp" line="113"/>
        <source>certified</source>
        <translation>zertifiziert</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagAnalysis.cpp" line="115"/>
        <source>signature of another tag</source>
        <translation>Signatur eines anderen Tags</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagAnalysis.cpp" line="276"/>
        <source>empty</source>
        <translation>leer</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagAnalysis.cpp" line="280"/>
        <source>other NDEF data</source>
        <translation>andere NDEF-Daten</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagAnalysis.cpp" line="284"/>
        <source>partly in the transport state</source>
        <translation>teilweise im Transportzustand</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="194"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="195"/>
        <source>Chip:</source>
        <translation>Chip:</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="200"/>
        <source>Magic:</source>
        <translation>Magic:</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="204"/>
        <source>Content:</source>
        <translation>Inhalt:</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="209"/>
        <source>Sectors:</source>
        <translation>Sektoren:</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="210"/>
        <source>%1 of %2 open with known keys</source>
        <translation>%1 von %2 mit bekannten Schlüsseln geöffnet</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="219"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="283"/>
        <source>Block 0:</source>
        <extracomment>%1 = SAK, %2 = ATQA, both hex</extracomment>
        <translation>Block 0:</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="222"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="225"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="242"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="254"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="289"/>
        <source>Memory:</source>
        <translation>Speicher:</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="232"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="278"/>
        <source>Password:</source>
        <translation>Passwort:</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="229"/>
        <source>set, not known to OmniSpool</source>
        <translation>gesetzt, OmniSpool nicht bekannt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="231"/>
        <source>set, the factory password fits</source>
        <translation>gesetzt, das Auslieferungspasswort passt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="227"/>
        <source>set, the stored password fits</source>
        <translation>gesetzt, das gespeicherte Passwort passt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="214"/>
        <source>writable (magic tag)</source>
        <translation>beschreibbar (Magic-Tag)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="216"/>
        <source>not writable (original chip, sealed or write-once tag; a used Gen 2 tag only after a reset)</source>
        <translation>nicht beschreibbar (Original-Chip, versiegeltes oder einmal beschreibbares Tag; ein benutztes Gen-2-Tag erst nach dem Zurücksetzen)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="236"/>
        <source>CC:</source>
        <translation>CC:</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="237"/>
        <source>%1, delivered as %2</source>
        <translation>%1, ausgeliefert als %2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="242"/>
        <source>The memory could not be read.</source>
        <translation>Der Speicher konnte nicht gelesen werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="245"/>
        <source>%1 blocks of %2 bytes</source>
        <translation>%1 Blöcke mit je %2 Bytes</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="248"/>
        <source>Locked: %1</source>
        <extracomment>%1 = block list</extracomment>
        <translation>Gesperrt: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="252"/>
        <source>Not readable: %1</source>
        <extracomment>%1 = block list</extracomment>
        <translation>Nicht lesbar: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="269"/>
        <source>blocks %1: read and write need a password</source>
        <extracomment>%1 = block range</extracomment>
        <translation>Blöcke %1: Lesen und Schreiben brauchen ein Passwort</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="271"/>
        <source>blocks %1: writing needs a password</source>
        <translation>Blöcke %1: Schreiben braucht ein Passwort</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="275"/>
        <source>none</source>
        <translation>keines</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="277"/>
        <source>locked for good</source>
        <translation>dauerhaft festgelegt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="284"/>
        <source>SAK %1 and ATQA %2 make this MIFARE Classic magic tag claim another type, so readers no longer treat it as MIFARE Classic.</source>
        <translation>SAK %1 und ATQA %2 lassen dieses MIFARE-Classic-Magic-Tag einen anderen Typ melden; Reader behandeln es deshalb nicht mehr als MIFARE Classic.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="290"/>
        <source>Analysis of the memory is implemented for MIFARE Classic, NTAG213/215/216 and NFC-V tags.</source>
        <translation>Die Analyse des Speichers ist für MIFARE Classic, NTAG213/215/216 und NFC-V-Tags umgesetzt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="319"/>
        <source>Tag %1</source>
        <translation>Tag %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="222"/>
        <source>NTAG memory could not be read.</source>
        <translation>Der NTAG-Speicher konnte nicht gelesen werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="211"/>
        <source>not checked (needs a reader chip that can test it and a known key A of sector 0)</source>
        <translation>nicht geprüft (braucht einen Reader-Chip, der das prüfen kann, und einen bekannten Schlüssel A von Sektor 0)</translation>
    </message>
</context>
<context>
    <name>tagclone</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="86"/>
        <source>key A does not read the data.</source>
        <translation>Schlüssel A liest die Daten nicht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="89"/>
        <source>key B is not known (a tag never returns it); the clone gets 000000000000.</source>
        <translation>Schlüssel B ist nicht bekannt (ein Tag gibt ihn nie heraus); der Klon bekommt 000000000000.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="92"/>
        <source>locked for good; the clone stays writable.</source>
        <translation>Dauerhaft gesperrt; der Klon bleibt beschreibbar.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="105"/>
        <source>The password protection is not copied (a tag never returns its password).</source>
        <translation>Der Passwortschutz kommt nicht mit (ein Tag gibt sein Passwort nie heraus).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="108"/>
        <source>The tag is locked for good; the clone stays writable.</source>
        <translation>Das Tag ist dauerhaft gesperrt; der Klon bleibt beschreibbar.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="119"/>
        <source>Blocks not readable (password protection): %1.</source>
        <extracomment>%1 = block list</extracomment>
        <translation>Nicht lesbare Blöcke (Passwortschutz): %1.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="123"/>
        <source>Blocks are locked for good; the clone stays writable.</source>
        <translation>Blöcke sind dauerhaft gesperrt; der Klon bleibt beschreibbar.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="124"/>
        <source>Only the blocks are copied, not AFI, DSFID or passwords.</source>
        <translation>Kopiert werden nur die Blöcke, nicht AFI, DSFID oder Passwörter.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="173"/>
        <source>locked for good.</source>
        <translation>Dauerhaft gesperrt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="169"/>
        <source>the access bits do not allow writing.</source>
        <translation>Die Zugriffsbits erlauben kein Schreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="196"/>
        <source>Block 0: write UID %1</source>
        <extracomment>%1 = UID</extracomment>
        <translation>Block 0: UID %1 schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="205"/>
        <source>Write sector %1</source>
        <extracomment>%1 = sector</extracomment>
        <translation>Sektor %1 schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="232"/>
        <source>A Bambu Lab tag needs a tag that takes its UID: with another UID neither the AMS nor OmniSpool could open the clone.</source>
        <translation>Ein Bambu-Lab-Tag braucht ein Tag, das seine UID übernimmt: Mit einer anderen UID könnten weder das AMS noch OmniSpool den Klon öffnen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="280"/>
        <source>The content does not fit on the %1: %2 bytes needed, %3 available.</source>
        <extracomment>%1 = tag type, %2 = needed bytes, %3 = available bytes</extracomment>
        <translation>Der Inhalt passt nicht auf das %1: %2 Byte nötig, %3 vorhanden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="322"/>
        <source>Write the NTAG memory</source>
        <translation>NTAG-Speicher schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="335"/>
        <source>The clone needs %1 blocks of %2 bytes; this tag has %3 blocks of %4 bytes.</source>
        <extracomment>%1, %3 = blocks, %2, %4 = bytes per block</extracomment>
        <translation>Der Klon braucht %1 Blöcke zu %2 Byte; dieses Tag hat %3 Blöcke zu %4 Byte.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="361"/>
        <source>Write block %1</source>
        <extracomment>%1 = block</extracomment>
        <translation>Block %1 schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="368"/>
        <source>Blocks that cannot be written: %1. %2</source>
        <extracomment>%1 = block list, %2 = first reason</extracomment>
        <translation>Nicht beschreibbare Blöcke: %1. %2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="394"/>
        <source>Only MIFARE Classic, NTAG213/215/216 and NFC-V tags can be cloned.</source>
        <translation>Nur MIFARE-Classic-, NTAG213/215/216- und NFC-V-Tags lassen sich klonen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagClone.cpp" line="414"/>
        <source>A clone of a %1 needs the same kind of tag, not a %2.</source>
        <extracomment>%1 = chip that was read, %2 = chip on the reader</extracomment>
        <translation>Ein Klon von %1 braucht ein Tag derselben Art, nicht %2.</translation>
    </message>
</context>
<context>
    <name>tagid</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="138"/>
        <source>NTAG (unknown size)</source>
        <translation>NTAG (unbekannte Größe)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="139"/>
        <source> (7-byte UID)</source>
        <translation> (7-Byte-UID)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="152"/>
        <source>Unknown tag (SAK %1)</source>
        <translation>Unbekanntes Tag (SAK %1)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="201"/>
        <source>%1, UID %2, DSFID %3</source>
        <extracomment>%1 = chip, %2 = UID, %3 = DSFID</extracomment>
        <translation>%1, UID %2, DSFID %3</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="206"/>
        <source>, AFI %1</source>
        <translation>, AFI %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="209"/>
        <source>, %1 blocks of %2 bytes</source>
        <translation>, %1 Blöcke mit je %2 Bytes</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="215"/>
        <source>%1, UID %2, ATQA %3, SAK %4</source>
        <extracomment>%1 = chip, %2 = UID, %3 = ATQA, %4 = SAK</extracomment>
        <translation>%1, UID %2, ATQA %3, SAK %4</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="220"/>
        <source>, ATS %1</source>
        <translation>, ATS %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="257"/>
        <source>Gen 1a: UID changeable through the backdoor commands 40/43.</source>
        <translation>Gen 1a: UID über die Hintertür-Befehle 40/43 änderbar.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="259"/>
        <source>Gen 1b: backdoor command 40 without 43.</source>
        <translation>Gen 1b: Hintertür-Befehl 40 ohne 43.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="261"/>
        <source>USCUID/UFUID: configuration readable through the backdoor (sealable).</source>
        <translation>USCUID/UFUID: Konfiguration über die Hintertür lesbar (versiegelbar).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="263"/>
        <source>GDM: magic authentication (command 80).</source>
        <translation>GDM: Magic-Authentifizierung (Befehl 80).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="265"/>
        <source>Gen 2 (CUID): block 0 writable with normal write commands.</source>
        <translation>Gen 2 (CUID): Block 0 mit normalen Schreibbefehlen beschreibbar.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="267"/>
        <source>FUID: UID can be written once and is not written yet (AA55C396).</source>
        <translation>FUID: UID einmal beschreibbar und noch nicht beschrieben (AA55C396).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="269"/>
        <source>Gen 3: block 0 readable without authentication (APDU commands).</source>
        <translation>Gen 3: Block 0 ohne Authentifizierung lesbar (APDU-Befehle).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="271"/>
        <source>Gen 4 GTU (Ultimate): CF commands with the default password.</source>
        <translation>Gen 4 GTU (Ultimate): CF-Befehle mit dem Standardpasswort.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="273"/>
        <source>Magic NTAG21x: hidden configuration pages (F0h).</source>
        <translation>Magic-NTAG21x: versteckte Konfigurationsseiten (F0h).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="275"/>
        <source>%1 (unknown feature).</source>
        <translation>%1 (unbekannte Eigenschaft).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="304"/>
        <source>Bambu Lab: read original</source>
        <translation>Bambu Lab: Original lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="305"/>
        <source>Bambu Lab: clone target</source>
        <translation>Bambu Lab: Klon-Ziel</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="347"/>
        <source>The UID of this tag cannot be changed at the moment. If it is a Gen 2 tag (CUID), reset it first.</source>
        <translation>Die UID dieses Tags lässt sich im Moment nicht ändern. Wenn es ein Gen-2-Tag (CUID) ist, setze es zuerst zurück.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="411"/>
        <source>OpenSpool needs a MIFARE Classic tag with 1K or 4K</source>
        <translation>OpenSpool braucht ein MIFARE-Classic-Tag mit 1K oder 4K</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="447"/>
        <source>this reader cannot write clones yet</source>
        <translation>dieser Reader kann noch keine Klone schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="121"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="132"/>
        <source>%1 clone</source>
        <extracomment>%1 = NTAG model or ICODE SLIX2</extracomment>
        <translation>%1 (Klon)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="129"/>
        <source>%1 compatible</source>
        <extracomment>%1 = NTAG model</extracomment>
        <translation>%1-kompatibel</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="151"/>
        <source>MIFARE Ultralight, Ultralight C or NTAG203</source>
        <translation>MIFARE Ultralight, Ultralight C oder NTAG203</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="227"/>
        <source>This is no NFC-V tag (ISO 15693): %1</source>
        <extracomment>%1 = what the tag is</extracomment>
        <translation>Das ist kein NFC-V-Tag (ISO 15693): %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="234"/>
        <source>Unexpected answer from the reader (UID).</source>
        <translation>Unerwartete Antwort vom Reader (UID).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="242"/>
        <source>Not an NXP original: the tag may behave differently.</source>
        <translation>Kein NXP-Original: Das Tag kann sich anders verhalten.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="251"/>
        <source>Magic tag features not checked (the reader cannot probe).</source>
        <translation>Magic-Eigenschaften nicht geprüft (der Reader kann nicht prüfen).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="253"/>
        <source>No magic tag features found.</source>
        <translation>Keine Magic-Eigenschaften gefunden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="329"/>
        <source>A Bambu Lab clone needs a MIFARE Classic 1K tag.</source>
        <translation>Ein Bambu-Lab-Klon braucht ein MIFARE-Classic-1K-Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="331"/>
        <source>A Bambu Lab clone needs a tag with a 4-byte UID.</source>
        <translation>Ein Bambu-Lab-Klon braucht ein Tag mit 4-Byte-UID.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="341"/>
        <source>The AMS rejects Gen 1 tags.</source>
        <translation>Das AMS lehnt Gen-1-Tags ab.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="344"/>
        <source>OmniSpool cannot write Gen 3 tags.</source>
        <translation>OmniSpool kann Gen-3-Tags nicht beschreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="346"/>
        <source>OmniSpool cannot write GDM tags.</source>
        <translation>OmniSpool kann GDM-Tags nicht beschreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="389"/>
        <source>links the UID only, nothing is written onto the tag</source>
        <translation>verknüpft nur die UID, auf das Tag wird nichts geschrieben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="394"/>
        <source>NDEF on NTAG213, only if the data fits (144 bytes)</source>
        <translation>NDEF auf NTAG213, nur wenn die Daten passen (144 Bytes)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="395"/>
        <source>NDEF on %1</source>
        <translation>NDEF auf %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="397"/>
        <source>; magic NTAG: whether it behaves like a genuine NTAG is not tested</source>
        <translation>; Magic-NTAG: ob es sich wie ein echtes NTAG verhält, ist nicht getestet</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="400"/>
        <source>; not an NXP original, may behave differently</source>
        <translation>; kein NXP-Original, verhält sich womöglich anders</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="404"/>
        <source>NDEF on MIFARE Classic (NXP AN1304); of the known readers only OpenSpool&apos;s ESPHome firmware reads it</source>
        <translation>NDEF auf MIFARE Classic (NXP AN1304); von den bekannten Readern liest das nur die ESPHome-Firmware von OpenSpool</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="407"/>
        <source>; with a 7-byte UID only if built with ESPHome 2026.10.0 or newer</source>
        <translation>; mit 7-Byte-UID nur, wenn mit ESPHome 2026.10.0 oder neuer gebaut</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="413"/>
        <source>needs an NTAG21x or a MIFARE Classic 1K/4K tag</source>
        <translation>braucht ein NTAG21x- oder MIFARE-Classic-1K/4K-Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="415"/>
        <source>other NFC Forum Type 2 tags are planned (ROADMAP)</source>
        <translation>andere NFC-Forum-Type-2-Tags sind geplant (ROADMAP)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="417"/>
        <source>unknown chip</source>
        <translation>unbekannter Chip</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="424"/>
        <source>needs an ISO 15693 (NFC-V) tag such as ICODE SLIX2</source>
        <translation>braucht ein ISO-15693-Tag (NFC-V) wie ICODE SLIX2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="427"/>
        <source>NDEF on ICODE SLIX2, with password protection or lock if wanted</source>
        <translation>NDEF auf ICODE SLIX2, auf Wunsch mit Passwortschutz oder Sperre</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="429"/>
        <source>NDEF on NFC-V; protection only on ICODE SLIX2</source>
        <translation>NDEF auf NFC-V; Schutz nur auf ICODE SLIX2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="434"/>
        <source>needs an NTAG213, NTAG215 or NTAG216</source>
        <translation>braucht ein NTAG213, NTAG215 oder NTAG216</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="485"/>
        <source>Invalid UID: enter 8, 14, 16 or 20 hex digits.</source>
        <translation>Ungültige UID: 8, 14, 16 oder 20 Hex-Ziffern eingeben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="354"/>
        <source>only genuine Bambu Lab tags (keys derived from the UID)</source>
        <translation>nur echte Bambu-Lab-Tags (Schlüssel aus der UID abgeleitet)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="355"/>
        <source>Bambu Lab tags are MIFARE Classic 1K</source>
        <translation>Bambu-Lab-Tags sind MIFARE Classic 1K</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="442"/>
        <source>No magic tag found. A used Gen 2 tag (CUID) is only recognized when a clone is written.</source>
        <translation>Kein Magic-Tag erkannt. Ein benutztes Gen-2-Tag (CUID) wird erst beim Schreiben eines Klons erkannt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="451"/>
        <source>Gen 2 (CUID): the AMS can make the tag unusable</source>
        <translation>Gen 2 (CUID): das AMS kann das Tag unbrauchbar machen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="454"/>
        <source>FUID: the UID can be written only once</source>
        <translation>FUID: Die UID lässt sich nur einmal schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="458"/>
        <source>UFUID/USCUID: written through the backdoor, then sealed for good</source>
        <translation>UFUID/USCUID: über die Hintertür geschrieben, dann dauerhaft versiegelt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="462"/>
        <source>Gen 4 GTU: written through the backdoor with the default password</source>
        <translation>Gen 4 GTU: über die Hintertür mit dem Standardpasswort geschrieben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="107"/>
        <source>The UID of this tag cannot be changed.</source>
        <translation>Die UID dieses Tags lässt sich nicht ändern.</translation>
    </message>
</context>
<context>
    <name>tagkeys</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagKeys.cpp" line="145"/>
        <source>transport</source>
        <translation>Transport</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagKeys.cpp" line="147"/>
        <source>MAD</source>
        <translation>MAD</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagKeys.cpp" line="149"/>
        <source>NDEF</source>
        <translation>NDEF</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagKeys.cpp" line="151"/>
        <source>Bambu</source>
        <translation>Bambu</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagKeys.cpp" line="153"/>
        <source>saved data</source>
        <translation>gespeicherte Daten</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagKeys.cpp" line="155"/>
        <source>zero</source>
        <translation>Null</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagKeys.cpp" line="157"/>
        <source>password</source>
        <translation>Passwort</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagKeys.cpp" line="159"/>
        <source>readable</source>
        <translation>lesbar</translation>
    </message>
</context>
<context>
    <name>tagreport</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="338"/>
        <source>Modes:</source>
        <translation>Betriebsarten:</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="340"/>
        <source>possible</source>
        <translation>möglich</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="340"/>
        <source>not possible</source>
        <translation>nicht möglich</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="374"/>
        <source>Scan of tag UID %1, type %2:</source>
        <translation>Scan von Tag UID %1, Typ %2:</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="377"/>
        <source>  Sector %1: key %2 (%3), read: %4, write: %5</source>
        <translation>  Sektor %1: Schlüssel %2 (%3), Lesen: %4, Schreiben: %5</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="375"/>
        <source>yes</source>
        <translation>ja</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="164"/>
        <source>  No NDEF message.</source>
        <translation>  Keine NDEF-Nachricht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="166"/>
        <source>  NDEF message (%1 bytes) is empty or damaged.</source>
        <translation>  NDEF-Nachricht (%1 Bytes) ist leer oder beschädigt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="169"/>
        <source>  NDEF record: TNF %1, type &quot;%2&quot;, %3 bytes</source>
        <translation>  NDEF-Eintrag: TNF %1, Typ „%2“, %3 Bytes</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="346"/>
        <source>%1: %2 (%3)</source>
        <extracomment>%1 = mode, %2 = possible or not, %3 = note</extracomment>
        <translation>%1: %2 (%3)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="375"/>
        <source>NO</source>
        <translation>NEIN</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="384"/>
        <source>%1 of %2 sectors writable.</source>
        <translation>%1 von %2 Sektoren beschreibbar.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="392"/>
        <source>  Capability container: %1</source>
        <translation>  Capability Container: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="393"/>
        <source>  Lock bytes (static, dynamic): %1</source>
        <translation>  Sperrbytes (statisch, dynamisch): %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="395"/>
        <source>  AUTH0 %1, ACCESS %2 (PROT %3, CFGLCK %4, AUTHLIM %5)</source>
        <extracomment>ACCESS byte bits of the NTAG configuration (datasheet table 10)</extracomment>
        <translation>  AUTH0 %1, ACCESS %2 (PROT %3, CFGLCK %4, AUTHLIM %5)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="415"/>
        <source>  The memory could not be read.</source>
        <translation>  Der Speicher konnte nicht gelesen werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="425"/>
        <source>not readable</source>
        <translation>nicht lesbar</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="429"/>
        <source>(locked)</source>
        <translation>(gesperrt)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="431"/>
        <source>(counter)</source>
        <translation>(Zähler)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="439"/>
        <source>Bambu keys (key A) for UID %1:</source>
        <translation>Bambu-Schlüssel (Schlüssel A) für UID %1:</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="441"/>
        <source>  Sector %1: %2</source>
        <translation>  Sektor %1: %2</translation>
    </message>
</context>
<context>
    <name>tagreset</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="54"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="137"/>
        <source>Block 0 with the UID and the manufacturer data stays.</source>
        <translation>Block 0 mit der UID und den Herstellerdaten bleibt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="63"/>
        <source>Block 0 has a wrong BCC; OmniSpool does not repair that.</source>
        <translation>Block 0 hat eine falsche BCC; das repariert OmniSpool nicht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="84"/>
        <source>Write SAK and ATQA of block 0</source>
        <translation>SAK und ATQA in Block 0 schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="38"/>
        <source>Erases all data on the tag and sets its keys back to delivery state.</source>
        <translation>Löscht alle Daten auf dem Tag und setzt seine Schlüssel auf den Auslieferungszustand.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="85"/>
        <source>First only block 0 is repaired. Then reset the tag again to erase its data.</source>
        <translation>Zuerst wird nur Block 0 repariert. Danach das Tag noch einmal zurücksetzen, um seine Daten zu löschen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="86"/>
        <source>UID, BCC and the manufacturer bytes of block 0 stay.</source>
        <translation>UID, BCC und die Herstellerbytes von Block 0 bleiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="204"/>
        <source>A password protects the tag, and OmniSpool does not know it.</source>
        <translation>Ein Passwort schützt das Tag, und OmniSpool kennt es nicht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="163"/>
        <source>Unknown NTAG type %1.</source>
        <translation>Unbekannter NTAG-Typ %1.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="181"/>
        <source>This is a certified TigerTag+ of the manufacturer. Its signature cannot be restored.</source>
        <translation>Das ist ein zertifiziertes TigerTag+ des Herstellers. Seine Signatur lässt sich nicht wiederherstellen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="185"/>
        <source>The configuration is locked for good (CFGLCK) and stays.</source>
        <translation>Die Konfiguration ist dauerhaft gesperrt (CFGLCK) und bleibt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="200"/>
        <source>Capability container %1 stays (one-time programmable; delivered as %2).</source>
        <translation>Capability Container %1 bleibt (einmal programmierbar; ausgeliefert als %2).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="204"/>
        <source>ACCESS byte %1: counter and limit bits stay.</source>
        <translation>ACCESS-Byte %1: Zähler- und Limit-Bits bleiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="205"/>
        <source>UID, lock bits and the originality signature stay.</source>
        <translation>UID, Sperrbits und die Originalitätssignatur bleiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="67"/>
        <source>Block 0 accepts no writes with the known keys, or the tag did not answer the check; OmniSpool does not repair it.</source>
        <translation>Block 0 nimmt mit den bekannten Schlüsseln nichts an, oder das Tag hat auf die Prüfung nicht geantwortet; OmniSpool repariert ihn nicht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="119"/>
        <source>the protection can never be changed again.</source>
        <translation>Der Schutz lässt sich nie mehr ändern.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="140"/>
        <source>If this is an original Bambu Lab tag or a clone on a FUID or UFUID tag, only its own saved data can turn it back into a Bambu tag.</source>
        <translation>Ist das ein Original-Tag von Bambu Lab oder ein Klon auf einem FUID- oder UFUID-Tag, machen nur seine eigenen gespeicherten Daten daraus wieder ein Bambu-Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="150"/>
        <source>The tag could not be read.</source>
        <translation>Das Tag ließ sich nicht lesen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="161"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="160"/>
        <source>The password of this tag can never be removed.</source>
        <translation>Das Passwort dieses Tags lässt sich nie mehr entfernen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="178"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="217"/>
        <source>Erases all data on the tag.</source>
        <translation>Löscht alle Daten auf dem Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="196"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="219"/>
        <source>Removes the password.</source>
        <translation>Entfernt das Passwort.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="244"/>
        <source>The reader cannot check for magic tags; OmniSpool repairs block 0 only after that check.</source>
        <translation>Der Reader kann Magic-Tags nicht prüfen; OmniSpool repariert Block 0 nur nach dieser Prüfung.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="249"/>
        <source>This kind of tag cannot be reset.</source>
        <translation>Diese Art von Tag lässt sich nicht zurücksetzen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="298"/>
        <source>Reset:</source>
        <translation>Zurücksetzen:</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="300"/>
        <source>not possible</source>
        <translation>nicht möglich</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReport.cpp" line="304"/>
        <source>possible</source>
        <translation>möglich</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagAnalysis.cpp" line="345"/>
        <source>the protection could not be read.</source>
        <translation>Der Schutz war nicht lesbar.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagAnalysis.cpp" line="350"/>
        <source>the key for changing the protection is not known.</source>
        <translation>Der Schlüssel zum Ändern des Schutzes ist nicht bekannt.</translation>
    </message>
</context>
<context>
    <name>type5</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscType5.cpp" line="192"/>
        <source>NFC-V tag (%1)</source>
        <extracomment>%1 = manufacturer</extracomment>
        <translation>NFC-V-Tag (%1)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscType5.cpp" line="194"/>
        <source>NFC-V tag (manufacturer %1)</source>
        <extracomment>%1 = manufacturer code of the UID, hex</extracomment>
        <translation>NFC-V-Tag (Hersteller %1)</translation>
    </message>
</context>
<context>
    <name>writecheck</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagAnalysis.cpp" line="356"/>
        <source>Sector %1: %2</source>
        <extracomment>%1 = sector list, %2 = reason</extracomment>
        <translation>Sektor %1: %2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagAnalysis.cpp" line="356"/>
        <source>Sectors %1: %2</source>
        <translation>Sektoren %1: %2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagAnalysis.cpp" line="320"/>
        <source>No tag identified.</source>
        <translation>Kein Tag erkannt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="26"/>
        <source>OpenSpool needs an NTAG21x or a MIFARE Classic 1K/4K tag.</source>
        <translation>OpenSpool braucht ein NTAG21x- oder MIFARE-Classic-1K/4K-Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="76"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="250"/>
        <source>The tag holds Bambu Lab data.</source>
        <translation>Das Tag enthält Bambu-Lab-Daten.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagAnalysis.cpp" line="340"/>
        <source>no known key fits.</source>
        <translation>Kein bekannter Schlüssel passt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="84"/>
        <source>neither blank nor NDEF formatted.</source>
        <translation>Weder leer noch NDEF-formatiert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="199"/>
        <source>The tag has no password protection.</source>
        <translation>Das Tag hat keinen Passwortschutz.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagAnalysis.cpp" line="325"/>
        <source>The tag is locked for good.</source>
        <translation>Das Tag ist dauerhaft gesperrt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="415"/>
        <source>The tag does not tell whether a password protects it.</source>
        <translation>Das Tag verrät nicht, ob ein Passwort es schützt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="427"/>
        <source>Block %1 is protected by a password.</source>
        <translation>Block %1 ist durch ein Passwort geschützt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSectorScan.cpp" line="16"/>
        <source>The sector scan needs a MIFARE Classic tag.</source>
        <translation>Der Sektor-Scan braucht ein MIFARE-Classic-Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="74"/>
        <source>OpenSpool needs a MIFARE Classic tag with 1K or 4K.</source>
        <translation>OpenSpool braucht ein MIFARE-Classic-Tag mit 1K oder 4K.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagAnalysis.cpp" line="330"/>
        <source>The tag could not be read, not even with the saved passwords.</source>
        <translation>Das Tag ließ sich nicht lesen, auch nicht mit den gespeicherten Passwörtern.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="31"/>
        <source>The protection of this tag can never be changed again.</source>
        <translation>Der Schutz dieses Tags lässt sich nie mehr ändern.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="87"/>
        <source>locked for good.</source>
        <translation>Dauerhaft gesperrt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="182"/>
        <source>TigerTag needs an NTAG213, NTAG215 or NTAG216.</source>
        <translation>TigerTag braucht ein NTAG213, NTAG215 oder NTAG216.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="194"/>
        <source>TigerTag works without a password only. Reset the tag first.</source>
        <translation>TigerTag geht nur ohne Passwort. Setze das Tag zuerst zurück.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="255"/>
        <source>The directory of this tag has a key OmniSpool does not know, from an earlier password or another program. If you know the password, choose it and try again.</source>
        <translation>Das Verzeichnis dieses Tags hat einen Schlüssel, den OmniSpool nicht kennt, von einem früheren Passwort oder einem anderen Programm. Ist das Passwort bekannt, es auswählen und erneut versuchen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="112"/>
        <source>The tag is not empty; a clone needs an empty tag.</source>
        <translation>Das Tag ist nicht leer; ein Klon braucht ein leeres Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="41"/>
        <source>The tag is only partly formatted.</source>
        <translation>Das Tag ist nur teilweise formatiert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="139"/>
        <source>OmniSpool could not check whether the UID of this tag can be changed. Place the tag on the reader again and repeat.</source>
        <translation>OmniSpool konnte nicht prüfen, ob sich die UID dieses Tags ändern lässt. Lege das Tag erneut auf und versuche es noch einmal.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="381"/>
        <source>This needs an NFC-V tag (ISO 15693).</source>
        <translation>Das braucht ein NFC-V-Tag (ISO 15693).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagAnalysis.cpp" line="335"/>
        <source>The memory of the tag could not be read.</source>
        <translation>Der Speicher des Tags konnte nicht gelesen werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="387"/>
        <source>The tag has no block %1 (last block: %2).</source>
        <extracomment>%1 = block, %2 = last block of the tag</extracomment>
        <translation>Das Tag hat keinen Block %1 (letzter Block: %2).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="391"/>
        <source>Only blocks 0 to 255 can be written.</source>
        <translation>Nur die Blöcke 0 bis 255 lassen sich schreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="394"/>
        <source>A block of this tag has %2 bytes, not %1.</source>
        <extracomment>%1 = bytes given, %2 = bytes of a block</extracomment>
        <translation>Ein Block dieses Tags hat %2 Bytes, nicht %1.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="398"/>
        <source>Block 79 of an ICODE SLIX2 holds a counter, not data.</source>
        <translation>Block 79 eines ICODE SLIX2 enthält einen Zähler, keine Daten.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="401"/>
        <source>Block %1 is locked.</source>
        <translation>Block %1 ist gesperrt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="403"/>
        <source>Block %1 is not readable (password protection); the result could not be checked.</source>
        <translation>Block %1 ist nicht lesbar (Passwortschutz); das Ergebnis ließe sich nicht prüfen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="407"/>
        <source>The tag does not tell whether block %1 is locked.</source>
        <translation>Das Tag verrät nicht, ob Block %1 gesperrt ist.</translation>
    </message>
</context>
</TS>
