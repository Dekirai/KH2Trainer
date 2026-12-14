# Zaubertabelle aus KH2 Final Mix für Steam

Stand 12. Dezember 2026. Diese Auswertung ordnet die 18 regulären Zauberstufen ihren Befehlen, Texten, Lernobjekten und 36 Weltvarianten zu. Die Daten stammen aus den Originalarchiven. Ein Spielstart ist für die Prüfung entbehrlich.

## Ergebnis

| Familie | Stufe 1, 2, 3 auf Deutsch | Stufe 1, 2, 3 auf Englisch | Item / Slot | Befehl 1, 2, 3 | MP laut Item |
| ---: | --- | --- | --- | --- | ---: |
| 0 | Feuer, Feura, Feuga | Fire, Fira, Firaga | 21 / 20 | 49, 119, 120 | 12 |
| 1 | Eis, Eisra, Eisga | Blizzard, Blizzara, Blizzaga | 22 / 21 | 51, 121, 122 | 15 |
| 2 | Blitz, Blitzra, Blitzga | Thunder, Thundara, Thundaga | 23 / 22 | 50, 123, 124 | 18 |
| 3 | Vita, Vitra, Vigra | Cure, Cura, Curaga | 24 / 23 | 52, 125, 126 | alle |
| 4 | Magnet, Magnera, Magnega | Magnet, Magnera, Magnega | 87 / 79 | 174, 175, 176 | 30 |
| 5 | Reflek, Reflera, Reflega | Reflect, Reflera, Reflega | 88 / 80 | 177, 178, 179 | 10 |

Alle drei Stufen einer Familie haben dasselbe Kostenfeld. Der deutsche Befehlsname „Reflek“ und der Itemname „Reflekt-Element“ sind im Original unterschiedlich geschrieben.

## Menü und Aufladung

Die Texte stammen aus `msg/gr/sys.bar` und `msg/us/sys.bar`. Zur Textsuche wird das Bit 0x8000 der codierten SYS-ID entfernt. Die generierte Tabelle behält die ursprüngliche ID. Die Anzeige entfernt Formatierung, vereinheitlicht Zwischenräume und ersetzt beim englischen Apostroph den Akut durch ein gerades Hochkomma.

- Das Elternkommando 2 trägt die SYS-ID 33249, „Magie“ bzw. „Magic“. Die Hilfeseite 22046 zeigt ein Dreiecks-Symbol und erklärt, dass die Aufladung für den einzelnen Zauber umgeschaltet wird.
- SYS 7672 und 7673 heißen „MP aufladen“ und „MP nicht aufladen“, englisch „MP Charge“ und „Don't MP Charge“. SYS 7674 beschreibt die Aufladung nach Verbrauch der restlichen MP. Laut SYS 7675 verhindert die deaktivierte Option den Einsatz bei zu wenig MP.
- Bei Item 24 zeigt SYS 1595 (codiert 34363) in beiden Sprachen den Verbrauch aller MP an. Das Kostenbyte 255 kennzeichnet diesen Sonderfall. Die übrigen fünf Itemtexte nennen genau den jeweiligen Zahlenwert der CMD-Tabelle.
- Der Vergleich in RVA 0x401D60 verwendet für den MP-Mangel ein striktes Kleiner-als. RVA 0x3C5940 liefert für 255 den Sonderwert 2 und fragt sonst das invertierte Familienbit ab. Setter und Rücksetzung liegen bei 0x3C5C50 und 0x3C5CC0, der zugehörige Menüpfad bei 0x35C5E0. Eine laufende Aufladung prüft 0x3C1D10. Diese Daten allein belegen weder die Ausführbarkeit in einer konkreten Situation noch eine tatsächlich erfolgte MP-Abbuchung.

## Herkunft und Abgleich

Die beiden Systemdateien und beide SYS-Archive kommen aus `kh2_first.hed`. Alle 36 Zauberarchive liegen in `kh2_fifth.hed`. Der Prüfer liest die zugehörigen PKG-Einträge über den MD5-Wert des internen Pfades und verwendet die Originaldaten aus OpenKh.Egs. Er kontrolliert die Tabellen mit OpenKh.Kh2 und liest die entscheidenden Felder zusätzlich direkt aus den Bytes. Alle Tabellenoffsets in der folgenden Liste sind dezimal, ab Beginn der jeweiligen Zeile. Die Tabellen haben jeweils acht Byte Kopf.

1. `03system.bin/item` Version 6 enthält 535 Objekte. Genau sechs tragen Typ 18. Die Zeilen 142 bis 147 mit 24 Byte Länge liefern ID (+0), Typ (+2), Familie (+4), Name (+8), Beschreibung (+10), Basisbefehl (+16) und Slot (+18). RVA 0x3C4720 liest den Bestand über den Slot an Save + 0x3580.
2. `00battle.bin/magc` Version 1 enthält 36 Zeilen à 56 Byte. Familie, Stufe und Welt liegen bei +0, +1 und +2. Es folgen der Pfad bei +4, Item und Befehl bei +36 und +38 sowie Bewegungsfelder für Boden, Abschluss und Luft bei +40, +44 und +48. 65535 bei +44 bedeutet bei Vita und Magnet, dass kein gesondertes Abschlussfeld genutzt wird.
3. RVA 0x3C5DC0 nimmt pro Familie die letzte zum Bestand passende Zeile für Welt 0 oder die aktuelle Welt. Pro Stufe steht Welt 0 vor Welt 10. Das ergibt bei Welt 10 „Das Geweihte Land“ bzw. „Pride Lands“ (SYS 539) und für alle anderen Welten den Standarddatensatz. Ein fehlender Bestand hat keine Stufe. Die Auswahl der Weltindizes in `MagicSpell.Variant` setzt bereits einen gewählten Zauber voraus.
4. `03system.bin/cmd` Version 2 enthält 751 Zeilen à 48 Byte. Die 19 Einträge der Ausführungsart 2 sind das Menü und die 18 eindeutigen Zauberbefehle. Die Prüfung umfasst ID (+0), Art (+2), Familie (+4), Text-ID (+8), Flags (+12), Kostenbyte (+28), Formmaske (+44) und Gruppe (+46). 0x3C5900 liest die aktive Befehlsnummer, 0x3B68B0 löst über die Familie auf. 0x3B6CB0 berücksichtigt die Formmaske 0xFD4A des Menüs. Die einzelnen Befehle tragen jeweils Maske 0.
5. `03system.bin/pref/magi` umfasst 3.124 Byte, 36 Offsetplätze und 24 belegte Datensätze zu je 124 Byte. Die belegten Indizes sind 0–5, 10–15, 20–25 und 30–35. 0x3C5170 zieht für Bewegungsparameter die Stufe und einen möglichen Bodenabschluss heran. Aus den Parameterwerten leitet diese Tabelle keine Wirkungen ab.

Die Datei `spells.json` enthält die Zeilenindizes und SHA-256-Prüfsummen der 36 .mag-Dateien und ihrer drei BAR-Einträge. Bei Feuer, Eis, Blitz und Magnet sind Standard- und Welt-10-Dateien auf jeder Stufe bytegleich. Bei Vita und Reflek weicht pro Stufe der PAX-Eintrag ab. Bei allen 18 Paaren sind die jeweils korrespondierenden beiden BDX-Einträge gleich. Das belegt keine identische Spielwirkung, da sich bereits die MAGC-Bewegungsfelder je nach Welt unterscheiden.

## Reproduzieren

Am Trainer-Stamm mit PowerShell 7.7 und OpenKh 25.08.26 ausführen. Die Variable `$game` bezeichnet den Installationsordner mit der Original-EXE und `Image/dt`.

```powershell
.\docs\research\magic-data-20261212\verify.ps1 -Game $game
```

Der Standardsuchpfad für OpenKh ist `Modding/openkh` unterhalb der Spielinstallation. Optional lässt sich mit `-OpenKh` ein anderer Ordner angeben. Ohne `-Generate` prüft das Skript ausschließlich lesend die Originaldaten, die SHA-256-Werte der EXE und der zwölf in `observed-spans.json` erfassten IDA-Bereiche sowie die exakte Übereinstimmung der beiden erzeugten Dateien nach Vereinheitlichung der Zeilenenden. Mit `-Generate` schreibt es `src/KH2Trainer.Core/MagicCatalog.cs` und `docs/research/magic-data-20261212/spells.json` neu. Über `-Trainer` kann ein separater Zielstamm mit diesen beiden vorhandenen Unterordnern gewählt werden. Es werden keine vollständigen Spielarchive abgelegt.

In einer unabhängigen Zielkopie stimmten beide neu erzeugten Dateien bytegenau mit der ersten Auswertung überein. Je eine Einzelbyteänderung in der C#- und der JSON-Datei führte wie erwartet zur Ablehnung. Ein separater .NET-8-Test auf Basis von Core 0.12.41 prüfte alle 18 Zauber in beiden Sprachen, alle 4.608 Kombinationen aus Stufe und Weltbyte, die Menütexte und 19 ungültige Aufrufe. Es gab keinen Test im laufenden Spiel.
