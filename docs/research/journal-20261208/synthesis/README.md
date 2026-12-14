# Syntheseplaner für KH2 Final Mix (Steam)

Der Planer zeigt die Zutaten eines ausgewählten Rezepts, die benötigte Menge und bei einem frischen, lesbaren Sora-Spielstand den verfügbaren Werkstattbestand und die Fehlmenge. Mit einer simulierten Mogry-Stufe lassen sich Varianten vorab vergleichen. Die Einstellung „Geladener Spielstand“ verwendet die tatsächlich gespeicherten Freischaltbits. Die Registrierung wird unabhängig von der für die Vorschau gewählten Stufe angezeigt.

## Rezeptdaten

Die Steam-Archive enthalten 30 Rezepte, 29 davon mit zweitem Ergebnis. Alle sieben untersuchten Sprachpakete haben dieselben vier Synthesetabellen. Die 16 Rezeptfunde und die drei Freischaltgruppen mit sechs, sechs und zwei Rezepten stammen aus dem Feld `Unlock`. Die deutsche Originalbezeichnung für Free Development ist „Mogry, übernehmen Sie!“ (Text 16076). Die römischen Ziffern im Planer kennzeichnen die drei Freischaltgruppen.

| Gruppe | Belegter Freischaltweg |
|---|---|
| Rezeptfund | Die Werkstatt findet das Rezeptitem im normalen Beutel, setzt das Basis-Rezeptbit und entnimmt das Rezeptitem. |
| Gruppe I | Die Sammelprämie für fünf verschiedene abgegebene Materialsorten setzt Bit 0. |
| Gruppe II | Die Sammelprämie für 20 verschiedene abgegebene Materialsorten setzt Bit 1. |
| Gruppe III | Mogry-Stufe 8 bei 1.330 Erfahrungspunkten schaltet Bit 2 frei. |

`recipe-originals.json` enthält die ursprüngliche Reihenfolge, die drei bis sechs Zutaten je Rezept, Ergebnis und verbesserte Variante, die 60 Materialien sowie englische und deutsche Itemnamen mit Message-ID. Das Original nennt für manche intern verwendeten Rezept-IDs lediglich „Dummy“. Bei Gruppenrezepten zeigt der Planer die Produktbezeichnung und die Freischaltgruppe. Die publizierten Namen enthalten keine Formatieranweisungen des Spiels. Die Rohtexte bleiben im Forschungsdatensatz erhalten.

## Kosten am Beispiel von Ultima

Ultima ist Rang S und braucht in den Originaldaten 13 Stück „Orichalkum +“ (englisch „Orichalcum+“). Ein Energiematerial allein senkt den Bedarf auf sieben. Ist zusätzlich der Stufe-9-Rangrabatt für diesen Menümodus wirksam, bleiben vier. Das Rezept verlangt außerdem die übrigen fünf Basiszutaten und bei Auswahl einen Energiekristall. Für Ultima enthält der Datensatz eine einzige Variante.

Die Routine dividiert **jede** Zutatenmenge einzeln und rundet auf. Der Divisor beträgt eins, zwei oder vier. Die Rangfreischaltungen für C/B/A/S liegen auf Mogry-Stufe 5/6/7/9. Der native Code berücksichtigt den Rangrabatt in den Menümodi 12 und 13 und in Modus 21 bei internem Hauptzustand null. Über „Rangrabatt berücksichtigen“ lassen sich die Auswirkungen beider Bedingungen vergleichen. Der Planer simuliert den gewählten Kontext.

Ein Luna- oder Energiematerial ist ab Stufe 2 wählbar, ein Freudenmaterial für die verbesserte Variante ab Stufe 3. Ab Stufe 4 sind zwei Zusatzmaterialien möglich. Der Rang legt Splitter, Tropfen, Stein oder Kristall fest. Jede gewählte Zusatzsorte wird mit einem Stück gezählt, auch wenn sie bereits in den Basiszutaten vorkommt. Die Traineranzeige berechnet den Gesamtbedarf je Item-ID.

## Nachweise im Originalprogramm

RVA-Angaben beziehen sich auf die Steam-EXE mit SHA-256 `9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed`. `ida-spans.json` speichert 24 mit IDA abgegriffene Prüfsummen samt Länge, darunter die nachstehenden Verbraucher und Tabellen. Die Adressen der Speicherfelder in der Tabelle sind relativ zum Savepuffer an RVA `0x9A98B0`.

| RVA | Befund |
|---|---|
| `0x372617` | Lader für die ursprünglichen Menüdatentabellen. Im BAR-Typ 45 stehen die `reci`, `leve`, `cond` und `exp`-Einträge. Der Rezept-Header umfasst 16 Byte, jeder der 30 Datensätze 32 Byte. |
| `0x2AB49B`, `0x3E3960` | Der Iterator besucht die 535 jeweils 24 Byte langen Itemdatensätze in Tabellenreihenfolge. Der Werkstattaufbau übernimmt jedes Item mit Typ 16 in die Liste bei Menüobjekt +948. Das ergibt genau 60 Materialien in der gespeicherten Lagerreihenfolge. |
| `0x2A32C0`, `0x2AAF20` | Registrierung von Gruppen und gefundenen Rezeptitems. Das Basisbit ist zweimal die Rezeptordnungsnummer ab Save +0x4A04. Die Bits codieren die Registrierung. |
| `0x2AA010`, `0x2AA860` | Die Werkstatt setzt die zur Erfahrung passenden Stufenbits ab +0x4A28. Die Sammlungsprämien verwenden die kumulierten Materialabgaben und die Bedingungen der `cond`-Tabelle. |
| `0x2A3420`, `0x2AD530`, `0x2B3070` | Der Code bestimmt die beiden Kostenfaktoren, erstellt die Mengenanzeige und prüft die verfügbaren Werkstattmengen. Der Rang nutzt die vier Bitnummern `6,7,8,9` ab RVA `0x5B85CC`. |
| `0x2AD348`, `0x5B8588` | Die Rezeptauswahl berücksichtigt Basis/Verbesserung und die Extra-Freischaltungen. Die drei Tabellen enthalten für C/B/A/S die Item-IDs 357–360 (Freude), 353–356 (Energie) und 349–352 (Luna). |
| `0x2AAE60`, `0x2B31BC`, `0x2A3910` | Der Getter und die Materialprüfung lesen den noch verfügbaren DWORD je Material bei +0x4A34 + 4 × Index. Der Abschluss zieht den vom Menü vorbereiteten Bedarf davon ab. |
| `0x2AD830`, `0x2ADA5F`, `0x2ADAA2` | Beim Abliefern erhöht das Spiel sowohl aktuellen Bestand als auch die kumulierten Mengen ab +0x4B34 und begrenzt beide auf 999. Bei erstmals geliefertem Material setzt es das entsprechende Bit ab +0x49F4. |
| `0x2AFFA0`, `0x2B0108` | Ein Listenzweig filtert nach positivem aktuellem Bestand. Modus 10 filtert nach positiver kumulierter Menge oder einem nativen Sonderzustand. Die Trainer-Spalte „Mogry-Lager“ zeigt den für die eigentliche Synthese geprüften aktuellen Wert. |

## Reproduktion

Voraussetzungen sind PowerShell 7, Python 3, die untersuchte Steam-Fassung und die beiden Originaldatenleser `OpenKh.Egs.dll` und `OpenKh.Kh2.dll` im Unterordner `Modding/openkh` der Installation. Im vorliegenden Paket öffnet der Extraktor die HED/PKG-Archive unter `Image/dt` lesend, entschlüsselt die benannten Originaleinträge und liest deutsche und englische Nachrichtentabellen. Die folgenden Befehle laufen in diesem Dokumentationsordner.

```powershell
& .\read-recipe-tables.ps1 | Set-Content -Encoding utf8 -LiteralPath "$env:TEMP\kh2-recipe-check.json"
python verify-recipe.py --originals "$env:TEMP\kh2-recipe-check.json"
```

Bei abweichendem Installationspfad akzeptiert der Extraktor `-Game` und der Verifizierer `--exe`. `verify-recipe.py` prüft die Original-EXE, alle 24 RVA-Prüfsummen, die sieben Sprachversionen der vier Tabellen, Produktvarianten, Materialränge, Freischaltungen sowie die Übereinstimmung der erzeugten Daten mit dem eingebetteten Trainerdatensatz. `make-recipe-data.py` erzeugt diese Ressource aus dem Originalauszug.

Die separaten C++-Tests verwenden synthetische Spielstände und kontrollieren alle 60 Mengen, die Datenvalidierung und den unveränderten Inhalt des geprüften Savebereichs. Die WPF-Prüfungen testen alle Rezepte, beide Sprachen, die zwei Rabatte, Varianten, veraltete Lagerwerte und die im dunklen Trainer dargestellte Auswahl. Die Sichtprüfung erfolgte ohne laufenden Spielprozess.
