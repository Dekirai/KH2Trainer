# Soras Level-Fähigkeiten

Unter **Progression → EXP & Munny → Sora's level abilities** lassen sich die drei Pfade vergleichen. Im Feld zeigt die erste Zeile Soras tatsächlichen Pfad. Die Auswahl darunter filtert ausschließlich die Vorschau. Die EXP-Werte sind Gesamtstände bei Erreichen der jeweiligen Stufe. Die Liste enthält 23 Lernstufen mit je drei Spalten. Auf Stufe 7 bei 620 EXP lernt Sora mit Schwert Combo-Boost, mit Schild Item-Boost und mit Stab Erfahrungs-Boost. Auf Stufe 99 endet die Liste bei 2.875.578 EXP.

Für das Twitch-Reward **Nächste Level-Ability** (`next-ability`, 300 Punkte) zählt der beobachtete Pfad. Das Overlay nennt die nächste Fähigkeit, Stufe sowie fehlende und gesamte EXP. Auf Stufe 99 gehen die Punkte zurück. Bei fehlenden Daten wartet das Reward bis zu 15 Sekunden auf eine aktuelle Beobachtung.

## Belege aus der Steam-Fassung

Die IDA-Analyse der Funktion ab VA `0x1403ECF30` zeigt folgende Abfolge.

- Bei `0x1403ED007` wird die Schwelle der alten Stufe mit den gemeinsamen EXP an `0x1409ACF90` verglichen. Erst dann erhöht `0x1403ED017` das Byte des Charakterdatensatzes bei Offset 15.
- `0x1403ED044` liest den Pfad bei Offset 14 desselben Datensatzes in R9D. Bei `0x1403ED073` erhält die Belohnungsroutine den neuen Zeiger auf die Levelzeile und diesen Pfad.
- `0x1403ED802` übernimmt den Index in R15. `0x1403ED8DD` liest eine 16-Bit-ID bei Zeilenoffset `8 + 2 * Pfad`. Der Aufruf bei `0x1403ED8EE` vergibt eine von null verschiedene ID.
- Im Originalblock `00battle.bin/lvup` adressiert das Wort-Offset an Position 12 Soras 99 Zeilen zu 16 Bytes. Der unabhängige OpenKh-Leser identifiziert die drei Spalten als Sword, Shield und Staff. Namen stammen aus `03system.bin/item` und `msg/{us,gr}/sys.bar`.

Slot 47 ist rein lesend. Er verlangt Sora mit passendem Feldobjekt, Rückverweis, Spielstand und Stufe. Alle 99 EXP-Schwellen und die Fähigkeiten der drei Pfade müssen der Originaltabelle entsprechen. Die Oberfläche verknüpft die Slots 40, 47 und 81 aus derselben höchstens eine Sekunde alten Veröffentlichung. Bei widersprüchlichen EXP, Rollenwechsel oder geänderten Tabellen bleibt die Originalvorschau verfügbar. Sie zeigt dann keinen persönlichen Fortschritt. Der Stufenvergleich belegt keine tatsächlich ausgerüsteten Fähigkeiten.

## Reproduzieren

In PowerShell 7.4 oder neuer im Trainer-Quellverzeichnis ausführen. Die OpenKh-DLLs werden standardmäßig unter `Modding/openkh` im Spielordner gesucht. Bei Bedarf `-OpenKh` mit einem anderen Ordner angeben.

```powershell
pwsh -File docs/research/level-routes-20261212/verify.ps1 -Game 'E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-'
```

Der Prüfer liest die unveränderte Spiel-EXE und die lokalen HED/PKG-Archive. Er kontrolliert die SHA-256-Hashes der EXE und der Leveltabelle, die fünf Instruktionsbereiche und beide generierten Dateien. Nur der optionale Schalter `-Generate` schreibt die zwei Quelldateien neu. Native Tests, Twitch-Prüfungen mit Testdaten und die WPF-Prüfungen ohne sichtbares Fenster decken das Verhalten ab. Ein Test im laufenden Spiel oder mit einem echten Twitch-Konto steht aus.
