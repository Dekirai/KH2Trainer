# Element-Scan für das manuell anvisierte Ziel

Unter **Combat Practice → Element scan** stehen die derzeitigen Faktoren für physische Treffer, Feuer, Eis, Blitz, Dunkel und Licht. Die Spalte **Ziel** zeigt die sechs Einzelwerte. **Ziel gesamt** rechnet den allgemeinen Zielwert ein. Grün kennzeichnet alle höchsten positiven Werte, wenn es Unterschiede gibt. Orange markiert Nullwerte. **Dein Faktor** zeigt für Feuer, Eis und Blitz die separaten Faktoren der gesteuerten Figur. Der Strich in den anderen Zeilen bedeutet, dass es in diesem Berechnungsschritt für diese drei Typen keinen eigenen Faktor gibt.

Der Twitch-Hinweis **Element-Scan** (`element-scan`, 300 Punkte) nennt die höchsten Zielfaktoren und alle Nullwerte. Bei sechs gleichen Faktoren steht nur der gemeinsame Wert. Bei der Ausführung liest der Trainer das dann gültige Ziel erneut. Fehlt ein gültiges Ziel, wartet die Einlösung bis zu 15 Sekunden und erstattet danach die Punkte. Die Funktion verändert keine Spielwerte. Sie gibt keine Empfehlung für einen konkreten Zauber und verspricht weder einen Treffer noch einen bestimmten HP-Verlust.

## Belege

Die [IDA-Auszüge](ida.txt) stammen aus einer eigenen Datenbankkopie des Steam-Builds mit SHA-256 `9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed`. Adressen im Text sind RVAs, Feldabstände sind dezimal.

* Die 2.713 Angriffszeilen aus `00battle.bin/atkp` enthalten bei +9 genau sechs Elementnummern. Die einzelnen Nummern 0 bis 5 treten 1.878, 200, 67, 131, 45 und 392 Mal auf. OpenKh prüft die Felder Element und Typ für jede 48-Byte-Zeile. Die Bedeutungen der ENMP-Felder folgen der Feldzuordnung von OpenKh. Für Feuer, Eis und Blitz bestätigt sie zusätzlich der unten beschriebene Ability-Pfad.
* `3C2240` liest aus der 92-Byte-ENMP-Zeile bei +72, +74, +76, +78, +80, +82, +84 jeweils nur das untere Byte und schreibt es nach STATUS +424 bis +430. Der allgemeine Wert beträgt in allen 229 Originalzeilen 100. Genau eine Zeile hat einen Wert über 255. Bei Parameter 121 wird der Eiswert 300 dabei zu 44. Skripte und Änderungen am Ziel können diese Werte danach ersetzen. Die Anzeige liest ausschließlich die aktiven Bytes.
* `3C12F0` wählt das Byte +424 + Element und multipliziert es bei `3C146E` mit dem Byte +430, dem begrenzten Basiswert und der Angriffsstärke von ATKP +6. Für gewöhnliche positive Werte im Zahlenbereich ergibt sich Aufrunden nach Division durch 1.000.000. Der relative Zielfaktor in Prozent ist daher das Produkt der beiden Bytes geteilt durch 100. Die Anzeige behält das Produkt als ganze Hundertstelprozent. Sie kann 0,01 % von 0 % unterscheiden und bis 650,25 % darstellen. Sie simuliert weder Überläufe der übrigen Faktoren noch Schwierigkeitsboni oder spätere Rundungen.
* Die Trefferaufbereitung bei `3CE8CA` und `3CEFDE` testet das Produkt auf null. Bei null setzt sie Flag 4 im Feld +24 und löscht das Byte +38. Die Berechnung bei `3C12F0` behandelt die Typen 5 und 6 (Cure und CCure) gesondert. Ein Nullfaktor allein belegt keine allgemeine Immunität, Absorption oder Reflexion. Andere Sonderregeln, Aktionen und Skripte können die Wirkung verändern.
* Die Berechnung löst über den gepackten Quellzeiger +16 und den STATUS-Zeiger des Akteurs bei +1472 eine optionale Quelle auf. Bei vorhandenem Status multipliziert `3C1614` für die Elemente 1, 2 und 3 den bereits gerundeten Zwischenwert mit dem jeweiligen 16-Bit-Wert bei +536, +538 oder +540. Anschließend folgt eine gesonderte Division mit Aufrundung um 99 vor der Division durch 100. Die Quelle eines Treffers kann von der gesteuerten Figur abweichen. Darum bleibt diese Spalte getrennt und fließt nicht in den Zielvergleich ein.
* `3D7470` liefert STATUS +464. Die Initialisierung `4016B0` schreibt relativ dazu drei 16-Bit-Werte von 100 nach +72, +74 und +76. `401730` addiert für die Abilities 408, 409, 410 den jeweiligen gemeinsamen Boost-Schritt aus [2AE5760] +332. Die zugehörigen ITEM-Texte aus den deutschen und englischen SYS-Archiven heißen Feuer-Boost, Eis-Boost und Blitz-Boost bzw. Fire Boost, Blizzard Boost und Thunder Boost.

## Daten und Grenzen

Die Bridge nutzt das bereits validierte manuelle Ziel von `DamageTuningSnapshot` im selben Update. Sie prüft zwei Mal Ziel, Spieler, ENMP-Zeile und veröffentlichte Werte der Slots 279 bis 285, 294 und 296. Die drei 16-Bit-Spielerwerte müssen übereinstimmen und sieben Ausschnitte des Originalcodes zum Steam-Build passen. Slot 109 trägt Feuer in Bit 0 bis 15, Eis in 16 bis 31 und Blitz in 32 bis 47. Die 48 Bits sind im Double exakt darstellbar. Es gibt keinen neuen Hook, keine gespeicherten Zeiger und keinen weiteren Durchlauf durch die Akteursliste. Bei fehlender manueller Erfassung, Tod, Szenenwechsel, veralteter Veröffentlichung oder unvollständigen Daten verschwindet das Ergebnis.

## Reproduktion mit PowerShell 7

Im Trainer-Ordner mit dem Steam-Verzeichnis in `$Game` und den OpenKh-Assemblies unter `Modding/openkh` ausführen. Bei anderer Installation erlaubt der Prüfer `-OpenKh`. Der Prüfer liest standardmäßig nur. Mit dem optionalen Schalter `-Generate` lässt sich das Paar aus Test-Fixture und Code-Hashes aus dem geprüften Original neu erstellen.

```powershell
& .\docs\research\element-scan-20261212\verify.ps1 -Game $Game
& .\tests\KH2Trainer.Bridge.Tests\run-tests.ps1 -Suite @('ElementScanTests','EnemyExperienceTests','DamageTuningTests','PlayerBridgeTests')
dotnet run --project tests\KH2Trainer.Core.Tests -c Release -- src\KH2Trainer\Data\features.json
dotnet run --project tests\KH2Trainer.Twitch.Tests -c Release -- src\KH2Trainer\Data\features.json
dotnet run --project tests\KH2Trainer.UiTests -c Release -- --fixture ..\ui-fixture
```

Der isolierte Zweig bestand die vier nativen Testsuiten mit 39, 697, 968 und 799 Prüfungen, 5.925 Core-Prüfungen einschließlich aller 65.536 Bytepaare und 7.170 Twitch-Prüfungen. Die WPF-Prüfung bestand zehn neue Fälle mit deutscher und englischer Darstellung ohne Bindungsfehler. Der separat geprüfte Overlay-Generator erzeugte 1.996 Muster je Sprache. Darin enthalten sind alle disjunkten Masken für positive Höchstwerte und Nullwerte, drei Größenbeispiele und der Fall mit sechs Nullwerten. Einige Kombinationen dienen allein zur Prüfung der Textbreite. Diese Prüfungen nutzten simulierten Speicher, die lokale Twitch-Testumgebung und ein gerendertes WPF-Steuerelement. Ein Test im laufenden Spiel oder mit einem echten Twitch-Kanal steht aus.
