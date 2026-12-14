# Materialquellen und Begegnungsorte

Im Vorhof des Schlosses des Biestes kann je nach Kampfprogramm ein Schattenlurch oder ein Klappersoldat auftreten. Das englische und das deutsche Original enthalten dieselben Verknüpfungen. Kampfprogramm 1 lädt die Gegnergruppe `b_00` mit Schattenlurchen (Objekt 302). Programm 2 lädt unter anderem `b_01` mit Klappersoldaten (Objekt 301). Jiminys Einträge 11934 und 11932 liefern jeweils die korrekten Namen. Der Klappersoldat besitzt über sein gesondert untersuchtes Gegnerskript die Preiszeile 1 mit 8 % Basischance auf einen Finstersplitter und 4 % auf einen Lunasplitter.

Die Quellen umfassen 289 Raumdateien je Sprache, 166 Räume mit dokumentierter Gegnerplatzierung und 160 Materialtruhen für 36 verschiedene Werkstattmaterialien. Die drei Truhen mit Orichalkum + befinden sich im Abendrot-Viertel, am Plateau zum Systemkern und im Abgrund zur Hoffnungslosigkeit. [Kompakter Datenbestand](material-sources.json)

## Reproduktion unter Windows

Benötigt werden PowerShell 7, Python 3, eine lokale Kopie der OpenKh-Werkzeuge mit den Bibliotheken `OpenKh.Egs.dll` und `OpenKh.Kh2.dll` einschließlich ihrer Abhängigkeiten sowie KH2 Final Mix in der Steam-Fassung 1.0.0.2. OpenKh darf in einem eigenen Ordner liegen. Das Skript liest die Spiel-EXE und die `kh2*.hed`/`kh2*.pkg` in `Image\dt` direkt aus dem Steam-Ordner. Die Prüfung funktioniert mit geschlossenem Spiel.

```powershell
pwsh -File .\reproduce.ps1 -Game "D:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-" -OpenKh "C:\Tools\OpenKh" -Output "D:\KH2-Pruefung\Materialfundorte" -Python "python"
```

In den Ausgabeordner schreibt der Prüflauf drei JSON-Belegdateien und die gepackten Daten. `encounter-evidence.json` enthält die SHA-256-Digests aller 578 Raumarchive, originale Raum- und Tagebuchtext-IDs sowie die Kampfprogramme und referenzierten Spawnsets. `chest-evidence.json` enthält die Truhen, ihre Öffnungsbits und ihre ursprünglichen Inhalte. `recipe-evidence.json` liefert die Materialkennungen der Werkstatt. Alle vier Ausgaben werden gegen die mitgelieferten Prüfsummen verglichen. [Referenzwerte](expected-hashes.json)

Die unabhängige Python-Prüfung erhält die benötigten Originalbytes direkt aus den Steam-Archiven über die Standardeingabe. Sie dekodiert die beiden Kampfprogramme und ihre Gegnergruppen im Vorhof für beide Sprachen, kontrolliert alle 290 Objekt-/Modell-IDs und prüft die Materialtruhen und Preiszeilen gegen ihre Binärstrukturen. Die Spiel-EXE hat SHA-256 `9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed`. REA 6.7.0 bestätigt diese Zielidentität unter `ev_71c4f1352227c563be1d364eca1214e1d783277f3ef3c8b3e1955a7b7a813d35`. [Binärprüfung](verify-material-sources.py)

## Auswahl der Begegnungen

Der Katalog folgt einem Kampfprogramm `btl` bis zu einem namentlich referenzierten Spawnset und liest die Objekt-ID im eigentlichen Gegnerdatensatz. Von den 906 Verweisen sind 815 direkte, 74 zufällig ausgewählte und 17 gelegentliche Spawnsets. 130 Verweise liegen in einem Bedingungszweig. Welche Gegner bei einem konkreten Besuch erscheinen, hängt unter anderem von Geschichte, Mission und Zufall ab. Weitere Gegner kann das Spiel aus Ereignisprogrammen oder laufenden Skripten erzeugen.

Unter den direkt platzierten Originalobjekten haben 91 einen eindeutigen englischen und deutschen Gegnernamen aus einem Eintrag für dieselbe Objekt-ID. Kostümvarianten besitzen häufig einen eigenen Eintrag in der Objekttabelle. Die Halloween-Variante des Klappersoldaten führt beispielsweise `M_EX010_NM` mit ID 1838, während der reguläre Klappersoldat `M_EX010` mit ID 301 verwendet. Beide behalten ihre eigenen Räume und Befunde. Für Objekt-IDs ohne eindeutigen Tagebuchnamen bleiben `en` und `de` im Fundortdatensatz leer.

Die 94 itemführenden Beutezeilen geben die Basisprozentsätze der einzelnen belegten Plätze an. Für die Spieleranzeige verbindet die separat geprüfte Gegnerauswertung den jeweiligen Gegner mit seiner konkreten Preiszeile. Einem möglichen Fundort allein lässt sich keine Beute zuweisen. Bei Truhen nennt der Datenbestand den Inhalt der Originalfassung. Der Öffnungszustand stammt im verbundenen Trainer aus dem laufenden Spielstand.
