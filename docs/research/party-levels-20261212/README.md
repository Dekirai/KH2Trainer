# EXP-Stände der Weltgruppe

Geprüfte Steam-EXE mit SHA-256 `9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed`. IDA bestätigt die Schleife für den gemeinsamen EXP-Zähler. Die neuen Ansichten nehmen keine Spieländerungen vor. Die ausführliche [Analyse der Statuseinträge](../level-stats-20261212/README.md) dokumentiert die Charaktere, Tabellen und AP-Berechnung.

## Wer gehört zur Gruppe?

Bei RVA `3ECF30` erhöht das Spiel die gemeinsame EXP-Summe bis maximal 9.999.999. Die Routine durchläuft 13 Datensätze, auch wenn zugehörige Figuren gerade fehlen. Eine Figur kann also aufsteigen, ohne dass gerade ihr Modell in der Szene steht. `3ED7D0` berechnet die Zuwächse und prüft vor der Meldung mit `3E37A0` und `3E3830`, wer im gespeicherten Gruppenprofil der aktuellen Welt eingetragen ist. Genau diese Gruppe zeigt der Trainer.

* `3E2E20` berechnet `9ACDE4 + 4 × Welt`. Die unteren fünf Bits je Byte ergeben den Modellindex, 18 ist leer. Die Anzeige liest mit der bestehenden Modellauflösung den Charakter bei Objekt +76. Mehrdeutige Modellumleitungen ergeben keine Live-Prognose.
* Der erste Stufendatensatz gehört der aktuellen Hauptfigur aus Modelleintrag 0. Für die sechste Zeile ersetzt KH2 in Welt 8 die ID durch die Figur aus Modelleintrag 3. `3E60C0` und `3A14E0` bilden Roxas auf Soras Platz und Ping auf Mulans Platz ab. Die Live-Ansicht unterscheidet diese Namen. In der Vorschau sind alle 15 Namen wählbar. Bei den zwei englischen „Jack“-Einträgen ergänzen wir die Nachnamen, um sie auseinanderzuhalten.
* Der Wert der alten Zeile ist die Schwelle für die nächste Stufe. Die Tabelle verwendet vier verschiedene EXP-Verläufe. Bei Sora fängt Stufe 7 mit 620 Gesamt-EXP an. Bei 618 EXP fehlen Sora zwei, Ping 26, Goofy 72 und Donald 124 EXP bis zum jeweiligen nächsten Aufstieg. Die Zuwächse beziehen sich auf die absoluten Basiswerte vor Ausrüstung und Boosts.
* Die Gebietssperre `0x400` und „Keine Erfahrung“ unterdrücken den Twitch-Hinweis und die Siegesschätzung. Die Lernschwellen bleiben sichtbar. Die Sperre bezieht sich auf den regulären Gegnerpfad `3ED110`. Eigenständige EXP-Vergaben über andere Wege sind möglich.

## Konsistenz und Veröffentlichung

Zwei Beobachtungen vergleichen die unveränderte Leveltabelle mit 20.708 Bytes, Charakterstufen, EXP, Ort, Gruppeneinträge und aufgelöste Modelle. Zusätzlich werden die zwölf in [spans.json](spans.json) beschriebenen Codebereiche geprüft. Vor der Veröffentlichung gleicht die Bridge die Daten mit den schon veröffentlichten Slots 62 bis 67 und 81 ab. Sie verwendet keine dauerhaften Spielzeiger. Die Anzeige akzeptiert nur aktuelle, konsistente Kombinationen von EXP und Stufe für alle Mitglieder der Weltgruppe.

| Slot | Inhalt |
| --- | --- |
| 363 | Stufen der Datensätze 1 bis 7, je sieben Bits |
| 364 | Stufen 8 bis 13 in Bits 0 bis 41, Veteran in Bit 42, Lernpfad in Bits 43 und 44, Roxas und Ping in Bits 45 und 46 |
| 365 | Vier Charakter-IDs zu je vier Bits, Gebiets- und Ability-Sperre in Bits 16 und 17, Welt ab Bit 18 |

Bei gleicher Rest-EXP entscheidet die Reihenfolge der gespeicherten Plätze, wessen Grundwerte der Twitch-Hinweis nennt. Weitere zeitgleiche Aufstiege sind als Anzahl angegeben. Die Schätzung für vergleichbare Siege verwendet die [EXP-Prognose](../enemy-exp-20261212/README.md) derselben Messung. Sie setzt unveränderte Bedingungen voraus.

## Reproduktion

Unter PowerShell 7 aus dem Trainer-Quellordner. Die Prüfung verwendet die in der Spielinstallation vorhandenen OpenKh-Bibliotheken und Python 3.

```powershell
python -B docs/research/party-levels-20261212/verify.py $Game
& .\docs\research\level-stats-20261212\verify-level-stats.ps1 -Game $Game
& .\tests\KH2Trainer.Bridge.Tests\run-tests.ps1 -Suite @('PartyLevelTests','PlayerBridgeTests')
```

Der erste Lauf prüft 15 Namen, die vollständigen 13 × 99 Stufenzeilen, 1.274 Übergänge, vier EXP-Verläufe und die zugehörigen Quell- und Testdaten. Die native Prüfung verändert synthetische Zeilen und Zustände zwischen den Ablesungen. Core prüft jede Schwelle unmittelbar davor und beim Erreichen. Die Oberfläche und Twitch wurden mit Testdaten geprüft. Die Ergebnisse enthalten keinen Live-Nachweis.
