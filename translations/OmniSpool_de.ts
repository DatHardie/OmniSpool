<?xml version="1.0" encoding="utf-8"?>
<!DOCTYPE TS>
<TS version="2.1" language="de" sourcelanguage="en">
<context>
    <name>Access</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAccess.cpp" line="8"/>
        <source>The access password needs %1 to %2 characters.</source>
        <translation>Das Zugriffspasswort braucht %1 bis %2 Zeichen.</translation>
    </message>
</context>
<context>
    <name>BambuClone</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="94"/>
        <source>Block 0 of dump %1 does not describe a MIFARE Classic tag with a 4-byte UID (SAK %2, ATQA %3); writing it would make the card unusable.</source>
        <translation>Block 0 von Dump %1 beschreibt kein MIFARE-Classic-Tag mit 4-Byte-UID (SAK %2, ATQA %3); ihn zu schreiben würde die Karte unbrauchbar machen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="223"/>
        <source>Detect card type</source>
        <translation>Kartentyp erkennen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="336"/>
        <source>No Bambu clone possible: %1</source>
        <translation>Kein Bambu-Klon möglich: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="103"/>
        <source>Dump %1 is incomplete or belongs to another UID.</source>
        <extracomment>%1 = UID</extracomment>
        <translation>Der Dump %1 ist unvollständig oder gehört zu einer anderen UID.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="108"/>
        <source>Block 0 of dump %1 has a wrong check byte (BCC); writing it would make the card unusable.</source>
        <extracomment>%1 = UID, BCC = check byte of the UID</extracomment>
        <translation>Block 0 des Dumps %1 hat ein falsches Prüfbyte (BCC); geschrieben würde er das Tag unbrauchbar machen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="116"/>
        <source>Dump %1 has invalid access bits in sector %2; written to a tag, they would block that sector for good.</source>
        <extracomment>%1 = UID, %2 = sector number</extracomment>
        <translation>Der Dump %1 hat ungültige Zugriffsbits in Sektor %2; auf ein Tag geschrieben, würden sie diesen Sektor dauerhaft sperren.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="439"/>
        <source>Write Bambu clone (UFUID)</source>
        <translation>Bambu-Klon schreiben (UFUID)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="446"/>
        <source>Write Bambu clone (Gen 4)</source>
        <translation>Bambu-Klon schreiben (Gen 4)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="381"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTigerTagFlow.cpp" line="99"/>
        <source>Cancelled.</source>
        <translation>Abgebrochen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="454"/>
        <source>Write Bambu clone</source>
        <translation>Bambu-Klon schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="481"/>
        <source>Sealing failed: %1</source>
        <translation>Versiegeln fehlgeschlagen: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="434"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="492"/>
        <source>Writing the clone failed: %1</source>
        <translation>Schreiben des Klons fehlgeschlagen: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="482"/>
        <source>Check sealing</source>
        <translation>Versiegelung prüfen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="342"/>
        <source>The %1 cannot write clones yet.</source>
        <extracomment>%1 = reader chip, e.g. PN5180</extracomment>
        <translation>Der %1 kann noch keine Klone schreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="156"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="586"/>
        <source>This is no Bambu Lab tag or clone.</source>
        <translation>Das ist kein Bambu-Lab-Tag und kein Klon davon.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="185"/>
        <source>The tag holds a stopped clone with the UID %1, which is now completed.</source>
        <extracomment>%1 = UID</extracomment>
        <translation>Auf dem Tag liegt ein abgebrochener Klon mit der UID %1; er wird jetzt fertiggestellt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="347"/>
        <source>Gen 2 tag (CUID)</source>
        <translation>Gen-2-Tag (CUID)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="348"/>
        <source>The AMS can make Gen 2 (CUID) tags unusable. Gen 4, FUID and UFUID tags work.

Write the clone anyway?</source>
        <translation>Das AMS kann Gen-2-Tags (CUID) unbrauchbar machen. Gen-4-, FUID- und UFUID-Tags funktionieren.

Klon trotzdem schreiben?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="354"/>
        <source>FUID tag</source>
        <translation>FUID-Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="355"/>
        <source>A FUID tag takes a UID only once. After this write it keeps UID %1 for good.

Write the clone?</source>
        <translation>Ein FUID-Tag nimmt eine UID nur einmal an. Danach behält es die UID %1 für immer.

Klon schreiben?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="362"/>
        <source>This reader cannot write UFUID tags.</source>
        <translation>Dieser Reader kann UFUID-Tags nicht beschreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="363"/>
        <source>After writing, the tag is sealed: its content and UID can then never be changed again. The AMS ignores unsealed tags.

Write and seal?</source>
        <translation>Nach dem Schreiben wird das Tag versiegelt: Inhalt und UID lassen sich dann nie wieder ändern. Das AMS ignoriert unversiegelte Tags.

Schreiben und versiegeln?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="365"/>
        <source>UFUID tag</source>
        <translation>UFUID-Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="495"/>
        <source>Verify Bambu clone</source>
        <translation>Bambu-Klon prüfen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="505"/>
        <source>The clone is written, but could not be checked: %1</source>
        <extracomment>%1 = reason</extracomment>
        <translation>Der Klon ist geschrieben, ließ sich aber nicht prüfen: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="511"/>
        <source>The clone was not written correctly.</source>
        <translation>Der Klon wurde nicht richtig geschrieben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="516"/>
        <source>Bambu clone written and checked.</source>
        <translation>Bambu-Klon geschrieben und geprüft.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="525"/>
        <source>No or another tag is on the reader; the clone may not be sealed.</source>
        <translation>Kein oder ein anderes Tag liegt auf dem Reader; der Klon ist vielleicht nicht versiegelt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="529"/>
        <source>The tag may not be sealed.</source>
        <translation>Das Tag ist vielleicht nicht versiegelt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="531"/>
        <source>Bambu clone written, checked and sealed.</source>
        <translation>Bambu-Klon geschrieben, geprüft und versiegelt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="563"/>
        <source>This reader cannot check for AMS safety.</source>
        <translation>Dieser Reader kann die AMS-Sicherheit nicht prüfen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="587"/>
        <source>AMS check without result.</source>
        <translation>AMS-Prüfung ohne Ergebnis.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="593"/>
        <source>Do not put this tag into the AMS: it overwrites such tags and makes them unusable.</source>
        <translation>Dieses Tag nicht ins AMS legen: Es überschreibt solche Tags und macht sie unbrauchbar.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="601"/>
        <source>The AMS cannot overwrite this tag.</source>
        <translation>Das AMS kann dieses Tag nicht überschreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="513"/>
        <source>Seal UFUID card</source>
        <translation>UFUID-Karte versiegeln</translation>
    </message>
    <message>
        <location filename="../src/core/bambuclone.cpp" line="104"/>
        <source>Connect to the reader first.</source>
        <translation>Erst mit dem Reader verbinden.</translation>
    </message>
    <message>
        <location filename="../src/core/bambuclone.cpp" line="106"/>
        <source>Another action is still running (%1).</source>
        <translation>Es läuft noch eine andere Aktion (%1).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="146"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="577"/>
        <source>Check AMS safety</source>
        <translation>AMS-Sicherheit prüfen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="595"/>
        <source>Warning: %1</source>
        <translation>Warnung: %1</translation>
    </message>
</context>
<context>
    <name>BambuRead</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="35"/>
        <source>Read Bambu tag</source>
        <translation>Bambu-Tag lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="37"/>
        <source>Reading the Bambu tag ... (place it on the reader)</source>
        <translation>Lese das Bambu-Tag … (auf den Reader legen)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="56"/>
        <source>Unexpected Bambu response (block data).</source>
        <translation>Unerwartete Bambu-Antwort (Blockdaten).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambu.cpp" line="198"/>
        <source>This tag is already saved.</source>
        <translation>Dieses Tag ist schon gespeichert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambu.cpp" line="200"/>
        <source>Warning: the tag differs from the stored dump %1; the stored file is kept.</source>
        <translation>Warnung: Das Tag weicht vom gespeicherten Dump %1 ab; die gespeicherte Datei bleibt unverändert.</translation>
    </message>
    <message>
        <location filename="../src/core/bamburead.cpp" line="73"/>
        <source>Dump saved: %1</source>
        <translation>Dump gespeichert: %1</translation>
    </message>
    <message>
        <location filename="../src/core/bamburead.cpp" line="76"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="474"/>
        <source>Dump could not be saved in %1.</source>
        <translation>Dump konnte nicht in %1 gespeichert werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambu.cpp" line="203"/>
        <source>The stored file for dump %1 cannot be read or belongs to another tag. It stays; the dump was not saved.</source>
        <translation>Die gespeicherte Datei zu Dump %1 ist nicht lesbar oder gehört zu einem anderen Tag. Sie bleibt; der Dump wurde nicht gespeichert.</translation>
    </message>
</context>
<context>
    <name>BambuTab</name>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="71"/>
        <source>Material:</source>
        <translation>Material:</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="72"/>
        <source>Filament / color:</source>
        <translation>Sorte / Farbe:</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="73"/>
        <source>Loaded dump:</source>
        <translation>Geladener Dump:</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="78"/>
        <source>Read Bambu tag</source>
        <translation>Bambu-Tag lesen</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="80"/>
        <source>Write clone to magic card</source>
        <translation>Klon auf Magic-Karte schreiben</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="83"/>
        <source>Check AMS safety</source>
        <translation>AMS-Sicherheit prüfen</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="158"/>
        <source>No dumps</source>
        <translation>Keine Dumps</translation>
    </message>
    <message>
        <location filename="../src/core/bambudumpstore.cpp" line="340"/>
        <source>No dump available for this material and filament/color.</source>
        <translation>Für dieses Material und diese Sorte/Farbe gibt es keinen Dump.</translation>
    </message>
    <message>
        <location filename="../src/core/bambudumpstore.cpp" line="359"/>
        <source>Bambu dump could not be loaded: %1</source>
        <translation>Bambu-Dump konnte nicht geladen werden: %1</translation>
    </message>
    <message>
        <location filename="../src/core/bambudumpstore.cpp" line="361"/>
        <source>Randomly chosen dump: UID %1 (%2 / %3, %4 of %5)</source>
        <translation>Zufällig gewählter Dump: UID %1 (%2 / %3, %4 von %5)</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="61"/>
        <source>Filament to clone</source>
        <translation>Filament zum Klonen</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="85"/>
        <source>Checks whether the AMS could make the clone unusable.</source>
        <translation>Prüft, ob das AMS den Klon unbrauchbar machen könnte.</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="210"/>
        <source>Connect to the reader first.</source>
        <translation>Erst mit dem Reader verbinden.</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="214"/>
        <source>Another action is still running (%1).</source>
        <translation>Es läuft noch eine andere Aktion (%1).</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="219"/>
        <source>Select material and filament/color first.</source>
        <translation>Erst Material und Sorte/Farbe auswählen.</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="108"/>
        <source>AMS check</source>
        <translation>AMS-Prüfung</translation>
    </message>
</context>
<context>
    <name>Cli</name>
    <message>
        <location filename="../src/cli/cli.cpp" line="241"/>
        <source>Answer y for yes: </source>
        <translation>Mit j bestätigen: </translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="245"/>
        <source>y</source>
        <translation>j</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="594"/>
        <source>Command-line interface of OmniSpool. Commands:</source>
        <translation>Kommandozeile von OmniSpool. Befehle:</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="596"/>
        <source>Show this help.</source>
        <translation>Diese Hilfe zeigen.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="600"/>
        <source>name</source>
        <translation>Name</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="601"/>
        <source>Print the result as one JSON object.</source>
        <translation>Ergebnis als ein JSON-Objekt ausgeben.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="604"/>
        <location filename="../src/cli/cli.cpp" line="606"/>
        <source>ms</source>
        <translation>ms</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="608"/>
        <source>hex</source>
        <translation>hex</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="609"/>
        <source>Do not save the dump (bambu read).</source>
        <translation>Dump nicht speichern (bambu read).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="610"/>
        <source>Answer yes to this question (ID, repeatable).</source>
        <translation>Diese Frage mit Ja beantworten (ID, mehrfach möglich).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="611"/>
        <source>id</source>
        <translation>id</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="616"/>
        <source>Read the Spoolman password from stdin.</source>
        <translation>Spoolman-Passwort von stdin lesen.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="617"/>
        <source>Include archived spools.</source>
        <translation>Archivierte Spulen einschließen.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="618"/>
        <source>Create a random password (passwords add).</source>
        <translation>Zufälliges Passwort erzeugen (passwords add).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="620"/>
        <source>Read the export password from stdin (passwords export/import).</source>
        <translation>Export-Passwort von stdin lesen (passwords export/import).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="622"/>
        <source>A file the display device can import (passwords export).</source>
        <translation>Eine Datei, die das Display-Gerät importieren kann (passwords export).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="623"/>
        <source>Every saved password (passwords send).</source>
        <translation>Jedes gespeicherte Passwort (passwords send).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="626"/>
        <source>The firmware of the latest release on GitHub; the reader loads it over Wi-Fi (firmware check/flash).</source>
        <translation>Die Firmware des neuesten Releases auf GitHub; der Reader lädt sie über WLAN (firmware check/flash).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="629"/>
        <source>Read the Wi-Fi password from stdin; without: an open network (wifi join).</source>
        <translation>WLAN-Passwort von stdin lesen; ohne: offenes Netz (wifi join).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="631"/>
        <source>Read the access password of a reader in the network from the first line of stdin; for wifi protect the new one.</source>
        <translation>Zugriffspasswort eines Readers im Netz aus der ersten Zeile von stdin lesen; bei wifi protect das neue.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="638"/>
        <source>Filament type (OpenSpool &quot;type&quot;).</source>
        <translation>Filamenttyp (OpenSpool „type“).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="641"/>
        <source>Lowest nozzle temperature in °C.</source>
        <translation>Niedrigste Düsentemperatur in °C.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="642"/>
        <source>Highest nozzle temperature in °C.</source>
        <translation>Höchste Düsentemperatur in °C.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="643"/>
        <source>Color name.</source>
        <translation>Farbname.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="644"/>
        <source>SpoolmanDB material (openspool write) or Bambu material (bambu clone).</source>
        <translation>SpoolmanDB-Material (openspool write) oder Bambu-Material (bambu clone).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="645"/>
        <source>Weight in g.</source>
        <translation>Gewicht in g.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="646"/>
        <source>Diameter in mm.</source>
        <translation>Durchmesser in mm.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="647"/>
        <source>Note.</source>
        <translation>Notiz.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="648"/>
        <source>keep (default), none, password or lock.</source>
        <translation>keep (Voreinstellung), none, password oder lock.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="649"/>
        <source>Name of a saved password.</source>
        <translation>Name eines gespeicherten Passworts.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="650"/>
        <source>Bambu filament/color as listed in the app.</source>
        <translation>Bambu-Filament/Farbe wie in der App aufgeführt.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="651"/>
        <source>UID of the Bambu dump to clone.</source>
        <translation>UID des zu klonenden Bambu-Dumps.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="652"/>
        <source>Spoolman server; default: as saved by the app.</source>
        <translation>Spoolman-Server; Standard: wie in der App gespeichert.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="653"/>
        <source>Spoolman user name; default: as saved by the app.</source>
        <translation>Spoolman-Benutzername; Standard: wie in der App gespeichert.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="654"/>
        <source>Spoolman spool ID.</source>
        <translation>Spoolman-Spulen-ID.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="656"/>
        <source>Firmware file instead of the shipped one.</source>
        <translation>Firmware-Datei statt der mitgelieferten.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="657"/>
        <source>Address of a firmware file (.bin); the reader loads it over Wi-Fi (firmware check/flash).</source>
        <translation>Adresse einer Firmware-Datei (.bin); der Reader lädt sie über WLAN (firmware check/flash).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="658"/>
        <source>Name of the Wi-Fi network (wifi join).</source>
        <translation>Name des WLANs (wifi join).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="659"/>
        <source>UID in hex: read only this tag as the source (tag clone).</source>
        <translation>UID in Hex: nur dieses Tag als Quelle lesen (tag clone).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="660"/>
        <source>Block number (type5 write).</source>
        <translation>Blocknummer (type5 write).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="661"/>
        <source>New bytes of the block in hex (type5 write).</source>
        <translation>Neue Bytes des Blocks in Hex (type5 write).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="667"/>
        <source>value</source>
        <translation>Wert</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="669"/>
        <source>One of the commands above.</source>
        <translation>Einer der Befehle oben.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="670"/>
        <source>Name, file or JSON command, if the command takes one.</source>
        <translation>Name, Datei oder JSON-Befehl, falls der Befehl eines braucht.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="723"/>
        <source>Give either --%1 or --%2.</source>
        <translation>Entweder --%1 oder --%2 angeben.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="739"/>
        <source>Unknown question ID: %1</source>
        <translation>Unbekannte Frage-ID: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="762"/>
        <source>Invalid timeout: %1</source>
        <translation>Ungültige Wartezeit: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="699"/>
        <source>No command given; see --help.</source>
        <translation>Kein Befehl angegeben; siehe --help.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="624"/>
        <source>New spool: empty main and aux first (openprinttag write).</source>
        <translation>Neue Spule: main und aux vorher leeren (openprinttag write).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="702"/>
        <source>Unknown command: %1</source>
        <translation>Unbekannter Befehl: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="727"/>
        <source>Unexpected argument: %1</source>
        <translation>Unerwartetes Argument: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="805"/>
        <source>Error: %1</source>
        <translation>Fehler: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="822"/>
        <location filename="../src/cli/cli.cpp" line="2619"/>
        <source>This command needs --port; &quot;ports&quot; lists the serial ports.</source>
        <translation>Dieser Befehl braucht --port; „ports“ listet die seriellen Ports.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="826"/>
        <source>Could not open %1: %2</source>
        <translation>%1 konnte nicht geöffnet werden: %2</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="842"/>
        <source>Reader setting</source>
        <translation>Reader-Einstellung</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="917"/>
        <location filename="../src/cli/cli.cpp" line="2888"/>
        <source>The reader did not answer.</source>
        <translation>Der Reader hat nicht geantwortet.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="944"/>
        <source>OmniSpool %1, command-line interface level %2, reader protocol %3</source>
        <translation>OmniSpool %1, Kommandozeilen-Stufe %2, Reader-Protokoll %3</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="995"/>
        <source>No serial ports found.</source>
        <translation>Keine seriellen Ports gefunden.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1004"/>
        <source>Reader %1, firmware v%2, protocol %3, %4</source>
        <translation>Reader %1, Firmware v%2, Protokoll %3, %4</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1021"/>
        <location filename="../src/cli/cli.cpp" line="1110"/>
        <source>Tag info</source>
        <translation>Tag-Info</translation>
    </message>
    <message>
        <location filename="../src/core/readerinfo.cpp" line="54"/>
        <source>The reader chip %1 has no NFC-V support (ISO 15693) in this firmware.</source>
        <translation>Der Reader-Chip %1 kann mit dieser Firmware kein NFC-V (ISO 15693).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1116"/>
        <source>This is no NFC-V tag (ISO 15693): %1</source>
        <translation>Das ist kein NFC-V-Tag (ISO 15693): %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1138"/>
        <source>The memory of the tag could not be read.</source>
        <translation>Der Speicher des Tags konnte nicht gelesen werden.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1149"/>
        <source>type5 write needs --block and --hex.</source>
        <translation>type5 write braucht --block und --hex.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1154"/>
        <source>Invalid block: %1</source>
        <translation>Ungültiger Block: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1158"/>
        <source>--hex expects hex digits, two per byte: %1</source>
        <translation>--hex erwartet Hex-Ziffern, zwei je Byte: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1267"/>
        <source>Not confirmed: %1. Confirm with --confirm %1.</source>
        <translation>Nicht bestätigt: %1. Mit --confirm %1 bestätigen.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1275"/>
        <source>Hint: &quot;tag reset&quot; shows what is on the tag and resets it where possible.</source>
        <translation>Hinweis: „tag reset“ zeigt, was auf dem Tag ist, und setzt es zurück, wo es geht.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1279"/>
        <source>Hint: &quot;tag reset&quot; shows what is on tag %1 and resets it where possible.</source>
        <translation>Hinweis: „tag reset“ zeigt, was auf Tag %1 steht, und setzt es zurück, wo möglich.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1281"/>
        <source>Hint: &quot;tag analyse&quot; shows what is on the tag.</source>
        <translation>Hinweis: „tag analyse“ zeigt, was auf dem Tag steht.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1295"/>
        <location filename="../src/cli/cli.cpp" line="1517"/>
        <source>Cannot read %1: %2</source>
        <translation>%1 lässt sich nicht lesen: %2</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1303"/>
        <location filename="../src/cli/cli.cpp" line="1526"/>
        <source>--data is not a JSON object.</source>
        <translation>--data ist kein JSON-Objekt.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1329"/>
        <source>Invalid temperature: %1</source>
        <translation>Ungültige Temperatur: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1344"/>
        <source>--password-stdin expects 12 hex digits (PWD and PACK), or 8 with PACK 0000.</source>
        <translation>--password-stdin erwartet 12 Hex-Ziffern (PWD und PACK) oder 8 mit PACK 0000.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1370"/>
        <source>--protect must be keep, none, password or lock.</source>
        <translation>--protect muss keep, none, password oder lock sein.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1557"/>
        <location filename="../src/cli/cli.cpp" line="1577"/>
        <source>--data: %1 must be an object.</source>
        <extracomment>%1 = key</extracomment>
        <translation>--data: %1 muss ein Objekt sein.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1566"/>
        <source>--data: unknown region %1 (expected main or aux).</source>
        <extracomment>%1 = key.region</extracomment>
        <translation>--data: unbekannter Bereich %1 (erwartet: main oder aux).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1576"/>
        <source>--data: %1 must be a list of field names.</source>
        <extracomment>%1 = key.region</extracomment>
        <translation>--data: %1 muss eine Liste von Feldnamen sein.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1604"/>
        <source>openprinttag write needs --data.</source>
        <translation>openprinttag write braucht --data.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1545"/>
        <source>--data: unknown key %1 (expected data, unknown_fields, remove).</source>
        <extracomment>%1 = key</extracomment>
        <translation>--data: unbekannter Schlüssel %1 (erwartet: data, unknown_fields, remove).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1932"/>
        <source>Now swap the tags: take the source away and place the target (waiting up to %1 s) ...</source>
        <translation>Jetzt die Tags wechseln: Quelle wegnehmen und Ziel auflegen (wartet bis zu %1 s) ...</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1947"/>
        <source>Wait for the target</source>
        <translation>Auf das Ziel warten</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1970"/>
        <source>No target tag was placed; nothing written.</source>
        <translation>Es wurde kein Ziel-Tag aufgelegt; nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1971"/>
        <source>The source tag is still on the reader; nothing written.</source>
        <translation>Das Quell-Tag liegt noch auf dem Reader; nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2001"/>
        <source>Reading the source tag ...</source>
        <translation>Lese das Quell-Tag ...</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2123"/>
        <source>Use --spoolman-password-stdin.</source>
        <translation>Mit --spoolman-password-stdin angeben.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2137"/>
        <source>No answer within the time limit.</source>
        <translation>Keine Antwort innerhalb der Zeitgrenze.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2303"/>
        <location filename="../src/cli/cli.cpp" line="2578"/>
        <source>Unknown board: %1</source>
        <translation>Unbekanntes Board: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2326"/>
        <source>The address has firmware v%1.</source>
        <translation>Unter der Adresse liegt Firmware v%1.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2327"/>
        <source>There is firmware at the address. It tells no version.</source>
        <translation>Unter der Adresse liegt eine Firmware ohne Versionsangabe.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2495"/>
        <source>--url needs an address.</source>
        <translation>--url braucht eine Adresse.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2551"/>
        <source>Several boards fit (%1); give --board.</source>
        <translation>Mehrere Boards passen (%1); bitte --board angeben.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2552"/>
        <source>The reader does not report its microcontroller; give --board.</source>
        <translation>Der Reader meldet seinen Mikrocontroller nicht; bitte --board angeben.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2563"/>
        <source>firmware flash needs --board, or --port of a reader that reports its microcontroller.</source>
        <translation>firmware flash braucht --board oder --port eines Readers, der seinen Mikrocontroller meldet.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2688"/>
        <source>Expected on stdin: 12 hex digits (PWD and PACK), or 8 with PACK 0000; or use --generate.</source>
        <translation>Auf stdin erwartet: 12 Hex-Ziffern (PWD und PACK) oder 8 mit PACK 0000; oder --generate verwenden.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1350"/>
        <location filename="../src/cli/cli.cpp" line="2718"/>
        <location filename="../src/cli/cli.cpp" line="2815"/>
        <source>Unknown password: %1</source>
        <translation>Unbekanntes Passwort: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="603"/>
        <source>Milliseconds to wait for each reader reply, besides the wait for a tag (default 120000).</source>
        <translation>Wartezeit in Millisekunden auf jede Antwort des Readers, zusätzlich zum Warten auf ein Tag (Standard 120000).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="605"/>
        <source>Milliseconds to wait for a tag, 100 to 60000 (default 10000).</source>
        <translation>Wartezeit in Millisekunden auf ein Tag, 100 bis 60000 (Standard 10000).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="607"/>
        <source>UID in hex: only this tag, any other one is refused.</source>
        <translation>UID in Hex: nur dieses Tag, jedes andere wird abgelehnt.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="613"/>
        <source>Read a password from stdin (12 hex: PWD and PACK, or 8 with PACK 0000).</source>
        <translation>Ein Passwort von stdin lesen (12 Hex-Ziffern: PWD und PACK, oder 8 mit PACK 0000).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="640"/>
        <source>Color code, 6 hex digits.</source>
        <translation>Farbcode, 6 Hex-Ziffern.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="655"/>
        <source>Board ID, e.g. esp8266_d1mini; default: as the reader reports.</source>
        <translation>Board-ID, z. B. esp8266_d1mini; Standard: wie vom Reader gemeldet.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="662"/>
        <source>Reader chip, bus and pins before the command, e.g. mfrc522,i2c,addr=40.</source>
        <translation>Reader-Chip, Bus und Pins vor dem Befehl, z. B. mfrc522,i2c,addr=40.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="710"/>
        <source>%1 does not use --%2.</source>
        <extracomment>%1 = command, %2 = option</extracomment>
        <translation>%1 verwendet --%2 nicht.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="731"/>
        <source>%1 needs %2.</source>
        <extracomment>%1 = command, %2 = argument, e.g. &lt;file&gt;</extracomment>
        <translation>%1 braucht %2.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="767"/>
        <source>Invalid wait time (100 to 60000 ms): %1</source>
        <translation>Ungültige Wartezeit (100 bis 60000 ms): %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="841"/>
        <source>This board takes no reader setting (8-bit AVR).</source>
        <translation>Dieses Board nimmt keine Reader-Einstellung an (8-Bit-AVR).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1255"/>
        <source>bambu keys needs --uid.</source>
        <translation>bambu keys braucht --uid.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1387"/>
        <location filename="../src/cli/cli.cpp" line="1607"/>
        <source>--data - and --password-stdin cannot both read stdin.</source>
        <translation>--data - und --password-stdin können nicht beide von stdin lesen.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1361"/>
        <source>--protect password needs --password or --password-stdin.</source>
        <translation>--protect password braucht --password oder --password-stdin.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1405"/>
        <location filename="../src/cli/cli.cpp" line="1666"/>
        <source>Warning: %1</source>
        <translation>Warnung: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1909"/>
        <source>Analysing tag before the reset ...</source>
        <translation>Analysiere das Tag vor dem Zurücksetzen …</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2044"/>
        <source>Unknown dump: %1</source>
        <translation>Unbekannter Dump: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2054"/>
        <source>bambu clone needs --dump, or --material and --variant.</source>
        <translation>bambu clone braucht --dump oder --material und --variant.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="744"/>
        <location filename="../src/cli/cli.cpp" line="1981"/>
        <location filename="../src/cli/cli.cpp" line="2041"/>
        <source>Invalid UID: %1</source>
        <translation>Ungültige UID: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="598"/>
        <source>Serial port of the reader, e.g. /dev/ttyUSB0 or COM3; wifi, wifi:NAME or wifi:ADDRESS for a reader in the network.</source>
        <translation>Serieller Port des Readers, z. B. /dev/ttyUSB0 oder COM3; wifi, wifi:NAME oder wifi:ADRESSE für einen Reader im Netz.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="637"/>
        <source>OpenSpool, OpenPrintTag or TigerTag data as JSON file, - for stdin.</source>
        <translation>OpenSpool-, OpenPrintTag- oder TigerTag-Daten als JSON-Datei, - für stdin.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="639"/>
        <source>Brand; for tigertag products as listed by tigertag lists.</source>
        <translation>Marke; bei tigertag products wie von tigertag lists aufgelistet.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="866"/>
        <location filename="../src/cli/cli.cpp" line="2419"/>
        <source>No reader found in the network.</source>
        <translation>Kein Reader im Netz gefunden.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="870"/>
        <source>Several readers are in the network; give one as --port: %1</source>
        <extracomment>%1 = ports, e.g. wifi:omnispool-1a2b3c</extracomment>
        <translation>Mehrere Reader sind im Netz; einen davon mit --port angeben: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="887"/>
        <source>The access password of %1 is wrong.</source>
        <translation>Das Zugriffspasswort von %1 ist falsch.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="888"/>
        <source>%1 needs its access password; give it with --reader-password-stdin.</source>
        <translation>%1 braucht sein Zugriffspasswort; mit --reader-password-stdin angeben.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="895"/>
        <source>The reader does not answer.</source>
        <translation>Der Reader antwortet nicht.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1047"/>
        <source>Analysing tag ...</source>
        <translation>Analysiere das Tag …</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1717"/>
        <source>The TigerTag data is missing. Load it with &quot;database update tigertag&quot;.</source>
        <translation>Die TigerTag-Daten fehlen. Lade sie mit „database update tigertag“.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1723"/>
        <source>tigertag write needs --data.</source>
        <translation>tigertag write braucht --data.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1776"/>
        <source>tigertag products needs --brand.</source>
        <translation>tigertag products braucht --brand.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1785"/>
        <source>Unknown brand %1.</source>
        <translation>Unbekannte Marke %1.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1800"/>
        <source>No products.</source>
        <translation>Keine Produkte.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1854"/>
        <source>%1: %2 products, as of %3</source>
        <extracomment>%1 = name, %2 = number of products, %3 = date</extracomment>
        <translation>%1: %2 Produkte, Stand %3</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1862"/>
        <source>Unknown database %1; available: tigertag.</source>
        <translation>Unbekannte Datenbank %1; vorhanden: tigertag.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1874"/>
        <source>Loading the TigerTag data ...</source>
        <translation>TigerTag-Daten werden geladen ...</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1879"/>
        <source>Download failed: %1</source>
        <translation>Download fehlgeschlagen: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1988"/>
        <source>Clone tag</source>
        <translation>Tag klonen</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2099"/>
        <source>Read tag UID</source>
        <translation>Tag-UID lesen</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2107"/>
        <source>Unexpected answer from the reader (UID).</source>
        <translation>Unerwartete Antwort vom Reader (UID).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2109"/>
        <source>Tag UID read: %1</source>
        <translation>Tag-UID gelesen: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2155"/>
        <source>%1 needs --spool.</source>
        <translation>%1 braucht --spool.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2162"/>
        <source>Invalid spool ID: %1</source>
        <translation>Ungültige Spulen-ID: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2205"/>
        <source>No spools.</source>
        <translation>Keine Spulen.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2230"/>
        <location filename="../src/cli/cli.cpp" line="2258"/>
        <source>No spool with ID %1.</source>
        <translation>Keine Spule mit der ID %1.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2330"/>
        <source>This program ships no firmware for the %1.</source>
        <translation>Dieses Programm liefert keine Firmware für den %1 mit.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2336"/>
        <source>The reader runs v%1, this program ships v%2: no update needed.</source>
        <translation>Der Reader hat v%1, dieses Programm liefert v%2 mit: kein Update nötig.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2347"/>
        <source>The reader cannot update itself over Wi-Fi.</source>
        <translation>Der Reader kann sich nicht über WLAN aktualisieren.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2349"/>
        <location filename="../src/cli/cli.cpp" line="2431"/>
        <source>This works only over USB.</source>
        <translation>Das geht nur über USB.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2368"/>
        <source>The reader is busy.</source>
        <translation>Der Reader ist beschäftigt.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2389"/>
        <source>The reader has no Wi-Fi network.</source>
        <translation>Der Reader hat kein WLAN.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2390"/>
        <source>Wi-Fi network of the reader: %1</source>
        <translation>WLAN des Readers: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2393"/>
        <source>In the network it is %1 (%2).</source>
        <extracomment>%1 = name, %2 = address</extracomment>
        <translation>Im Netz heißt er %1 (%2).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2395"/>
        <source>Programs in the network need its access password.</source>
        <translation>Programme im Netz brauchen sein Zugriffspasswort.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2427"/>
        <source>wifi protect needs --reader-password-stdin.</source>
        <translation>wifi protect braucht --reader-password-stdin.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2442"/>
        <source>Programs in the network need the access password now.</source>
        <translation>Programme im Netz brauchen jetzt das Zugriffspasswort.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2454"/>
        <source>Every program in the network can use the reader now.</source>
        <translation>Jedes Programm im Netz kann den Reader jetzt benutzen.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2462"/>
        <source>wifi join needs --ssid.</source>
        <translation>wifi join braucht --ssid.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2475"/>
        <source>Joined %1 as %2. The reader keeps the network and its password.</source>
        <extracomment>%1 = network, %2 = address</extracomment>
        <translation>Mit %1 verbunden, Adresse %2. Der Reader behält das Netz und sein Passwort.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2486"/>
        <source>The reader has no Wi-Fi network any more.</source>
        <translation>Der Reader hat kein WLAN mehr.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2581"/>
        <source>OmniSpool cannot flash the %1.</source>
        <translation>OmniSpool kann den %1 nicht flashen.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2586"/>
        <location filename="../src/cli/cli.cpp" line="2774"/>
        <source>Cannot read %1</source>
        <translation>%1 kann nicht gelesen werden</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2673"/>
        <source>No saved passwords.</source>
        <translation>Keine gespeicherten Passwörter.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2695"/>
        <source>No system password store available; the password cannot be saved.</source>
        <translation>Kein System-Passwortspeicher verfügbar; das Passwort kann nicht gespeichert werden.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2709"/>
        <source>Password &quot;%1&quot; saved in the system password store.</source>
        <translation>Passwort „%1“ im Passwortspeicher des Systems gespeichert.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2737"/>
        <source>Password &quot;%1&quot; deleted.</source>
        <translation>Passwort „%1“ gelöscht.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2746"/>
        <source>No saved passwords to export.</source>
        <translation>Keine gespeicherten Passwörter zum Exportieren.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2748"/>
        <source>%1 already exists.</source>
        <translation>%1 gibt es schon.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2751"/>
        <source>passwords export needs --passphrase-stdin.</source>
        <translation>passwords export braucht --passphrase-stdin.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2766"/>
        <source>NTAG passwords exported (encrypted): %1</source>
        <translation>NTAG-Passwörter exportiert (verschlüsselt): %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2777"/>
        <source>passwords import needs --passphrase-stdin.</source>
        <translation>passwords import braucht --passphrase-stdin.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2799"/>
        <source>NTAG passwords imported: %1 new, %2 of them renamed (name already used).</source>
        <extracomment>%1 = new entries, %2 = of them renamed</extracomment>
        <translation>NTAG-Passwörter importiert: %1 neu, davon %2 umbenannt (Name schon vergeben).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2808"/>
        <source>passwords send needs --password or --all.</source>
        <translation>passwords send braucht --password oder --all.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2812"/>
        <source>No saved passwords to send.</source>
        <translation>Keine gespeicherten Passwörter zum Senden.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2826"/>
        <source>Send passwords</source>
        <translation>Passwörter senden</translation>
    </message>
    <message numerus="yes">
        <location filename="../src/cli/cli.cpp" line="2827"/>
        <source>Send %n saved password(s) to the display device? They go over USB in clear text. The device saves them encrypted, the key is on its microSD card: anyone who has the device and the card can read them.</source>
        <translation>
            <numerusform>%n gespeichertes Passwort an das Display-Gerät senden? Es geht im Klartext über USB. Das Gerät speichert es verschlüsselt, der Schlüssel liegt auf seiner microSD-Karte: Wer Gerät und Karte hat, kann es lesen.</numerusform>
            <numerusform>%n gespeicherte Passwörter an das Display-Gerät senden? Sie gehen im Klartext über USB. Das Gerät speichert sie verschlüsselt, der Schlüssel liegt auf seiner microSD-Karte: Wer Gerät und Karte hat, kann sie lesen.</numerusform>
        </translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2843"/>
        <source>Confirm it on the screen of the device (60 seconds).</source>
        <translation>Am Bildschirm des Geräts bestätigen (60 Sekunden).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2847"/>
        <source>The password store did not answer.</source>
        <translation>Der Passwortspeicher hat nicht geantwortet.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2853"/>
        <source>Passwords saved on the device: %1 new, %2 of them renamed (name already used).</source>
        <extracomment>%1 = new entries, %2 = of them renamed</extracomment>
        <translation>Passwörter auf dem Gerät gespeichert: %1 neu, davon %2 umbenannt (Name schon vergeben).</translation>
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
        <location filename="../src/cli/cli.cpp" line="2334"/>
        <source>The reader does not report its firmware version; this program ships v%1.</source>
        <translation>Der Reader meldet seine Firmware-Version nicht; dieses Programm liefert v%1 mit.</translation>
    </message>
</context>
<context>
    <name>CommandSequence</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="689"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="369"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSequence.cpp" line="127"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="172"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="208"/>
        <source>The reader did not accept the command.</source>
        <translation>Der Reader hat den Befehl nicht angenommen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="691"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSequence.cpp" line="132"/>
        <source>The reader did not answer.</source>
        <translation>Der Reader hat nicht geantwortet.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSequence.cpp" line="66"/>
        <source>Tag %1 is on the reader instead of tag %2; nothing written.</source>
        <extracomment>%1 = UID on the reader, %2 = expected UID</extracomment>
        <translation>Auf dem Reader liegt Tag %1 statt Tag %2; nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSequence.cpp" line="67"/>
        <source>Tag %1 is on the reader instead of tag %2; stopped.</source>
        <translation>Auf dem Reader liegt Tag %1 statt Tag %2; abgebrochen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSequence.cpp" line="97"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSequence.cpp" line="106"/>
        <source>The tag gave an unexpected answer.</source>
        <translation>Das Tag hat unerwartet geantwortet.</translation>
    </message>
</context>
<context>
    <name>DiagnosticsTab</name>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="48"/>
        <source>Tag analysis</source>
        <translation>Tag-Analyse</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="49"/>
        <source>Tools</source>
        <translation>Werkzeuge</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="50"/>
        <source>Device</source>
        <translation>Gerät</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="51"/>
        <source>Raw console</source>
        <translation>Rohkonsole</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="124"/>
        <source>Sector scan (MIFARE Classic)</source>
        <translation>Sektor-Scan (MIFARE Classic)</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="126"/>
        <source>Tests keys, read and write access for every sector.</source>
        <translation>Prüft je Sektor Schlüssel, Lese- und Schreibzugriff.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="130"/>
        <source>Analyse tag</source>
        <translation>Tag analysieren</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="132"/>
        <source>Reads the tag with the known keys: content, keys, access bits in plain text and whether it can be reset. Never writes.</source>
        <translation>Liest das Tag mit den bekannten Schlüsseln: Inhalt, Schlüssel, Zugriffsbits im Klartext und ob es sich zurücksetzen lässt. Schreibt nie.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="127"/>
        <location filename="../src/ui/diagnosticstab.cpp" line="341"/>
        <source>Tag info</source>
        <translation>Tag-Info</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="137"/>
        <source>NTAG details</source>
        <translation>NTAG-Details</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="79"/>
        <source>Read NFC-V memory</source>
        <translation>NFC-V-Speicher lesen</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="108"/>
        <location filename="../src/ui/diagnosticstab.cpp" line="383"/>
        <source>No answer from the reader; see the log.</source>
        <translation>Keine Antwort vom Reader; Näheres im Protokoll.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="129"/>
        <source>Chip, UID, magic card features and the modes that fit the tag. Never writes.</source>
        <translation>Chip, UID, Magic-Eigenschaften und die Modi, die zum Tag passen. Schreibt nie.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="139"/>
        <source>Type, protection, lock bits and memory of an NTAG213/215/216.</source>
        <translation>Typ, Schutz, Sperrbits und Speicher eines NTAG213/215/216.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="158"/>
        <location filename="../src/ui/diagnosticstab.cpp" line="162"/>
        <source>Reset tag</source>
        <translation>Tag zurücksetzen</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="160"/>
        <source>Deletes data, keys and passwords. The UID stays.</source>
        <translation>Löscht Daten, Schlüssel und Passwörter. Die UID bleibt.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="180"/>
        <source>Clone tag</source>
        <translation>Tag klonen</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="186"/>
        <source>Read source</source>
        <translation>Quelle lesen</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="188"/>
        <source>Reads the whole tag with the known keys. Never writes.</source>
        <translation>Liest das ganze Tag mit den bekannten Schlüsseln. Schreibt nie.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="189"/>
        <source>Write to target</source>
        <translation>Auf Ziel schreiben</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="191"/>
        <source>Checks whether the tag on the reader fits and can be written, asks, writes and compares. The UID is copied only onto magic tags.</source>
        <translation>Prüft, ob das Tag auf dem Reader passt und beschreibbar ist, fragt nach, schreibt und vergleicht. Die UID kommt nur auf Magic-Tags mit.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="204"/>
        <source>Source: %1. Place a target tag; several in a row are possible.</source>
        <translation>Quelle: %1. Ziel-Tag auflegen; mehrere nacheinander sind möglich.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="206"/>
        <source>Only between tags of the same kind: MIFARE Classic, NTAG213/215/216, NFC-V.</source>
        <translation>Nur zwischen Tags derselben Art: MIFARE Classic, NTAG213/215/216, NFC-V.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="211"/>
        <source>NFC-V tags (ISO 15693)</source>
        <translation>NFC-V-Tags (ISO 15693)</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="214"/>
        <source>Read memory</source>
        <translation>Speicher lesen</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="216"/>
        <source>All blocks with their lock status. Never writes.</source>
        <translation>Alle Blöcke mit ihrem Sperrstatus. Schreibt nie.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="222"/>
        <source>New bytes in hex, e.g. 01 02 03 04</source>
        <translation>Neue Bytes in Hex, z. B. 01 02 03 04</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="225"/>
        <source>Write block</source>
        <translation>Block schreiben</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="227"/>
        <source>Checks the tag, asks, writes one block and reads it back. Locked blocks are refused.</source>
        <translation>Prüft das Tag, fragt nach, schreibt einen Block und liest ihn zurück. Gesperrte Blöcke werden abgelehnt.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="231"/>
        <source>Block</source>
        <translation>Block</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="250"/>
        <source>Reading the NFC-V memory ...</source>
        <translation>NFC-V-Speicher wird gelesen ...</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="264"/>
        <source>This is no NFC-V tag (ISO 15693): %1</source>
        <translation>Das ist kein NFC-V-Tag (ISO 15693): %1</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="275"/>
        <source>Enter the new bytes as hex digits, two per byte.</source>
        <translation>Die neuen Bytes als Hex-Ziffern eingeben, zwei je Byte.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="287"/>
        <source>Ping and firmware version</source>
        <translation>Ping und Firmware-Version</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="293"/>
        <source>Derive Bambu keys from a UID (no tag needed)</source>
        <translation>Bambu-Schlüssel aus einer UID ableiten (ohne Tag)</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="297"/>
        <source>UID in hex, e.g. 4DD364F4</source>
        <translation>UID in Hex, z. B. 4DD364F4</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="298"/>
        <source>Derive keys</source>
        <translation>Schlüssel ableiten</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="323"/>
        <source>Send</source>
        <translation>Senden</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="343"/>
        <source>Identifying tag ...</source>
        <translation>Erkenne Tag …</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="373"/>
        <source>Reading NTAG ...</source>
        <translation>Lese NTAG …</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="392"/>
        <source>Ping</source>
        <translation>Ping</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="452"/>
        <source>Analysing tag before the reset ...</source>
        <translation>Analysiere das Tag vor dem Zurücksetzen …</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="472"/>
        <source>Connect to the reader first.</source>
        <translation>Erst mit dem Reader verbinden.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="476"/>
        <source>Another action is still running (%1).</source>
        <translation>Es läuft noch eine andere Aktion (%1).</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="258"/>
        <location filename="../src/ui/diagnosticstab.cpp" line="367"/>
        <location filename="../src/ui/diagnosticstab.cpp" line="385"/>
        <location filename="../src/ui/diagnosticstab.cpp" line="498"/>
        <location filename="../src/ui/diagnosticstab.cpp" line="526"/>
        <location filename="../src/ui/diagnosticstab.cpp" line="542"/>
        <location filename="../src/ui/diagnosticstab.cpp" line="547"/>
        <source>Error: %1</source>
        <translation>Fehler: %1</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="357"/>
        <source>Scanning tag ...</source>
        <translation>Scanne das Tag …</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="434"/>
        <source>Analysing tag ...</source>
        <translation>Analysiere das Tag …</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="548"/>
        <source>Ping OK: %1, firmware v%2</source>
        <translation>Ping OK: %1, Firmware v%2</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="400"/>
        <source>Invalid UID: enter 8, 14, 16 or 20 hex digits.</source>
        <translation>Ungültige UID: 8, 14, 16 oder 20 Hex-Ziffern eingeben.</translation>
    </message>
</context>
<context>
    <name>FilamentChecks</name>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="116"/>
        <source>Own color, saved on this computer</source>
        <translation>Eigene Farbe, auf diesem Computer gespeichert</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="149"/>
        <source>Material %1 left out: it does not fit the filament type %2.</source>
        <extracomment>%1 = material, %2 = filament type</extracomment>
        <translation>Material %1 weggelassen: passt nicht zum Filamenttyp %2.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="159"/>
        <source>The tag has the color code %1 for %2; the color list has %3.</source>
        <extracomment>%1 = color code, %2 = color, %3 = color code in the list</extracomment>
        <translation>Das Tag hat den Farbcode %1 für %2; die Farbliste hat %3.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="188"/>
        <location filename="../src/ui/filamentchecks.cpp" line="225"/>
        <source>Tag readers choose the printer profile by the filament type.</source>
        <translation>Tag-Leser wählen das Druckerprofil nach dem Filamenttyp.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="190"/>
        <location filename="../src/ui/filamentchecks.cpp" line="228"/>
        <source>Filament type and material</source>
        <extracomment>%1 = material
----------
%1 = filament type</extracomment>
        <translation>Filamenttyp und Material</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="191"/>
        <source>Use material %1</source>
        <translation>Material %1 verwenden</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="217"/>
        <source>No filament type known for &quot;%1&quot;: choose one.</source>
        <translation>Kein Filamenttyp für „%1“ bekannt: bitte einen wählen.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="222"/>
        <source>The material %1 does not fit the filament type %2.</source>
        <extracomment>%1 = material, %2 = filament type</extracomment>
        <translation>Das Material %1 passt nicht zum Filamenttyp %2.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="229"/>
        <source>Use filament type %1</source>
        <translation>Filamenttyp %1 verwenden</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="263"/>
        <source>Enter the color code for %1 yourself: the list has only %2, with unclear transparency.</source>
        <extracomment>%1 = color, %2 = color code with 8 digits</extracomment>
        <translation>Farbcode für %1 bitte selbst eingeben: Die Liste hat nur %2, mit unklarer Transparenz.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="347"/>
        <source>Delete the own color %1 of %2 %3?</source>
        <translation>Eigene Farbe %1 von %2 %3 löschen?</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="393"/>
        <source>Name of the new color:</source>
        <translation>Name der neuen Farbe:</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="271"/>
        <source>Color and color code</source>
        <translation>Farbe und Farbcode</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="272"/>
        <source>Use color code %1</source>
        <translation>Farbcode %1 verwenden</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="334"/>
        <source>&quot;%1&quot; is a color code; it was moved to the color code field.</source>
        <extracomment>%1 = typed text</extracomment>
        <translation>„%1“ ist ein Farbcode; er wurde ins Feld Farbcode übernommen.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="346"/>
        <source>Delete own color</source>
        <extracomment>%1 = color name, %2 = brand, %3 = material</extracomment>
        <translation>Eigene Farbe löschen</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="349"/>
        <source>Delete</source>
        <translation>Löschen</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="379"/>
        <location filename="../src/ui/filamentchecks.cpp" line="397"/>
        <source>Keep both</source>
        <translation>Beide behalten</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="395"/>
        <source>New color</source>
        <translation>Neue Farbe</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="396"/>
        <source>Save as own color</source>
        <translation>Als eigene Farbe speichern</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="406"/>
        <source>Enter a name.</source>
        <translation>Bitte einen Namen eingeben.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="408"/>
        <source>%1 is a SpoolmanDB color; choose another name.</source>
        <translation>%1 ist eine SpoolmanDB-Farbe; bitte einen anderen Namen wählen.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="434"/>
        <source>No brand is chosen, so there is no SpoolmanDB material list.</source>
        <translation>Kein Hersteller gewählt, daher gibt es keine SpoolmanDB-Materialliste.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="436"/>
        <source>SpoolmanDB lists no material of %1 that fits the filament type %2.</source>
        <extracomment>%1 = brand, %2 = filament type</extracomment>
        <translation>SpoolmanDB führt kein Material von %1, das zum Filamenttyp %2 passt.</translation>
    </message>
</context>
<context>
    <name>FilamentDb</name>
    <message>
        <location filename="../src/core/filamentdb.cpp" line="187"/>
        <source>no folder for user data</source>
        <translation>kein Ordner für Nutzerdaten</translation>
    </message>
    <message>
        <location filename="../src/core/filamentdb.cpp" line="217"/>
        <source>Download failed: %1</source>
        <translation>Download fehlgeschlagen: %1</translation>
    </message>
    <message>
        <location filename="../src/core/filamentdb.cpp" line="221"/>
        <source>Invalid response from SpoolmanDB.</source>
        <translation>Ungültige Antwort von SpoolmanDB.</translation>
    </message>
    <message>
        <location filename="../src/core/filamentdb.cpp" line="227"/>
        <source>Filament database updated: %1 manufacturers, as of %2. It could not be saved (%3) and applies until OmniSpool closes.</source>
        <extracomment>%1 makers, %2 date, %3 reason</extracomment>
        <translation>Filament-Datenbank aktualisiert: %1 Hersteller, Stand %2. Sie ließ sich nicht speichern (%3) und gilt nur bis zum Beenden von OmniSpool.</translation>
    </message>
    <message>
        <location filename="../src/core/filamentdb.cpp" line="233"/>
        <source>Filament database updated: %1 manufacturers, as of %2.</source>
        <translation>Filament-Datenbank aktualisiert: %1 Hersteller, Stand %2.</translation>
    </message>
</context>
<context>
    <name>FirmwareFlasher</name>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="584"/>
        <source>If no drive appears, press the reset button twice quickly.</source>
        <translation>Erscheint kein Laufwerk, die Reset-Taste zweimal kurz hintereinander drücken.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="586"/>
        <source>Connect the Due&apos;s Programming Port (next to the power jack).</source>
        <translation>Den Programming Port des Due anschließen (neben der Strombuchse).</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="598"/>
        <source>If no drive appears: hold BOOT while connecting USB, or hold BOOT and press RESET.</source>
        <translation>Erscheint kein Laufwerk: BOOT beim Anschließen von USB gedrückt halten, oder BOOT gedrückt halten und RESET drücken.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="725"/>
        <source>Connect to the controller</source>
        <translation>Mit dem Controller verbinden</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="727"/>
        <source>Detect the chip</source>
        <translation>Chip erkennen</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="729"/>
        <source>Start the flasher stub</source>
        <translation>Flash-Hilfsprogramm (Stub) starten</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="731"/>
        <source>Change the transfer speed</source>
        <translation>Übertragungsgeschwindigkeit umstellen</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="733"/>
        <source>Configure the flash memory</source>
        <translation>Flash-Speicher einstellen</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="735"/>
        <location filename="../src/core/firmwareflasher.cpp" line="752"/>
        <source>Erase the flash memory</source>
        <translation>Flash-Speicher löschen</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="737"/>
        <location filename="../src/core/firmwareflasher.cpp" line="748"/>
        <location filename="../src/core/firmwareflasher.cpp" line="1025"/>
        <source>Write the firmware</source>
        <translation>Firmware schreiben</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="739"/>
        <location filename="../src/core/firmwareflasher.cpp" line="750"/>
        <source>Verify the written data</source>
        <translation>Geschriebene Daten prüfen</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="741"/>
        <location filename="../src/core/firmwareflasher.cpp" line="1065"/>
        <location filename="../src/core/firmwareflasher.cpp" line="1290"/>
        <source>Wait for the chip to reconnect</source>
        <translation>Warten, bis sich der Chip wieder meldet</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="744"/>
        <source>Restart the controller</source>
        <translation>Controller neu starten</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="760"/>
        <source>This microcontroller is not flashed with UF2 files.</source>
        <translation>Dieser Mikrocontroller wird nicht mit UF2-Dateien geflasht.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="762"/>
        <location filename="../src/core/firmwareflasher.cpp" line="769"/>
        <source>Not a UF2 file.</source>
        <translation>Keine UF2-Datei.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="773"/>
        <location filename="../src/core/firmwareflasher.cpp" line="787"/>
        <source>The UF2 file is not for the %1.</source>
        <translation>Die UF2-Datei ist nicht für den %1.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="780"/>
        <source>The firmware lies outside the application area of the %1 (0x%2 to 0x%3).</source>
        <translation>Die Firmware liegt außerhalb des Anwendungsbereichs des %1 (0x%2 bis 0x%3).</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="807"/>
        <source>Not a valid Intel HEX file.</source>
        <translation>Keine gültige Intel-HEX-Datei.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="816"/>
        <source>The firmware file is empty.</source>
        <translation>Die Firmware-Datei ist leer.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="951"/>
        <source>%1 could not be read: %2</source>
        <translation>%1 konnte nicht gelesen werden: %2</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="966"/>
        <source>Boot loader drive %1 belongs to another board than the one on %2; it is not used.</source>
        <extracomment>%1 = drive, %2 = serial port</extracomment>
        <translation>Bootloader-Laufwerk %1 gehört zu einem anderen Board als dem an %2; es wird nicht benutzt.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="971"/>
        <location filename="../src/core/firmwareflasher.cpp" line="1164"/>
        <source>Restart the controller into its boot loader</source>
        <translation>Controller in seinen Bootloader neu starten</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="975"/>
        <location filename="../src/core/firmwareflasher.cpp" line="1166"/>
        <source>%1 could not be opened for the boot loader reset: %2</source>
        <translation>%1 ließ sich für den Neustart in den Bootloader nicht öffnen: %2</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="978"/>
        <source>Wait for the boot loader drive</source>
        <translation>Auf das Bootloader-Laufwerk warten</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="993"/>
        <source>Several boot loader drives fit: %1. Leave only the board to be flashed in its boot loader.</source>
        <extracomment>%1 = drives</extracomment>
        <translation>Mehrere Bootloader-Laufwerke passen: %1. Nur das Board, das beschrieben werden soll, im Bootloader lassen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="1005"/>
        <source>No boot loader drive of the %1 found. Press the reset button twice quickly, wait until its drive appears (on Linux it must be mounted) and flash again.</source>
        <translation>Kein Bootloader-Laufwerk des %1 gefunden. Die Reset-Taste zweimal kurz hintereinander drücken, warten, bis sein Laufwerk erscheint (unter Linux muss es eingehängt sein), und erneut flashen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="1010"/>
        <source>No boot loader drive of the %1 found. Hold BOOT while connecting USB, or hold BOOT and press RESET, wait until its drive appears (on Linux it must be mounted) and flash again.</source>
        <translation>Kein Bootloader-Laufwerk des %1 gefunden. BOOT beim Anschließen von USB gedrückt halten oder BOOT gedrückt halten und RESET drücken, warten, bis sein Laufwerk erscheint (unter Linux muss es eingehängt sein), und erneut flashen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="1016"/>
        <source>No boot loader drive of the %1 found. Hold BOOTSEL while plugging the board in, wait until its drive appears (on Linux it must be mounted) and flash again.</source>
        <translation>Kein Bootloader-Laufwerk des %1 gefunden. BOOTSEL beim Einstecken des Boards gedrückt halten, warten, bis sein Laufwerk erscheint (unter Linux muss es eingehängt sein), und erneut flashen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="1024"/>
        <source>Boot loader drive: %1</source>
        <translation>Bootloader-Laufwerk: %1</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="1034"/>
        <location filename="../src/core/firmwareflasher.cpp" line="1049"/>
        <source>Writing to %1 failed: %2</source>
        <translation>Schreiben nach %1 fehlgeschlagen: %2</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="1060"/>
        <source>The drive reported an error after the last block; the board may already have restarted.</source>
        <translation>Das Laufwerk meldete nach dem letzten Block einen Fehler; das Board ist womöglich schon neu gestartet.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="1091"/>
        <source>The drive reported an error after the last block and the board did not come back; the firmware is probably not written.</source>
        <translation>Das Laufwerk meldete nach dem letzten Block einen Fehler, und das Board hat sich nicht wieder gemeldet; die Firmware ist wahrscheinlich nicht geschrieben.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="1096"/>
        <location filename="../src/core/firmwareflasher.cpp" line="1244"/>
        <source>The reader did not come back as a serial port; connect it manually.</source>
        <translation>Der Reader hat sich nicht wieder als serieller Port gemeldet; bitte von Hand verbinden.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="1199"/>
        <source>No boot loader port appeared; trying %1.</source>
        <translation>Es erschien kein Bootloader-Port; versuche %1.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="1214"/>
        <source>The boot loader did not appear as a serial port. Press the reset button twice quickly and flash again.</source>
        <translation>Der Bootloader hat sich nicht als serieller Port gemeldet. Die Reset-Taste zweimal kurz hintereinander drücken und erneut flashen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="1204"/>
        <location filename="../src/core/firmwareflasher.cpp" line="1219"/>
        <source>Boot loader port: %1</source>
        <translation>Bootloader-Port: %1</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="588"/>
        <source>Press the reset button twice quickly and flash again.</source>
        <translation>Den Reset-Knopf zweimal schnell drücken und erneut flashen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="590"/>
        <source>Hold BOOT0, press and release NRST, then release BOOT0.</source>
        <translation>BOOT0 gedrückt halten, NRST drücken und loslassen, dann BOOT0 loslassen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="593"/>
        <source>Disconnect 24 V first: on V1.1 the boot loader switches the heater on. Hold BOOT, press and release RST, then release BOOT.</source>
        <translation>Zuerst die 24 V trennen: Bei V1.1 schaltet der Bootloader die Heizung ein. BOOT gedrückt halten, RST drücken und loslassen, dann BOOT loslassen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="596"/>
        <source>Hold BOOT (BOOT0), press and release RESET (RST), then release BOOT.</source>
        <translation>BOOT (BOOT0) gedrückt halten, RESET (RST) drücken und loslassen, dann BOOT loslassen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="602"/>
        <source>Hold BOOT (FLASH on NodeMCU boards), press and release EN or RST, release BOOT and flash again.</source>
        <translation>BOOT gedrückt halten (bei NodeMCU-Boards FLASH), EN oder RST drücken und loslassen, BOOT loslassen und erneut flashen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="1225"/>
        <source>%1 could not be started.</source>
        <translation>%1 konnte nicht gestartet werden.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="1271"/>
        <location filename="../src/core/firmwareflasher.cpp" line="1273"/>
        <location filename="../src/core/firmwareflasher.cpp" line="1332"/>
        <source>Cancelled.</source>
        <translation>Abgebrochen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="1334"/>
        <source>%1 crashed.</source>
        <translation>%1 ist abgestürzt.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="1338"/>
        <source>%1 ended with code %2.</source>
        <translation>%1 endete mit Code %2.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="1344"/>
        <source>%1 failed (%2); trying the older boot loader settings.</source>
        <translation>%1 fehlgeschlagen (%2); versuche die Einstellungen des älteren Bootloaders.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="1358"/>
        <source>%1 could not be started: %2</source>
        <translation>%1 konnte nicht gestartet werden: %2</translation>
    </message>
</context>
<context>
    <name>FirmwareSender</name>
    <message>
        <location filename="../src/core/firmwaresender.cpp" line="72"/>
        <source>The connection to the reader was lost.</source>
        <translation>Die Verbindung zum Reader ist abgebrochen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwaresender.cpp" line="77"/>
        <source>The reader restarted.</source>
        <translation>Der Reader hat neu gestartet.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwaresender.cpp" line="103"/>
        <source>The file is not a complete firmware image.</source>
        <translation>Die Datei ist kein vollständiges Firmware-Image.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwaresender.cpp" line="113"/>
        <location filename="../src/core/firmwareupdate.cpp" line="567"/>
        <source>Flash it over USB instead.</source>
        <translation>Stattdessen über USB flashen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwaresender.cpp" line="137"/>
        <location filename="../src/core/firmwaresender.cpp" line="190"/>
        <location filename="../src/core/firmwaresender.cpp" line="240"/>
        <source>Cancelled.</source>
        <translation>Abgebrochen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwaresender.cpp" line="168"/>
        <location filename="../src/core/firmwaresender.cpp" line="209"/>
        <location filename="../src/core/firmwaresender.cpp" line="219"/>
        <source>The reader does not take the firmware.</source>
        <translation>Der Reader nimmt die Firmware nicht an.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwaresender.cpp" line="202"/>
        <source>The board has no room for a second firmware.</source>
        <translation>Auf dem Board ist kein Platz für eine zweite Firmware.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwaresender.cpp" line="234"/>
        <source>The reader does not answer.</source>
        <translation>Der Reader antwortet nicht.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwaresender.cpp" line="167"/>
        <source>Flash firmware</source>
        <translation>Firmware flashen</translation>
    </message>
</context>
<context>
    <name>FirmwareUpdate</name>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="173"/>
        <source>Your file manager may open a window for the boot loader drive; you can close it.</source>
        <translation>Der Dateimanager öffnet dabei vielleicht ein Fenster für das Bootloader-Laufwerk; es kann geschlossen werden.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="196"/>
        <source>The reader has not identified itself yet; try again in a moment.</source>
        <translation>Der Reader hat sich noch nicht gemeldet; gleich noch einmal versuchen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="311"/>
        <source>Nothing written.</source>
        <translation>Nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="224"/>
        <location filename="../src/core/firmwareupdate.cpp" line="225"/>
        <source>No serial port selected.</source>
        <translation>Kein serieller Port gewählt.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="65"/>
        <location filename="../src/core/firmwareupdate.cpp" line="650"/>
        <source>The reader does not answer.</source>
        <translation>Der Reader antwortet nicht.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="104"/>
        <location filename="../src/core/firmwareupdate.cpp" line="650"/>
        <location filename="../src/core/firmwareupdate.cpp" line="714"/>
        <source>The connection to the reader was lost.</source>
        <translation>Die Verbindung zum Reader ist abgebrochen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="163"/>
        <source>This firmware is only for the %1; on another board it may drive pins that are wired differently.</source>
        <extracomment>%1 = board, e.g. ESP32-S3 (LCDWIKI ES3C40P)</extracomment>
        <translation>Diese Firmware ist nur für %1; auf einem anderen Board kann sie Pins ansteuern, die dort anders verdrahtet sind.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="214"/>
        <source>The firmware of this reader takes no update over Wi-Fi; connect it over USB.</source>
        <translation>Die Firmware dieses Readers nimmt kein Update über WLAN an; ihn über USB verbinden.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="215"/>
        <location filename="../src/core/firmwareupdate.cpp" line="417"/>
        <source>Connect to the reader first.</source>
        <translation>Zuerst mit dem Reader verbinden.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="325"/>
        <source>The reader runs firmware for the %1, not for the %2; choose the %1 to update it.</source>
        <extracomment>%1 = reader firmware board, %2 = chosen board</extracomment>
        <translation>Der Reader hat Firmware für %1, nicht für %2; zum Aktualisieren %1 wählen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="332"/>
        <source>The reader reports the board %1, which this program does not know or which does not fit its chip.</source>
        <extracomment>%1 = board id the reader firmware reports</extracomment>
        <translation>Der Reader meldet das Board %1, das dieses Programm nicht kennt oder das nicht zu seinem Chip passt.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="341"/>
        <location filename="../src/core/firmwareupdate.cpp" line="449"/>
        <source>The firmware is already being written.</source>
        <translation>Die Firmware wird schon geschrieben.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="349"/>
        <source>The reader cannot update itself over Wi-Fi.</source>
        <translation>Der Reader kann sich nicht über WLAN aktualisieren.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="365"/>
        <source>%1 is not used to flash the %2.</source>
        <extracomment>%1 = serial port, %2 = board</extracomment>
        <translation>%1 wird zum Flashen des %2 nicht benutzt.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="373"/>
        <location filename="../src/core/firmwareupdate.cpp" line="385"/>
        <source>Cancelled.</source>
        <translation>Abgebrochen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="377"/>
        <location filename="../src/core/firmwareupdate.cpp" line="438"/>
        <location filename="../src/core/firmwareupdate.cpp" line="442"/>
        <location filename="../src/core/firmwareupdate.cpp" line="528"/>
        <location filename="../src/core/firmwareupdate.cpp" line="551"/>
        <location filename="../src/core/firmwareupdate.cpp" line="591"/>
        <location filename="../src/core/firmwareupdate.cpp" line="604"/>
        <source>Flash firmware</source>
        <translation>Firmware flashen</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="378"/>
        <source>Flash</source>
        <translation>Flashen</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="394"/>
        <source>Another action is still running (%1).</source>
        <translation>Es läuft noch eine andere Aktion (%1).</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="427"/>
        <source>%1 holds only the program, not the whole flash memory. Take the file ending in .merged.bin.</source>
        <extracomment>%1 = file name</extracomment>
        <translation>%1 enthält nur das Programm, nicht den ganzen Flash-Speicher. Nimm die Datei, die auf .merged.bin endet.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="437"/>
        <location filename="../src/core/firmwareupdate.cpp" line="441"/>
        <location filename="../src/core/firmwareupdate.cpp" line="554"/>
        <location filename="../src/core/firmwareupdate.cpp" line="595"/>
        <source>Flashing ...</source>
        <translation>Flashe ...</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="449"/>
        <source>Flashing could not be started.</source>
        <translation>Das Flashen ließ sich nicht starten.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="457"/>
        <location filename="../src/core/firmwareupdate.cpp" line="612"/>
        <location filename="../src/core/firmwareupdate.cpp" line="686"/>
        <location filename="../src/core/firmwareupdate.cpp" line="687"/>
        <source>Flashing cancelled.</source>
        <translation>Flashen abgebrochen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="458"/>
        <location filename="../src/cli/cli.cpp" line="2631"/>
        <source>Flashing cancelled. The board may have no working firmware now; flash it again.</source>
        <translation>Flashen abgebrochen. Das Board hat jetzt womöglich keine lauffähige Firmware; bitte erneut flashen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="511"/>
        <location filename="../src/core/firmwareupdate.cpp" line="625"/>
        <location filename="../src/core/firmwareupdate.cpp" line="690"/>
        <source>Flashing failed.</source>
        <translation>Flashen fehlgeschlagen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="516"/>
        <location filename="../src/core/firmwareupdate.cpp" line="691"/>
        <source>Flashing failed: %1</source>
        <translation>Flashen fehlgeschlagen: %1</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="479"/>
        <location filename="../src/core/firmwareupdate.cpp" line="666"/>
        <source>Firmware written.</source>
        <translation>Firmware geschrieben.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="139"/>
        <source>firmware v%1</source>
        <translation>Firmware v%1</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="139"/>
        <source>firmware that tells no version</source>
        <translation>Firmware ohne Versionsangabe</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="480"/>
        <source>Firmware written. Connect the reader to check its version.</source>
        <translation>Firmware geschrieben. Reader verbinden, um die Version zu prüfen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="485"/>
        <source>Firmware written. Connecting to %1 ...</source>
        <translation>Firmware geschrieben. Verbinde mit %1 ...</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="490"/>
        <source>Could not open %1: %2</source>
        <translation>%1 konnte nicht geöffnet werden: %2</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="500"/>
        <source>The reader has not reported yet. If the controller did not restart after flashing, press EN or RST once.</source>
        <translation>Der Reader hat sich noch nicht gemeldet. Ist der Controller nach dem Flashen nicht neu gestartet, einmal EN oder RST drücken.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="592"/>
        <source>Load the firmware over Wi-Fi</source>
        <translation>Firmware über WLAN laden</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="657"/>
        <source>Firmware written; the reader restarts with it. Do not unplug it now, connect again in a moment.</source>
        <translation>Firmware geschrieben; der Reader startet damit neu. Jetzt nicht abziehen, gleich wieder verbinden.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="714"/>
        <source>The reader restarted.</source>
        <translation>Der Reader hat neu gestartet.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="651"/>
        <location filename="../src/core/firmwareupdate.cpp" line="716"/>
        <source>It is not known whether it has the new firmware.</source>
        <translation>Ob er die neue Firmware hat, ist nicht bekannt.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="141"/>
        <source>Install %1 on the %2?</source>
        <extracomment>%1 = firmware v42, %2 = board</extracomment>
        <translation>%1 auf dem %2 installieren?</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="143"/>
        <source>Source: %1</source>
        <extracomment>%1 = address of the file</extracomment>
        <translation>Quelle: %1</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="145"/>
        <source>the OmniSpool firmware v%1</source>
        <translation>OmniSpool-Firmware v%1</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="150"/>
        <source>Write %1 to the %2?</source>
        <translation>%1 auf den %2 schreiben?</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="151"/>
        <source>Write %1 to the %2 on %3?</source>
        <translation>%1 auf den %2 an %3 schreiben?</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="154"/>
        <source>Hold BOOTSEL while plugging the board in.</source>
        <translation>Beim Einstecken des Boards BOOTSEL gedrückt halten.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="155"/>
        <source>If no drive appears, hold BOOTSEL while plugging the board in.</source>
        <translation>Erscheint kein Laufwerk, beim Einstecken des Boards BOOTSEL gedrückt halten.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="157"/>
        <source>The firmware on the controller is replaced.</source>
        <translation>Die Firmware auf dem Controller wird ersetzt.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="237"/>
        <location filename="../src/core/firmwareupdate.cpp" line="568"/>
        <source>esptool not found. Install esptool 5 or newer.</source>
        <translation>esptool nicht gefunden. esptool 5 oder neuer installieren.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="241"/>
        <source>%1 not found. Install %1.</source>
        <extracomment>%1 = avrdude, dfu-util or bossac</extracomment>
        <translation>%1 nicht gefunden. %1 installieren.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="250"/>
        <source>This program has no firmware for the %1.</source>
        <extracomment>%1 = board</extracomment>
        <translation>Dieses Programm bringt keine Firmware für %1 mit.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="253"/>
        <source>Missing: %1. A build with -DOMNISPOOL_BUILD_FIRMWARE=ON adds it if arduino-cli and the Arduino core of the board are installed.</source>
        <extracomment>%1 = files</extracomment>
        <translation>Es fehlen: %1. Ein Build mit -DOMNISPOOL_BUILD_FIRMWARE=ON erzeugt sie, wenn arduino-cli und der Arduino-Core des Boards installiert sind.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="737"/>
        <source>The reader reports firmware v%1 as before. If the new file did not start, the old one still runs.</source>
        <translation>Der Reader meldet wie zuvor Firmware v%1. Ist die neue Datei nicht gestartet, läuft noch die alte.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="739"/>
        <location filename="../src/core/firmwareupdate.cpp" line="744"/>
        <source>The reader restarted with firmware v%1.</source>
        <translation>Der Reader ist mit Firmware v%1 neu gestartet.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="748"/>
        <source>OK: the reader runs the new firmware v%1.</source>
        <translation>OK: Der Reader läuft mit der neuen Firmware v%1.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="753"/>
        <source>Warning: the reader reports firmware v%1, expected v%2.</source>
        <translation>Warnung: Der Reader meldet Firmware v%1, erwartet v%2.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="290"/>
        <source>Firmware update available: the reader runs v%1, this program ships v%2.</source>
        <translation>Firmware-Update verfügbar: Der Reader hat v%1, dieses Programm liefert v%2 mit.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="594"/>
        <source>The reader loads the firmware over Wi-Fi ...</source>
        <translation>Der Reader lädt die Firmware über WLAN ...</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="687"/>
        <location filename="../src/core/firmwareupdate.cpp" line="691"/>
        <location filename="../src/core/firmwareupdate.cpp" line="715"/>
        <source>The reader keeps its firmware.</source>
        <translation>Der Reader behält seine Firmware.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="557"/>
        <location filename="../src/core/firmwareupdate.cpp" line="606"/>
        <source>The reader does not take the firmware.</source>
        <translation>Der Reader nimmt die Firmware nicht an.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="529"/>
        <source>Ask the running firmware</source>
        <translation>Laufende Firmware fragen</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="555"/>
        <source>Write the firmware</source>
        <translation>Firmware schreiben</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="579"/>
        <source>Restart the controller</source>
        <translation>Controller neu starten</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="540"/>
        <source>%1 could not be read: %2</source>
        <translation>%1 konnte nicht gelesen werden: %2</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="658"/>
        <source>Firmware written, but the reader has not reported yet. Unplug it, plug it in again and connect.</source>
        <translation>Firmware geschrieben, aber der Reader hat sich noch nicht gemeldet. Einmal abziehen, wieder anstecken und verbinden.</translation>
    </message>
</context>
<context>
    <name>Hints</name>
    <message>
        <location filename="../src/ui/uihelpers.cpp" line="130"/>
        <source>Reset the tag if possible: %1</source>
        <extracomment>%1 = link to the reset</extracomment>
        <translation>Tag zurücksetzen, falls möglich: %1</translation>
    </message>
    <message>
        <location filename="../src/ui/uihelpers.cpp" line="131"/>
        <source>Diagnostics → Tools → Reset tag</source>
        <translation>Diagnose → Werkzeuge → Tag zurücksetzen</translation>
    </message>
    <message>
        <location filename="../src/ui/uihelpers.cpp" line="159"/>
        <source>What is on the tag: %1</source>
        <extracomment>%1 = link to the analysis</extracomment>
        <translation>Was auf dem Tag ist: %1</translation>
    </message>
    <message>
        <location filename="../src/ui/uihelpers.cpp" line="160"/>
        <source>Diagnostics → Tag analysis → Analyse tag</source>
        <translation>Diagnose → Tag-Analyse → Tag analysieren</translation>
    </message>
</context>
<context>
    <name>MainWindow</name>
    <message>
        <location filename="../src/mainwindow.cpp" line="58"/>
        <source>Passwords saved on the device: %1 new, %2 of them renamed (name already used).</source>
        <extracomment>%1 = new entries, %2 = of them renamed</extracomment>
        <translation>Passwörter auf dem Gerät gespeichert: %1 neu, davon %2 umbenannt (Name schon vergeben).</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="91"/>
        <source>Diagnostics</source>
        <translation>Diagnose</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="109"/>
        <source>Reader disconnected.</source>
        <translation>Reader getrennt.</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="132"/>
        <source>Filament database not found. Load it in the OpenSpool tab.</source>
        <translation>Filament-Datenbank nicht gefunden. Im Tab OpenSpool laden.</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="55"/>
        <source>Passwords saved on the device: %1 new.</source>
        <extracomment>%1 = new entries</extracomment>
        <translation>Passwörter auf dem Gerät gespeichert: %1 neu.</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="63"/>
        <source>OmniSpool %1</source>
        <extracomment>%1 = version number, e.g. 0.0.1</extracomment>
        <translation>OmniSpool %1</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="113"/>
        <source>Reader ready.</source>
        <translation>Reader bereit.</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="137"/>
        <source>&amp;Language</source>
        <translation>&amp;Sprache (Language)</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="143"/>
        <source>&amp;System language</source>
        <translation>&amp;Systemsprache</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="157"/>
        <source>Language</source>
        <translation>Sprache</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="158"/>
        <source>The new language is used after restarting OmniSpool.</source>
        <translation>Die neue Sprache gilt nach einem Neustart von OmniSpool.</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="161"/>
        <source>&amp;Passwords</source>
        <translation>&amp;Passwörter</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="163"/>
        <source>&amp;Export NTAG passwords...</source>
        <translation>NTAG-Passwörter &amp;exportieren …</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="166"/>
        <source>&amp;Import NTAG passwords...</source>
        <translation>NTAG-Passwörter &amp;importieren …</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="169"/>
        <source>&amp;Send to the display device...</source>
        <translation>An das Display-Gerät &amp;senden …</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="185"/>
        <source>%1 (not available: built without libsodium)</source>
        <translation>%1 (nicht verfügbar: ohne libsodium gebaut)</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="192"/>
        <source>No saved passwords to export.</source>
        <translation>Keine gespeicherten Passwörter zum Exportieren.</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="195"/>
        <source>Export NTAG passwords</source>
        <translation>NTAG-Passwörter exportieren</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="197"/>
        <location filename="../src/mainwindow.cpp" line="213"/>
        <source>Password export (*.json)</source>
        <translation>Passwort-Export (*.json)</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="206"/>
        <source>NTAG passwords exported (encrypted): %1</source>
        <translation>NTAG-Passwörter exportiert (verschlüsselt): %1</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="212"/>
        <source>Import NTAG passwords</source>
        <translation>NTAG-Passwörter importieren</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="227"/>
        <source>NTAG passwords imported: %1 new.</source>
        <extracomment>%1 = new entries</extracomment>
        <translation>NTAG-Passwörter importiert: %1 neu.</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="230"/>
        <source>NTAG passwords imported: %1 new, %2 of them renamed (name already used).</source>
        <extracomment>%1 = new entries, %2 = of them renamed</extracomment>
        <translation>NTAG-Passwörter importiert: %1 neu, davon %2 umbenannt (Name schon vergeben).</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="240"/>
        <source>No saved passwords to send.</source>
        <translation>Keine gespeicherten Passwörter zum Senden.</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="248"/>
        <source>Confirm on the screen of the device.</source>
        <translation>Am Bildschirm des Geräts bestätigen.</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="258"/>
        <source>&quot;%1&quot; is still running. Stopped now, it can leave a tag half written or a board without firmware.

Close anyway?</source>
        <extracomment>%1 = what runs, e.g. Flash firmware</extracomment>
        <translation>„%1“ läuft noch. Ein Abbruch jetzt kann ein Tag halb beschrieben oder ein Board ohne Firmware zurücklassen.

Trotzdem schließen?</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="260"/>
        <source>Close OmniSpool</source>
        <translation>OmniSpool schließen</translation>
    </message>
</context>
<context>
    <name>MfcNdefJob</name>
    <message>
        <location filename="../src/core/mfcndefjob.cpp" line="45"/>
        <source>Another MIFARE Classic action is still running.</source>
        <translation>Eine andere MIFARE-Classic-Aktion läuft noch.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="40"/>
        <source>NDEF needs a MIFARE Classic 1K or 4K tag.</source>
        <translation>NDEF braucht ein MIFARE-Classic-1K- oder -4K-Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="53"/>
        <source>Key B must have 6 bytes.</source>
        <translation>Schlüssel B muss 6 Bytes haben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="129"/>
        <source>The reader did not accept the command.</source>
        <translation>Der Reader hat den Befehl nicht angenommen.</translation>
    </message>
    <message>
        <location filename="../src/core/mfcndefjob.cpp" line="69"/>
        <source>Read MIFARE Classic tag</source>
        <translation>MIFARE-Classic-Tag lesen</translation>
    </message>
    <message>
        <location filename="../src/core/mfcndefjob.cpp" line="71"/>
        <source>Write MIFARE Classic tag</source>
        <translation>MIFARE-Classic-Tag schreiben</translation>
    </message>
    <message>
        <location filename="../src/core/mfcndefjob.cpp" line="73"/>
        <source>Change MIFARE Classic protection</source>
        <translation>MIFARE-Classic-Schutz ändern</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="81"/>
        <source>Sectors %1–%2</source>
        <extracomment>%1 = first sector, %2 = last sector</extracomment>
        <translation>Sektoren %1–%2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="84"/>
        <source>Sector %1</source>
        <extracomment>%1 = sector</extracomment>
        <translation>Sektor %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="88"/>
        <source>Read the application directory (MAD)</source>
        <translation>Anwendungsverzeichnis (MAD) lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="90"/>
        <source>Read the second application directory (MAD2)</source>
        <translation>Zweites Anwendungsverzeichnis (MAD2) lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="93"/>
        <source>%1: check whether the tag is blank</source>
        <extracomment>%1 = &quot;Sector 1&quot; or &quot;Sectors 1–15&quot;</extracomment>
        <translation>%1: prüfen, ob das Tag leer ist</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="96"/>
        <source>%1: check the format</source>
        <extracomment>%1 = &quot;Sector 1&quot; or &quot;Sectors 1–15&quot;</extracomment>
        <translation>%1: Format prüfen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="99"/>
        <source>%1: read the NDEF data</source>
        <extracomment>%1 = &quot;Sector 1&quot; or &quot;Sectors 1–15&quot;</extracomment>
        <translation>%1: NDEF-Daten lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="101"/>
        <source>Read the access bits</source>
        <translation>Zugriffsbits lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="104"/>
        <source>Find key B: try key %1 of %2</source>
        <extracomment>%1 = key number, %2 = number of keys</extracomment>
        <translation>Schlüssel B suchen: Schlüssel %1 von %2 probieren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="107"/>
        <source>%1: write</source>
        <translation>%1: schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="107"/>
        <source>%1: lock</source>
        <extracomment>%1 = &quot;Sector 1&quot; or &quot;Sectors 1–15&quot;</extracomment>
        <translation>%1: sperren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="138"/>
        <source>The reader did not answer.</source>
        <translation>Der Reader hat nicht geantwortet.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="183"/>
        <source>The tag holds no OpenSpool data.</source>
        <translation>Das Tag enthält keine OpenSpool-Daten.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="269"/>
        <source>Another application uses this tag; OmniSpool does not overwrite it.</source>
        <translation>Eine andere Anwendung benutzt dieses Tag; OmniSpool überschreibt es nicht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="272"/>
        <source>The tag is formatted differently; OmniSpool cannot write it.</source>
        <translation>Das Tag ist anders formatiert; OmniSpool kann es nicht beschreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="291"/>
        <source>OmniSpool cannot format this tag: sector %1 is in use.</source>
        <extracomment>%1 = sector number</extracomment>
        <translation>OmniSpool kann dieses Tag nicht formatieren: Sektor %1 ist belegt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="343"/>
        <source>OmniSpool cannot format this tag: sector %1 has an unknown key.</source>
        <extracomment>%1 = sector number</extracomment>
        <translation>OmniSpool kann dieses Tag nicht formatieren: Sektor %1 hat einen unbekannten Schlüssel.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="354"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="397"/>
        <source>This tag is write-protected and cannot be written.</source>
        <translation>Dieses Tag ist schreibgeschützt und lässt sich nicht beschreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="423"/>
        <source>OmniSpool cannot write this tag: a key of sector %1 is not known.</source>
        <extracomment>%1 = sector number</extracomment>
        <translation>OmniSpool kann dieses Tag nicht beschreiben: Ein Schlüssel von Sektor %1 ist unbekannt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="187"/>
        <source>MAD2 (sector 16) does not accept the MAD key.</source>
        <translation>MAD2 (Sektor 16) nimmt den MAD-Schlüssel nicht an.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="207"/>
        <source>Sector %1 does not accept the NDEF key.</source>
        <translation>Sektor %1 nimmt den NDEF-Schlüssel nicht an.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="208"/>
        <source>An NDEF sector does not accept the NDEF key.</source>
        <translation>Ein NDEF-Sektor nimmt den NDEF-Schlüssel nicht an.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="211"/>
        <source>OmniSpool cannot read this tag: it uses other keys.</source>
        <translation>OmniSpool kann dieses Tag nicht lesen: Es benutzt andere Schlüssel.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="248"/>
        <source>No NDEF message on the tag.</source>
        <translation>Keine NDEF-Nachricht auf dem Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="333"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="352"/>
        <source>The tag is locked (read-only) for good.</source>
        <translation>Das Tag ist dauerhaft gesperrt (nur lesbar).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="400"/>
        <source>The tag is protected with a password that is not known. Enter the tag password.</source>
        <translation>Das Tag ist mit einem unbekannten Passwort geschützt. Bitte das Tag-Passwort angeben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="510"/>
        <source>The data is written completely, but locking stopped at sector %1: %2 Sectors locked before it stay locked for good, the others are still writable. The tag stays readable.</source>
        <extracomment>%1 = sector number, %2 = reason</extracomment>
        <translation>Die Daten sind vollständig geschrieben, aber das Sperren brach bei Sektor %1 ab: %2 Davor gesperrte Sektoren bleiben dauerhaft gesperrt, die übrigen sind noch beschreibbar. Das Tag bleibt lesbar.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="519"/>
        <source>The sector does not accept the key.</source>
        <translation>Der Sektor nimmt den Schlüssel nicht an.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="532"/>
        <source>The reader reported an unexpected block.</source>
        <translation>Der Reader hat einen unerwarteten Block gemeldet.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="521"/>
        <source>Sector %1 does not accept the key. The tag may be partly written; write it again.</source>
        <extracomment>%1 = sector number</extracomment>
        <translation>Sektor %1 nimmt den Schlüssel nicht an. Das Tag ist eventuell teilweise beschrieben; bitte erneut schreiben.</translation>
    </message>
</context>
<context>
    <name>MfcResetJob</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="38"/>
        <source>Invalid reset request (UID or keys).</source>
        <translation>Ungültiger Auftrag zum Zurücksetzen (UID oder Schlüssel).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="253"/>
        <source>The reader did not accept the command.</source>
        <translation>Der Reader hat den Befehl nicht angenommen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="67"/>
        <source>Sector %1: reset keys and access bits with key A %2 of %3</source>
        <extracomment>%1 = sector, %2 = key number, %3 = number of keys</extracomment>
        <translation>Sektor %1: Schlüssel und Zugriffsbits mit Schlüssel A %2 von %3 zurücksetzen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="72"/>
        <source>Sector %1: reset the access bits with key B %2 of %3</source>
        <extracomment>%1 = sector, %2 = key number, %3 = number of keys</extracomment>
        <translation>Sektor %1: Zugriffsbits mit Schlüssel B %2 von %3 zurücksetzen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="77"/>
        <source>Sector %1: reset the keys</source>
        <extracomment>%1 = sector</extracomment>
        <translation>Sektor %1: Schlüssel zurücksetzen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="80"/>
        <source>Sector %1: clear the data blocks</source>
        <extracomment>%1 = sector</extracomment>
        <translation>Sektor %1: Datenblöcke löschen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="83"/>
        <source>Sector %1: check the transport state</source>
        <extracomment>%1 = sector</extracomment>
        <translation>Sektor %1: Transportzustand prüfen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="85"/>
        <source>Check whether the tag is still on the reader</source>
        <translation>Prüfen, ob das Tag noch auf dem Reader liegt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="162"/>
        <source>Sector %1: no known key B may change the access bits. A tag never returns key B; it has to come from a dump.</source>
        <extracomment>%1 = sector number</extracomment>
        <translation>Sektor %1: Kein bekannter Schlüssel B darf die Zugriffsbits ändern. Ein Tag gibt Schlüssel B nie heraus; er muss aus einem Dump kommen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="258"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="179"/>
        <source>The reader did not answer.</source>
        <translation>Der Reader hat nicht geantwortet.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="187"/>
        <source>Sector %1 opens with none of the known keys A.</source>
        <extracomment>%1 = sector number</extracomment>
        <translation>Sektor %1 öffnet sich mit keinem der bekannten Schlüssel A.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="221"/>
        <source>Sector %1 does not read back in the transport state.</source>
        <extracomment>%1 = sector number</extracomment>
        <translation>Sektor %1 liest sich nicht im Transportzustand zurück.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="243"/>
        <source>Tag %1 was removed during the reset. Put it back on the reader and reset again.</source>
        <extracomment>%1 = tag UID</extracomment>
        <translation>Tag %1 wurde während des Zurücksetzens entfernt. Wieder auf den Reader legen und erneut zurücksetzen.</translation>
    </message>
</context>
<context>
    <name>NetworkLink</name>
    <message>
        <location filename="../src/core/networklink.cpp" line="74"/>
        <source>no answer</source>
        <translation>keine Antwort</translation>
    </message>
    <message>
        <location filename="../src/core/networklink.cpp" line="90"/>
        <source>%1 was not found in the network. Is it switched on? If its address changed, connect it once over USB.</source>
        <extracomment>%1 = name of the reader in the network</extracomment>
        <translation>%1 wurde im Netz nicht gefunden. Ist er eingeschaltet? Hat sich seine Adresse geändert, ihn einmal über USB verbinden.</translation>
    </message>
    <message>
        <location filename="../src/core/networklink.cpp" line="144"/>
        <source>This is no reader in the network.</source>
        <translation>Das ist kein Reader im Netz.</translation>
    </message>
    <message>
        <location filename="../src/core/networklink.cpp" line="170"/>
        <location filename="../src/core/networklink.cpp" line="201"/>
        <source>no OmniSpool reader</source>
        <translation>kein OmniSpool-Reader</translation>
    </message>
    <message>
        <location filename="../src/core/networklink.cpp" line="192"/>
        <source>Could not connect to %1: %2</source>
        <extracomment>%1 = reader, %2 = reason</extracomment>
        <translation>Verbindung mit %1 nicht möglich: %2</translation>
    </message>
    <message>
        <location filename="../src/core/networklink.cpp" line="206"/>
        <source>another reader answers</source>
        <translation>ein anderer Reader antwortet</translation>
    </message>
    <message>
        <location filename="../src/core/networklink.cpp" line="219"/>
        <source>The access password saved on %1 cannot be read. Set it again over USB.</source>
        <extracomment>%1 = name of the reader in the network</extracomment>
        <translation>Das auf %1 gespeicherte Zugriffspasswort ist nicht lesbar. Bitte über USB neu setzen.</translation>
    </message>
    <message>
        <location filename="../src/core/networklink.cpp" line="248"/>
        <source>%1 asks for the password in an unknown or unsafe way.</source>
        <translation>%1 fragt das Passwort auf unbekannte oder unsichere Weise ab.</translation>
    </message>
</context>
<context>
    <name>NewPasswordDialog</name>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="26"/>
        <source>New NTAG password</source>
        <translation>Neues NTAG-Passwort</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="31"/>
        <source>e.g. Workshop</source>
        <translation>z. B. Werkstatt</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="36"/>
        <source>Random</source>
        <translation>Zufällig</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="41"/>
        <source>Name:</source>
        <translation>Name:</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="42"/>
        <source>Password (12 hex digits):</source>
        <translation>Passwort (12 Hex-Ziffern):</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="324"/>
        <source>The password needs 12 hex digits; with 8 the last four count as 0000.</source>
        <translation>Das Passwort braucht 12 Hex-Ziffern; bei 8 zählen die letzten vier als 0000.</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="95"/>
        <source>Not remembered: write down all digits. Without them a protected tag cannot be changed any more.</source>
        <translation>Nicht gemerkt: Alle Ziffern aufschreiben. Ohne sie lässt sich ein geschütztes Tag nicht mehr ändern.</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="45"/>
        <source>Remember in the system password store</source>
        <translation>Im Passwortspeicher des Systems merken</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="51"/>
        <source>No system password store available in this build.</source>
        <translation>In diesem Build ist kein System-Passwortspeicher verfügbar.</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="314"/>
        <source>Enter a name.</source>
        <translation>Namen eingeben.</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="316"/>
        <source>This name is already used.</source>
        <translation>Dieser Name ist schon vergeben.</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="327"/>
        <source>Tags come with the password FFFFFFFF; it protects nothing. Choose other digits.</source>
        <translation>Tags haben ab Werk das Passwort FFFFFFFF; es schützt nichts. Bitte andere Ziffern wählen.</translation>
    </message>
</context>
<context>
    <name>NtagProtectionBox</name>
    <message>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="17"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="684"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="165"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="632"/>
        <source>Write protection</source>
        <translation>Schreibschutz</translation>
    </message>
    <message>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="21"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="634"/>
        <source>None</source>
        <translation>Keiner</translation>
    </message>
    <message>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="24"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="636"/>
        <source>Password (reversible)</source>
        <translation>Passwort (wieder entfernbar)</translation>
    </message>
    <message>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="26"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="637"/>
        <source>Lock permanently (can never be changed again)</source>
        <translation>Dauerhaft sperren (nie wieder änderbar)</translation>
    </message>
    <message>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="38"/>
        <source>Used to protect the tag and to write already protected tags.</source>
        <translation>Zum Schützen des Tags und zum Beschreiben schon geschützter Tags.</translation>
    </message>
    <message>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="39"/>
        <source>New...</source>
        <translation>Neu …</translation>
    </message>
    <message>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="41"/>
        <source>Delete</source>
        <translation>Löschen</translation>
    </message>
    <message>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="43"/>
        <source>Password:</source>
        <translation>Passwort:</translation>
    </message>
    <message>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="54"/>
        <source>Remove password from tag</source>
        <translation>Passwort vom Tag entfernen</translation>
    </message>
    <message>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="127"/>
        <source>%1 (this session only)</source>
        <translation>%1 (nur diese Sitzung)</translation>
    </message>
    <message>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="132"/>
        <source>Passwords are only kept until OmniSpool is closed.</source>
        <translation>Passwörter bleiben nur bis zum Beenden von OmniSpool erhalten.</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="335"/>
        <source>Delete password</source>
        <translation>Passwort löschen</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="336"/>
        <source>Delete the saved password &quot;%1&quot;? Tags protected with it can then only be changed if you know the password.</source>
        <translation>Gespeichertes Passwort „%1“ löschen? Damit geschützte Tags lassen sich danach nur noch ändern, wenn du das Passwort kennst.</translation>
    </message>
</context>
<context>
    <name>NtagRead</name>
    <message>
        <location filename="../src/core/ntagread.cpp" line="44"/>
        <source>This is no NTAG213/215/216 tag: %1</source>
        <translation>Das ist kein NTAG213/215/216-Tag: %1</translation>
    </message>
    <message>
        <location filename="../src/core/ntagread.cpp" line="22"/>
        <location filename="../src/core/ntagread.cpp" line="48"/>
        <source>NTAG details</source>
        <translation>NTAG-Details</translation>
    </message>
    <message>
        <location filename="../src/core/ntagread.cpp" line="33"/>
        <source>Unexpected answer from the reader (NTAG data).</source>
        <translation>Unerwartete Antwort vom Reader (NTAG-Daten).</translation>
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
        <translation>Lese das Tag ... (Tag auf den Reader legen)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="106"/>
        <source>OpenPrintTag needs an NFC-V tag such as ICODE SLIX2.</source>
        <translation>OpenPrintTag braucht ein NFC-V-Tag wie ICODE SLIX2.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="109"/>
        <source>The memory of the tag could not be read.</source>
        <translation>Der Speicher des Tags konnte nicht gelesen werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="117"/>
        <source>The OpenPrintTag data on the tag is damaged.</source>
        <translation>Die OpenPrintTag-Daten auf dem Tag sind beschädigt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="133"/>
        <source>OpenPrintTag data read.</source>
        <translation>OpenPrintTag-Daten gelesen.</translation>
    </message>
</context>
<context>
    <name>OpenPrintTagTab</name>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="100"/>
        <source>%1: not a date (YYYY-MM-DD).</source>
        <extracomment>%1 = field</extracomment>
        <translation>%1: kein Datum (JJJJ-MM-TT).</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="206"/>
        <source>not set</source>
        <translation>nicht gesetzt</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="196"/>
        <source>Only to pick from the database; OpenPrintTag stores the material type below.</source>
        <translation>Nur zur Auswahl aus der Datenbank; OpenPrintTag speichert den Materialtyp darunter.</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="219"/>
        <source>Brand:</source>
        <translation>Hersteller:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="220"/>
        <source>Material in the database:</source>
        <translation>Material in der Datenbank:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="221"/>
        <source>Material name:</source>
        <translation>Materialname:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="155"/>
        <source>&lt;a href=&quot;https://openprinttag.org&quot;&gt;OpenPrintTag&lt;/a&gt; needs an NFC-V tag such as ICODE SLIX2 and a reader with PN5180, CLRC663, PN7150 or PN7160.</source>
        <translation>&lt;a href=&quot;https://openprinttag.org&quot;&gt;OpenPrintTag&lt;/a&gt; braucht ein NFC-V-Tag wie ICODE SLIX2 und einen Reader mit PN5180, CLRC663, PN7150 oder PN7160.</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="163"/>
        <source>Material data</source>
        <translation>Materialdaten</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="201"/>
        <source>e.g. FF8800 or FF8800CC</source>
        <translation>z. B. FF8800 oder FF8800CC</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="222"/>
        <source>Color code:</source>
        <translation>Farbcode:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="223"/>
        <source>Material class:</source>
        <translation>Materialklasse:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="224"/>
        <source>Material type:</source>
        <translation>Materialtyp:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="225"/>
        <source>Material tags:</source>
        <translation>Material-Tags:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="226"/>
        <source>Nozzle temperature in °C:</source>
        <translation>Düsentemperatur in °C:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="227"/>
        <location filename="../src/ui/openprinttagtab.cpp" line="230"/>
        <source>min</source>
        <translation>min</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="227"/>
        <location filename="../src/ui/openprinttagtab.cpp" line="230"/>
        <source>max</source>
        <translation>max</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="228"/>
        <source>Preheat temperature in °C:</source>
        <translation>Vorheiztemperatur in °C:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="229"/>
        <source>Bed temperature in °C:</source>
        <translation>Betttemperatur in °C:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="231"/>
        <source>Density in g/cm³:</source>
        <translation>Dichte in g/cm³:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="232"/>
        <source>Diameter in mm:</source>
        <translation>Durchmesser in mm:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="232"/>
        <source>not set (1.75)</source>
        <translation>nicht gesetzt (1,75)</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="233"/>
        <source>Net weight in g:</source>
        <translation>Nettogewicht in g:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="234"/>
        <location filename="../src/ui/openprinttagtab.cpp" line="236"/>
        <source>nominal</source>
        <translation>Nennwert</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="235"/>
        <location filename="../src/ui/openprinttagtab.cpp" line="237"/>
        <source>actual</source>
        <translation>tatsächlich</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="236"/>
        <source>Length in mm:</source>
        <translation>Länge in mm:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="238"/>
        <source>Empty spool in g:</source>
        <translation>Leerspule in g:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="239"/>
        <source>GTIN:</source>
        <translation>GTIN:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="240"/>
        <source>Manufactured:</source>
        <translation>Hergestellt:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="240"/>
        <source>YYYY-MM-DD</source>
        <translation>JJJJ-MM-TT</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="247"/>
        <source>Used in g:</source>
        <translation>Verbraucht in g:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="290"/>
        <source>Only on ICODE SLIX2 tags. The used amount stays writable.</source>
        <translation>Nur bei ICODE-SLIX2-Tags. Der Verbrauch bleibt beschreibbar.</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="312"/>
        <source>Filament database not loaded. Load it in the OpenSpool tab.</source>
        <translation>Filament-Datenbank nicht geladen. Im Tab OpenSpool laden.</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="372"/>
        <source>Color code: 6 or 8 hex digits, e.g. FF8800.</source>
        <translation>Farbcode: 6 oder 8 Hex-Ziffern, z. B. FF8800.</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="651"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="62"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="122"/>
        <source>Protected with a password.</source>
        <translation>Mit Passwort geschützt.</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="653"/>
        <source>Locked for good. The used amount can still be changed.</source>
        <translation>Dauerhaft gesperrt. Der Verbrauch lässt sich noch ändern.</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="251"/>
        <source>Field</source>
        <translation>Feld</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="251"/>
        <source>Value</source>
        <translation>Wert</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="265"/>
        <source>Add field</source>
        <translation>Feld hinzufügen</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="267"/>
        <source>Remove field</source>
        <translation>Feld entfernen</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="273"/>
        <source>Other fields:</source>
        <translation>Weitere Felder:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="278"/>
        <source>Writing</source>
        <translation>Schreiben</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="280"/>
        <source>Change these fields, keep the others</source>
        <translation>Diese Felder ändern, die übrigen behalten</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="283"/>
        <source>New spool: remove all other data first</source>
        <translation>Neue Spule: alle übrigen Daten vorher entfernen</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="293"/>
        <source>Write tag</source>
        <translation>Tag beschreiben</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="295"/>
        <source>Read tag</source>
        <translation>Tag lesen</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="625"/>
        <source>remaining %1 g</source>
        <extracomment>%1 = grams</extracomment>
        <translation>%1 g übrig</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="660"/>
        <source>A check changed the form; check it and write again.</source>
        <translation>Eine Prüfung hat das Formular geändert; bitte prüfen und erneut schreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="998"/>
        <source>Too much data for an ICODE SLIX2 tag.</source>
        <translation>Zu viele Daten für ein ICODE-SLIX2-Tag.</translation>
    </message>
</context>
<context>
    <name>OpenPrintTagWrite</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="122"/>
        <source>Choose or create a password first.</source>
        <translation>Erst ein Passwort auswählen oder anlegen.</translation>
    </message>
    <message>
        <location filename="../src/core/openprinttagwrite.cpp" line="89"/>
        <source>Remove tag password</source>
        <translation>Tag-Passwort entfernen</translation>
    </message>
    <message>
        <location filename="../src/core/openprinttagwrite.cpp" line="89"/>
        <source>Write OpenPrintTag tag</source>
        <translation>OpenPrintTag-Tag beschreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTigerTagFlow.cpp" line="37"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="244"/>
        <source>Overwrite tag</source>
        <translation>Tag überschreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTigerTagFlow.cpp" line="40"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="245"/>
        <source>Overwrite</source>
        <translation>Überschreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="215"/>
        <source>Cancelled; nothing written.</source>
        <translation>Abgebrochen; nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="204"/>
        <source>Lock tag permanently</source>
        <translation>Tag dauerhaft sperren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="174"/>
        <source>The tag is password-protected. Choose its password and try again.</source>
        <translation>Das Tag ist passwortgeschützt. Sein Passwort auswählen und erneut versuchen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="252"/>
        <source>It could not be saved which password the tag gets; nothing written.</source>
        <translation>Es ließ sich nicht speichern, welches Passwort das Tag bekommt; nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="313"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="594"/>
        <source>Get a random number</source>
        <translation>Zufallszahl holen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="314"/>
        <source>Send the password</source>
        <translation>Passwort senden</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="332"/>
        <source>Write a new password</source>
        <translation>Neues Passwort schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="348"/>
        <source>Read back</source>
        <translation>Zurücklesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="364"/>
        <source>Remove the page protection</source>
        <translation>Seitenschutz entfernen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="379"/>
        <source>Set AFI to 0</source>
        <translation>AFI auf 0 setzen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="381"/>
        <source>Set DSFID to 0</source>
        <translation>DSFID auf 0 setzen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="386"/>
        <source>Write block %1</source>
        <translation>Block %1 schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="409"/>
        <source>Protect blocks 0 to %1 against writing</source>
        <translation>Blöcke 0 bis %1 gegen Schreiben schützen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="411"/>
        <source>Check the page protection</source>
        <translation>Seitenschutz prüfen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="417"/>
        <source>Lock block %1</source>
        <translation>Block %1 sperren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="420"/>
        <source>Lock AFI</source>
        <translation>AFI sperren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="422"/>
        <source>Lock DSFID</source>
        <translation>DSFID sperren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="424"/>
        <source>Switch EAS off</source>
        <translation>EAS ausschalten</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="425"/>
        <source>Lock EAS</source>
        <translation>EAS sperren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="462"/>
        <source>Erasing the data</source>
        <translation>Löschen der Daten</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="557"/>
        <source>Block %1 and the following are not erased.</source>
        <extracomment>%1 = first block</extracomment>
        <translation>Block %1 und die folgenden sind nicht gelöscht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="700"/>
        <source>The old password of the tag could not be removed.</source>
        <translation>Das alte Passwort des Tags ließ sich nicht entfernen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="790"/>
        <source>The tag already holds this data; nothing written.</source>
        <translation>Das Tag enthält diese Daten schon; nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="791"/>
        <source>OpenPrintTag data written.</source>
        <translation>OpenPrintTag-Daten geschrieben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="449"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="250"/>
        <source>Keep the tag on the reader until writing is done.</source>
        <translation>Das Tag liegen lassen, bis das Schreiben fertig ist.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="554"/>
        <source>Block %1 and the following read back other data than written; write the tag again.</source>
        <extracomment>%1 = first block</extracomment>
        <translation>Block %1 und die folgenden lesen sich anders zurück als geschrieben; das Tag erneut beschreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="564"/>
        <source>The data is written, but the tag does not report the page protection.</source>
        <translation>Die Daten sind geschrieben, aber das Tag meldet den Seitenschutz nicht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="659"/>
        <source>The password does not fit; trying the next known one.</source>
        <translation>Das Passwort passt nicht; das nächste bekannte wird versucht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="675"/>
        <source>%1: left out, or the present value would stay for good.</source>
        <extracomment>%1 = step, e.g. &quot;Lock EAS&quot;</extracomment>
        <translation>%1: ausgelassen, sonst bliebe der jetzige Wert für immer.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="305"/>
        <source>Switch the RF field off</source>
        <translation>HF-Feld ausschalten</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="443"/>
        <source>The privacy and destroy passwords stay as they are; choose a password to change them.</source>
        <translation>Privacy- und Destroy-Passwort bleiben, wie sie sind; zum Ändern ein Passwort wählen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="701"/>
        <source>The privacy and destroy passwords could not be changed.</source>
        <translation>Privacy- und Destroy-Passwort konnten nicht geändert werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="707"/>
        <source>The password does not fit this tag.</source>
        <translation>Das Passwort passt nicht zu diesem Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="727"/>
        <source>%1 failed: %2</source>
        <extracomment>%1 = step, %2 = reason</extracomment>
        <translation>%1 fehlgeschlagen: %2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="51"/>
        <source>Preparing the tag stopped half way; run it again. %1</source>
        <translation>Vorbereiten des Tags auf halbem Weg abgebrochen; erneut ausführen. %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="243"/>
        <source>The tag holds other data (%1). It will be lost.</source>
        <extracomment>%1 = content</extracomment>
        <translation>Das Tag enthält andere Daten (%1). Sie gehen verloren.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="180"/>
        <source>Writing replaces all OpenPrintTag data on the tag. What the new data does not contain is lost.</source>
        <translation>Beim Schreiben werden alle OpenPrintTag-Daten auf dem Tag ersetzt. Was in den neuen Daten fehlt, geht verloren.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="201"/>
        <source>After writing, the material data can never be changed again. Only usage data such as the used weight stays writable. Continue?</source>
        <translation>Nach dem Schreiben lassen sich die Materialdaten nie wieder ändern. Nur Verbrauchsdaten wie das verbrauchte Gewicht bleiben änderbar. Fortfahren?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="456"/>
        <source>Checking the password</source>
        <translation>Passwort prüfen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="458"/>
        <source>Locking the tag</source>
        <translation>Tag sperren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="459"/>
        <source>Changing the protection</source>
        <translation>Schutz ändern</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="461"/>
        <source>Checking the data</source>
        <translation>Daten prüfen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="462"/>
        <source>Writing the data</source>
        <translation>Daten schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="685"/>
        <source>The tag refused (error %1).</source>
        <extracomment>%1 = error code of the tag, hex</extracomment>
        <translation>Das Tag hat abgelehnt (Fehler %1).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="738"/>
        <source>Preparing the tag failed; no data written. %1</source>
        <translation>Vorbereiten des Tags fehlgeschlagen; keine Daten geschrieben. %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="743"/>
        <source>Writing failed; the tag may be partly written, write it again. %1</source>
        <translation>Schreiben fehlgeschlagen; das Tag kann teilweise beschrieben sein, es erneut beschreiben. %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="751"/>
        <source>The data is written; the permanent lock stopped half way: %1</source>
        <translation>Die Daten sind geschrieben; das dauerhafte Sperren brach auf halbem Weg ab: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="56"/>
        <source>The data is written, the protection is not: %1 Write the tag again.</source>
        <translation>Die Daten sind geschrieben, der Schutz nicht: %1 Das Tag erneut beschreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="766"/>
        <source>Tag protected with password &quot;%1&quot; (saved).</source>
        <translation>Tag mit Passwort „%1“ geschützt (gespeichert).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="769"/>
        <source>Tag protected with password &quot;%1&quot;. It is not saved: write down its first 8 digits.</source>
        <translation>Tag mit Passwort „%1“ geschützt. Es ist nicht gespeichert: seine ersten 8 Ziffern notieren.</translation>
    </message>
</context>
<context>
    <name>OpenSpoolRead</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="37"/>
        <source>Identify tag</source>
        <translation>Tag erkennen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="39"/>
        <source>Checking the tag ... (place the tag on the reader)</source>
        <translation>Prüfe das Tag … (Tag auf den Reader legen)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="60"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="125"/>
        <source>Locked for good.</source>
        <translation>Dauerhaft gesperrt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="66"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="136"/>
        <source>The tag holds no OpenSpool data.</source>
        <translation>Das Tag enthält keine OpenSpool-Daten.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="79"/>
        <source>Read OpenSpool tag</source>
        <translation>OpenSpool-Tag lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="92"/>
        <source>OpenSpool needs a MIFARE Classic tag with 1K or 4K.</source>
        <translation>OpenSpool braucht ein MIFARE-Classic-Tag mit 1K oder 4K.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="93"/>
        <source>OpenSpool needs an NTAG21x or a MIFARE Classic 1K/4K tag.</source>
        <translation>OpenSpool braucht ein NTAG21x- oder MIFARE-Classic-1K/4K-Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="147"/>
        <source>OpenSpool data read.</source>
        <translation>OpenSpool-Daten gelesen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="56"/>
        <source>Unexpected answer from the reader (NTAG data).</source>
        <translation>Unerwartete Antwort vom Reader (NTAG-Daten).</translation>
    </message>
</context>
<context>
    <name>OpenSpoolTab</name>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="99"/>
        <location filename="../src/ui/tigertagtab.cpp" line="162"/>
        <source>Brand:</source>
        <translation>Hersteller:</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="102"/>
        <source>Color:</source>
        <translation>Farbe:</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="46"/>
        <location filename="../src/ui/tigertagtab.cpp" line="111"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="23"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="349"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="408"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="20"/>
        <source>not set</source>
        <translation>nicht gesetzt</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="100"/>
        <source>Filament type:</source>
        <translation>Filamenttyp:</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="81"/>
        <location filename="../src/ui/openspooltab.cpp" line="82"/>
        <source>Delete own color</source>
        <translation>Eigene Farbe löschen</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="61"/>
        <source>OpenSpool stores the filament data on an NTAG215/216 or MIFARE Classic 1K/4K tag.</source>
        <translation>OpenSpool speichert die Filamentdaten auf einem NTAG215/216 oder MIFARE-Classic-1K/4K-Tag.</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="67"/>
        <location filename="../src/ui/tigertagtab.cpp" line="118"/>
        <source>Filament data</source>
        <translation>Filamentdaten</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="74"/>
        <source>Tag readers choose the printer profile by it.</source>
        <translation>Danach wählen Tag-Leser das Druckerprofil.</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="88"/>
        <location filename="../src/ui/tigertagtab.cpp" line="134"/>
        <source>e.g. FF8800</source>
        <translation>z. B. FF8800</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="101"/>
        <location filename="../src/ui/tigertagtab.cpp" line="164"/>
        <source>Material:</source>
        <translation>Material:</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="103"/>
        <source>Color code:</source>
        <translation>Farbcode:</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="104"/>
        <location filename="../src/ui/tigertagtab.cpp" line="167"/>
        <source>Nozzle temperature:</source>
        <translation>Düsentemperatur:</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="105"/>
        <source>Weight in g (optional):</source>
        <translation>Gewicht in g (optional):</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="106"/>
        <source>Diameter in mm (optional):</source>
        <translation>Durchmesser in mm (optional):</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="107"/>
        <source>Note (optional):</source>
        <translation>Notiz (optional):</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="334"/>
        <location filename="../src/ui/tigertagtab.cpp" line="527"/>
        <source>Not loaded.</source>
        <translation>Nicht geladen.</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="338"/>
        <source>As of %1</source>
        <extracomment>%1 = date</extracomment>
        <translation>Stand %1</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="115"/>
        <location filename="../src/ui/tigertagtab.cpp" line="179"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="373"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="306"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="234"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdCloneMode.cpp" line="109"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdCloneMode.cpp" line="116"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="329"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="185"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="160"/>
        <source>Write tag</source>
        <translation>Tag beschreiben</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="117"/>
        <location filename="../src/ui/tigertagtab.cpp" line="181"/>
        <source>Read tag</source>
        <translation>Tag lesen</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="132"/>
        <source>Filament database</source>
        <translation>Filament-Datenbank</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="137"/>
        <source>Load SpoolmanDB from the web</source>
        <translation>SpoolmanDB aus dem Netz laden</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="177"/>
        <source>Loading the filament database from SpoolmanDB ...</source>
        <translation>Lade Filament-Datenbank von SpoolmanDB …</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="366"/>
        <source>A check changed the form; check it and write again.</source>
        <translation>Eine Prüfung hat das Formular geändert; bitte prüfen und erneut schreiben.</translation>
    </message>
    <message>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="94"/>
        <source>Saved password for this tag: &quot;%1&quot;.</source>
        <extracomment>%1 = name of the password</extracomment>
        <translation>Gespeichertes Passwort für dieses Tag: „%1“.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="283"/>
        <source>Too much data for %1.</source>
        <extracomment>%1 = list of tag types</extracomment>
        <translation>Zu viele Daten für %1.</translation>
    </message>
</context>
<context>
    <name>OpenSpoolWrite</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="188"/>
        <source>Choose or create a password first.</source>
        <translation>Erst ein Passwort auswählen oder anlegen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="288"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="725"/>
        <source>Lock tag permanently</source>
        <translation>Tag dauerhaft sperren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="276"/>
        <source>After writing, the tag is locked permanently and can never be changed again. Continue?</source>
        <translation>Nach dem Schreiben wird das Tag dauerhaft gesperrt und lässt sich nie wieder ändern. Fortfahren?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="320"/>
        <source>Cancelled.</source>
        <translation>Abgebrochen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="326"/>
        <source>Identify tag</source>
        <translation>Tag erkennen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="416"/>
        <source>Unexpected answer from the reader (NTAG data).</source>
        <translation>Unerwartete Antwort vom Reader (NTAG-Daten).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="487"/>
        <source>OpenSpool needs a MIFARE Classic tag with 1K or 4K.</source>
        <translation>OpenSpool braucht ein MIFARE-Classic-Tag mit 1K oder 4K.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="683"/>
        <source>The password does not fit this tag; nothing written.</source>
        <translation>Das Passwort passt nicht zu diesem Tag; nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="429"/>
        <source>Writing failed. The tag may be partly written; write it again.</source>
        <translation>Schreiben fehlgeschlagen. Das Tag ist eventuell nur teilweise beschrieben; erneut schreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="280"/>
        <source>This is a magic tag: its UID can still be changed after locking.</source>
        <translation>Das ist ein Magic-Tag: Seine UID lässt sich auch nach dem Sperren noch ändern.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="402"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSession.cpp" line="661"/>
        <source>The reader did not answer.</source>
        <translation>Der Reader hat nicht geantwortet.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="421"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="606"/>
        <source>OpenSpool data written.</source>
        <translation>OpenSpool-Daten geschrieben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="449"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="619"/>
        <source>Tag locked permanently.</source>
        <translation>Tag dauerhaft gesperrt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="786"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="450"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="604"/>
        <source>Password protection removed from the tag.</source>
        <translation>Passwortschutz vom Tag entfernt.</translation>
    </message>
    <message>
        <location filename="../src/core/openspoolwrite.cpp" line="64"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="473"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="696"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="729"/>
        <source>Remove tag password</source>
        <translation>Tag-Passwort entfernen</translation>
    </message>
    <message>
        <location filename="../src/core/openspoolwrite.cpp" line="64"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="474"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="709"/>
        <source>Write OpenSpool tag</source>
        <translation>OpenSpool-Tag schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="480"/>
        <source>Note: this tag has a 7-byte UID. OpenSpool&apos;s firmware reads such MIFARE Classic tags only if it is built with ESPHome 2026.10.0 or newer.</source>
        <translation>Hinweis: Dieses Tag hat eine 7-Byte-UID. Die OpenSpool-Firmware liest solche MIFARE-Classic-Tags nur, wenn sie mit ESPHome 2026.10.0 oder neuer gebaut ist.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="488"/>
        <source>OpenSpool needs an NTAG21x or a MIFARE Classic 1K/4K tag.</source>
        <translation>OpenSpool braucht ein NTAG21x- oder MIFARE-Classic-1K/4K-Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="620"/>
        <source>Data sectors locked permanently. The directory (MAD) is not locked: its key B is not known.</source>
        <translation>Datensektoren dauerhaft gesperrt. Das Verzeichnis (MAD) ist nicht gesperrt: Sein Schlüssel B ist nicht bekannt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="678"/>
        <source>The tag is password-protected. Choose its password and try again.</source>
        <translation>Das Tag ist passwortgeschützt. Sein Passwort auswählen und erneut versuchen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="562"/>
        <source>Protect tag with password</source>
        <translation>Tag mit Passwort schützen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="597"/>
        <source>Password removed. The directory of the tag could not be changed and keeps its key.</source>
        <translation>Passwort entfernt. Das Verzeichnis des Tags ließ sich nicht ändern und behält seinen Schlüssel.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="688"/>
        <source>It could not be saved which password the tag gets; nothing written.</source>
        <translation>Es ließ sich nicht speichern, welches Passwort das Tag bekommt; nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="743"/>
        <source>Tag protected with password &quot;%1&quot; (saved).</source>
        <translation>Tag mit Passwort „%1“ geschützt (gespeichert).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="746"/>
        <source>Tag protected with password &quot;%1&quot;. It is not saved: write down all 12 digits.</source>
        <translation>Tag mit Passwort „%1“ geschützt. Es ist nicht gespeichert: alle 12 Ziffern aufschreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="754"/>
        <source>The data is written, but the protection could not be changed: %1</source>
        <extracomment>%1 = reason</extracomment>
        <translation>Die Daten sind geschrieben, aber der Schutz konnte nicht geändert werden: %1</translation>
    </message>
</context>
<context>
    <name>OptLabel</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="658"/>
        <source>Brand</source>
        <translation>Marke</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="659"/>
        <source>Material name</source>
        <translation>Materialname</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="660"/>
        <source>Color code</source>
        <translation>Farbcode</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="661"/>
        <source>Material class</source>
        <translation>Materialklasse</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="662"/>
        <source>Material type</source>
        <translation>Materialtyp</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="663"/>
        <source>Material tags</source>
        <translation>Material-Tags</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="664"/>
        <source>Nozzle temperature (min)</source>
        <translation>Düsentemperatur (min.)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="665"/>
        <source>Nozzle temperature (max)</source>
        <translation>Düsentemperatur (max.)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="666"/>
        <source>Preheat temperature</source>
        <translation>Vorheiztemperatur</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="667"/>
        <source>Bed temperature (min)</source>
        <translation>Betttemperatur (min.)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="668"/>
        <source>Bed temperature (max)</source>
        <translation>Betttemperatur (max.)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="669"/>
        <source>Density</source>
        <translation>Dichte</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="670"/>
        <source>Diameter</source>
        <translation>Durchmesser</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="671"/>
        <source>Net weight (nominal)</source>
        <translation>Nettogewicht (Nennwert)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="672"/>
        <source>Net weight (actual)</source>
        <translation>Nettogewicht (tatsächlich)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="673"/>
        <source>Length (nominal)</source>
        <translation>Länge (Nennwert)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="674"/>
        <source>Length (actual)</source>
        <translation>Länge (tatsächlich)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="675"/>
        <source>Empty spool</source>
        <translation>Leere Spule</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="676"/>
        <source>GTIN</source>
        <translation>GTIN</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="677"/>
        <source>Manufactured</source>
        <translation>Hergestellt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="678"/>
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
        <location filename="../firmware/libraries/OmniSpoolDevice/src/port/OsdHttp.cpp" line="263"/>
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
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="41"/>
        <source>Reset tag</source>
        <translation>Tag zurücksetzen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdCloneMode.cpp" line="25"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="122"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="245"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="352"/>
        <source>Write</source>
        <translation>Schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="129"/>
        <source>The keys in dump %1 do not belong to its UID; a clone of it could not be checked.</source>
        <extracomment>%1 = UID</extracomment>
        <translation>Die Schlüssel in Dump %1 gehören nicht zu seiner UID; ein Klon davon ließe sich nicht prüfen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="372"/>
        <source>Tag is not empty</source>
        <translation>Tag ist nicht leer</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="397"/>
        <source>The clone replaces all data and the UID of tag %1.</source>
        <extracomment>%1 = UID</extracomment>
        <translation>Der Klon ersetzt alle Daten und die UID von Tag %1.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdCloneMode.cpp" line="54"/>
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
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdCloneMode.cpp" line="110"/>
        <source>I know that the tag keeps this UID for good.</source>
        <translation>Mir ist klar, dass das Tag diese UID für immer behält.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdCloneMode.cpp" line="113"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="163"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="308"/>
        <source>Write and lock</source>
        <translation>Schreiben und sperren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdCloneMode.cpp" line="114"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="164"/>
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
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="273"/>
        <source>This tag is not formatted yet. Writing formats it; this cannot be undone.</source>
        <translation>Dieses Tag ist noch nicht formatiert. Beim Schreiben wird es formatiert; das lässt sich nicht rückgängig machen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="305"/>
        <source>Format tag</source>
        <translation>Tag formatieren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="307"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="155"/>
        <source>I know that this cannot be undone.</source>
        <translation>Mir ist klar, dass sich das nicht rückgängig machen lässt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="231"/>
        <source>The password “%1” protects this tag. Write protection is set to none: writing removes the password, then anyone can change the tag.</source>
        <translation>Das Passwort „%1“ schützt dieses Tag. Als Schreibschutz ist „keiner“ gewählt: Beim Schreiben wird das Passwort entfernt, danach kann jeder das Tag ändern.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="233"/>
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
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="229"/>
        <source>A password protects this tag. Write protection is set to none: writing removes the password, then anyone can change the tag.</source>
        <translation>Ein Passwort schützt dieses Tag. Als Schreibschutz ist „keiner“ gewählt: Beim Schreiben wird das Passwort entfernt, danach kann jeder das Tag ändern.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="182"/>
        <source>Replace data</source>
        <translation>Daten ersetzen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="185"/>
        <source>Replace</source>
        <translation>Ersetzen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="788"/>
        <source>The data on the tag is now locked permanently.</source>
        <translation>Die Daten auf dem Tag sind jetzt dauerhaft gesperrt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="183"/>
        <source>In front of the OpenPrintTag data the tag holds other data; it stays.</source>
        <translation>Vor den OpenPrintTag-Daten stehen andere Daten auf dem Tag; sie bleiben erhalten.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="309"/>
        <source>I know that this data can never be changed again.</source>
        <translation>Mir ist klar, dass sich diese Daten nie wieder ändern lassen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="205"/>
        <source>In front of the OpenPrintTag data the tag holds other data; it stays and is locked too.</source>
        <translation>Vor den OpenPrintTag-Daten stehen andere Daten auf dem Tag; sie bleiben erhalten und werden mitgesperrt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdDumps.cpp" line="25"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSecrets.cpp" line="254"/>
        <source>No microSD card found. Insert a card formatted with FAT32.</source>
        <translation>Keine microSD-Karte gefunden. Eine mit FAT32 formatierte Karte einlegen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdDumps.cpp" line="27"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSecrets.cpp" line="256"/>
        <source>The microSD card cannot be read. This device needs FAT32; cards over 32 GB come with exFAT.</source>
        <translation>Die microSD-Karte ist nicht lesbar. Dieses Gerät braucht FAT32; Karten über 32 GB haben ab Werk exFAT.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="408"/>
        <source>Save</source>
        <translation>Speichern</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="456"/>
        <source>Sectors %1 could not be read; the dump was not saved.</source>
        <translation>Sektoren %1 nicht lesbar; der Dump wurde nicht gespeichert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="468"/>
        <source>Saved under &quot;Own scans&quot;.</source>
        <translation>Unter „Eigene Scans“ gespeichert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="470"/>
        <source>The microSD card is full; the dump was not saved.</source>
        <translation>Die microSD-Karte ist voll; der Dump wurde nicht gespeichert.</translation>
    </message>
</context>
<context>
    <name>OsdPasswords</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdPasswordFiles.cpp" line="35"/>
        <source>This file is for a computer; the device has too little memory for it. Export the passwords in OmniSpool again, for the display device.</source>
        <translation>Diese Datei ist für einen Computer; das Gerät hat dafür zu wenig Speicher. Die Passwörter in OmniSpool neu exportieren, für das Display-Gerät.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdPasswordFiles.cpp" line="68"/>
        <source>The folder %1 cannot be read.</source>
        <translation>Der Ordner %1 ist nicht lesbar.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdPasswordFiles.cpp" line="102"/>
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
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdPasswordFiles.cpp" line="209"/>
        <source>The export password is too short.</source>
        <translation>Das Export-Passwort ist zu kurz.</translation>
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
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdPasswords.cpp" line="423"/>
        <source>This microSD card has another key than the saved tag passwords. Insert the right card.</source>
        <translation>Diese microSD-Karte enthält einen anderen Schlüssel als den der gespeicherten Tag-Passwörter. Die richtige Karte einlegen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdPasswords.cpp" line="426"/>
        <source>This microSD card does not have the key of the saved tag passwords. Insert the right card, or copy your key file to %1.</source>
        <translation>Diese microSD-Karte enthält nicht den Schlüssel der gespeicherten Tag-Passwörter. Die richtige Karte einlegen oder die eigene Schlüsseldatei nach %1 kopieren.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdPasswords.cpp" line="429"/>
        <source>The saved tag passwords are damaged.</source>
        <translation>Die gespeicherten Tag-Passwörter sind beschädigt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdPasswords.cpp" line="431"/>
        <source>The tag passwords could not be saved in the device.</source>
        <translation>Die Tag-Passwörter konnten nicht im Gerät gespeichert werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdPasswords.cpp" line="433"/>
        <source>The device has no more room for tag passwords. Delete some you do not need.</source>
        <translation>Das Gerät hat keinen Platz mehr für Tag-Passwörter. Nicht mehr gebrauchte löschen.</translation>
    </message>
</context>
<context>
    <name>OsdSecrets</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSecrets.cpp" line="260"/>
        <source>This microSD card does not have the key of the saved password. Insert the right card or enter the password again.</source>
        <translation>Diese microSD-Karte enthält nicht den Schlüssel des gespeicherten Passworts. Die richtige Karte einlegen oder das Passwort neu eingeben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSecrets.cpp" line="263"/>
        <source>The key file %1 cannot be read. Restore it from your copy.</source>
        <translation>Die Schlüsseldatei %1 ist nicht lesbar. Bitte aus der Kopie wiederherstellen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSecrets.cpp" line="265"/>
        <source>The microSD card could not be read. Try again.</source>
        <translation>Die microSD-Karte konnte nicht gelesen werden. Erneut versuchen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSecrets.cpp" line="267"/>
        <source>Saved by a newer firmware.</source>
        <translation>Von einer neueren Firmware gespeichert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSecrets.cpp" line="269"/>
        <source>The saved password is damaged. Enter it again.</source>
        <translation>Das gespeicherte Passwort ist beschädigt. Bitte neu eingeben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSecrets.cpp" line="271"/>
        <source>The key could not be saved on the microSD card.</source>
        <translation>Der Schlüssel konnte nicht auf der microSD-Karte gespeichert werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSecrets.cpp" line="273"/>
        <source>No secure random numbers. Restart the device and try again.</source>
        <translation>Keine sicheren Zufallszahlen. Gerät neu starten und erneut versuchen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSecrets.cpp" line="276"/>
        <source>The password could not be saved in the device.</source>
        <translation>Das Passwort konnte nicht im Gerät gespeichert werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSecrets.cpp" line="278"/>
        <source>The memory of the device cannot be read. Restart the device.</source>
        <translation>Der Speicher des Geräts ist nicht lesbar. Gerät neu starten.</translation>
    </message>
</context>
<context>
    <name>OsdSession</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSession.cpp" line="305"/>
        <source>A password protects the tag, and it counts wrong ones. The saved password is only tried when writing or resetting.</source>
        <translation>Ein Passwort schützt das Tag, und es zählt falsche Passwörter. Das gespeicherte wird erst beim Schreiben oder Zurücksetzen versucht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSession.cpp" line="429"/>
        <source>The PC is using the reader. Try again when it is done.</source>
        <translation>Der PC benutzt den Reader. Erneut versuchen, wenn er fertig ist.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdCard.cpp" line="75"/>
        <source>Protected by Bambu Lab.</source>
        <translation>Von Bambu Lab geschützt.</translation>
    </message>
</context>
<context>
    <name>OsdSpoolman</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSpoolman.cpp" line="21"/>
        <source>The saved server needs the microSD card with its key. Insert the card and try again.</source>
        <translation>Der gespeicherte Server braucht die microSD-Karte mit seinem Schlüssel. Karte einstecken und erneut versuchen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSpoolman.cpp" line="312"/>
        <source>The certificate file %1 cannot be read. It may have up to 8 KB.</source>
        <translation>Die Zertifikatsdatei %1 lässt sich nicht lesen. Sie darf höchstens 8 KB haben.</translation>
    </message>
</context>
<context>
    <name>OsdTiger</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdTiger.cpp" line="144"/>
        <source>The microSD card is full.</source>
        <translation>Die microSD-Karte ist voll.</translation>
    </message>
</context>
<context>
    <name>OsdUi</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="22"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="752"/>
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
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="42"/>
        <source>Empty tag</source>
        <translation>Leeres Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="46"/>
        <source>Other NDEF data</source>
        <translation>Andere NDEF-Daten</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="50"/>
        <source>Partly erased tag</source>
        <translation>Teilweise gelöschtes Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="56"/>
        <source>Unknown content</source>
        <translation>Unbekannter Inhalt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="365"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="514"/>
        <source>Looking for the reader</source>
        <translation>Suche den Reader</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="368"/>
        <source>No reader</source>
        <translation>Kein Reader</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="474"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="778"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="959"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="962"/>
        <source>Reset tag</source>
        <translation>Tag zurücksetzen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="168"/>
        <source>no tag</source>
        <translation>kein Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="517"/>
        <source>No reader found</source>
        <translation>Kein Reader gefunden</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="371"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="522"/>
        <source>The PC is using the reader</source>
        <translation>Der PC benutzt den Reader</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="571"/>
        <source>fits</source>
        <translation>passt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="571"/>
        <source>does not fit</source>
        <translation>passt nicht</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="472"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="777"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="226"/>
        <source>Write OpenSpool</source>
        <translation>OpenSpool schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="374"/>
        <source>Reader ready</source>
        <translation>Reader bereit</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="474"/>
        <source>Reset</source>
        <translation>Zurücksetzen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="486"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="779"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="226"/>
        <source>Write OpenPrintTag</source>
        <translation>OpenPrintTag schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="488"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="780"/>
        <source>Write TigerTag</source>
        <translation>TigerTag schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="518"/>
        <source>Connect one or check its wiring.</source>
        <translation>Einen anschließen oder Verdrahtung prüfen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="525"/>
        <source>Place a tag on the reader</source>
        <translation>Tag auf den Reader legen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="528"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="918"/>
        <source>Reading the tag</source>
        <translation>Lese das Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="534"/>
        <source>The tag could not be read</source>
        <translation>Tag nicht lesbar</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="587"/>
        <source>All modes are turned off in the settings.</source>
        <translation>In den Einstellungen sind alle Modi ausgeschaltet.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="588"/>
        <source>This reader does not support the modes that are turned on.</source>
        <translation>Dieser Reader unterstützt die eingeschalteten Modi nicht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="670"/>
        <source>Tag</source>
        <translation>Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="678"/>
        <source>Warning</source>
        <translation>Warnung</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="682"/>
        <source>Reset not possible</source>
        <translation>Zurücksetzen nicht möglich</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="687"/>
        <source>Chip</source>
        <translation>Chip</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="690"/>
        <source>Content</source>
        <translation>Inhalt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="691"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="207"/>
        <source>Details</source>
        <translation>Einzelheiten</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="692"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="153"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="261"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="415"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="127"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="213"/>
        <source>Manufacturer</source>
        <translation>Hersteller</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="693"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="96"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="298"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="129"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="330"/>
        <source>Material</source>
        <translation>Material</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="696"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="140"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="335"/>
        <source>Color</source>
        <translation>Farbe</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="697"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="217"/>
        <source>Nozzle temperature</source>
        <translation>Düsentemperatur</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="698"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="172"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="608"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="141"/>
        <source>Diameter</source>
        <translation>Durchmesser</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="700"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="171"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="568"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="596"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="140"/>
        <source>Weight</source>
        <translation>Gewicht</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="702"/>
        <source>Save a copy</source>
        <translation>Kopie speichern</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="722"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="127"/>
        <source>Settings</source>
        <translation>Einstellungen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="726"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="125"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="91"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="156"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="223"/>
        <source>Wi-Fi</source>
        <translation>WLAN</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="733"/>
        <source>Saved server</source>
        <translation>Gespeicherter Server</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="739"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="89"/>
        <source>Tag passwords</source>
        <extracomment>tag passwords</extracomment>
        <translation>Tag-Passwörter</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="740"/>
        <source>saved</source>
        <translation>gespeichert</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="740"/>
        <source>none saved</source>
        <translation>keine</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="746"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="775"/>
        <source>Start screen</source>
        <translation>Startseite</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="748"/>
        <source>%1 of %2</source>
        <extracomment>modes on the start screen: 2 of 5</extracomment>
        <translation>%1 von %2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="751"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="798"/>
        <source>Display off after</source>
        <translation>Display aus nach</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="756"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSounds.cpp" line="46"/>
        <source>Tones</source>
        <translation>Töne</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="759"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="813"/>
        <source>Language</source>
        <translation>Sprache</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="914"/>
        <source>Place another tag</source>
        <translation>Anderes Tag auflegen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="915"/>
        <source>Place the tag</source>
        <translation>Tag auflegen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="916"/>
        <source>Writing</source>
        <translation>Schreibe</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="917"/>
        <source>Checking the tag</source>
        <translation>Prüfe das Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="930"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="982"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="293"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="421"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="93"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="102"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="107"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="246"/>
        <source>Cancel</source>
        <translation>Abbrechen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="940"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="448"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="271"/>
        <source>Done</source>
        <translation>Fertig</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="942"/>
        <source>Clone this tag</source>
        <translation>Dieses Tag klonen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="947"/>
        <source>Next tag</source>
        <translation>Nächstes Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="953"/>
        <source>Nothing written</source>
        <translation>Nichts geschrieben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="952"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="449"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="121"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="272"/>
        <source>Not done</source>
        <translation>Nicht erledigt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="490"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="781"/>
        <source>Write Bambu Lab</source>
        <translation>Bambu Lab schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="954"/>
        <source>Not saved</source>
        <translation>Nicht gespeichert</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="960"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="471"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="295"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="246"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="254"/>
        <source>Back</source>
        <translation>Zurück</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="964"/>
        <source>Other tag</source>
        <translation>Anderes Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="964"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="83"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="297"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="109"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="209"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="288"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="314"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="129"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="296"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="428"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="116"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="258"/>
        <source>Try again</source>
        <translation>Erneut versuchen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="982"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="140"/>
        <source>No</source>
        <translation>Nein</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="985"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="140"/>
        <source>Yes</source>
        <translation>Ja</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="114"/>
        <source>Choose filament</source>
        <translation>Filament wählen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="155"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="440"/>
        <source>Filament type</source>
        <translation>Filamenttyp</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="160"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="513"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="132"/>
        <source>Nozzle temp.</source>
        <extracomment>short: a range like 190–230 °C stands beside it</extracomment>
        <translation>Düsentemperatur</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="167"/>
        <source>“%1”</source>
        <extracomment>%1 = name of a password</extracomment>
        <translation>„%1“</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="685"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="168"/>
        <source>permanent</source>
        <translation>dauerhaft</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="169"/>
        <source>none</source>
        <translation>keiner</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="175"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="473"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="216"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="146"/>
        <source>Color code</source>
        <translation>Farbcode</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="178"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="499"/>
        <source>Color name</source>
        <translation>Farbname</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="206"/>
        <source>Without a filament type, the material is not on the tag.</source>
        <translation>Ohne Filamenttyp steht das Material nicht auf dem Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="217"/>
        <source>Not for the tag on the reader:</source>
        <translation>Nicht für das Tag auf dem Reader:</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="253"/>
        <source>Other manufacturer ...</source>
        <translation>Anderer Hersteller ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="256"/>
        <source>last used</source>
        <translation>zuletzt benutzt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="322"/>
        <source>Custom color (hex) ...</source>
        <translation>Eigene Farbe (Hex) ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="372"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="380"/>
        <source>Search</source>
        <translation>Suchen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="416"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="500"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="249"/>
        <source>Name</source>
        <translation>Name</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="519"/>
        <source>from</source>
        <translation>von</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="520"/>
        <source>to</source>
        <translation>bis</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="589"/>
        <source>Other weight ...</source>
        <translation>Anderes Gewicht ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="597"/>
        <source>Grams without the spool</source>
        <translation>Gramm ohne Spule</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="22"/>
        <source>Save this server?</source>
        <translation>Server speichern?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="24"/>
        <source>The key for it is saved on the microSD card: %1. Copy this file to a safe place; without it, saved passwords are lost.

Without the card, the server is not known after a restart. Anyone who has the device and the card can read the password.</source>
        <extracomment>%1 = file on the microSD card</extracomment>
        <translation>Der Schlüssel dafür kommt auf die microSD-Karte: %1. Diese Datei an einen sicheren Ort kopieren; ohne sie sind gespeicherte Passwörter verloren.

Ohne die Karte ist der Server nach einem Neustart unbekannt. Wer Gerät und Karte hat, kann das Passwort lesen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="33"/>
        <source>spool %1</source>
        <translation>Spule %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="115"/>
        <source>Loading spools ...</source>
        <translation>Lade Spulen ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="148"/>
        <source>Archived spools, too</source>
        <translation>Auch archivierte Spulen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="156"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="208"/>
        <source>archived</source>
        <translation>archiviert</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="172"/>
        <source>filament %1</source>
        <translation>Filament %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="174"/>
        <source>not linked</source>
        <translation>nicht verknüpft</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="175"/>
        <source>is being checked ...</source>
        <translation>wird geprüft ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="176"/>
        <source>not checked</source>
        <translation>nicht geprüft</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="204"/>
        <source>Tag on the reader</source>
        <translation>Tag auf dem Reader</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="205"/>
        <source>linked to this spool</source>
        <translation>mit dieser Spule verknüpft</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="212"/>
        <source>Remaining</source>
        <translation>Rest</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="230"/>
        <source>Place a tag to link it.</source>
        <translation>Zum Verknüpfen ein Tag auflegen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="232"/>
        <source>Unlink tag</source>
        <translation>Tag lösen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="237"/>
        <source>Link tag</source>
        <translation>Tag verknüpfen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="273"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="22"/>
        <source>Connecting ...</source>
        <translation>Verbinden ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="274"/>
        <source>Saving in Spoolman ...</source>
        <translation>Speichere in Spoolman ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="279"/>
        <source>The server is not saved; it is needed again after the next start.</source>
        <translation>Der Server ist nicht gespeichert und muss nach dem nächsten Start neu eingegeben werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="353"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="393"/>
        <source>Address</source>
        <translation>Adresse</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="357"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="407"/>
        <source>User name</source>
        <translation>Benutzername</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="369"/>
        <source>No usable microSD card: the server is kept only until the next start.</source>
        <translation>Keine nutzbare microSD-Karte: Der Server bleibt nur bis zum nächsten Start erhalten.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="372"/>
        <source>Forget server</source>
        <translation>Server vergessen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="379"/>
        <source>Connect</source>
        <translation>Verbinden</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="396"/>
        <source>With http:// or https:// and port, e.g. http://spoolman.local:7912</source>
        <extracomment>keep the example address</extracomment>
        <translation>Mit http:// oder https:// und Port, z. B. http://spoolman.local:7912</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="409"/>
        <source>Only if a proxy in front of Spoolman asks for a login.</source>
        <translation>Nur nötig, wenn ein Proxy vor Spoolman eine Anmeldung verlangt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="24"/>
        <source>Connected</source>
        <translation>Verbunden</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="120"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="26"/>
        <source>No connection</source>
        <translation>Keine Verbindung</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="495"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="733"/>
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
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="106"/>
        <source>open</source>
        <translation>offen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="109"/>
        <source>Hidden network ...</source>
        <translation>Verstecktes Netz ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="134"/>
        <source>Searching for networks ...</source>
        <translation>Netze werden gesucht ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="135"/>
        <source>The search failed.</source>
        <translation>Die Suche ist fehlgeschlagen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="157"/>
        <source>Network name</source>
        <translation>Netzname</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="184"/>
        <source>Hidden network</source>
        <translation>Verstecktes Netz</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="685"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="692"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="206"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="360"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="422"/>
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
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="136"/>
        <source>Only 2.4 GHz networks</source>
        <translation>Nur 2,4-GHz-Netze</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="187"/>
        <source>No usable microSD card: the password is kept only until the next start.</source>
        <translation>Keine nutzbare microSD-Karte: Das Passwort bleibt nur bis zum nächsten Start.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="188"/>
        <source>8 to 63 characters, empty for an open network</source>
        <translation>8 bis 63 Zeichen, leer bei offenem Netz</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="189"/>
        <source>8 to 63 characters</source>
        <translation>8 bis 63 Zeichen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="230"/>
        <source>Name in the app: %1</source>
        <translation>Name in der App: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="238"/>
        <source>Forget network</source>
        <translation>Netz vergessen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="417"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="307"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="252"/>
        <source>Save</source>
        <translation>Speichern</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="256"/>
        <source>Enter password</source>
        <translation>Passwort eingeben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="52"/>
        <source>The dump collection is missing on the microSD card. Copy the folder data/bambu_dumps of OmniSpool into the folder OmniSpool of the card.</source>
        <translation>Die Dump-Sammlung fehlt auf der microSD-Karte. Den Ordner data/bambu_dumps von OmniSpool in den Ordner OmniSpool der Karte kopieren.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="55"/>
        <source>The file index.json of the dump collection cannot be read. Copy the folder data/bambu_dumps of OmniSpool again.</source>
        <translation>Die Datei index.json der Dump-Sammlung ist nicht lesbar. Den Ordner data/bambu_dumps von OmniSpool neu kopieren.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="78"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="282"/>
        <source>Reading the card ...</source>
        <translation>Karte wird gelesen ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="79"/>
        <source>No collection</source>
        <translation>Keine Sammlung</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="82"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="90"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="190"/>
        <source>Own scans</source>
        <translation>Eigene Scans</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="115"/>
        <source>Type</source>
        <translation>Sorte</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="157"/>
        <source>Place an original tag on the reader, tap it on the start screen and save a copy.</source>
        <translation>Ein originales Tag auflegen, auf der Startseite antippen und eine Kopie speichern.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="159"/>
        <source>The own scans on the microSD card cannot be read.</source>
        <translation>Die eigenen Scans auf der microSD-Karte sind nicht lesbar.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="207"/>
        <source>not readable</source>
        <translation>nicht lesbar</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="231"/>
        <source>Dump %1 is missing on the microSD card.</source>
        <translation>Dump %1 fehlt auf der microSD-Karte.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="233"/>
        <source>Dump %1 on the microSD card cannot be read.</source>
        <translation>Dump %1 auf der microSD-Karte ist nicht lesbar.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="294"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="283"/>
        <source>Not possible</source>
        <translation>Nicht möglich</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="324"/>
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
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="91"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="301"/>
        <source>Import</source>
        <translation>Importieren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="194"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="97"/>
        <source>None saved</source>
        <translation>Keine gespeichert</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="194"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="97"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="197"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="308"/>
        <source>Not available</source>
        <translation>Nicht verfügbar</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="101"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="311"/>
        <source>Export the passwords in OmniSpool for the display device and copy the file to %1 on the microSD card.</source>
        <extracomment>%1 = folder on the microSD card</extracomment>
        <translation>Die Passwörter in OmniSpool für das Display-Gerät exportieren und die Datei nach %1 auf die microSD-Karte kopieren.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="105"/>
        <source>Delete all</source>
        <translation>Alle löschen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="72"/>
        <source>Tags: %1</source>
        <translation>Tags: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="73"/>
        <source>Tags: %1 · not exported yet</source>
        <translation>Tags: %1 · noch nicht exportiert</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="128"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="355"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="377"/>
        <source>Export</source>
        <translation>Exportieren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="138"/>
        <source>Tags</source>
        <extracomment>tags that have this password</extracomment>
        <translation>Tags</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="141"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="149"/>
        <source>Delete</source>
        <translation>Löschen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="151"/>
        <source>Delete all?</source>
        <translation>Alle löschen?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="152"/>
        <source>Deletes all tag passwords saved in this device. Tags with one of them stay protected: nobody can write or reset them without the password.</source>
        <translation>Löscht alle Tag-Passwörter in diesem Gerät. Tags mit einem davon bleiben geschützt: Ohne das Passwort kann sie niemand beschreiben oder zurücksetzen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="156"/>
        <source>I do not have the right card or key file any more.</source>
        <translation>Ich habe die richtige Karte oder Schlüsseldatei nicht mehr.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="159"/>
        <source>Delete password?</source>
        <translation>Passwort löschen?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="160"/>
        <source>“%1”, known tags: %2. Tags with this password stay protected: nobody can write or reset them without it.</source>
        <translation>„%1“, bekannte Tags: %2. Tags mit diesem Passwort bleiben geschützt: Ohne das Passwort kann sie niemand beschreiben oder zurücksetzen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="139"/>
        <source>Exported</source>
        <translation>Exportiert</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="163"/>
        <source>This password has not been exported yet.</source>
        <translation>Dieses Passwort wurde noch nicht exportiert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="164"/>
        <source>I have this password elsewhere or do not need it.</source>
        <translation>Ich habe das Passwort anderswo oder brauche es nicht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="214"/>
        <source>New random password ...</source>
        <translation>Neues Zufallspasswort ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="228"/>
        <source>Password %1</source>
        <extracomment>default name, %1 = number</extracomment>
        <translation>Passwort %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="248"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="286"/>
        <source>New password</source>
        <translation>Neues Passwort</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="251"/>
        <source>This name is taken.</source>
        <translation>Dieser Name ist vergeben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="308"/>
        <source>No export file</source>
        <translation>Keine Exportdatei</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="320"/>
        <source>Export file</source>
        <translation>Exportdatei</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="344"/>
        <source>Export password of this file</source>
        <translation>Export-Passwort dieser Datei</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="357"/>
        <source>Export password, at least 12 characters. Without it, nobody can open the file.</source>
        <translation>Export-Passwort, mindestens 12 Zeichen. Ohne es kann niemand die Datei öffnen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="359"/>
        <source>Suggest one to write down</source>
        <translation>Vorschlag zum Aufschreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="382"/>
        <source>Not the same export password. Correct it or go back.</source>
        <translation>Nicht dasselbe Export-Passwort. Berichtigen oder zurückgehen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="383"/>
        <source>Enter the export password again</source>
        <translation>Export-Passwort noch einmal eingeben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="44"/>
        <source>Saved Wi-Fi and Spoolman data still need the card used so far.</source>
        <translation>Gespeicherte WLAN- und Spoolman-Daten brauchen weiter die bisherige Karte.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="252"/>
        <source>The device does not show the password. Export it later, so that there is a copy.</source>
        <translation>Das Gerät zeigt das Passwort nicht an. Später exportieren, damit es eine Kopie gibt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="409"/>
        <source>Passwords from the PC</source>
        <translation>Passwörter vom PC</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="410"/>
        <source>Save this tag password on the device?</source>
        <translation>Dieses Tag-Passwort auf dem Gerät speichern?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="411"/>
        <source>Save these %1 tag passwords on the device?</source>
        <translation>Diese %1 Tag-Passwörter auf dem Gerät speichern?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="412"/>
        <source>Only accept this if you have just started it in OmniSpool on the PC.</source>
        <translation>Nur annehmen, wenn du das gerade selbst in OmniSpool am PC gestartet hast.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="450"/>
        <source>Encrypting ...</source>
        <translation>Wird verschlüsselt ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="451"/>
        <source>Decrypting ...</source>
        <translation>Wird entschlüsselt ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="455"/>
        <source>File on the microSD card: %1. Copy it to a safe place.</source>
        <extracomment>%1 = path of a file</extracomment>
        <translation>Datei auf der microSD-Karte: %1. An einen sicheren Ort kopieren.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="464"/>
        <source>Delete the file</source>
        <translation>Datei löschen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="465"/>
        <source>The file is deleted.</source>
        <translation>Die Datei ist gelöscht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="466"/>
        <source>The file could not be deleted.</source>
        <translation>Die Datei konnte nicht gelöscht werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="472"/>
        <source>Enter again</source>
        <translation>Neu eingeben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="378"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="28"/>
        <source>%1 of %2 MB</source>
        <translation>%1 von %2 MB</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="57"/>
        <source>Installed</source>
        <translation>Installiert</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="75"/>
        <source>version not told</source>
        <translation>ohne Versionsangabe</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="84"/>
        <source>Checking the new version. Leave the device switched on.</source>
        <translation>Die neue Version wird geprüft. Das Gerät eingeschaltet lassen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="427"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="86"/>
        <source>The update worked.</source>
        <translation>Das Update hat geklappt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="88"/>
        <source>The new firmware did not finish its first start. The device went back to %1.</source>
        <translation>Die neue Firmware hat ihren ersten Start nicht geschafft. Das Gerät ist zu %1 zurückgekehrt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="90"/>
        <source>Look for an update</source>
        <translation>Nach Update suchen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="74"/>
        <source>Latest release</source>
        <translation>Neuestes Release</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="30"/>
        <source>Own values ...</source>
        <translation>Eigene Werte ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="45"/>
        <source>incomplete</source>
        <translation>unvollständig</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="83"/>
        <source>TigerTag does not know this manufacturer. Tag readers show &quot;Generic&quot;.</source>
        <translation>TigerTag kennt diesen Hersteller nicht. Lesegeräte zeigen „Generic“.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="130"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="353"/>
        <source>Finish</source>
        <translation>Oberfläche</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="150"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="392"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="410"/>
        <source>Products</source>
        <translation>Produkte</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="151"/>
        <source>not loaded</source>
        <translation>nicht geladen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="276"/>
        <source>Product</source>
        <translation>Produkt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="286"/>
        <source>The products on the microSD card cannot be read.</source>
        <translation>Die Produkte auf der microSD-Karte lassen sich nicht lesen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="381"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="92"/>
        <source>Looking for an update ...</source>
        <translation>Nach einem Update wird gesucht …</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="409"/>
        <source>As of</source>
        <translation>Stand</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="412"/>
        <source>Load the TigerTag products over Wi-Fi onto the microSD card, or copy the folder data/tigertag of OmniSpool into the folder OmniSpool of the card.</source>
        <translation>Lade die TigerTag-Produkte über WLAN auf die microSD-Karte oder kopiere den Ordner data/tigertag von OmniSpool in den Ordner OmniSpool der Karte.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="427"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="97"/>
        <source>No update needed.</source>
        <translation>Kein Update nötig.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="429"/>
        <source>Update</source>
        <translation>Aktualisieren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiTiger.cpp" line="430"/>
        <source>Load</source>
        <translation>Laden</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="98"/>
        <source>Look again</source>
        <translation>Erneut suchen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="103"/>
        <source>Install</source>
        <translation>Installieren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="71"/>
        <source>Leave the device switched on.</source>
        <translation>Das Gerät eingeschaltet lassen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="101"/>
        <source>Settings and saved passwords stay.</source>
        <translation>Einstellungen und gespeicherte Passwörter bleiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="109"/>
        <source>New firmware from the PC</source>
        <translation>Neue Firmware vom PC</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="113"/>
        <source>Installed. The device restarts ...</source>
        <translation>Installiert. Das Gerät startet neu …</translation>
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
        <source>In progress</source>
        <extracomment>sound while reading or writing</extracomment>
        <translation>Vorgang läuft</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSounds.cpp" line="48"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSounds.cpp" line="88"/>
        <source>Volume</source>
        <translation>Lautstärke</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="327"/>
        <source>Needs a magic tag: Gen 4, FUID, UFUID or Gen 2 (CUID).</source>
        <translation>Braucht ein Magic-Tag: Gen 4, FUID, UFUID oder Gen 2 (CUID).</translation>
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
        <source>Writing the update failed. The firmware did not change.</source>
        <translation>Schreiben des Updates fehlgeschlagen. Die Firmware ist unverändert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="70"/>
        <source>The download is damaged. The firmware did not change.</source>
        <translation>Der Download ist beschädigt. Die Firmware ist unverändert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="72"/>
        <source>The update is not usable. The firmware did not change.</source>
        <translation>Das Update ist nicht brauchbar. Die Firmware ist unverändert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/port/OsdOta.cpp" line="124"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdTiger.cpp" line="175"/>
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
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdUpdate.cpp" line="35"/>
        <source>The PC is using the reader. Try again when it is done.</source>
        <translation>Der PC benutzt den Reader. Erneut versuchen, wenn er fertig ist.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdUpdate.cpp" line="56"/>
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
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdWifi.cpp" line="376"/>
        <source>The saved password needs the microSD card with its key. Insert the card and try again.</source>
        <translation>Für das gespeicherte Passwort wird die microSD-Karte mit seinem Schlüssel gebraucht. Karte einlegen und erneut versuchen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdWifi.cpp" line="384"/>
        <source>The password is not saved; it is needed again after the next start.</source>
        <translation>Das Passwort ist nicht gespeichert; nach dem nächsten Start wird es erneut gebraucht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdWifi.cpp" line="386"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="281"/>
        <source>Not saved: the key file %1 is from a newer firmware.</source>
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
        <location filename="../src/ui/passworddialogs.cpp" line="103"/>
        <source>Export NTAG passwords</source>
        <translation>NTAG-Passwörter exportieren</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="104"/>
        <source>Import NTAG passwords</source>
        <translation>NTAG-Passwörter importieren</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="110"/>
        <source>Export password:</source>
        <translation>Export-Passwort:</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="115"/>
        <source>Repeat:</source>
        <translation>Wiederholen:</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="117"/>
        <source>For the display device (LCDWIKI ES3C40P)</source>
        <translation>Für das Display-Gerät (LCDWIKI ES3C40P)</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="154"/>
        <source>The passwords do not match.</source>
        <translation>Die Passwörter stimmen nicht überein.</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="160"/>
        <source>Copy the file to the folder %1 of the microSD card. It is easier to crack than a normal export: choose a long password and delete the file after the import.</source>
        <extracomment>%1 = folder on the microSD card</extracomment>
        <translation>Die Datei in den Ordner %1 der microSD-Karte kopieren. Sie ist leichter zu knacken als ein normaler Export: ein langes Passwort wählen und die Datei nach dem Import löschen.</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="163"/>
        <source>Without this password the export file cannot be opened.</source>
        <translation>Ohne dieses Passwort lässt sich die Exportdatei nicht öffnen.</translation>
    </message>
</context>
<context>
    <name>PasswordStore</name>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="116"/>
        <source>Invalid password entry.</source>
        <translation>Ungültiger Passworteintrag.</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="120"/>
        <source>A password named &quot;%1&quot; already exists.</source>
        <translation>Ein Passwort namens „%1“ gibt es schon.</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="131"/>
        <location filename="../src/core/passwordstore.cpp" line="151"/>
        <source>Saving in the password store failed: %1</source>
        <translation>Speichern im Passwortspeicher fehlgeschlagen: %1</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="136"/>
        <source>The system password store already holds another password named &quot;%1&quot; for OmniSpool. Choose another name; it stays unchanged.</source>
        <translation>Im Passwortspeicher des Systems gibt es für OmniSpool schon ein anderes Passwort namens „%1“. Bitte einen anderen Namen wählen; es bleibt unverändert.</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="162"/>
        <source>No saved password named &quot;%1&quot;.</source>
        <translation>Kein gespeichertes Passwort namens „%1“.</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="168"/>
        <location filename="../src/core/passwordstore.cpp" line="439"/>
        <source>Reading &quot;%1&quot; from the password store failed: %2</source>
        <translation>Lesen von „%1“ aus dem Passwortspeicher fehlgeschlagen: %2</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="169"/>
        <source>invalid entry</source>
        <translation>ungültiger Eintrag</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="182"/>
        <source>Deleting from the password store failed: %1</source>
        <translation>Löschen aus dem Passwortspeicher fehlgeschlagen: %1</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="270"/>
        <source>This build has no encryption support (libsodium).</source>
        <translation>Dieser Build hat keine Verschlüsselung (libsodium).</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="307"/>
        <source>The display device cannot store the name &quot;%1&quot;: longer than %2 bytes or with control characters.</source>
        <translation>Das Display-Gerät kann den Namen „%1“ nicht speichern: länger als %2 Bytes oder mit Steuerzeichen.</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="296"/>
        <source>Writing %1 failed: %2</source>
        <translation>Schreiben von %1 fehlgeschlagen: %2</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="396"/>
        <source>Reading %1 failed: %2</source>
        <translation>Lesen von %1 fehlgeschlagen: %2</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="410"/>
        <source>The file is not an OmniSpool password export.</source>
        <translation>Die Datei ist kein OmniSpool-Passwort-Export.</translation>
    </message>
    <message>
        <location filename="../src/core/passwordstore.cpp" line="413"/>
        <source>The password export contains an invalid entry.</source>
        <translation>Der Passwort-Export enthält einen ungültigen Eintrag.</translation>
    </message>
</context>
<context>
    <name>PasswordTransfer</name>
    <message>
        <location filename="../src/core/passwordtransfer.cpp" line="39"/>
        <source>The connected reader cannot save passwords. This needs a display device (LCDWIKI ES3C40P) with current firmware, connected over USB.</source>
        <translation>Der verbundene Reader kann keine Passwörter speichern. Dafür ist ein Gerät mit Display (LCDWIKI ES3C40P) mit aktueller Firmware nötig, verbunden über USB.</translation>
    </message>
    <message>
        <location filename="../src/core/passwordtransfer.cpp" line="50"/>
        <source>No password selected.</source>
        <translation>Kein Passwort ausgewählt.</translation>
    </message>
    <message>
        <location filename="../src/core/passwordtransfer.cpp" line="52"/>
        <source>Connect to the reader first.</source>
        <translation>Erst mit dem Reader verbinden.</translation>
    </message>
    <message>
        <location filename="../src/core/passwordtransfer.cpp" line="58"/>
        <source>Another action is still running (%1).</source>
        <translation>Es läuft noch eine andere Aktion (%1).</translation>
    </message>
    <message>
        <location filename="../src/core/passwordtransfer.cpp" line="69"/>
        <location filename="../src/core/passwordtransfer.cpp" line="121"/>
        <source>Send passwords</source>
        <translation>Passwörter senden</translation>
    </message>
    <message>
        <location filename="../src/core/passwordtransfer.cpp" line="100"/>
        <source>Too many passwords and tags for one transfer (%1 of %2). Select fewer passwords.</source>
        <translation>Zu viele Passwörter und Tags für eine Übertragung (%1 von %2). Weniger Passwörter auswählen.</translation>
    </message>
    <message>
        <location filename="../src/core/passwordtransfer.cpp" line="120"/>
        <source>Confirm on the screen of the device</source>
        <translation>Am Bildschirm des Geräts bestätigen</translation>
    </message>
    <message>
        <location filename="../src/core/passwordtransfer.cpp" line="122"/>
        <source>The reader did not take the command.</source>
        <translation>Der Reader hat den Befehl nicht angenommen.</translation>
    </message>
    <message>
        <location filename="../src/core/passwordtransfer.cpp" line="28"/>
        <location filename="../src/core/passwordtransfer.cpp" line="130"/>
        <source>The reader did not answer.</source>
        <translation>Der Reader hat nicht geantwortet.</translation>
    </message>
</context>
<context>
    <name>Planned</name>
    <message>
        <location filename="../src/ui/uihelpers.cpp" line="24"/>
        <source>%1 (planned)</source>
        <extracomment>Suffix for features that are not implemented yet</extracomment>
        <translation>%1 (geplant)</translation>
    </message>
</context>
<context>
    <name>ProcessStatus</name>
    <message>
        <location filename="../src/ui/processstatus.cpp" line="175"/>
        <source>Ready</source>
        <translation>Bereit</translation>
    </message>
</context>
<context>
    <name>ReaderConnection</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="39"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSplitter.cpp" line="238"/>
        <source>No tag on the reader.</source>
        <translation>Kein Tag auf dem Reader.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="43"/>
        <source>The tag was lost during the command.</source>
        <translation>Das Tag ging während des Befehls verloren.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="45"/>
        <source>Authentication failed.</source>
        <translation>Authentifizierung fehlgeschlagen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="47"/>
        <source>Reading failed.</source>
        <translation>Lesen fehlgeschlagen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="49"/>
        <source>Writing failed.</source>
        <translation>Schreiben fehlgeschlagen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="51"/>
        <source>Reading back after writing failed.</source>
        <translation>Zurücklesen nach dem Schreiben fehlgeschlagen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="53"/>
        <source>Another tag is on the reader.</source>
        <translation>Auf dem Reader liegt ein anderes Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="55"/>
        <source>The reader is in use on its own screen or by another program.</source>
        <translation>Der Reader wird gerade an seinem eigenen Display oder von einem anderen Programm benutzt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="57"/>
        <source>Not confirmed on the screen of the device; nothing was saved.</source>
        <translation>Am Bildschirm des Geräts nicht bestätigt; nichts wurde gespeichert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="62"/>
        <source>The device could not save it: %1</source>
        <translation>Das Gerät konnte es nicht speichern: %1</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="195"/>
        <source>The reader has not identified itself yet; try again in a moment (is the firmware flashed?).</source>
        <translation>Der Reader hat sich noch nicht gemeldet; bitte gleich noch einmal versuchen (ist die Firmware geflasht?).</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="205"/>
        <source>The reader runs firmware %1; OmniSpool needs version %2 or newer. Please flash the current firmware first.</source>
        <translation>Auf dem Reader läuft Firmware %1; OmniSpool braucht Version %2 oder neuer. Bitte zuerst die aktuelle Firmware flashen.</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="47"/>
        <location filename="../src/core/readerconnection.cpp" line="302"/>
        <location filename="../src/core/readerconnection.cpp" line="544"/>
        <location filename="../src/core/readerconnection.cpp" line="554"/>
        <source>Reader check</source>
        <translation>Reader-Prüfung</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="311"/>
        <location filename="../src/core/readerconnection.cpp" line="382"/>
        <source>Connect to the reader first.</source>
        <translation>Erst mit dem Reader verbinden.</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="315"/>
        <location filename="../src/core/readerconnection.cpp" line="387"/>
        <source>Another action is still running (%1).</source>
        <translation>Es läuft noch eine andere Aktion (%1).</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="505"/>
        <source>The board does not start: it cannot read firmware from its flash memory. Is a wire on a pin of the flash chip (ESP32: CMD, CLK, SD0 to SD3 or D0 to D3)? Unplug USB and move it. Otherwise flash the firmware again.</source>
        <translation>Das Board startet nicht: Es kann keine Firmware aus seinem Flash-Speicher lesen. Steckt eine Leitung auf einem Pin des Flash-Chips (ESP32: CMD, CLK, SD0 bis SD3 oder D0 bis D3)? USB abziehen und die Leitung umstecken. Sonst die Firmware neu flashen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSplitter.cpp" line="85"/>
        <source>The command is too long for this reader (%1 of %2 characters).</source>
        <translation>Der Befehl ist für diesen Reader zu lang (%1 von %2 Zeichen).</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="424"/>
        <source>The reader sent a line longer than 1 MiB; it was discarded.</source>
        <translation>Der Reader hat eine Zeile mit mehr als 1 MiB gesendet; sie wurde verworfen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSplitter.cpp" line="198"/>
        <source>Tag %1 is on the reader instead of tag %2.</source>
        <extracomment>%1 = UID on the reader, %2 = expected UID</extracomment>
        <translation>Auf dem Reader liegt Tag %1 statt Tag %2.</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="145"/>
        <source>Reader error: %1</source>
        <translation>Fehler vom Reader: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSplitter.cpp" line="254"/>
        <source>%1 NFC-V tags are on the reader; using %2.</source>
        <extracomment>%1 = number of tags, %2 = UID</extracomment>
        <translation>%1 NFC-V-Tags liegen auf dem Reader; %2 wird benutzt.</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="650"/>
        <source>Timeout: %1 (is the reader responding, is the firmware flashed?)</source>
        <translation>Zeitüberschreitung: %1 (antwortet der Reader, ist die Firmware geflasht?)</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="663"/>
        <source>The reader restarted; stopped: %1</source>
        <extracomment>%1 = action, e.g. Write OpenSpool tag</extracomment>
        <translation>Der Reader ist neu gestartet; abgebrochen: %1</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="73"/>
        <location filename="../src/core/readerconnection.cpp" line="671"/>
        <source>Reader disconnected: %1</source>
        <translation>Reader getrennt: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="41"/>
        <source>Several tags on the reader. Leave only one.</source>
        <translation>Mehrere Tags auf dem Reader. Bitte nur eines auflegen.</translation>
    </message>
</context>
<context>
    <name>ReaderPanel</name>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="155"/>
        <source>Reader</source>
        <translation>Reader</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="159"/>
        <source>e.g. Uno, Pico, D1 mini</source>
        <translation>z. B. Uno, Pico, D1 mini</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="169"/>
        <source>Refresh</source>
        <translation>Aktualisieren</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="180"/>
        <source>Search:</source>
        <translation>Suche:</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="181"/>
        <source>Manufacturer:</source>
        <translation>Hersteller:</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="182"/>
        <source>Microcontroller:</source>
        <translation>Mikrocontroller:</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="183"/>
        <source>Connection:</source>
        <translation>Verbindung:</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="184"/>
        <location filename="../src/ui/readerpanel.cpp" line="840"/>
        <source>Port:</source>
        <translation>Port:</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="194"/>
        <source>RFID reader:</source>
        <translation>RFID-Reader:</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="197"/>
        <source>Reader wiring</source>
        <translation>Verdrahtung des Readers</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="209"/>
        <source>Bus:</source>
        <translation>Bus:</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="210"/>
        <source>I²C address:</source>
        <translation>I²C-Adresse:</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="222"/>
        <location filename="../src/ui/readerpanel.cpp" line="981"/>
        <source>Flash firmware</source>
        <translation>Firmware flashen</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="226"/>
        <source>Cancel flashing</source>
        <translation>Flashen abbrechen</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="228"/>
        <location filename="../src/ui/readerpanel.cpp" line="925"/>
        <source>Connect</source>
        <translation>Verbinden</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="230"/>
        <location filename="../src/ui/readerpanel.cpp" line="819"/>
        <location filename="../src/ui/readerpanel.cpp" line="903"/>
        <source>Not connected</source>
        <translation>Nicht verbunden</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="240"/>
        <source>Update firmware</source>
        <translation>Firmware aktualisieren</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="249"/>
        <source>Wi-Fi...</source>
        <translation>WLAN...</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="251"/>
        <source>Network of the reader, its access password and new firmware from the web.</source>
        <translation>Netz des Readers, sein Zugriffspasswort und neue Firmware aus dem Internet.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="384"/>
        <source>Flashing: %1 %</source>
        <translation>Flashen: %1 %</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="454"/>
        <source>Planned: %1</source>
        <extracomment>%1 = list of microcontrollers</extracomment>
        <translation>Geplant: %1</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="511"/>
        <location filename="../src/ui/readerpanel.cpp" line="526"/>
        <source>%1 (experimental)</source>
        <translation>%1 (experimentell)</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="515"/>
        <source>Experimental: the firmware is not tested on hardware yet.</source>
        <translation>Experimentell: Die Firmware ist auf Hardware noch nicht getestet.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="578"/>
        <source>Wi-Fi</source>
        <translation>WLAN</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="580"/>
        <source>Bluetooth</source>
        <translation>Bluetooth</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="621"/>
        <source>not used</source>
        <translation>nicht belegt</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="663"/>
        <source>%1 and %2 use the same pin.</source>
        <translation>%1 und %2 nutzen denselben Pin.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="669"/>
        <source>%1 is a boot pin and must be LOW at power-up.</source>
        <translation>%1 ist ein Boot-Pin und muss beim Einschalten LOW sein.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="672"/>
        <source>%1 is a boot pin and must be HIGH at power-up.</source>
        <translation>%1 ist ein Boot-Pin und muss beim Einschalten HIGH sein.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="684"/>
        <source>SDA and SCL must belong to the same I²C block: SDA on GPIO 0, 4, 8 … with SCL on GPIO 1, 5, 9 …, or SDA on GPIO 2, 6, 10 … with SCL on GPIO 3, 7, 11 …</source>
        <translation>SDA und SCL müssen zum selben I²C-Block gehören: SDA an GPIO 0, 4, 8 … mit SCL an GPIO 1, 5, 9 … oder SDA an GPIO 2, 6, 10 … mit SCL an GPIO 3, 7, 11 …</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="688"/>
        <source>The usual RC522 module is wired for SPI; I²C needs changes on the module.</source>
        <translation>Das übliche RC522-Modul ist für SPI verdrahtet; für I²C muss das Modul umgebaut werden.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="692"/>
        <source>PN532 module switches: 1 ON, 2 OFF for I²C.</source>
        <translation>Schalter am PN532-Modul: 1 ON, 2 OFF für I²C.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="693"/>
        <source>PN532 module switches: 1 OFF, 2 ON for SPI.</source>
        <translation>Schalter am PN532-Modul: 1 OFF, 2 ON für SPI.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="695"/>
        <source>Modules with the switches SET0 and SET1: SET0 on H, SET1 on L for I²C.</source>
        <translation>Module mit den Schaltern SET0 und SET1: SET0 auf H, SET1 auf L für I²C.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="696"/>
        <source>Modules with the switches SET0 and SET1: SET0 on L, SET1 on H for SPI.</source>
        <translation>Module mit den Schaltern SET0 und SET1: SET0 auf L, SET1 auf H für SPI.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="697"/>
        <source>On boards with 3.3 V signals, supply the PN532 with 3.3 V.</source>
        <translation>An Boards mit 3,3-V-Signalen den PN532 mit 3,3 V versorgen.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="810"/>
        <source>Looking for readers in the network ...</source>
        <translation>Suche nach Readern im Netz ...</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="823"/>
        <source>Access password</source>
        <translation>Zugriffspasswort</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="825"/>
        <source>Password of the reader %1:</source>
        <extracomment>%1 = name of the reader in the network</extracomment>
        <translation>Passwort des Readers %1:</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="826"/>
        <source>The password is wrong.</source>
        <translation>Das Passwort ist falsch.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="830"/>
        <location filename="../src/ui/readerpanel.cpp" line="894"/>
        <source>Connecting ...</source>
        <translation>Verbinde ...</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="840"/>
        <source>Device:</source>
        <translation>Gerät:</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="878"/>
        <source>No reader found in the network yet.</source>
        <translation>Noch kein Reader im Netz gefunden.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="925"/>
        <source>Cancel</source>
        <translation>Abbrechen</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1005"/>
        <source>No firmware</source>
        <translation>Keine Firmware</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1008"/>
        <source>Choose file...</source>
        <translation>Datei auswählen ...</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="701"/>
        <source>CLRC663 module switches: 1 ON, 2 ON for I²C; address 0x2B unless J1 or J2 is bridged.</source>
        <translation>Schalter am CLRC663-Modul: 1 ON, 2 ON für I²C; Adresse 0x2B, solange J1 und J2 offen sind.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="530"/>
        <source>Experimental: the driver is not or only partly tested on hardware.</source>
        <translation>Experimentell: Der Treiber ist an Hardware nicht oder nur teilweise getestet.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="703"/>
        <source>CLRC663 module switches: 1 OFF, 2 OFF for SPI.</source>
        <translation>Schalter am CLRC663-Modul: 1 OFF, 2 OFF für SPI.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="705"/>
        <source>CLRC663 modules with a pin SD: connect SD to GND.</source>
        <translation>CLRC663-Module mit einem Pin SD: SD mit GND verbinden.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="711"/>
        <source>The connector with IO2 to IO21 carries only signals: GND and 3.3 V are on the IIC connector.</source>
        <translation>Der Stecker mit IO2 bis IO21 führt nur Signale: GND und 3,3 V liegen am IIC-Stecker.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="714"/>
        <source>Connect RST of the RC522 to 3.3 V.</source>
        <translation>RST des RC522 mit 3,3 V verbinden.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="717"/>
        <source>The connector supplies 5 V; a 3.3 V reader needs a 3.3 V regulator.</source>
        <translation>Der Stecker liefert 5 V; ein 3,3-V-Reader braucht einen 3,3-V-Regler.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="719"/>
        <source>The connector supplies 3.3 V for the reader.</source>
        <translation>Der Stecker liefert 3,3 V für den Reader.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="721"/>
        <source>The pads carry no supply voltage; take 5 V from another connector through a 3.3 V regulator.</source>
        <translation>Die Lötpads führen keine Versorgungsspannung; 5 V von einem anderen Stecker über einen 3,3-V-Regler nehmen.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="724"/>
        <source>The reader pins are solder pads without a connector.</source>
        <translation>Die Reader-Pins sind Lötpads ohne Stecker.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="726"/>
        <source>The I²C pins are on the fan board header; remove the fan board first.</source>
        <translation>Die I²C-Pins liegen am Stecker der Lüfterplatine; die Lüfterplatine vorher abnehmen.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="729"/>
        <source>A level shifter on the board puts 5 V signals on the I²C connector.</source>
        <translation>Ein Pegelwandler auf dem Board legt 5-V-Signale an den I²C-Stecker.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="732"/>
        <source>The pins are on an FPC connector: use an FPC adapter and check pin 1 with a continuity test.</source>
        <translation>Die Pins liegen an einem FPC-Stecker: einen FPC-Adapter verwenden und Pin 1 mit einer Durchgangsprüfung bestimmen.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="735"/>
        <source>The board runs only with 24 V at its power input; USB alone does not power it.</source>
        <translation>Das Board läuft nur mit 24 V am Versorgungseingang; USB allein versorgt es nicht.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="739"/>
        <source>Powered over USB only with the jumper %1 set.</source>
        <extracomment>%1 = jumper name on the board, e.g. &quot;JP3 VUSB&quot;</extracomment>
        <translation>Versorgung über USB nur mit gestecktem Jumper %1.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="742"/>
        <source>ST25R3916 on I²C: M5Stack NFC Unit (5 V, no IRQ pin), or the Elechouse module with its solder pad I2C closed.</source>
        <translation>ST25R3916 an I²C: M5Stack NFC Unit (5 V, kein IRQ-Pin) oder das Elechouse-Modul mit geschlossenem Lötpad I2C.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="744"/>
        <source>ST25R3916 on SPI: the Elechouse module as delivered.</source>
        <translation>ST25R3916 an SPI: das Elechouse-Modul im Lieferzustand.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="745"/>
        <source>The Elechouse module needs 5 V; its signals are 3.3 V.</source>
        <translation>Das Elechouse-Modul braucht 5 V; seine Signale haben 3,3 V.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="748"/>
        <source>5 V for the module: %1.</source>
        <extracomment>%1 = connector pins, e.g. P3-1</extracomment>
        <translation>5 V für das Modul: %1.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="756"/>
        <source>5 V for the PN5180: %1.</source>
        <extracomment>%1 = connector pins, e.g. P3-1</extracomment>
        <translation>5 V für den PN5180: %1.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="758"/>
        <source>Pin VUSB carries the USB 5 V only with solder bridge SJ1 closed.</source>
        <translation>Pin VUSB führt die 5 V vom USB nur mit geschlossener Lötbrücke SJ1.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="762"/>
        <source>USB supplies 500 mA for all outputs together; the PN5180 takes up to about 290 mA of it.</source>
        <translation>USB liefert 500 mA für alle Ausgänge zusammen; der PN5180 braucht davon bis etwa 290 mA.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="765"/>
        <source>Choose a free pin for BUSY.</source>
        <translation>Einen freien Pin für BUSY wählen.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="777"/>
        <source>The PN7160 module has no I²C pull-ups: 2.2 kΩ from SDA and SCL to 3.3 V.</source>
        <translation>Das PN7160-Modul hat keine I²C-Pull-ups: 2,2 kΩ von SDA und SCL nach 3,3 V.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="878"/>
        <source>No serial port selected.</source>
        <translation>Kein serieller Port gewählt.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="889"/>
        <source>Could not open %1: %2</source>
        <translation>%1 konnte nicht geöffnet werden: %2</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="925"/>
        <source>Disconnect</source>
        <translation>Trennen</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="902"/>
        <source>Connected to %1</source>
        <translation>Verbunden mit %1</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="576"/>
        <source>USB</source>
        <translation>USB</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="598"/>
        <source>This reader does not work with this microcontroller yet.</source>
        <translation>Dieser Reader funktioniert mit diesem Mikrocontroller noch nicht.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="678"/>
        <source>Leave the pins CMD, CLK and SD0 to SD3 (D0 to D3) free, otherwise the ESP32 does not start.</source>
        <translation>Die Pins CMD, CLK und SD0 bis SD3 (D0 bis D3) frei lassen, sonst startet der ESP32 nicht.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="704"/>
        <source>Pin 3V3 of the CLRC663 module may be an output: connect only 5 V and measure it before wiring it.</source>
        <translation>Pin 3V3 des CLRC663-Moduls ist vielleicht ein Ausgang: nur 5 V anschließen und ihn vor dem Verdrahten messen.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="749"/>
        <source>IRQ may stay unconnected.</source>
        <translation>IRQ darf offen bleiben.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="753"/>
        <source>The PN5180 module needs 5 V (up to 250 mA) and 3.3 V (about 40 mA); its signals are 3.3 V.</source>
        <translation>Das PN5180-Modul braucht 5 V (bis 250 mA) und 3,3 V (etwa 40 mA); seine Signale haben 3,3 V.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="760"/>
        <source>Before wiring, measure whether pin 5V carries 5 V.</source>
        <translation>Vor dem Anschließen messen, ob Pin 5V 5 V führt.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="770"/>
        <source>IRQ and VEN must both be connected.</source>
        <translation>IRQ und VEN müssen beide angeschlossen sein.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="772"/>
        <source>PN7150 module: VBAT 3 to 5 V, PVDD 3.3 V.</source>
        <translation>PN7150-Modul: VBAT 3 bis 5 V, PVDD 3,3 V.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="774"/>
        <source>PN7160 module: VDD 3.3 V, VANT 3.3 V or 5 V, DWL left open. Before 5 V on VANT check that VDD and VANT are not connected (bridge R25).</source>
        <translation>PN7160-Modul: VDD 3,3 V, VANT 3,3 V oder 5 V, DWL offen lassen. Vor 5 V an VANT prüfen, dass VDD und VANT nicht verbunden sind (Brücke R25).</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="811"/>
        <source>No reader found. Connect it once over USB and enter your network under &quot;Wi-Fi...&quot;, on a reader with a screen in its settings.</source>
        <translation>Kein Reader gefunden. Ihn einmal über USB verbinden und das Netz unter „WLAN...“ eintragen, bei einem Reader mit Bildschirm in dessen Einstellungen.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="962"/>
        <source>The board is now %1; please confirm again.</source>
        <extracomment>%1 = microcontroller, e.g. ESP32-S3</extracomment>
        <translation>Das Board ist jetzt %1; bitte erneut bestätigen.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="975"/>
        <source>Choose firmware file</source>
        <extracomment>%1 = file patterns, e.g. *.uf2 *.bin *.hex</extracomment>
        <translation>Firmware-Datei wählen</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="983"/>
        <source>Flash</source>
        <translation>Flashen</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="984"/>
        <source>Other file...</source>
        <translation>Andere Datei ...</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1121"/>
        <source>The reader firmware is older than this program. Flash the current firmware.</source>
        <translation>Die Reader-Firmware ist älter als dieses Programm. Die aktuelle Firmware flashen.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1139"/>
        <source>The reader firmware v%1 is too old for this program.

Write firmware v%2 for the %3 now?</source>
        <extracomment>%1, %2 = versions, %3 = name of the board</extracomment>
        <translation>Die Reader-Firmware v%1 ist zu alt für dieses Programm.

Jetzt Firmware v%2 für %3 schreiben?</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1204"/>
        <source>Firmware: v%1</source>
        <translation>Firmware: v%1</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="976"/>
        <source>Firmware (%1)</source>
        <translation>Firmware (%1)</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1082"/>
        <source>This board cannot use the %1.</source>
        <extracomment>%1 = reader, e.g. PN5180</extracomment>
        <translation>Dieses Board kann den %1 nicht nutzen.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1094"/>
        <source>Reader setting</source>
        <translation>Reader-Einstellung</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1126"/>
        <source>Firmware update available: v%1 → v%2</source>
        <translation>Firmware-Update verfügbar: v%1 → v%2</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1147"/>
        <source>Check the board first: other boards report the same chip. The firmware of another board can leave outputs such as a heater switched on. If yours is a different one, choose &quot;Later&quot;, disconnect and pick it in the sidebar.</source>
        <translation>Zuerst das Board prüfen: Andere Boards melden denselben Chip. Die Firmware eines anderen Boards kann Ausgänge wie eine Heizung eingeschaltet lassen. Bei einem anderen Board „Später“ wählen, trennen und es in der Seitenleiste einstellen.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1150"/>
        <source>Firmware update needed</source>
        <translation>Firmware-Update nötig</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1154"/>
        <source>Update now</source>
        <translation>Jetzt aktualisieren</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1155"/>
        <source>Later</source>
        <translation>Später</translation>
    </message>
</context>
<context>
    <name>ReaderWifi</name>
    <message>
        <location filename="../src/core/readerwifi.cpp" line="36"/>
        <source>The reader does not answer.</source>
        <translation>Der Reader antwortet nicht.</translation>
    </message>
    <message>
        <location filename="../src/core/readerwifi.cpp" line="40"/>
        <source>The connection to the reader was lost.</source>
        <translation>Die Verbindung zum Reader ist abgebrochen.</translation>
    </message>
    <message>
        <location filename="../src/core/readerwifi.cpp" line="44"/>
        <source>The reader restarted.</source>
        <translation>Der Reader hat neu gestartet.</translation>
    </message>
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
        <location filename="../src/core/sectorscan.cpp" line="59"/>
        <source>Trying the Bambu keys derived from UID %1 first.</source>
        <translation>Probiere zuerst die aus UID %1 abgeleiteten Bambu-Schlüssel.</translation>
    </message>
    <message>
        <location filename="../src/core/sectorscan.cpp" line="41"/>
        <location filename="../src/core/sectorscan.cpp" line="76"/>
        <source>Sector scan</source>
        <translation>Sektor-Scan</translation>
    </message>
</context>
<context>
    <name>SendPasswordsDialog</name>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="173"/>
        <source>Send passwords to the display device</source>
        <translation>Passwörter an das Display-Gerät senden</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="175"/>
        <source>Anyone who has the device and its microSD card can read the passwords.</source>
        <translation>Wer das Gerät und seine microSD-Karte hat, kann die Passwörter lesen.</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="188"/>
        <source>Select all</source>
        <translation>Alle auswählen</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="193"/>
        <source>Send</source>
        <translation>Senden</translation>
    </message>
</context>
<context>
    <name>SpoolmanClient</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="158"/>
        <source>Enter the address of the Spoolman server.</source>
        <translation>Bitte die Adresse des Spoolman-Servers eingeben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="151"/>
        <source>The server address must start with http:// or https:// and name a host.</source>
        <translation>Die Serveradresse muss mit http:// oder https:// beginnen und einen Host nennen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="165"/>
        <source>Enter the user name and password in their own fields, not in the server address.</source>
        <translation>Benutzername und Passwort bitte in ihre eigenen Felder eingeben, nicht in die Serveradresse.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="168"/>
        <source>The server address must not contain &quot;?&quot; or &quot;#&quot;.</source>
        <translation>Die Serveradresse darf kein „?“ oder „#“ enthalten.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="349"/>
        <source>The Spoolman server did not answer within %1 s.</source>
        <translation>Der Spoolman-Server hat nicht innerhalb von %1 s geantwortet.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="353"/>
        <source>The Spoolman server cannot be reached: %1</source>
        <translation>Der Spoolman-Server ist nicht erreichbar: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="356"/>
        <source>The Spoolman server redirects to %1. Check the server address (http or https, base path).</source>
        <translation>Der Spoolman-Server leitet auf %1 um. Bitte die Serveradresse prüfen (http oder https, Basispfad).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="366"/>
        <source>The Spoolman server answered with HTTP %1.</source>
        <translation>Der Spoolman-Server antwortete mit HTTP %1.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="367"/>
        <source>The Spoolman server answered with HTTP %1: %2</source>
        <translation>Der Spoolman-Server antwortete mit HTTP %1: %2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="497"/>
        <source>Tag %1 is now not linked to anything: %2</source>
        <translation>Tag %1 ist jetzt mit nichts verknüpft: %2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="37"/>
        <source>Unexpected reply from the Spoolman server.</source>
        <translation>Unerwartete Antwort vom Spoolman-Server.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="398"/>
        <source>Spoolman %1 or newer is needed (this server: %2).</source>
        <translation>Spoolman %1 oder neuer wird benötigt (dieser Server: %2).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="400"/>
        <source>unknown</source>
        <translation>unbekannt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="306"/>
        <source>Invalid tag UID: %1</source>
        <translation>Ungültige Tag-UID: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="32"/>
        <source>Invalid tag UID or spool: %1, %2</source>
        <translation>Ungültige Tag-UID oder Spule: %1, %2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="489"/>
        <source>Tag %1 is already linked to spool %2.</source>
        <translation>Tag %1 ist schon mit Spule %2 verknüpft.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="492"/>
        <source>Tag %1 is already linked to filament %2.</source>
        <translation>Tag %1 ist schon mit Filament %2 verknüpft.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="447"/>
        <source>spool %1</source>
        <translation>Spule %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="448"/>
        <source>filament %1</source>
        <translation>Filament %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="450"/>
        <source>Unlinking tag %1 from %2 failed: %3</source>
        <translation>Lösen von Tag %1 von %2 fehlgeschlagen: %3</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="312"/>
        <source>Spool %1 has no linked tag.</source>
        <translation>Spule %1 hat kein verknüpftes Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="457"/>
        <source>Tag %1 was no longer linked to spool %2.</source>
        <translation>Tag %1 war schon nicht mehr mit Spule %2 verknüpft.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="459"/>
        <source>Unlinking tag %1 from spool %2 failed: %3</source>
        <translation>Lösen von Tag %1 von Spule %2 fehlgeschlagen: %3</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="463"/>
        <source>Tag %1 unlinked from spool %2.</source>
        <translation>Tag %1 von Spule %2 gelöst.</translation>
    </message>
</context>
<context>
    <name>SpoolmanLink</name>
    <message>
        <location filename="../src/core/spoolmanlink.cpp" line="51"/>
        <source>No password is saved for this Spoolman server; no login is sent.</source>
        <translation>Für diesen Spoolman-Server ist kein Passwort gespeichert; es wird keine Anmeldung gesendet.</translation>
    </message>
    <message>
        <location filename="../src/core/spoolmanlink.cpp" line="53"/>
        <source>The saved Spoolman password belongs to %1; no login is sent to this server.</source>
        <extracomment>%1 = server address</extracomment>
        <translation>Das gespeicherte Spoolman-Passwort gehört zu %1; an diesen Server wird keine Anmeldung gesendet.</translation>
    </message>
    <message>
        <location filename="../src/core/spoolmanlink.cpp" line="91"/>
        <source>Another Spoolman request is still running.</source>
        <translation>Eine andere Spoolman-Anfrage läuft noch.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="570"/>
        <source>Unencrypted connection</source>
        <translation>Unverschlüsselte Verbindung</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="571"/>
        <source>%1 uses http:// without encryption. The user name and password can be read on the way to the server.

Send them anyway? An https:// address (e.g. through a reverse proxy) avoids this.</source>
        <translation>%1 nutzt http:// ohne Verschlüsselung. Benutzername und Passwort können auf dem Weg zum Server mitgelesen werden.

Trotzdem senden? Eine https://-Adresse (z. B. über einen Reverse Proxy) vermeidet das.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="598"/>
        <source>Nothing sent: the password goes over http:// only after you confirm the warning.</source>
        <translation>Nichts gesendet: Über http:// geht das Passwort erst nach Bestätigung der Warnung raus.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="714"/>
        <source>Connected to Spoolman %1.</source>
        <translation>Mit Spoolman %1 verbunden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="715"/>
        <source>Connected to Spoolman %1. Linking tags needs Spoolman %2 or newer.</source>
        <translation>Mit Spoolman %1 verbunden. Zum Verknüpfen von Tags wird Spoolman %2 oder neuer benötigt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="719"/>
        <source>Tag %1 linked to spool %2.</source>
        <translation>Tag %1 mit Spule %2 verknüpft.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="702"/>
        <source>spool %1</source>
        <translation>Spule %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="703"/>
        <source>filament %1</source>
        <translation>Filament %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="706"/>
        <source>Move tag</source>
        <translation>Tag umhängen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="707"/>
        <source>Tag %1 is linked to %2. Unlink it there and link it to spool %3?</source>
        <translation>Tag %1 ist mit %2 verknüpft. Dort lösen und mit Spule %3 verknüpfen?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="549"/>
        <source>Unlink tag</source>
        <translation>Tag lösen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="721"/>
        <source>Tag %1 belongs to spool %2.</source>
        <translation>Tag %1 gehört zu Spule %2.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="725"/>
        <source>No spool or filament is linked to tag %1.</source>
        <translation>Mit Tag %1 ist keine Spule und kein Filament verknüpft.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="729"/>
        <source>Tag %1 belongs to filament %2.</source>
        <translation>Tag %1 gehört zu Filament %2.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="730"/>
        <source>Tag %1 belongs to filament %2 (%3).</source>
        <translation>Tag %1 gehört zu Filament %2 (%3).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="551"/>
        <source>Unlink tag %1 from spool %2 in Spoolman? The data on the tag stays.</source>
        <translation>Tag %1 in Spoolman von Spule %2 lösen? Die Daten auf dem Tag bleiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="558"/>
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
        <location filename="../src/ui/spoolmantab.cpp" line="57"/>
        <source>e.g. http://spoolman.local:7912</source>
        <translation>z. B. http://spoolman.local:7912</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="58"/>
        <source>Test connection</source>
        <translation>Verbindung testen</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="63"/>
        <source>Spoolman server:</source>
        <translation>Spoolman-Server:</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="67"/>
        <source>only if the server asks for a login</source>
        <translation>nur wenn der Server eine Anmeldung verlangt</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="44"/>
        <source>Links a tag to a spool in Spoolman. Nothing is written onto the tag, so any tag works.</source>
        <translation>Verknüpft ein Tag mit einer Spule in Spoolman. Auf das Tag wird nichts geschrieben, deshalb geht jedes Tag.</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="68"/>
        <source>Clearing the user name also deletes the saved password.</source>
        <translation>Benutzername leeren löscht auch das gespeicherte Passwort.</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="73"/>
        <source>Saved in the system keychain and never shown.</source>
        <translation>Wird im System-Schlüsselbund gespeichert und nie angezeigt.</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="74"/>
        <source>Kept only until OmniSpool closes (no system keychain).</source>
        <translation>Wird nur bis zum Beenden von OmniSpool behalten (kein System-Schlüsselbund).</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="77"/>
        <source>Password:</source>
        <translation>Passwort:</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="79"/>
        <source>User name:</source>
        <translation>Benutzername:</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="83"/>
        <source>Show archived spools</source>
        <translation>Archivierte Spulen anzeigen</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="85"/>
        <source>Refresh</source>
        <translation>Aktualisieren</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="94"/>
        <source>ID</source>
        <translation>ID</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="94"/>
        <source>Filament</source>
        <translation>Filament</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="94"/>
        <source>Material</source>
        <translation>Material</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="95"/>
        <source>Color</source>
        <translation>Farbe</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="95"/>
        <source>Remaining</source>
        <translation>Rest</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="95"/>
        <source>Tags</source>
        <translation>Tags</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="104"/>
        <source>No tag read yet</source>
        <translation>Noch kein Tag gelesen</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="107"/>
        <source>Tag UID:</source>
        <translation>Tag-UID:</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="112"/>
        <location filename="../src/ui/spoolmantab.cpp" line="346"/>
        <source>Read tag UID</source>
        <translation>Tag-UID lesen</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="114"/>
        <source>Link tag to selected spool</source>
        <translation>Tag mit gewählter Spule verknüpfen</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="116"/>
        <source>Unlink tag</source>
        <translation>Tag lösen</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="118"/>
        <source>Find spool by tag</source>
        <translation>Spule zum Tag suchen</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="185"/>
        <source>Saved Spoolman password deleted.</source>
        <translation>Gespeichertes Spoolman-Passwort gelöscht.</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="186"/>
        <source>Deleting the saved Spoolman password failed: %1</source>
        <translation>Löschen des gespeicherten Spoolman-Passworts fehlgeschlagen: %1</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="203"/>
        <source>Saving the Spoolman password failed: %1</source>
        <translation>Speichern des Spoolman-Passworts fehlgeschlagen: %1</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="205"/>
        <source>Spoolman password saved.</source>
        <translation>Spoolman-Passwort gespeichert.</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="347"/>
        <source>Place the tag on the reader ...</source>
        <translation>Tag auf den Reader legen …</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="207"/>
        <source>The Spoolman password is kept only until OmniSpool closes (no system keychain).</source>
        <translation>Das Spoolman-Passwort wird nur bis zum Beenden von OmniSpool behalten (kein System-Schlüsselbund).</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="228"/>
        <source>Enter the password here if it needs one.</source>
        <translation>Falls er eins braucht, das Passwort hier eingeben.</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="293"/>
        <source>%1 g</source>
        <translation>%1 g</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="301"/>
        <source>Archived</source>
        <translation>Archiviert</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="338"/>
        <source>Connect to the reader first.</source>
        <translation>Erst mit dem Reader verbinden.</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="360"/>
        <source>Unexpected answer from the reader (UID).</source>
        <translation>Unerwartete Antwort vom Reader (UID).</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="373"/>
        <location filename="../src/ui/spoolmantab.cpp" line="401"/>
        <source>Select a spool in the list first.</source>
        <translation>Erst eine Spule in der Liste auswählen.</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="377"/>
        <source>Read the tag UID first.</source>
        <translation>Erst die Tag-UID lesen.</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="420"/>
        <source>Another Spoolman request is still running; find the spool again afterwards.</source>
        <translation>Eine andere Spoolman-Anfrage läuft noch; die Spule danach erneut suchen.</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="435"/>
        <source>Spool %1 is archived. Tick &quot;Show archived spools&quot; to see it.</source>
        <translation>Spule %1 ist archiviert. Zum Anzeigen „Archivierte Spulen anzeigen“ ankreuzen.</translation>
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
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="163"/>
        <source>The reader did not accept the command.</source>
        <translation>Der Reader hat den Befehl nicht angenommen.</translation>
    </message>
    <message>
        <location filename="../src/core/taganalyzer.cpp" line="50"/>
        <location filename="../src/core/taganalyzer.cpp" line="77"/>
        <source>Analyse tag</source>
        <translation>Tag analysieren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="119"/>
        <source>Sector %1: try key %4 %2 of %3</source>
        <extracomment>%1 = sector, %2 = key number, %3 = number of keys, %4 = A or B</extracomment>
        <translation>Sektor %1: Schlüssel %4 %2 von %3 probieren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="115"/>
        <source>Identify the tag</source>
        <translation>Tag erkennen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="128"/>
        <source>Sector %1: read the access bits</source>
        <extracomment>%1 = sector</extracomment>
        <translation>Sektor %1: Zugriffsbits lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="132"/>
        <source>Check whether block 0 is writable (nothing is written)</source>
        <translation>Prüfen, ob Block 0 beschreibbar ist (schreibt nichts)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="134"/>
        <source>Check for a MIFARE Classic magic tag with a wrong SAK (nothing is written)</source>
        <translation>Auf ein MIFARE-Classic-Magic-Tag mit falschem SAK prüfen (es wird nichts geschrieben)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="137"/>
        <source>Read the NTAG memory</source>
        <translation>NTAG-Speicher lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="139"/>
        <source>Read the NTAG memory with password %1 of %2</source>
        <extracomment>%1 = password number, %2 = number of passwords</extracomment>
        <translation>NTAG-Speicher mit Passwort %1 von %2 lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="147"/>
        <source>Read the NFC-V memory</source>
        <translation>NFC-V-Speicher lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="149"/>
        <source>Read the tag memory</source>
        <translation>Speicher des Tags lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="151"/>
        <source>Read the page protection (ICODE SLIX2)</source>
        <translation>Seitenschutz lesen (ICODE SLIX2)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="153"/>
        <source>Read the NXP signature (ICODE SLIX2)</source>
        <translation>NXP-Signatur lesen (ICODE SLIX2)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="168"/>
        <source>The reader did not answer.</source>
        <translation>Der Reader hat nicht geantwortet.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="557"/>
        <source>The tag reports %1 blocks; this device reads at most %2.</source>
        <extracomment>%1 = blocks of the tag, %2 = limit</extracomment>
        <translation>Das Tag meldet %1 Blöcke; dieses Gerät liest höchstens %2.</translation>
    </message>
    <message>
        <location filename="../src/core/taganalyzer.cpp" line="137"/>
        <source>Fetch the stored tag password</source>
        <translation>Gespeichertes Tag-Passwort holen</translation>
    </message>
</context>
<context>
    <name>TagCloneFlow</name>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="56"/>
        <source>Connect to the reader first.</source>
        <translation>Erst mit dem Reader verbinden.</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="58"/>
        <source>Another action is still running (%1).</source>
        <translation>Es läuft noch eine andere Aktion (%1).</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="74"/>
        <source>Read the tag to clone</source>
        <translation>Quell-Tag lesen</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="91"/>
        <source>Read the tag to clone first.</source>
        <translation>Zuerst das Quell-Tag lesen.</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="102"/>
        <source>Clone</source>
        <translation>Klonen</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="113"/>
        <source>The tag could not be read: %1</source>
        <translation>Das Tag ließ sich nicht lesen: %1</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="120"/>
        <source>%1 cannot be cloned: %2</source>
        <extracomment>%1 = tag, %2 = reasons</extracomment>
        <translation>%1 lässt sich nicht klonen: %2</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="124"/>
        <source>Ready to clone: %1.</source>
        <extracomment>%1 = tag</extracomment>
        <translation>Bereit zum Klonen: %1.</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="136"/>
        <source>OK: clone written and compared, UID %1. A UFUID tag is not sealed by this; the Bambu Lab tab does that.</source>
        <translation>OK: Klon geschrieben und verglichen, UID %1. Ein UFUID-Tag wird dabei nicht versiegelt; das macht der Tab Bambu Lab.</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="138"/>
        <source>OK: clone written and compared, UID %1.</source>
        <translation>OK: Klon geschrieben und verglichen, UID %1.</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="141"/>
        <source>The clone does not read back as written. Place the tag again and repeat writing; only what differs is written.</source>
        <translation>Der Klon liest sich nicht so zurück wie geschrieben. Tag neu auflegen und das Schreiben wiederholen; geschrieben wird nur, was abweicht.</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="143"/>
        <source>The clone was written but could not be read back: %1</source>
        <translation>Der Klon wurde geschrieben, ließ sich aber nicht zurücklesen: %1</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="158"/>
        <source>Tag %1 already holds exactly this content; nothing written. Is the tag you cloned still on the reader?</source>
        <extracomment>%1 = UID</extracomment>
        <translation>Tag %1 hat schon genau diesen Inhalt; nichts geschrieben. Liegt noch das Quell-Tag auf dem Reader?</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="169"/>
        <source>Cancelled; nothing written.</source>
        <translation>Abgebrochen; nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="177"/>
        <source>Write the clone of %1 onto tag %2?</source>
        <extracomment>%1 = tag that was read, %2 = tag on the reader</extracomment>
        <translation>Den Klon von %1 auf Tag %2 schreiben?</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="181"/>
        <source>The tag is not empty (content: %1); it is overwritten.</source>
        <extracomment>%1 = content, e.g. OpenSpool</extracomment>
        <translation>Das Tag ist nicht leer (Inhalt: %1); es wird überschrieben.</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="185"/>
        <source>The UID is copied, too: the tag gets UID %1.</source>
        <translation>Die UID kommt mit: Das Tag bekommt die UID %1.</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="187"/>
        <source>Only the content is copied: the tag keeps its UID %1.</source>
        <translation>Nur der Inhalt wird kopiert: Das Tag behält seine UID %1.</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="190"/>
        <source>A FUID tag takes the UID only once and keeps it for good.</source>
        <translation>Ein FUID-Tag nimmt die UID nur einmal an und behält sie für immer.</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="192"/>
        <source>The AMS writes to block 0 of Gen 2 (CUID) tags and can make them unusable (Bambu Research Group RFID Tag Guide, issue #41).</source>
        <translation>Das AMS schreibt auf Block 0 von Gen-2-Tags (CUID) und kann sie unbrauchbar machen (Bambu Research Group RFID Tag Guide, Issue #41).</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="195"/>
        <source>The AMS derives the keys from the UID, so it cannot read this clone.</source>
        <translation>Das AMS leitet die Schlüssel aus der UID ab und kann diesen Klon deshalb nicht lesen.</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="207"/>
        <location filename="../src/core/tagcloneflow.cpp" line="216"/>
        <source>Clone tag</source>
        <translation>Tag klonen</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="209"/>
        <source>Write</source>
        <translation>Schreiben</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="217"/>
        <source>The reader did not accept the command.</source>
        <translation>Der Reader hat den Befehl nicht angenommen.</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="221"/>
        <source>Writing the clone onto tag %1 ...</source>
        <translation>Schreibe den Klon auf Tag %1 ...</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="241"/>
        <source>The tag changed after the check; nothing written.</source>
        <translation>Nach der Prüfung liegt ein anderes Tag auf dem Reader; nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="244"/>
        <source>Writing the clone stopped: %1 Place the tag again and repeat writing to continue.</source>
        <translation>Das Schreiben des Klons ist abgebrochen: %1 Zum Fortsetzen das Tag neu auflegen und noch einmal schreiben.</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="250"/>
        <source>Compare the clone</source>
        <translation>Klon vergleichen</translation>
    </message>
</context>
<context>
    <name>TagResetFlow</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="96"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="206"/>
        <source>Reset not possible: %1</source>
        <translation>Zurücksetzen nicht möglich: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="132"/>
        <source>Reset cancelled; the tag was not changed.</source>
        <translation>Zurücksetzen abgebrochen; das Tag wurde nicht verändert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="153"/>
        <source>Resetting tag %1 ...</source>
        <translation>Setze Tag %1 zurück …</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="225"/>
        <source>Reset of tag %1 stopped: %2 Place the tag again and repeat the reset to continue.</source>
        <translation>Zurücksetzen von Tag %1 abgebrochen: %2 Tag erneut auflegen und das Zurücksetzen wiederholen, um fortzufahren.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="245"/>
        <source>Reset tag</source>
        <translation>Tag zurücksetzen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="66"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="249"/>
        <source>Reset</source>
        <translation>Zurücksetzen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="89"/>
        <source>Tag %1 is on the reader instead of tag %2; nothing was reset.</source>
        <extracomment>%1 = UID on the reader, %2 = UID of the tag to reset</extracomment>
        <translation>Auf dem Reader liegt Tag %1 statt Tag %2; nichts zurückgesetzt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="236"/>
        <source>Tag reset.</source>
        <translation>Tag zurückgesetzt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="247"/>
        <source>%1

The UID stays.</source>
        <extracomment>%1 = what is erased</extracomment>
        <translation>%1

Die UID bleibt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="251"/>
        <source>I know what I am doing and want to erase this tag.</source>
        <translation>Ich weiß, was ich tue, und will dieses Tag löschen.</translation>
    </message>
</context>
<context>
    <name>TagResetJob</name>
    <message>
        <location filename="../src/core/tagreset.cpp" line="63"/>
        <source>Another reset is still running.</source>
        <translation>Es läuft noch ein anderes Zurücksetzen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="17"/>
        <source>Nothing to reset.</source>
        <translation>Nichts zurückzusetzen.</translation>
    </message>
    <message>
        <location filename="../src/core/tagreset.cpp" line="72"/>
        <location filename="../src/core/tagreset.cpp" line="85"/>
        <location filename="../src/core/tagresetflow.cpp" line="100"/>
        <source>Reset tag</source>
        <translation>Tag zurücksetzen</translation>
    </message>
</context>
<context>
    <name>TigerDb</name>
    <message>
        <location filename="../src/core/tigertagdb.cpp" line="129"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTigerDbUpdate.cpp" line="45"/>
        <source>The TigerTag data could not be saved.</source>
        <translation>Die TigerTag-Daten konnten nicht gespeichert werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTigerDbUpdate.cpp" line="46"/>
        <source>The TigerTag data on the internet is incomplete. Try again later.</source>
        <translation>Die TigerTag-Daten im Internet sind unvollständig. Versuche es später noch einmal.</translation>
    </message>
</context>
<context>
    <name>TigerTag</name>
    <message>
        <location filename="../src/core/tigertag.cpp" line="209"/>
        <source>--data: %1 has no usable value.</source>
        <extracomment>%1 = key</extracomment>
        <translation>--data: %1 hat keinen brauchbaren Wert.</translation>
    </message>
    <message>
        <location filename="../src/core/tigertag.cpp" line="227"/>
        <source>--data: product %1 is not in the TigerTag data.</source>
        <extracomment>%1 = product number</extracomment>
        <translation>--data: Produkt %1 steht nicht in den TigerTag-Daten.</translation>
    </message>
    <message>
        <location filename="../src/core/tigertag.cpp" line="328"/>
        <source>--data: unknown key %1.</source>
        <extracomment>%1 = key</extracomment>
        <translation>--data: unbekannter Schlüssel %1.</translation>
    </message>
</context>
<context>
    <name>TigerTagDb</name>
    <message>
        <location filename="../src/core/tigertagdb.cpp" line="183"/>
        <source>TigerTag data updated: %1 products, as of %2.</source>
        <translation>TigerTag-Daten aktualisiert: %1 Produkte, Stand %2.</translation>
    </message>
    <message>
        <location filename="../src/core/tigertagdb.cpp" line="184"/>
        <source>The TigerTag data is up to date: %1 products, as of %2.</source>
        <translation>Die TigerTag-Daten sind aktuell: %1 Produkte, Stand %2.</translation>
    </message>
    <message>
        <location filename="../src/core/tigertagdb.cpp" line="223"/>
        <location filename="../src/core/tigertagdb.cpp" line="228"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdTiger.cpp" line="137"/>
        <source>Download failed: %1</source>
        <translation>Download fehlgeschlagen: %1</translation>
    </message>
</context>
<context>
    <name>TigerTagRead</name>
    <message>
        <location filename="../src/core/tigertagread.cpp" line="11"/>
        <source>TigerTag: read the tag</source>
        <translation>TigerTag: Tag lesen</translation>
    </message>
    <message>
        <location filename="../src/core/tigertagread.cpp" line="24"/>
        <source>Reading the tag ... (place the tag on the reader)</source>
        <translation>Tag wird gelesen ... (Tag auf den Reader legen)</translation>
    </message>
    <message>
        <location filename="../src/core/tigertagread.cpp" line="41"/>
        <source>TigerTags are NFC Forum Type 2 tags such as NTAG213.</source>
        <translation>TigerTags sind NFC-Forum-Type-2-Tags wie NTAG213.</translation>
    </message>
    <message>
        <location filename="../src/core/tigertagread.cpp" line="44"/>
        <source>The tag holds no TigerTag data.</source>
        <translation>Auf dem Tag sind keine TigerTag-Daten.</translation>
    </message>
</context>
<context>
    <name>TigerTagTab</name>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="113"/>
        <source>TigerTag stores the filament data on an NTAG213, NTAG215 or NTAG216.</source>
        <translation>TigerTag speichert die Filamentdaten auf einem NTAG213, NTAG215 oder NTAG216.</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="149"/>
        <source>full spool</source>
        <translation>volle Spule</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="163"/>
        <source>Product:</source>
        <translation>Produkt:</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="165"/>
        <source>Finish:</source>
        <translation>Oberfläche:</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="166"/>
        <source>Color codes:</source>
        <translation>Farbcodes:</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="168"/>
        <source>Bed temperature:</source>
        <translation>Betttemperatur:</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="169"/>
        <source>Drying:</source>
        <translation>Trocknen:</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="170"/>
        <source>Diameter in mm:</source>
        <translation>Durchmesser in mm:</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="171"/>
        <source>Weight:</source>
        <translation>Gewicht:</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="172"/>
        <source>Remaining:</source>
        <translation>Rest:</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="173"/>
        <source>Transmission distance (TD):</source>
        <translation>Lichtdurchlass (TD):</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="174"/>
        <source>Message (optional):</source>
        <translation>Nachricht (optional):</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="195"/>
        <source>TigerTag products</source>
        <translation>TigerTag-Produkte</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="235"/>
        <source>Loading ... %1 of %2 MB</source>
        <extracomment>%1 = loaded, %2 = all, in megabytes</extracomment>
        <translation>Wird geladen ... %1 von %2 MB</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="292"/>
        <source>no second finish</source>
        <translation>keine zweite</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="451"/>
        <source>The message is too long.</source>
        <translation>Die Nachricht ist zu lang.</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="322"/>
        <source>own values</source>
        <translation>eigene Werte</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="447"/>
        <source>Enter the color as 6 hex digits, e.g. FF8800.</source>
        <translation>Gib die Farbe mit 6 Hexziffern ein, z. B. FF8800.</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="453"/>
        <source>More is left than the spool weighs.</source>
        <translation>Der Rest ist größer als das Gewicht der Spule.</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="490"/>
        <source>No filament: %1, %2</source>
        <extracomment>%1 = material, %2 = brand</extracomment>
        <translation>Kein Filament: %1, %2</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="496"/>
        <source>The tag is prepared for TigerTag, but holds no data yet.</source>
        <translation>Das Tag ist für TigerTag vorbereitet, enthält aber noch keine Daten.</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="498"/>
        <source>This product is not in the list. Update the TigerTag products below.</source>
        <translation>Dieses Produkt steht nicht in der Liste. Aktualisiere unten die TigerTag-Produkte.</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="500"/>
        <source>Certified by the manufacturer.</source>
        <translation>Vom Hersteller zertifiziert.</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="509"/>
        <source>Update cancelled.</source>
        <translation>Aktualisierung abgebrochen.</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="513"/>
        <source>Loading ...</source>
        <translation>Wird geladen ...</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="516"/>
        <source>Cancel</source>
        <translation>Abbrechen</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="523"/>
        <source>Update</source>
        <translation>Aktualisieren</translation>
    </message>
    <message>
        <location filename="../src/ui/tigertagtab.cpp" line="526"/>
        <source>%1 products, as of %2</source>
        <extracomment>%1 = number, %2 = date</extracomment>
        <translation>%1 Produkte, Stand %2</translation>
    </message>
</context>
<context>
    <name>TigerTagWrite</name>
    <message>
        <location filename="../src/core/tigertagwrite.cpp" line="48"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTigerTagFlow.cpp" line="108"/>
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
        <source>The TD must be between 1 and 100.</source>
        <translation>Der TD-Wert muss zwischen 1 und 100 liegen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTigerTagFlow.cpp" line="38"/>
        <source>This is a certified TigerTag+ of the manufacturer. Writing deletes its signature, and it cannot be restored.</source>
        <translation>Das ist ein zertifiziertes TigerTag+ des Herstellers. Beim Schreiben geht seine Signatur verloren und lässt sich nicht wiederherstellen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTigerTagFlow.cpp" line="40"/>
        <source>Delete the signature</source>
        <translation>Signatur löschen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTigerTagFlow.cpp" line="129"/>
        <source>TigerTag written and checked.</source>
        <translation>TigerTag geschrieben und geprüft.</translation>
    </message>
</context>
<context>
    <name>Type5Write</name>
    <message>
        <location filename="../src/core/type5write.cpp" line="49"/>
        <source>NFC-V block</source>
        <translation>NFC-V-Block</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscType5Flow.cpp" line="66"/>
        <source>Write block</source>
        <translation>Block schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscType5Flow.cpp" line="63"/>
        <source>Write block %1 of tag %2?

Now: %3
New: %4</source>
        <extracomment>%1 = block, %2 = UID, %3 = old bytes, %4 = new bytes</extracomment>
        <translation>Block %1 von Tag %2 schreiben?

Jetzt: %3
Neu: %4</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscType5Flow.cpp" line="68"/>
        <source>Write</source>
        <translation>Schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscType5Flow.cpp" line="77"/>
        <source>Cancelled; nothing written.</source>
        <translation>Abgebrochen; nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscType5Flow.cpp" line="78"/>
        <source>Write NFC-V block</source>
        <translation>NFC-V-Block schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscType5Flow.cpp" line="123"/>
        <source>The tag refused to write block %1 (error %2).</source>
        <extracomment>%1 = block, %2 = error code of the tag, hex</extracomment>
        <translation>Das Tag hat das Schreiben von Block %1 abgelehnt (Fehler %2).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscType5Flow.cpp" line="124"/>
        <source>Writing block %1 failed; it may be damaged, write it again.</source>
        <translation>Schreiben von Block %1 fehlgeschlagen; er kann beschädigt sein, bitte neu schreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscType5Flow.cpp" line="117"/>
        <source>Read NFC-V block</source>
        <translation>NFC-V-Block lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscType5Flow.cpp" line="134"/>
        <source>Block %1 was written but could not be read back.</source>
        <translation>Block %1 wurde geschrieben, ließ sich aber nicht zurücklesen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscType5Flow.cpp" line="137"/>
        <source>Block %1 reads back as %2, not as written.</source>
        <extracomment>%1 = block, %2 = bytes on the tag</extracomment>
        <translation>Block %1 enthält danach %2, nicht das Geschriebene.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscType5Flow.cpp" line="141"/>
        <source>Block %1 of tag %2 written and read back: %3.</source>
        <extracomment>%1 = block, %2 = UID, %3 = bytes</extracomment>
        <translation>Block %1 von Tag %2 geschrieben und zurückgelesen: %3.</translation>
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
        <location filename="../src/ui/wifidialog.cpp" line="58"/>
        <source>Password:</source>
        <translation>Passwort:</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="64"/>
        <source>Connect and save</source>
        <translation>Verbinden und speichern</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="66"/>
        <source>Forget network</source>
        <translation>Netz vergessen</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="74"/>
        <source>Access password (optional)</source>
        <translation>Zugriffspasswort (freiwillig)</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="82"/>
        <source>new password</source>
        <translation>neues Passwort</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="83"/>
        <source>Set password</source>
        <translation>Passwort setzen</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="85"/>
        <source>Remove password</source>
        <translation>Passwort entfernen</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="93"/>
        <source>Firmware</source>
        <translation>Firmware</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="142"/>
        <source>Setting the access password ...</source>
        <translation>Setze das Zugriffspasswort ...</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="152"/>
        <source>The reader asks for the latest release ...</source>
        <translation>Der Reader fragt nach dem neuesten Release ...</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="168"/>
        <source>The latest release tells no version.</source>
        <translation>Das neueste Release nennt keine Version.</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="225"/>
        <source>Saved network: %1. The reader is not connected to it now.</source>
        <translation>Gespeichertes Netz: %1. Der Reader ist gerade nicht damit verbunden.</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="61"/>
        <source>The reader stores the password unencrypted: anyone who has the board can read it.</source>
        <translation>Der Reader speichert das Passwort unverschlüsselt: Wer das Board hat, kann es auslesen.</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="98"/>
        <source>Check for new firmware</source>
        <translation>Nach neuer Firmware suchen</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="100"/>
        <location filename="../src/ui/wifidialog.cpp" line="269"/>
        <location filename="../src/ui/wifidialog.cpp" line="284"/>
        <source>Install</source>
        <translation>Installieren</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="111"/>
        <source>Cancel</source>
        <translation>Abbrechen</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="131"/>
        <source>The reader joins %1 ...</source>
        <translation>Der Reader verbindet sich mit %1 ...</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="169"/>
        <source>Firmware v%1 is available.</source>
        <translation>Firmware v%1 ist verfügbar.</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="170"/>
        <source>The reader runs v%1, the latest release has v%2: no update needed.</source>
        <translation>Der Reader läuft mit v%1, das neueste Release hat v%2: kein Update nötig.</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="180"/>
        <source>The reader loads the firmware: %1 %</source>
        <translation>Der Reader lädt die Firmware: %1 %</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="223"/>
        <source>The reader has no network yet.</source>
        <translation>Der Reader hat noch kein Netz.</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="227"/>
        <source>Connected to %1 as %2 (%3).</source>
        <extracomment>%1 = network, %2 = name of the reader, %3 = its address</extracomment>
        <translation>Verbunden mit %1 als %2 (%3).</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="230"/>
        <source>Choose the connection &quot;Wi-Fi&quot; to use the reader without a cable.</source>
        <translation>Mit der Verbindung „WLAN“ lässt sich der Reader ohne Kabel benutzen.</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="234"/>
        <source>A password is set.</source>
        <translation>Ein Passwort ist gesetzt.</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="235"/>
        <source>Everyone in your network can use this reader and change its firmware. A password prevents that, but does not encrypt the data.</source>
        <translation>Jeder im Netz kann diesen Reader benutzen und seine Firmware ändern. Ein Passwort verhindert das, verschlüsselt die Daten aber nicht.</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="269"/>
        <source>Install v%1</source>
        <translation>v%1 installieren</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="272"/>
        <source>The reader runs firmware v%1.</source>
        <translation>Der Reader läuft mit Firmware v%1.</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="281"/>
        <source>Flash firmware</source>
        <translation>Firmware flashen</translation>
    </message>
</context>
<context>
    <name>WriteGate</name>
    <message>
        <location filename="../src/core/writegate.cpp" line="19"/>
        <source>Connect to the reader first.</source>
        <translation>Erst mit dem Reader verbinden.</translation>
    </message>
    <message>
        <location filename="../src/core/writegate.cpp" line="23"/>
        <source>Another action is still running (%1).</source>
        <translation>Es läuft noch eine andere Aktion (%1).</translation>
    </message>
    <message>
        <location filename="../src/core/writegate.cpp" line="35"/>
        <source>%1: checking the tag</source>
        <extracomment>%1 = mode, e.g. OpenSpool</extracomment>
        <translation>%1: Tag wird geprüft</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscGate.cpp" line="38"/>
        <source>%1: checking the tag ... (place it on the reader)</source>
        <extracomment>%1 = mode, e.g. OpenSpool</extracomment>
        <translation>%1: Prüfe das Tag … (auf den Reader legen)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscGate.cpp" line="48"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscGate.cpp" line="58"/>
        <source>%1: nothing written. %2</source>
        <extracomment>%1 = mode, %2 = reason
----------
%1 = mode, %2 = reasons</extracomment>
        <translation>%1: Nichts geschrieben. %2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscGate.cpp" line="77"/>
        <source>The tag changed after the check; nothing written.</source>
        <translation>Nach der Prüfung liegt ein anderes Tag auf dem Reader; nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscGate.cpp" line="100"/>
        <source>Keep the tag on the reader until writing is done.</source>
        <translation>Das Tag liegen lassen, bis das Schreiben fertig ist.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscGate.cpp" line="101"/>
        <source>Keep the tag on the reader until writing is done. Removed too early, it can become unusable for good.</source>
        <translation>Das Tag liegen lassen, bis das Schreiben fertig ist. Zu früh entfernt, kann es dauerhaft unbrauchbar werden.</translation>
    </message>
</context>
<context>
    <name>exportcrypto</name>
    <message>
        <location filename="../src/core/exportcrypto.cpp" line="76"/>
        <location filename="../src/core/exportcrypto.cpp" line="114"/>
        <source>The encryption library could not be initialized.</source>
        <translation>Die Verschlüsselungsbibliothek ließ sich nicht initialisieren.</translation>
    </message>
    <message>
        <location filename="../src/core/exportcrypto.cpp" line="67"/>
        <source>The export password needs at least %1 characters.</source>
        <translation>Das Export-Passwort braucht mindestens %1 Zeichen.</translation>
    </message>
    <message>
        <location filename="../src/core/exportcrypto.cpp" line="62"/>
        <source>For the display device, the export password needs %1 to %2 characters: only a–z, A–Z, digits and ASCII symbols.</source>
        <translation>Für das Display-Gerät braucht das Export-Passwort %1 bis %2 Zeichen: nur a–z, A–Z, Ziffern und ASCII-Zeichen.</translation>
    </message>
    <message>
        <location filename="../src/core/exportcrypto.cpp" line="90"/>
        <location filename="../src/core/exportcrypto.cpp" line="134"/>
        <source>Not enough memory to derive the key.</source>
        <translation>Nicht genug Arbeitsspeicher, um den Schlüssel abzuleiten.</translation>
    </message>
    <message>
        <location filename="../src/core/exportcrypto.cpp" line="105"/>
        <location filename="../src/core/exportcrypto.cpp" line="152"/>
        <source>This build has no encryption support (libsodium).</source>
        <translation>Dieser Build hat keine Verschlüsselung (libsodium).</translation>
    </message>
    <message>
        <location filename="../src/core/exportcrypto.cpp" line="125"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdPasswordFiles.cpp" line="31"/>
        <source>The file is not an OmniSpool password export.</source>
        <translation>Die Datei ist kein OmniSpool-Passwort-Export.</translation>
    </message>
    <message>
        <location filename="../src/core/exportcrypto.cpp" line="129"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdPasswordFiles.cpp" line="33"/>
        <source>The password export is damaged.</source>
        <translation>Der Passwort-Export ist beschädigt.</translation>
    </message>
    <message>
        <location filename="../src/core/exportcrypto.cpp" line="144"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdPasswordFiles.cpp" line="154"/>
        <source>Wrong export password or damaged file.</source>
        <translation>Falsches Export-Passwort oder beschädigte Datei.</translation>
    </message>
</context>
<context>
    <name>filamentcheck</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="148"/>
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
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMagicClone.cpp" line="19"/>
        <source>Switch the field on</source>
        <translation>Feld einschalten</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMagicClone.cpp" line="19"/>
        <source>Switch the field off</source>
        <translation>Feld ausschalten</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMagicClone.cpp" line="37"/>
        <source>Unlock the card (Gen 1, command 40)</source>
        <translation>Karte entsperren (Gen 1, Befehl 40)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMagicClone.cpp" line="38"/>
        <source>Unlock the card (Gen 1, command 43)</source>
        <translation>Karte entsperren (Gen 1, Befehl 43)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMagicClone.cpp" line="52"/>
        <source>Block %1: start writing</source>
        <extracomment>%1 = block number</extracomment>
        <translation>Block %1: Schreiben beginnen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMagicClone.cpp" line="56"/>
        <source>Block %1: send the data</source>
        <extracomment>%1 = block number</extracomment>
        <translation>Block %1: Daten senden</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMagicClone.cpp" line="66"/>
        <source>Seal the card, step 1 of 2</source>
        <translation>Karte versiegeln, Schritt 1 von 2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMagicClone.cpp" line="68"/>
        <source>Seal the card, step 2 of 2</source>
        <translation>Karte versiegeln, Schritt 2 von 2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMagicClone.cpp" line="97"/>
        <source>Block 0: write UID %1</source>
        <extracomment>%1 = UID</extracomment>
        <translation>Block 0: UID %1 schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMagicClone.cpp" line="113"/>
        <source>Blocks %1 to %2: write and read back</source>
        <extracomment>%1 = first block, %2 = last block</extracomment>
        <translation>Blöcke %1 bis %2: schreiben und zurücklesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMagicClone.cpp" line="128"/>
        <source>Block %1: write (Gen 4)</source>
        <extracomment>%1 = block number</extracomment>
        <translation>Block %1: schreiben (Gen 4)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="402"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMagicClone.cpp" line="40"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMagicClone.cpp" line="155"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="139"/>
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
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="237"/>
        <source>The data does not fit on the MIFARE Classic tag: %1 bytes needed, %2 available.</source>
        <extracomment>%1 = needed bytes, %2 = available bytes</extracomment>
        <translation>Die Daten passen nicht auf das MIFARE-Classic-Tag: %1 Bytes nötig, %2 vorhanden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="307"/>
        <source>read A|B, write A|B (transport)</source>
        <translation>Lesen A|B, Schreiben A|B (Transportzustand)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="309"/>
        <source>read A|B, write never, decrement A|B (value block)</source>
        <translation>Lesen A|B, Schreiben nie, Verringern A|B (Wertblock)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="311"/>
        <source>read A|B, write never</source>
        <translation>Lesen A|B, Schreiben nie</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="313"/>
        <source>read B, write B</source>
        <translation>Lesen B, Schreiben B</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="315"/>
        <source>read A|B, write B</source>
        <translation>Lesen A|B, Schreiben B</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="317"/>
        <source>read B, write never</source>
        <translation>Lesen B, Schreiben nie</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="319"/>
        <source>read A|B, write B, increment B, decrement A|B (value block)</source>
        <translation>Lesen A|B, Schreiben B, Erhöhen B, Verringern A|B (Wertblock)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="321"/>
        <source>read never, write never</source>
        <translation>Lesen nie, Schreiben nie</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="330"/>
        <source>key A write A; access bits read A, write never; key B read A, write A</source>
        <translation>Schlüssel A Schreiben A; Zugriffsbits Lesen A, Schreiben nie; Schlüssel B Lesen A, Schreiben A</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="332"/>
        <source>key A write A; access bits read A, write A; key B read A, write A (transport)</source>
        <translation>Schlüssel A Schreiben A; Zugriffsbits Lesen A, Schreiben A; Schlüssel B Lesen A, Schreiben A (Transportzustand)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="334"/>
        <source>keys never writable; access bits read A, write never; key B read A</source>
        <translation>Schlüssel nie beschreibbar; Zugriffsbits Lesen A, Schreiben nie; Schlüssel B Lesen A</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="336"/>
        <source>key A write B; access bits read A|B, write B; key B write B</source>
        <translation>Schlüssel A Schreiben B; Zugriffsbits Lesen A|B, Schreiben B; Schlüssel B Schreiben B</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="338"/>
        <source>key A write B; access bits read A|B, write never; key B write B</source>
        <translation>Schlüssel A Schreiben B; Zugriffsbits Lesen A|B, Schreiben nie; Schlüssel B Schreiben B</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="340"/>
        <source>keys never writable; access bits read A|B, write B</source>
        <translation>Schlüssel nie beschreibbar; Zugriffsbits Lesen A|B, Schreiben B</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="343"/>
        <source>keys and access bits never writable (locked for good)</source>
        <translation>Schlüssel und Zugriffsbits nie beschreibbar (dauerhaft gesperrt)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="377"/>
        <source>NDEF needs a MIFARE Classic 1K or 4K tag.</source>
        <translation>NDEF braucht ein MIFARE-Classic-1K- oder -4K-Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="382"/>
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
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscNtag.cpp" line="95"/>
        <source>The tag is locked (read-only) and cannot be written.</source>
        <translation>Das Tag ist gesperrt (nur lesbar) und lässt sich nicht beschreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscNtag.cpp" line="100"/>
        <source>Unsupported NDEF version in the capability container (%1).</source>
        <translation>Nicht unterstützte NDEF-Version im Capability Container (%1).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscNtag.cpp" line="109"/>
        <source>The tag is not NDEF formatted (capability container %1).</source>
        <translation>Das Tag ist nicht NDEF-formatiert (Capability Container %1).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscNtag.cpp" line="116"/>
        <source>The data does not fit on the %1: %2 bytes needed, %3 available.</source>
        <extracomment>%1 = tag type, %2 = needed bytes, %3 = available bytes</extracomment>
        <translation>Die Daten passen nicht auf das %1: %2 Bytes nötig, %3 vorhanden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscNtag.cpp" line="140"/>
        <source>none</source>
        <translation>keiner</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscNtag.cpp" line="142"/>
        <source>locked (read-only)</source>
        <translation>gesperrt (nur lesbar)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscNtag.cpp" line="145"/>
        <source>password for reading and writing (from page %1)</source>
        <translation>Passwort für Lesen und Schreiben (ab Seite %1)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscNtag.cpp" line="146"/>
        <source>password for writing (from page %1)</source>
        <translation>Passwort für Schreiben (ab Seite %1)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscNtag.cpp" line="148"/>
        <source>%1, UID %2, NDEF memory %3 bytes, protection: %4</source>
        <extracomment>%1 = type, %2 = UID, %3 = bytes, %4 = protection</extracomment>
        <translation>%1, UID %2, NDEF-Speicher %3 Bytes, Schutz: %4</translation>
    </message>
</context>
<context>
    <name>openspool</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="215"/>
        <source>Brand is missing.</source>
        <translation>Marke fehlt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="217"/>
        <source>Filament type is missing.</source>
        <translation>Filamenttyp fehlt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="220"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="74"/>
        <source>Color code must have 6 hex digits (RRGGBB, e.g. FF8800).</source>
        <translation>Der Farbcode braucht 6 Hex-Ziffern (RRGGBB, z. B. FF8800).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="222"/>
        <source>Nozzle temperatures must satisfy 0 &lt; min &lt;= max &lt;= %1 °C.</source>
        <translation>Für die Düsentemperaturen muss gelten: 0 &lt; min &lt;= max &lt;= %1 °C.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="224"/>
        <source>Weight must be a positive whole number (grams).</source>
        <translation>Das Gewicht muss eine positive ganze Zahl sein (Gramm).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="227"/>
        <source>Diameter must be a positive number (mm).</source>
        <translation>Der Durchmesser muss eine positive Zahl sein (mm).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="290"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="339"/>
        <source>This is not an OpenSpool tag.</source>
        <translation>Das ist kein OpenSpool-Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="326"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="334"/>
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
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="235"/>
        <source>a color as #RRGGBB or #RRGGBBAA</source>
        <translation>eine Farbe als #RRGGBB oder #RRGGBBAA</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="242"/>
        <source>three numbers [L*, a*, b*]</source>
        <translation>drei Zahlen [L*, a*, b*]</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="245"/>
        <source>L* from 0 to 100, a* and b* from -150 to 150</source>
        <translation>L* von 0 bis 100, a* und b* von -150 bis 150</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="254"/>
        <source>a UUID</source>
        <translation>eine UUID</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="259"/>
        <source>true or false</source>
        <translation>true oder false</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="792"/>
        <source>OmniSpool cannot read tags of this size.</source>
        <translation>OmniSpool kann Tags dieser Größe nicht lesen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="793"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="801"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="843"/>
        <source>The tag holds no OpenPrintTag data.</source>
        <translation>Das Tag enthält keine OpenPrintTag-Daten.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="830"/>
        <source>OmniSpool cannot read this OpenPrintTag data (split record).</source>
        <translation>OmniSpool kann diese OpenPrintTag-Daten nicht lesen (geteilter Eintrag).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="1012"/>
        <source>Too much data: %1 bytes, at most %2 are possible.</source>
        <extracomment>%1 = bytes needed, %2 = bytes possible</extracomment>
        <translation>Zu viele Daten: %1 Bytes, höchstens %2 sind möglich.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="1018"/>
        <source>The data does not fit on this tag: %1 bytes needed, %2 available.</source>
        <extracomment>%1 = bytes needed, %2 = bytes on the tag</extracomment>
        <translation>Die Daten passen nicht auf dieses Tag: %1 Bytes nötig, %2 vorhanden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="615"/>
        <source>unknown_fields.%1.%2</source>
        <extracomment>%1 = region, %2 = key in hex</extracomment>
        <translation>unknown_fields.%1.%2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="622"/>
        <source>%1: the key is not one CBOR item in hex.</source>
        <translation>%1: der Schlüssel ist kein einzelnes CBOR-Element in Hex.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="626"/>
        <source>%1: the value is not one CBOR item in hex.</source>
        <translation>%1: der Wert ist kein einzelnes CBOR-Element in Hex.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="635"/>
        <source>Unknown field %1.%2.</source>
        <extracomment>%1 = region, %2 = field</extracomment>
        <translation>Unbekanntes Feld %1.%2.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="432"/>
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
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="378"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="395"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="821"/>
        <source>The OpenPrintTag data on the tag is damaged.</source>
        <translation>Die OpenPrintTag-Daten auf dem Tag sind beschädigt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="699"/>
        <source>%1 must be greater than 0.</source>
        <extracomment>%1 = field</extracomment>
        <translation>%1 muss größer als 0 sein.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="700"/>
        <source>%1 must not be negative.</source>
        <translation>%1 darf nicht negativ sein.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="763"/>
        <source>Tag %1 is set, but the tag %2 it implies is not.</source>
        <extracomment>%1, %2 = material tags</extracomment>
        <translation>Tag %1 ist gesetzt, der daraus folgende Tag %2 aber nicht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="903"/>
        <source>Invalid tag size %1.</source>
        <translation>Ungültige Tag-Größe %1.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="918"/>
        <source>The tag is too small for OpenPrintTag.</source>
        <translation>Das Tag ist zu klein für OpenPrintTag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="928"/>
        <source>Unable to fill the NDEF message for tag size %1.</source>
        <translation>Die NDEF-Nachricht lässt sich für die Tag-Größe %1 nicht füllen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="958"/>
        <source>NDEF message size %1, expected %2.</source>
        <translation>NDEF-Nachricht hat %1 Bytes, erwartet %2.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="1007"/>
        <source>The tag has no %1 region.</source>
        <translation>Das Tag hat keinen %1-Bereich.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="179"/>
        <source>No tag identified.</source>
        <translation>Kein Tag erkannt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="183"/>
        <source>OpenPrintTag needs an NFC-V tag (ISO 15693).</source>
        <translation>OpenPrintTag braucht ein NFC-V-Tag (ISO 15693).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="188"/>
        <source>The memory of the tag could not be read.</source>
        <translation>Der Speicher des Tags konnte nicht gelesen werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="228"/>
        <source>The field material_class is required.</source>
        <translation>Das Feld material_class ist Pflicht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="237"/>
        <source>Recommended fields missing: %1.</source>
        <extracomment>%1 = field names</extracomment>
        <translation>Empfohlene Felder fehlen: %1.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="265"/>
        <source>The tag is too small for OpenPrintTag (%1 bytes of user memory).</source>
        <extracomment>%1 = bytes</extracomment>
        <translation>Das Tag ist zu klein für OpenPrintTag (%1 Bytes Nutzerspeicher).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="297"/>
        <source>Blocks that cannot be written: %1. %2</source>
        <extracomment>%1 = block list, %2 = first reason</extracomment>
        <translation>Nicht beschreibbare Blöcke: %1. %2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="322"/>
        <source>Only ICODE SLIX2 tags can be protected.</source>
        <translation>Nur ICODE-SLIX2-Tags lassen sich schützen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="323"/>
        <source>OmniSpool cannot protect this tag: its data is laid out differently. Reset it first.</source>
        <translation>OmniSpool kann das Tag nicht schützen: Seine Daten sind anders angeordnet. Setze es zuerst zurück.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="325"/>
        <source>The protection of this tag can never be changed again.</source>
        <translation>Der Schutz dieses Tags lässt sich nie mehr ändern.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="372"/>
        <source>The page protection does not end where the aux region starts.</source>
        <translation>Der Seitenschutz endet nicht dort, wo der aux-Bereich beginnt.</translation>
    </message>
</context>
<context>
    <name>taganalysis</name>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="35"/>
        <source>per sector</source>
        <translation>je Sektor</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="55"/>
        <source>invalid</source>
        <translation>ungültig</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="62"/>
        <source>block %1: %2</source>
        <translation>Block %1: %2</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="65"/>
        <source>data: %1</source>
        <translation>Daten: %1</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="66"/>
        <source>trailer: %1</source>
        <translation>Trailer: %1</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="82"/>
        <source>no known key fits</source>
        <translation>kein bekannter Schlüssel passt</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="86"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagAnalysis.cpp" line="270"/>
        <source>unknown</source>
        <translation>unbekannt</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="93"/>
        <source>Sector</source>
        <translation>Sektor</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="93"/>
        <source>Key A</source>
        <translation>Schlüssel A</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="93"/>
        <source>Key B</source>
        <translation>Schlüssel B</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="93"/>
        <source>Access bits</source>
        <translation>Zugriffsbits</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="113"/>
        <source>Access bits:</source>
        <translation>Zugriffsbits:</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagAnalysis.cpp" line="115"/>
        <source>certified</source>
        <translation>zertifiziert</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagAnalysis.cpp" line="117"/>
        <source>signature of another tag</source>
        <translation>Signatur eines anderen Tags</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagAnalysis.cpp" line="272"/>
        <source>empty</source>
        <translation>leer</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagAnalysis.cpp" line="276"/>
        <source>other NDEF data</source>
        <translation>andere NDEF-Daten</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagAnalysis.cpp" line="280"/>
        <source>partly in the transport state</source>
        <translation>teilweise im Transportzustand</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="201"/>
        <source>No tag identified.</source>
        <translation>Kein Tag erkannt.</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="201"/>
        <location filename="../src/core/taganalysis.cpp" line="202"/>
        <source>Chip:</source>
        <translation>Chip:</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="207"/>
        <source>Magic:</source>
        <translation>Magic:</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="211"/>
        <source>Content:</source>
        <translation>Inhalt:</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="216"/>
        <source>Sectors:</source>
        <translation>Sektoren:</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="216"/>
        <source>%1 of %2 open with known keys</source>
        <translation>%1 von %2 mit bekannten Schlüsseln geöffnet</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="219"/>
        <location filename="../src/core/taganalysis.cpp" line="276"/>
        <source>Block 0:</source>
        <extracomment>%1 = SAK, %2 = ATQA, both hex</extracomment>
        <translation>Block 0:</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="221"/>
        <source>writable (magic card)</source>
        <translation>beschreibbar (Magic-Karte)</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="229"/>
        <location filename="../src/core/taganalysis.cpp" line="230"/>
        <location filename="../src/core/taganalysis.cpp" line="243"/>
        <location filename="../src/core/taganalysis.cpp" line="251"/>
        <location filename="../src/core/taganalysis.cpp" line="281"/>
        <source>Memory:</source>
        <translation>Speicher:</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="232"/>
        <location filename="../src/core/taganalysis.cpp" line="271"/>
        <source>Password:</source>
        <translation>Passwort:</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="233"/>
        <source>set, not known to OmniSpool</source>
        <translation>gesetzt, OmniSpool nicht bekannt</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="235"/>
        <source>set, the factory password fits</source>
        <translation>gesetzt, das Auslieferungspasswort passt</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="236"/>
        <source>set, the stored password fits</source>
        <translation>gesetzt, das gespeicherte Passwort passt</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="239"/>
        <source>CC:</source>
        <translation>CC:</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="239"/>
        <source>%1, delivered as %2</source>
        <translation>%1, ausgeliefert als %2</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="243"/>
        <source>The memory could not be read.</source>
        <translation>Der Speicher konnte nicht gelesen werden.</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="244"/>
        <source>%1 blocks of %2 bytes</source>
        <translation>%1 Blöcke mit je %2 Bytes</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="247"/>
        <source>Locked: %1</source>
        <extracomment>%1 = block list</extracomment>
        <translation>Gesperrt: %1</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="250"/>
        <source>Not readable: %1</source>
        <extracomment>%1 = block list</extracomment>
        <translation>Nicht lesbar: %1</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="260"/>
        <source>blocks %1: read and write need a password</source>
        <extracomment>%1 = block range</extracomment>
        <translation>Blöcke %1: Lesen und Schreiben brauchen ein Passwort</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="261"/>
        <source>blocks %1: writing needs a password</source>
        <translation>Blöcke %1: Schreiben braucht ein Passwort</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="268"/>
        <source>none</source>
        <translation>keines</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="270"/>
        <source>locked for good</source>
        <translation>dauerhaft festgelegt</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="277"/>
        <source>SAK %1 and ATQA %2 make this MIFARE Classic magic tag claim another type, so readers no longer treat it as MIFARE Classic.</source>
        <translation>SAK %1 und ATQA %2 lassen dieses MIFARE-Classic-Magic-Tag einen anderen Typ melden; Reader behandeln es deshalb nicht mehr als MIFARE Classic.</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="300"/>
        <source>Tag %1</source>
        <translation>Tag %1</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="229"/>
        <source>NTAG memory could not be read.</source>
        <translation>Der NTAG-Speicher konnte nicht gelesen werden.</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="223"/>
        <source>not writable (original chip, sealed or write-once card; a used Gen 2 tag only after a reset)</source>
        <translation>nicht beschreibbar (Original-Chip, versiegelte oder einmal beschreibbare Karte; ein benutztes Gen-2-Tag erst nach dem Zurücksetzen)</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="225"/>
        <source>not checked (needs a reader chip that can test it and a known key A of sector 0)</source>
        <translation>nicht geprüft (braucht einen Reader-Chip, der das prüfen kann, und einen bekannten Schlüssel A von Sektor 0)</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="281"/>
        <source>Analysis of the memory is implemented for MIFARE Classic and NTAG213/215/216.</source>
        <translation>Die Analyse des Speichers ist für MIFARE Classic und NTAG213/215/216 umgesetzt.</translation>
    </message>
</context>
<context>
    <name>tagclone</name>
    <message>
        <location filename="../src/core/tagclone.cpp" line="84"/>
        <location filename="../src/core/tagclone.cpp" line="140"/>
        <source>no known key fits.</source>
        <translation>Kein bekannter Schlüssel passt.</translation>
    </message>
    <message>
        <location filename="../src/core/tagclone.cpp" line="86"/>
        <source>key A does not read the data.</source>
        <translation>Schlüssel A liest die Daten nicht.</translation>
    </message>
    <message>
        <location filename="../src/core/tagclone.cpp" line="88"/>
        <source>key B is not known (a tag never returns it); the clone gets 000000000000.</source>
        <translation>Schlüssel B ist nicht bekannt (ein Tag gibt ihn nie heraus); der Klon bekommt 000000000000.</translation>
    </message>
    <message>
        <location filename="../src/core/tagclone.cpp" line="91"/>
        <source>locked for good; the clone stays writable.</source>
        <translation>Dauerhaft gesperrt; der Klon bleibt beschreibbar.</translation>
    </message>
    <message>
        <location filename="../src/core/tagclone.cpp" line="98"/>
        <location filename="../src/core/tagclone.cpp" line="238"/>
        <source>The tag could not be read, not even with the saved passwords.</source>
        <translation>Das Tag ließ sich nicht lesen, auch nicht mit den gespeicherten Passwörtern.</translation>
    </message>
    <message>
        <location filename="../src/core/tagclone.cpp" line="104"/>
        <source>The password protection is not copied (a tag never returns its password).</source>
        <translation>Der Passwortschutz kommt nicht mit (ein Tag gibt sein Passwort nie heraus).</translation>
    </message>
    <message>
        <location filename="../src/core/tagclone.cpp" line="106"/>
        <source>The tag is locked for good; the clone stays writable.</source>
        <translation>Das Tag ist dauerhaft gesperrt; der Klon bleibt beschreibbar.</translation>
    </message>
    <message>
        <location filename="../src/core/tagclone.cpp" line="114"/>
        <location filename="../src/core/tagclone.cpp" line="306"/>
        <source>The memory of the tag could not be read.</source>
        <translation>Der Speicher des Tags konnte nicht gelesen werden.</translation>
    </message>
    <message>
        <location filename="../src/core/tagclone.cpp" line="117"/>
        <source>Blocks not readable (password protection): %1.</source>
        <extracomment>%1 = block list</extracomment>
        <translation>Nicht lesbare Blöcke (Passwortschutz): %1.</translation>
    </message>
    <message>
        <location filename="../src/core/tagclone.cpp" line="119"/>
        <source>Blocks are locked for good; the clone stays writable.</source>
        <translation>Blöcke sind dauerhaft gesperrt; der Klon bleibt beschreibbar.</translation>
    </message>
    <message>
        <location filename="../src/core/tagclone.cpp" line="143"/>
        <source>the access bits could not be read.</source>
        <translation>Die Zugriffsbits ließen sich nicht lesen.</translation>
    </message>
    <message>
        <location filename="../src/core/tagclone.cpp" line="160"/>
        <source>locked for good.</source>
        <translation>Dauerhaft gesperrt.</translation>
    </message>
    <message>
        <location filename="../src/core/tagclone.cpp" line="162"/>
        <source>key B is needed and not known (a tag never returns it).</source>
        <translation>Schlüssel B wird gebraucht und ist nicht bekannt (ein Tag gibt ihn nie heraus).</translation>
    </message>
    <message>
        <location filename="../src/core/tagclone.cpp" line="163"/>
        <source>the access bits do not allow writing.</source>
        <translation>Die Zugriffsbits erlauben kein Schreiben.</translation>
    </message>
    <message>
        <location filename="../src/core/tagclone.cpp" line="181"/>
        <source>Block 0: write UID %1</source>
        <translation>Block 0: UID %1 schreiben</translation>
    </message>
    <message>
        <location filename="../src/core/tagclone.cpp" line="191"/>
        <source>Write sector %1</source>
        <translation>Sektor %1 schreiben</translation>
    </message>
    <message>
        <location filename="../src/core/tagclone.cpp" line="250"/>
        <source>The content does not fit on the %1: %2 bytes needed, %3 available.</source>
        <extracomment>%1 = tag type, %2 = needed bytes, %3 = available bytes</extracomment>
        <translation>Der Inhalt passt nicht auf das %1: %2 Byte nötig, %3 vorhanden.</translation>
    </message>
    <message>
        <location filename="../src/core/tagclone.cpp" line="260"/>
        <source>The capability container %1 cannot be changed any more.</source>
        <extracomment>%1 = capability container, hex</extracomment>
        <translation>Der Capability Container %1 lässt sich nicht mehr ändern.</translation>
    </message>
    <message>
        <location filename="../src/core/tagclone.cpp" line="266"/>
        <source>The tag is locked for good.</source>
        <translation>Das Tag ist dauerhaft gesperrt.</translation>
    </message>
    <message>
        <location filename="../src/core/tagclone.cpp" line="280"/>
        <source>A password protects the tag, and OmniSpool does not know it.</source>
        <translation>Ein Passwort schützt das Tag, und OmniSpool kennt es nicht.</translation>
    </message>
    <message>
        <location filename="../src/core/tagclone.cpp" line="298"/>
        <source>Write the NTAG memory</source>
        <translation>NTAG-Speicher schreiben</translation>
    </message>
    <message>
        <location filename="../src/core/tagclone.cpp" line="311"/>
        <source>The clone needs %1 blocks of %2 bytes; this tag has %3 blocks of %4 bytes.</source>
        <extracomment>%1, %3 = blocks, %2, %4 = bytes per block</extracomment>
        <translation>Der Klon braucht %1 Blöcke zu %2 Byte; dieses Tag hat %3 Blöcke zu %4 Byte.</translation>
    </message>
    <message>
        <location filename="../src/core/tagclone.cpp" line="337"/>
        <source>Write block %1</source>
        <translation>Block %1 schreiben</translation>
    </message>
    <message>
        <location filename="../src/core/tagclone.cpp" line="341"/>
        <source>Blocks that cannot be written: %1. %2</source>
        <extracomment>%1 = block list, %2 = first reason</extracomment>
        <translation>Nicht beschreibbare Blöcke: %1. %2</translation>
    </message>
    <message>
        <location filename="../src/core/tagclone.cpp" line="364"/>
        <source>Only MIFARE Classic, NTAG213/215/216 and NFC-V tags can be cloned.</source>
        <translation>Nur MIFARE-Classic-, NTAG213/215/216- und NFC-V-Tags lassen sich klonen.</translation>
    </message>
    <message>
        <location filename="../src/core/tagclone.cpp" line="374"/>
        <source>No tag identified.</source>
        <translation>Kein Tag erkannt.</translation>
    </message>
    <message>
        <location filename="../src/core/tagclone.cpp" line="380"/>
        <source>A clone of a %1 needs the same kind of tag, not a %2.</source>
        <extracomment>%1 = chip that was read, %2 = chip on the reader</extracomment>
        <translation>Ein Klon von %1 braucht ein Tag derselben Art, nicht %2.</translation>
    </message>
</context>
<context>
    <name>tagid</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="140"/>
        <source>NTAG (unknown size)</source>
        <translation>NTAG (unbekannte Größe)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="141"/>
        <source> (7-byte UID)</source>
        <translation> (7-Byte-UID)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="154"/>
        <source>Unknown tag (SAK %1)</source>
        <translation>Unbekanntes Tag (SAK %1)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="202"/>
        <source>%1, UID %2, DSFID %3</source>
        <extracomment>%1 = chip, %2 = UID, %3 = DSFID</extracomment>
        <translation>%1, UID %2, DSFID %3</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="207"/>
        <source>, AFI %1</source>
        <translation>, AFI %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="210"/>
        <source>, %1 blocks of %2 bytes</source>
        <translation>, %1 Blöcke mit je %2 Bytes</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="216"/>
        <source>%1, UID %2, ATQA %3, SAK %4</source>
        <extracomment>%1 = chip, %2 = UID, %3 = ATQA, %4 = SAK</extracomment>
        <translation>%1, UID %2, ATQA %3, SAK %4</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="221"/>
        <source>, ATS %1</source>
        <translation>, ATS %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="237"/>
        <source>Magic card features not checked (the reader cannot probe).</source>
        <translation>Magic-Eigenschaften nicht geprüft (der Reader kann nicht prüfen).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="239"/>
        <source>No magic card features found.</source>
        <translation>Keine Magic-Eigenschaften gefunden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="243"/>
        <source>Gen 1a: UID changeable through the backdoor commands 40/43.</source>
        <translation>Gen 1a: UID über die Hintertür-Befehle 40/43 änderbar.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="245"/>
        <source>Gen 1b: backdoor command 40 without 43.</source>
        <translation>Gen 1b: Hintertür-Befehl 40 ohne 43.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="247"/>
        <source>USCUID/UFUID: configuration readable through the backdoor (sealable).</source>
        <translation>USCUID/UFUID: Konfiguration über die Hintertür lesbar (versiegelbar).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="249"/>
        <source>GDM: magic authentication (command 80).</source>
        <translation>GDM: Magic-Authentifizierung (Befehl 80).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="251"/>
        <source>Gen 2 (CUID): block 0 writable with normal write commands.</source>
        <translation>Gen 2 (CUID): Block 0 mit normalen Schreibbefehlen beschreibbar.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="253"/>
        <source>FUID: UID can be written once and is not written yet (AA55C396).</source>
        <translation>FUID: UID einmal beschreibbar und noch nicht beschrieben (AA55C396).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="255"/>
        <source>Gen 3: block 0 readable without authentication (APDU commands).</source>
        <translation>Gen 3: Block 0 ohne Authentifizierung lesbar (APDU-Befehle).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="257"/>
        <source>Gen 4 GTU (Ultimate): CF commands with the default password.</source>
        <translation>Gen 4 GTU (Ultimate): CF-Befehle mit dem Standardpasswort.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="259"/>
        <source>Magic NTAG21x: hidden configuration pages (F0h).</source>
        <translation>Magic-NTAG21x: versteckte Konfigurationsseiten (F0h).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="261"/>
        <source>%1 (unknown feature).</source>
        <translation>%1 (unbekannte Eigenschaft).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="278"/>
        <source>Bambu Lab: read original</source>
        <translation>Bambu Lab: Original lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="280"/>
        <source>Bambu Lab: clone target</source>
        <translation>Bambu Lab: Klon-Ziel</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="293"/>
        <source>A Bambu Lab clone needs a MIFARE Classic 1K card.</source>
        <translation>Ein Bambu-Lab-Klon braucht eine MIFARE-Classic-1K-Karte.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="295"/>
        <source>A Bambu Lab clone needs a card with a 4-byte UID.</source>
        <translation>Ein Bambu-Lab-Klon braucht eine Karte mit 4-Byte-UID.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="313"/>
        <source>The UID of this tag cannot be changed at the moment. If it is a Gen 2 tag (CUID), reset it first.</source>
        <translation>Die UID dieses Tags lässt sich im Moment nicht ändern. Wenn es ein Gen-2-Tag (CUID) ist, setze es zuerst zurück.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="347"/>
        <source>OpenSpool needs a MIFARE Classic tag with 1K or 4K</source>
        <translation>OpenSpool braucht ein MIFARE-Classic-Tag mit 1K oder 4K</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="123"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="134"/>
        <source>%1 clone</source>
        <extracomment>%1 = NTAG model or ICODE SLIX2</extracomment>
        <translation>%1 (Klon)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="131"/>
        <source>%1 compatible</source>
        <extracomment>%1 = NTAG model</extracomment>
        <translation>%1-kompatibel</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="153"/>
        <source>MIFARE Ultralight, Ultralight C or NTAG203</source>
        <translation>MIFARE Ultralight, Ultralight C oder NTAG203</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="229"/>
        <source>Not an NXP original: the tag may behave differently.</source>
        <translation>Kein NXP-Original: Das Tag kann sich anders verhalten.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="307"/>
        <source>The AMS rejects Gen 1 tags.</source>
        <translation>Das AMS lehnt Gen-1-Tags ab.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="310"/>
        <source>OmniSpool cannot write Gen 3 tags.</source>
        <translation>OmniSpool kann Gen-3-Tags nicht beschreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="312"/>
        <source>OmniSpool cannot write GDM tags.</source>
        <translation>OmniSpool kann GDM-Tags nicht beschreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="323"/>
        <source>links the UID only, nothing is written onto the tag</source>
        <translation>verknüpft nur die UID, auf das Tag wird nichts geschrieben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="329"/>
        <source>NDEF on NTAG213, only if the data fits (144 bytes)</source>
        <translation>NDEF auf NTAG213, nur wenn die Daten passen (144 Bytes)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="330"/>
        <source>NDEF on %1</source>
        <translation>NDEF auf %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="332"/>
        <source>; magic NTAG: whether it behaves like a genuine NTAG is not tested</source>
        <translation>; Magic-NTAG: ob es sich wie ein echtes NTAG verhält, ist nicht getestet</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="335"/>
        <source>; not an NXP original, may behave differently</source>
        <translation>; kein NXP-Original, verhält sich womöglich anders</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="340"/>
        <source>NDEF on MIFARE Classic (NXP AN1304); of the known readers only OpenSpool&apos;s ESPHome firmware reads it</source>
        <translation>NDEF auf MIFARE Classic (NXP AN1304); von den bekannten Readern liest das nur die ESPHome-Firmware von OpenSpool</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="343"/>
        <source>; with a 7-byte UID only if built with ESPHome 2026.10.0 or newer</source>
        <translation>; mit 7-Byte-UID nur, wenn mit ESPHome 2026.10.0 oder neuer gebaut</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="349"/>
        <source>needs an NTAG21x or a MIFARE Classic 1K/4K tag</source>
        <translation>braucht ein NTAG21x- oder MIFARE-Classic-1K/4K-Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="351"/>
        <source>other NFC Forum Type 2 tags are planned (ROADMAP)</source>
        <translation>andere NFC-Forum-Type-2-Tags sind geplant (ROADMAP)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="353"/>
        <source>unknown chip</source>
        <translation>unbekannter Chip</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="359"/>
        <source>needs an ISO 15693 (NFC-V) tag such as ICODE SLIX2</source>
        <translation>braucht ein ISO-15693-Tag (NFC-V) wie ICODE SLIX2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="362"/>
        <source>NDEF on ICODE SLIX2, with password protection or lock if wanted</source>
        <translation>NDEF auf ICODE SLIX2, auf Wunsch mit Passwortschutz oder Sperre</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="364"/>
        <source>NDEF on NFC-V; protection only on ICODE SLIX2</source>
        <translation>NDEF auf NFC-V; Schutz nur auf ICODE SLIX2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="369"/>
        <source>needs an NTAG213, NTAG215 or NTAG216</source>
        <translation>braucht ein NTAG213, NTAG215 oder NTAG216</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="373"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="438"/>
        <source>only genuine Bambu Lab tags (keys derived from the UID)</source>
        <translation>nur echte Bambu-Lab-Tags (Schlüssel aus der UID abgeleitet)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="375"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="428"/>
        <source>Bambu Lab tags are MIFARE Classic 1K</source>
        <translation>Bambu-Lab-Tags sind MIFARE Classic 1K</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="381"/>
        <source>No magic tag found. A used Gen 2 tag (CUID) is only recognized when a clone is written.</source>
        <translation>Kein Magic-Tag erkannt. Ein benutztes Gen-2-Tag (CUID) wird erst beim Schreiben eines Klons erkannt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="387"/>
        <source>not checked; writing fails safely if the UID cannot be changed</source>
        <translation>nicht geprüft; das Schreiben scheitert gefahrlos, wenn sich die UID nicht ändern lässt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="391"/>
        <source>Gen 2 (CUID): the AMS can make the tag unusable</source>
        <translation>Gen 2 (CUID): das AMS kann das Tag unbrauchbar machen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="394"/>
        <source>FUID: the UID can be written only once</source>
        <translation>FUID: Die UID lässt sich nur einmal schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="398"/>
        <source>UFUID/USCUID: written through the backdoor, then sealed for good</source>
        <translation>UFUID/USCUID: über die Hintertür geschrieben, dann dauerhaft versiegelt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="402"/>
        <source>Gen 4 GTU: written through the backdoor with the default password</source>
        <translation>Gen 4 GTU: über die Hintertür mit dem Standardpasswort geschrieben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="74"/>
        <source>The UID of this tag cannot be changed.</source>
        <translation>Die UID dieses Tags lässt sich nicht ändern.</translation>
    </message>
</context>
<context>
    <name>tagkeys</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagKeys.cpp" line="101"/>
        <source>transport</source>
        <translation>Transport</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagKeys.cpp" line="103"/>
        <source>MAD</source>
        <translation>MAD</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagKeys.cpp" line="105"/>
        <source>NDEF</source>
        <translation>NDEF</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagKeys.cpp" line="107"/>
        <source>Bambu</source>
        <translation>Bambu</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagKeys.cpp" line="109"/>
        <source>dump</source>
        <translation>Dump</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagKeys.cpp" line="111"/>
        <source>zero</source>
        <translation>Null</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagKeys.cpp" line="113"/>
        <source>password</source>
        <translation>Passwort</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagKeys.cpp" line="115"/>
        <source>readable</source>
        <translation>lesbar</translation>
    </message>
</context>
<context>
    <name>tagreport</name>
    <message>
        <location filename="../src/core/tagreport.cpp" line="172"/>
        <source>Modes:</source>
        <translation>Betriebsarten:</translation>
    </message>
    <message>
        <location filename="../src/core/tagreport.cpp" line="178"/>
        <source>  %1: %2 (%3)</source>
        <extracomment>%1 = mode, %2 = possible or not, %3 = note</extracomment>
        <translation>  %1: %2 (%3)</translation>
    </message>
    <message>
        <location filename="../src/core/tagreport.cpp" line="174"/>
        <source>possible</source>
        <translation>möglich</translation>
    </message>
    <message>
        <location filename="../src/core/tagreport.cpp" line="174"/>
        <source>not possible</source>
        <translation>nicht möglich</translation>
    </message>
    <message>
        <location filename="../src/core/tagreport.cpp" line="242"/>
        <source>Scan of tag UID %1, type %2:</source>
        <translation>Scan von Tag UID %1, Typ %2:</translation>
    </message>
    <message>
        <location filename="../src/core/tagreport.cpp" line="248"/>
        <source>  Sector %1: key %2 (%3), read: %4, write: %5</source>
        <translation>  Sektor %1: Schlüssel %2 (%3), Lesen: %4, Schreiben: %5</translation>
    </message>
    <message>
        <location filename="../src/core/tagreport.cpp" line="252"/>
        <location filename="../src/core/tagreport.cpp" line="253"/>
        <source>yes</source>
        <translation>ja</translation>
    </message>
    <message>
        <location filename="../src/core/tagreport.cpp" line="252"/>
        <location filename="../src/core/tagreport.cpp" line="253"/>
        <source>NO</source>
        <translation>NEIN</translation>
    </message>
    <message>
        <location filename="../src/core/tagreport.cpp" line="255"/>
        <source>%1 of %2 sectors writable.</source>
        <translation>%1 von %2 Sektoren beschreibbar.</translation>
    </message>
    <message>
        <location filename="../src/core/tagreport.cpp" line="290"/>
        <source>  Capability container: %1</source>
        <translation>  Capability Container: %1</translation>
    </message>
    <message>
        <location filename="../src/core/tagreport.cpp" line="291"/>
        <source>  Lock bytes (static, dynamic): %1</source>
        <translation>  Sperrbytes (statisch, dynamisch): %1</translation>
    </message>
    <message>
        <location filename="../src/core/tagreport.cpp" line="293"/>
        <source>  AUTH0 %1, ACCESS %2 (PROT %3, CFGLCK %4, AUTHLIM %5)</source>
        <extracomment>ACCESS byte bits of the NTAG configuration (datasheet table 10)</extracomment>
        <translation>  AUTH0 %1, ACCESS %2 (PROT %3, CFGLCK %4, AUTHLIM %5)</translation>
    </message>
    <message>
        <location filename="../src/core/tagreport.cpp" line="330"/>
        <source>  The memory could not be read.</source>
        <translation>  Der Speicher konnte nicht gelesen werden.</translation>
    </message>
    <message>
        <location filename="../src/core/tagreport.cpp" line="336"/>
        <source>not readable</source>
        <translation>nicht lesbar</translation>
    </message>
    <message>
        <location filename="../src/core/tagreport.cpp" line="339"/>
        <source>(locked)</source>
        <translation>(gesperrt)</translation>
    </message>
    <message>
        <location filename="../src/core/tagreport.cpp" line="341"/>
        <source>(counter)</source>
        <translation>(Zähler)</translation>
    </message>
    <message>
        <location filename="../src/core/tagreport.cpp" line="489"/>
        <source>Bambu keys (key A) for UID %1:</source>
        <translation>Bambu-Schlüssel (Schlüssel A) für UID %1:</translation>
    </message>
    <message>
        <location filename="../src/core/tagreport.cpp" line="491"/>
        <source>  Sector %1: %2</source>
        <translation>  Sektor %1: %2</translation>
    </message>
</context>
<context>
    <name>tagreset</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="54"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="139"/>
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
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="98"/>
        <source>no known key fits.</source>
        <translation>Kein bekannter Schlüssel passt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="103"/>
        <source>the access bits could not be read.</source>
        <translation>Die Zugriffsbits ließen sich nicht lesen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="120"/>
        <source>the access bits can never be changed again (%1).</source>
        <extracomment>%1 = plain text of the access bits</extracomment>
        <translation>Die Zugriffsbits lassen sich nie mehr ändern (%1).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="125"/>
        <source>key B is needed and not known (a tag never returns it).</source>
        <translation>Schlüssel B wird gebraucht und ist nicht bekannt (ein Tag gibt ihn nie heraus).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="142"/>
        <source>If this is an original Bambu Lab tag or a clone on a FUID or UFUID tag, only its own dump can turn it back into a Bambu tag.</source>
        <translation>Ist das ein Original-Tag von Bambu Lab oder ein Klon auf einem FUID- oder UFUID-Tag, macht nur sein eigener Dump daraus wieder ein Bambu-Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="165"/>
        <source>A password protects the tag, and OmniSpool does not know it.</source>
        <translation>Ein Passwort schützt das Tag, und OmniSpool kennt es nicht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="165"/>
        <source>Unknown NTAG type %1.</source>
        <translation>Unbekannter NTAG-Typ %1.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="183"/>
        <source>This is a certified TigerTag+ of the manufacturer. Its signature cannot be restored.</source>
        <translation>Das ist ein zertifiziertes TigerTag+ des Herstellers. Seine Signatur lässt sich nicht wiederherstellen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="187"/>
        <source>The configuration is locked for good (CFGLCK) and stays.</source>
        <translation>Die Konfiguration ist dauerhaft gesperrt (CFGLCK) und bleibt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="202"/>
        <source>Capability container %1 stays (one-time programmable; delivered as %2).</source>
        <translation>Capability Container %1 bleibt (einmal programmierbar; ausgeliefert als %2).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="206"/>
        <source>ACCESS byte %1: counter and limit bits stay.</source>
        <translation>ACCESS-Byte %1: Zähler- und Limit-Bits bleiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="207"/>
        <source>UID, lock bits and the originality signature stay.</source>
        <translation>UID, Sperrbits und die Originalitätssignatur bleiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="246"/>
        <source>The reader cannot check for magic cards; OmniSpool repairs block 0 only after that check.</source>
        <translation>Der Reader kann Magic-Karten nicht prüfen; OmniSpool repariert Block 0 nur nach dieser Prüfung.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="67"/>
        <source>Block 0 accepts no writes with the known keys, or the tag did not answer the check; OmniSpool does not repair it.</source>
        <translation>Block 0 nimmt mit den bekannten Schlüsseln nichts an, oder das Tag hat auf die Prüfung nicht geantwortet; OmniSpool repariert ihn nicht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="152"/>
        <source>The tag could not be read.</source>
        <translation>Das Tag ließ sich nicht lesen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="158"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="157"/>
        <source>The tag is locked for good.</source>
        <translation>Das Tag ist dauerhaft gesperrt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="162"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="162"/>
        <source>The password of this tag can never be removed.</source>
        <translation>Das Passwort dieses Tags lässt sich nie mehr entfernen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="180"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="219"/>
        <source>Erases all data on the tag.</source>
        <translation>Löscht alle Daten auf dem Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="198"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="221"/>
        <source>Removes the password.</source>
        <translation>Entfernt das Passwort.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="251"/>
        <source>This kind of tag cannot be reset.</source>
        <translation>Diese Art von Tag lässt sich nicht zurücksetzen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="254"/>
        <source>No tag identified.</source>
        <translation>Kein Tag erkannt.</translation>
    </message>
    <message>
        <location filename="../src/core/tagreset.cpp" line="43"/>
        <location filename="../src/core/tagreset.cpp" line="44"/>
        <source>Reset:</source>
        <translation>Zurücksetzen:</translation>
    </message>
    <message>
        <location filename="../src/core/tagreset.cpp" line="43"/>
        <source>not possible</source>
        <translation>nicht möglich</translation>
    </message>
    <message>
        <location filename="../src/core/tagreset.cpp" line="44"/>
        <source>possible</source>
        <translation>möglich</translation>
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
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagAnalysis.cpp" line="309"/>
        <source>Sector %1: %2</source>
        <extracomment>%1 = sector list, %2 = reason</extracomment>
        <translation>Sektor %1: %2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagAnalysis.cpp" line="309"/>
        <source>Sectors %1: %2</source>
        <translation>Sektoren %1: %2</translation>
    </message>
    <message>
        <location filename="../src/core/writecheck.cpp" line="27"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="25"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="141"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="346"/>
        <source>No tag identified.</source>
        <translation>Kein Tag erkannt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="26"/>
        <source>OpenSpool needs an NTAG21x or a MIFARE Classic 1K/4K tag.</source>
        <translation>OpenSpool braucht ein NTAG21x oder ein MIFARE Classic 1K/4K.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="50"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="211"/>
        <source>The tag holds Bambu Lab data.</source>
        <translation>Das Tag enthält Bambu-Lab-Daten.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="55"/>
        <source>no known key fits.</source>
        <translation>Kein bekannter Schlüssel passt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="57"/>
        <source>neither blank nor NDEF formatted.</source>
        <translation>Weder leer noch NDEF-formatiert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="59"/>
        <source>locked for good (access bits %1).</source>
        <translation>Dauerhaft gesperrt (Zugriffsbits %1).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="160"/>
        <source>The tag has no password protection.</source>
        <translation>Das Tag hat keinen Passwortschutz.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="147"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="214"/>
        <source>The tag is locked for good.</source>
        <translation>Das Tag ist dauerhaft gesperrt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="383"/>
        <source>The tag does not tell whether a password protects it.</source>
        <translation>Das Tag verrät nicht, ob ein Passwort es schützt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="394"/>
        <source>Block %1 is protected by a password.</source>
        <translation>Block %1 ist durch ein Passwort geschützt.</translation>
    </message>
    <message>
        <location filename="../src/core/writecheck.cpp" line="29"/>
        <source>The sector scan needs a MIFARE Classic tag.</source>
        <translation>Der Sektor-Scan braucht ein MIFARE-Classic-Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="48"/>
        <source>OpenSpool needs a MIFARE Classic tag with 1K or 4K.</source>
        <translation>OpenSpool braucht ein MIFARE-Classic-Tag mit 1K oder 4K.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="117"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="145"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="201"/>
        <source>The tag could not be read, not even with the saved passwords.</source>
        <translation>Das Tag ließ sich nicht lesen, auch nicht mit den gespeicherten Passwörtern.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="31"/>
        <source>The protection of this tag can never be changed again.</source>
        <translation>Der Schutz dieses Tags lässt sich nie mehr ändern.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="143"/>
        <source>TigerTag needs an NTAG213, NTAG215 or NTAG216.</source>
        <translation>TigerTag braucht ein NTAG213, NTAG215 oder NTAG216.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="155"/>
        <source>TigerTag works without a password only. Reset the tag first.</source>
        <translation>TigerTag geht nur ohne Passwort. Setze das Tag zuerst zurück.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="216"/>
        <source>The directory of this tag has a key OmniSpool does not know, from an earlier password or another program. If you know the password, choose it and try again.</source>
        <translation>Das Verzeichnis dieses Tags hat einen Schlüssel, den OmniSpool nicht kennt, von einem früheren Passwort oder einem anderen Programm. Ist das Passwort bekannt, es auswählen und erneut versuchen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="87"/>
        <source>The tag is not empty; a clone needs an empty tag.</source>
        <translation>Das Tag ist nicht leer; ein Klon braucht ein leeres Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="41"/>
        <source>The tag is only partly formatted.</source>
        <translation>Das Tag ist nur teilweise formatiert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="80"/>
        <source>OmniSpool could not check whether the UID of this tag can be changed. Place the tag on the reader again and repeat.</source>
        <translation>OmniSpool konnte nicht prüfen, ob sich die UID dieses Tags ändern lässt. Lege das Tag erneut auf und versuche es noch einmal.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="348"/>
        <source>This needs an NFC-V tag (ISO 15693).</source>
        <translation>Das braucht ein NFC-V-Tag (ISO 15693).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="351"/>
        <source>The memory of the tag could not be read.</source>
        <translation>Der Speicher des Tags konnte nicht gelesen werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="354"/>
        <source>The tag has no block %1 (last block: %2).</source>
        <extracomment>%1 = block, %2 = last block of the tag</extracomment>
        <translation>Das Tag hat keinen Block %1 (letzter Block: %2).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="359"/>
        <source>Only blocks 0 to 255 can be written.</source>
        <translation>Nur die Blöcke 0 bis 255 lassen sich schreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="362"/>
        <source>A block of this tag has %2 bytes, not %1.</source>
        <extracomment>%1 = bytes given, %2 = bytes of a block</extracomment>
        <translation>Ein Block dieses Tags hat %2 Bytes, nicht %1.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="366"/>
        <source>Block 79 of an ICODE SLIX2 holds a counter, not data.</source>
        <translation>Block 79 eines ICODE SLIX2 enthält einen Zähler, keine Daten.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="369"/>
        <source>Block %1 is locked.</source>
        <translation>Block %1 ist gesperrt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="371"/>
        <source>Block %1 is not readable (password protection); the result could not be checked.</source>
        <translation>Block %1 ist nicht lesbar (Passwortschutz); das Ergebnis ließe sich nicht prüfen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="375"/>
        <source>The tag does not tell whether block %1 is locked.</source>
        <translation>Das Tag verrät nicht, ob Block %1 gesperrt ist.</translation>
    </message>
</context>
</TS>
