# Jiminys Minispielrekorde

Der Trainer enthält alle 40 Minispielziele, für die das Original einen Zahlenwert festlegt. Die Übersicht zeigt Welt, Ziel, persönlichen Rekord und Aufgabenstatus. Die Originalziele bleiben auch ohne Verbindung zum Spiel durchsuchbar. Die Aktion „Jiminys Herausforderung“ nennt im Stream eine offene Aufgabe samt Welt, Ziel und bisheriger Leistung. Eine offene Aufgabe in der aktuellen Welt hat Vorrang. Sind alle derzeit gelisteten Ziele erledigt, wird die Einlösung im Twitch-Ablauf erstattet.

## Was als Ziel gilt

Die Retail-Unterabschnitte `ques` und `mini` in `menu/{us,gr}/jiminy.bar` sind für beide Sprachen byteidentisch. Von 118 Questzeilen tragen 40 ein positives Score-Ziel. Jede davon lässt sich einer der 40 unterschiedlichen Minispiel-IDs in `mini` zuordnen. In den Aufgaben kommen elf Zeitlimits, 28 Punktemindestwerte und ein Schlaglimit vor. Weltbezeichnungen stammen aus den bilingualen Original-Tagebuchtexten des Truhenmoduls.

| Aufgabe | Ziel | Beispiel für den gespeicherten Stand |
| --- | --- | --- |
| Briefpost, Twilight Town | Innerhalb von 14 Sekunden abschließen | 840 Ticks ergeben 14,00 Sekunden und erfüllen das Ziel. Bei 841 Ticks stehen 14,01 Sekunden im Rekord, das Ziel bleibt offen. |
| Müllentsorger, Twilight Town | Mit weniger als sechs Schlägen abschließen | Fünf Schläge erfüllen das Ziel. Das DE-Ziel, die DE-/EN-Einheit und der gespeicherte Vergleichswert 5 belegen die Anzeige. Der englische Trainer präzisiert die Originalformulierung „points“ zu „swings“. |
| Pech-und-Schwefel-Cup, Arena des Olymps | Mit mindestens 2.000 Punkten gewinnen | Ein Zwischenstand der Runde 7 erscheint als „Runde 7“. Erst ein entsprechender Punkterekord wird als Punkte angezeigt. |

Das native Register liegt ab Spielstand + `3DB4` bzw. RVA `9AD664`. Ein Eintrag belegt acht Bytes. Das erste Byte kodiert die Rekordart, das DWORD bei +4 den Wert. Typ 0 und 1 haben noch kein darstellbares Ergebnis. Typ 2 zeigt eine Runde an, Typ 4 ein Ergebnis in Sechzigstelsekunden. Andere belegte Typen verwenden den numerischen Ergebnistext des Spiels. Typ 3 kommt für Punkte und Typ 5 in Hundertmorgenwald vor, Typ 6 ist bei den Schlägen belegt. Eine Erhebung der ursprünglichen 303 US-Missionsarchive fand 75 Skripte mit Rekordaktualisierungen. Der Native-Vergleich bevorzugt bei gleichem Typ 4 oder 6 kleinere Werte.

## Native Auswertung

Alle Adressen sind RVAs der originalen Steam-EXE mit SHA-256 `9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed`.

| RVA | Beleg |
| --- | --- |
| `33BFE0`, `33C040` | Der Tagebuch-Builder lädt Unterabschnitt 8 und reicht 16-Byte-Questzeilen an den Statusprüfer weiter. |
| `33C630` | Statusbit `0x01` wählt das Storyflag bei Zeilenoffset +8 und ohne dieses Bit gilt das gesonderte Flagsystem. `0x04` verlangt zusätzlich einen vorhandenen Rekordtyp. Die 40 Score-Ziele verwenden die Statuswerte `141`, `145`, `241`, `245` oder `246`. |
| `39A980`, `3E38F0`, `2F5DB0` | Die individuellen Storybits beginnen bei `9AB540`. Die Pokal-Freigaben werden separat ab `9ABC40` geprüft. Das globale Flag `4837` kennzeichnet gesperrte Aufgaben lediglich als sichtbar. |
| `3E6690`, `33C762` | Auswahl eines Acht-Byte-Rekords nach Spiel-ID. Für die Bedingung ab Typ 2 zählt das DWORD bei +4. Niedriggerichtete Questziele vergleichen inklusiv `<=`, höhergerichtete inklusiv `>=`. |
| `1575D0`, `33C799` | Zeitdivision durch 60 Ticks pro Sekunde. Für den Zielvergleich wird eine angebrochene Sekunde aufgerundet. Für den angezeigten Rekord bleiben die Hundertstel erhalten. |
| `33B940`, `33BB2A` | Der Rekordbildschirm trennt fehlendes Ergebnis, Typ 4 (Zeit), Typ 2 (Runde) und numerische MINI-Einheiten. Die Originalnachrichten 19313 und 19328 liefern die Leerdarstellung und „Runde“/„Round“. |
| `437C80` | Der Originalschreiber lässt keinen Rückschritt des Rekordtyps zu. Auf gleichem Typ verwendet er je nach Art die bessere Leistung. |

Der Statusprüfer unterscheidet verborgen (0), offen (1), erreicht (2) und lediglich durch das globale Tagebuchflag sichtbar (3). Der Twitch-Hinweis wählt ausschließlich Status 1. Er repräsentiert die letzte bestätigte Spielstichprobe. Die Tabellen und Namen beziehen sich auf die Originalaufgaben. Geänderte Ziele aus einem separaten Minispiel-Mod werden nicht dynamisch importiert.

## Prüfung und Wiederholung

`extract.ps1` liest vier Originalarchive und schreibt `score-originals.json`. `build-score-journal.py` überprüft die Fingerabdrücke der beiden Tabellen, bereinigt die verwendeten Steuerzeichen und erzeugt die Ressource und die native Tabelle im Trainer. `verify-minigame-code.py` prüft die komplette Original-EXE und die acht IDA-Ausschnitte in `minigame-ida-spans.json` mit zusammen 858 Bytes.

```powershell
.\extract.ps1 -Game "E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-"
python .\build-score-journal.py .\score-originals.json <Trainerquellordner>
python .\verify-minigame-code.py "E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-\KINGDOM HEARTS II FINAL MIX.exe"
```

Der native Test umfasste 124 Prüfungen, darunter alle 40 Zielgrenzen, ungültige Einträge, Story- und Pokalflags sowie Änderungen während einer Stichprobe. Die vollständige Beobachtung aller 40 Ziele dauerte bei 200 synthetischen Veröffentlichungen im Mittel 0,05499 ms. Die frühere 0.12.33-Bridge wurde unabhängig auf alle 41 verwendeten Protokollslots geprüft. Kein bestehender Wert belegte einen dieser Plätze.

Für die zwölf Minispiele der XIII-Pilze zeigen die Materialstufen, welches Synthesematerial bei welchem Ergebnis im normalen Spiel fällt. Die Pilzaufgaben nennen im Twitch-Overlay auch ein Material für Jiminys Ziel. Bei Pilz Nr. 1 ist es ab 70 Punkten unter anderem ein Ruhekristall. Bei Pilz Nr. 4 endet der Versuch bei 100 Punkten. Der Trainer zeigt seine vier erreichbaren Stufen an. Für die höchste Stufe mit einem Ruhekristall genügen 85 Punkte. Die elf übrigen Pilze haben je fünf erreichbare Stufen.

156 gezielte Twitch-Prüfungen deckten die drei Feldrollen, die deutschen und englischen Overlay-Texte, die Erstattung bei fehlenden Zielen und Änderungen zwischen Freigabe und Ausgabe ab. Die vollständige Twitch-Suite bestand mit 5.138 erfolgreichen Prüfungen. 53 WPF-Prüfungen bedienten die tatsächlich kompilierten Auswahlfelder und überprüften alle 40 Aufgaben, Materialstufen, gespeicherte Runde, Zielpunkte, Sprachwechsel und veraltete Daten.

`tests/KH2Trainer.Twitch.Tests/OverlayLayoutTest.cjs` lädt die originale Overlay-Seite in einem lokalen Chromium-Browser mit simulierten Ereignissen. Der Test kontrolliert über die gerenderten Textrechtecke, dass auch das letzte Wort sichtbar ist. Bei einer Kartenbreite von 380 Pixeln umfasste der geprüfte Pilzhinweis fünf Zeilen und der Einkaufshinweis drei. Kurze Statusmeldungen blieben einzeilig. Für diese Prüfungen wurde kein Spielprozess gestartet und kein Twitch-Kanal bedient.
