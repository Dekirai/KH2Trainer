# Material- und Ausrüstungsfundorte

Der Trainer kann für alle 60 Werkstattmaterialien und sechs seltene Ausrüstungsteile Fundquellen anzeigen. Die Gegnertabelle enthält 127 Kombinationen aus Gegenstand, Gegner und Fundbedingung. Sie verbindet 65 direkt benannte Gegner mit insgesamt 49 Materialien und sechs Ausrüstungsteilen. Hinzu kommen 160 Truhen mit 36 Materialien, sechs herstellbare Ergebnisse sowie Händler- und XIII-Pilzquellen aus den zugehörigen Originalkatalogen. Ein Raum kann je nach Kampfprogramm, Zufall und Spielfortschritt unterschiedliche Gegner laden.

**Magus Magnus** hat eine Basischance von 1 % auf die Akasha-Chronik. Beim **Runenmeister** enthält die geprüfte Preiszeile stattdessen die Akasha-Chronik+ mit 1 %. Beim **Freudenspender** steigt die Basischance auf Orichalkum von 8 % beim Trostpreis bis auf 16 % beim Hauptgewinn. Maßgeblich ist das eingeblendete Reaktionskommando.

## Belege

- Der Skriptbeleg verfolgt Modell, Initialisierung, registrierte Todesaktion und ausgewählte Preiszeile. Er enthält auch die vier Reaktionsstufen des Freudenspenders und ihre Grenzwerte. [BDX-Prüfung](bdx/README.md)
- Die drei Storyvarianten von Dämmerling, Kriecher und Meuchler sind bis zu den Originalmarkern aus Roxas’ Prolog belegt. [Storybedingungen und Preiszeilen](prologue/README.md)
- Die Raumprüfung folgt den Kampfprogrammen in den beiden Sprachfassungen bis zum referenzierten Spawnset. Der Truhenbeleg verbindet die ursprüngliche Gegenstands-ID mit dem Öffnungsbit des jeweiligen Schatzes. [Orte und Truhen](locations/README.md)
- Der native Beleg zeigt den gespeicherten Preisindex von Klappersoldat und Schattenlurch, den PRZT-Tabellenzugriff, die eigenständigen Würfe jedes Gegenstandsplatzes sowie Sonderbedingungen der Ausgabe. [Original-EXE und Tests](native/README.md)
- Das Zusammenführen verwendet Original-IDs für Materialien, Ausrüstung, Rezepte und Gegenstandsplätze. Gegner gelangen mit der eindeutigen Tagebuchbezeichnung ihrer konkreten Objekt-ID in die Spieleranzeige. [Zusammenführung](merge-sources.py)

## Gesamte Reproduktion

Vorausgesetzt sind PowerShell 7, Python 3.10 oder höher, die Steam-Fassung 1.0.0.2 und die zum vorhandenen OpenKh-Decoder gehörenden Bibliotheken. Im Releasepaket liegt der Code in `Source.zip`. Nach dem Entpacken lässt sich die komplette Prüfung aus `docs/research/enemy-material-sources-20261208` starten. Die Pfade in diesem Beispiel sind an die Installation anzupassen.

```powershell
pwsh -File .\reproduce.ps1 -Game 'D:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-' -OpenKh 'D:\Tools\OpenKh' -Work 'D:\KH2-Pruefung\Materialquellen'
```

Wird das Skript direkt unter `Research` im fertigen Paket gestartet, gibt `-TrainerSource` den Ordner der entpackten `Source.zip` mit `src` und `tests` an. `-Python` kann einen alternativen Interpreter auswählen. Der Ausgabepfad soll leer sein.

Die Prüfung rekonstruiert den Skriptkatalog, die Begegnungen, Schatztruhen und Rezepte aus den Steam-Archiven. Der BAR-Extraktor kontrolliert die Hashes der Originalabschnitte `item`, `enmp` und `trsr`. Der Generator verbindet die Daten zur Ressource `MaterialSources.json` und kontrolliert die Quelldatei sowie die nativen Truhentabellen. Erwartete SHA-256 der fertigen Ressource ist `b8f02d5b3bfbc6c22e706322c04a05155ab055b39040352431212e5a0d9d0fee`. [Referenzwerte](expected.json)

Weitere Varianten ohne eindeutigen zweisprachigen Tagebucheintrag sind im Forschungsbestand über ihre Objekt-ID nachvollziehbar.
