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
        <translation>Block 0 von Dump %1 beschreibt keinen MIFARE-Classic-Tag mit 4-Byte-UID (SAK %2, ATQA %3); ihn zu schreiben würde die Karte unbrauchbar machen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="173"/>
        <source>Detect card type</source>
        <translation>Kartentyp erkennen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="175"/>
        <source>Detecting the card type ...</source>
        <translation>Erkenne den Kartentyp …</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="403"/>
        <source>No or another tag is on the reader: sealing is not confirmed.</source>
        <translation>Auf dem Reader liegt kein oder ein anderer Tag: Die Versiegelung ist nicht bestätigt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="407"/>
        <source>The card still answers magic commands: sealing is not confirmed.</source>
        <translation>Die Karte antwortet noch auf Magic-Befehle: Die Versiegelung ist nicht bestätigt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="409"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdCloneMode.cpp" line="95"/>
        <source>OK: Bambu clone written, verified and sealed (UID %1).</source>
        <translation>OK: Bambu-Klon geschrieben, geprüft und versiegelt (UID %1).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="266"/>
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
        <translation>Block 0 des Dumps %1 hat ein falsches Prüfbyte (BCC); geschrieben würde er den Tag unbrauchbar machen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="116"/>
        <source>Dump %1 has invalid access bits in sector %2; written to a tag, they would block that sector for good.</source>
        <extracomment>%1 = UID, %2 = sector number</extracomment>
        <translation>Der Dump %1 hat ungültige Zugriffsbits in Sektor %2; auf ein Tag geschrieben, würden sie diesen Sektor dauerhaft sperren.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="271"/>
        <source>The %1 cannot check for magic cards yet; no clone is written.</source>
        <extracomment>%1 = reader chip, e.g. PN532</extracomment>
        <translation>Der %1 kann Magic-Karten noch nicht prüfen; es wird kein Klon geschrieben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="274"/>
        <source>The reader did not check for magic features; writing as on a Magic CUID Gen 2 card.</source>
        <translation>Der Reader hat keine Magic-Eigenschaften geprüft; es wird wie auf eine Magic-CUID-Gen-2-Karte geschrieben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="277"/>
        <source>Magic CUID Gen 2 card</source>
        <translation>Magic-CUID-Gen-2-Karte</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="278"/>
        <source>The AMS writes to block 0 of Gen 2 (CUID) cards and can make them unusable (Bambu Research Group RFID Tag Guide, issue #41). Gen 4, FUID and UFUID cards work.

Write the clone anyway?</source>
        <translation>Das AMS schreibt in Block 0 von Gen-2-Karten (CUID) und kann sie dadurch unbrauchbar machen (Bambu Research Group RFID Tag Guide, Issue #41). Gen-4-, FUID- und UFUID-Karten funktionieren.

Klon trotzdem schreiben?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="283"/>
        <source>FUID card</source>
        <translation>FUID-Karte</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="284"/>
        <source>A FUID card takes the UID only once. After this write the card keeps UID %1 for good.

Write the clone?</source>
        <translation>Eine FUID-Karte nimmt die UID nur einmal an. Nach diesem Schreiben behält die Karte UID %1 für immer.

Klon schreiben?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="291"/>
        <source>The reader cannot send the short frames a UFUID card needs.</source>
        <translation>Der Reader kann die kurzen Frames nicht senden, die eine UFUID-Karte braucht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="296"/>
        <source>UFUID card</source>
        <translation>UFUID-Karte</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="292"/>
        <source>The clone is written through the Gen 1 backdoor, read back and then the card is sealed: afterwards it no longer accepts magic commands, and its content and UID stay as written for good. The AMS ignores unsealed cards.

Write and seal?</source>
        <translation>Der Klon wird über die Gen-1-Hintertür geschrieben, zurückgelesen und danach wird die Karte versiegelt: Anschließend nimmt sie keine Magic-Befehle mehr an, Inhalt und UID bleiben für immer wie geschrieben. Das AMS ignoriert unversiegelte Karten.

Schreiben und versiegeln?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="325"/>
        <source>Write Bambu clone (UFUID)</source>
        <translation>Bambu-Klon schreiben (UFUID)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="327"/>
        <source>Writing a full clone of UID %1 onto the UFUID card ...</source>
        <translation>Schreibe einen Vollklon von UID %1 auf die UFUID-Karte …</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="333"/>
        <source>Write Bambu clone (Gen 4)</source>
        <translation>Bambu-Klon schreiben (Gen 4)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="335"/>
        <source>Writing a full clone of UID %1 onto the Gen 4 card ...</source>
        <translation>Schreibe einen Vollklon von UID %1 auf die Gen-4-Karte …</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="312"/>
        <source>Cancelled.</source>
        <translation>Abgebrochen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="342"/>
        <source>Write Bambu clone</source>
        <translation>Bambu-Klon schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="344"/>
        <source>Writing a full clone of UID %1 (including the UID) ...</source>
        <translation>Schreibe einen Vollklon von UID %1 (einschließlich UID) …</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="365"/>
        <source>Sealing failed: %1</source>
        <translation>Versiegeln fehlgeschlagen: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="373"/>
        <source>Writing the clone failed: %1</source>
        <translation>Schreiben des Klons fehlgeschlagen: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="366"/>
        <source>Check sealing</source>
        <translation>Versiegelung prüfen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="376"/>
        <source>Verify Bambu clone</source>
        <translation>Bambu-Klon prüfen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="378"/>
        <source>Reading the clone back ...</source>
        <translation>Lese den Klon zurück …</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="388"/>
        <source>Verification failed: the card does not read back as the dump.</source>
        <translation>Prüfung fehlgeschlagen: Die Karte liest sich nicht wie der Dump zurück.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="394"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdCloneMode.cpp" line="96"/>
        <source>OK: Bambu clone written and verified (UID %1).</source>
        <translation>OK: Bambu-Klon geschrieben und geprüft (UID %1).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="390"/>
        <source>Seal UFUID card</source>
        <translation>UFUID-Karte versiegeln</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="392"/>
        <source>Clone verified, sealing the UFUID card ...</source>
        <translation>Klon geprüft, versiegle die UFUID-Karte …</translation>
    </message>
    <message>
        <location filename="../src/core/bambuclone.cpp" line="99"/>
        <source>Connect to the reader first.</source>
        <translation>Erst mit dem Reader verbinden.</translation>
    </message>
    <message>
        <location filename="../src/core/bambuclone.cpp" line="101"/>
        <source>Another action is still running (%1).</source>
        <translation>Es läuft noch eine andere Aktion (%1).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="428"/>
        <source>No dump loaded: the AMS check uses the keys of the cloned dump.</source>
        <translation>Kein Dump geladen: Die AMS-Prüfung nutzt die Schlüssel des geklonten Dumps.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="433"/>
        <source>AMS check skipped: this reader chip cannot test block 0 yet.</source>
        <translation>AMS-Prüfung übersprungen: Dieser Reader-Chip kann Block 0 noch nicht prüfen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="436"/>
        <source>Checking whether the AMS can overwrite block 0 of UID %1 ...</source>
        <translation>Prüfe, ob das AMS Block 0 von UID %1 überschreiben kann ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="451"/>
        <source>Check AMS safety</source>
        <translation>AMS-Sicherheit prüfen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="459"/>
        <source>AMS check without result (key %1); the card was not changed.</source>
        <translation>AMS-Prüfung ohne Ergebnis (Schlüssel %1); die Karte wurde nicht verändert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="465"/>
        <source>Block 0 accepts writes with key %1. The AMS overwrites block 0 of such cards and makes them unusable (Bambu Research Group RFID Tag Guide, issue #41). Do not put this card into the AMS.</source>
        <translation>Block 0 ist mit Schlüssel %1 beschreibbar. Das AMS überschreibt Block 0 solcher Karten und macht sie unbrauchbar (Bambu Research Group RFID Tag Guide, Issue #41). Diese Karte nicht ins AMS legen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="469"/>
        <source>Warning: %1</source>
        <translation>Warnung: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="475"/>
        <source>OK: block 0 refuses writes with key A and key B. Cards like this survive the AMS (RFID Tag Guide, issue #41).</source>
        <translation>OK: Block 0 verweigert das Schreiben mit Schlüssel A und Schlüssel B. Solche Karten übersteht das AMS (RFID Tag Guide, Issue #41).</translation>
    </message>
</context>
<context>
    <name>BambuRead</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="34"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="426"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="485"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="764"/>
        <source>Read Bambu tag</source>
        <translation>Bambu-Tag lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="36"/>
        <source>Reading original Bambu tag (keys are derived from the UID) ...</source>
        <translation>Lese Original-Bambu-Tag (Schlüssel werden aus der UID abgeleitet) …</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="55"/>
        <source>Unexpected Bambu response (block data).</source>
        <translation>Unerwartete Bambu-Antwort (Blockdaten).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="60"/>
        <source>Keys derived from the UID for %1 of 16 sectors (not readable from the tag).</source>
        <translation>Schlüssel für %1 von 16 Sektoren aus der UID abgeleitet (vom Tag nicht lesbar).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambu.cpp" line="200"/>
        <source>Warning: the tag differs from the stored dump %1; the stored file is kept.</source>
        <translation>Warnung: Das Tag weicht vom gespeicherten Dump %1 ab; die gespeicherte Datei bleibt unverändert.</translation>
    </message>
    <message>
        <location filename="../src/core/bamburead.cpp" line="73"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="485"/>
        <source>Dump saved: %1</source>
        <translation>Dump gespeichert: %1</translation>
    </message>
    <message>
        <location filename="../src/core/bamburead.cpp" line="76"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="491"/>
        <source>Dump could not be saved in %1.</source>
        <translation>Dump konnte nicht in %1 gespeichert werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambu.cpp" line="198"/>
        <source>Dump %1 is already stored; its file stays as it is.</source>
        <translation>Dump %1 ist schon gespeichert; die Datei bleibt unverändert.</translation>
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
        <location filename="../src/ui/bambutab.cpp" line="69"/>
        <location filename="../src/ui/bambutab.cpp" line="179"/>
        <source>No dump loaded</source>
        <translation>Kein Dump geladen</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="73"/>
        <source>Material:</source>
        <translation>Material:</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="74"/>
        <source>Filament / color:</source>
        <translation>Sorte / Farbe:</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="75"/>
        <source>Available dumps:</source>
        <translation>Vorhandene Dumps:</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="76"/>
        <source>Loaded dump:</source>
        <translation>Geladener Dump:</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="80"/>
        <source>Read Bambu tag</source>
        <translation>Bambu-Tag lesen</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="61"/>
        <source>Read original tags, clone onto a magic card</source>
        <translation>Original-Tags lesen, auf eine Magic-Karte klonen</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="82"/>
        <source>Write clone to magic card</source>
        <translation>Klon auf Magic-Karte schreiben</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="85"/>
        <source>Check AMS safety</source>
        <translation>AMS-Sicherheit prüfen</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="87"/>
        <source>Checks whether block 0 of the clone accepts writes; the AMS makes such cards unusable.</source>
        <translation>Prüft, ob Block 0 des Klons beschreibbar ist; solche Karten macht das AMS unbrauchbar.</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="163"/>
        <source>%1 dumps</source>
        <translation>%1 Dumps</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="163"/>
        <source>No dumps</source>
        <translation>Keine Dumps</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="170"/>
        <source>Dump database: %1 dumps.</source>
        <translation>Dump-Datenbank: %1 Dumps.</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="171"/>
        <source>Dump database: %1 dumps, collection as of %2.</source>
        <translation>Dump-Datenbank: %1 Dumps, Sammlung mit Stand %2.</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="186"/>
        <source>UID %1 | %2 | %3 | color %4 | variant %5 | %6</source>
        <translation>UID %1 | %2 | %3 | Farbe %4 | Variante %5 | %6</translation>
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
        <location filename="../src/ui/bambutab.cpp" line="229"/>
        <source>Connect to the reader first.</source>
        <translation>Erst mit dem Reader verbinden.</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="233"/>
        <source>Another action is still running (%1).</source>
        <translation>Es läuft noch eine andere Aktion (%1).</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="238"/>
        <source>Select material and filament/color first.</source>
        <translation>Erst Material und Sorte/Farbe auswählen.</translation>
    </message>
    <message>
        <location filename="../src/ui/bambutab.cpp" line="112"/>
        <source>AMS check</source>
        <translation>AMS-Prüfung</translation>
    </message>
</context>
<context>
    <name>Cli</name>
    <message>
        <location filename="../src/cli/cli.cpp" line="202"/>
        <source>Answer y for yes: </source>
        <translation>Mit j bestätigen: </translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="206"/>
        <source>y</source>
        <translation>j</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="539"/>
        <source>Command-line interface of OmniSpool. Commands:</source>
        <translation>Kommandozeile von OmniSpool. Befehle:</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="541"/>
        <source>Show this help.</source>
        <translation>Diese Hilfe zeigen.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="545"/>
        <source>name</source>
        <translation>Name</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="546"/>
        <source>Print the result as one JSON object.</source>
        <translation>Ergebnis als ein JSON-Objekt ausgeben.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="549"/>
        <location filename="../src/cli/cli.cpp" line="551"/>
        <source>ms</source>
        <translation>ms</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="553"/>
        <source>hex</source>
        <translation>hex</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="554"/>
        <source>Do not save the dump (bambu read).</source>
        <translation>Dump nicht speichern (bambu read).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="555"/>
        <source>Answer yes to this question (ID, repeatable).</source>
        <translation>Diese Frage mit Ja beantworten (ID, mehrfach möglich).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="556"/>
        <source>id</source>
        <translation>id</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="561"/>
        <source>Read the Spoolman password from stdin.</source>
        <translation>Spoolman-Passwort von stdin lesen.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="562"/>
        <source>Include archived spools.</source>
        <translation>Archivierte Spulen einschließen.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="563"/>
        <source>Create a random password (passwords add).</source>
        <translation>Zufälliges Passwort erzeugen (passwords add).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="565"/>
        <source>Read the export password from stdin (passwords export/import).</source>
        <translation>Export-Passwort von stdin lesen (passwords export/import).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="567"/>
        <source>A file the display device can import (passwords export).</source>
        <translation>Eine Datei, die das Display-Gerät importieren kann (passwords export).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="568"/>
        <source>Every saved password (passwords send).</source>
        <translation>Jedes gespeicherte Passwort (passwords send).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="571"/>
        <source>The firmware of the latest release on GitHub; the reader loads it over Wi-Fi (firmware check/flash).</source>
        <translation>Die Firmware des neuesten Releases auf GitHub; der Reader lädt sie über WLAN (firmware check/flash).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="574"/>
        <source>Read the Wi-Fi password from stdin; without: an open network (wifi join).</source>
        <translation>WLAN-Passwort von stdin lesen; ohne: offenes Netz (wifi join).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="576"/>
        <source>Read the access password of a reader in the network from the first line of stdin; for wifi protect the new one.</source>
        <translation>Zugriffspasswort eines Readers im Netz aus der ersten Zeile von stdin lesen; bei wifi protect das neue.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="583"/>
        <source>Filament type (OpenSpool &quot;type&quot;).</source>
        <translation>Filamenttyp (OpenSpool „type“).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="584"/>
        <source>Brand.</source>
        <translation>Hersteller.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="586"/>
        <source>Lowest nozzle temperature in °C.</source>
        <translation>Niedrigste Düsentemperatur in °C.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="587"/>
        <source>Highest nozzle temperature in °C.</source>
        <translation>Höchste Düsentemperatur in °C.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="588"/>
        <source>Color name.</source>
        <translation>Farbname.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="589"/>
        <source>SpoolmanDB material (openspool write) or Bambu material (bambu clone).</source>
        <translation>SpoolmanDB-Material (openspool write) oder Bambu-Material (bambu clone).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="590"/>
        <source>Weight in g.</source>
        <translation>Gewicht in g.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="591"/>
        <source>Diameter in mm.</source>
        <translation>Durchmesser in mm.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="592"/>
        <source>Note.</source>
        <translation>Notiz.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="593"/>
        <source>keep (default), none, password or lock.</source>
        <translation>keep (Voreinstellung), none, password oder lock.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="594"/>
        <source>Name of a saved password.</source>
        <translation>Name eines gespeicherten Passworts.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="595"/>
        <source>Bambu filament/color as listed in the app.</source>
        <translation>Bambu-Filament/Farbe wie in der App aufgeführt.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="596"/>
        <source>UID of the Bambu dump to clone.</source>
        <translation>UID des zu klonenden Bambu-Dumps.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="597"/>
        <source>Spoolman server; default: as saved by the app.</source>
        <translation>Spoolman-Server; Standard: wie in der App gespeichert.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="598"/>
        <source>Spoolman user name; default: as saved by the app.</source>
        <translation>Spoolman-Benutzername; Standard: wie in der App gespeichert.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="599"/>
        <source>Spoolman spool ID.</source>
        <translation>Spoolman-Spulen-ID.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="601"/>
        <source>Firmware file instead of the shipped one.</source>
        <translation>Firmware-Datei statt der mitgelieferten.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="602"/>
        <source>Address of a firmware file (.bin); the reader loads it over Wi-Fi (firmware check/flash).</source>
        <translation>Adresse einer Firmware-Datei (.bin); der Reader lädt sie über WLAN (firmware check/flash).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="603"/>
        <source>Name of the Wi-Fi network (wifi join).</source>
        <translation>Name des WLANs (wifi join).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="604"/>
        <source>UID in hex: read only this tag as the source (tag clone).</source>
        <translation>UID in Hex: nur dieses Tag als Quelle lesen (tag clone).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="605"/>
        <source>Block number (type5 write).</source>
        <translation>Blocknummer (type5 write).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="606"/>
        <source>New bytes of the block in hex (type5 write).</source>
        <translation>Neue Bytes des Blocks in Hex (type5 write).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="612"/>
        <source>value</source>
        <translation>Wert</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="614"/>
        <source>One of the commands above.</source>
        <translation>Einer der Befehle oben.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="615"/>
        <source>Name, file or JSON command, if the command takes one.</source>
        <translation>Name, Datei oder JSON-Befehl, falls der Befehl eines braucht.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="668"/>
        <source>Give either --%1 or --%2.</source>
        <translation>Entweder --%1 oder --%2 angeben.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="684"/>
        <source>Unknown question ID: %1</source>
        <translation>Unbekannte Frage-ID: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="707"/>
        <source>Invalid timeout: %1</source>
        <translation>Ungültige Wartezeit: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="644"/>
        <source>No command given; see --help.</source>
        <translation>Kein Befehl angegeben; siehe --help.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="569"/>
        <source>New spool: empty main and aux first (openprinttag write).</source>
        <translation>Neue Spule: main und aux vorher leeren (openprinttag write).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="582"/>
        <source>OpenSpool or OpenPrintTag data as JSON file, - for stdin.</source>
        <translation>OpenSpool- oder OpenPrintTag-Daten als JSON-Datei, - für stdin.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="647"/>
        <source>Unknown command: %1</source>
        <translation>Unbekannter Befehl: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="672"/>
        <source>Unexpected argument: %1</source>
        <translation>Unerwartetes Argument: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="750"/>
        <source>Error: %1</source>
        <translation>Fehler: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="767"/>
        <location filename="../src/cli/cli.cpp" line="2333"/>
        <source>This command needs --port; &quot;ports&quot; lists the serial ports.</source>
        <translation>Dieser Befehl braucht --port; „ports“ listet die seriellen Ports.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="771"/>
        <source>Could not open %1: %2</source>
        <translation>%1 konnte nicht geöffnet werden: %2</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="787"/>
        <source>Reader setting</source>
        <translation>Reader-Einstellung</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="862"/>
        <location filename="../src/cli/cli.cpp" line="2598"/>
        <source>The reader did not answer.</source>
        <translation>Der Reader hat nicht geantwortet.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="889"/>
        <source>OmniSpool %1, command-line interface level %2, reader protocol %3</source>
        <translation>OmniSpool %1, Kommandozeilen-Stufe %2, Reader-Protokoll %3</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="940"/>
        <source>No serial ports found.</source>
        <translation>Keine seriellen Ports gefunden.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="949"/>
        <source>Reader %1, firmware v%2, protocol %3, %4</source>
        <translation>Reader %1, Firmware v%2, Protokoll %3, %4</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="966"/>
        <location filename="../src/cli/cli.cpp" line="1055"/>
        <source>Tag info</source>
        <translation>Tag-Info</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="992"/>
        <source>Analysing tag (reads with the known keys, writes nothing) ...</source>
        <translation>Analysiere das Tag (liest mit den bekannten Schlüsseln, schreibt nichts) …</translation>
    </message>
    <message>
        <location filename="../src/core/readerinfo.cpp" line="54"/>
        <source>The reader chip %1 has no NFC-V support (ISO 15693) in this firmware.</source>
        <translation>Der Reader-Chip %1 kann mit dieser Firmware kein NFC-V (ISO 15693).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1061"/>
        <source>This is no NFC-V tag (ISO 15693): %1</source>
        <translation>Das ist kein NFC-V-Tag (ISO 15693): %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1083"/>
        <source>The memory of the tag could not be read.</source>
        <translation>Der Speicher des Tags konnte nicht gelesen werden.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1094"/>
        <source>type5 write needs --block and --hex.</source>
        <translation>type5 write braucht --block und --hex.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1099"/>
        <source>Invalid block: %1</source>
        <translation>Ungültiger Block: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1103"/>
        <source>--hex expects hex digits, two per byte: %1</source>
        <translation>--hex erwartet Hex-Ziffern, zwei je Byte: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1212"/>
        <source>Not confirmed: %1. Confirm with --confirm %1.</source>
        <translation>Nicht bestätigt: %1. Mit --confirm %1 bestätigen.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1220"/>
        <source>Hint: &quot;tag reset&quot; shows what is on the tag and resets it where possible.</source>
        <translation>Hinweis: „tag reset“ zeigt, was auf dem Tag ist, und setzt ihn zurück, wo es geht.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1224"/>
        <source>Hint: &quot;tag reset&quot; shows what is on tag %1 and resets it where possible.</source>
        <translation>Hinweis: „tag reset“ zeigt, was auf Tag %1 steht, und setzt ihn zurück, wo möglich.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1226"/>
        <source>Hint: &quot;tag analyse&quot; shows what is on the tag.</source>
        <translation>Hinweis: „tag analyse“ zeigt, was auf dem Tag steht.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1240"/>
        <location filename="../src/cli/cli.cpp" line="1463"/>
        <source>Cannot read %1: %2</source>
        <translation>%1 lässt sich nicht lesen: %2</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1248"/>
        <location filename="../src/cli/cli.cpp" line="1471"/>
        <source>--data is not a JSON object.</source>
        <translation>--data ist kein JSON-Objekt.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1274"/>
        <source>Invalid temperature: %1</source>
        <translation>Ungültige Temperatur: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1289"/>
        <source>--password-stdin expects 12 hex digits (PWD and PACK), or 8 with PACK 0000.</source>
        <translation>--password-stdin erwartet 12 Hex-Ziffern (PWD und PACK) oder 8 mit PACK 0000.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1315"/>
        <source>--protect must be keep, none, password or lock.</source>
        <translation>--protect muss keep, none, password oder lock sein.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1492"/>
        <location filename="../src/cli/cli.cpp" line="1512"/>
        <source>--data: %1 must be an object.</source>
        <extracomment>%1 = key</extracomment>
        <translation>--data: %1 muss ein Objekt sein.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1501"/>
        <source>--data: unknown region %1 (expected main or aux).</source>
        <extracomment>%1 = key.region</extracomment>
        <translation>--data: unbekannter Bereich %1 (erwartet: main oder aux).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1511"/>
        <source>--data: %1 must be a list of field names.</source>
        <extracomment>%1 = key.region</extracomment>
        <translation>--data: %1 muss eine Liste von Feldnamen sein.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1539"/>
        <source>openprinttag write needs --data.</source>
        <translation>openprinttag write braucht --data.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1480"/>
        <source>--data: unknown key %1 (expected data, unknown_fields, remove).</source>
        <extracomment>%1 = key</extracomment>
        <translation>--data: unbekannter Schlüssel %1 (erwartet: data, unknown_fields, remove).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1657"/>
        <source>Now swap the tags: take the source away and place the target (waiting up to %1 s) ...</source>
        <translation>Jetzt die Tags wechseln: Quelle wegnehmen und Ziel auflegen (wartet bis zu %1 s) ...</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1672"/>
        <source>Wait for the target</source>
        <translation>Auf das Ziel warten</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1695"/>
        <source>No target tag was placed; nothing written.</source>
        <translation>Es wurde kein Ziel-Tag aufgelegt; nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1696"/>
        <source>The source tag is still on the reader; nothing written.</source>
        <translation>Das Quell-Tag liegt noch auf dem Reader; nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1726"/>
        <source>Reading the source tag ...</source>
        <translation>Lese das Quell-Tag ...</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1846"/>
        <source>Use --spoolman-password-stdin.</source>
        <translation>Mit --spoolman-password-stdin angeben.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1860"/>
        <source>No answer within the time limit.</source>
        <translation>Keine Antwort innerhalb der Zeitgrenze.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2019"/>
        <location filename="../src/cli/cli.cpp" line="2293"/>
        <source>Unknown board: %1</source>
        <translation>Unbekanntes Board: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2042"/>
        <source>The address has firmware v%1.</source>
        <translation>Unter der Adresse liegt Firmware v%1.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2043"/>
        <source>There is firmware at the address. It tells no version.</source>
        <translation>Unter der Adresse liegt eine Firmware ohne Versionsangabe.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2211"/>
        <source>--url needs an address.</source>
        <translation>--url braucht eine Adresse.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2266"/>
        <source>Several boards fit (%1); give --board.</source>
        <translation>Mehrere Boards passen (%1); bitte --board angeben.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2267"/>
        <source>The reader does not report its microcontroller; give --board.</source>
        <translation>Der Reader meldet seinen Mikrocontroller nicht; bitte --board angeben.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2278"/>
        <source>firmware flash needs --board, or --port of a reader that reports its microcontroller.</source>
        <translation>firmware flash braucht --board oder --port eines Readers, der seinen Mikrocontroller meldet.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2398"/>
        <source>Expected on stdin: 12 hex digits (PWD and PACK), or 8 with PACK 0000; or use --generate.</source>
        <translation>Auf stdin erwartet: 12 Hex-Ziffern (PWD und PACK) oder 8 mit PACK 0000; oder --generate verwenden.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1295"/>
        <location filename="../src/cli/cli.cpp" line="2428"/>
        <location filename="../src/cli/cli.cpp" line="2525"/>
        <source>Unknown password: %1</source>
        <translation>Unbekanntes Passwort: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="548"/>
        <source>Milliseconds to wait for each reader reply, besides the wait for a tag (default 120000).</source>
        <translation>Wartezeit in Millisekunden auf jede Antwort des Readers, zusätzlich zum Warten auf einen Tag (Standard 120000).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="550"/>
        <source>Milliseconds to wait for a tag, 100 to 60000 (default 10000).</source>
        <translation>Wartezeit in Millisekunden auf einen Tag, 100 bis 60000 (Standard 10000).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="552"/>
        <source>UID in hex: only this tag, any other one is refused.</source>
        <translation>UID in Hex: nur dieser Tag, jeder andere wird abgelehnt.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="558"/>
        <source>Read a password from stdin (12 hex: PWD and PACK, or 8 with PACK 0000).</source>
        <translation>Ein Passwort von stdin lesen (12 Hex-Ziffern: PWD und PACK, oder 8 mit PACK 0000).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="585"/>
        <source>Color code, 6 hex digits.</source>
        <translation>Farbcode, 6 Hex-Ziffern.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="600"/>
        <source>Board ID, e.g. esp8266_d1mini; default: as the reader reports.</source>
        <translation>Board-ID, z. B. esp8266_d1mini; Standard: wie vom Reader gemeldet.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="607"/>
        <source>Reader chip, bus and pins before the command, e.g. mfrc522,i2c,addr=40.</source>
        <translation>Reader-Chip, Bus und Pins vor dem Befehl, z. B. mfrc522,i2c,addr=40.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="655"/>
        <source>%1 does not use --%2.</source>
        <extracomment>%1 = command, %2 = option</extracomment>
        <translation>%1 verwendet --%2 nicht.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="676"/>
        <source>%1 needs %2.</source>
        <extracomment>%1 = command, %2 = argument, e.g. &lt;file&gt;</extracomment>
        <translation>%1 braucht %2.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="712"/>
        <source>Invalid wait time (100 to 60000 ms): %1</source>
        <translation>Ungültige Wartezeit (100 bis 60000 ms): %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="786"/>
        <source>This board takes no reader setting (8-bit AVR).</source>
        <translation>Dieses Board nimmt keine Reader-Einstellung an (8-Bit-AVR).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1200"/>
        <source>bambu keys needs --uid.</source>
        <translation>bambu keys braucht --uid.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1332"/>
        <location filename="../src/cli/cli.cpp" line="1542"/>
        <source>--data - and --password-stdin cannot both read stdin.</source>
        <translation>--data - und --password-stdin können nicht beide von stdin lesen.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1306"/>
        <source>--protect password needs --password or --password-stdin.</source>
        <translation>--protect password braucht --password oder --password-stdin.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1350"/>
        <source>Warning: %1</source>
        <translation>Warnung: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1635"/>
        <source>Analysing tag before the reset ...</source>
        <translation>Analysiere das Tag vor dem Zurücksetzen …</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1768"/>
        <source>Unknown dump: %1</source>
        <translation>Unbekannter Dump: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1777"/>
        <source>bambu clone needs --dump, or --material and --variant.</source>
        <translation>bambu clone braucht --dump oder --material und --variant.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="689"/>
        <location filename="../src/cli/cli.cpp" line="1706"/>
        <location filename="../src/cli/cli.cpp" line="1765"/>
        <source>Invalid UID: %1</source>
        <translation>Ungültige UID: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="543"/>
        <source>Serial port of the reader, e.g. /dev/ttyUSB0 or COM3; wifi, wifi:NAME or wifi:ADDRESS for a reader in the network.</source>
        <translation>Serieller Port des Readers, z. B. /dev/ttyUSB0 oder COM3; wifi, wifi:NAME oder wifi:ADRESSE für einen Reader im Netz.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="811"/>
        <location filename="../src/cli/cli.cpp" line="2135"/>
        <source>No reader found in the network.</source>
        <translation>Kein Reader im Netz gefunden.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="815"/>
        <source>Several readers are in the network; give one as --port: %1</source>
        <extracomment>%1 = ports, e.g. wifi:omnispool-1a2b3c</extracomment>
        <translation>Mehrere Reader sind im Netz; einen davon mit --port angeben: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="832"/>
        <source>The access password of %1 is wrong.</source>
        <translation>Das Zugriffspasswort von %1 ist falsch.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="833"/>
        <source>%1 needs its access password; give it with --reader-password-stdin.</source>
        <translation>%1 braucht sein Zugriffspasswort; mit --reader-password-stdin angeben.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="840"/>
        <source>The reader does not answer.</source>
        <translation>Der Reader antwortet nicht.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1713"/>
        <source>Clone tag</source>
        <translation>Tag klonen</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1822"/>
        <source>Read tag UID</source>
        <translation>Tag-UID lesen</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1830"/>
        <source>Unexpected answer from the reader (UID).</source>
        <translation>Unerwartete Antwort vom Reader (UID).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1832"/>
        <source>Tag UID read: %1</source>
        <translation>Tag-UID gelesen: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1878"/>
        <source>%1 needs --spool.</source>
        <translation>%1 braucht --spool.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1885"/>
        <source>Invalid spool ID: %1</source>
        <translation>Ungültige Spulen-ID: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1928"/>
        <source>No spools.</source>
        <translation>Keine Spulen.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="1974"/>
        <source>No spool with ID %1.</source>
        <translation>Keine Spule mit der ID %1.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2046"/>
        <source>This program ships no firmware for the %1.</source>
        <translation>Dieses Programm liefert keine Firmware für den %1 mit.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2052"/>
        <source>The reader runs v%1, this program ships v%2: no update needed.</source>
        <translation>Der Reader hat v%1, dieses Programm liefert v%2 mit: kein Update nötig.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2063"/>
        <source>The reader cannot update itself over Wi-Fi.</source>
        <translation>Der Reader kann sich nicht über WLAN aktualisieren.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2065"/>
        <location filename="../src/cli/cli.cpp" line="2147"/>
        <source>This works only over USB.</source>
        <translation>Das geht nur über USB.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2084"/>
        <source>The reader is busy.</source>
        <translation>Der Reader ist beschäftigt.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2105"/>
        <source>The reader has no Wi-Fi network.</source>
        <translation>Der Reader hat kein WLAN.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2106"/>
        <source>Wi-Fi network of the reader: %1</source>
        <translation>WLAN des Readers: %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2109"/>
        <source>In the network it is %1 (%2).</source>
        <extracomment>%1 = name, %2 = address</extracomment>
        <translation>Im Netz heißt er %1 (%2).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2111"/>
        <source>Programs in the network need its access password.</source>
        <translation>Programme im Netz brauchen sein Zugriffspasswort.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2143"/>
        <source>wifi protect needs --reader-password-stdin.</source>
        <translation>wifi protect braucht --reader-password-stdin.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2158"/>
        <source>Programs in the network need the access password now.</source>
        <translation>Programme im Netz brauchen jetzt das Zugriffspasswort.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2170"/>
        <source>Every program in the network can use the reader now.</source>
        <translation>Jedes Programm im Netz kann den Reader jetzt benutzen.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2178"/>
        <source>wifi join needs --ssid.</source>
        <translation>wifi join braucht --ssid.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2191"/>
        <source>Joined %1 as %2. The reader keeps the network and its password.</source>
        <extracomment>%1 = network, %2 = address</extracomment>
        <translation>Mit %1 verbunden, Adresse %2. Der Reader behält das Netz und sein Passwort.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2202"/>
        <source>The reader has no Wi-Fi network any more.</source>
        <translation>Der Reader hat kein WLAN mehr.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2296"/>
        <source>OmniSpool cannot flash the %1.</source>
        <translation>OmniSpool kann den %1 nicht flashen.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2301"/>
        <location filename="../src/cli/cli.cpp" line="2484"/>
        <source>Cannot read %1</source>
        <translation>%1 kann nicht gelesen werden</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2383"/>
        <source>No saved passwords.</source>
        <translation>Keine gespeicherten Passwörter.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2405"/>
        <source>No system password store available; the password cannot be saved.</source>
        <translation>Kein System-Passwortspeicher verfügbar; das Passwort kann nicht gespeichert werden.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2419"/>
        <source>Password &quot;%1&quot; saved in the system password store.</source>
        <translation>Passwort „%1“ im Passwortspeicher des Systems gespeichert.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2447"/>
        <source>Password &quot;%1&quot; deleted.</source>
        <translation>Passwort „%1“ gelöscht.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2456"/>
        <source>No saved passwords to export.</source>
        <translation>Keine gespeicherten Passwörter zum Exportieren.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2458"/>
        <source>%1 already exists.</source>
        <translation>%1 gibt es schon.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2461"/>
        <source>passwords export needs --passphrase-stdin.</source>
        <translation>passwords export braucht --passphrase-stdin.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2476"/>
        <source>NTAG passwords exported (encrypted): %1</source>
        <translation>NTAG-Passwörter exportiert (verschlüsselt): %1</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2487"/>
        <source>passwords import needs --passphrase-stdin.</source>
        <translation>passwords import braucht --passphrase-stdin.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2509"/>
        <source>NTAG passwords imported: %1 new, %2 of them renamed (name already used).</source>
        <extracomment>%1 = new entries, %2 = of them renamed</extracomment>
        <translation>NTAG-Passwörter importiert: %1 neu, davon %2 umbenannt (Name schon vergeben).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2518"/>
        <source>passwords send needs --password or --all.</source>
        <translation>passwords send braucht --password oder --all.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2522"/>
        <source>No saved passwords to send.</source>
        <translation>Keine gespeicherten Passwörter zum Senden.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2536"/>
        <source>Send passwords</source>
        <translation>Passwörter senden</translation>
    </message>
    <message numerus="yes">
        <location filename="../src/cli/cli.cpp" line="2537"/>
        <source>Send %n saved password(s) to the display device? They go over USB in clear text. The device saves them encrypted, the key is on its microSD card: anyone who has the device and the card can read them.</source>
        <translation>
            <numerusform>%n gespeichertes Passwort an das Display-Gerät senden? Es geht im Klartext über USB. Das Gerät speichert es verschlüsselt, der Schlüssel liegt auf seiner microSD-Karte: Wer Gerät und Karte hat, kann es lesen.</numerusform>
            <numerusform>%n gespeicherte Passwörter an das Display-Gerät senden? Sie gehen im Klartext über USB. Das Gerät speichert sie verschlüsselt, der Schlüssel liegt auf seiner microSD-Karte: Wer Gerät und Karte hat, kann sie lesen.</numerusform>
        </translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2553"/>
        <source>Confirm it on the screen of the device (60 seconds).</source>
        <translation>Am Bildschirm des Geräts bestätigen (60 Sekunden).</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2557"/>
        <source>The password store did not answer.</source>
        <translation>Der Passwortspeicher hat nicht geantwortet.</translation>
    </message>
    <message>
        <location filename="../src/cli/cli.cpp" line="2563"/>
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
        <location filename="../src/cli/cli.cpp" line="2050"/>
        <source>The reader does not report its firmware version; this program ships v%1.</source>
        <translation>Der Reader meldet seine Firmware-Version nicht; dieses Programm liefert v%1 mit.</translation>
    </message>
</context>
<context>
    <name>CommandSequence</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="667"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="342"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSequence.cpp" line="80"/>
        <source>The reader did not accept the command.</source>
        <translation>Der Reader hat den Befehl nicht angenommen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSequence.cpp" line="85"/>
        <source>The reader did not answer.</source>
        <translation>Der Reader hat nicht geantwortet.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSequence.cpp" line="41"/>
        <source>Step %1 failed: %2</source>
        <extracomment>%1 = step number, %2 = reader error</extracomment>
        <translation>Schritt %1 fehlgeschlagen: %2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSequence.cpp" line="49"/>
        <source>Tag %1 is on the reader instead of tag %2; nothing written.</source>
        <extracomment>%1 = UID on the reader, %2 = expected UID</extracomment>
        <translation>Auf dem Reader liegt Tag %1 statt Tag %2; nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSequence.cpp" line="50"/>
        <source>Tag %1 is on the reader instead of tag %2; stopped.</source>
        <translation>Auf dem Reader liegt Tag %1 statt Tag %2; abgebrochen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSequence.cpp" line="56"/>
        <source>Step %1: the tag answered &quot;%3&quot; instead of &quot;%2&quot;.</source>
        <extracomment>%1 = step number, %2 = expected answer, %3 = received answer</extracomment>
        <translation>Schritt %1: Der Tag antwortete „%3“ statt „%2“.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSequence.cpp" line="59"/>
        <source>nothing</source>
        <translation>nichts</translation>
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
        <location filename="../src/ui/diagnosticstab.cpp" line="127"/>
        <source>Tag info and magic card detection</source>
        <translation>Tag-Info und Magic-Karten-Erkennung</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="129"/>
        <source>Chip, UID, magic card features and the modes that fit the tag.</source>
        <translation>Chip, UID, Magic-Eigenschaften und die Betriebsarten, die zum Tag passen.</translation>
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
        <location filename="../src/ui/diagnosticstab.cpp" line="381"/>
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
        <location filename="../src/ui/diagnosticstab.cpp" line="425"/>
        <source>No answer from the reader; see the log.</source>
        <translation>Keine Antwort vom Reader; Näheres im Protokoll.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="139"/>
        <source>Type, protection, lock bits and memory of an NTAG213/215/216.</source>
        <translation>Typ, Schutz, Sperrbits und Speicher eines NTAG213/215/216.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="143"/>
        <source>Tag info identifies the chip and probes for magic card features (Gen 1a/1b, USCUID/UFUID, Gen 2/CUID, FUID, Gen 3, Gen 4 GTU, GDM). The probes never write.</source>
        <translation>Tag-Info erkennt den Chip und prüft auf Magic-Eigenschaften (Gen 1a/1b, USCUID/UFUID, Gen 2/CUID, FUID, Gen 3, Gen 4 GTU, GDM). Die Prüfungen schreiben nie.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="164"/>
        <source>Key test</source>
        <translation>Schlüsseltest</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="167"/>
        <source>Own key, 12 hex digits (optional)</source>
        <translation>Eigener Schlüssel, 12 Hex-Ziffern (optional)</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="170"/>
        <source>Test keys</source>
        <translation>Schlüssel testen</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="173"/>
        <source>Dumps (Proxmark format hf-mf-UID-dump.json)</source>
        <translation>Dumps (Proxmark-Format hf-mf-UID-dump.json)</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="175"/>
        <source>Save dump</source>
        <translation>Dump speichern</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="176"/>
        <source>Load dump</source>
        <translation>Dump laden</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="177"/>
        <source>Compare two dumps</source>
        <translation>Zwei Dumps vergleichen</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="181"/>
        <source>Antenna and range</source>
        <translation>Antenne und Reichweite</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="183"/>
        <source>Reads continuously and shows the hit rate.</source>
        <translation>Liest fortlaufend und zeigt die Trefferquote.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="185"/>
        <source>Start range test</source>
        <translation>Reichweitentest starten</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="188"/>
        <location filename="../src/ui/diagnosticstab.cpp" line="196"/>
        <source>Reset tag</source>
        <translation>Tag zurücksetzen</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="190"/>
        <source>Analyses the tag first and shows what will be written and what stays. MIFARE Classic: keys FFFFFFFFFFFF, access bits FF0780, data 00; NTAG213/215/216: delivery content, no password. The UID and one-time programmable parts stay.</source>
        <translation>Analysiert das Tag zuerst und zeigt, was geschrieben wird und was bleibt. MIFARE Classic: Schlüssel FFFFFFFFFFFF, Zugriffsbits FF0780, Daten 00; NTAG213/215/216: Auslieferungsinhalt, kein Passwort. Die UID und einmal programmierbare Teile bleiben.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="214"/>
        <source>Clone tag</source>
        <translation>Tag klonen</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="220"/>
        <source>Read source</source>
        <translation>Quelle lesen</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="222"/>
        <source>Reads the whole tag with the known keys. Never writes.</source>
        <translation>Liest das ganze Tag mit den bekannten Schlüsseln. Schreibt nie.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="223"/>
        <source>Write to target</source>
        <translation>Auf Ziel schreiben</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="225"/>
        <source>Checks whether the tag on the reader fits and can be written, asks, writes and compares. The UID is copied only onto magic tags.</source>
        <translation>Prüft, ob das Tag auf dem Reader passt und beschreibbar ist, fragt nach, schreibt und vergleicht. Die UID kommt nur auf Magic-Tags mit.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="238"/>
        <source>Source: %1. Place a target tag; several in a row are possible.</source>
        <translation>Quelle: %1. Ziel-Tag auflegen; mehrere nacheinander sind möglich.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="240"/>
        <source>Read the source tag, then place the target tag and write. Works between tags of the same kind: MIFARE Classic, NTAG213/215/216, NFC-V.</source>
        <translation>Quell-Tag lesen, dann das Ziel-Tag auflegen und schreiben. Geht zwischen Tags derselben Art: MIFARE Classic, NTAG213/215/216, NFC-V.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="246"/>
        <source>NFC-V tags (ISO 15693)</source>
        <translation>NFC-V-Tags (ISO 15693)</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="249"/>
        <source>Read memory</source>
        <translation>Speicher lesen</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="251"/>
        <source>All blocks with their lock status. Never writes.</source>
        <translation>Alle Blöcke mit ihrem Sperrstatus. Schreibt nie.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="257"/>
        <source>New bytes in hex, e.g. 01 02 03 04</source>
        <translation>Neue Bytes in Hex, z. B. 01 02 03 04</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="260"/>
        <source>Write block</source>
        <translation>Block schreiben</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="262"/>
        <source>Checks the tag, asks, writes one block and reads it back. Locked blocks are refused.</source>
        <translation>Prüft den Tag, fragt nach, schreibt einen Block und liest ihn zurück. Gesperrte Blöcke werden abgelehnt.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="266"/>
        <source>Block</source>
        <translation>Block</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="285"/>
        <source>Reading the NFC-V memory ...</source>
        <translation>NFC-V-Speicher wird gelesen ...</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="299"/>
        <source>This is no NFC-V tag (ISO 15693): %1</source>
        <translation>Das ist kein NFC-V-Tag (ISO 15693): %1</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="310"/>
        <source>Enter the new bytes as hex digits, two per byte.</source>
        <translation>Die neuen Bytes als Hex-Ziffern eingeben, zwei je Byte.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="322"/>
        <source>Ping and firmware version</source>
        <translation>Ping und Firmware-Version</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="325"/>
        <source>Reader chip version and self-test</source>
        <translation>Chip-Version und Selbsttest des Lesers</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="329"/>
        <source>Derive Bambu keys from a UID (no tag needed)</source>
        <translation>Bambu-Schlüssel aus einer UID ableiten (ohne Tag)</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="333"/>
        <source>UID in hex, e.g. 4DD364F4</source>
        <translation>UID in Hex, z. B. 4DD364F4</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="334"/>
        <source>Derive keys</source>
        <translation>Schlüssel ableiten</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="352"/>
        <source>Sends JSON commands to the reader as they are and shows every line in both directions (&gt; sent, &lt; received).</source>
        <translation>Schickt JSON-Befehle unverändert an den Reader und zeigt jede Zeile in beide Richtungen (&gt; gesendet, &lt; empfangen).</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="363"/>
        <source>Send</source>
        <translation>Senden</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="383"/>
        <source>Identifying tag ...</source>
        <translation>Erkenne Tag …</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="392"/>
        <source>Tag info: %1</source>
        <translation>Tag-Info: %1</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="398"/>
        <source>Scanning tag (checks read and write per sector, takes a few seconds) ...</source>
        <translation>Scanne Tag (prüft je Sektor Lesen und Schreiben, dauert einige Sekunden) …</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="415"/>
        <source>Reading NTAG ...</source>
        <translation>Lese NTAG …</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="434"/>
        <source>Ping</source>
        <translation>Ping</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="476"/>
        <source>Analysing tag (reads with the known keys, writes nothing) ...</source>
        <translation>Analysiere das Tag (liest mit den bekannten Schlüsseln, schreibt nichts) …</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="495"/>
        <source>Analysing tag before the reset ...</source>
        <translation>Analysiere das Tag vor dem Zurücksetzen …</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="515"/>
        <source>Connect to the reader first.</source>
        <translation>Erst mit dem Reader verbinden.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="519"/>
        <source>Another action is still running (%1).</source>
        <translation>Es läuft noch eine andere Aktion (%1).</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="557"/>
        <source>Tag analysis: %1, content %2.</source>
        <translation>Tag-Analyse: %1, Inhalt %2.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="293"/>
        <location filename="../src/ui/diagnosticstab.cpp" line="409"/>
        <location filename="../src/ui/diagnosticstab.cpp" line="427"/>
        <location filename="../src/ui/diagnosticstab.cpp" line="541"/>
        <location filename="../src/ui/diagnosticstab.cpp" line="572"/>
        <location filename="../src/ui/diagnosticstab.cpp" line="588"/>
        <location filename="../src/ui/diagnosticstab.cpp" line="593"/>
        <source>Error: %1</source>
        <translation>Fehler: %1</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="594"/>
        <source>Ping OK: %1, firmware v%2</source>
        <translation>Ping OK: %1, Firmware v%2</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="604"/>
        <source>Sector scan finished: %1 of %2 sectors writable.</source>
        <translation>Sektor-Scan fertig: %1 von %2 Sektoren beschreibbar.</translation>
    </message>
    <message>
        <location filename="../src/ui/diagnosticstab.cpp" line="442"/>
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
        <source>The material %1 on the tag does not fit the filament type %2; the form keeps the type, which printers use.</source>
        <extracomment>%1 = material, %2 = filament type</extracomment>
        <translation>Das Material %1 auf dem Tag passt nicht zum Filamenttyp %2; das Formular behält den Typ, den die Drucker nutzen.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="160"/>
        <source>The tag has the color code %1 for %2; the color list has %3.</source>
        <extracomment>%1 = color code, %2 = color, %3 = color code in the list</extracomment>
        <translation>Der Tag hat den Farbcode %1 für %2; die Farbliste hat %3.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="189"/>
        <location filename="../src/ui/filamentchecks.cpp" line="226"/>
        <source>Tag readers choose the printer profile by the filament type.</source>
        <translation>Tag-Leser wählen das Druckerprofil nach dem Filamenttyp.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="191"/>
        <location filename="../src/ui/filamentchecks.cpp" line="229"/>
        <source>Filament type and material</source>
        <extracomment>%1 = material
----------
%1 = filament type</extracomment>
        <translation>Filamenttyp und Material</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="192"/>
        <source>Use material %1</source>
        <translation>Material %1 verwenden</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="218"/>
        <source>No filament type known for &quot;%1&quot;: choose one.</source>
        <translation>Kein Filamenttyp für „%1“ bekannt: bitte einen wählen.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="223"/>
        <source>The material %1 does not fit the filament type %2.</source>
        <extracomment>%1 = material, %2 = filament type</extracomment>
        <translation>Das Material %1 passt nicht zum Filamenttyp %2.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="230"/>
        <source>Use filament type %1</source>
        <translation>Filamenttyp %1 verwenden</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="264"/>
        <source>The color list has the code %2 for %1. It does not tell which digits are the transparency: enter the color code yourself.</source>
        <extracomment>%1 = color, %2 = color code with 8 digits</extracomment>
        <translation>Die Farbliste hat für %1 den Code %2. Welche Ziffern davon die Transparenz sind, sagt sie nicht: Farbcode bitte selbst eingeben.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="272"/>
        <source>Color and color code</source>
        <translation>Farbe und Farbcode</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="273"/>
        <source>Use color code %1</source>
        <translation>Farbcode %1 verwenden</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="315"/>
        <source>Color %1 (%2) saved as own color of %3 %4.</source>
        <extracomment>%1 = color name, %2 = color code, %3 = brand, %4 = material</extracomment>
        <translation>Farbe %1 (%2) als eigene Farbe von %3 %4 gespeichert.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="338"/>
        <source>&quot;%1&quot; is a color code; it was moved to the color code field.</source>
        <extracomment>%1 = typed text</extracomment>
        <translation>„%1“ ist ein Farbcode; er wurde ins Feld Farbcode übernommen.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="350"/>
        <source>Delete own color</source>
        <extracomment>%1 = color name, %2 = color code, %3 = brand, %4 = material</extracomment>
        <translation>Eigene Farbe löschen</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="351"/>
        <source>Delete the own color %1 (%2) of %3 %4 from the color list? The form keeps its values.</source>
        <translation>Die eigene Farbe %1 (%2) von %3 %4 aus der Farbliste löschen? Das Formular behält seine Werte.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="355"/>
        <source>Delete</source>
        <translation>Löschen</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="370"/>
        <source>Own color %1 deleted.</source>
        <extracomment>%1 = color name</extracomment>
        <translation>Eigene Farbe %1 gelöscht.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="387"/>
        <location filename="../src/ui/filamentchecks.cpp" line="407"/>
        <source>Keep both</source>
        <translation>Beide behalten</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="402"/>
        <source>Name of the new color (saved as own color of %1 %2):</source>
        <extracomment>%1 = brand, %2 = material</extracomment>
        <translation>Name der neuen Farbe (wird als eigene Farbe von %1 %2 gespeichert):</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="405"/>
        <source>New color</source>
        <translation>Neue Farbe</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="406"/>
        <source>Save as own color</source>
        <translation>Als eigene Farbe speichern</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="416"/>
        <source>Enter a name.</source>
        <translation>Bitte einen Namen eingeben.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="418"/>
        <source>%1 is a SpoolmanDB color; choose another name.</source>
        <translation>%1 ist eine SpoolmanDB-Farbe; bitte einen anderen Namen wählen.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="438"/>
        <source>%1 Material set to %2.</source>
        <extracomment>%1 = reason, %2 = material</extracomment>
        <translation>%1 Material auf %2 gesetzt.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="447"/>
        <source>No brand is chosen, so there is no SpoolmanDB material list.</source>
        <translation>Kein Hersteller gewählt, daher gibt es keine SpoolmanDB-Materialliste.</translation>
    </message>
    <message>
        <location filename="../src/ui/filamentchecks.cpp" line="449"/>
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
        <location filename="../src/core/firmwareflasher.cpp" line="588"/>
        <source>If flashing fails, press the reset button twice quickly and flash again.</source>
        <translation>Schlägt das Flashen fehl, die Reset-Taste zweimal kurz hintereinander drücken und erneut flashen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="590"/>
        <source>Hold BOOT0, press and release NRST, then release BOOT0. The board then waits in its DFU boot loader.</source>
        <translation>BOOT0 gedrückt halten, NRST drücken und loslassen, dann BOOT0 loslassen. Das Board wartet dann in seinem DFU-Bootloader.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="594"/>
        <source>Disconnect 24 V first: on V1.1 the boot loader switches the heater on. Hold BOOT, press and release RST, then release BOOT. The board then waits in its DFU boot loader.</source>
        <translation>Zuerst die 24 V trennen: Bei V1.1 schaltet der Bootloader die Heizung ein. BOOT gedrückt halten, RST drücken und loslassen, dann BOOT loslassen. Das Board wartet dann in seinem DFU-Bootloader.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="598"/>
        <source>Hold BOOT (BOOT0), press and release RESET (RST), then release BOOT. The board then waits in its DFU boot loader.</source>
        <translation>BOOT (BOOT0) gedrückt halten, RESET (RST) drücken und loslassen, dann BOOT loslassen. Das Board wartet dann in seinem DFU-Bootloader.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="601"/>
        <source>If no drive appears: hold BOOT while connecting USB, or hold BOOT and press RESET.</source>
        <translation>Erscheint kein Laufwerk: BOOT beim Anschließen von USB gedrückt halten, oder BOOT gedrückt halten und RESET drücken.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="605"/>
        <source>If the controller does not enter its boot loader by itself: hold BOOT (FLASH on NodeMCU boards), press and release EN or RST, release BOOT and flash again. After writing, press EN or RST once if the controller does not restart.</source>
        <translation>Wechselt der Controller nicht von selbst in seinen Bootloader: BOOT gedrückt halten (bei NodeMCU-Boards FLASH), EN oder RST drücken und loslassen, BOOT loslassen und erneut flashen. Startet der Controller nach dem Schreiben nicht neu, einmal EN oder RST drücken.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="715"/>
        <source>Connect to the controller</source>
        <translation>Mit dem Controller verbinden</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="717"/>
        <source>Detect the chip</source>
        <translation>Chip erkennen</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="719"/>
        <source>Start the flasher stub</source>
        <translation>Flash-Hilfsprogramm (Stub) starten</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="721"/>
        <source>Change the transfer speed</source>
        <translation>Übertragungsgeschwindigkeit umstellen</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="723"/>
        <source>Configure the flash memory</source>
        <translation>Flash-Speicher einstellen</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="725"/>
        <location filename="../src/core/firmwareflasher.cpp" line="742"/>
        <source>Erase the flash memory</source>
        <translation>Flash-Speicher löschen</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="727"/>
        <location filename="../src/core/firmwareflasher.cpp" line="738"/>
        <location filename="../src/core/firmwareflasher.cpp" line="987"/>
        <source>Write the firmware</source>
        <translation>Firmware schreiben</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="729"/>
        <location filename="../src/core/firmwareflasher.cpp" line="740"/>
        <source>Verify the written data</source>
        <translation>Geschriebene Daten prüfen</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="731"/>
        <location filename="../src/core/firmwareflasher.cpp" line="1027"/>
        <location filename="../src/core/firmwareflasher.cpp" line="1223"/>
        <source>Wait for the chip to reconnect</source>
        <translation>Warten, bis sich der Chip wieder meldet</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="734"/>
        <source>Restart the controller</source>
        <translation>Controller neu starten</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="750"/>
        <source>This microcontroller is not flashed with UF2 files.</source>
        <translation>Dieser Mikrocontroller wird nicht mit UF2-Dateien geflasht.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="752"/>
        <location filename="../src/core/firmwareflasher.cpp" line="759"/>
        <source>Not a UF2 file.</source>
        <translation>Keine UF2-Datei.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="763"/>
        <location filename="../src/core/firmwareflasher.cpp" line="777"/>
        <source>The UF2 file is not for the %1.</source>
        <translation>Die UF2-Datei ist nicht für den %1.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="770"/>
        <source>The firmware lies outside the application area of the %1 (0x%2 to 0x%3).</source>
        <translation>Die Firmware liegt außerhalb des Anwendungsbereichs des %1 (0x%2 bis 0x%3).</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="797"/>
        <source>Not a valid Intel HEX file.</source>
        <translation>Keine gültige Intel-HEX-Datei.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="806"/>
        <source>The firmware file is empty.</source>
        <translation>Die Firmware-Datei ist leer.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="919"/>
        <source>%1 could not be read: %2</source>
        <translation>%1 konnte nicht gelesen werden: %2</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="934"/>
        <source>Boot loader drive %1 belongs to another board than the one on %2; it is not used.</source>
        <extracomment>%1 = drive, %2 = serial port</extracomment>
        <translation>Bootloader-Laufwerk %1 gehört zu einem anderen Board als dem an %2; es wird nicht benutzt.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="939"/>
        <location filename="../src/core/firmwareflasher.cpp" line="1108"/>
        <source>Restart the controller into its boot loader</source>
        <translation>Controller in seinen Bootloader neu starten</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="943"/>
        <location filename="../src/core/firmwareflasher.cpp" line="1110"/>
        <source>%1 could not be opened for the boot loader reset: %2</source>
        <translation>%1 ließ sich für den Neustart in den Bootloader nicht öffnen: %2</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="946"/>
        <source>Wait for the boot loader drive</source>
        <translation>Auf das Bootloader-Laufwerk warten</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="957"/>
        <source>Several boot loader drives fit: %1. Leave only the board to be flashed in its boot loader.</source>
        <extracomment>%1 = drives</extracomment>
        <translation>Mehrere Bootloader-Laufwerke passen: %1. Nur das Board, das beschrieben werden soll, im Bootloader lassen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="967"/>
        <source>No boot loader drive of the %1 found. Press the reset button twice quickly, wait until its drive appears (on Linux it must be mounted) and flash again.</source>
        <translation>Kein Bootloader-Laufwerk des %1 gefunden. Die Reset-Taste zweimal kurz hintereinander drücken, warten, bis sein Laufwerk erscheint (unter Linux muss es eingehängt sein), und erneut flashen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="972"/>
        <source>No boot loader drive of the %1 found. Hold BOOT while connecting USB, or hold BOOT and press RESET, wait until its drive appears (on Linux it must be mounted) and flash again.</source>
        <translation>Kein Bootloader-Laufwerk des %1 gefunden. BOOT beim Anschließen von USB gedrückt halten oder BOOT gedrückt halten und RESET drücken, warten, bis sein Laufwerk erscheint (unter Linux muss es eingehängt sein), und erneut flashen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="978"/>
        <source>No boot loader drive of the %1 found. Hold BOOTSEL while plugging the board in, wait until its drive appears (on Linux it must be mounted) and flash again.</source>
        <translation>Kein Bootloader-Laufwerk des %1 gefunden. BOOTSEL beim Einstecken des Boards gedrückt halten, warten, bis sein Laufwerk erscheint (unter Linux muss es eingehängt sein), und erneut flashen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="986"/>
        <source>Boot loader drive: %1</source>
        <translation>Bootloader-Laufwerk: %1</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="996"/>
        <location filename="../src/core/firmwareflasher.cpp" line="1011"/>
        <source>Writing to %1 failed: %2</source>
        <translation>Schreiben nach %1 fehlgeschlagen: %2</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="1022"/>
        <source>The drive reported an error after the last block; the board may already have restarted.</source>
        <translation>Das Laufwerk meldete nach dem letzten Block einen Fehler; das Board ist womöglich schon neu gestartet.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="1053"/>
        <source>The drive reported an error after the last block and the board did not come back; the firmware is probably not written.</source>
        <translation>Das Laufwerk meldete nach dem letzten Block einen Fehler, und das Board hat sich nicht wieder gemeldet; die Firmware ist wahrscheinlich nicht geschrieben.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="1058"/>
        <location filename="../src/core/firmwareflasher.cpp" line="1188"/>
        <source>The reader did not come back as a serial port; connect it manually.</source>
        <translation>Der Reader hat sich nicht wieder als serieller Port gemeldet; bitte von Hand verbinden.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="1143"/>
        <source>No boot loader port appeared; trying %1.</source>
        <translation>Es erschien kein Bootloader-Port; versuche %1.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="1158"/>
        <source>The boot loader did not appear as a serial port. Press the reset button twice quickly and flash again.</source>
        <translation>Der Bootloader hat sich nicht als serieller Port gemeldet. Die Reset-Taste zweimal kurz hintereinander drücken und erneut flashen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="1148"/>
        <location filename="../src/core/firmwareflasher.cpp" line="1163"/>
        <source>Boot loader port: %1</source>
        <translation>Bootloader-Port: %1</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="1169"/>
        <source>%1 could not be started.</source>
        <translation>%1 konnte nicht gestartet werden.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="1204"/>
        <location filename="../src/core/firmwareflasher.cpp" line="1206"/>
        <location filename="../src/core/firmwareflasher.cpp" line="1265"/>
        <source>Cancelled.</source>
        <translation>Abgebrochen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="1267"/>
        <source>%1 crashed.</source>
        <translation>%1 ist abgestürzt.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="1271"/>
        <source>%1 ended with code %2.</source>
        <translation>%1 endete mit Code %2.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="1277"/>
        <source>%1 failed (%2); trying the older boot loader settings.</source>
        <translation>%1 fehlgeschlagen (%2); versuche die Einstellungen des älteren Bootloaders.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareflasher.cpp" line="1291"/>
        <source>%1 could not be started: %2</source>
        <translation>%1 konnte nicht gestartet werden: %2</translation>
    </message>
</context>
<context>
    <name>FirmwareSender</name>
    <message>
        <location filename="../src/core/firmwaresender.cpp" line="70"/>
        <source>The connection to the reader was lost.</source>
        <translation>Die Verbindung zum Reader ist abgebrochen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwaresender.cpp" line="75"/>
        <source>The reader restarted.</source>
        <translation>Der Reader hat neu gestartet.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwaresender.cpp" line="101"/>
        <source>The file is not a complete firmware image.</source>
        <translation>Die Datei ist kein vollständiges Firmware-Image.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwaresender.cpp" line="124"/>
        <location filename="../src/core/firmwaresender.cpp" line="176"/>
        <location filename="../src/core/firmwaresender.cpp" line="225"/>
        <source>Cancelled.</source>
        <translation>Abgebrochen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwaresender.cpp" line="155"/>
        <location filename="../src/core/firmwaresender.cpp" line="194"/>
        <location filename="../src/core/firmwaresender.cpp" line="204"/>
        <source>The reader does not take the firmware.</source>
        <translation>Der Reader nimmt die Firmware nicht an.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwaresender.cpp" line="219"/>
        <source>The reader does not answer.</source>
        <translation>Der Reader antwortet nicht.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwaresender.cpp" line="154"/>
        <source>Flash firmware</source>
        <translation>Firmware flashen</translation>
    </message>
</context>
<context>
    <name>FirmwareUpdate</name>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="141"/>
        <source>the OmniSpool firmware v%1 (protocol %2)</source>
        <translation>die OmniSpool-Firmware v%1 (Protokoll %2)</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="150"/>
        <source>Write %1 to the %2 on %3?

The board restarts into its boot loader and the firmware is copied to its drive. If no drive appears, hold BOOTSEL while plugging the board in. Tags are not touched.</source>
        <translation>%1 auf den %2 an %3 schreiben?

Das Board startet in seinen Bootloader neu und die Firmware wird auf sein Laufwerk kopiert. Erscheint kein Laufwerk, BOOTSEL beim Einstecken des Boards gedrückt halten. Tags werden nicht verändert.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="155"/>
        <source>Write %1 to the %2?

The firmware is copied to the drive of its boot loader: hold BOOTSEL while plugging the board in. Tags are not touched.</source>
        <translation>%1 auf den %2 schreiben?

Die Firmware wird auf das Laufwerk seines Bootloaders kopiert: BOOTSEL beim Einstecken des Boards gedrückt halten. Tags werden nicht verändert.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="159"/>
        <source>Write %1 to the %2 on %3?

The firmware is copied to the drive of the board&apos;s boot loader. Tags are not touched.</source>
        <translation>%1 auf den %2 an %3 schreiben?

Die Firmware wird auf das Laufwerk des Board-Bootloaders kopiert. Tags werden nicht verändert.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="162"/>
        <source>Write %1 to the %2?

The firmware is copied to the drive of the board&apos;s boot loader. Tags are not touched.</source>
        <translation>%1 auf den %2 schreiben?

Die Firmware wird auf das Laufwerk des Bootloaders des Boards kopiert. Tags werden nicht verändert.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="166"/>
        <source>Write %1 to the %2?

The firmware on the controller is replaced. Tags are not touched.</source>
        <translation>%1 auf den %2 schreiben?

Die Firmware auf dem Controller wird ersetzt. Tags werden nicht verändert.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="169"/>
        <source>Write %1 to the %2 on %3?

The firmware on the controller is replaced. Tags are not touched.</source>
        <translation>%1 auf den %2 an %3 schreiben?

Die Firmware auf dem Controller wird ersetzt. Tags werden nicht verändert.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="187"/>
        <source>Your file manager may open a window for the boot loader drive; you can close it.</source>
        <translation>Der Dateimanager öffnet dabei vielleicht ein Fenster für das Bootloader-Laufwerk; es kann geschlossen werden.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="210"/>
        <source>The reader has not identified itself yet; try again in a moment.</source>
        <translation>Der Reader hat sich noch nicht gemeldet; gleich noch einmal versuchen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="323"/>
        <source>Nothing written.</source>
        <translation>Nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="238"/>
        <location filename="../src/core/firmwareupdate.cpp" line="239"/>
        <source>No serial port selected.</source>
        <translation>Kein serieller Port gewählt.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="65"/>
        <location filename="../src/core/firmwareupdate.cpp" line="648"/>
        <source>The reader does not answer.</source>
        <translation>Der Reader antwortet nicht.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="100"/>
        <location filename="../src/core/firmwareupdate.cpp" line="648"/>
        <location filename="../src/core/firmwareupdate.cpp" line="712"/>
        <source>The connection to the reader was lost.</source>
        <translation>Die Verbindung zum Reader ist abgebrochen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="136"/>
        <source>latest OmniSpool release</source>
        <translation>neuestes OmniSpool-Release</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="177"/>
        <source>This firmware is only for the %1; on another board it may drive pins that are wired differently.</source>
        <extracomment>%1 = board, e.g. ESP32-S3 (LCDWIKI ES3C40P)</extracomment>
        <translation>Diese Firmware ist nur für %1; auf einem anderen Board kann sie Pins ansteuern, die dort anders verdrahtet sind.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="228"/>
        <source>The firmware of this reader takes no update over Wi-Fi; connect it over USB.</source>
        <translation>Die Firmware dieses Readers nimmt kein Update über WLAN an; ihn über USB verbinden.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="229"/>
        <location filename="../src/core/firmwareupdate.cpp" line="429"/>
        <source>Connect to the reader first.</source>
        <translation>Zuerst mit dem Reader verbinden.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="251"/>
        <source>esptool not found. OmniSpool ships it when built with OMNISPOOL_FETCH_ESPTOOL; otherwise install esptool 5 or newer.</source>
        <translation>esptool nicht gefunden. OmniSpool liefert es mit, wenn es mit OMNISPOOL_FETCH_ESPTOOL gebaut wird; sonst esptool 5 oder neuer installieren.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="256"/>
        <source>%1 not found. OmniSpool ships it when built with OMNISPOOL_FETCH_ARDUINO_TOOLS; otherwise install %1.</source>
        <extracomment>%1 = avrdude, dfu-util or bossac</extracomment>
        <translation>%1 nicht gefunden. OmniSpool liefert es mit, wenn es mit OMNISPOOL_FETCH_ARDUINO_TOOLS gebaut wird; sonst %1 installieren.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="266"/>
        <source>This program has no firmware for the %1. Missing: %2. A build with -DOMNISPOOL_BUILD_FIRMWARE=ON adds it if arduino-cli and the Arduino core of the board are installed (README, Building).</source>
        <extracomment>%1 = board, %2 = files</extracomment>
        <translation>Dieses Programm bringt keine Firmware für %1 mit. Es fehlen: %2. Ein Build mit -DOMNISPOOL_BUILD_FIRMWARE=ON legt sie dazu, wenn arduino-cli und das Arduino-Paket des Boards installiert sind (README, Building).</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="337"/>
        <source>The reader runs firmware for the %1, not for the %2; choose the %1 to update it.</source>
        <extracomment>%1 = reader firmware board, %2 = chosen board</extracomment>
        <translation>Der Reader hat Firmware für %1, nicht für %2; zum Aktualisieren %1 wählen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="344"/>
        <source>The reader reports the board %1, which this program does not know or which does not fit its chip.</source>
        <extracomment>%1 = board id the reader firmware reports</extracomment>
        <translation>Der Reader meldet das Board %1, das dieses Programm nicht kennt oder das nicht zu seinem Chip passt.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="353"/>
        <location filename="../src/core/firmwareupdate.cpp" line="453"/>
        <source>The firmware is already being written.</source>
        <translation>Die Firmware wird schon geschrieben.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="361"/>
        <source>The reader cannot update itself over Wi-Fi.</source>
        <translation>Der Reader kann sich nicht über WLAN aktualisieren.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="377"/>
        <source>%1 is not used to flash the %2.</source>
        <extracomment>%1 = serial port, %2 = board</extracomment>
        <translation>%1 wird zum Flashen des %2 nicht benutzt.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="385"/>
        <location filename="../src/core/firmwareupdate.cpp" line="397"/>
        <source>Cancelled.</source>
        <translation>Abgebrochen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="389"/>
        <location filename="../src/core/firmwareupdate.cpp" line="441"/>
        <location filename="../src/core/firmwareupdate.cpp" line="448"/>
        <location filename="../src/core/firmwareupdate.cpp" line="531"/>
        <location filename="../src/core/firmwareupdate.cpp" line="554"/>
        <location filename="../src/core/firmwareupdate.cpp" line="589"/>
        <location filename="../src/core/firmwareupdate.cpp" line="602"/>
        <source>Flash firmware</source>
        <translation>Firmware flashen</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="390"/>
        <source>Flash</source>
        <translation>Flashen</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="406"/>
        <source>Another action is still running (%1).</source>
        <translation>Es läuft noch eine andere Aktion (%1).</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="439"/>
        <source>Flashing %1 via the boot loader drive ...</source>
        <translation>Flashe %1 über das Bootloader-Laufwerk ...</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="440"/>
        <location filename="../src/core/firmwareupdate.cpp" line="447"/>
        <location filename="../src/core/firmwareupdate.cpp" line="558"/>
        <location filename="../src/core/firmwareupdate.cpp" line="593"/>
        <source>Flashing ...</source>
        <translation>Flashe ...</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="445"/>
        <source>Flashing %1 ...</source>
        <translation>Flashe %1 ...</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="446"/>
        <source>Flashing %1 onto %2 ...</source>
        <translation>Flashe %1 auf %2 ...</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="454"/>
        <source>Flashing could not be started.</source>
        <translation>Das Flashen ließ sich nicht starten.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="462"/>
        <location filename="../src/core/firmwareupdate.cpp" line="610"/>
        <location filename="../src/core/firmwareupdate.cpp" line="684"/>
        <location filename="../src/core/firmwareupdate.cpp" line="685"/>
        <source>Flashing cancelled.</source>
        <translation>Flashen abgebrochen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="463"/>
        <source>Flashing cancelled. The board may have no working firmware now; flash it again.</source>
        <translation>Flashen abgebrochen. Das Board hat jetzt womöglich keine lauffähige Firmware; bitte erneut flashen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="516"/>
        <location filename="../src/core/firmwareupdate.cpp" line="623"/>
        <location filename="../src/core/firmwareupdate.cpp" line="688"/>
        <source>Flashing failed.</source>
        <translation>Flashen fehlgeschlagen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="519"/>
        <location filename="../src/core/firmwareupdate.cpp" line="690"/>
        <source>Flashing failed: %1</source>
        <translation>Flashen fehlgeschlagen: %1</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="484"/>
        <location filename="../src/core/firmwareupdate.cpp" line="664"/>
        <source>Firmware written.</source>
        <translation>Firmware geschrieben.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="135"/>
        <source>firmware v%1</source>
        <translation>Firmware v%1</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="135"/>
        <source>firmware that tells no version</source>
        <translation>Firmware ohne Versionsangabe</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="138"/>
        <source>Install %1 on the %2 over Wi-Fi?

Source: %3
The reader loads the file and restarts. Tags are not touched.</source>
        <extracomment>%1 = firmware v42, %2 = board, %3 = release or address</extracomment>
        <translation>%1 über WLAN auf dem %2 installieren?

Quelle: %3
Der Reader lädt die Datei und startet neu. Tags bleiben unberührt.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="485"/>
        <source>Firmware written. Connect the reader to check its version.</source>
        <translation>Firmware geschrieben. Reader verbinden, um die Version zu prüfen.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="490"/>
        <source>Firmware written. Connecting to %1 ...</source>
        <translation>Firmware geschrieben. Verbinde mit %1 ...</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="495"/>
        <source>Could not open %1: %2</source>
        <translation>%1 konnte nicht geöffnet werden: %2</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="505"/>
        <source>The reader has not reported yet. If the controller did not restart after flashing, press EN or RST once.</source>
        <translation>Der Reader hat sich noch nicht gemeldet. Ist der Controller nach dem Flashen nicht neu gestartet, einmal EN oder RST drücken.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="590"/>
        <source>Load the firmware over Wi-Fi</source>
        <translation>Firmware über WLAN laden</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="655"/>
        <source>Firmware written; the reader restarts with it. Do not unplug it now, connect again in a moment.</source>
        <translation>Firmware geschrieben; der Reader startet damit neu. Jetzt nicht abziehen, gleich wieder verbinden.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="712"/>
        <source>The reader restarted.</source>
        <translation>Der Reader hat neu gestartet.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="649"/>
        <location filename="../src/core/firmwareupdate.cpp" line="714"/>
        <source>It is not known whether it has the new firmware.</source>
        <translation>Ob er die neue Firmware hat, ist nicht bekannt.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="735"/>
        <source>The reader reports firmware v%1 as before. If the new file did not start, the old one still runs.</source>
        <translation>Der Reader meldet wie zuvor Firmware v%1. Ist die neue Datei nicht gestartet, läuft noch die alte.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="737"/>
        <source>The reader restarted with firmware v%1.</source>
        <translation>Der Reader ist mit Firmware v%1 neu gestartet.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="743"/>
        <source>OK: the reader runs the new firmware v%1.</source>
        <translation>OK: Der Reader läuft mit der neuen Firmware v%1.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="748"/>
        <source>Warning: the reader reports firmware v%1, expected v%2.</source>
        <translation>Warnung: Der Reader meldet Firmware v%1, erwartet v%2.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="302"/>
        <source>Firmware update available: the reader runs v%1, this program ships v%2.</source>
        <translation>Firmware-Update verfügbar: Der Reader hat v%1, dieses Programm liefert v%2 mit.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="592"/>
        <source>The reader loads the firmware over Wi-Fi ...</source>
        <translation>Der Reader lädt die Firmware über WLAN ...</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="685"/>
        <location filename="../src/core/firmwareupdate.cpp" line="690"/>
        <location filename="../src/core/firmwareupdate.cpp" line="713"/>
        <source>The reader keeps its firmware.</source>
        <translation>Der Reader behält seine Firmware.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="561"/>
        <location filename="../src/core/firmwareupdate.cpp" line="604"/>
        <source>The reader does not take the firmware.</source>
        <translation>Der Reader nimmt die Firmware nicht an.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="557"/>
        <source>The running firmware takes the update; no boot button needed.</source>
        <translation>Die laufende Firmware übernimmt das Update; keine Boot-Taste nötig.</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="532"/>
        <source>Ask the running firmware</source>
        <translation>Laufende Firmware fragen</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="559"/>
        <source>Write the firmware</source>
        <translation>Firmware schreiben</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="577"/>
        <source>Restart the controller</source>
        <translation>Controller neu starten</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="543"/>
        <source>%1 could not be read: %2</source>
        <translation>%1 konnte nicht gelesen werden: %2</translation>
    </message>
    <message>
        <location filename="../src/core/firmwareupdate.cpp" line="656"/>
        <source>Firmware written, but the reader has not reported yet. Unplug it, plug it in again and connect.</source>
        <translation>Firmware geschrieben, aber der Reader hat sich noch nicht gemeldet. Einmal abziehen, wieder anstecken und verbinden.</translation>
    </message>
</context>
<context>
    <name>Hints</name>
    <message>
        <location filename="../src/ui/uihelpers.cpp" line="127"/>
        <source>Hint: %1 shows what is on the tag and resets it where possible.</source>
        <extracomment>%1 = link to the reset</extracomment>
        <translation>Hinweis: %1 zeigt, was auf dem Tag ist, und setzt es zurück, wo das möglich ist.</translation>
    </message>
    <message>
        <location filename="../src/ui/uihelpers.cpp" line="129"/>
        <source>Diagnostics → Tools → Reset tag</source>
        <translation>Diagnose → Werkzeuge → Tag zurücksetzen</translation>
    </message>
    <message>
        <location filename="../src/ui/uihelpers.cpp" line="157"/>
        <source>Hint: %1 shows what is on the tag.</source>
        <extracomment>%1 = link to the analysis</extracomment>
        <translation>Hinweis: %1 zeigt, was auf dem Tag ist.</translation>
    </message>
    <message>
        <location filename="../src/ui/uihelpers.cpp" line="158"/>
        <source>Diagnostics → Tag analysis → Analyse tag</source>
        <translation>Diagnose → Tag-Analyse → Tag analysieren</translation>
    </message>
</context>
<context>
    <name>MainWindow</name>
    <message>
        <location filename="../src/mainwindow.cpp" line="47"/>
        <source>Passwords saved on the device: %1 new, %2 of them renamed (name already used).</source>
        <extracomment>%1 = new entries, %2 = of them renamed</extracomment>
        <translation>Passwörter auf dem Gerät gespeichert: %1 neu, davon %2 umbenannt (Name schon vergeben).</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="53"/>
        <source>OmniSpool %1 - RFID spool tags</source>
        <extracomment>%1 = version number, e.g. 0.0.1</extracomment>
        <translation>OmniSpool %1 – RFID-Tags für Filamentspulen</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="79"/>
        <source>Diagnostics</source>
        <translation>Diagnose</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="95"/>
        <source>Reader connected.</source>
        <translation>Reader verbunden.</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="95"/>
        <source>Reader disconnected.</source>
        <translation>Reader getrennt.</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="99"/>
        <source>Reader ready (%1, firmware v%2).</source>
        <translation>Reader bereit (%1, Firmware v%2).</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="101"/>
        <source>The reader firmware is older than this program (protocol %1, needed %2). Please flash the current firmware.</source>
        <translation>Die Reader-Firmware ist älter als dieses Programm (Protokoll %1, benötigt %2). Bitte die aktuelle Firmware flashen.</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="121"/>
        <source>Filament database loaded: %1 manufacturers, as of %2.</source>
        <translation>Filament-Datenbank geladen: %1 Hersteller, Stand %2.</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="124"/>
        <source>Filament database not found. Load it in the OpenSpool tab.</source>
        <translation>Filament-Datenbank nicht gefunden. Im Tab OpenSpool laden.</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="125"/>
        <source>Bambu dump database: %1 dumps.</source>
        <translation>Bambu-Dump-Datenbank: %1 Dumps.</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="130"/>
        <source>&amp;Language</source>
        <translation>&amp;Sprache (Language)</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="136"/>
        <source>&amp;System language</source>
        <translation>&amp;Systemsprache</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="150"/>
        <source>Language</source>
        <translation>Sprache</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="151"/>
        <source>The new language is used after restarting OmniSpool.</source>
        <translation>Die neue Sprache gilt nach einem Neustart von OmniSpool.</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="154"/>
        <source>&amp;Passwords</source>
        <translation>&amp;Passwörter</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="156"/>
        <source>&amp;Export NTAG passwords...</source>
        <translation>NTAG-Passwörter &amp;exportieren …</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="159"/>
        <source>&amp;Import NTAG passwords...</source>
        <translation>NTAG-Passwörter &amp;importieren …</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="162"/>
        <source>&amp;Send to the display device...</source>
        <translation>An das Display-Gerät &amp;senden …</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="178"/>
        <source>%1 (not available: built without libsodium)</source>
        <translation>%1 (nicht verfügbar: ohne libsodium gebaut)</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="185"/>
        <source>No saved passwords to export.</source>
        <translation>Keine gespeicherten Passwörter zum Exportieren.</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="188"/>
        <source>Export NTAG passwords</source>
        <translation>NTAG-Passwörter exportieren</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="190"/>
        <location filename="../src/mainwindow.cpp" line="206"/>
        <source>Password export (*.json)</source>
        <translation>Passwort-Export (*.json)</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="199"/>
        <source>NTAG passwords exported (encrypted): %1</source>
        <translation>NTAG-Passwörter exportiert (verschlüsselt): %1</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="205"/>
        <source>Import NTAG passwords</source>
        <translation>NTAG-Passwörter importieren</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="217"/>
        <source>NTAG passwords imported: %1 new, %2 of them renamed (name already used).</source>
        <extracomment>%1 = new entries, %2 = of them renamed</extracomment>
        <translation>NTAG-Passwörter importiert: %1 neu, davon %2 umbenannt (Name schon vergeben).</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="228"/>
        <source>No saved passwords to send.</source>
        <translation>Keine gespeicherten Passwörter zum Senden.</translation>
    </message>
    <message>
        <location filename="../src/mainwindow.cpp" line="236"/>
        <source>Sending the passwords. Confirm it on the screen of the device.</source>
        <translation>Die Passwörter werden gesendet. Am Bildschirm des Geräts bestätigen.</translation>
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
        <translation>NDEF braucht einen MIFARE-Classic-1K- oder -4K-Tag.</translation>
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
        <translation>%1: prüfen, ob der Tag leer ist</translation>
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
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="178"/>
        <source>No MAD found, checking for a blank tag.</source>
        <translation>Keine MAD gefunden, prüfe auf einen leeren Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="184"/>
        <source>The tag is not NDEF formatted (the MAD key was not accepted).</source>
        <translation>Der Tag ist nicht NDEF-formatiert (der MAD-Schlüssel wurde nicht angenommen).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="188"/>
        <source>MAD2 (sector 16) does not accept the MAD key.</source>
        <translation>MAD2 (Sektor 16) nimmt den MAD-Schlüssel nicht an.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="310"/>
        <source>The tag is only partly formatted; writing it completely.</source>
        <translation>Der Tag ist nur teilweise formatiert; er wird vollständig geschrieben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="348"/>
        <source>The tag is neither blank nor NDEF formatted: sector %1 does not accept the transport key.</source>
        <extracomment>%1 = sector number</extracomment>
        <translation>Der Tag ist weder leer noch NDEF-formatiert: Sektor %1 nimmt den Transportschlüssel nicht an.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="208"/>
        <source>Sector %1 does not accept the NDEF key.</source>
        <translation>Sektor %1 nimmt den NDEF-Schlüssel nicht an.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="209"/>
        <source>An NDEF sector does not accept the NDEF key.</source>
        <translation>Ein NDEF-Sektor nimmt den NDEF-Schlüssel nicht an.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="249"/>
        <source>No NDEF message on the tag.</source>
        <translation>Keine NDEF-Nachricht auf dem Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="212"/>
        <source>The NDEF sectors do not accept the NDEF key A.</source>
        <translation>Die NDEF-Sektoren nehmen den NDEF-Schlüssel A nicht an.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="416"/>
        <source>Key B found.</source>
        <translation>Schlüssel B gefunden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="270"/>
        <source>The MAD lists other applications. OmniSpool does not overwrite them.</source>
        <translation>Die MAD führt andere Anwendungen. OmniSpool überschreibt sie nicht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="273"/>
        <source>The tag uses a different NDEF sector layout. OmniSpool needs every sector for NDEF.</source>
        <translation>Der Tag nutzt eine andere NDEF-Sektoraufteilung. OmniSpool braucht jeden Sektor für NDEF.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="293"/>
        <source>Sector %1 is not in transport configuration; OmniSpool cannot format it.</source>
        <extracomment>%1 = sector number</extracomment>
        <translation>Sektor %1 ist nicht im Auslieferungszustand; OmniSpool kann ihn nicht formatieren.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="306"/>
        <source>Blank tag, formatting it for NDEF.</source>
        <translation>Leerer Tag, formatiere ihn für NDEF.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="338"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="358"/>
        <source>The tag is locked (read-only) for good.</source>
        <translation>Der Tag ist dauerhaft gesperrt (nur lesbar).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="360"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="403"/>
        <source>The access bits of the NDEF sectors do not allow writing with key B.</source>
        <translation>Die Zugriffsbits der NDEF-Sektoren erlauben kein Schreiben mit Schlüssel B.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="406"/>
        <source>The tag is protected with a password that is not known. Enter the tag password.</source>
        <translation>Der Tag ist mit einem unbekannten Passwort geschützt. Bitte das Tag-Passwort angeben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="430"/>
        <source>MAD sector %1 needs a change, but its key B is not known.</source>
        <extracomment>%1 = sector number</extracomment>
        <translation>Der MAD-Sektor %1 müsste geändert werden, aber sein Schlüssel B ist nicht bekannt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="520"/>
        <source>The data is written completely, but locking stopped at sector %1: %2 Sectors locked before it stay locked for good, the others are still writable. The tag stays readable.</source>
        <extracomment>%1 = sector number, %2 = reason</extracomment>
        <translation>Die Daten sind vollständig geschrieben, aber das Sperren brach bei Sektor %1 ab: %2 Davor gesperrte Sektoren bleiben dauerhaft gesperrt, die übrigen sind noch beschreibbar. Der Tag bleibt lesbar.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="529"/>
        <source>The sector does not accept the key.</source>
        <translation>Der Sektor nimmt den Schlüssel nicht an.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="542"/>
        <source>The reader reported an unexpected block.</source>
        <translation>Der Reader hat einen unerwarteten Block gemeldet.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="436"/>
        <source>MAD sector %1 is already correct; it keeps its keys and access bits (its key B is not known).</source>
        <extracomment>%1 = sector number</extracomment>
        <translation>MAD-Sektor %1 ist schon richtig; er behält seine Schlüssel und Zugriffsbits (sein Schlüssel B ist unbekannt).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcNdef.cpp" line="531"/>
        <source>Sector %1 does not accept the key. The tag may be partly written; write it again.</source>
        <extracomment>%1 = sector number</extracomment>
        <translation>Sektor %1 nimmt den Schlüssel nicht an. Der Tag ist eventuell teilweise beschrieben; bitte erneut schreiben.</translation>
    </message>
</context>
<context>
    <name>MfcResetJob</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="36"/>
        <source>Invalid reset request (UID or keys).</source>
        <translation>Ungültiger Auftrag zum Zurücksetzen (UID oder Schlüssel).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="246"/>
        <source>The reader did not accept the command.</source>
        <translation>Der Reader hat den Befehl nicht angenommen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="62"/>
        <source>Sector %1: reset keys and access bits with key A %2 of %3</source>
        <extracomment>%1 = sector, %2 = key number, %3 = number of keys</extracomment>
        <translation>Sektor %1: Schlüssel und Zugriffsbits mit Schlüssel A %2 von %3 zurücksetzen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="67"/>
        <source>Sector %1: reset the access bits with key B %2 of %3</source>
        <extracomment>%1 = sector, %2 = key number, %3 = number of keys</extracomment>
        <translation>Sektor %1: Zugriffsbits mit Schlüssel B %2 von %3 zurücksetzen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="72"/>
        <source>Sector %1: reset the keys</source>
        <extracomment>%1 = sector</extracomment>
        <translation>Sektor %1: Schlüssel zurücksetzen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="75"/>
        <source>Sector %1: clear the data blocks</source>
        <extracomment>%1 = sector</extracomment>
        <translation>Sektor %1: Datenblöcke löschen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="78"/>
        <source>Sector %1: check the transport state</source>
        <extracomment>%1 = sector</extracomment>
        <translation>Sektor %1: Transportzustand prüfen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="80"/>
        <source>Check whether the tag is still on the reader</source>
        <translation>Prüfen, ob der Tag noch auf dem Reader liegt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="155"/>
        <source>Sector %1: no known key B may change the access bits. A tag never returns key B; it has to come from a dump.</source>
        <extracomment>%1 = sector number</extracomment>
        <translation>Sektor %1: Kein bekannter Schlüssel B darf die Zugriffsbits ändern. Ein Tag gibt Schlüssel B nie heraus; er muss aus einem Dump kommen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="251"/>
        <source>The reader did not answer.</source>
        <translation>Der Reader hat nicht geantwortet.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="180"/>
        <source>Sector %1 opens with none of the known keys A.</source>
        <extracomment>%1 = sector number</extracomment>
        <translation>Sektor %1 öffnet sich mit keinem der bekannten Schlüssel A.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="214"/>
        <source>Sector %1 does not read back in the transport state.</source>
        <extracomment>%1 = sector number</extracomment>
        <translation>Sektor %1 liest sich nicht im Transportzustand zurück.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfcReset.cpp" line="236"/>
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
        <location filename="../src/ui/passworddialogs.cpp" line="93"/>
        <source>Not remembered: write down all digits. Without them a protected tag cannot be changed any more.</source>
        <translation>Nicht gemerkt: Alle Ziffern aufschreiben. Ohne sie lässt sich ein geschützter Tag nicht mehr ändern.</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="45"/>
        <source>Remember in the system password store</source>
        <translation>Im Passwortspeicher des Systems merken</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="49"/>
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
        <location filename="../src/ui/passworddialogs.cpp" line="91"/>
        <source>The password is stored in the system password store.</source>
        <translation>Das Passwort wird im Passwortspeicher des Systems abgelegt.</translation>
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
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="137"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="616"/>
        <source>Write protection</source>
        <translation>Schreibschutz</translation>
    </message>
    <message>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="21"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="618"/>
        <source>None (tag stays writable)</source>
        <translation>Keiner (Tag bleibt beschreibbar)</translation>
    </message>
    <message>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="24"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="620"/>
        <source>Password (writing needs the password, reversible)</source>
        <translation>Passwort (Schreiben nur mit Passwort, umkehrbar)</translation>
    </message>
    <message>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="26"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="621"/>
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
        <location filename="../src/ui/ntagprotectionbox.cpp" line="133"/>
        <source>Remembered passwords are kept in the system password store.</source>
        <translation>Gemerkte Passwörter liegen im Passwortspeicher des Systems.</translation>
    </message>
    <message>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="134"/>
        <source>No system password store available: passwords are only kept until OmniSpool is closed.</source>
        <translation>Kein System-Passwortspeicher verfügbar: Passwörter bleiben nur bis zum Beenden von OmniSpool erhalten.</translation>
    </message>
    <message>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="148"/>
        <source>Password &quot;%1&quot; is only kept for this session.</source>
        <translation>Passwort „%1“ gilt nur für diese Sitzung.</translation>
    </message>
    <message>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="157"/>
        <source>Password &quot;%1&quot; saved in the system password store.</source>
        <translation>Passwort „%1“ im Passwortspeicher des Systems gespeichert.</translation>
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
    <message>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="170"/>
        <source>Password &quot;%1&quot; deleted.</source>
        <translation>Passwort „%1“ gelöscht.</translation>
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
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="23"/>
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
        <translation>Lese den Tag ... (Tag auf den Reader legen)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="106"/>
        <source>OpenPrintTag needs an NFC-V tag (ISO 15693): %1</source>
        <translation>OpenPrintTag braucht einen NFC-V-Tag (ISO 15693): %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="109"/>
        <source>The memory of the tag could not be read.</source>
        <translation>Der Speicher des Tags konnte nicht gelesen werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="117"/>
        <source>The main section of the OpenPrintTag data is damaged.</source>
        <translation>Der main-Abschnitt der OpenPrintTag-Daten ist beschädigt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="135"/>
        <source>OpenPrintTag data read: %1 %2.</source>
        <extracomment>%1 = brand, %2 = material name</extracomment>
        <translation>OpenPrintTag-Daten gelesen: %1 %2.</translation>
    </message>
</context>
<context>
    <name>OpenPrintTagTab</name>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="102"/>
        <source>%1: not a date (YYYY-MM-DD).</source>
        <extracomment>%1 = field</extracomment>
        <translation>%1: kein Datum (JJJJ-MM-TT).</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="157"/>
        <source>&lt;a href=&quot;https://openprinttag.org&quot;&gt;OpenPrintTag&lt;/a&gt; stores the material data as CBOR on an NFC-V tag (ISO 15693), made for the ICODE SLIX2. It needs a reader chip with NFC-V: PN5180, CLRC663, PN7150 or PN7160.</source>
        <translation>&lt;a href=&quot;https://openprinttag.org&quot;&gt;OpenPrintTag&lt;/a&gt; speichert die Materialdaten als CBOR auf einem NFC-V-Tag (ISO 15693), entworfen für den ICODE SLIX2. Es braucht einen Reader-Chip mit NFC-V: PN5180, CLRC663, PN7150 oder PN7160.</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="166"/>
        <source>Material data (pick from the database or type freely)</source>
        <translation>Materialdaten (aus der Datenbank wählen oder frei eingeben)</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="184"/>
        <location filename="../src/ui/openprinttagtab.cpp" line="207"/>
        <location filename="../src/ui/openprinttagtab.cpp" line="244"/>
        <source>not set</source>
        <translation>nicht gesetzt</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="197"/>
        <source>Only to pick from the database; OpenPrintTag stores the material type below.</source>
        <translation>Nur zur Auswahl aus der Datenbank; OpenPrintTag speichert den Materialtyp darunter.</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="202"/>
        <source>e.g. FF8800 (RRGGBB or RRGGBBAA)</source>
        <translation>z. B. FF8800 (RRGGBB oder RRGGBBAA)</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="220"/>
        <source>Brand:</source>
        <translation>Hersteller:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="221"/>
        <source>Material in the database:</source>
        <translation>Material in der Datenbank:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="222"/>
        <source>Material name:</source>
        <translation>Materialname:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="223"/>
        <source>Color code (hex):</source>
        <translation>Farbcode (Hex):</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="224"/>
        <source>Material class:</source>
        <translation>Materialklasse:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="225"/>
        <source>Material type:</source>
        <translation>Materialtyp:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="226"/>
        <source>Material tags:</source>
        <translation>Material-Tags:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="227"/>
        <source>Nozzle temperature in °C:</source>
        <translation>Düsentemperatur in °C:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="228"/>
        <location filename="../src/ui/openprinttagtab.cpp" line="231"/>
        <source>min</source>
        <translation>min</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="228"/>
        <location filename="../src/ui/openprinttagtab.cpp" line="231"/>
        <source>max</source>
        <translation>max</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="229"/>
        <source>Preheat temperature in °C:</source>
        <translation>Vorheiztemperatur in °C:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="230"/>
        <source>Bed temperature in °C:</source>
        <translation>Betttemperatur in °C:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="232"/>
        <source>Density in g/cm³:</source>
        <translation>Dichte in g/cm³:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="233"/>
        <source>Diameter in mm:</source>
        <translation>Durchmesser in mm:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="233"/>
        <source>not set (1.75)</source>
        <translation>nicht gesetzt (1,75)</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="234"/>
        <source>Net weight in g:</source>
        <translation>Nettogewicht in g:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="235"/>
        <location filename="../src/ui/openprinttagtab.cpp" line="237"/>
        <source>nominal</source>
        <translation>Nennwert</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="236"/>
        <location filename="../src/ui/openprinttagtab.cpp" line="238"/>
        <source>actual</source>
        <translation>tatsächlich</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="237"/>
        <source>Length in mm:</source>
        <translation>Länge in mm:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="239"/>
        <source>Empty spool in g:</source>
        <translation>Leerspule in g:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="240"/>
        <source>GTIN:</source>
        <translation>GTIN:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="241"/>
        <source>Manufactured (UTC):</source>
        <translation>Hergestellt (UTC):</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="241"/>
        <source>YYYY-MM-DD, not set</source>
        <translation>JJJJ-MM-TT, nicht gesetzt</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="249"/>
        <source>Used in g (aux):</source>
        <translation>Verbraucht in g (aux):</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="253"/>
        <source>Field</source>
        <translation>Feld</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="253"/>
        <source>Value</source>
        <translation>Wert</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="267"/>
        <source>Add field</source>
        <translation>Feld hinzufügen</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="269"/>
        <source>Remove field</source>
        <translation>Feld entfernen</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="275"/>
        <source>Other fields:</source>
        <translation>Weitere Felder:</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="280"/>
        <source>Writing</source>
        <translation>Schreiben</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="282"/>
        <source>Change these fields, keep the others</source>
        <translation>Diese Felder ändern, die übrigen behalten</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="285"/>
        <source>New spool: remove all other data first</source>
        <translation>Neue Spule: alle übrigen Daten vorher entfernen</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="292"/>
        <source>Password and lock work on ICODE SLIX2 tags; the aux region always stays writable.</source>
        <translation>Passwort und Sperre wirken bei ICODE-SLIX2-Tags; der aux-Bereich bleibt immer beschreibbar.</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="296"/>
        <source>Write tag</source>
        <translation>Tag beschreiben</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="298"/>
        <source>Read tag</source>
        <translation>Tag lesen</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="378"/>
        <source>primary_color: use RRGGBB or RRGGBBAA in hex.</source>
        <translation>primary_color: RRGGBB oder RRGGBBAA in Hex angeben.</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="625"/>
        <source>remaining %1 g</source>
        <extracomment>%1 = grams</extracomment>
        <translation>%1 g übrig</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="925"/>
        <source>%1 (%2)</source>
        <extracomment>%1 = chip, %2 = bytes</extracomment>
        <translation>%1 (%2)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="927"/>
        <source>%1 (%2, too small)</source>
        <extracomment>%1 = chip, %2 = bytes; the main data does not fit</extracomment>
        <translation>%1 (%2, zu klein)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="931"/>
        <source>Main section: %1 bytes. Room on a new tag: %2. On a tag that holds OpenPrintTag already, the room it has counts.</source>
        <extracomment>%1 = bytes, %2 = chips with the bytes of their main region</extracomment>
        <translation>main-Abschnitt: %1 Bytes. Platz auf einem neuen Tag: %2. Auf einem Tag, der schon OpenPrintTag enthält, zählt der Platz, den er hat.</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="637"/>
        <source>Filament database: not loaded (the OpenSpool tab loads it from the web).</source>
        <translation>Filament-Datenbank: nicht geladen (der OpenSpool-Tab lädt sie aus dem Netz).</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="641"/>
        <source>Filament database: %1 manufacturers, as of %2 (%3). OpenPrintTag lists: %4, as of %5.</source>
        <extracomment>%1 = number, %2 = date, %3 = source; %4, %5: same for the lists</extracomment>
        <translation>Filament-Datenbank: %1 Hersteller, Stand %2 (%3). OpenPrintTag-Listen: %4, Stand %5.</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="663"/>
        <source>The tag holds fields unknown to OmniSpool; writing keeps them.</source>
        <translation>Der Tag enthält Felder, die OmniSpool nicht kennt; beim Schreiben bleiben sie erhalten.</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="666"/>
        <source>Protection: password (ICODE SLIX2 page protection).</source>
        <translation>Schutz: Passwort (Seitenschutz des ICODE SLIX2).</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="668"/>
        <source>Protection: locked for good; only the aux region can be written.</source>
        <translation>Schutz: dauerhaft gesperrt; nur der aux-Bereich ist beschreibbar.</translation>
    </message>
    <message>
        <location filename="../src/ui/openprinttagtab.cpp" line="675"/>
        <source>A check changed the form; check it and write again.</source>
        <translation>Eine Prüfung hat das Formular geändert; bitte prüfen und erneut schreiben.</translation>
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
        <location filename="../src/core/openprinttagwrite.cpp" line="86"/>
        <source>Remove tag password</source>
        <translation>Tag-Passwort entfernen</translation>
    </message>
    <message>
        <location filename="../src/core/openprinttagwrite.cpp" line="86"/>
        <source>Write OpenPrintTag tag</source>
        <translation>OpenPrintTag-Tag beschreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="809"/>
        <source>Warning: %1</source>
        <translation>Warnung: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="182"/>
        <source>Overwrite tag</source>
        <translation>Tag überschreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="180"/>
        <source>Tag %1 holds other data (%2). OmniSpool sets it up anew for OpenPrintTag; the old content is lost. Continue?</source>
        <extracomment>%1 = UID, %2 = content</extracomment>
        <translation>Tag %1 enthält andere Daten (%2). OmniSpool legt ihn neu für OpenPrintTag an; der alte Inhalt geht verloren. Fortfahren?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="183"/>
        <source>Overwrite</source>
        <translation>Überschreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="221"/>
        <source>Cancelled; nothing written.</source>
        <translation>Abgebrochen; nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="210"/>
        <source>Lock tag permanently</source>
        <translation>Tag dauerhaft sperren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="206"/>
        <source>After writing, the OpenPrintTag data of the tag is locked permanently and can never be changed again; only the aux region stays writable. Continue?</source>
        <translation>Nach dem Schreiben werden die OpenPrintTag-Daten des Tags dauerhaft gesperrt und können nie wieder geändert werden; nur der aux-Bereich bleibt beschreibbar. Fortfahren?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="172"/>
        <source>The tag is password-protected. Choose its password and try again.</source>
        <translation>Der Tag ist passwortgeschützt. Sein Passwort auswählen und erneut versuchen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="233"/>
        <source>The tag is password-protected, using password &quot;%1&quot;.</source>
        <translation>Der Tag ist passwortgeschützt, verwende Passwort „%1“.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="261"/>
        <source>It could not be saved which password the tag gets; nothing written.</source>
        <translation>Es ließ sich nicht speichern, welches Passwort der Tag bekommt; nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="318"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="572"/>
        <source>Get a random number</source>
        <translation>Zufallszahl holen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="319"/>
        <source>Send the password</source>
        <translation>Passwort senden</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="337"/>
        <source>Write a new password</source>
        <translation>Neues Passwort schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="353"/>
        <source>Read back</source>
        <translation>Zurücklesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="369"/>
        <source>Remove the page protection</source>
        <translation>Seitenschutz entfernen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="384"/>
        <source>Set AFI to 0</source>
        <translation>AFI auf 0 setzen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="386"/>
        <source>Set DSFID to 0</source>
        <translation>DSFID auf 0 setzen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="391"/>
        <source>Write block %1</source>
        <translation>Block %1 schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="414"/>
        <source>Protect blocks 0 to %1 against writing</source>
        <translation>Blöcke 0 bis %1 gegen Schreiben schützen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="416"/>
        <source>Check the page protection</source>
        <translation>Seitenschutz prüfen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="422"/>
        <source>Lock block %1</source>
        <translation>Block %1 sperren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="425"/>
        <source>Lock AFI</source>
        <translation>AFI sperren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="427"/>
        <source>Lock DSFID</source>
        <translation>DSFID sperren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="429"/>
        <source>Switch EAS off</source>
        <translation>EAS ausschalten</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="430"/>
        <source>Lock EAS</source>
        <translation>EAS sperren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="446"/>
        <source>Tag %1 already holds this data; nothing written.</source>
        <translation>Tag %1 enthält diese Daten schon; nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="449"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="325"/>
        <source>Keep the tag on the reader until writing is done.</source>
        <translation>Den Tag liegen lassen, bis das Schreiben fertig ist.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="541"/>
        <source>Block %1 and the following read back other data than written; write the tag again.</source>
        <extracomment>%1 = first block</extracomment>
        <translation>Block %1 und die folgenden lesen sich anders zurück als geschrieben; den Tag erneut beschreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="549"/>
        <source>The data is written, but the tag does not report the page protection.</source>
        <translation>Die Daten sind geschrieben, aber der Tag meldet den Seitenschutz nicht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="637"/>
        <source>The password does not fit; trying the next known one.</source>
        <translation>Das Passwort passt nicht; das nächste bekannte wird versucht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="653"/>
        <source>%1: left out, or the present value would stay for good.</source>
        <extracomment>%1 = step, e.g. &quot;Lock EAS&quot;</extracomment>
        <translation>%1: ausgelassen, sonst bliebe der jetzige Wert für immer.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="663"/>
        <source>%1: the tag refused (error %2).</source>
        <extracomment>%1 = step, %2 = error code of the tag, hex</extracomment>
        <translation>%1: der Tag hat abgelehnt (Fehler %2).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="310"/>
        <source>Switch the RF field off</source>
        <translation>HF-Feld ausschalten</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="442"/>
        <source>The privacy and destroy passwords stay as they are; choose a password to change them.</source>
        <translation>Privacy- und Destroy-Passwort bleiben, wie sie sind; zum Ändern ein Passwort wählen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="676"/>
        <source>The privacy and destroy passwords could not be changed.</source>
        <translation>Privacy- und Destroy-Passwort konnten nicht geändert werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="681"/>
        <source>The password does not fit this tag.</source>
        <translation>Das Passwort passt nicht zu diesem Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="694"/>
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
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="705"/>
        <source>Preparing the tag failed; no data written. %1</source>
        <translation>Vorbereiten des Tags fehlgeschlagen; keine Daten geschrieben. %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="710"/>
        <source>Writing failed; the tag may be partly written, write it again. %1</source>
        <translation>Schreiben fehlgeschlagen; der Tag kann teilweise beschrieben sein, ihn erneut beschreiben. %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="718"/>
        <source>The data is written; the permanent lock stopped half way: %1</source>
        <translation>Die Daten sind geschrieben; das dauerhafte Sperren brach auf halbem Weg ab: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="56"/>
        <source>The data is written, the protection is not: %1 Write the tag again.</source>
        <translation>Die Daten sind geschrieben, der Schutz nicht: %1 Den Tag erneut beschreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="733"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="392"/>
        <source>Tag protected with password &quot;%1&quot; (saved).</source>
        <translation>Tag mit Passwort „%1“ geschützt (gespeichert).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="736"/>
        <source>Tag protected with password &quot;%1&quot;. It is not saved: write down its first 8 digits.</source>
        <translation>Tag mit Passwort „%1“ geschützt. Es ist nicht gespeichert: seine ersten 8 Ziffern notieren.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="754"/>
        <source>Protection of tag %1 removed.</source>
        <extracomment>%1 = UID</extracomment>
        <translation>Schutz von Tag %1 entfernt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="756"/>
        <source>OpenPrintTag data written (%1 blocks) and read back, tag %2.</source>
        <extracomment>%1 = blocks, %2 = UID</extracomment>
        <translation>OpenPrintTag-Daten geschrieben (%1 Blöcke) und zurückgelesen, Tag %2.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="185"/>
        <source>Tag %1 already holds OpenPrintTag data. Writing replaces all of it; what the new data does not contain is lost. Continue?</source>
        <translation>Tag %1 enthält schon OpenPrintTag-Daten. Beim Schreiben werden sie vollständig ersetzt; was in den neuen Daten fehlt, geht verloren. Fortfahren?</translation>
    </message>
</context>
<context>
    <name>OpenSpoolRead</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="34"/>
        <source>Identify tag</source>
        <translation>Tag erkennen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="36"/>
        <source>Checking the tag ... (place the tag on the reader)</source>
        <translation>Prüfe den Tag … (Tag auf den Reader legen)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="74"/>
        <source>Read OpenSpool tag</source>
        <translation>OpenSpool-Tag lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="87"/>
        <source>OmniSpool writes NDEF only on MIFARE Classic 1K and 4K.</source>
        <translation>OmniSpool schreibt NDEF nur auf MIFARE Classic 1K und 4K.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="88"/>
        <source>OpenSpool needs an NTAG21x or a MIFARE Classic 1K/4K tag.</source>
        <translation>OpenSpool braucht einen NTAG21x- oder MIFARE-Classic-1K/4K-Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="53"/>
        <source>Unexpected answer from the reader (NTAG data).</source>
        <translation>Unerwartete Antwort vom Reader (NTAG-Daten).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="60"/>
        <source>No NDEF data on the tag (empty or not formatted).</source>
        <translation>Keine NDEF-Daten auf dem Tag (leer oder nicht formatiert).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="115"/>
        <source>Protection: none.</source>
        <translation>Schutz: keiner.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="118"/>
        <source>Protection: password (key B).</source>
        <translation>Schutz: Passwort (Schlüssel B).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="121"/>
        <source>Protection: locked (read-only).</source>
        <translation>Schutz: gesperrt (nur lesbar).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="140"/>
        <source>OpenSpool data read: %1 %2, #%3, %4-%5 °C.</source>
        <translation>OpenSpool-Daten gelesen: %1 %2, #%3, %4–%5 °C.</translation>
    </message>
</context>
<context>
    <name>OpenSpoolTab</name>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="62"/>
        <source>OpenSpool stores the filament data as JSON (NDEF record) on an NTAG215/216 tag, readable without any server. OmniSpool also writes it onto MIFARE Classic 1K/4K tags (NXP AN1304).</source>
        <translation>OpenSpool speichert die Filamentdaten als JSON (NDEF-Eintrag) auf einem NTAG215/216-Tag, lesbar ohne Server. OmniSpool schreibt sie auch auf MIFARE-Classic-1K/4K-Tags (NXP AN1304).</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="69"/>
        <source>Filament data (pick from the database or type freely)</source>
        <translation>Filamentdaten (aus der Datenbank wählen oder frei eingeben)</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="90"/>
        <source>e.g. FF8800 (RRGGBB)</source>
        <translation>z. B. FF8800 (RRGGBB)</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="110"/>
        <source>Brand:</source>
        <translation>Hersteller:</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="113"/>
        <source>Color:</source>
        <translation>Farbe:</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="114"/>
        <source>Color code (hex):</source>
        <translation>Farbcode (Hex):</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="47"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="23"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="350"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="409"/>
        <source>not set</source>
        <translation>nicht gesetzt</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="76"/>
        <source>Material type as used by Bambu Studio (OpenSpool field &quot;type&quot;).</source>
        <translation>Materialtyp wie in Bambu Studio (OpenSpool-Feld „type“).</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="112"/>
        <source>Material (SpoolmanDB):</source>
        <translation>Material (SpoolmanDB):</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="111"/>
        <source>Filament type:</source>
        <translation>Filamenttyp:</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="83"/>
        <location filename="../src/ui/openspooltab.cpp" line="84"/>
        <source>Delete own color</source>
        <translation>Eigene Farbe löschen</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="115"/>
        <source>Nozzle temperature:</source>
        <translation>Düsentemperatur:</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="116"/>
        <source>Weight in g (optional):</source>
        <translation>Gewicht in g (optional):</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="117"/>
        <source>Diameter in mm (optional):</source>
        <translation>Durchmesser in mm (optional):</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="118"/>
        <source>Note (optional):</source>
        <translation>Notiz (optional):</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="119"/>
        <source>Data for the tag:</source>
        <translation>Daten für den Tag:</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="127"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="304"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="277"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="151"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdCloneMode.cpp" line="86"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="172"/>
        <source>Write tag</source>
        <translation>Tag beschreiben</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="129"/>
        <source>Read tag</source>
        <translation>Tag lesen</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="144"/>
        <source>Filament database</source>
        <translation>Filament-Datenbank</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="149"/>
        <source>Load SpoolmanDB from the web</source>
        <translation>SpoolmanDB aus dem Netz laden</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="189"/>
        <source>Loading the filament database from SpoolmanDB ...</source>
        <translation>Lade Filament-Datenbank von SpoolmanDB …</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="298"/>
        <source>%1 bytes on the tag: too large for every NTAG.</source>
        <extracomment>%1 = bytes</extracomment>
        <translation>%1 Bytes auf dem Tag: für jeden NTAG zu groß.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="300"/>
        <source>%1 bytes on the tag, fits %2.</source>
        <extracomment>%1 = bytes, %2 = list of tag types</extracomment>
        <translation>%1 Bytes auf dem Tag, passt auf %2.</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="346"/>
        <source>Not loaded. Use the button to load it from the web.</source>
        <translation>Nicht geladen. Mit dem Knopf aus dem Netz laden.</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="349"/>
        <source>%1 manufacturers, as of %2
Source: %3</source>
        <translation>%1 Hersteller, Stand %2
Quelle: %3</translation>
    </message>
    <message>
        <location filename="../src/ui/openspooltab.cpp" line="379"/>
        <source>A check changed the form; check it and write again.</source>
        <translation>Eine Prüfung hat das Formular geändert; bitte prüfen und erneut schreiben.</translation>
    </message>
    <message>
        <location filename="../src/ui/ntagprotectionbox.cpp" line="94"/>
        <source>Saved password for this tag: &quot;%1&quot;.</source>
        <extracomment>%1 = name of the password</extracomment>
        <translation>Gespeichertes Passwort für diesen Tag: „%1“.</translation>
    </message>
</context>
<context>
    <name>OpenSpoolWrite</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="186"/>
        <source>Choose or create a password first.</source>
        <translation>Erst ein Passwort auswählen oder anlegen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="267"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="697"/>
        <source>Lock tag permanently</source>
        <translation>Tag dauerhaft sperren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="259"/>
        <source>After writing, the tag is locked permanently and can never be changed again. Continue?</source>
        <translation>Nach dem Schreiben wird der Tag dauerhaft gesperrt und lässt sich nie wieder ändern. Fortfahren?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="263"/>
        <source>This is a magic tag: block 0 with the UID stays writable even after locking, so the UID can still be changed.</source>
        <translation>Das ist ein Magic-Tag: Block 0 mit der UID bleibt auch nach dem Sperren beschreibbar, die UID lässt sich also weiter ändern.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="291"/>
        <source>Cancelled.</source>
        <translation>Abgebrochen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="297"/>
        <source>Identify tag</source>
        <translation>Tag erkennen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="299"/>
        <source>Checking the tag ... (place the tag on the reader)</source>
        <translation>Prüfe den Tag … (Tag auf den Reader legen)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="388"/>
        <source>Unexpected answer from the reader (NTAG data).</source>
        <translation>Unerwartete Antwort vom Reader (NTAG-Daten).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="393"/>
        <source>OpenSpool data written (%1 bytes, UID %2).</source>
        <translation>OpenSpool-Daten geschrieben (%1 Bytes, UID %2).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="655"/>
        <source>The password does not fit this tag; nothing written.</source>
        <translation>Das Passwort passt nicht zu diesem Tag; nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="403"/>
        <source>Writing failed. The tag may be partly written; write it again.</source>
        <translation>Schreiben fehlgeschlagen. Der Tag ist eventuell nur teilweise beschrieben; erneut schreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="375"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSession.cpp" line="654"/>
        <source>The reader did not answer.</source>
        <translation>Der Reader hat nicht geantwortet.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="423"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="586"/>
        <source>Tag locked permanently.</source>
        <translation>Tag dauerhaft gesperrt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="763"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="424"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="574"/>
        <source>Password protection removed from the tag.</source>
        <translation>Passwortschutz vom Tag entfernt.</translation>
    </message>
    <message>
        <location filename="../src/core/openspoolwrite.cpp" line="64"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="448"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="668"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="701"/>
        <source>Remove tag password</source>
        <translation>Tag-Passwort entfernen</translation>
    </message>
    <message>
        <location filename="../src/core/openspoolwrite.cpp" line="64"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="449"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="681"/>
        <source>Write OpenSpool tag</source>
        <translation>OpenSpool-Tag schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="455"/>
        <source>Note: this tag has a 7-byte UID. OpenSpool&apos;s firmware reads such MIFARE Classic tags only if it is built with ESPHome 2026.10.0 or newer.</source>
        <translation>Hinweis: Dieser Tag hat eine 7-Byte-UID. Die OpenSpool-Firmware liest solche MIFARE-Classic-Tags nur, wenn sie mit ESPHome 2026.10.0 oder neuer gebaut ist.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="462"/>
        <source>OmniSpool writes NDEF only on MIFARE Classic 1K and 4K.</source>
        <translation>OmniSpool schreibt NDEF nur auf MIFARE Classic 1K und 4K.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="463"/>
        <source>OpenSpool needs an NTAG21x or a MIFARE Classic 1K/4K tag.</source>
        <translation>OpenSpool braucht einen NTAG21x- oder MIFARE-Classic-1K/4K-Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="576"/>
        <source>OpenSpool data written to the MIFARE Classic tag (UID %1).</source>
        <translation>OpenSpool-Daten auf den MIFARE-Classic-Tag geschrieben (UID %1).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="587"/>
        <source>Data sectors locked permanently. The directory (MAD) is not locked: its key B is not known.</source>
        <translation>Datensektoren dauerhaft gesperrt. Das Verzeichnis (MAD) ist nicht gesperrt: Sein Schlüssel B ist nicht bekannt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="613"/>
        <source>The tag is not NDEF formatted yet: writing the capability container (one-time programmable) for the %1.</source>
        <translation>Der Tag ist noch nicht NDEF-formatiert: schreibe den Capability Container (einmal programmierbar) für den %1.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="650"/>
        <source>The tag is password-protected. Choose its password and try again.</source>
        <translation>Der Tag ist passwortgeschützt. Sein Passwort auswählen und erneut versuchen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="527"/>
        <source>The tag is password-protected, using password &quot;%1&quot;.</source>
        <translation>Der Tag ist passwortgeschützt, verwende Passwort „%1“.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="539"/>
        <source>Protect tag with password</source>
        <translation>Tag mit Passwort schützen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="660"/>
        <source>It could not be saved which password the tag gets; nothing written.</source>
        <translation>Es ließ sich nicht speichern, welches Passwort der Tag bekommt; nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="715"/>
        <source>Tag protected with password &quot;%1&quot; (saved).</source>
        <translation>Tag mit Passwort „%1“ geschützt (gespeichert).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="718"/>
        <source>Tag protected with password &quot;%1&quot;. It is not saved: write down all 12 digits.</source>
        <translation>Tag mit Passwort „%1“ geschützt. Es ist nicht gespeichert: alle 12 Ziffern aufschreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="726"/>
        <source>The data is written, but the protection could not be changed: %1</source>
        <extracomment>%1 = reason</extracomment>
        <translation>Die Daten sind geschrieben, aber der Schutz konnte nicht geändert werden: %1</translation>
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
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="31"/>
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
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="33"/>
        <source>no encrypted connection (code %1)</source>
        <translation>keine verschlüsselte Verbindung (Code %1)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="29"/>
        <source>host not found</source>
        <translation>Rechner nicht gefunden</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/port/OsdHttp.cpp" line="263"/>
        <source>the file %1 on the microSD card is not a certificate</source>
        <translation>die Datei %1 auf der microSD-Karte ist kein Zertifikat</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="39"/>
        <source>out of memory</source>
        <translation>zu wenig Speicher</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="41"/>
        <source>connection lost</source>
        <translation>Verbindung abgebrochen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="43"/>
        <source>the server sends the download on too often or to an unsafe address</source>
        <translation>der Server leitet den Download zu oft oder zu einer unsicheren Adresse weiter</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="37"/>
        <source>no answer</source>
        <translation>keine Antwort</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="35"/>
        <source>no answer within %1 seconds</source>
        <translation>keine Antwort innerhalb von %1 Sekunden</translation>
    </message>
</context>
<context>
    <name>OsdMode</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="134"/>
        <source>Reset tag</source>
        <translation>Tag zurücksetzen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdCloneMode.cpp" line="22"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="197"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="320"/>
        <source>Write</source>
        <translation>Schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="256"/>
        <source>This tag has no NDEF format yet. Writing gives it one (capability container, one-time programmable); this cannot be undone.</source>
        <translation>Dieser Tag ist noch nicht NDEF-formatiert. Beim Schreiben bekommt er das Format (Capability Container, einmal programmierbar); das lässt sich nicht rückgängig machen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdCloneMode.cpp" line="30"/>
        <source>Do not put this tag into the AMS: its block 0 accepts writes, and the AMS would make the tag unusable.</source>
        <translation>Diesen Tag nicht ins AMS legen: Sein Block 0 ist beschreibbar, das AMS würde den Tag unbrauchbar machen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="129"/>
        <source>The keys in dump %1 do not belong to its UID; a clone of it could not be checked.</source>
        <extracomment>%1 = UID</extracomment>
        <translation>Die Schlüssel in Dump %1 gehören nicht zu seiner UID; ein Klon davon ließe sich nicht prüfen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="303"/>
        <source>Tag is not empty</source>
        <translation>Tag ist nicht leer</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscBambuFlow.cpp" line="263"/>
        <source>The clone replaces all data and the UID of tag %1.</source>
        <extracomment>%1 = UID</extracomment>
        <translation>Der Klon ersetzt alle Daten und die UID von Tag %1.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdCloneMode.cpp" line="83"/>
        <source>A FUID tag takes the UID only once: it keeps UID %1 for good. If writing stops halfway, the clone can never be finished.

Do not swap the tag now.</source>
        <extracomment>%1 = UID</extracomment>
        <translation>Ein FUID-Tag nimmt die UID nur einmal an: Er behält UID %1 für immer. Bricht das Schreiben ab, lässt sich der Klon nie mehr fertigstellen.

Den Tag jetzt nicht tauschen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdCloneMode.cpp" line="87"/>
        <source>I know that the tag keeps this UID for good.</source>
        <translation>Mir ist klar, dass der Tag diese UID für immer behält.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdCloneMode.cpp" line="90"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="238"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="384"/>
        <source>Write and lock</source>
        <translation>Schreiben und sperren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdCloneMode.cpp" line="91"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="239"/>
        <source>I know that this tag can never be changed again.</source>
        <translation>Mir ist klar, dass sich dieser Tag nie wieder ändern lässt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="105"/>
        <source>The tag refused the saved password “%1”. It counts wrong passwords and locks itself for good after too many of them.</source>
        <translation>Der Tag hat das gespeicherte Passwort „%1“ abgelehnt. Er zählt falsche Passwörter und sperrt sich nach zu vielen endgültig.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="108"/>
        <source>The next try uses “%1”.</source>
        <translation>Der nächste Versuch nimmt „%1“.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="276"/>
        <source>Format tag</source>
        <translation>Tag formatieren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpoolFlow.cpp" line="278"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="155"/>
        <source>I know that this cannot be undone.</source>
        <translation>Mir ist klar, dass sich das nicht rückgängig machen lässt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="148"/>
        <source>The password “%1” protects this tag. Write protection is set to none: writing removes the password, then anyone can change the tag.</source>
        <translation>Das Passwort „%1“ schützt diesen Tag. Als Schreibschutz ist „keiner“ gewählt: Beim Schreiben wird das Passwort entfernt, danach kann jeder den Tag ändern.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="150"/>
        <source>Remove password?</source>
        <translation>Passwort entfernen?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="81"/>
        <source>This password is not saved in the device.</source>
        <translation>Dieses Passwort ist nicht im Gerät gespeichert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="88"/>
        <source>Only this device has the password “%1”. Export it in the settings.</source>
        <translation>Nur dieses Gerät kennt das Passwort „%1“. In den Einstellungen exportieren.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="146"/>
        <source>A password protects this tag. Write protection is set to none: writing removes the password, then anyone can change the tag.</source>
        <translation>Ein Passwort schützt diesen Tag. Als Schreibschutz ist „keiner“ gewählt: Beim Schreiben wird das Passwort entfernt, danach kann jeder den Tag ändern.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="187"/>
        <source>Replace data</source>
        <translation>Daten ersetzen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="190"/>
        <source>Replace</source>
        <translation>Ersetzen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="188"/>
        <source>In front of the OpenPrintTag data the tag holds other data; it stays.</source>
        <translation>Vor den OpenPrintTag-Daten stehen andere Daten auf dem Tag; sie bleiben erhalten.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="385"/>
        <source>I know that this data can never be changed again.</source>
        <translation>Mir ist klar, dass sich diese Daten nie wieder ändern lassen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="211"/>
        <source>In front of the OpenPrintTag data the tag holds other data; it stays and is locked too.</source>
        <translation>Vor den OpenPrintTag-Daten stehen andere Daten auf dem Tag; sie bleiben erhalten und werden mitgesperrt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagFlow.cpp" line="757"/>
        <source>The data of tag %1 is now locked permanently.</source>
        <translation>Die Daten von Tag %1 sind jetzt dauerhaft gesperrt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdDumps.cpp" line="25"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSecrets.cpp" line="248"/>
        <source>No microSD card found. Insert a card formatted with FAT32.</source>
        <translation>Keine microSD-Karte gefunden. Eine mit FAT32 formatierte Karte einlegen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdDumps.cpp" line="27"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSecrets.cpp" line="250"/>
        <source>The microSD card cannot be read. This device needs FAT32; cards over 32 GB come with exFAT.</source>
        <translation>Die microSD-Karte ist nicht lesbar. Dieses Gerät braucht FAT32; Karten über 32 GB haben ab Werk exFAT.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="473"/>
        <source>Sectors %1 could not be read; the dump was not saved.</source>
        <translation>Sektoren %1 nicht lesbar; der Dump wurde nicht gespeichert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="487"/>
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
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdPasswords.cpp" line="411"/>
        <source>This microSD card has another key than the saved tag passwords. Insert the right card.</source>
        <translation>Diese microSD-Karte enthält einen anderen Schlüssel als den der gespeicherten Tag-Passwörter. Die richtige Karte einlegen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdPasswords.cpp" line="414"/>
        <source>This microSD card does not have the key of the saved tag passwords. Insert the right card, or copy your key file to %1.</source>
        <translation>Diese microSD-Karte enthält nicht den Schlüssel der gespeicherten Tag-Passwörter. Die richtige Karte einlegen oder die eigene Schlüsseldatei nach %1 kopieren.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdPasswords.cpp" line="417"/>
        <source>The saved tag passwords are damaged.</source>
        <translation>Die gespeicherten Tag-Passwörter sind beschädigt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdPasswords.cpp" line="419"/>
        <source>The tag passwords could not be saved in the device.</source>
        <translation>Die Tag-Passwörter konnten nicht im Gerät gespeichert werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdPasswords.cpp" line="421"/>
        <source>The device has no more room for tag passwords. Delete some you do not need.</source>
        <translation>Das Gerät hat keinen Platz mehr für Tag-Passwörter. Nicht mehr gebrauchte löschen.</translation>
    </message>
</context>
<context>
    <name>OsdSecrets</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSecrets.cpp" line="254"/>
        <source>This microSD card does not have the key of the saved password. Insert the right card or enter the password again.</source>
        <translation>Diese microSD-Karte enthält nicht den Schlüssel des gespeicherten Passworts. Die richtige Karte einlegen oder das Passwort neu eingeben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSecrets.cpp" line="257"/>
        <source>The key file %1 cannot be read. Restore it from your copy.</source>
        <translation>Die Schlüsseldatei %1 ist nicht lesbar. Bitte aus der Kopie wiederherstellen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSecrets.cpp" line="259"/>
        <source>Saved by a newer firmware.</source>
        <translation>Von einer neueren Firmware gespeichert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSecrets.cpp" line="261"/>
        <source>The saved password is damaged. Enter it again.</source>
        <translation>Das gespeicherte Passwort ist beschädigt. Bitte neu eingeben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSecrets.cpp" line="263"/>
        <source>The key could not be saved on the microSD card.</source>
        <translation>Der Schlüssel konnte nicht auf der microSD-Karte gespeichert werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSecrets.cpp" line="265"/>
        <source>No secure random numbers. Restart the device and try again.</source>
        <translation>Keine sicheren Zufallszahlen. Gerät neu starten und erneut versuchen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSecrets.cpp" line="268"/>
        <source>The password could not be saved in the device.</source>
        <translation>Das Passwort konnte nicht im Gerät gespeichert werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSecrets.cpp" line="270"/>
        <source>The memory of the device cannot be read. Restart the device.</source>
        <translation>Der Speicher des Geräts ist nicht lesbar. Gerät neu starten.</translation>
    </message>
</context>
<context>
    <name>OsdSession</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSession.cpp" line="308"/>
        <source>A password protects the tag, and it counts wrong ones. The saved password is only tried when writing or resetting.</source>
        <translation>Ein Passwort schützt den Tag, und er zählt falsche Passwörter. Das gespeicherte wird erst beim Schreiben oder Zurücksetzen versucht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdSession.cpp" line="434"/>
        <source>The PC is using the reader. Try again when it is done.</source>
        <translation>Der PC benutzt den Reader. Erneut versuchen, wenn er fertig ist.</translation>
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
    <name>OsdUi</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="22"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="735"/>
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
        <translation>Leerer Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="46"/>
        <source>Other NDEF data</source>
        <translation>Andere NDEF-Daten</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="50"/>
        <source>Partly erased tag</source>
        <translation>Teilweise gelöschter Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="54"/>
        <source>Unknown content</source>
        <translation>Unbekannter Inhalt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="348"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="515"/>
        <source>Looking for the reader</source>
        <translation>Suche den Reader</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="351"/>
        <source>No reader</source>
        <translation>Kein Reader</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="355"/>
        <source>%1 used by the PC</source>
        <translation>%1 vom PC belegt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="358"/>
        <source>%1 ready</source>
        <translation>%1 bereit</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="466"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="762"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="947"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="950"/>
        <source>Reset tag</source>
        <translation>Tag zurücksetzen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="465"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="483"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="170"/>
        <source>no tag</source>
        <translation>kein Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="463"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="481"/>
        <source>possible</source>
        <translation>möglich</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="463"/>
        <source>not possible</source>
        <translation>nicht möglich</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="518"/>
        <source>No reader found</source>
        <translation>Kein Reader gefunden</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="354"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="523"/>
        <source>The PC is using the reader</source>
        <translation>Der PC benutzt den Reader</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="576"/>
        <source>fits</source>
        <translation>passt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="576"/>
        <source>does not fit</source>
        <translation>passt nicht</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="459"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="761"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="228"/>
        <source>Write OpenSpool</source>
        <translation>OpenSpool schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="466"/>
        <source>Reset</source>
        <translation>Zurücksetzen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="478"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="763"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="228"/>
        <source>Write OpenPrintTag</source>
        <translation>OpenPrintTag schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="482"/>
        <source>no Bambu tag</source>
        <translation>kein Bambu-Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="486"/>
        <source>Read Bambu</source>
        <translation>Bambu lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="491"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="765"/>
        <source>Clone Bambu tag</source>
        <translation>Bambu-Tag klonen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="491"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="77"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="285"/>
        <source>Clone Bambu</source>
        <translation>Bambu klonen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="519"/>
        <source>Connect one or check its wiring.</source>
        <translation>Einen anschließen oder Verdrahtung prüfen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="524"/>
        <source>This screen goes on when the PC is done.</source>
        <translation>Weiter geht es, wenn der PC fertig ist.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="527"/>
        <source>Place a tag on the reader</source>
        <translation>Tag auf den Reader legen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="530"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="906"/>
        <source>Reading the tag</source>
        <translation>Lese den Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="536"/>
        <source>The tag could not be read</source>
        <translation>Tag nicht lesbar</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="592"/>
        <source>All modes are turned off in the settings.</source>
        <translation>In den Einstellungen sind alle Modi ausgeschaltet.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="593"/>
        <source>This reader does not support the modes that are turned on.</source>
        <translation>Dieser Reader unterstützt die eingeschalteten Modi nicht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="663"/>
        <source>Tag</source>
        <translation>Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="669"/>
        <source>Warning</source>
        <translation>Warnung</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="673"/>
        <source>Reset not possible</source>
        <translation>Zurücksetzen nicht möglich</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="674"/>
        <source>Chip</source>
        <translation>Chip</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="676"/>
        <source>Content</source>
        <translation>Inhalt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="677"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="209"/>
        <source>Details</source>
        <translation>Einzelheiten</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="678"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="125"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="242"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="402"/>
        <source>Manufacturer</source>
        <translation>Hersteller</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="679"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="102"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="279"/>
        <source>Material</source>
        <translation>Material</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="682"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="148"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="318"/>
        <source>Color</source>
        <translation>Farbe</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="683"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="219"/>
        <source>Nozzle temperature</source>
        <translation>Düsentemperatur</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="684"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="144"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="594"/>
        <source>Diameter</source>
        <translation>Durchmesser</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="686"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="143"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="554"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="582"/>
        <source>Weight</source>
        <translation>Gewicht</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="705"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="129"/>
        <source>Settings</source>
        <translation>Einstellungen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="709"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="127"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="91"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="157"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="224"/>
        <source>Wi-Fi</source>
        <translation>WLAN</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="716"/>
        <source>Saved server</source>
        <translation>Gespeicherter Server</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="722"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="89"/>
        <source>Tag passwords</source>
        <extracomment>tag passwords</extracomment>
        <translation>Tag-Passwörter</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="723"/>
        <source>saved</source>
        <translation>gespeichert</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="723"/>
        <source>none saved</source>
        <translation>keine</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="729"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="759"/>
        <source>Start screen</source>
        <translation>Startseite</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="731"/>
        <source>%1 of %2</source>
        <extracomment>modes on the start screen: 2 of 5</extracomment>
        <translation>%1 von %2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="734"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="784"/>
        <source>Display off after</source>
        <translation>Display aus nach</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="739"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSounds.cpp" line="46"/>
        <source>Tones</source>
        <translation>Töne</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="742"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="799"/>
        <source>Language</source>
        <translation>Sprache</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="746"/>
        <source>Filament list</source>
        <translation>Filamentliste</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="777"/>
        <source>Modes without a check mark are not offered on this device.</source>
        <translation>Modi ohne Häkchen bietet das Gerät nicht an.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="902"/>
        <source>Place another tag</source>
        <translation>Anderen Tag auflegen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="903"/>
        <source>Place the tag</source>
        <translation>Tag auflegen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="904"/>
        <source>Writing</source>
        <translation>Schreibe</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="905"/>
        <source>Checking the tag</source>
        <translation>Prüfe den Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="918"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="970"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="294"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="101"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="113"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="118"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="247"/>
        <source>Cancel</source>
        <translation>Abbrechen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="928"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="448"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="272"/>
        <source>Done</source>
        <translation>Fertig</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="930"/>
        <source>Clone this tag</source>
        <translation>Diesen Tag klonen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="935"/>
        <source>Next tag</source>
        <translation>Nächster Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="941"/>
        <source>Nothing written</source>
        <translation>Nichts geschrieben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="940"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="449"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="123"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="273"/>
        <source>Not done</source>
        <translation>Nicht erledigt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="942"/>
        <source>Not saved</source>
        <translation>Nicht gespeichert</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="948"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="471"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="296"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="247"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="255"/>
        <source>Back</source>
        <translation>Zurück</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="952"/>
        <source>Other tag</source>
        <translation>Anderer Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="952"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="88"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="291"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="109"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="209"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="288"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="314"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="131"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="297"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="127"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="259"/>
        <source>Try again</source>
        <translation>Erneut versuchen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="970"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="140"/>
        <source>No</source>
        <translation>Nein</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="973"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="140"/>
        <source>Yes</source>
        <translation>Ja</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="101"/>
        <source>Choose filament</source>
        <translation>Filament wählen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="102"/>
        <source>Manufacturer, material, color</source>
        <translation>Hersteller, Material, Farbe</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="127"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="427"/>
        <source>Filament type</source>
        <translation>Filamenttyp</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="132"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="500"/>
        <source>Nozzle temp.</source>
        <extracomment>short: a range like 190–230 °C stands beside it</extracomment>
        <translation>Düsentemperatur</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="139"/>
        <source>“%1”</source>
        <extracomment>%1 = name of a password</extracomment>
        <translation>„%1“</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="140"/>
        <source>permanent</source>
        <translation>dauerhaft</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="141"/>
        <source>none</source>
        <translation>keiner</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="147"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="460"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="218"/>
        <source>Color code</source>
        <translation>Farbcode</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="150"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="486"/>
        <source>Color name</source>
        <translation>Farbname</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="163"/>
        <source>Bed temp.</source>
        <translation>Betttemp.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="164"/>
        <source>Density</source>
        <translation>Dichte</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="165"/>
        <source>Empty spool</source>
        <translation>Leerspule</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="190"/>
        <source>Without a filament type, the material is not on the tag.</source>
        <translation>Ohne Filamenttyp steht das Material nicht auf dem Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="200"/>
        <source>Not for the tag on the reader:</source>
        <translation>Nicht für den Tag auf dem Reader:</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="234"/>
        <source>Other manufacturer ...</source>
        <translation>Anderer Hersteller ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="237"/>
        <source>last used</source>
        <translation>zuletzt benutzt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="283"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="388"/>
        <source>Colors: %1</source>
        <translation>Farben: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="305"/>
        <source>Custom color (hex) ...</source>
        <translation>Eigene Farbe (Hex) ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="354"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="362"/>
        <source>Search</source>
        <translation>Suchen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="380"/>
        <source>Manufacturers: %1</source>
        <translation>Hersteller: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="385"/>
        <source>Spools: %1</source>
        <translation>Spulen: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="403"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="487"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="249"/>
        <source>Name</source>
        <translation>Name</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="506"/>
        <source>from</source>
        <translation>von</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="507"/>
        <source>to</source>
        <translation>bis</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="575"/>
        <source>Other weight ...</source>
        <translation>Anderes Gewicht ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="583"/>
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
        <source>Address, user name and password are encrypted with a new key. The key is saved on the microSD card: %1. Copy this file to a safe place; without it, saved passwords are lost.

Without the card, the server is not known after a restart. Anyone who has the device and the card can read the password.</source>
        <extracomment>%1 = file on the microSD card</extracomment>
        <translation>Adresse, Benutzername und Passwort werden mit einem neuen Schlüssel verschlüsselt. Er wird auf der microSD-Karte gespeichert: %1. Diese Datei an einen sicheren Ort kopieren; ohne sie sind gespeicherte Passwörter verloren.

Ohne die Karte kennt das Gerät den Server nach einem Neustart nicht. Wer Gerät und Karte hat, kann das Passwort lesen.</translation>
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
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="150"/>
        <source>Archived spools, too</source>
        <translation>Auch archivierte Spulen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="158"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="210"/>
        <source>archived</source>
        <translation>archiviert</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="174"/>
        <source>filament %1</source>
        <translation>Filament %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="176"/>
        <source>not linked</source>
        <translation>nicht verknüpft</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="177"/>
        <source>is being checked ...</source>
        <translation>wird geprüft ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="178"/>
        <source>not checked</source>
        <translation>nicht geprüft</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="206"/>
        <source>Tag on the reader</source>
        <translation>Tag auf dem Reader</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="207"/>
        <source>linked to this spool</source>
        <translation>mit dieser Spule verknüpft</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="214"/>
        <source>Remaining</source>
        <translation>Rest</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="232"/>
        <source>Place a tag to link it.</source>
        <translation>Zum Verknüpfen einen Tag auflegen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="234"/>
        <source>Unlink tag</source>
        <translation>Tag lösen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="239"/>
        <source>Link tag</source>
        <translation>Tag verknüpfen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="274"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="22"/>
        <source>Connecting ...</source>
        <translation>Verbinden ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="275"/>
        <source>Saving in Spoolman ...</source>
        <translation>Speichere in Spoolman ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="280"/>
        <source>The server is not saved; it is needed again after the next start.</source>
        <translation>Der Server ist nicht gespeichert und muss nach dem nächsten Start neu eingegeben werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="354"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="394"/>
        <source>Address</source>
        <translation>Adresse</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="358"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="408"/>
        <source>User name</source>
        <translation>Benutzername</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="370"/>
        <source>No usable microSD card: the server is kept only until the next start.</source>
        <translation>Keine nutzbare microSD-Karte: Der Server bleibt nur bis zum nächsten Start erhalten.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="373"/>
        <source>Forget server</source>
        <translation>Server vergessen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="380"/>
        <source>Connect</source>
        <translation>Verbinden</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="397"/>
        <source>With http:// or https:// and port, e.g. http://spoolman.local:7912</source>
        <extracomment>keep the example address</extracomment>
        <translation>Mit http:// oder https:// und Port, z. B. http://spoolman.local:7912</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="410"/>
        <source>Only if a proxy in front of Spoolman asks for a login.</source>
        <translation>Nur nötig, wenn ein Proxy vor Spoolman eine Anmeldung verlangt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="24"/>
        <source>Connected</source>
        <translation>Verbunden</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="122"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="26"/>
        <source>No connection</source>
        <translation>Keine Verbindung</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="496"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp" line="716"/>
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
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="42"/>
        <source>Name and password are encrypted with a new key. The key is saved on the microSD card: %1. Copy this file to a safe place; without it, saved passwords are lost.

Without the card, the device does not connect after a restart. Anyone who has the device and the card can read the password.</source>
        <extracomment>%1 = file on the microSD card</extracomment>
        <translation>Name und Passwort werden mit einem neuen Schlüssel verschlüsselt. Der Schlüssel liegt auf der microSD-Karte: %1. Diese Datei an einen sicheren Ort kopieren; ohne sie sind gespeicherte Passwörter verloren.

Ohne die Karte verbindet sich das Gerät nach einem Neustart nicht. Wer Gerät und Karte hat, kann das Passwort lesen.</translation>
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
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="136"/>
        <source>Networks: %1 · 2.4 GHz, WPA2/WPA3</source>
        <translation>Netze: %1 · 2,4 GHz, WPA2/WPA3</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="158"/>
        <source>Network name</source>
        <translation>Netzname</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="185"/>
        <source>Hidden network</source>
        <translation>Verstecktes Netz</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiForm.cpp" line="676"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="206"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="361"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="423"/>
        <source>Password</source>
        <translation>Passwort</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="188"/>
        <source>No usable microSD card: the password is kept only until the next start.</source>
        <translation>Keine nutzbare microSD-Karte: Das Passwort bleibt nur bis zum nächsten Start.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="189"/>
        <source>8 to 63 characters, empty for an open network</source>
        <translation>8 bis 63 Zeichen, leer bei offenem Netz</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="190"/>
        <source>8 to 63 characters</source>
        <translation>8 bis 63 Zeichen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="231"/>
        <source>Name in the app: %1</source>
        <translation>Name in der App: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="239"/>
        <source>Forget network</source>
        <translation>Netz vergessen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="417"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="308"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="253"/>
        <source>Save</source>
        <translation>Speichern</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiWifi.cpp" line="257"/>
        <source>Enter password</source>
        <translation>Passwort eingeben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="18"/>
        <source>Dumps: %1</source>
        <translation>Dumps: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="57"/>
        <source>The dump collection is missing on the microSD card. Copy the folder data/bambu_dumps of OmniSpool into the folder OmniSpool of the card.</source>
        <translation>Die Dump-Sammlung fehlt auf der microSD-Karte. Den Ordner data/bambu_dumps von OmniSpool in den Ordner OmniSpool der Karte kopieren.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="60"/>
        <source>The file index.json of the dump collection cannot be read. Copy the folder data/bambu_dumps of OmniSpool again.</source>
        <translation>Die Datei index.json der Dump-Sammlung ist nicht lesbar. Den Ordner data/bambu_dumps von OmniSpool neu kopieren.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="83"/>
        <source>Reading the card ...</source>
        <translation>Karte wird gelesen ...</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="84"/>
        <source>No collection</source>
        <translation>Keine Sammlung</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="87"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="95"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="197"/>
        <source>Own scans</source>
        <translation>Eigene Scans</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="122"/>
        <source>Type</source>
        <translation>Sorte</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="164"/>
        <source>No own scans yet. &quot;Read Bambu&quot; saves them on the microSD card.</source>
        <translation>Noch keine eigenen Scans. „Bambu lesen“ speichert sie auf der microSD-Karte.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="166"/>
        <source>The own scans on the microSD card cannot be read.</source>
        <translation>Die eigenen Scans auf der microSD-Karte sind nicht lesbar.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="214"/>
        <source>not readable</source>
        <translation>nicht lesbar</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="238"/>
        <source>Dump %1 is missing on the microSD card.</source>
        <translation>Dump %1 fehlt auf der microSD-Karte.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="240"/>
        <source>Dump %1 on the microSD card cannot be read.</source>
        <translation>Dump %1 auf der microSD-Karte ist nicht lesbar.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="288"/>
        <source>Not possible</source>
        <translation>Nicht möglich</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="318"/>
        <source>%1, random of %2</source>
        <translation>%1, zufällig aus %2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="319"/>
        <source>Produced</source>
        <translation>Hergestellt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="321"/>
        <source>Needs an empty magic tag: Gen 4, FUID, UFUID or Gen 2 (CUID). It gets the UID of the dump.</source>
        <translation>Braucht einen leeren Magic-Tag: Gen 4, FUID, UFUID oder Gen 2 (CUID). Er bekommt die UID des Dumps.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiBambu.cpp" line="324"/>
        <source>Write clone</source>
        <translation>Klon schreiben</translation>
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
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="97"/>
        <source>None saved</source>
        <translation>Keine gespeichert</translation>
    </message>
    <message>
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
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiPasswords.cpp" line="252"/>
        <source>The device draws random digits and does not show them. Export the password later, so that there is a copy.</source>
        <translation>Das Gerät erzeugt zufällige Ziffern und zeigt sie nicht an. Das Passwort später exportieren, damit es eine Kopie gibt.</translation>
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
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="35"/>
        <source>%1 of %2 MB</source>
        <translation>%1 von %2 MB</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="64"/>
        <source>Installed</source>
        <translation>Installiert</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="82"/>
        <source>version not told</source>
        <translation>ohne Versionsangabe</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="91"/>
        <source>Checking the new version. Leave the device switched on.</source>
        <translation>Die neue Version wird geprüft. Das Gerät eingeschaltet lassen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="93"/>
        <source>The update worked.</source>
        <translation>Das Update hat geklappt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="95"/>
        <source>The new firmware did not finish its first start. The device went back to %1.</source>
        <translation>Die neue Firmware hat ihren ersten Start nicht geschafft. Das Gerät ist zu %1 zurückgekehrt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="98"/>
        <source>Look for an update</source>
        <translation>Nach Update suchen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="81"/>
        <source>Latest release</source>
        <translation>Neuestes Release</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="97"/>
        <source>Looks for a newer version in the OmniSpool releases on GitHub, only when you tap.</source>
        <translation>Sucht nur beim Antippen nach einer neueren Version in den OmniSpool-Releases auf GitHub.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="100"/>
        <source>Looking for an update ...</source>
        <translation>Nach einem Update wird gesucht …</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="105"/>
        <source>No update needed.</source>
        <translation>Kein Update nötig.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="106"/>
        <source>Look again</source>
        <translation>Erneut suchen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="110"/>
        <source>Download</source>
        <translation>Download</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="111"/>
        <source>Settings and saved passwords stay. The device restarts at the end. If the new version does not start, it goes back to this one.</source>
        <translation>Einstellungen und gespeicherte Passwörter bleiben. Am Ende startet das Gerät neu. Startet die neue Version nicht, kehrt es zu dieser zurück.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="114"/>
        <source>Install</source>
        <translation>Installieren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="78"/>
        <source>Leave the device switched on.</source>
        <translation>Das Gerät eingeschaltet lassen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="120"/>
        <source>New firmware from the PC</source>
        <translation>Neue Firmware vom PC</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiUpdate.cpp" line="124"/>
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
</context>
<context>
    <name>OsdUpdate</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="45"/>
        <source>The address must start with http:// or https://, end with .bin and have at most 200 characters, without spaces, special letters or a user name.</source>
        <translation>Die Adresse muss mit http:// oder https:// beginnen, mit .bin enden und höchstens 200 Zeichen haben, ohne Leerzeichen, Umlaute und Benutzernamen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="48"/>
        <source>The address cannot be reached: %1.</source>
        <translation>Die Adresse ist nicht erreichbar: %1.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="54"/>
        <source>There is no firmware at this address.</source>
        <translation>Unter dieser Adresse liegt keine Firmware.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="56"/>
        <source>The server does not tell the size of the file.</source>
        <translation>Der Server nennt die Größe der Datei nicht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="58"/>
        <source>The address has another version now. Nothing was changed.</source>
        <translation>Unter der Adresse liegt jetzt eine andere Version. Es wurde nichts geändert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="64"/>
        <source>The flash memory does not accept the update.</source>
        <translation>Der Flash-Speicher nimmt das Update nicht an.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="66"/>
        <source>Writing the update failed. The firmware did not change.</source>
        <translation>Schreiben des Updates fehlgeschlagen. Die Firmware ist unverändert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="68"/>
        <source>The download is damaged. The firmware did not change.</source>
        <translation>Der Download ist beschädigt. Die Firmware ist unverändert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="70"/>
        <source>The update is not usable. The firmware did not change.</source>
        <translation>Das Update ist nicht brauchbar. Die Firmware ist unverändert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/port/OsdOta.cpp" line="124"/>
        <source>The last download still ends. Try again in a moment.</source>
        <translation>Der letzte Download wird noch beendet. Gleich noch einmal versuchen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="60"/>
        <source>The update is not for this device.</source>
        <translation>Das Update ist nicht für dieses Gerät.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="62"/>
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
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="50"/>
        <source>The download failed: %1. The firmware did not change.</source>
        <translation>Der Download ist fehlgeschlagen: %1. Die Firmware ist unverändert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="52"/>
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
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="19"/>
        <source>The connection failed (code %1).</source>
        <translation>Die Verbindung ist fehlgeschlagen (Code %1).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="21"/>
        <source>Wi-Fi did not start.</source>
        <translation>Das WLAN ist nicht gestartet.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="25"/>
        <source>The name of the network must have 1 to 32 bytes.</source>
        <translation>Der Name des Netzes muss 1 bis 32 Bytes lang sein.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOnline.cpp" line="27"/>
        <source>The password must have 8 to 63 characters, or none for an open network.</source>
        <translation>Das Passwort muss 8 bis 63 Zeichen haben oder bei einem offenen Netz leer sein.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdWifi.cpp" line="373"/>
        <source>The saved password needs the microSD card with its key. Insert the card and try again.</source>
        <translation>Für das gespeicherte Passwort wird die microSD-Karte mit seinem Schlüssel gebraucht. Karte einlegen und erneut versuchen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdWifi.cpp" line="381"/>
        <source>The password is not saved; it is needed again after the next start.</source>
        <translation>Das Passwort ist nicht gespeichert; nach dem nächsten Start wird es erneut gebraucht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdWifi.cpp" line="383"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/ui/OsdUiSpoolman.cpp" line="282"/>
        <source>Not saved: the key file %1 is from a newer firmware.</source>
        <translation>Nicht gespeichert: Die Schlüsseldatei %1 stammt von einer neueren Firmware.</translation>
    </message>
</context>
<context>
    <name>PassphraseDialog</name>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="101"/>
        <source>Export NTAG passwords</source>
        <translation>NTAG-Passwörter exportieren</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="102"/>
        <source>Import NTAG passwords</source>
        <translation>NTAG-Passwörter importieren</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="108"/>
        <source>Export password:</source>
        <translation>Export-Passwort:</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="113"/>
        <source>Repeat:</source>
        <translation>Wiederholen:</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="115"/>
        <source>For the display device (LCDWIKI ES3C40P)</source>
        <translation>Für das Display-Gerät (LCDWIKI ES3C40P)</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="151"/>
        <source>The passwords do not match.</source>
        <translation>Die Passwörter stimmen nicht überein.</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="153"/>
        <source>Enter the export password.</source>
        <translation>Export-Passwort eingeben.</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="159"/>
        <source>Copy the file to the folder %1 of the microSD card. It is easier to crack than a normal export: choose a long password and delete the file after the import.</source>
        <extracomment>%1 = folder on the microSD card</extracomment>
        <translation>Die Datei in den Ordner %1 der microSD-Karte kopieren. Sie ist leichter zu knacken als ein normaler Export: ein langes Passwort wählen und die Datei nach dem Import löschen.</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="162"/>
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
        <location filename="../src/ui/uihelpers.cpp" line="23"/>
        <source>%1 (planned)</source>
        <extracomment>Suffix for features that are not implemented yet</extracomment>
        <translation>%1 (geplant)</translation>
    </message>
    <message>
        <location filename="../src/ui/uihelpers.cpp" line="30"/>
        <source>Not implemented yet.</source>
        <translation>Noch nicht umgesetzt.</translation>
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
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="32"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSplitter.cpp" line="239"/>
        <source>No tag on the reader.</source>
        <translation>Kein Tag auf dem Reader.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="36"/>
        <source>The tag was lost during the command.</source>
        <translation>Der Tag ging während des Befehls verloren.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="38"/>
        <source>Authentication failed.</source>
        <translation>Authentifizierung fehlgeschlagen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="40"/>
        <source>Reading failed.</source>
        <translation>Lesen fehlgeschlagen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="42"/>
        <source>Writing failed.</source>
        <translation>Schreiben fehlgeschlagen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="44"/>
        <source>Reading back after writing failed.</source>
        <translation>Zurücklesen nach dem Schreiben fehlgeschlagen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="46"/>
        <source>Another tag is on the reader.</source>
        <translation>Auf dem Reader liegt ein anderer Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="48"/>
        <source>The reader is in use on its own screen or by another program.</source>
        <translation>Der Reader wird gerade an seinem eigenen Display oder von einem anderen Programm benutzt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="50"/>
        <source>Not confirmed on the screen of the device; nothing was saved.</source>
        <translation>Am Bildschirm des Geräts nicht bestätigt; nichts wurde gespeichert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="55"/>
        <source>The device could not save it: %1</source>
        <translation>Das Gerät konnte es nicht speichern: %1</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="186"/>
        <source>The reader has not identified itself yet; try again in a moment (is the firmware flashed?).</source>
        <translation>Der Reader hat sich noch nicht gemeldet; bitte gleich noch einmal versuchen (ist die Firmware geflasht?).</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="196"/>
        <source>The reader runs firmware %1; OmniSpool needs version %2 or newer. Please flash the current firmware first.</source>
        <translation>Auf dem Reader läuft Firmware %1; OmniSpool braucht Version %2 oder neuer. Bitte zuerst die aktuelle Firmware flashen.</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="47"/>
        <location filename="../src/core/readerconnection.cpp" line="291"/>
        <location filename="../src/core/readerconnection.cpp" line="540"/>
        <location filename="../src/core/readerconnection.cpp" line="550"/>
        <source>Reader check</source>
        <translation>Reader-Prüfung</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="300"/>
        <location filename="../src/core/readerconnection.cpp" line="371"/>
        <source>Connect to the reader first.</source>
        <translation>Erst mit dem Reader verbinden.</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="304"/>
        <location filename="../src/core/readerconnection.cpp" line="376"/>
        <source>Another action is still running (%1).</source>
        <translation>Es läuft noch eine andere Aktion (%1).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSplitter.cpp" line="86"/>
        <source>The command is too long for this reader (%1 of %2 characters).</source>
        <translation>Der Befehl ist für diesen Reader zu lang (%1 von %2 Zeichen).</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="413"/>
        <source>The reader sent a line longer than 1 MiB; it was discarded.</source>
        <translation>Der Reader hat eine Zeile mit mehr als 1 MiB gesendet; sie wurde verworfen.</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="498"/>
        <source>Reader sent an unknown line: %1</source>
        <translation>Reader hat eine unbekannte Zeile gesendet: %1</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="502"/>
        <source>The board does not start: it cannot read firmware from its flash memory. Is a wire on a pin of the flash chip (ESP32: CMD, CLK, SD0 to SD3 or D0 to D3)? Unplug USB and move it. Otherwise flash the firmware again. Further lines of this kind are hidden.</source>
        <translation>Das Board startet nicht: Es kann keine Firmware aus seinem Flash-Speicher lesen. Steckt eine Leitung auf einem Pin des Flash-Chips (ESP32: CMD, CLK, SD0 bis SD3 oder D0 bis D3)? USB abziehen und die Leitung umstecken. Sonst die Firmware neu flashen. Weitere Zeilen dieser Art werden ausgeblendet.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSplitter.cpp" line="199"/>
        <source>Tag %1 is on the reader instead of tag %2.</source>
        <extracomment>%1 = UID on the reader, %2 = expected UID</extracomment>
        <translation>Auf dem Reader liegt Tag %1 statt Tag %2.</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="469"/>
        <location filename="../src/core/readerconnection.cpp" line="620"/>
        <source>Reader error: %1</source>
        <translation>Fehler vom Reader: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSplitter.cpp" line="255"/>
        <source>%1 NFC-V tags are on the reader; using %2.</source>
        <extracomment>%1 = number of tags, %2 = UID</extracomment>
        <translation>%1 NFC-V-Tags liegen auf dem Reader; %2 wird benutzt.</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="642"/>
        <source>Timeout: %1 (is the reader responding, is the firmware flashed?)</source>
        <translation>Zeitüberschreitung: %1 (antwortet der Reader, ist die Firmware geflasht?)</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="655"/>
        <source>The reader restarted; stopped: %1</source>
        <extracomment>%1 = action, e.g. Write OpenSpool tag</extracomment>
        <translation>Der Reader ist neu gestartet; abgebrochen: %1</translation>
    </message>
    <message>
        <location filename="../src/core/readerconnection.cpp" line="73"/>
        <location filename="../src/core/readerconnection.cpp" line="663"/>
        <source>Reader disconnected: %1</source>
        <translation>Reader getrennt: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscReply.cpp" line="34"/>
        <source>Several tags on the reader. Leave only one.</source>
        <translation>Mehrere Tags auf dem Reader. Bitte nur eines auflegen.</translation>
    </message>
</context>
<context>
    <name>ReaderPanel</name>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="146"/>
        <source>Reader</source>
        <translation>Reader</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="150"/>
        <source>e.g. Uno, Pico, D1 mini</source>
        <translation>z. B. Uno, Pico, D1 mini</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="151"/>
        <source>Finds the microcontroller by board or chip name, across all manufacturers.</source>
        <translation>Findet den Mikrocontroller über den Board- oder Chipnamen, über alle Hersteller.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="162"/>
        <source>Refresh</source>
        <translation>Aktualisieren</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="174"/>
        <source>Search:</source>
        <translation>Suche:</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="175"/>
        <source>Manufacturer:</source>
        <translation>Hersteller:</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="176"/>
        <source>Microcontroller:</source>
        <translation>Mikrocontroller:</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="177"/>
        <source>Connection:</source>
        <translation>Verbindung:</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="178"/>
        <location filename="../src/ui/readerpanel.cpp" line="886"/>
        <source>Port:</source>
        <translation>Port:</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="188"/>
        <source>RFID reader:</source>
        <translation>RFID-Reader:</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="191"/>
        <source>Reader wiring</source>
        <translation>Verdrahtung des Readers</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="203"/>
        <source>Bus:</source>
        <translation>Bus:</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="204"/>
        <source>I²C address:</source>
        <translation>I²C-Adresse:</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="216"/>
        <location filename="../src/ui/readerpanel.cpp" line="1022"/>
        <source>Flash firmware</source>
        <translation>Firmware flashen</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="222"/>
        <source>Cancel flashing</source>
        <translation>Flashen abbrechen</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="224"/>
        <source>Ends the flash tool or the wait for the board.</source>
        <translation>Beendet das Flash-Werkzeug oder das Warten auf das Board.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="225"/>
        <location filename="../src/ui/readerpanel.cpp" line="966"/>
        <source>Connect</source>
        <translation>Verbinden</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="227"/>
        <location filename="../src/ui/readerpanel.cpp" line="865"/>
        <location filename="../src/ui/readerpanel.cpp" line="947"/>
        <source>Not connected</source>
        <translation>Nicht verbunden</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="230"/>
        <location filename="../src/ui/readerpanel.cpp" line="950"/>
        <source>Device: -</source>
        <translation>Gerät: -</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="236"/>
        <source>Update firmware</source>
        <translation>Firmware aktualisieren</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="238"/>
        <source>Writes the firmware shipped with this program to the reader.</source>
        <translation>Schreibt die mit diesem Programm gelieferte Firmware auf den Reader.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="246"/>
        <source>Wi-Fi...</source>
        <translation>WLAN...</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="248"/>
        <source>Network of the reader, its access password and new firmware from the web.</source>
        <translation>Netz des Readers, sein Zugriffspasswort und neue Firmware aus dem Internet.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="360"/>
        <source>Reader setting sent: %1</source>
        <extracomment>%1 = setting, e.g. mfrc522,spi,ss=15,rst=0</extracomment>
        <translation>Reader-Einstellung gesendet: %1</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="387"/>
        <source>Flashing: %1 %</source>
        <translation>Flashen: %1 %</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="457"/>
        <source>Planned: %1</source>
        <extracomment>%1 = list of microcontrollers</extracomment>
        <translation>Geplant: %1</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="514"/>
        <location filename="../src/ui/readerpanel.cpp" line="529"/>
        <source>%1 (experimental)</source>
        <translation>%1 (experimentell)</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="518"/>
        <source>Experimental: the firmware is not tested on hardware yet.</source>
        <translation>Experimentell: Die Firmware ist auf Hardware noch nicht getestet.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="561"/>
        <source>%1 (fixed)</source>
        <extracomment>%1 = I2C address, e.g. 0x28</extracomment>
        <translation>%1 (fest)</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="582"/>
        <source>USB serial</source>
        <translation>USB-seriell</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="584"/>
        <source>Wi-Fi</source>
        <translation>WLAN</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="586"/>
        <source>Bluetooth</source>
        <translation>Bluetooth</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="604"/>
        <source>The pin layout follows with firmware support for this combination.</source>
        <translation>Die Pinbelegung folgt mit der Firmware-Unterstützung für diese Kombination.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="622"/>
        <source>%1 (hardware I²C, fixed)</source>
        <extracomment>%1 = board pin, e.g. &quot;D5 (GPIO14)&quot;</extracomment>
        <translation>%1 (Hardware-I²C, fest)</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="623"/>
        <source>%1 (hardware SPI, fixed)</source>
        <translation>%1 (Hardware-SPI, fest)</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="633"/>
        <source>not used</source>
        <translation>nicht belegt</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="676"/>
        <source>%1 and %2 use the same pin.</source>
        <translation>%1 und %2 nutzen denselben Pin.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="684"/>
        <source>%1 is a boot pin and must be LOW at power-up.</source>
        <translation>%1 ist ein Boot-Pin und muss beim Einschalten LOW sein.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="687"/>
        <source>%1 is a boot pin and must be HIGH at power-up.</source>
        <translation>%1 ist ein Boot-Pin und muss beim Einschalten HIGH sein.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="693"/>
        <source>Leave the pins CMD, CLK and SD0 to SD3 (D0 to D3) free: they belong to the flash chip, and the ESP32 does not start with a wire on them.</source>
        <translation>Die Pins CMD, CLK und SD0 bis SD3 (D0 bis D3) frei lassen: Sie gehören zum Flash-Chip, und mit einer Leitung daran startet der ESP32 nicht.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="699"/>
        <source>SDA and SCL must belong to the same I²C block: SDA on GPIO 0, 4, 8 … with SCL on GPIO 1, 5, 9 …, or SDA on GPIO 2, 6, 10 … with SCL on GPIO 3, 7, 11 …</source>
        <translation>SDA und SCL müssen zum selben I²C-Block gehören: SDA an GPIO 0, 4, 8 … mit SCL an GPIO 1, 5, 9 … oder SDA an GPIO 2, 6, 10 … mit SCL an GPIO 3, 7, 11 …</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="703"/>
        <source>The usual RC522 module is wired for SPI; I²C needs changes on the module.</source>
        <translation>Das übliche RC522-Modul ist für SPI verdrahtet; für I²C muss das Modul umgebaut werden.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="707"/>
        <source>PN532 module switches: 1 ON, 2 OFF for I²C.</source>
        <translation>Schalter am PN532-Modul: 1 ON, 2 OFF für I²C.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="708"/>
        <source>PN532 module switches: 1 OFF, 2 ON for SPI.</source>
        <translation>Schalter am PN532-Modul: 1 OFF, 2 ON für SPI.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="710"/>
        <source>Modules with the switches SET0 and SET1: SET0 on H, SET1 on L for I²C.</source>
        <translation>Module mit den Schaltern SET0 und SET1: SET0 auf H, SET1 auf L für I²C.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="711"/>
        <source>Modules with the switches SET0 and SET1: SET0 on L, SET1 on H for SPI.</source>
        <translation>Module mit den Schaltern SET0 und SET1: SET0 auf L, SET1 auf H für SPI.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="712"/>
        <source>On boards with 3.3 V signals, supply the PN532 with 3.3 V.</source>
        <translation>An Boards mit 3,3-V-Signalen den PN532 mit 3,3 V versorgen.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="713"/>
        <source>The PN532 is tested over I²C only; magic card functions stay off.</source>
        <translation>Der PN532 ist nur über I²C getestet; Magic-Karten-Funktionen bleiben aus.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="724"/>
        <source>The CLRC663 is tested over SPI only; magic card functions stay off.</source>
        <translation>Der CLRC663 ist nur über SPI getestet; Magic-Funktionen bleiben aus.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="727"/>
        <source>The reader gets these settings when the app connects.</source>
        <translation>Der Reader bekommt diese Einstellungen beim Verbinden.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="779"/>
        <source>The ST25R3916 is not tested on hardware yet; magic card functions stay off.</source>
        <translation>Der ST25R3916 ist auf Hardware noch nicht getestet; Magic-Karten-Funktionen bleiben aus.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="799"/>
        <source>The PN5180 is not tested on hardware yet; magic card functions stay off.</source>
        <translation>Der PN5180 ist auf Hardware noch nicht getestet; Magic-Karten-Funktionen bleiben aus.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="821"/>
        <source>The %1 is not tested on hardware yet; this chip cannot send the frames for magic card functions.</source>
        <extracomment>%1 = reader chip, PN7150 or PN7160</extracomment>
        <translation>Der %1 ist auf Hardware noch nicht getestet; dieser Chip kann die Rahmen für Magic-Karten-Funktionen nicht senden.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="855"/>
        <source>Looking for readers in the network ...</source>
        <translation>Suche nach Readern im Netz ...</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="856"/>
        <source>No reader found. A new reader needs your network first: connect it once over USB and enter the network under &quot;Wi-Fi...&quot;; a reader with a screen joins it in its settings. A reader behind a router is found once it was connected over USB.</source>
        <translation>Kein Reader gefunden. Ein neuer Reader kennt das Netz noch nicht: ihn einmal über USB verbinden und das Netz unter „WLAN...“ eintragen; ein Reader mit Bildschirm verbindet sich in seinen Einstellungen. Ein Reader hinter einem Router wird gefunden, nachdem er einmal über USB verbunden war.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="869"/>
        <source>Access password</source>
        <translation>Zugriffspasswort</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="871"/>
        <source>Password of the reader %1:</source>
        <extracomment>%1 = name of the reader in the network</extracomment>
        <translation>Passwort des Readers %1:</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="872"/>
        <source>The password is wrong.</source>
        <translation>Das Passwort ist falsch.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="876"/>
        <location filename="../src/ui/readerpanel.cpp" line="938"/>
        <source>Connecting ...</source>
        <translation>Verbinde ...</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="886"/>
        <source>Device:</source>
        <translation>Gerät:</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="922"/>
        <source>No reader found in the network yet.</source>
        <translation>Noch kein Reader im Netz gefunden.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="966"/>
        <source>Cancel</source>
        <translation>Abbrechen</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1048"/>
        <source>No firmware</source>
        <translation>Keine Firmware</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1049"/>
        <source>You can also choose a firmware file yourself.</source>
        <translation>Alternativ lässt sich selbst eine Firmware-Datei auswählen.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1051"/>
        <source>Choose file...</source>
        <translation>Datei auswählen ...</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="717"/>
        <source>CLRC663 module switches: 1 ON, 2 ON for I²C; address 0x2B unless J1 or J2 is bridged.</source>
        <translation>Schalter am CLRC663-Modul: 1 ON, 2 ON für I²C; Adresse 0x2B, solange J1 und J2 offen sind.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="533"/>
        <source>Experimental: the driver is not or only partly tested on hardware.</source>
        <translation>Experimentell: Der Treiber ist an Hardware nicht oder nur teilweise getestet.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="719"/>
        <source>CLRC663 module switches: 1 OFF, 2 OFF for SPI.</source>
        <translation>Schalter am CLRC663-Modul: 1 OFF, 2 OFF für SPI.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="720"/>
        <source>The CLRC663 module documents disagree on pin 3V3 (logic supply input or regulator output): measure it with only 5 V connected before wiring it.</source>
        <translation>Die Unterlagen zum CLRC663-Modul widersprechen sich bei Pin 3V3 (Eingang der Logikversorgung oder Reglerausgang): vor dem Anschließen mit nur 5 V messen.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="723"/>
        <source>CLRC663 modules with a pin SD: connect SD to GND.</source>
        <translation>CLRC663-Module mit einem Pin SD: SD mit GND verbinden.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="730"/>
        <source>This board always uses %1; other pins chosen here have no effect.</source>
        <extracomment>%1 = pins, e.g. &quot;RST = D9 (9)&quot;</extracomment>
        <translation>Dieses Board nutzt immer %1; andere hier gewählte Pins haben keine Wirkung.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="733"/>
        <source>The reader gets these pins when the app connects.</source>
        <translation>Der Reader bekommt diese Pins beim Verbinden.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="738"/>
        <source>The connector with IO2 to IO21 carries only signals: GND and 3.3 V are on the IIC connector.</source>
        <translation>Der Stecker mit IO2 bis IO21 führt nur Signale: GND und 3,3 V liegen am IIC-Stecker.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="741"/>
        <source>Connect RST of the RC522 to 3.3 V.</source>
        <translation>RST des RC522 mit 3,3 V verbinden.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="744"/>
        <source>This board has no SPI at its connectors; the reader runs on I²C.</source>
        <translation>Dieses Board hat kein SPI an seinen Steckern; der Reader läuft über I²C.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="746"/>
        <source>The connector supplies 5 V; a 3.3 V reader needs a 3.3 V regulator.</source>
        <translation>Der Stecker liefert 5 V; ein 3,3-V-Reader braucht einen 3,3-V-Regler.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="748"/>
        <source>The connector supplies 3.3 V for the reader.</source>
        <translation>Der Stecker liefert 3,3 V für den Reader.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="750"/>
        <source>The pads carry no supply voltage; take 5 V from another connector through a 3.3 V regulator.</source>
        <translation>Die Lötpads führen keine Versorgungsspannung; 5 V von einem anderen Stecker über einen 3,3-V-Regler nehmen.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="753"/>
        <source>The reader pins are solder pads without a connector.</source>
        <translation>Die Reader-Pins sind Lötpads ohne Stecker.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="755"/>
        <source>The I²C pins are on the fan board header; remove the fan board first.</source>
        <translation>Die I²C-Pins liegen am Stecker der Lüfterplatine; die Lüfterplatine vorher abnehmen.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="758"/>
        <source>A level shifter on the board puts 5 V signals on the I²C connector.</source>
        <translation>Ein Pegelwandler auf dem Board legt 5-V-Signale an den I²C-Stecker.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="761"/>
        <source>The pins are on an FPC connector: use an FPC adapter and check pin 1 with a continuity test.</source>
        <translation>Die Pins liegen an einem FPC-Stecker: einen FPC-Adapter verwenden und Pin 1 mit einer Durchgangsprüfung bestimmen.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="764"/>
        <source>The board runs only with 24 V at its power input; USB alone does not power it.</source>
        <translation>Das Board läuft nur mit 24 V am Versorgungseingang; USB allein versorgt es nicht.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="768"/>
        <source>Powered over USB only with the jumper %1 set.</source>
        <extracomment>%1 = jumper name on the board, e.g. &quot;JP3 VUSB&quot;</extracomment>
        <translation>Versorgung über USB nur mit gestecktem Jumper %1.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="771"/>
        <source>ST25R3916 on I²C: M5Stack NFC Unit (5 V, no IRQ pin), or the Elechouse module with its solder pad I2C closed.</source>
        <translation>ST25R3916 an I²C: M5Stack NFC Unit (5 V, kein IRQ-Pin) oder das Elechouse-Modul mit geschlossenem Lötpad I2C.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="773"/>
        <source>ST25R3916 on SPI: the Elechouse module as delivered.</source>
        <translation>ST25R3916 an SPI: das Elechouse-Modul im Lieferzustand.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="774"/>
        <source>The Elechouse module needs 5 V; its signals are 3.3 V.</source>
        <translation>Das Elechouse-Modul braucht 5 V; seine Signale haben 3,3 V.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="777"/>
        <source>5 V for the module: %1.</source>
        <extracomment>%1 = connector pins, e.g. P3-1</extracomment>
        <translation>5 V für das Modul: %1.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="778"/>
        <source>IRQ is optional: without it the firmware asks the chip over the bus.</source>
        <translation>IRQ ist wahlfrei: Ohne ihn fragt die Firmware den Chip über den Bus ab.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="784"/>
        <source>The PN5180 module needs 5 V (RF driver, up to 250 mA) and 3.3 V (logic, about 40 mA); its signals are 3.3 V.</source>
        <translation>Das PN5180-Modul braucht 5 V (HF-Treiber, bis 250 mA) und 3,3 V (Logik, etwa 40 mA); seine Signale haben 3,3 V.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="788"/>
        <source>5 V for the PN5180: %1.</source>
        <extracomment>%1 = connector pins, e.g. P3-1</extracomment>
        <translation>5 V für den PN5180: %1.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="790"/>
        <source>Pin VUSB carries the USB 5 V only with solder bridge SJ1 closed.</source>
        <translation>Pin VUSB führt die 5 V vom USB nur mit geschlossener Lötbrücke SJ1.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="792"/>
        <source>The board&apos;s documents disagree whether pin 5V carries the USB 5 V: measure it before wiring.</source>
        <translation>Die Unterlagen des Boards widersprechen sich, ob Pin 5V die 5 V vom USB führt: vor dem Anschließen messen.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="795"/>
        <source>USB supplies 500 mA for all outputs together; the PN5180 takes up to about 290 mA of it.</source>
        <translation>USB liefert 500 mA für alle Ausgänge zusammen; der PN5180 braucht davon bis etwa 290 mA.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="798"/>
        <source>Choose a free pin for BUSY.</source>
        <translation>Einen freien Pin für BUSY wählen.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="805"/>
        <source>IRQ and VEN must both be connected: the modules have no pull resistor on VEN, and the chip is read only when IRQ is high.</source>
        <translation>IRQ und VEN müssen beide angeschlossen sein: Die Module haben keinen Pull-Widerstand an VEN, und der Chip wird nur gelesen, wenn IRQ high ist.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="808"/>
        <source>PN7150 module: VBAT 3 to 5 V, PVDD 3.3 V; the I²C pull-ups are on the module.</source>
        <translation>PN7150-Modul: VBAT 3 bis 5 V, PVDD 3,3 V; die I²C-Pull-ups sitzen auf dem Modul.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="811"/>
        <source>PN7160 module: VDD 3.3 V, VANT 3.3 V or 5 V, DWL left open. Before 5 V on VANT check that VDD and VANT are not connected (the schematic shows a 0 Ω bridge R25).</source>
        <translation>PN7160-Modul: VDD 3,3 V, VANT 3,3 V oder 5 V, DWL offen lassen. Vor 5 V an VANT prüfen, dass VDD und VANT nicht verbunden sind (der Schaltplan zeigt eine 0-Ω-Brücke R25).</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="815"/>
        <source>The PN7160 module has no I²C pull-ups: 2.2 kΩ from SDA and SCL to 3.3 V.</source>
        <translation>Das PN7160-Modul hat keine I²C-Pull-ups: 2,2 kΩ von SDA und SCL nach 3,3 V.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="818"/>
        <source>OmniSpool never changes the chip&apos;s stored settings; its RF supply setting must fit the VANT voltage.</source>
        <translation>OmniSpool ändert die im Chip gespeicherten Einstellungen nie; seine Einstellung der HF-Versorgung muss zur VANT-Spannung passen.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="922"/>
        <source>No serial port selected.</source>
        <translation>Kein serieller Port gewählt.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="933"/>
        <source>Could not open %1: %2</source>
        <translation>%1 konnte nicht geöffnet werden: %2</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="966"/>
        <source>Disconnect</source>
        <translation>Trennen</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="946"/>
        <source>Connected to %1</source>
        <translation>Verbunden mit %1</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1003"/>
        <source>The board is now %1; please confirm again.</source>
        <extracomment>%1 = microcontroller, e.g. ESP32-S3</extracomment>
        <translation>Das Board ist jetzt %1; bitte erneut bestätigen.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1016"/>
        <source>Choose firmware file</source>
        <extracomment>%1 = file patterns, e.g. *.uf2 *.bin *.hex</extracomment>
        <translation>Firmware-Datei wählen</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1024"/>
        <source>Flash</source>
        <translation>Flashen</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1025"/>
        <source>Other file...</source>
        <translation>Andere Datei ...</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1034"/>
        <source>Cancelled.</source>
        <translation>Abgebrochen.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="218"/>
        <source>Writes the OmniSpool firmware to the microcontroller: ESP chips with esptool, the Raspberry Pi Pico via its boot loader drive.</source>
        <translation>Schreibt die OmniSpool-Firmware auf den Mikrocontroller: ESP-Chips mit esptool, den Raspberry Pi Pico über sein Bootloader-Laufwerk.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="163"/>
        <source>Search for serial ports or readers in the network again</source>
        <translation>Serielle Ports oder Reader im Netz erneut suchen</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1017"/>
        <source>Firmware (%1)</source>
        <translation>Firmware (%1)</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1103"/>
        <source>Reader set to %1, as reported by the reader.</source>
        <extracomment>%1 = reader, e.g. RC522 (MFRC522)</extracomment>
        <translation>Reader auf %1 eingestellt, wie vom Reader gemeldet.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1110"/>
        <source>Bus set to %1, as reported by the reader.</source>
        <extracomment>%1 = SPI or I2C</extracomment>
        <translation>Bus auf %1 eingestellt, wie vom Reader gemeldet.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1132"/>
        <source>This board cannot use the %1.</source>
        <extracomment>%1 = reader, e.g. PN5180</extracomment>
        <translation>Dieses Board kann den %1 nicht nutzen.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1144"/>
        <source>Reader setting</source>
        <translation>Reader-Einstellung</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1159"/>
        <source>Microcontroller set to %1, as reported by the reader.</source>
        <extracomment>%1 = microcontroller, e.g. ESP32-S3</extracomment>
        <translation>Mikrocontroller auf %1 eingestellt, wie vom Reader gemeldet.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1178"/>
        <source>Firmware update available: v%1 → v%2</source>
        <translation>Firmware-Update verfügbar: v%1 → v%2</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1192"/>
        <source>The reader runs firmware v%1 (protocol %2). This program needs protocol %3 to work with the reader.

Write firmware v%4 for the %5 now? The firmware on the controller is replaced. Tags are not touched.</source>
        <extracomment>%5 = name of the board</extracomment>
        <translation>Der Reader hat Firmware v%1 (Protokoll %2). Dieses Programm braucht Protokoll %3, um mit dem Reader zu arbeiten.

Firmware v%4 für %5 jetzt schreiben? Die Firmware auf dem Controller wird ersetzt. Tags werden nicht verändert.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1204"/>
        <source>Check the board first: other boards report the same chip. The firmware of another board can leave outputs such as a heater switched on. If yours is a different one, choose &quot;Later&quot;, disconnect and pick it in the sidebar.</source>
        <translation>Zuerst das Board prüfen: Andere Boards melden denselben Chip. Die Firmware eines anderen Boards kann Ausgänge wie eine Heizung eingeschaltet lassen. Bei einem anderen Board „Später“ wählen, trennen und es in der Seitenleiste einstellen.</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1207"/>
        <source>Firmware update needed</source>
        <translation>Firmware-Update nötig</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1211"/>
        <source>Update now</source>
        <translation>Jetzt aktualisieren</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1212"/>
        <source>Later</source>
        <translation>Später</translation>
    </message>
    <message>
        <location filename="../src/ui/readerpanel.cpp" line="1261"/>
        <source>Device: %1
Firmware: v%2</source>
        <translation>Gerät: %1
Firmware: v%2</translation>
    </message>
</context>
<context>
    <name>ReaderWifi</name>
    <message>
        <location filename="../src/core/readerwifi.cpp" line="35"/>
        <source>The reader does not answer.</source>
        <translation>Der Reader antwortet nicht.</translation>
    </message>
    <message>
        <location filename="../src/core/readerwifi.cpp" line="39"/>
        <source>The connection to the reader was lost.</source>
        <translation>Die Verbindung zum Reader ist abgebrochen.</translation>
    </message>
    <message>
        <location filename="../src/core/readerwifi.cpp" line="43"/>
        <source>The reader restarted.</source>
        <translation>Der Reader hat neu gestartet.</translation>
    </message>
    <message>
        <location filename="../src/core/readerwifi.cpp" line="73"/>
        <source>Choose the network in the settings of the reader.</source>
        <translation>Das Netzwerk wird in den Einstellungen des Readers gewählt.</translation>
    </message>
    <message>
        <location filename="../src/core/readerwifi.cpp" line="74"/>
        <source>The firmware of this reader offers no Wi-Fi.</source>
        <translation>Die Firmware dieses Readers bietet kein WLAN.</translation>
    </message>
    <message>
        <location filename="../src/core/readerwifi.cpp" line="75"/>
        <source>Choose the network in the settings of the reader. Its access password can be changed only over USB.</source>
        <translation>Das Netzwerk wird in den Einstellungen des Readers gewählt. Sein Zugriffspasswort lässt sich nur über USB ändern.</translation>
    </message>
    <message>
        <location filename="../src/core/readerwifi.cpp" line="76"/>
        <source>Network and access password can be changed only over USB.</source>
        <translation>Netzwerk und Zugriffspasswort lassen sich nur über USB ändern.</translation>
    </message>
    <message>
        <location filename="../src/core/readerwifi.cpp" line="91"/>
        <source>Wi-Fi network</source>
        <translation>WLAN</translation>
    </message>
    <message>
        <location filename="../src/core/readerwifi.cpp" line="96"/>
        <source>Join Wi-Fi network</source>
        <translation>WLAN verbinden</translation>
    </message>
    <message>
        <location filename="../src/core/readerwifi.cpp" line="105"/>
        <source>Forget Wi-Fi network</source>
        <translation>WLAN vergessen</translation>
    </message>
    <message>
        <location filename="../src/core/readerwifi.cpp" line="122"/>
        <location filename="../src/core/readerwifi.cpp" line="134"/>
        <source>Access password</source>
        <translation>Zugriffspasswort</translation>
    </message>
    <message>
        <location filename="../src/core/readerwifi.cpp" line="126"/>
        <source>The reader does something else; try again.</source>
        <translation>Der Reader macht gerade etwas anderes; noch einmal versuchen.</translation>
    </message>
    <message>
        <location filename="../src/core/readerwifi.cpp" line="142"/>
        <source>Look for new firmware</source>
        <translation>Nach neuer Firmware suchen</translation>
    </message>
    <message>
        <location filename="../src/core/readerwifi.cpp" line="148"/>
        <location filename="../src/core/readerwifi.cpp" line="176"/>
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
        <location filename="../src/core/sectorscan.cpp" line="54"/>
        <source>Trying the Bambu keys derived from UID %1 first.</source>
        <translation>Probiere zuerst die aus UID %1 abgeleiteten Bambu-Schlüssel.</translation>
    </message>
    <message>
        <location filename="../src/core/sectorscan.cpp" line="37"/>
        <location filename="../src/core/sectorscan.cpp" line="71"/>
        <source>Sector scan</source>
        <translation>Sektor-Scan</translation>
    </message>
</context>
<context>
    <name>SendPasswordsDialog</name>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="172"/>
        <source>Send passwords to the display device</source>
        <translation>Passwörter an das Display-Gerät senden</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="174"/>
        <source>The passwords go to the device over the USB cable in clear text. The device saves them encrypted, the key is on its microSD card: anyone who has the device and the card can read them.</source>
        <translation>Die Passwörter gehen im Klartext über das USB-Kabel an das Gerät. Das Gerät speichert sie verschlüsselt, der Schlüssel liegt auf seiner microSD-Karte: Wer Gerät und Karte hat, kann sie lesen.</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="189"/>
        <source>Select all</source>
        <translation>Alle auswählen</translation>
    </message>
    <message>
        <location filename="../src/ui/passworddialogs.cpp" line="194"/>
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
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="490"/>
        <source>Tag %1 is already linked to spool %2.</source>
        <translation>Tag %1 ist schon mit Spule %2 verknüpft.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="493"/>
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
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="454"/>
        <source>Step 1 of 2: tag %1 unlinked from %2.</source>
        <translation>Schritt 1 von 2: Tag %1 von %2 gelöst.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="498"/>
        <source>Step 2 of 2: tag %1 linked to spool %2.</source>
        <translation>Schritt 2 von 2: Tag %1 mit Spule %2 verknüpft.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="501"/>
        <source>Step 2 of 2 failed, tag %1 is now not linked to anything: %2</source>
        <translation>Schritt 2 von 2 fehlgeschlagen, Tag %1 ist jetzt mit nichts verknüpft: %2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="312"/>
        <source>Spool %1 has no linked tag.</source>
        <translation>Spule %1 hat keinen verknüpften Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="458"/>
        <source>Tag %1 was no longer linked to spool %2.</source>
        <translation>Tag %1 war schon nicht mehr mit Spule %2 verknüpft.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="460"/>
        <source>Unlinking tag %1 from spool %2 failed: %3</source>
        <translation>Lösen von Tag %1 von Spule %2 fehlgeschlagen: %3</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="464"/>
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
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="574"/>
        <source>Unencrypted connection</source>
        <translation>Unverschlüsselte Verbindung</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="575"/>
        <source>%1 uses http:// without encryption. The user name and password can be read on the way to the server.

Send them anyway? An https:// address (e.g. through a reverse proxy) avoids this.</source>
        <translation>%1 nutzt http:// ohne Verschlüsselung. Benutzername und Passwort können auf dem Weg zum Server mitgelesen werden.

Trotzdem senden? Eine https://-Adresse (z. B. über einen Reverse Proxy) vermeidet das.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="602"/>
        <source>Nothing sent: the password goes over http:// only after you confirm the warning.</source>
        <translation>Nichts gesendet: Über http:// geht das Passwort erst nach Bestätigung der Warnung raus.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="719"/>
        <source>Connected to Spoolman %1.</source>
        <translation>Mit Spoolman %1 verbunden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="720"/>
        <source>Connected to Spoolman %1. Linking tags needs Spoolman %2 or newer.</source>
        <translation>Mit Spoolman %1 verbunden. Zum Verknüpfen von Tags wird Spoolman %2 oder neuer benötigt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="723"/>
        <source>Tag %1 linked to spool %2.</source>
        <translation>Tag %1 mit Spule %2 verknüpft.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="706"/>
        <source>spool %1</source>
        <translation>Spule %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="707"/>
        <source>filament %1</source>
        <translation>Filament %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="711"/>
        <source>Move tag</source>
        <translation>Tag umhängen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="712"/>
        <source>Tag %1 is linked to %2. Unlink it there and link it to spool %3?</source>
        <translation>Tag %1 ist mit %2 verknüpft. Dort lösen und mit Spule %3 verknüpfen?</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="553"/>
        <source>Unlink tag</source>
        <translation>Tag lösen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="725"/>
        <source>Tag %1 belongs to spool %2.</source>
        <translation>Tag %1 gehört zu Spule %2.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="729"/>
        <source>No spool or filament is linked to tag %1.</source>
        <translation>Mit Tag %1 ist keine Spule und kein Filament verknüpft.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="733"/>
        <source>Tag %1 belongs to filament %2.</source>
        <translation>Tag %1 gehört zu Filament %2.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="734"/>
        <source>Tag %1 belongs to filament %2 (%3).</source>
        <translation>Tag %1 gehört zu Filament %2 (%3).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="555"/>
        <source>Unlink tag %1 from spool %2 in Spoolman? The data on the tag stays.</source>
        <translation>Tag %1 in Spoolman von Spule %2 lösen? Die Daten auf dem Tag bleiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscSpoolman.cpp" line="562"/>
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
        <location filename="../src/ui/spoolmantab.cpp" line="44"/>
        <source>Spoolman identifies a tag only by its hardware UID and links it to a spool on the Spoolman server. Nothing is written onto the tag, so any tag the reader can detect works, including a tag that also carries OpenSpool data.</source>
        <translation>Spoolman erkennt einen Tag nur an seiner Hardware-UID und verknüpft ihn mit einer Spule auf dem Spoolman-Server. Auf den Tag wird nichts geschrieben; jeder Tag, den der Reader erkennt, funktioniert, auch einer mit OpenSpool-Daten.</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="59"/>
        <source>e.g. http://spoolman.local:7912</source>
        <translation>z. B. http://spoolman.local:7912</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="60"/>
        <source>Test connection</source>
        <translation>Verbindung testen</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="65"/>
        <source>Spoolman server:</source>
        <translation>Spoolman-Server:</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="69"/>
        <source>only if the server asks for a login</source>
        <translation>nur wenn der Server eine Anmeldung verlangt</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="70"/>
        <source>HTTP basic authentication, e.g. of a reverse proxy. Clearing the user name also deletes the saved password.</source>
        <translation>HTTP-Basic-Authentifizierung, z. B. eines Reverse-Proxys. Wird der Benutzername geleert, wird auch das gespeicherte Passwort gelöscht.</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="76"/>
        <source>Saved in the system keychain and never shown.</source>
        <translation>Wird im System-Schlüsselbund gespeichert und nie angezeigt.</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="77"/>
        <source>Kept only until OmniSpool closes (no system keychain).</source>
        <translation>Wird nur bis zum Beenden von OmniSpool behalten (kein System-Schlüsselbund).</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="80"/>
        <source>Password:</source>
        <translation>Passwort:</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="82"/>
        <source>User name:</source>
        <translation>Benutzername:</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="86"/>
        <source>Show archived spools</source>
        <translation>Archivierte Spulen anzeigen</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="88"/>
        <source>Refresh</source>
        <translation>Aktualisieren</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="97"/>
        <source>ID</source>
        <translation>ID</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="97"/>
        <source>Filament</source>
        <translation>Filament</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="97"/>
        <source>Material</source>
        <translation>Material</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="98"/>
        <source>Color</source>
        <translation>Farbe</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="98"/>
        <source>Remaining</source>
        <translation>Rest</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="98"/>
        <source>Tags</source>
        <translation>Tags</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="107"/>
        <source>No tag read yet</source>
        <translation>Noch kein Tag gelesen</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="110"/>
        <source>Tag UID:</source>
        <translation>Tag-UID:</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="115"/>
        <location filename="../src/ui/spoolmantab.cpp" line="349"/>
        <source>Read tag UID</source>
        <translation>Tag-UID lesen</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="117"/>
        <source>Link tag to selected spool</source>
        <translation>Tag mit gewählter Spule verknüpfen</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="119"/>
        <source>Unlink tag</source>
        <translation>Tag lösen</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="121"/>
        <source>Find spool by tag</source>
        <translation>Spule zum Tag suchen</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="188"/>
        <source>Saved Spoolman password deleted.</source>
        <translation>Gespeichertes Spoolman-Passwort gelöscht.</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="189"/>
        <source>Deleting the saved Spoolman password failed: %1</source>
        <translation>Löschen des gespeicherten Spoolman-Passworts fehlgeschlagen: %1</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="206"/>
        <source>Saving the Spoolman password failed: %1</source>
        <translation>Speichern des Spoolman-Passworts fehlgeschlagen: %1</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="208"/>
        <source>Spoolman password saved in the system keychain.</source>
        <translation>Spoolman-Passwort im System-Schlüsselbund gespeichert.</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="210"/>
        <source>The Spoolman password is kept only until OmniSpool closes (no system keychain).</source>
        <translation>Das Spoolman-Passwort wird nur bis zum Beenden von OmniSpool behalten (kein System-Schlüsselbund).</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="231"/>
        <source>Enter the password here if it needs one.</source>
        <translation>Falls er eins braucht, das Passwort hier eingeben.</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="296"/>
        <source>%1 g</source>
        <translation>%1 g</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="304"/>
        <source>Archived</source>
        <translation>Archiviert</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="341"/>
        <source>Connect to the reader first.</source>
        <translation>Erst mit dem Reader verbinden.</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="350"/>
        <source>Reading the tag UID ... (place the tag on the reader)</source>
        <translation>Lese die Tag-UID … (Tag auf den Reader legen)</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="363"/>
        <source>Unexpected answer from the reader (UID).</source>
        <translation>Unerwartete Antwort vom Reader (UID).</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="368"/>
        <source>Tag UID read: %1</source>
        <translation>Tag-UID gelesen: %1</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="377"/>
        <location filename="../src/ui/spoolmantab.cpp" line="405"/>
        <source>Select a spool in the list first.</source>
        <translation>Erst eine Spule in der Liste auswählen.</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="381"/>
        <source>Read the tag UID first.</source>
        <translation>Erst die Tag-UID lesen.</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="424"/>
        <source>Another Spoolman request is still running; find the spool again afterwards.</source>
        <translation>Eine andere Spoolman-Anfrage läuft noch; die Spule danach erneut suchen.</translation>
    </message>
    <message>
        <location filename="../src/ui/spoolmantab.cpp" line="439"/>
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
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="147"/>
        <source>The reader did not accept the command.</source>
        <translation>Der Reader hat den Befehl nicht angenommen.</translation>
    </message>
    <message>
        <location filename="../src/core/taganalyzer.cpp" line="50"/>
        <location filename="../src/core/taganalyzer.cpp" line="72"/>
        <source>Analyse tag</source>
        <translation>Tag analysieren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="105"/>
        <source>Sector %1: try key %4 %2 of %3</source>
        <extracomment>%1 = sector, %2 = key number, %3 = number of keys, %4 = A or B</extracomment>
        <translation>Sektor %1: Schlüssel %4 %2 von %3 probieren</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="101"/>
        <source>Identify the tag</source>
        <translation>Tag erkennen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="114"/>
        <source>Sector %1: read the access bits</source>
        <extracomment>%1 = sector</extracomment>
        <translation>Sektor %1: Zugriffsbits lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="118"/>
        <source>Check whether block 0 is writable (nothing is written)</source>
        <translation>Prüfen, ob Block 0 beschreibbar ist (schreibt nichts)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="120"/>
        <source>Check for a MIFARE Classic magic tag with a wrong SAK (nothing is written)</source>
        <translation>Auf einen MIFARE-Classic-Magic-Tag mit falschem SAK prüfen (es wird nichts geschrieben)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="123"/>
        <source>Read the NTAG memory</source>
        <translation>NTAG-Speicher lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="125"/>
        <source>Read the NTAG memory with password %1 of %2</source>
        <extracomment>%1 = password number, %2 = number of passwords</extracomment>
        <translation>NTAG-Speicher mit Passwort %1 von %2 lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="133"/>
        <source>Read the NFC-V memory</source>
        <translation>NFC-V-Speicher lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="135"/>
        <source>Read the page protection (ICODE SLIX2)</source>
        <translation>Seitenschutz lesen (ICODE SLIX2)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="137"/>
        <source>Read the NXP signature (ICODE SLIX2)</source>
        <translation>NXP-Signatur lesen (ICODE SLIX2)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="152"/>
        <source>The reader did not answer.</source>
        <translation>Der Reader hat nicht geantwortet.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscAnalyzer.cpp" line="478"/>
        <source>The tag reports %1 blocks; this device reads at most %2.</source>
        <extracomment>%1 = blocks of the tag, %2 = limit</extracomment>
        <translation>Der Tag meldet %1 Blöcke; dieses Gerät liest höchstens %2.</translation>
    </message>
    <message>
        <location filename="../src/core/taganalyzer.cpp" line="132"/>
        <source>Fetch the stored tag password</source>
        <translation>Gespeichertes Tag-Passwort holen</translation>
    </message>
</context>
<context>
    <name>TagCloneFlow</name>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="48"/>
        <source>Connect to the reader first.</source>
        <translation>Erst mit dem Reader verbinden.</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="50"/>
        <source>Another action is still running (%1).</source>
        <translation>Es läuft noch eine andere Aktion (%1).</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="66"/>
        <source>Read the tag to clone</source>
        <translation>Quell-Tag lesen</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="83"/>
        <source>Read the tag to clone first.</source>
        <translation>Zuerst das Quell-Tag lesen.</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="94"/>
        <source>Clone</source>
        <translation>Klonen</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="105"/>
        <source>The tag could not be read: %1</source>
        <translation>Das Tag ließ sich nicht lesen: %1</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="112"/>
        <source>%1 cannot be cloned: %2</source>
        <extracomment>%1 = tag, %2 = reasons</extracomment>
        <translation>%1 lässt sich nicht klonen: %2</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="116"/>
        <source>Ready to clone: %1.</source>
        <extracomment>%1 = tag</extracomment>
        <translation>Bereit zum Klonen: %1.</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="128"/>
        <source>OK: clone written and compared, UID %1. A UFUID tag is not sealed by this; the Bambu Lab tab does that.</source>
        <translation>OK: Klon geschrieben und verglichen, UID %1. Ein UFUID-Tag wird dabei nicht versiegelt; das macht der Tab Bambu Lab.</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="130"/>
        <source>OK: clone written and compared, UID %1.</source>
        <translation>OK: Klon geschrieben und verglichen, UID %1.</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="133"/>
        <source>The clone does not read back as written. Place the tag again and repeat writing; only what differs is written.</source>
        <translation>Der Klon liest sich nicht so zurück wie geschrieben. Tag neu auflegen und das Schreiben wiederholen; geschrieben wird nur, was abweicht.</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="135"/>
        <source>The clone was written but could not be read back: %1</source>
        <translation>Der Klon wurde geschrieben, ließ sich aber nicht zurücklesen: %1</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="150"/>
        <source>Tag %1 already holds exactly this content; nothing written. Is the tag you cloned still on the reader?</source>
        <extracomment>%1 = UID</extracomment>
        <translation>Tag %1 hat schon genau diesen Inhalt; nichts geschrieben. Liegt noch das Quell-Tag auf dem Reader?</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="161"/>
        <source>Cancelled; nothing written.</source>
        <translation>Abgebrochen; nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="168"/>
        <source>Write the clone of %1 onto tag %2?</source>
        <extracomment>%1 = tag that was read, %2 = tag on the reader</extracomment>
        <translation>Den Klon von %1 auf Tag %2 schreiben?</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="172"/>
        <source>The tag is not empty (content: %1); it is overwritten.</source>
        <extracomment>%1 = content, e.g. OpenSpool</extracomment>
        <translation>Das Tag ist nicht leer (Inhalt: %1); es wird überschrieben.</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="176"/>
        <source>The UID is copied, too: the tag gets UID %1.</source>
        <translation>Die UID kommt mit: Das Tag bekommt die UID %1.</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="178"/>
        <source>Only the content is copied: the tag keeps its UID %1.</source>
        <translation>Nur der Inhalt wird kopiert: Das Tag behält seine UID %1.</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="181"/>
        <source>A FUID tag takes the UID only once and keeps it for good.</source>
        <translation>Ein FUID-Tag nimmt die UID nur einmal an und behält sie für immer.</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="183"/>
        <source>The AMS writes to block 0 of Gen 2 (CUID) tags and can make them unusable (Bambu Research Group RFID Tag Guide, issue #41).</source>
        <translation>Das AMS schreibt auf Block 0 von Gen-2-Tags (CUID) und kann sie unbrauchbar machen (Bambu Research Group RFID Tag Guide, Issue #41).</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="186"/>
        <source>The AMS derives the keys from the UID, so it cannot read this clone.</source>
        <translation>Das AMS leitet die Schlüssel aus der UID ab und kann diesen Klon deshalb nicht lesen.</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="190"/>
        <location filename="../src/core/tagcloneflow.cpp" line="199"/>
        <source>Clone tag</source>
        <translation>Tag klonen</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="192"/>
        <source>Write</source>
        <translation>Schreiben</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="200"/>
        <source>The reader did not accept the command.</source>
        <translation>Der Reader hat den Befehl nicht angenommen.</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="204"/>
        <source>Writing the clone onto tag %1 ...</source>
        <translation>Schreibe den Klon auf Tag %1 ...</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="219"/>
        <source>The tag changed after the check; nothing written.</source>
        <translation>Nach der Prüfung liegt ein anderer Tag auf dem Reader; nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="222"/>
        <source>Writing the clone stopped: %1 Place the tag again and repeat writing to continue.</source>
        <translation>Das Schreiben des Klons ist abgebrochen: %1 Zum Fortsetzen das Tag neu auflegen und noch einmal schreiben.</translation>
    </message>
    <message>
        <location filename="../src/core/tagcloneflow.cpp" line="228"/>
        <source>Compare the clone</source>
        <translation>Klon vergleichen</translation>
    </message>
</context>
<context>
    <name>TagResetFlow</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="84"/>
        <source>Reset not possible: %1</source>
        <translation>Zurücksetzen nicht möglich: %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="113"/>
        <source>Reset cancelled; the tag was not changed.</source>
        <translation>Zurücksetzen abgebrochen; das Tag wurde nicht verändert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="117"/>
        <source>Resetting tag %1 ...</source>
        <translation>Setze Tag %1 zurück …</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="131"/>
        <source>Reset of tag %1 stopped: %2 Place the tag again and repeat the reset to continue.</source>
        <translation>Zurücksetzen von Tag %1 abgebrochen: %2 Tag erneut auflegen und das Zurücksetzen wiederholen, um fortzufahren.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="141"/>
        <source>Tag %1 reset.</source>
        <translation>Tag %1 zurückgesetzt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="153"/>
        <source>Reset tag</source>
        <translation>Tag zurücksetzen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="155"/>
        <source>Reset tag %1?

%2

Stays:
%3</source>
        <extracomment>%1 = UID, %2 = what is written, %3 = what stays</extracomment>
        <translation>Tag %1 zurücksetzen?

%2

Bleibt:
%3</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="55"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="157"/>
        <source>Reset</source>
        <translation>Zurücksetzen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="77"/>
        <source>Tag %1 is on the reader instead of tag %2; nothing was reset.</source>
        <extracomment>%1 = UID on the reader, %2 = UID of the tag to reset</extracomment>
        <translation>Auf dem Reader liegt Tag %1 statt Tag %2; nichts zurückgesetzt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="159"/>
        <source>I know what I am doing and want to erase this tag.</source>
        <translation>Ich weiß, was ich tue, und will dieses Tag löschen.</translation>
    </message>
</context>
<context>
    <name>TagResetJob</name>
    <message>
        <location filename="../src/core/tagreset.cpp" line="78"/>
        <source>Another reset is still running.</source>
        <translation>Es läuft noch ein anderes Zurücksetzen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagResetFlow.cpp" line="16"/>
        <source>Nothing to reset.</source>
        <translation>Nichts zurückzusetzen.</translation>
    </message>
    <message>
        <location filename="../src/core/tagreset.cpp" line="87"/>
        <location filename="../src/core/tagreset.cpp" line="100"/>
        <source>Reset tag</source>
        <translation>Tag zurücksetzen</translation>
    </message>
</context>
<context>
    <name>Type5Write</name>
    <message>
        <location filename="../src/core/type5write.cpp" line="48"/>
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
        <translation>Der Tag hat das Schreiben von Block %1 abgelehnt (Fehler %2).</translation>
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
        <location filename="../src/ui/wifidialog.cpp" line="61"/>
        <source>The password goes to the reader over USB in clear text. The reader keeps it in its flash memory: anyone who has the board can read it.</source>
        <translation>Das Passwort geht im Klartext über USB zum Reader. Der Reader speichert es in seinem Flash: Wer das Board hat, kann es auslesen.</translation>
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
        <location filename="../src/ui/wifidialog.cpp" line="234"/>
        <source>Programs in the network need the password of this reader.</source>
        <translation>Programme im Netz brauchen das Passwort dieses Readers.</translation>
    </message>
    <message>
        <location filename="../src/ui/wifidialog.cpp" line="235"/>
        <source>Everyone in your network can use this reader and change its firmware. With a password, programs have to log in; the data itself is not encrypted.</source>
        <translation>Jeder im Netz kann diesen Reader benutzen und seine Firmware ändern. Mit Passwort müssen sich Programme anmelden; die Daten selbst sind nicht verschlüsselt.</translation>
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
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscGate.cpp" line="10"/>
        <source>%1: checking the tag before writing ... (place the tag on the reader)</source>
        <extracomment>%1 = mode, e.g. OpenSpool</extracomment>
        <translation>%1: Tag wird vor dem Schreiben geprüft ... (Tag auf den Reader legen)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscGate.cpp" line="54"/>
        <source>The tag changed after the check; nothing written.</source>
        <translation>Nach der Prüfung liegt ein anderer Tag auf dem Reader; nichts geschrieben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscGate.cpp" line="20"/>
        <source>%1: tag check failed, nothing written: %2</source>
        <extracomment>%1 = mode, %2 = reason</extracomment>
        <translation>%1: Prüfung des Tags fehlgeschlagen, nichts geschrieben: %2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscGate.cpp" line="33"/>
        <source>%1 cannot write this tag, nothing written: %2</source>
        <extracomment>%1 = mode, %2 = reasons</extracomment>
        <translation>%1 kann diesen Tag nicht beschreiben, nichts geschrieben: %2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscGate.cpp" line="39"/>
        <source>Tag %1 checked (%2, content %3).</source>
        <extracomment>%1 = UID, %2 = chip, %3 = content</extracomment>
        <translation>Tag %1 geprüft (%2, Inhalt %3).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscGate.cpp" line="59"/>
        <source>Keep the tag on the reader until writing is done; removing it while a sector is written can make that sector unusable for good.</source>
        <translation>Den Tag liegen lassen, bis das Schreiben fertig ist; wird er entfernt, während ein Sektor geschrieben wird, kann dieser Sektor dauerhaft unbrauchbar werden.</translation>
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
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="166"/>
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
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMagicClone.cpp" line="50"/>
        <source>Block %1: start writing</source>
        <extracomment>%1 = block number</extracomment>
        <translation>Block %1: Schreiben beginnen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMagicClone.cpp" line="53"/>
        <source>Block %1: send the data</source>
        <extracomment>%1 = block number</extracomment>
        <translation>Block %1: Daten senden</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMagicClone.cpp" line="62"/>
        <source>Seal the card, step 1 of 2</source>
        <translation>Karte versiegeln, Schritt 1 von 2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMagicClone.cpp" line="64"/>
        <source>Seal the card, step 2 of 2</source>
        <translation>Karte versiegeln, Schritt 2 von 2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMagicClone.cpp" line="92"/>
        <source>Block 0: write UID %1</source>
        <extracomment>%1 = UID</extracomment>
        <translation>Block 0: UID %1 schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMagicClone.cpp" line="100"/>
        <source>Blocks %1 to %2: write and read back</source>
        <extracomment>%1 = first block, %2 = last block</extracomment>
        <translation>Blöcke %1 bis %2: schreiben und zurücklesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMagicClone.cpp" line="115"/>
        <source>Block %1: write (Gen 4)</source>
        <extracomment>%1 = block number</extracomment>
        <translation>Block %1: schreiben (Gen 4)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMagicClone.cpp" line="139"/>
        <source>Check that the same tag is on the reader</source>
        <translation>Prüfen, ob derselbe Tag auf dem Reader liegt</translation>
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
        <translation>Die Daten passen nicht auf den MIFARE-Classic-Tag: %1 Bytes nötig, %2 vorhanden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="299"/>
        <source>read A|B, write A|B (transport)</source>
        <translation>Lesen A|B, Schreiben A|B (Transportzustand)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="301"/>
        <source>read A|B, write never, decrement A|B (value block)</source>
        <translation>Lesen A|B, Schreiben nie, Verringern A|B (Wertblock)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="303"/>
        <source>read A|B, write never</source>
        <translation>Lesen A|B, Schreiben nie</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="305"/>
        <source>read B, write B</source>
        <translation>Lesen B, Schreiben B</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="307"/>
        <source>read A|B, write B</source>
        <translation>Lesen A|B, Schreiben B</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="309"/>
        <source>read B, write never</source>
        <translation>Lesen B, Schreiben nie</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="311"/>
        <source>read A|B, write B, increment B, decrement A|B (value block)</source>
        <translation>Lesen A|B, Schreiben B, Erhöhen B, Verringern A|B (Wertblock)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="313"/>
        <source>read never, write never</source>
        <translation>Lesen nie, Schreiben nie</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="322"/>
        <source>key A write A; access bits read A, write never; key B read A, write A</source>
        <translation>Schlüssel A Schreiben A; Zugriffsbits Lesen A, Schreiben nie; Schlüssel B Lesen A, Schreiben A</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="324"/>
        <source>key A write A; access bits read A, write A; key B read A, write A (transport)</source>
        <translation>Schlüssel A Schreiben A; Zugriffsbits Lesen A, Schreiben A; Schlüssel B Lesen A, Schreiben A (Transportzustand)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="326"/>
        <source>keys never writable; access bits read A, write never; key B read A</source>
        <translation>Schlüssel nie beschreibbar; Zugriffsbits Lesen A, Schreiben nie; Schlüssel B Lesen A</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="328"/>
        <source>key A write B; access bits read A|B, write B; key B write B</source>
        <translation>Schlüssel A Schreiben B; Zugriffsbits Lesen A|B, Schreiben B; Schlüssel B Schreiben B</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="330"/>
        <source>key A write B; access bits read A|B, write never; key B write B</source>
        <translation>Schlüssel A Schreiben B; Zugriffsbits Lesen A|B, Schreiben nie; Schlüssel B Schreiben B</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="332"/>
        <source>keys never writable; access bits read A|B, write B</source>
        <translation>Schlüssel nie beschreibbar; Zugriffsbits Lesen A|B, Schreiben B</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="335"/>
        <source>keys and access bits never writable (locked for good)</source>
        <translation>Schlüssel und Zugriffsbits nie beschreibbar (dauerhaft gesperrt)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="369"/>
        <source>NDEF needs a MIFARE Classic 1K or 4K tag.</source>
        <translation>NDEF braucht einen MIFARE-Classic-1K- oder -4K-Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp" line="374"/>
        <source>Key B must have 6 bytes.</source>
        <translation>Schlüssel B muss 6 Bytes haben.</translation>
    </message>
</context>
<context>
    <name>ntag</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscNtag.cpp" line="84"/>
        <source>Unexpected answer from the reader (NTAG data).</source>
        <translation>Unerwartete Antwort vom Reader (NTAG-Daten).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscNtag.cpp" line="88"/>
        <source>The tag is locked (read-only) and cannot be written.</source>
        <translation>Der Tag ist gesperrt (nur lesbar) und lässt sich nicht beschreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscNtag.cpp" line="93"/>
        <source>Unsupported NDEF version in the capability container (%1).</source>
        <translation>Nicht unterstützte NDEF-Version im Capability Container (%1).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscNtag.cpp" line="101"/>
        <source>The tag is not NDEF formatted (capability container %1).</source>
        <translation>Der Tag ist nicht NDEF-formatiert (Capability Container %1).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscNtag.cpp" line="107"/>
        <source>The data does not fit on the %1: %2 bytes needed, %3 available.</source>
        <extracomment>%1 = tag type, %2 = needed bytes, %3 = available bytes</extracomment>
        <translation>Die Daten passen nicht auf den %1: %2 Bytes nötig, %3 vorhanden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscNtag.cpp" line="130"/>
        <source>none</source>
        <translation>keiner</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscNtag.cpp" line="132"/>
        <source>locked (read-only)</source>
        <translation>gesperrt (nur lesbar)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscNtag.cpp" line="135"/>
        <source>password for reading and writing (from page %1)</source>
        <translation>Passwort für Lesen und Schreiben (ab Seite %1)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscNtag.cpp" line="136"/>
        <source>password for writing (from page %1)</source>
        <translation>Passwort für Schreiben (ab Seite %1)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscNtag.cpp" line="138"/>
        <source>%1, UID %2, NDEF memory %3 bytes, protection: %4</source>
        <extracomment>%1 = type, %2 = UID, %3 = bytes, %4 = protection</extracomment>
        <translation>%1, UID %2, NDEF-Speicher %3 Bytes, Schutz: %4</translation>
    </message>
</context>
<context>
    <name>openspool</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="233"/>
        <source>Brand is missing.</source>
        <translation>Marke fehlt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="235"/>
        <source>Filament type is missing.</source>
        <translation>Filamenttyp fehlt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="238"/>
        <source>Color code must have 6 hex digits (RRGGBB, e.g. FF8800).</source>
        <translation>Der Farbcode braucht 6 Hex-Ziffern (RRGGBB, z. B. FF8800).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="240"/>
        <source>Nozzle temperatures must satisfy 0 &lt; min &lt;= max &lt;= %1 °C.</source>
        <translation>Für die Düsentemperaturen muss gelten: 0 &lt; min &lt;= max &lt;= %1 °C.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="242"/>
        <source>Weight must be a positive whole number (grams).</source>
        <translation>Das Gewicht muss eine positive ganze Zahl sein (Gramm).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="244"/>
        <source>Diameter must be a positive number (mm).</source>
        <translation>Der Durchmesser muss eine positive Zahl sein (mm).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="307"/>
        <source>No OpenSpool data (protocol field missing).</source>
        <translation>Keine OpenSpool-Daten (Feld „protocol“ fehlt).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="330"/>
        <source>The NDEF message on the tag is damaged.</source>
        <translation>Die NDEF-Nachricht auf dem Tag ist beschädigt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="338"/>
        <source>The JSON record on the tag is invalid.</source>
        <translation>Der JSON-Record auf dem Tag ist ungültig.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp" line="343"/>
        <source>The tag has no application/json record (not an OpenSpool tag).</source>
        <translation>Der Tag hat keinen application/json-Record (kein OpenSpool-Tag).</translation>
    </message>
</context>
<context>
    <name>opt</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="122"/>
        <source>%1: unknown value %2.</source>
        <extracomment>%1 = field, %2 = value</extracomment>
        <translation>%1: unbekannter Wert %2.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="131"/>
        <source>%1: %2 is outside %3 to %4.</source>
        <extracomment>%1 = field, %2 = value, %3 = lowest, %4 = highest</extracomment>
        <translation>%1: %2 liegt außerhalb von %3 bis %4.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="172"/>
        <source>%1 expects %2.</source>
        <extracomment>%1 = field, %2 = what it expects</extracomment>
        <translation>%1 erwartet %2.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="181"/>
        <source>a whole number</source>
        <translation>eine ganze Zahl</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="187"/>
        <source>a number</source>
        <translation>eine Zahl</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="193"/>
        <source>a text</source>
        <translation>einen Text</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="196"/>
        <source>%1: at most %2 bytes (UTF-8), not %3.</source>
        <extracomment>%1 = field, %2 = bytes allowed, %3 = bytes given</extracomment>
        <translation>%1: höchstens %2 Bytes (UTF-8), nicht %3.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="207"/>
        <source>a list</source>
        <translation>eine Liste</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="210"/>
        <source>%1: at most %2 items.</source>
        <extracomment>%1 = field, %2 = items allowed</extracomment>
        <translation>%1: höchstens %2 Einträge.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="229"/>
        <source>a color as #RRGGBB or #RRGGBBAA</source>
        <translation>eine Farbe als #RRGGBB oder #RRGGBBAA</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="236"/>
        <source>three numbers [L*, a*, b*]</source>
        <translation>drei Zahlen [L*, a*, b*]</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="239"/>
        <source>L* from 0 to 100, a* and b* from -150 to 150</source>
        <translation>L* von 0 bis 100, a* und b* von -150 bis 150</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="248"/>
        <source>a UUID</source>
        <translation>eine UUID</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="253"/>
        <source>true or false</source>
        <translation>true oder false</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="372"/>
        <source>The meta section is not valid CBOR.</source>
        <translation>Der meta-Abschnitt ist kein gültiges CBOR.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="389"/>
        <source>The meta section gives an aux size without an aux offset.</source>
        <translation>Der meta-Abschnitt nennt eine aux-Größe ohne aux-Offset.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="608"/>
        <source>unknown_fields.%1.%2</source>
        <extracomment>%1 = region, %2 = key in hex</extracomment>
        <translation>unknown_fields.%1.%2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="615"/>
        <source>%1: the key is not one CBOR item in hex.</source>
        <translation>%1: der Schlüssel ist kein einzelnes CBOR-Element in Hex.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="619"/>
        <source>%1: the value is not one CBOR item in hex.</source>
        <translation>%1: der Wert ist kein einzelnes CBOR-Element in Hex.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="628"/>
        <source>Unknown field %1.%2.</source>
        <extracomment>%1 = region, %2 = field</extracomment>
        <translation>Unbekanntes Feld %1.%2.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="426"/>
        <source>%1 (%2) is greater than %3 (%4).</source>
        <extracomment>%1, %3 = fields, %2, %4 = values</extracomment>
        <translation>%1 (%2) ist größer als %3 (%4).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="664"/>
        <source>%1 must be greater than 0.</source>
        <extracomment>%1 = field</extracomment>
        <translation>%1 muss größer als 0 sein.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="665"/>
        <source>%1 must not be negative.</source>
        <translation>%1 darf nicht negativ sein.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="713"/>
        <source>Tag %1 is set, but the tag %2 it implies is not.</source>
        <extracomment>%1, %2 = material tags</extracomment>
        <translation>Tag %1 ist gesetzt, der daraus folgende Tag %2 aber nicht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="742"/>
        <source>The tag has an 8-byte capability container; OmniSpool reads only the 4-byte one.</source>
        <translation>Der Tag hat einen 8-Byte-Capability-Container; OmniSpool liest nur den mit 4 Bytes.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="744"/>
        <source>The tag has no NDEF capability container.</source>
        <translation>Der Tag hat keinen NDEF-Capability-Container.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="752"/>
        <source>The tag holds no NDEF message.</source>
        <translation>Der Tag enthält keine NDEF-Nachricht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="772"/>
        <source>The NDEF message is damaged.</source>
        <translation>Die NDEF-Nachricht ist beschädigt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="781"/>
        <source>The OpenPrintTag record is split into chunks.</source>
        <translation>Der OpenPrintTag-Record ist in Teile gestückelt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="794"/>
        <source>The tag holds no OpenPrintTag record.</source>
        <translation>Der Tag enthält keinen OpenPrintTag-Record.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="826"/>
        <source>Invalid tag size %1.</source>
        <translation>Ungültige Tag-Größe %1.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="841"/>
        <source>The tag is too small for OpenPrintTag.</source>
        <translation>Der Tag ist zu klein für OpenPrintTag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="851"/>
        <source>Unable to fill the NDEF message for tag size %1.</source>
        <translation>Die NDEF-Nachricht lässt sich für die Tag-Größe %1 nicht füllen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="881"/>
        <source>NDEF message size %1, expected %2.</source>
        <translation>NDEF-Nachricht hat %1 Bytes, erwartet %2.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="943"/>
        <source>The tag has no %1 region.</source>
        <translation>Der Tag hat keinen %1-Bereich.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="948"/>
        <source>The %1 data needs %2 bytes; a section may have at most 512 (specification 3.1).</source>
        <extracomment>%1 = region, %2 = bytes needed</extracomment>
        <translation>Die %1-Daten brauchen %2 Bytes; ein Abschnitt darf höchstens 512 haben (Spezifikation 3.1).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp" line="955"/>
        <source>The %1 data needs %2 bytes; its region on the tag has %3.</source>
        <extracomment>%1 = region, %2 = bytes needed, %3 = bytes of the region</extracomment>
        <translation>Die %1-Daten brauchen %2 Bytes; ihr Bereich auf dem Tag hat %3.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="158"/>
        <source>No tag identified.</source>
        <translation>Kein Tag erkannt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="162"/>
        <source>OpenPrintTag needs an NFC-V tag (ISO 15693).</source>
        <translation>OpenPrintTag braucht einen NFC-V-Tag (ISO 15693).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="167"/>
        <source>The memory of the tag could not be read.</source>
        <translation>Der Speicher des Tags konnte nicht gelesen werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="203"/>
        <source>The field material_class is required.</source>
        <translation>Das Feld material_class ist Pflicht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="210"/>
        <source>Recommended fields missing: %1.</source>
        <extracomment>%1 = field names</extracomment>
        <translation>Empfohlene Felder fehlen: %1.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="238"/>
        <source>The tag is too small for OpenPrintTag (%1 bytes of user memory).</source>
        <extracomment>%1 = bytes</extracomment>
        <translation>Der Tag ist zu klein für OpenPrintTag (%1 Bytes Nutzerspeicher).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="270"/>
        <source>Blocks that cannot be written: %1. %2</source>
        <extracomment>%1 = block list, %2 = first reason</extracomment>
        <translation>Nicht beschreibbare Blöcke: %1. %2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="295"/>
        <source>Protection is implemented for ICODE SLIX2 tags only.</source>
        <translation>Schutz ist nur für ICODE-SLIX2-Tags umgesetzt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="297"/>
        <source>Protection needs an aux region that starts at a block border.</source>
        <translation>Schutz braucht einen aux-Bereich, der an einer Blockgrenze beginnt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="298"/>
        <source>Protection needs the aux region behind the main region.</source>
        <translation>Schutz braucht den aux-Bereich hinter dem main-Bereich.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="299"/>
        <source>The page protection of this tag is locked for good.</source>
        <translation>Der Seitenschutz dieses Tags ist dauerhaft festgelegt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscOpenPrintTagPlan.cpp" line="346"/>
        <source>The page protection does not end where the aux region starts.</source>
        <translation>Der Seitenschutz endet nicht dort, wo der aux-Bereich beginnt.</translation>
    </message>
</context>
<context>
    <name>taganalysis</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagAnalysis.cpp" line="54"/>
        <source>NDEF message, %1 bytes</source>
        <translation>NDEF-Nachricht, %1 Bytes</translation>
    </message>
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
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagAnalysis.cpp" line="206"/>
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
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagAnalysis.cpp" line="208"/>
        <source>empty</source>
        <translation>leer</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagAnalysis.cpp" line="212"/>
        <source>NDEF, not OpenSpool</source>
        <translation>NDEF, nicht OpenSpool</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagAnalysis.cpp" line="216"/>
        <source>partly in the transport state</source>
        <translation>teilweise im Transportzustand</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="195"/>
        <source>No tag identified.</source>
        <translation>Kein Tag erkannt.</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="195"/>
        <location filename="../src/core/taganalysis.cpp" line="196"/>
        <source>Chip:</source>
        <translation>Chip:</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="201"/>
        <source>Magic:</source>
        <translation>Magic:</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="205"/>
        <source>Content:</source>
        <translation>Inhalt:</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="210"/>
        <source>Sectors:</source>
        <translation>Sektoren:</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="210"/>
        <source>%1 of %2 open with known keys</source>
        <translation>%1 von %2 mit bekannten Schlüsseln geöffnet</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="213"/>
        <location filename="../src/core/taganalysis.cpp" line="269"/>
        <source>Block 0:</source>
        <extracomment>%1 = SAK, %2 = ATQA, both hex</extracomment>
        <translation>Block 0:</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="215"/>
        <source>writable (magic card)</source>
        <translation>beschreibbar (Magic-Karte)</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="217"/>
        <source>not writable (original chip, sealed or write-once card)</source>
        <translation>nicht beschreibbar (Original-Chip, versiegelte oder einmal beschreibbare Karte)</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="222"/>
        <location filename="../src/core/taganalysis.cpp" line="223"/>
        <location filename="../src/core/taganalysis.cpp" line="236"/>
        <location filename="../src/core/taganalysis.cpp" line="244"/>
        <location filename="../src/core/taganalysis.cpp" line="274"/>
        <source>Memory:</source>
        <translation>Speicher:</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="225"/>
        <location filename="../src/core/taganalysis.cpp" line="264"/>
        <source>Password:</source>
        <translation>Passwort:</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="226"/>
        <source>set, not known to OmniSpool</source>
        <translation>gesetzt, OmniSpool nicht bekannt</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="228"/>
        <source>set, the factory password fits</source>
        <translation>gesetzt, das Auslieferungspasswort passt</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="229"/>
        <source>set, the stored password fits</source>
        <translation>gesetzt, das gespeicherte Passwort passt</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="232"/>
        <source>CC:</source>
        <translation>CC:</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="232"/>
        <source>%1, delivered as %2</source>
        <translation>%1, ausgeliefert als %2</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="236"/>
        <source>The memory could not be read.</source>
        <translation>Der Speicher konnte nicht gelesen werden.</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="237"/>
        <source>%1 blocks of %2 bytes</source>
        <translation>%1 Blöcke mit je %2 Bytes</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="240"/>
        <source>Locked: %1</source>
        <extracomment>%1 = block list</extracomment>
        <translation>Gesperrt: %1</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="243"/>
        <source>Not readable: %1</source>
        <extracomment>%1 = block list</extracomment>
        <translation>Nicht lesbar: %1</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="253"/>
        <source>blocks %1: read and write need a password</source>
        <extracomment>%1 = block range</extracomment>
        <translation>Blöcke %1: Lesen und Schreiben brauchen ein Passwort</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="254"/>
        <source>blocks %1: writing needs a password</source>
        <translation>Blöcke %1: Schreiben braucht ein Passwort</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="261"/>
        <source>none</source>
        <translation>keines</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="263"/>
        <source>locked for good</source>
        <translation>dauerhaft festgelegt</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="270"/>
        <source>SAK %1 and ATQA %2 make this MIFARE Classic magic tag claim another type, so readers no longer treat it as MIFARE Classic.</source>
        <translation>SAK %1 und ATQA %2 lassen diesen MIFARE-Classic-Magic-Tag einen anderen Typ melden; Reader behandeln ihn deshalb nicht mehr als MIFARE Classic.</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="293"/>
        <source>Tag %1</source>
        <translation>Tag %1</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="222"/>
        <source>NTAG memory could not be read.</source>
        <translation>Der NTAG-Speicher konnte nicht gelesen werden.</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="218"/>
        <source>not checked (needs a reader chip that can test it and a known key A of sector 0)</source>
        <translation>nicht geprüft (braucht einen Reader-Chip, der das prüfen kann, und einen bekannten Schlüssel A von Sektor 0)</translation>
    </message>
    <message>
        <location filename="../src/core/taganalysis.cpp" line="274"/>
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
        <source>The NTAG memory could not be read, not even with the stored passwords.</source>
        <translation>Der NTAG-Speicher ließ sich nicht lesen, auch nicht mit den gespeicherten Passwörtern.</translation>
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
        <translation>Der Tag ist dauerhaft gesperrt.</translation>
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
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="131"/>
        <source>%1 compatible (vendor %2)</source>
        <extracomment>%1 = NTAG model, %2 = vendor byte of GET_VERSION</extracomment>
        <translation>%1-kompatibel (Hersteller %2)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="123"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="134"/>
        <source>%1 clone (NXP signature invalid)</source>
        <extracomment>%1 = NTAG model or ICODE SLIX2</extracomment>
        <translation>%1 (Klon, NXP-Signatur ungültig)</translation>
    </message>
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
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="153"/>
        <source>MIFARE Ultralight, Ultralight C or NTAG203 (no GET_VERSION)</source>
        <translation>MIFARE Ultralight, Ultralight C oder NTAG203 (kein GET_VERSION)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="154"/>
        <source>Unknown tag (SAK %1)</source>
        <translation>Unbekannter Tag (SAK %1)</translation>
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
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="230"/>
        <source>Not an NXP original: the tag has no valid NXP signature and may behave differently from the data sheet.</source>
        <translation>Kein NXP-Original: Der Tag hat keine gültige NXP-Signatur und kann sich anders verhalten als im Datenblatt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="232"/>
        <source>Not an NXP original: the tag has no valid NXP signature and may behave differently from the data sheet. Clones we tested apply a new password only after a restart; the reader firmware restarts them and checks the protection since firmware 36.</source>
        <translation>Kein NXP-Original: Der Tag hat keine gültige NXP-Signatur und kann sich anders verhalten als im Datenblatt. Von uns getestete Klone übernehmen ein neues Passwort erst nach einem Neustart; die Reader-Firmware startet sie seit Firmware 36 neu und prüft den Schutz.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="243"/>
        <source>Magic card features not checked (the reader cannot probe).</source>
        <translation>Magic-Eigenschaften nicht geprüft (der Reader kann nicht prüfen).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="245"/>
        <source>No magic card features found.</source>
        <translation>Keine Magic-Eigenschaften gefunden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="249"/>
        <source>Gen 1a: UID changeable through the backdoor commands 40/43.</source>
        <translation>Gen 1a: UID über die Hintertür-Befehle 40/43 änderbar.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="251"/>
        <source>Gen 1b: backdoor command 40 without 43.</source>
        <translation>Gen 1b: Hintertür-Befehl 40 ohne 43.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="253"/>
        <source>USCUID/UFUID: configuration readable through the backdoor (sealable).</source>
        <translation>USCUID/UFUID: Konfiguration über die Hintertür lesbar (versiegelbar).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="255"/>
        <source>GDM: magic authentication (command 80).</source>
        <translation>GDM: Magic-Authentifizierung (Befehl 80).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="257"/>
        <source>Gen 2 (CUID): block 0 writable with normal write commands.</source>
        <translation>Gen 2 (CUID): Block 0 mit normalen Schreibbefehlen beschreibbar.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="259"/>
        <source>FUID: UID can be written once and is not written yet (AA55C396).</source>
        <translation>FUID: UID einmal beschreibbar und noch nicht beschrieben (AA55C396).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="261"/>
        <source>Gen 3: block 0 readable without authentication (APDU commands).</source>
        <translation>Gen 3: Block 0 ohne Authentifizierung lesbar (APDU-Befehle).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="263"/>
        <source>Gen 4 GTU (Ultimate): CF commands with the default password.</source>
        <translation>Gen 4 GTU (Ultimate): CF-Befehle mit dem Standardpasswort.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="265"/>
        <source>Magic NTAG21x: hidden configuration pages (F0h).</source>
        <translation>Magic-NTAG21x: versteckte Konfigurationsseiten (F0h).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="267"/>
        <source>%1 (unknown feature).</source>
        <translation>%1 (unbekannte Eigenschaft).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="282"/>
        <source>Bambu Lab: read original</source>
        <translation>Bambu Lab: Original lesen</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="284"/>
        <source>Bambu Lab: clone target</source>
        <translation>Bambu Lab: Klon-Ziel</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="297"/>
        <source>A Bambu Lab clone needs a MIFARE Classic 1K card.</source>
        <translation>Ein Bambu-Lab-Klon braucht eine MIFARE-Classic-1K-Karte.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="299"/>
        <source>A Bambu Lab clone needs a card with a 4-byte UID.</source>
        <translation>Ein Bambu-Lab-Klon braucht eine Karte mit 4-Byte-UID.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="311"/>
        <source>Gen 1 cards answer the backdoor command 0x40, and the AMS rejects such cards (Bambu Research Group RFID Tag Guide).</source>
        <translation>Gen-1-Karten antworten auf den Hintertür-Befehl 0x40, und das AMS lehnt solche Karten ab (Bambu Research Group RFID Tag Guide).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="315"/>
        <source>Writing Gen 3 cards (APDU commands) is not implemented.</source>
        <translation>Schreiben von Gen-3-Karten (APDU-Befehle) ist nicht umgesetzt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="317"/>
        <source>Writing GDM cards through the magic authentication is not implemented.</source>
        <translation>Schreiben von GDM-Karten über die Magic-Authentifizierung ist nicht umgesetzt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="318"/>
        <source>No writable magic card found: the UID of this card cannot be changed. (Gen 2 cards are only detected while sector 0 has the transport key FFFFFFFFFFFF.)</source>
        <translation>Keine beschreibbare Magic-Karte gefunden: Die UID dieser Karte lässt sich nicht ändern. (Gen-2-Karten werden nur erkannt, solange Sektor 0 den Transportschlüssel FFFFFFFFFFFF hat.)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="328"/>
        <source>links the UID only, nothing is written onto the tag</source>
        <translation>verknüpft nur die UID, auf den Tag wird nichts geschrieben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="334"/>
        <source>NDEF on NTAG213, only if the data fits (144 bytes)</source>
        <translation>NDEF auf NTAG213, nur wenn die Daten passen (144 Bytes)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="335"/>
        <source>NDEF on %1</source>
        <translation>NDEF auf %1</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="337"/>
        <source>; magic NTAG: whether it behaves like a genuine NTAG is not tested</source>
        <translation>; Magic-NTAG: ob er sich wie ein echter NTAG verhält, ist nicht getestet</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="340"/>
        <source>; not an NXP original, may behave differently</source>
        <translation>; kein NXP-Original, verhält sich womöglich anders</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="345"/>
        <source>NDEF on MIFARE Classic (NXP AN1304); of the known readers only OpenSpool&apos;s ESPHome firmware reads it</source>
        <translation>NDEF auf MIFARE Classic (NXP AN1304); von den bekannten Readern liest das nur die ESPHome-Firmware von OpenSpool</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="348"/>
        <source>; with a 7-byte UID only if built with ESPHome 2026.10.0 or newer</source>
        <translation>; mit 7-Byte-UID nur, wenn mit ESPHome 2026.10.0 oder neuer gebaut</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="352"/>
        <source>OmniSpool writes NDEF only on MIFARE Classic 1K and 4K</source>
        <translation>OmniSpool schreibt NDEF nur auf MIFARE Classic 1K und 4K</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="354"/>
        <source>needs an NTAG21x or a MIFARE Classic 1K/4K tag</source>
        <translation>braucht einen NTAG21x- oder MIFARE-Classic-1K/4K-Tag</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="356"/>
        <source>other NFC Forum Type 2 tags are planned (ROADMAP)</source>
        <translation>andere NFC-Forum-Type-2-Tags sind geplant (ROADMAP)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="358"/>
        <source>unknown chip</source>
        <translation>unbekannter Chip</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="364"/>
        <source>needs an ISO 15693 (NFC-V) tag such as ICODE SLIX2</source>
        <translation>braucht einen ISO-15693-Tag (NFC-V) wie ICODE SLIX2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="367"/>
        <source>NDEF on ICODE SLIX2, with password protection or lock if wanted</source>
        <translation>NDEF auf ICODE SLIX2, auf Wunsch mit Passwortschutz oder Sperre</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="369"/>
        <source>NDEF on NFC-V; protection only on ICODE SLIX2</source>
        <translation>NDEF auf NFC-V; Schutz nur auf ICODE SLIX2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="373"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="455"/>
        <source>only genuine Bambu Lab tags (keys derived from the UID)</source>
        <translation>nur echte Bambu-Lab-Tags (Schlüssel aus der UID abgeleitet)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="375"/>
        <location filename="../firmware/libraries/OmniSpoolDevice/src/session/OsdMode.cpp" line="445"/>
        <source>Bambu Lab tags are MIFARE Classic 1K</source>
        <translation>Bambu-Lab-Tags sind MIFARE Classic 1K</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="384"/>
        <source>not checked; writing fails safely if the UID cannot be changed</source>
        <translation>nicht geprüft; das Schreiben scheitert gefahrlos, wenn sich die UID nicht ändern lässt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="388"/>
        <source>Gen 2 (CUID): the AMS may overwrite block 0 and make the card unusable (RFID Tag Guide issue #41)</source>
        <translation>Gen 2 (CUID): Das AMS kann Block 0 überschreiben und die Karte unbrauchbar machen (RFID Tag Guide, Issue #41)</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="392"/>
        <source>FUID: the UID can be written only once</source>
        <translation>FUID: Die UID lässt sich nur einmal schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="396"/>
        <source>UFUID/USCUID: written through the backdoor, then sealed for good</source>
        <translation>UFUID/USCUID: über die Hintertür geschrieben, dann dauerhaft versiegelt</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagIdentity.cpp" line="400"/>
        <source>Gen 4 GTU: written through the backdoor with the default password</source>
        <translation>Gen 4 GTU: über die Hintertür mit dem Standardpasswort geschrieben</translation>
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
        <location filename="../src/core/tagreport.cpp" line="168"/>
        <source>Modes:</source>
        <translation>Betriebsarten:</translation>
    </message>
    <message>
        <location filename="../src/core/tagreport.cpp" line="171"/>
        <source>  %1: %2 (%3)</source>
        <extracomment>%1 = mode, %2 = possible or not, %3 = note</extracomment>
        <translation>  %1: %2 (%3)</translation>
    </message>
    <message>
        <location filename="../src/core/tagreport.cpp" line="173"/>
        <source>possible</source>
        <translation>möglich</translation>
    </message>
    <message>
        <location filename="../src/core/tagreport.cpp" line="173"/>
        <source>not possible</source>
        <translation>nicht möglich</translation>
    </message>
    <message>
        <location filename="../src/core/tagreport.cpp" line="237"/>
        <source>Scan of tag UID %1, type %2:</source>
        <translation>Scan von Tag UID %1, Typ %2:</translation>
    </message>
    <message>
        <location filename="../src/core/tagreport.cpp" line="243"/>
        <source>  Sector %1: key %2 (%3), read: %4, write: %5</source>
        <translation>  Sektor %1: Schlüssel %2 (%3), Lesen: %4, Schreiben: %5</translation>
    </message>
    <message>
        <location filename="../src/core/tagreport.cpp" line="247"/>
        <location filename="../src/core/tagreport.cpp" line="248"/>
        <source>yes</source>
        <translation>ja</translation>
    </message>
    <message>
        <location filename="../src/core/tagreport.cpp" line="247"/>
        <location filename="../src/core/tagreport.cpp" line="248"/>
        <source>NO</source>
        <translation>NEIN</translation>
    </message>
    <message>
        <location filename="../src/core/tagreport.cpp" line="250"/>
        <source>%1 of %2 sectors writable.</source>
        <translation>%1 von %2 Sektoren beschreibbar.</translation>
    </message>
    <message>
        <location filename="../src/core/tagreport.cpp" line="285"/>
        <source>  Capability container: %1</source>
        <translation>  Capability Container: %1</translation>
    </message>
    <message>
        <location filename="../src/core/tagreport.cpp" line="286"/>
        <source>  Lock bytes (static, dynamic): %1</source>
        <translation>  Sperrbytes (statisch, dynamisch): %1</translation>
    </message>
    <message>
        <location filename="../src/core/tagreport.cpp" line="288"/>
        <source>  AUTH0 %1, ACCESS %2 (PROT %3, CFGLCK %4, AUTHLIM %5)</source>
        <extracomment>ACCESS byte bits of the NTAG configuration (datasheet table 10)</extracomment>
        <translation>  AUTH0 %1, ACCESS %2 (PROT %3, CFGLCK %4, AUTHLIM %5)</translation>
    </message>
    <message>
        <location filename="../src/core/tagreport.cpp" line="325"/>
        <source>  The memory could not be read.</source>
        <translation>  Der Speicher konnte nicht gelesen werden.</translation>
    </message>
    <message>
        <location filename="../src/core/tagreport.cpp" line="331"/>
        <source>not readable</source>
        <translation>nicht lesbar</translation>
    </message>
    <message>
        <location filename="../src/core/tagreport.cpp" line="334"/>
        <source>(locked)</source>
        <translation>(gesperrt)</translation>
    </message>
    <message>
        <location filename="../src/core/tagreport.cpp" line="336"/>
        <source>(counter)</source>
        <translation>(Zähler)</translation>
    </message>
    <message>
        <location filename="../src/core/tagreport.cpp" line="484"/>
        <source>Bambu keys (key A) for UID %1:</source>
        <translation>Bambu-Schlüssel (Schlüssel A) für UID %1:</translation>
    </message>
    <message>
        <location filename="../src/core/tagreport.cpp" line="486"/>
        <source>  Sector %1: %2</source>
        <translation>  Sektor %1: %2</translation>
    </message>
</context>
<context>
    <name>tagreset</name>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="43"/>
        <source>Gen 4 GTU: blocks 1 to %1 through the CF commands (password 00000000): keys FFFFFFFFFFFF, access bits FF0780, data 00. No key needed.</source>
        <translation>Gen 4 GTU: Blöcke 1 bis %1 über die CF-Befehle (Passwort 00000000): Schlüssel FFFFFFFFFFFF, Zugriffsbits FF0780, Daten 00. Kein Schlüssel nötig.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="49"/>
        <source>Gen 1a/UFUID: blocks 1 to %1 through the backdoor commands 40/43: keys FFFFFFFFFFFF, access bits FF0780, data 00. No key needed.</source>
        <translation>Gen 1a/UFUID: Blöcke 1 bis %1 über die Hintertür-Befehle 40/43: Schlüssel FFFFFFFFFFFF, Zugriffsbits FF0780, Daten 00. Kein Schlüssel nötig.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="53"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="139"/>
        <source>Block 0 with the UID and the manufacturer data stays.</source>
        <translation>Block 0 mit der UID und den Herstellerdaten bleibt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="62"/>
        <source>Block 0 has a wrong BCC; OmniSpool does not repair that.</source>
        <translation>Block 0 hat eine falsche BCC; das repariert OmniSpool nicht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="83"/>
        <source>Write SAK and ATQA of block 0</source>
        <translation>SAK und ATQA in Block 0 schreiben</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="84"/>
        <source>Block 0 gets SAK 08 and ATQA 0004 (MIFARE Classic 1K) back. Then run the reset again for the sectors.</source>
        <translation>Block 0 bekommt SAK 08 und ATQA 0004 (MIFARE Classic 1K) zurück. Danach das Zurücksetzen für die Sektoren noch einmal starten.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="86"/>
        <source>UID, BCC and the manufacturer bytes of block 0 stay.</source>
        <translation>UID, BCC und die Herstellerbytes von Block 0 bleiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="97"/>
        <source>no known key fits.</source>
        <translation>Kein bekannter Schlüssel passt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="102"/>
        <source>the access bits could not be read.</source>
        <translation>Die Zugriffsbits ließen sich nicht lesen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="119"/>
        <source>the access bits can never be changed again (%1).</source>
        <extracomment>%1 = plain text of the access bits</extracomment>
        <translation>Die Zugriffsbits lassen sich nie mehr ändern (%1).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="124"/>
        <source>key B is needed and not known (a tag never returns it).</source>
        <translation>Schlüssel B wird gebraucht und ist nicht bekannt (ein Tag gibt ihn nie heraus).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="137"/>
        <source>All %1 sectors: keys FFFFFFFFFFFF, access bits FF0780, data blocks 00.</source>
        <translation>Alle %1 Sektoren: Schlüssel FFFFFFFFFFFF, Zugriffsbits FF0780, Datenblöcke 00.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="142"/>
        <source>Block 0 is not writable (or not checked): this may be an original Bambu Lab tag or a sealed clone. OmniSpool cannot turn it back into a Bambu tag.</source>
        <translation>Block 0 ist nicht beschreibbar (oder nicht geprüft): Das kann ein Original-Tag von Bambu Lab oder ein versiegelter Klon sein. OmniSpool kann es nicht wieder zu einem Bambu-Tag machen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="153"/>
        <source>The NTAG memory could not be read.</source>
        <translation>Der NTAG-Speicher konnte nicht gelesen werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="158"/>
        <source>Lock bits %1 are set; locked pages can never be written again.</source>
        <translation>Sperrbits %1 sind gesetzt; gesperrte Seiten lassen sich nie mehr beschreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="161"/>
        <source>The capability container marks the tag read-only for good.</source>
        <translation>Der Capability Container kennzeichnet das Tag als dauerhaft nur lesbar.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="89"/>
        <source>A password protects the tag, and OmniSpool does not know it.</source>
        <translation>Ein Passwort schützt das Tag, und OmniSpool kennt es nicht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="166"/>
        <source>The configuration is locked for good (CFGLCK), so the password cannot be removed.</source>
        <translation>Die Konfiguration ist dauerhaft gesperrt (CFGLCK), daher lässt sich das Passwort nicht entfernen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="170"/>
        <source>Unknown NTAG type %1.</source>
        <translation>Unbekannter NTAG-Typ %1.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="185"/>
        <source>User memory from page 4: delivery content (empty NDEF message), the rest 00.</source>
        <translation>Nutzerspeicher ab Seite 4: Auslieferungsinhalt (leere NDEF-Nachricht), der Rest 00.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="188"/>
        <source>The configuration is locked for good (CFGLCK) and stays.</source>
        <translation>Die Konfiguration ist dauerhaft gesperrt (CFGLCK) und bleibt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="198"/>
        <source>Password FFFFFFFF, PACK 0000, AUTH0 FF (no password), as delivered.</source>
        <translation>Passwort FFFFFFFF, PACK 0000, AUTH0 FF (kein Passwort), wie ausgeliefert.</translation>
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
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="232"/>
        <source>The reader cannot check for magic cards; OmniSpool repairs block 0 only after that check.</source>
        <translation>Der Reader kann Magic-Karten nicht prüfen; OmniSpool repariert Block 0 nur nach dieser Prüfung.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="228"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="237"/>
        <source>Resetting is implemented for MIFARE Classic and NTAG213/215/216.</source>
        <translation>Zurücksetzen ist für MIFARE Classic und NTAG213/215/216 umgesetzt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="66"/>
        <source>Block 0 accepts no writes with the known keys, or the tag did not answer the check; OmniSpool does not repair it.</source>
        <translation>Block 0 nimmt mit den bekannten Schlüsseln nichts an, oder das Tag hat auf die Prüfung nicht geantwortet; OmniSpool repariert ihn nicht.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagReset.cpp" line="240"/>
        <source>No tag identified.</source>
        <translation>Kein Tag erkannt.</translation>
    </message>
    <message>
        <location filename="../src/core/tagreset.cpp" line="43"/>
        <source>Analysis: no tag identified.</source>
        <translation>Analyse: kein Tag erkannt.</translation>
    </message>
    <message>
        <location filename="../src/core/tagreset.cpp" line="48"/>
        <source>Analysis: tag %1 (%2), content %3.</source>
        <extracomment>%1 = UID, %2 = chip, %3 = content</extracomment>
        <translation>Analyse: Tag %1 (%2), Inhalt %3.</translation>
    </message>
    <message>
        <location filename="../src/core/tagreset.cpp" line="51"/>
        <source>Reset possible.</source>
        <translation>Zurücksetzen möglich.</translation>
    </message>
    <message>
        <location filename="../src/core/tagreset.cpp" line="52"/>
        <source>Reset not possible: %1</source>
        <translation>Zurücksetzen nicht möglich: %1</translation>
    </message>
    <message>
        <location filename="../src/core/tagreset.cpp" line="58"/>
        <location filename="../src/core/tagreset.cpp" line="59"/>
        <source>Reset:</source>
        <translation>Zurücksetzen:</translation>
    </message>
    <message>
        <location filename="../src/core/tagreset.cpp" line="58"/>
        <source>not possible</source>
        <translation>nicht möglich</translation>
    </message>
    <message>
        <location filename="../src/core/tagreset.cpp" line="59"/>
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
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagAnalysis.cpp" line="243"/>
        <source>Sector %1: %2</source>
        <extracomment>%1 = sector list, %2 = reason</extracomment>
        <translation>Sektor %1: %2</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscTagAnalysis.cpp" line="243"/>
        <source>Sectors %1: %2</source>
        <translation>Sektoren %1: %2</translation>
    </message>
    <message>
        <location filename="../src/core/writecheck.cpp" line="27"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="23"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="194"/>
        <source>No tag identified.</source>
        <translation>Kein Tag erkannt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="24"/>
        <source>OpenSpool needs an NTAG21x or a MIFARE Classic 1K/4K tag.</source>
        <translation>OpenSpool braucht einen NTAG21x oder einen MIFARE Classic 1K/4K.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="31"/>
        <source>OmniSpool writes NDEF only on MIFARE Classic 1K and 4K.</source>
        <translation>OmniSpool schreibt NDEF nur auf MIFARE Classic 1K und 4K.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="33"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="126"/>
        <source>The tag holds Bambu Lab data.</source>
        <translation>Der Tag enthält Bambu-Lab-Daten.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="38"/>
        <source>no known key fits.</source>
        <translation>Kein bekannter Schlüssel passt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="40"/>
        <source>neither blank nor NDEF formatted.</source>
        <translation>Weder leer noch NDEF-formatiert.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="42"/>
        <source>locked for good (access bits %1).</source>
        <translation>Dauerhaft gesperrt (Zugriffsbits %1).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="60"/>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="116"/>
        <source>The NTAG memory could not be read, not even with the stored passwords.</source>
        <translation>Der NTAG-Speicher ließ sich nicht lesen, auch nicht mit den gespeicherten Passwörtern.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="68"/>
        <source>The configuration is locked for good (CFGLCK); the protection of this tag cannot be changed.</source>
        <translation>Die Konfiguration ist dauerhaft gesperrt (CFGLCK); der Schutz dieses Tags lässt sich nicht ändern.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="84"/>
        <source>The tag has no password protection.</source>
        <translation>Der Tag hat keinen Passwortschutz.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="120"/>
        <source>The configuration is locked for good (CFGLCK).</source>
        <translation>Die Konfiguration ist dauerhaft gesperrt (CFGLCK).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="137"/>
        <source>The tag is locked for good.</source>
        <translation>Der Tag ist dauerhaft gesperrt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="177"/>
        <source>Sector %1 is not in the blank state (blank: keys FFFFFFFFFFFF, access bits FF0780); a full clone needs a blank card.</source>
        <extracomment>%1 = sector list</extracomment>
        <translation>Sektor %1 ist nicht im Leerzustand (leer: Schlüssel FFFFFFFFFFFF, Zugriffsbits FF0780); ein vollständiger Klon braucht eine leere Karte.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="180"/>
        <source>Sectors %1 are not in the blank state (blank: keys FFFFFFFFFFFF, access bits FF0780); a full clone needs a blank card.</source>
        <translation>Sektoren %1 sind nicht im Leerzustand (leer: Schlüssel FFFFFFFFFFFF, Zugriffsbits FF0780); ein vollständiger Klon braucht eine leere Karte.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="231"/>
        <source>The tag does not tell whether a password protects it.</source>
        <translation>Der Tag verrät nicht, ob ihn ein Passwort schützt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="242"/>
        <source>Block %1 is protected by a password.</source>
        <translation>Block %1 ist durch ein Passwort geschützt.</translation>
    </message>
    <message>
        <location filename="../src/core/writecheck.cpp" line="29"/>
        <source>The sector scan needs a MIFARE Classic tag.</source>
        <translation>Der Sektor-Scan braucht einen MIFARE-Classic-Tag.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="196"/>
        <source>This needs an NFC-V tag (ISO 15693).</source>
        <translation>Das braucht einen NFC-V-Tag (ISO 15693).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="199"/>
        <source>The memory of the tag could not be read.</source>
        <translation>Der Speicher des Tags konnte nicht gelesen werden.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="202"/>
        <source>The tag has no block %1 (last block: %2).</source>
        <extracomment>%1 = block, %2 = last block of the tag</extracomment>
        <translation>Der Tag hat keinen Block %1 (letzter Block: %2).</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="207"/>
        <source>Only blocks 0 to 255 can be written.</source>
        <translation>Nur die Blöcke 0 bis 255 lassen sich schreiben.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="210"/>
        <source>A block of this tag has %2 bytes, not %1.</source>
        <extracomment>%1 = bytes given, %2 = bytes of a block</extracomment>
        <translation>Ein Block dieses Tags hat %2 Bytes, nicht %1.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="214"/>
        <source>Block 79 of an ICODE SLIX2 holds a counter, not data.</source>
        <translation>Block 79 eines ICODE SLIX2 enthält einen Zähler, keine Daten.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="217"/>
        <source>Block %1 is locked.</source>
        <translation>Block %1 ist gesperrt.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="219"/>
        <source>Block %1 is not readable (password protection); the result could not be checked.</source>
        <translation>Block %1 ist nicht lesbar (Passwortschutz); das Ergebnis ließe sich nicht prüfen.</translation>
    </message>
    <message>
        <location filename="../firmware/libraries/OmniSpoolCore/src/OscWriteCheck.cpp" line="223"/>
        <source>The tag does not tell whether block %1 is locked.</source>
        <translation>Der Tag verrät nicht, ob Block %1 gesperrt ist.</translation>
    </message>
</context>
</TS>
