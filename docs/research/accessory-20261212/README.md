# AP-Vergleich für Accessoires

Unter **Equipment → Accessory AP comparison** zeigt der Trainer für Sora und Roxas in Normalform die freien AP, die aktuellen Gesamt-AP und den Anteil der Accessoires. Die beiden Auswahllisten vergleichen jeweils einen freigeschalteten Platz mit einem anderen Accessoire im Beutel. Der Trainer nennt den AP-Unterschied, die resultierende Obergrenze und verbleibende AP. Er zeigt auch Änderungen an Stärke und Magie sowie die Abilities, die das alte oder neue Accessoire beisteuert. Dieselbe Ability kann zusätzlich aus einer anderen Quelle stammen. Die Vorschau verändert weder Ausrüstung noch Spielstand.

Ein Beispiel aus den deutschen Originaldaten ist der Wechsel vom Glücks-Ring zum Schattenarchiv+. Er erhöht das AP-Maximum um fünf und die Magie um drei. Der Beitrag des Glücks-Rings entfällt, der des Schattenarchivs+ kommt hinzu. Aus 28 Gesamt-AP bei 25 belegten AP werden damit 33 Gesamt-AP und 8 freie AP. Ein Wechsel zu einem schwächeren Accessoire zeigt dagegen an, wie viele AP man zuvor freigeben müsste. Ein volles Rückgabefach mit 99 Exemplaren markiert der Trainer gesondert.

## Twitch

**AP-Accessoire / AP Accessory** (`accessory-ap`, 300 Punkte) nennt die größte positive AP-Differenz eines einzelnen Wechsels. Voraussetzung sind eine freie Kopie im Beutel, Platz für die Rückgabe des alten Gegenstands und genügend AP für die aktiven Abilities nach dem Wechsel. Die Funktion kann eine Kopie desselben Accessoires in einem anderen Platz nutzen, sofern sie im Beutel liegt. Der Vergleich zählt angelegte Gegenstände nie als freie Exemplare. Er berechnet keine Folge mehrerer Wechsel.

Bei gleichem AP-Gewinn bevorzugt der Trainer einen leeren Platz, dann einen Wechsel ohne Verlust einer Ausrüstungs-Ability, dann den größeren gemeinsamen Zuwachs an Stärke und Magie und schließlich einen Gegenstand mit Ausrüstungs-Ability. Als letzte Kriterien dienen Platz und Gegenstands-ID in aufsteigender Reihenfolge. Das sind Auswahlregeln des Trainers. Abhängig vom Spielstil kann ein anderer Tausch sinnvoller sein. Die manuelle Auswahl bleibt verfügbar.

Wenn kein positiver Wechsel passt, erstattet der Reward die Punkte. Bei vorübergehend fehlenden Daten wartet er bis zu 15 Sekunden. Die Ausführung überprüft die aktuellen Daten erneut. Die Einlösung sendet keinen Spielbefehl.

## Herleitung aus IDA und Originaldaten

Die [Auszüge aus IDA](ida.txt) stammen aus einer eigenen Kopie der Datenbank. Die RVAs beziehen sich auf die Steam-EXE mit SHA-256 `9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed`. Alle Feldabstände sind dezimal.

* `3E39A0` durchsucht ab dem Zeiger bei `2A25370` nach acht Headerbytes die 24-Byte-ITEM-Zeilen. `3E3EF0` nimmt bei Typ 14 und 15 die Stat-ID aus dem Wort bei +4. Nur Typen 2 bis 13 verwenden +6. `41E8F0` sucht die Stat-ID mit einem binären Vergleich in den 16-Byte-Zeilen ab [`2AEA8A0`] +8. Im Original von `03system.bin/item` stehen 535 ITEM- und 151 STAT-Zeilen. Der ITEM-Teil endet bei Offset 12848. Sein Hash einschließlich STAT beträgt `b5b53266702f2f7439155dffed3c31cbabd9f1e13e60212656b316b10241c4a2`.
* Die 33 Zeilen von Typ 15 sind Accessoires. Die Prüfroutine ordnet jedes über seine tatsächliche Stat-ID zu, liest die Namen aus den englischen und deutschen SYS-Archiven, normalisiert das Akutzeichen in englischen Namen zum Apostroph und vergleicht die erzeugten Dateien. Die Werte der Accessoires liegen bei 0 bis 8 AP sowie bei 30 AP für den Exekutivring (ID 599). Genau vier Accessoires liefern eine Ability. Im überprüften Original geben andere Ausrüstungsarten keine AP.
* `3E60C0` ordnet Figur 14 demselben Eintrag zu wie Figur 1. `3C1D90` liest aus dem Figureneintrag bei +17 die Zahl freier und belegter Accessoire-Plätze und ab +36 die Gegenstands-IDs als 16-Bit-Werte. Die Basis-AP bei STATUS +406 enthalten bereits den Schwierigkeitsbonus und die gespeicherten AP-Boosts. `3C1190` addiert die Bytes +4, +5 und +7 der Stat-Zeile zu den effektiven Werten für Stärke, Magie und maximale AP bei STATUS +392, +394 und +398. Die Ability stammt aus dem Wort bei +2. Die Accessoire-AP erhalten auf Veteran keinen zweiten Multiplikator.
* Die Menüvorschau `2FCBD0` berechnet die neuen Gesamt-AP aus dem aktuellen 16-Bit-Wert bei +398 plus dem neuen und abzüglich des alten AP-Beitrags. `359200` prüft die Belegung anhand von 80 Wörtern ab Figur +84. Bei gesetztem Bit 15 und einer von null verschiedenen ID in den übrigen Bits zählt das Byte ITEM +7 als AP-Kosten. Der Vergleich bei `359377` meldet ein negatives Restbudget. Der Trainer warnt dann und verwendet den Kandidaten nicht für die automatische Empfehlung. Die AP-Gesamtsumme wird weder bei 100 noch bei 255 abgeschnitten.
* Bei einem Wechsel ab `354EA0` prüft das Spiel die bisherige ID bei +36, gibt das bisherige Accessoire über `3C3F00` an den Beutel zurück und schreibt die neue ID. Der Aufruf `3C49C0` mit Ziel 100 entfernt über `3C4A40` ein Exemplar aus dem Beutel. Für diese Gegenstände liegt der Zähler bei Save +13696 + dem 16-Bit-Index aus ITEM +18. Die Rückgabeprüfung `3C4D50` lässt einen neuen Bestand über 99 nicht zu. Daher warnt der Vergleich bei 99 vorhandenen Exemplaren des bisherigen Gegenstands vorsorglich vor dem Wechsel.

## Datenübertragung und Tests

Die Bridge liest den Zustand zweimal innerhalb einer Veröffentlichung. Sie prüft Figur, Speicherstandkennung, Tabellenzugriff, alle 33 Zuordnungen, Kosten der markierten Abilities, AP-Summe und zehn Codeabschnitte. Sie verwirft widersprüchliche Daten. Die Slots 641 bis 645 enthalten je bis zu sieben freie Stapel à sieben Bit in der Reihenfolge des Katalogs. Slot 646 enthält acht Sechs-Bit-Codes für die angelegten Accessoires (0 für leer, sonst Katalogindex plus 1). Die Platzzahl belegt Bit 48 bis 51. Slot 647 enthält von unten nach oben je 16 Bit für Basis, Maximum und Verbrauch. Alle Felder sind in Double exakt darstellbar. Es gibt keine neuen Hooks. Fehlen aktuelle Daten oder weichen die geprüften Zuordnungen von den Originalen ab, bleibt der Vergleich leer.

Zur Reproduktion PowerShell 7 im Trainer-Ordner verwenden. `$Game` ist der Steam-Spielordner. OpenKh wird unter `Modding/openkh` erwartet, alternativ lässt sich `-OpenKh` übergeben. Ohne `-Generate` prüft das Skript die generierten Dateien nur lesend. Der Schalter erstellt den Katalog, die C++-Referenz und die Testdaten neu.

```powershell
& .\docs\research\accessory-20261212\verify.ps1 -Game $Game
& .\tests\KH2Trainer.Bridge.Tests\run-tests.ps1 -Suite @('AccessoryTests','PartyLevelTests','ElementScanTests','PlayerBridgeTests')
dotnet run --project tests\KH2Trainer.Core.Tests -c Release -- src\KH2Trainer\Data\features.json
dotnet run --project tests\KH2Trainer.Twitch.Tests -c Release -- src\KH2Trainer\Data\features.json
dotnet run --project tests\KH2Trainer.UiTests -c Release -- --fixture ..\ui-fixture
```

Der isolierte Overlay-Test erzeugt pro Sprache 3.896 Texte aus 487 positiven Tauschpaaren und acht möglichen Plätzen. Die übrigen Prüfungen verwenden simulierten Speicher, lokale Twitch-Testobjekte und ein gerendertes WPF-Steuerelement. Ein Test im laufenden Spiel oder mit einem echten Twitch-Kanal steht aus.
