# EXP des anvisierten Gegners

Gültig für die geprüfte Steam-Version von KINGDOM HEARTS II FINAL MIX, SHA-256 `9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed`. Die statische Auswertung erfolgte mit IDA. REA diente der Identifizierung des Moduls. Die EXE und ihre Archive bleiben unverändert.

## Von der Tabelle bis zum Ertrag

* Die Vergabe bei RVA `410AF0` liest aus der aktuellen Gegnerzeile in `00battle.bin/enmp` das 16-Bit-Feld bei +86. Für die Kampfstufe nutzt sie aus der aktiven Zeile in `lvpm` den Wert bei +10. Die zweite Routine bei `4109B0` verwendet dieselbe Rechnung mit einem übergebenen Gegnerparameter. Besondere Skriptaufrufe und zusätzliche Belohnungen sind damit nicht vorhersagbar.
* Die 229 Gegnerzeilen enthalten neun Faktoren. 151 Zeilen stehen auf 0 Prozent. Die übrigen Faktoren sind 15, 50, 100, 150, 200, 250, 300 und 1.000 Prozent. Die Anzahl der Parameterzeilen entspricht keiner Zahl verschiedener Gegner. Mehrere Objekte können dieselbe Zeile nutzen.
* Die Basis reicht von 4 bis 400 EXP. Bei Stufe 49 sind es 381, auf den Stufen 50 bis 99 jeweils 400. KH2 berechnet ganzzahlig `(Basis × Faktor + 99) / 100`. Für Veteran wird bei positivem Wert auf 75 Prozent abgerundet, mindestens auf 1. Einen möglichen Boost multipliziert das Spiel erst danach. Die gemeinsame EXP-Summe ist bei 9.999.999 gedeckelt (`3ECF30`).
* `3ED110` prüft das Gebietsbit `0x400`, den Spieler und dessen Charakter im ersten Gruppenslot sowie „Keine Erfahrung“. Für einen Erfahrungs-Boost muss der letzte Treffer einem gültigen Verursacher mit dem geprüften Spielerbit zugeordnet werden. Die Spieler-HP müssen höchstens 50 Prozent betragen. Der aktive Faktor stammt aus STATUS +515. [Die ergänzende Auswertung](../bonus-multiplier-20261212/README.md) beschreibt Ausrüstung, Formfähigkeiten und Quellenprüfung. Die Anzeige trennt deshalb den normalen Ertrag vom möglichen Boost.
* Die Titel stammen aus den deutschen und englischen Journalen. Verwendet werden 90 Gegnerobjekte mit jeweils genau einer übereinstimmenden Titel-ID. Bei mehrdeutigen oder fehlenden Titeln bleibt die Anzeige „Anvisiertes Ziel“. Der Ertrag wird über die tatsächliche aktive Parameterzeile bestimmt, unabhängig vom Namen.

## Beobachtung und Grenzen

Die Funktion nutzt das im selben Durchlauf validierte manuelle Ziel der Schadensanzeige. Ein weiterer Durchlauf durch die Actor-Liste ist dafür nicht nötig. Die Spielkomponente prüft die in [spans.json](spans.json) erfassten 13 Codeabschnitte, die aktuelle LVPM- und ENMP-Zeile und die HP-Schwelle. Bei fehlendem Gegner, geänderten relevanten Tabellenwerten, Zielwechsel oder abweichenden Beobachtungen wird kein Wert veröffentlicht. EXP und Parameter müssen zu den bereits erfassten Slots 81 und 294 passen.

In Slot 173 stehen höchstens 46 Bits und damit eine im Double exakt darstellbare Ganzzahl. Bits 0 bis 15 sind die Objekt-ID, 16 bis 22 die Kampfstufe, 23 bis 32 die Rate in Prozent, 33 bis 40 der aktive Multiplikator. Die Bits 41 bis 45 melden Veteran, die erfüllte HP-Bedingung, Gebietssperre, „Keine Erfahrung“ und eine abweichende Gruppenführung. Der Trainer akzeptiert nur frische Werte für Sora und Roxas. Die bei Sora sichtbare Hochrechnung bis zur nächsten Stufe oder Fähigkeit setzt konsistente EXP, Stufe und Lernpfad voraus.

Der Twitch-Hinweis **EXP-Check** wartet bis zu 15 Sekunden auf ein manuell erfasstes Ziel. Bei gesperrtem oder fehlendem Ertrag wird die Einlösung abgelehnt. Die Funktion gibt keinen Spielbefehl aus. Ein späterer Wechsel des Verursachers, der HP oder der Bedingungen kann den tatsächlichen Ertrag verändern.

## Nachvollziehen

Aus dem Quellordner mit Python und PowerShell 7 sowie den für die [Originaldaten](../form-training-20261212/README.md) verwendeten OpenKh-Bibliotheken ausführen.

```powershell
python -B docs/research/enemy-exp-20261212/verify.py $Game
```

Der Prüfer liest die Originalarchive, vergleicht die Tabellen und Codebereiche mit den eingebetteten Daten und prüft 45.342 Kombinationen aus Zeile, Stufe und Schwierigkeit. Die nativen Tests simulieren unter anderem Wechsel zwischen zwei Messungen. Die verwalteten Tests prüfen zusätzlich Rundung, Deckel, Sprache, Zielverlust und Twitch-Erstattung. Das sind keine Live-Tests.
