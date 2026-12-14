# Gleiter im Vorwärtsschritt

Die Vergleichsansicht verwendet den Rechenweg für einen einzelnen Vorwärtsschritt. Höhe und Tempo stammen aus den beiden Reglern. Die Berechnung verwendet die unveränderten fünf Zeilen aus `03system.bin/pref/fmab` und benötigt keinen Spielprozess. Die Ergebnisse sind Momentwerte vor der letzten Zeitskalierung. Sie sagen keine Flugstrecke oder verbleibende Zeit voraus.

## IDA-Befund

Alle genannten Adressen sind RVAs der geprüften Steam-Version. Die Bytepositionen innerhalb der Datenstrukturen sind dezimal.

- 0x3A9AE0 und 0x3A81F0 holen über 0x401680 den Rang mit Index 3. Nach weiteren Bedingungen verlangt die Startabfrage eine nichtnegative Höhendifferenz über dem Wert an +52. Die Routine legt den Zeiger auf die gewählte FMAB-Zeile bei Akteur +264 ab. 0x3B87E0 und 0x3B5B40 liefern die beiden Höhenbezüge. Die erste Routine kann die Umgebung abfragen und einen Zwischenspeicher im Akteur aktualisieren. Der Trainer ruft sie nicht auf.
- 0x4235B0 und 0x423840 prüfen für die Fortsetzung unter anderem, ob die Differenz kleiner als das Feld +56 ist. Bei Gleichheit reicht diese Bedingung allein zum Abbruch nicht aus. Die Regler bilden lediglich die beiden Höhenvergleiche nach.
- 0x423920 bestimmt über 0x140F50 die Länge des dreidimensionalen Bewegungsvektors ab Akteur +32. Dieser Betrag ist die Eingangsgröße des Tempo-Reglers. 0x423964 liest +48, 0x42398E bis 0x4239A3 berechnen den Anteil des alten Tempos und den Anteil des Zielwerts an +32. 0x3B56E0 liefert die Richtung. Der Trainer zeigt nur den Skalar vor der Richtungsanwendung.
- 0x4237A0 bildet den positiven Überschuss der Höhendifferenz über Feld +40, multipliziert ihn mit +36 und begrenzt das Ergebnis auf +44. 0x423920 ruft diese Funktion bei 0x4239EC auf. Der separate Pfad ohne Vorwärtseingabe bei 0x423650 verwendet eine abweichende Dämpfung und wird nicht simuliert.
- 0x423B90 kopiert das Feld +60 der Zeile nach Akteur +308. Dieses Feld geht nicht in die beiden angezeigten Skalare ein.

Für die folgenden Formeln steht `F` für einen Float32-Wert der jeweiligen Zeile. Die Berechnung nimmt keine Umrechnung in Sekunden oder Meter vor.

```text
Startschwelle überschritten = Höhe > F[52]
Abbruchschwelle unterschritten = Höhe < F[56]
Tempo danach = (1 − F[48]) × F[32] + Tempo × F[48]
Sinkwert = min(max(Höhe − F[40], 0) × F[36], F[44])
```

Zum Beispiel liefert Stufe 1 bei Höhe 100 und Tempo 12 den Wert 12,36 und einen Sinkwert von 1,5. In der Sonderstufe ergeben sich 13,04 und 0. Das Spiel skaliert den tatsächlichen Bewegungsvektor anschließend mit seinem Zeitschritt.

## Reproduktion

Vom entpackten Quellverzeichnis aus laufen die folgenden Prüfungen mit PowerShell 7, Python 3 und den OpenKh-Assemblies der Installation.

```powershell
pwsh -NoProfile -File docs/research/movement-data-20261212/verify.ps1 -Game $Game
python -B docs/research/glide-20261212/verify.py "$Game"
```

Die erste Prüfung liest das Originalarchiv. Die zweite prüft die SHA-256 der EXE, 14 IDA-Bereiche, die relevanten Vergleiche, Aufrufe und Rechenoperationen sowie den gesamten rekonstruierten FMAB-Inhalt. Sie berechnet 135 Kontrollwerte in einfacher Genauigkeit. Die Core-Tests prüfen 162.405 Kombinationen der beiden Regler und zusätzliche Grenzfälle. Ein Test im laufenden Spiel steht aus.
