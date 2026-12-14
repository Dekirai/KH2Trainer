# Die Bewegungstabelle der fünf Growth-Abilities

Die Steam-Fassung enthält die fünf Stufen in `03system.bin`, im verschachtelten Archiv `pref`, unter dem Namen `fmab`. Jede Stufe umfasst 17 Werte. **MAX ist die vierte Zeile.** Die fünfte Zeile wird in einem Sonderzustand angesprochen. Es gibt dafür keinen gewöhnlichen Ability-Eintrag. Stufe null hat keine eigene FMAB-Zeile.

## Geprüfte Zuordnung

Die Bezeichnungen stammen aus den englischen und deutschen SYS-Archiven. Die [20 Originaleinträge](abilities.json) enthalten die zugehörigen IDs, Bitnummern, AP-Kosten und Sprachtexte. Die Offsets in der Tabelle sind Dezimalwerte ab dem Beginn der jeweiligen FMAB-Zeile. Die Angaben zum Höhenparameter und zur Bewegung sind Eingabewerte für den Spielcode. Sie garantieren weder eine erreichte Höhe oder Reichweite noch eine feste Dauer in Sekunden.

| Gruppe | Deutsche und englische Bezeichnung | IDs | AP | Relevante Felder |
| --- | --- | --- | ---: | --- |
| 0 | Sportsfreund / High Jump | 94–97 | 2 | +0 liefert den Höhenparameter. In manchen Situationen verwendet der Akteur seinen Grundwert. |
| 1 | Sprint / Quick Run | 98–101 | 2 | +16 skaliert den Richtungsvektor. +20, +12 und +24 gelangen nach Akteur +264, +268 und +272. +28 setzt den Countdown. |
| 2 | Luftsprung / Aerial Dodge | 102–105 | 3 | +4 ist der Höhenparameter bei Bewegung 202. Bei positiver Vorwärtskomponente wird zusätzlich +8 übernommen. |
| 3 | Gleiter / Glide | 106–109 | 3 | +52 ist die Schwelle für eine geprüfte Höhendifferenz. Die Differenz muss größer sein. Die Routine speichert außerdem den Zeiger auf die gewählte Zeile. |
| 4 | Ausweichrolle / Dodge Roll | 564–567 | 3 | +64 setzt den Countdown bei Bewegung 209. |

## Vollständige Werte aus dem Archiv

Die [JSON-Datei](../../../src/KH2Trainer.Core/Data/MovementLevels.json) ist eine Matrix mit fünf Zeilen und 17 Spalten. Der Zugriff auf einen Wert mit dezimalem Byteoffset erfolgt über `[Stufe - 1][Offset / 4]`. Die folgende Tabelle ist zur besseren Lesbarkeit transponiert. Sie enthält auch Felder, für die diese Prüfung keine eigenständige spielerische Bedeutung festlegt.

| Offset | Stufe 1 | Stufe 2 | Stufe 3 | MAX | Sonderstufe 5 |
| ---: | ---: | ---: | ---: | ---: | ---: |
| +0 | 235 | 310 | 385 | 585 | 585 |
| +4 | 145 | 155 | 200 | 300 | 1700 |
| +8 | 18 | 24 | 30 | 36 | 36 |
| +12 | 14 | 18 | 40 | 40 | 40 |
| +16 | 30 | 34 | 38 | 38 | 38 |
| +20 | 0,94 | 0,95 | 0,96 | 0,98 | 0,98 |
| +24 | 0,93 | 0,93 | 0,93 | 0,93 | 0,93 |
| +28 | 0 | 8 | 12 | 16 | 40 |
| +32 | 16 | 20 | 24 | 32 | 64 |
| +36 | 0,015 | 0,015 | 0,015 | 0,01 | 0 |
| +40 | 0 | 30 | 30 | 30 | 30 |
| +44 | 3 | 2,5 | 2 | 1 | 0 |
| +48 | 0,91 | 0,93 | 0,95 | 0,97 | 0,98 |
| +52 | 60 | 60 | 60 | 60 | 20 |
| +56 | 10 | 10 | 10 | 10 | 10 |
| +60 | 0,05235988 | 0,05235988 | 0,05235988 | 0,05235988 | 0,05235988 |
| +64 | 10 | 16 | 24 | 32 | 36 |

## Was der Spielcode belegt

Die RVAs gelten für die x64-Steam-EXE mit SHA-256 `9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed`. Der Kontrolllauf vergleicht die [19 aus IDA dokumentierten Bereiche](observed-spans.json) mit dem Original. Zusätzlich prüft er die entscheidenden Maschinenbefehle und die Zieladressen der relativen Aufrufe.

* Ab `3E93CD` lädt die Initialisierung den Namen `fmab` aus `5C90D8`. Sie fordert BAR-Typ 2 an und speichert den Zeiger bei `3E941C` in `2AE5778`. Der Leser `3E92D0` zieht von der übergebenen Rangnummer eins ab und löst den zugehörigen relativen Zeilenoffset auf. Bei zu hoher Nummer oder einem fehlenden Offset fällt der Leser auf den ersten Eintrag zurück. Die beobachteten Verbraucher prüfen zuvor auf einen positiven Rang.
* Die 25 Bytes bei `5C9F00` gliedern sich in fünf Fünfergruppen. Nur die ersten vier Positionen jeder Gruppe haben eine Zuordnung zu den 171 Ability-Einträgen. Die letzte Position enthält jeweils Bitnummer null. Keiner der 171 Einträge verwendet diese Bitnummer. Die Suche bei `4014A0` und der Zugriff bei `401680` sind unterschiedliche Schritte. Der erste ermittelt den gespeicherten Rang. Der zweite kann unabhängig davon fünf liefern, wenn `3ABCD0` die Kombination Welt 18 und Raum 23 oder das gesetzte Bit `0x2000` bei `2A11400` feststellt.
* Die Leser für Sportsfreund bei `3B5A0E` und `3B5A8E` greifen auf +0 zu. Luftsprung liest nach dem Aufruf bei `3CBA5A` die Felder +8 und +4. Die Schwellenvergleiche für Gleiter stehen bei `3A9B7D` und `3A8352`. Die drei Sprintpfade holen ihre FMAB-Zeile bei `3A973D`, `3A9868` und `3A8527`.
* Die direkte Assemblerprüfung ist bei Sprint und Ausweichrolle entscheidend. Beim Sprint laden `3A97E8`, `3A9912` und `3A85CF` das Feld +28 mit `movss xmm1,[rsi+1Ch]`. Bei der Ausweichrolle laden `3A9AB7` und `3A848D` das Feld +64 mit `movss xmm1,[rax+40h]`. Zwei dieser Pfade teilen sich den Aufruf bei `3A8495`. Der gemeinsame Empfänger `3D7E40` schreibt den Wert mit `movss [rcx+0D70h],xmm1` in den Akteur bei +3440. Eine unvollständig rekonstruierte Funktionssignatur im Pseudocode kann das Float-Argument verbergen.
* Solange der Wert positiv ist, ziehen die Sequenzen bei `3D4CE9` und `3D68D9` den Wert aus `717480` ab. Dasselbe Muster enthält `3D7440`. Die Abfragen `3D5310` und `3D65A0` liefern unter anderem bei positivem Zähler wahr. Diese Beobachtung belegt einen Countdown. Die Dauer einer vollständigen Unverwundbarkeit lässt sich daraus allein nicht bestimmen.

## Unabhängige Reproduktion

Mit PowerShell 7 im Trainer-Ordner ausführen. `$Game` bezeichnet den Steam-Spielordner. OpenKh wird unter `Modding/openkh` gesucht. Alternativ kann man `-OpenKh` übergeben.

```powershell
& .\docs\research\movement-data-20261212\verify.ps1 -Game $Game
```

Der [Prüfer](verify.ps1) öffnet HED und PKG direkt und liest die Originaldaten. Er kontrolliert die innere BAR-Struktur zusätzlich anhand der unverarbeiteten Verzeichnisbytes. Im 7.372 Byte großen Archiv `pref` beginnt `fmab` bei Offset 1.496 und umfasst genau 364 Bytes. Der Header enthält die Anzahl 5 und die relativen Offsets 24, 92, 160, 228 und 296. Die Zeilen haben jeweils 68 Bytes. SHA-256 des FMAB-Inhalts ist `271f672628317001f5900926caeee54512d81f5fe161084d85491f8aafcd343e`.

Ohne Schalter arbeitet die Prüfung nur lesend. Mit `-Generate` erzeugt sie die JSON-Matrix, die [native Bytefolge mit Header](../../../src/KH2Trainer.Bridge/MovementTable.inl) und die zweisprachige Ability-Liste neu. Die Prüfung rekonstruiert alle 85 Float32-Bitmuster aus der JSON-Ausgabe. Ein unabhängiger Kontrolllauf erzeugte alle drei Dateien mit identischen Hashes in einem leeren Ausgabeordner. Eine Änderung eines einzelnen Bytes wurde bei jeder der drei Dateien zurückgewiesen. Die Kontrolle nutzte die Originalarchive, die ausführbare Datei und eine eigene IDA-Kopie. Ein Laufzeittest im Spiel fand nicht statt.
