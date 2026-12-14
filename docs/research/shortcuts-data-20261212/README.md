# Kurzbefehle und Limit-Form in KH2 Final Mix für Steam

Stand 12. Dezember 2026. Der Katalog ordnet die vier gespeicherten Plätze ihren möglichen Menübefehlen und der ersatzweisen Limit-Belegung zu. Er enthält 26 mögliche Speicherwerte und vier zusätzliche Limit-Befehle für die Vorschau. Die Live-Prüfung, ob ein Zauber erlernt oder ein Item ausgerüstet ist, erfolgt außerhalb dieses Katalogs.

## Reihenfolge

| Platz | Index im Katalog | Offset im Spielstand | Logische Maske | Befehl | Deutsch | Englisch | MP-Feld |
| ---: | ---: | --- | --- | ---: | --- | --- | ---: |
| 1 | 0 | 0x36F8 | 0x01000000 | 698 | Limitklatsche | Sonic Rave | 60 |
| 2 | 1 | 0x36FA | 0x02000000 | 701 | Amok-Arkana | Last Arcanum | 75 |
| 3 | 2 | 0x36FC | 0x04000000 | 704 | Tontaube | Strike Raid | 65 |
| 4 | 3 | 0x36FE | 0x08000000 | 683 | Ragnarök | Infinity | 80 |

Bei Form 3 ersetzt die aktive Liste einen leeren Platz oder einen Zauber durch das Limit derselben Zeile. Items behalten ihren Befehl. Die Berechnung in `ShortcutCatalog.Effective` verändert den gespeicherten Wert nicht. Die MP-Spalte zeigt das ursprüngliche Kostenfeld aus CMD. Bei der Ausführung können andere Kosten gelten, unter anderem über RVA 0x3D88E0 und 0x3A39B0.

## Gespeicherte Auswahlen

| Item-ID | CMD | Deutsch | Englisch |
| ---: | ---: | --- | --- |
| 1 | 23 | Potion | Potion |
| 2 | 20 | Hi-Potion | Hi-Potion |
| 3 | 21 | Äther | Ether |
| 4 | 22 | Elixier | Elixir |
| 5 | 242 | Mega-Potion | Mega-Potion |
| 6 | 243 | Mega-Äther | Mega-Ether |
| 7 | 244 | Final-Elixier | Megalixir |

- Entfernen speichert Befehl 0. Die Originalbezeichnung in SYS 33247 ist in beiden Sprachen ein Bindestrich, im Trainer heißen die Optionen „Leer“ und „Empty“. Die Menütexte SYS 7671 und 15241 bestätigen Entfernen und Anpassung der Kurzbefehle.
- Von den 535 Zeilen in `03system.bin/item` haben genau sieben Typ 0 und sechs Typ 18. Bei Typ 0 ist +16 der Befehl. Das reguläre Elixier trägt dort 22. Die Alternative 554 verweist ebenfalls auf das Item 4, gehört aber nicht zu dieser Auswahl.
- Bei Typ 18 führt die Familie bei +4 zur aktiven Stufe. Die sechs Familien besitzen je drei mögliche Befehle. Die 18 Einträge übernehmen Namen, Kosten, Item, Familie und Stufe direkt aus [MagicCatalog](../magic-data-20261212/README.md). Der Prüfer gleicht zusätzlich alle 36 Weltzeilen von `00battle.bin/magc` ab. Auch Vita mit Kostenbyte 255 bleibt so als Sonderfall erkennbar.
- `IsAssignable` prüft die Menge der grundsätzlich speicherbaren Befehle. `Find` umfasst außerdem die vier Limit-Befehle. Die Eingabe eines Limits als gespeicherte Belegung führt zur Ablehnung.

## Belege aus IDA und den Archiven

Alle Codeadressen sind RVAs, weitere Zeilenoffsets dezimal. Die SHA-256-Werte der untersuchten 34 Codebereiche und beider Tabellen stehen in `observed-spans.json`.

1. 0x35C6A0 weist einen 16-Bit-Befehl über die Menüauswahl zu. Der Viererblock liegt an 0x9ACFA8 bis einschließlich 0x9ACFAF. 0x35B440 durchsucht diesen Block. 0x3C41C0 unterscheidet Verbrauchsgegenstände und Magie. 0x3F2290 und 0x3F27D0 passen gespeicherte Zauber an die aktuelle Stufe an. Eine freie erste Belegung ist unter 0x3C3FE0 für Magie und 0x3C47A0 für Items erkennbar.
2. 0x3F29E0 prüft für Befehle der Ausführungsart 3 die ausgerüsteten Items über 0x3D74C0. Der Beutelbestand allein erlaubt keine Aussage über die Nutzbarkeit. Für die übrigen Kurzbefehle wird bei Form 3 die Tabelle an 0x5C9678 benutzt. Ihre vier Werte sind vorzeichenlose 16-Bit-Zahlen in Little-Endian-Reihenfolge.
3. Der Aufbau der aktiven Liste führt über 0x3B11D0, 0x3B0F20 und 0x402130. Bei keinem der 30 Befehle greifen die hier geprüften Sonderbedingungen für Befehl 81 oder Byte +7 gleich 1. `03system.bin/cmd` hat 751 Zeilen à 48 Byte. `shortcuts.json` enthält für jede relevante Zeile Index, Nummer, Ausführungsart, Argument, Kostenbyte, SYS-ID sowie beide Texte.
4. 0x3F2470 prüft die Anforderung der Kurzbefehlsliste. 0x3B1F30 wählt Liste 5 und 0x3B11E0 liest anhand der Platznummer die vier 64-Bit-Eingabemasken an 0x5C4EE0. Der Katalog hält die logischen Masken getrennt von physischen Tasten.
5. Die Suche in 32.511 Meldungen aus 44 englischen und deutschen Spracharchiven ergab zwei relevante Tutorials. `msg/{us,gr}/hb.bar` Nummer 17624 nennt das dynamische L1-Symbol für Magie-Kurzbefehle. `msg/{us,gr}/tt.bar` Nummer 16130 kombiniert das dynamische L1- mit dem Kreuzsymbol als Itembeispiel. Die deutsche Fassung nennt dies ausdrücklich ein Beispiel. Eine vollständige Reihenfolge der vier physischen Tasten ist aus diesen Texten allein nicht ableitbar.

## Reproduzieren

Vom Stamm des Trainers aus mit PowerShell 7.7 und OpenKh 25.08.26. Die Variable `$game` bezeichnet den Steam-Spielordner mit der Original-EXE und `Image/dt`.

```powershell
.\docs\research\shortcuts-data-20261212\verify.ps1 -Game $game
.\docs\research\shortcuts-data-20261212\verify.ps1 -Game $game -Search
```

Der erste Aufruf vergleicht die EXE, alle angegebenen IDA-Bereiche, die Originaltabellen, die relevanten Spracharchive, die Katalogeinträge und den erzeugten Nachweis. Die Originaldaten werden direkt aus HED/PKG gelesen. Der zweite Aufruf durchsucht zusätzlich alle passenden deutschen und englischen Spracharchive aus OpenKh `resources/kh2idx.txt` und protokolliert Treffer als Archivname, Meldungsnummer und Symbolfolge. Der Ordner `Modding/openkh` unterhalb der Spielinstallation kann mit `-OpenKh` ersetzt werden. `-Trainer` legt eine alternative Trainerkopie fest, `-MagicSource` optional die ursprüngliche Datei `MagicCatalog.cs`. Mit `-Generate` wird nur `shortcuts.json` neu erzeugt.

Eine separate Erzeugung ergab eine identische Nachweisdatei. Gezielte Einzelbyteänderungen an den Itemnamen, am Magiekatalog und an der JSON-Datei erkannte der Prüfer jeweils. Die acht isolierten .NET-8-Testgruppen in `ShortcutCatalogTests.Run` prüfen unter anderem alle 65.536 möglichen Befehlswerte, 208 Kombinationen aus Platz, Belegung und Limit-Status, beide Sprachen und ungültige Argumente. Der Katalogtest verwendet keine laufende Spielinstanz.

## Auswertung einer Trainer-Momentaufnahme

`ShortcutLoadout` setzt einen gültigen, frischen Magiestand voraus. Die niedrigen Bits gehören jeweils zum ersten Platz oder Item. Alle Werte bleiben auch bei Übertragung als Double ganzzahlig darstellbar.

| Datenfeld | Inhalt |
| ---: | --- |
| 667 und 668 | Je vier 10-Bit-Befehle, gespeichert und für die aktuelle Form aufgelöst |
| 669 | Sieben 4-Bit-Mengen aus den ausgerüsteten Slots und die Kapazität in Bit 28 bis 31 |
| 670 | Sieben 7-Bit-Beutelmengen, jeweils höchstens 99 |
| 671 | Optional vier Statusbytes aus der aktiven Befehlsliste |
| 673 | Optionale 52-Bit-Freigabe zum Bearbeiten |
| 674 | Modus in Bit 0 und 1, erster und zweiter Index in 2–3 und 4–5, Wirksamkeit in 6 und Herkunft in 8–9 |
| 675 bis 678 | Besitzerkennung und Instanz der Bridge, jeweils niederwertige vor höherwertiger 32-Bit-Hälfte |
| 679 | Optionales 52-Bit-Angebot für eine neue Runde bei inaktiver Runde |

Ein gültiger Speicherwert für Magie muss der tatsächlich erlernten Stufe entsprechen. Die ausgerüstete Menge darf die jeweilige Kapazität von höchstens acht nicht überschreiten. Bei einer Abweichung zwischen berechnetem und veröffentlichtem Befehl wird die gesamte Auswahl verworfen. Solange die Statusliste fehlt, bleibt die Ansicht lesbar, ohne Kandidaten für Aktionen zu melden.

Eine belegte Zeile mit Prüfstatus 0 bis 3 zählt als Kandidat, falls ein zugehöriges Item auch ausgerüstet ist. Gerade Mega-Items können ohne ausgerüstetes Exemplar im Untermenü vorübergehend Status 1 oder 5 annehmen. Ein Tauschpaar braucht zwei nutzbare, verschiedene Befehle. Die Menge der zulässigen Paare sagt allein noch nichts über die aktuelle Spielsteuerung oder die Erteilung eines Tickets aus.

`ShortcutRoundSnapshot` hält die Information über eine bestehende Runde auch im Menü verfügbar, solange die Bridge aktuell publiziert. Bei einer manuellen Runde ist die Besitzerkennung null, bei Twitch ungleich null. Eine ungültige oder fehlende Startfreigabe führt zum Ticketwert null. Sie löscht keine gültige Identität.

Der isolierte .NET-8-Lauf auf dem Basisstand 0.12.42 mit den ergänzten Klassen und Tests ergab 6.277 bestandene Prüfungen. Die 28 neuen Prüfgruppen umfassen neben den Katalogtests 728 Varianten für sieben Formen, 4.096 Stufenkombinationen, 2.401 Statuskombinationen und 2.048 Kombinationen aus Rundenkennung und Besitzer. Hinzu kamen simulierte beschädigte und veraltete Daten, Rollenwechsel, fehlende Menüzustände und der Überlauf des Millisekundenzählers.
