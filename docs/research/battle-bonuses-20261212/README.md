# Kampfbonus-Vorschau

Unter **Missions → Battle bonus preview** folgt der Trainer dem aktuellen Kampf. Alternativ lassen sich Welt und Kampf einzeln auswählen. Die Liste zeigt die Belohnungen aller in der Originaltabelle erfassten Gruppenmitglieder sowie den Ortsnamen aus der regionalen Raumtabelle. Ohne Spielstand ist die Auswahl der beiden Berechnungen für Maximal-HP und -MP frei. Sobald eine gültige Beobachtung vorliegt, wählt der Trainer die Berechnung automatisch und zeigt an, ob das Spiel den Bonus schon vergeben hat.

Die Twitch-Hilfe **Kampfbonus-Vorschau** (`battle-bonus`, 300 Punkte) nennt die Zeile von Sora oder Roxas. Die Prüfung wartet höchstens 15 Sekunden auf einen aktiven Kampf mit bestätigten Originaldaten. Ein bereits erhaltener Bonus führt zur Erstattung. Die Vorschau löst keine Belohnung aus und ändert weder Spielstand noch laufende Mission.

## Belege aus dem Spiel

* Grundlage ist die Steam-EXE mit SHA-256 `9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed`. IDA zeigt bei RVA `3A41FB` den Zugriff auf Byte 13 des Missionsdeskriptors und die Übergabe an `3EDCA0`. Dort wird die über `3EDC70` bei `2AE58F8` gebundene Tabelle durchsucht. Die Originaldaten aus `00battle.bin/bons` haben 2.872 Bytes, 179 Charakterzeilen und SHA-256 `b850f82b211c6ac9953a46c3c30ab30fbbfbab513dcdb07ba1d4301f1ca733ae`.
* Die native Routine prüft und setzt bei `3EDCE7` ff. das Bit der Bonus-ID im DWORD-Feld ab `9ACFB4`. Der eigenständige Zähler bei `9ACFB0` reicht zur Bestimmung einzelner Boni nicht aus. Vexens Kämpfe in zwei Räumen teilen sich ID 64. Xemnas im Finale und im Rückkampf teilen sich ID 71. Jede Gruppe erhält den Bonus im regulären Vergabepfad nur einmal.
* Der Vergleich ab `3EDFC7` liest den Schwierigkeitsgrad als DWORD bei `9ABD48`. Auf Stufe 3 („Veteran“, „Critical Mode“, Systemtext 20016) halbiert das Spiel die HP- und MP-Erhöhungen ganzzahlig für die Charakter-IDs 1, 2, 3 und 14. Bei allen anderen Charakteren bleiben sie unverändert. Der Drive-Höchstwert ist 9. Die Vorschau nennt den Tabellenzuwachs mit dieser Obergrenze. Der tatsächliche Zuwachs kann geringer sein. Die Routine verarbeitet außerdem Item-, Accessoire- und Rüstungsplätze und bis zu zwei Einträge aus der Gegenstandstabelle.
* Aus 303 benannten Missionsressourcen pro Sprache verweisen 62 auf 60 verschiedene Bonus-IDs. Für alle 62 Verweise bestätigen die Gebietsskripte von 59 Räumen die Kombination aus Missions-ID und Archiv in insgesamt 86 Kampfprogrammen je Sprache. Damit sind 170 der 179 Charakterzeilen zugeordnet. Die neun verbleibenden Zeilen zu 51, 52 und 53 haben hier keinen festen Missionsbezug und bleiben außerhalb der Auswahl. Die kurzen Kampftitel in [mission-labels.txt](mission-labels.txt) sind redaktionell gewählte Bezeichnungen. Raum- und Belohnungsnamen kommen direkt aus dem Spiel.
* In EH21 laden die Programme 65 und 99 jeweils Mission 239 (`EH21_MS101`). Bonus 69 gewährt Sora Combomeister (ID 539) und maximal 5 HP, auf Veteran 2 HP. Die Freigabe für „Roxas erneut herausfordern“ in Jiminys Tagebuch ist eine separate Bedingung. Die Skripte bestimmen weiterhin, ob die jeweilige Vergaberoutine tatsächlich erreicht wird.

## Beobachtung und Grenzen

Die vorhandene Veröffentlichung auf dem Spielthread liefert in Slot 1013 die Bits 0 bis 47. Slot 1014 enthält die Bits 48 bis 73, ab Bit 26 die Schwierigkeit, ab Bit 28 die Missions-ID und ab Bit 38 die Bonus-ID. Die 48 bzw. 45 verwendeten Bits bleiben als Double exakt. Die Bridge prüft die Originaltabelle und vier Codeabschnitte. Sie verwirft instabile Beobachtungen von Spieler, Raum, Mission, Tabelle, Schwierigkeit und Einmalbits. Die aktuelle Vorschau verlangt zusätzlich Missionsphase 1 und Übereinstimmung mit den bestehenden Slots 208 und 209. Ungültige, zu alte oder nicht unterstützte Daten geben keinen Einmalstatus vor. Änderungen ausschließlich an anderen Skripten oder an der Gegenstandstabelle sind nicht vollständig erkennbar.

## Reproduktion

Der [Prüfer](verify-battle-bonus.ps1) nutzt den vorhandenen Missionsindex als Liste der ursprünglichen Archivnamen und zum Abgleich der Deskriptor-Hashes. Er liest Originalressourcen und EXE neu ein, vergleicht sechs [IDA-Bytebereiche](native-spans.json) und erzeugt die [eingebetteten Daten](../../../src/KH2Trainer.Core/Data/BattleBonuses.json) sowie die isolierte native Testtabelle. Über `-Output` und `-Fixture` können getrennte Vergleichsdateien geschrieben werden.

```powershell
pwsh -File .\docs\research\battle-bonuses-20261212\verify-battle-bonus.ps1 -Game 'E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-' -TrainerSource .
.\tests\KH2Trainer.Bridge.Tests\run-tests.ps1 -Suite BattleBonusTests,MissionGuardTests
dotnet run --project tests\KH2Trainer.Twitch.Tests -c Release -- src\KH2Trainer\Data\features.json
dotnet run --project tests\KH2Trainer.UiTests -c Release -- --fixture .\artifacts\battle-ui
```

Der isolierte Test der Bridge bestand 1.152 Prüfungen mit simuliertem Speicher und den extrahierten Originaldaten. 84 WPF-Prüfungen decken beide Auswahlen, alle Missionen, Sprachwechsel und Verbindungsabbruch ab. Die Twitch-Prüfung umfasst 248 Kombinationen aus Mission, Sprache und Berechnung sowie ungültige Daten und Rückerstattungen. Es fand kein Test im laufenden Spiel oder mit einem echten Twitch-Kanal statt.
