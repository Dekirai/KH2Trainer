# Kämpfe mit Micky-Rettung in KH2 Final Mix

In der untersuchten Steam-Fassung 1.0.0.2 besitzen elf benannte Missionen die Freigabe für Mickys Rettung. Das Spiel prüft diese Freigabe bei der ersten Game-Over-Entscheidung vom Typ 0. Anschließend prüft es die Gruppe und die vom bisherigen Rettungszähler abhängige Zufallsschwelle. Die Tabelle beschreibt die Freigabe der Originalmission. Die aktuelle Auswahl im laufenden Spiel kann davon abhängen, welche Mission das Raumprogramm tatsächlich geladen hat.

| Missions-ID | Kampf | Raum | Missionsdatei |
|---:|---|---|---|
| 21 | Torwächter und Brabbelbalg | Kellergewölbe | `BB11_MS102` |
| 22 | Dunkeltroll | Ballsaal | `BB05_MS104B` |
| 24 | Sturmreiter | Der Kaiserliche Platz | `MU08_MS204` |
| 68 | Vulkanlord und Blizzardlord | Palastplatz | `AL03_MS103` |
| 71 | Kettenbalg | Ballsaal | `BB05_MS104A` |
| 74 | Zerberus | Höhle der Toten: Eingang | `HE07_MS103` |
| 93 | Shan-Yu | Palasttor | `MU09_MS108` |
| 153 | Xaldin | Brücke | `BB15_MS203` |
| 227 | Die Hydra | Heroen-Platz | `HE18_MS108` |
| 270 | Xemnas | Die Welt des Nichts | `EH24_MS110` |
| 300 | Sensenmeister | Die Black Pearl | `CA18_MS202` |

Die Grundlage sind 303 Missionsdeskriptoren je Sprachfassung für Deutsch, Englisch, Französisch, Italienisch und Spanisch. Die Dateinamen stammen aus der lokalen Extraktion. Das Prüfskript liest die Inhalte über deren Namenshash aus den installierten HED/PKG-Originalpaketen. Das Missions-Freigabefeld und die ID stimmen für alle 1.515 Deskriptoren über die fünf Sprachen überein. Jede der elf IDs gehört in diesem Bestand eindeutig zur aufgeführten Datei.

Pro Sprache wurden in 289 Raumdateien 749 Gebietsskripte mit 5.535 Programmen erfolgreich gelesen. Einschließlich verschachtelter Bedingungen enthalten sie je 477 Missions-Ladebefehle. In allen fünf Sprachfassungen stimmen Missionsname, numerische ID, Raum, Skript, Programm und Zweig dieser Befehle überein. Insgesamt 13 Programme verweisen auf die elf freigegebenen Missionen. Dunkeltroll sowie Torwächter und Brabbelbalg haben jeweils zwei Programme. Auf die elf Missionen verweisen ausschließlich Befehle der obersten Programmebene.

Die Spieltexte benennen Xaldin, Xemnas, Zerberus, die Hydra und Shan-Yu direkt im Missionsziel. Allgemeine Anweisungen wie „Besiege den Herzlosen!“ lassen den Gegner offen. Für die Namen haben wir die im jeweiligen Programm platzierten Objekt-IDs, Modellnamen, gleichnamigen Journalmodelle einschließlich der Variante mit der Endung `_GM`, Journal-Titelnummern und Originaltexte in Deutsch und Englisch abgeglichen. Die Raumbezeichnungen stammen aus der Platz- und Systemtabelle der jeweiligen Sprache. Für Xemnas identifiziert das Missionsziel den Gegner, eine bestimmte Kampfform ist daraus allein nicht ableitbar.

Die in IDA untersuchte Routine bei RVA `3A4550` wählt den ersten BAR-Eintrag vom Typ 2. `3F0040` liefert den Datenzeiger. `3A3BD0` prüft Bit 9 im 16-Bit-Feld bei Offset 4 des aktiven Deskriptors. Ein fehlendes Missionsobjekt ergibt keine Freigabe. Bei der anfänglichen Rettungsentscheidung verwendet `3FC7A0` diesen Getter. Die spätere Funktion `3FCE10` prüft die Gruppe und würfelt erneut, ohne selbst denselben Missionsgetter aufzurufen. Die statische Zuordnung erfasst die ausdrücklichen Missions-Ladebefehle der untersuchten Gebietsskripte. Speicheränderungen durch Mods und den konkreten Ablauf einer Live-Rettung haben wir nicht gemessen.

Die [Kurzliste für den Trainer](mickey-rescue-labels.json) enthält deutsche und englische Anzeigenamen, Raum, Missions-ID, Meldungs-ID und Programmnummern. Die [ausführlichen Belege](mickey-rescue-missions.json) enthalten unter anderem die Hashes der Missionsdateien, Lokalisierungsquellen und platzierten Modelle. Mit [verify-rescue-missions.ps1](verify-rescue-missions.ps1) lassen sich die Daten erneut aus der Installation auslesen. [check-rescue-catalog.py](check-rescue-catalog.py) prüft die Zuordnung und fünf native Bytebereiche an der originalen EXE.

```powershell
./verify-rescue-missions.ps1 -Game $Game > mickey-rescue-missions.json
python check-rescue-catalog.py --exe (Join-Path $Game 'KINGDOM HEARTS II FINAL MIX.exe') --emit-short mickey-rescue-labels.json
```
