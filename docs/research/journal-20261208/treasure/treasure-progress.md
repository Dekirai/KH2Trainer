# Schatztruhen in Kingdom Hearts II Final Mix

Der Trainer kann für die aktive Welt alle physisch geöffneten Truhen zählen und daneben die in Jiminys Schatzliste aktuell sichtbaren Truhen. Die Schatzkarte nennt Welt, Raum und gegenwärtigen Inhalt einer sichtbar gelisteten, noch ungeöffneten Truhe. Sie bevorzugt den aktuellen Raum und sucht danach im selben Tagebuchkapitel. Ob ein bestimmter Laufweg gerade zugänglich ist, hängt von der laufenden Geschichte ab.

## Originaldaten

Die Steam-EXE hat SHA-256 `9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed`. Alle Adressen sind RVAs relativ zum geladenen Image. Die Tabelle `trsr` in `03system.bin` enthält 430 Zeilen mit je 12 Bytes, davon 317 physische Fundorte und 113 Eventbelohnungen. Die physischen Truhen belegen 317 verschiedene Bits aus dem Bereich 1 bis 411. Jede Kombination aus Welt, Raum und Truhennummer im Raum ist eindeutig. Alle 113 Eventzeilen haben den Bitindex 0.

| Funktion | Nachvollziehbare Entscheidung |
| --- | --- |
| `3F4C30`, `3A1AF0`, `3A1980` | Bindung der Originaltabelle an `[2A0F7A0]` und Iteration über die Zeilen. Der Header enthält Version 3 und Anzahl 430 als zwei 16-Bit-Zahlen. |
| `3A19C0` | Die Truhenaktion findet die Zeile über physische Welt, Raum und Truhennummer. |
| `4025C0` → `3A1E80` → `3A1B60` | Die gewöhnliche Aktion vergibt die laufende Item-ID. Bei einem Bitindex größer null setzt der Code ab `3A1C1B` das entsprechende Flag ab `9ABC5C` (Spielstand + `23AC`). |
| `3A1EA0` | Liest genau dieses Bit. Ein leerer Eintrag oder Index 0 liefert falsch. |
| `3359A0`, `39A980`, `2F5DB0` | Jiminys Schatzliste akzeptiert Typ 0 und verlangt zunächst `(EventId & F7FF) != 0`. Danach genügt das eigene Storyflag oder das globale Flag `4837`. Für `FFFF` liefert die einzelne Storyabfrage falsch. |
| `2F23D0`, `336D50` | Weltkennungen werden auf Tagebuchkapitel abgebildet und dort gruppiert. Die internen Welten 1 und 6 teilen das Olympus-Kapitel. Die physische Zählung bleibt auf die aktive Welt begrenzt. |
| `335AA7`, `335AB5` | Der Builder schreibt die Gesamtwerte seiner gefilterten **weltübergreifenden** Liste in das temporäre Menüobjekt `[BEFB80]` bei +4336 und +4340. Derselbe Speicher wird auch für die Puzzleliste benutzt. |
| `34A520` | Eine gesonderte Fortschrittsprüfung verlangt die jeweiligen einzelnen Storyflags. Ihr Ergebnis entspricht bei globaler Freigabe nicht zwingend der Schatzliste. |

Die 12 Bytes der Tabelle sind `u16 Id, u16 ItemId, u8 Type, u8 World, u8 Room, u8 RoomSlot, u16 EventId, u16 OpenedBit`. Alle Ganzzahlen sind little-endian.

## Kontrollwerte

| Physische Welt | Physisch gesamt | Maximal im Tagebuch |
| --- | ---: | ---: |
| Twilight Town | 55 | 39 |
| Hollow Bastion / Radiant Garden | 46 | 46 |
| Das Schloss des Biestes | 21 | 21 |
| Arena des Olymps | 20 | 20 |
| Agrabah | 26 | 26 |
| Das Land der Drachen | 21 | 21 |
| Hundertmorgenwald | 20 | 20 |
| Das Geweihte Land | 25 | 25 |
| Schloss Disney | 8 | 8 |
| Fluss der Nostalgie | 7 | 7 |
| Halloween Town | 14 | 14 |
| Port Royal | 21 | 21 |
| Space Paranoids | 14 | 14 |
| Die Welt die niemals war | 19 | 19 |
| **Summe** | **317** | **301** |

In Twilight Town tragen 16 Truhen den Filterwert `0800`. Die übrigen 39 verteilen sich auf drei individuelle Storyflags mit 7, 15 und 17 Truhen. Das erste Bit im Land der Drachen gehört zur Truhe mit der lokalen Nummer 0 im Bambus-Hain. Im Original enthält sie einen Finstersplitter. Das englische Spiel zeigt „Bamboo Grove“ und „Dark Shard“.

Der Trainer vergleicht die physische Identität aller Zeilen, bevor er einen Ortsnamen veröffentlicht. Für einen reinen Item-Randomizer liest er die belegte Item-ID aus der aktuell geladenen Tabelle. Die Sprachressource deckt 533 ursprüngliche Gegenstands-IDs auf Deutsch und Englisch ab. Ein zusätzlicher Gegenstand mit gültiger ID bekommt eine numerische Bezeichnung. Verschobene Fundorte, ein unlesbarer Tabellenbereich sowie ein Wechsel von Spieler, Raum, Spielstand oder laufenden Daten während der Stichprobe blenden die Werte aus.

## Reproduzieren

`verify-treasure-code.py` liest die installierte EXE ohne Ausführung. Der Prüfer vergleicht zuerst den vollständigen SHA-256 und anschließend die 15 Bereiche in `treasure-ida-spans.json` mit der IDA-Analyse. Bestätigt wurden 1.094 Bytes. Fünf dieser Ausschnitte mit insgesamt 313 Bytes dienen außerdem dem nativen Laufzeitabgleich.

`verify-treasure-catalog.ps1` liest die Originalarchive unter `Image/dt` mit den lokalen OpenKH-Bibliotheken in `Modding/openkh`. Das Skript ermittelt zu allen 317 physischen Fundorten beide Sprachfassungen aus den Orts-, Tagebuch- und Gegenstandstabellen und gibt das Ergebnis als JSON aus. Das Ergebnis enthält die SHA-256-Prüfsummen für alle acht verwendeten Spieldateien. Mit dem optionalen Parameter `-NameResource` schreibt dasselbe Skript aus den Fundorten und dem vollständigen Itemverzeichnis die Beschriftungen für den Trainer. Beim Dekodieren werden 34 im Original gespeicherte Schriftbreitenanweisungen ausgeblendet. Alle 1.730 deutschen und englischen Beschriftungen wurden auf verbleibende Steuerzeichen geprüft.

```powershell
python .\verify-treasure-code.py "E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-\KINGDOM HEARTS II FINAL MIX.exe"
.\verify-treasure-catalog.ps1 -Game "E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-" | Set-Content .\treasure-catalog.json -Encoding utf8
```

Der native Test `TreasureProgressTests` umfasst 80 Prüfungen, darunter den Vergleich 55/39, Storyfreigaben, alle Weltgrenzen, ausgetauschte oder nur teilweise lesbare Tabellen und Veränderungen zwischen zwei Lesevorgängen. Die Beobachtung verwendet den gemeinsamen Rhythmus des Trainers von 100 ms im normalen Betrieb und liest keine Actor-Liste. Bei je 200 synthetischen Veröffentlichungen brauchte die vollständige Tabelle im Mittel 0,03837 ms mit leerem Tagebuch und 0,05628 ms bei globaler Freigabe. Der höchste Einzelwert dieser beiden Läufe lag bei 0,07800 ms. Eine unlesbare zweite Speicherseite führte im Mittel nach 0,00091 ms zum Abbruch. Diese Messungen stammen aus dem Testprozess.

Die Twitch-Suite hat die tatsächlichen deutschen und englischen Texte beider Tagebuchhinweise im Verlauf und in den Overlay-Ereignissen geprüft. Ein fertiges oder dauerhaft nicht lesbares Tagebuch führte zur simulierten Punkteerstattung. Alle 4.941 Prüfungen der Twitch-Suite waren erfolgreich. Beide Hinweise wurden auch für spielbare Roxas- und Micky-Szenen geprüft. Für diese Untersuchungen wurde weder ein Live-Spiel noch ein Twitch-Kanal bedient.

