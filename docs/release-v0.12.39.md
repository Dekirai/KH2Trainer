# KH2 Trainer 0.12.39

Zwei neue Ansichten und zwei Twitch-Rewards ergänzen den Trainer. Insgesamt stehen 651 Trainereinträge und 158 Rewards zur Verfügung. Beide neuen Funktionen lesen Spielwerte, ohne den Spielstand zu verändern. War die vorige Version bereits mit dem laufenden Spiel verbunden, starte KH2 vor dem Verbinden einmal neu.

## Wann steigt die Gruppe auf?

**Progression → EXP & Munny → Party level planner** zeigt die gespeicherte Gruppe der aktuellen Welt. Dazu können auch Charaktere in Reserve gehören. Die Zeilen sind nach fehlenden EXP sortiert. Bei Gleichstand sind mehrere Zeilen hervorgehoben. Der Trainer nennt den nächsten Grundwertzuwachs und für Sora oder Roxas gegebenenfalls die nächste Fähigkeit auf dem aktuellen Pfad.

Wenn du einen Gegner manuell anvisierst, schätzt die Anzeige die Zahl vergleichbarer Siege bis zum nächsten Aufstieg dieser Gruppe. Der niedrigere Wert einer Spanne setzt jedes Mal einen wirksamen Erfahrungs-Boost voraus. Andere Gegner, Skripte oder veränderte HP können das Ergebnis ändern.

Unter der Tabelle kannst du unabhängig von der Spielverbindung einen Charakter und die Zielstufe 2 bis 99 auswählen. Der Vergleich zeigt Gesamt-EXP, Kosten ab der vorigen Stufe, Zuwachs und die neuen Grundwerte. Das Häkchen **Veteran** variiert nur die Vorschau. Die Live-Tabelle verwendet die tatsächliche Schwierigkeit. Ausrüstung und dauerhafte Statusboni kommen beim Spielwert hinzu.

| Charakter | Gesamt-EXP für Stufe 99 |
| --- | ---: |
| Sora und Roxas | 2.875.578 |
| Donald | 2.868.214 |
| Goofy | 2.843.153 |
| Übrige Charaktere | 2.818.098 |

## Wie reagiert das anvisierte Ziel?

**Combat → Practice → Element scan** vergleicht physische Treffer, Feuer, Eis, Blitz, Dunkel und Licht. **Ziel gesamt** berücksichtigt bereits den allgemeinen Faktor des Gegners. **Dein Faktor** zeigt zusätzlich die drei eigenen Elementwerte. Bei unterschiedlichen Werten steht Grün für den höchsten positiven Zielfaktor und Orange für null. Die Anzeige trennt Ziel und Spieler, weil die Werte des Spielers nicht für jeden Angriff gelten.

Beispielsweise ergeben 44 % für Eis und 125 % allgemein einen Zielfaktor von 55 %. Das ist eine relative Angabe für gewöhnliche Treffer. Schadensgrenzen, Abwehr, Heilung und spezielle Angriffsroutinen verändern das Ergebnis.

## Twitch

| Reward | Vorgabe | Anzeige |
| --- | ---: | --- |
| Gruppenaufstieg / Party Level Up (`party-levels`) | 300 Punkte | Wer als Nächstes aufsteigt, fehlende EXP und Grundwertzuwachs. Bei Gleichstand erscheint die Zahl weiterer Mitglieder. Vergibt keine EXP. |
| Element-Scan / Element Scan (`element-scan`) | 300 Punkte | Höchste und auf null gesetzte Zielfaktoren des manuell anvisierten Gegners. |

Beide Rewards sind für Sora und Roxas vorgesehen. Ohne bestätigte Daten werden nach maximal 15 Sekunden die Punkte erstattet. Beim Gruppenaufstieg gilt das auch bei aktiver EXP-Sperre oder wenn alle Mitglieder der Weltgruppe Stufe 99 erreicht haben.

## Prüfstand

Geprüft mit den Steam-Originaldateien, synthetischen Spielszenen, simulierten Twitch-Einlösungen und gerenderten Ansichten. Ein Test im laufenden Spiel und echte Einlösungen auf Twitch stehen aus.

[Gruppenprüfung und Datenformat](research/party-levels-20261212/README.md) · [Stufen und Grundwerte](research/level-stats-20261212/README.md) · [Elementberechnung](research/element-scan-20261212/README.md)
