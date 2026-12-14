# Weltvergleich und Trainingswelt

Unter **World → World battle levels** zeigt der Trainer die aktive Kampfstufe und deren EXP-Basis. Die Tabelle darunter berechnet aus dem Fortschritt die regulären Stufen von 13 Welten. Die aktuelle Welt steht oben. Mit bestätigter Sora-Stufe folgen die übrigen Welten nach Stufenabstand. Der Filter beschränkt die Tabelle auf die aktuelle Welt und Welten mit mindestens einer bestätigten geöffneten Materialtruhe. Die EXP-Basis aller 99 Kampfstufen ist auch offline abrufbar.

Der Twitch-Hinweis **Trainingswelt** (`training-world`, 300 Punkte) nennt eine passende Welt und einen Beispielraum. Er fordert weder einen Ortswechsel noch eine Änderung des Spielstands an. Soras Stufe und seine kumulierten EXP müssen zur Originaltabelle passen. Eine andere Welt kommt nur mit mindestens einer im aktuellen Spielstand als geöffnet belegten Original-Materialtruhe infrage. Das beweist keinen aktuellen Zugang und keinen aktiven Gegner. Der Hinweis nennt diese Einschränkung ausdrücklich. Zum Vergleich mit Sora habe ich einen Höchstabstand von fünf Stufen gewählt. Bei gleichem Abstand hat die aktuelle Welt Vorrang. Anschließend entscheiden die niedrigere Stufe und die Welt-ID.

Für die aktuelle Welt muss die aktive Stufe zum regulären Wert passen. Eine fest gesetzte Stufe sperrt die aktuelle Welt als Vorschlag, auch wenn beide Werte zufällig übereinstimmen. Andere belegte Welten bleiben mögliche Vorschläge. Auf Stufe 99, ohne geeignete Welt sowie in Atlantica und im Hundertmorgenwald werden die Punkte erstattet. Bei kurzzeitig fehlenden Beobachtungen wartet die Einlösung bis zu 15 Sekunden.

## Herleitung aus dem Original

Die [IDA-Auszüge](ida.txt) stammen aus einer eigenen Kopie der Datenbank. Die Steam-EXE hat SHA-256 `9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed`. Der Prüfer vergleicht das Original mit diesem Hash und liest die Testabschnitte direkt aus der EXE.

* Die Ladefunktion bei RVA `3F4C30` bindet `00battle.bin/btlv` und `lvpm`. Das Spiel speichert die Tabellenzeiger bei `2AE5948` und `2AE5978`. BTLV hat acht Headerbytes und 20 Zeilen zu je 32 Bytes. Je Zeile stehen die Nummer eines Fortschrittsbits bei +0, der zugehörige Auslöser bei +4 sowie 19 Weltspalten ab +8. Die Nummern lauten 0 bis 20 ohne 9. Der Aufruf bei `39B47C` führt zur Setzroutine `3EE4A0`, die nach dem Auslöser sucht und das Bit ab `9ACFD4` setzt. Es handelt sich um Stufenmodifikatoren. Sie sind kein Nachweis einer freigeschalteten Route.
* Die Gebietsauswertung setzt den festen Wert bei `2A0F834` zurück. Die Anweisung 0x1E kann ihn bei `3A2A2A` setzen. Die Übergabe an `3EE1D0` erfolgt bei `3A23AA`. Bei einem positiven festen Wert bleibt der Quellzeiger `2AE5968` null. Im regulären Fall zeigt er auf den 19-Byte-Puffer bei `2AE5950`. Das Spiel addiert die Spalten der aktiven BTLV-Zeilen und liest die Spalte der aktuellen Welt. Bei null gilt Stufe 1. Die Oberfläche markiert diesen Ersatz mit einem Stern. Solche Zeilen werden nicht als Trainingsziel verwendet.
* Die laufende Kampfstufe liegt bei `2AE5970`. Bei `3EE8E0` wählt das Spiel die 12 Byte große LVPM-Zeile an Position `Stufe − 1` und speichert ihren Zeiger bei `2AE5980`. Der EXP-Basiswert ist das 16-Bit-Feld bei +10. Die EXP-Berechnung ab `4109B0` verknüpft diesen Wert mit der Gegnerzeile. Die Basis steigt von 4 auf Stufe 1 bis 381 auf Stufe 49 und bleibt von 50 bis 99 bei 400. Gegnerfaktor, Schwierigkeit, EXP-Sperre und weitere Bedingungen bestimmen die konkrete Vergabe. Einzelne Gegner können zudem eigene Stufenwerte für Statusberechnungen nutzen, siehe `3C2240`.
* Die Bridge veröffentlicht in Slot 1015 höchstens 40 Bits. Die unteren 21 Bits enthalten die Originalmaske ohne Bit 9. Ab Bit 21 folgen sieben Bits für die aktive Stufe, ab Bit 28 die feste Vorgabe als Boolean, ab Bit 29 fünf Bits für die Welt und ab Bit 34 sechs Bits für den Raum. Die Zahlen sind als Double exakt. Die Bridge vergleicht beide Tabellen mit den Originalen, prüft sieben Codebereiche und liest Stufe, Tabellenzeiger, Zeilenzeiger, Fortschrittswort, Ort und Spieler zweimal. Bei Widersprüchen verwirft sie die Beobachtung. Die vorliegende aktive Stufe kann vor einem Gebietswechsel noch einen älteren Wert enthalten. Die Anzeige lässt den Unterschied zur Neuberechnung sichtbar.
* Die Anzeige setzt einen frischen und konsistenten Zustand einschließlich Welt und Raum in Slots 66 und 67 voraus. Eigene Spielzugriffe oder neue Hooks sind dafür nicht nötig. Bei geänderten BTLV- oder LVPM-Tabellen bleibt die Offline-Tabelle verfügbar. Abweichende Gebietsskripte oder Änderungen an der Story lassen sich hierdurch nicht erkennen.

## Auswahl der Welten

Der [Originalprüfer](verify.ps1) liest 289 ARD-Dateien je Sprachfassung aus den installierten HED/PKG-Dateien. Die [Gebietsbelege](encounters.json) dokumentieren für 112 Räume mindestens einen in DE und US übereinstimmenden direkten Gegner-Spawn. Die konservative Stichprobe beschränkt sich auf Programme unter 50 ohne Missions- oder feste Kampfstufenanweisung und auf direkte Spawn-Gruppen mit einem Originalmodell der Klasse ZAKO oder L_ZAKO und dem Präfix `M_`. Diese Auswahl ist ein Nachweiskriterium für Beispiele. Sie garantiert kein gegenwärtig aktives Programm.

Die 13 Welt-IDs 2, 4, 5, 6, 7, 8, 10, 12, 13, 14, 16, 17 und 18 haben solche Beispiele. Die gewählten Raumbezeichnungen wurden mit den regionalen Ortsdateien und der vorhandenen Materialübersicht verglichen. Puzzlefortschritt, Minispiele, die Weltkarte, bloße BTLV-Werte und noch ungeöffnete Truhen gelten nicht als Zugangsnachweis.

## Reproduktion und Tests

Aus dem Trainerverzeichnis mit PowerShell 7, OpenKh aus dem Spielordner und Python 3 ausführen.

```powershell
.\docs\research\world-levels-20261212\verify.ps1 -Game 'E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-'
python .\docs\research\world-levels-20261212\crosscheck.py
.\tests\KH2Trainer.Bridge.Tests\run-tests.ps1 -Suite WorldLevelTests,BattleBonusTests,TreasureProgressTests
dotnet run --project tests\KH2Trainer.Twitch.Tests -c Release -- src\KH2Trainer\Data\features.json
dotnet run --project tests\KH2Trainer.UiTests -c Release -- --fixture .\artifacts\world-ui
```

Der [unabhängige Tabellenvergleich](crosscheck.py) prüfte die Rohbytes aus dem Original gegen die eingebetteten Werte. Alle 19.922.944 Spaltensummen aus 1.048.576 mathematischen Bitkombinationen stimmten überein. Das sagt nichts über die Erreichbarkeit solcher Kombinationen in der Story aus. Werte über 99 werden verworfen. Die native Suite bestand 1.290 Prüfungen, die WPF-Oberfläche 109 spezifische Prüfungen. Die isolierte Twitch-Suite meldete 6.837 bestandene Prüfungen. Die Overlay-Stichprobe deckte 1.287 Formulierungen je Sprache ab. Die Prüfung nutzte simulierte Zustände, ohne KH2 zu starten oder einen Twitch-Kanal anzusprechen.
