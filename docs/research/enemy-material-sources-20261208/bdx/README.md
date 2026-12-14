# Beutequellen der Gegner

Die Referenz verbindet Originalskripte aus den Gegnermodellen mit der Preistabelle von **Kingdom Hearts II Final Mix**, Steam-Version 1.0.0.2. Für Magus Magnus führt der normale Todespfad beispielsweise zu Zeile 96 mit 10 % Basisrate für Luzidstein, 4 % für Energiekristall und 1 % für die Akasha-Chronik. Sein Gegenstück Runenmeister verwendet Zeile 178 mit Gedächtnisstein, Freudenstein und der Akasha-Chronik+. Die Prozentwerte stammen aus den jeweiligen Gegenstandsplätzen der Originaltabelle. Die unter bestimmten Missions- und Rettungsbedingungen ausgeschaltete Gegenstandsausgabe sowie das Einsammeln der Beute im Spiel können das Ergebnis beeinflussen.

## Reproduktion

Benötigt werden die installierte Steam-Fassung, PowerShell 7, Python 3.10 oder höher und die Windows-Werkzeuge von OpenKh mit `OpenKh.Egs.dll`, `OpenKh.Kh2.dll` und `OpenKh.Command.Bdxio.exe`. Das Spiel und der Trainer können bei der Prüfung geschlossen bleiben. Im folgenden Beispiel sind die Pfade an die eigene Installation anzupassen.

```powershell
pwsh -File .\reproduce.ps1 -Game 'D:\Spiele\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-' -Work 'D:\Analysen\KH2-Beute'
```

Der Befehlsparameter `-OpenKh` wählt bei Bedarf einen anderen Werkzeugordner. Die Vorgabe ist `Modding/openkh` unterhalb der Spielinstallation. Mit `-Python` lässt sich ein bestimmter Interpreter angeben. Die Skripte und `reference.zip` liegen gemeinsam in diesem Verzeichnis. Das gewählte leere Arbeitsverzeichnis nimmt die extrahierten Originalskripte, Dekodierungen und Prüfberichte auf.

1. `read-enemy-models.ps1` liest die KH2-HED/PKG-Archive, die Gegnereinträge der Objekttabelle und alle dort benannten BDX-Mitglieder. Es berechnet die Prüfsumme jeder Modelldatei und jedes Skripts. Mehrere Vorkommen einer gleich benannten Ressource müssen im Inhalt übereinstimmen.
2. `read-retail-tables.ps1` liest die Preiszeilen und die deutschen und englischen Gegenstandsnamen. Eigennamen der Gegner kommen aus dem Objektverweis und Nachrichtenschlüssel der lokalisierten Tagebuch-Figurentabelle. Für den Freudenspender verknüpft es zusätzlich die Reaktionsgruppen des Originalmodells mit Befehlen und Texten der CMD-Tabelle.
3. `decode-enemy-scripts.py` sucht die nativen Aufrufwörter und nutzt OpenKhs Code-Revealer und Label-Rekonstruktion. Die verifizierten indirekten Einstiegspunkte müssen über die Initialisierung des entsprechenden Objekts registriert sein.
4. `verify-catalogue.py` verfolgt die Argumente der Initialisierung durch verschachtelte Hilfsfunktionen. Es prüft die Wahl der Preiszeile und des Gegnerstatus, das Schreiben in den Objektzustand bei +28 und das Lesen beim registrierten Todesverhalten. Alle zur Initialisierung zurückkehrenden Kontrollflusspfade müssen die Belegstellen durchlaufen. Die geladene Aktionstabelle muss dieselbe Tabelle sein, die den geprüften Eintrag `dead` enthält. Der Katalog führt zusätzlich die physische Position des Ausgabebefehls im jeweiligen Original-BDX auf. Eine echte zusätzliche Sperre anhand des Spawn-Arguments ist bei den betroffenen Gegnern im Datensatz vermerkt.
5. `verify-conditional.py` verfolgt die vier HP-Stufen des Freudenspenders, die aktivierte Reaktionsgruppe, den zugehörigen Befehl und die Ausgabe vor dem Zurücksetzen des Beuteindex. Bei genau 75 %, 50 % und 25 % gilt jeweils die nächstbessere Stufe. Die reguläre Flucht setzt die HP auf eins und beendet das Ereignis. Der Spieler kann sich am eingeblendeten Reaktionskommando orientieren.
6. `check-reference.py` vergleicht jeden Eintrag der frisch erstellten Dokumente mit dem komprimierten Beleg. Die Reproduktion schreibt die bestätigten Archivprüfsummen in `comparison.json`.

## Umfang

290 Gegner- und Bossmodelle verweisen auf 237 unterschiedliche BDX-Skripte. 175 davon enthalten mindestens eine Befehlsfolge für die untersuchte native Beutefunktion. Der vollständige Decoder findet 869 Stellen, einschließlich der bereits separat untersuchten XIII-Pilze. Für 81 Skripte ist die konkrete Zuordnung zur konstanten Preiszeile belegt. Bei 74 dieser Skripte enthält die Preiszeile Gegenstände. Zusätzlich sind die vier Reaktionsstufen des Freudenspenders belegt. Die Referenz enthält abgeleitete Daten und kurze Belegstellen. Die Originalspieldateien werden bei der Reproduktion aus der eigenen Installation gelesen.

`reference.zip` enthält den vollständigen Belegkatalog (`katalog.json`), die besonderen Fundbedingungen (`conditional-drops.json`), die Prüfzahlen und die nach der ersten Datenflussprüfung zurückgestellten Fälle. Der Katalog bewahrt Modell- und Skriptvarianten getrennt. Gegner ohne eindeutigen Tagebuchverweis behalten ihre Objekt-ID. Die Basisrate beschreibt einen einzelnen Platz der ausgewählten Preistabelle. Besonders bei Questvarianten, gegnerabhängiger Phasenauswahl und alternativen Aktionswegen sind zusätzliche Belege nötig, um eine verlässliche Fundempfehlung auszugeben.
