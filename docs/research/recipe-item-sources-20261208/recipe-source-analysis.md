# Fundorte der Rezeptschriften

Im Syntheseplaner zeigt die Rezeptauswahl den ursprünglichen Fundort jeder der 16 Rezeptschriften. Die 14 Zeilen der freien Entwicklung haben keine Schrift. „Rezeptspur“ wählt eine beim Mogry noch unregistrierte Schrift und bevorzugt den aktuellen Raum, danach die aktuelle Welt. Fehlen Ortsdaten, bleiben alle unregistrierten Schriften auswählbar. Bei 16 registrierten Schriften erstattet der Reward die Punkte. Die Registrierung sagt nichts darüber aus, ob Sora die Schrift bereits im Beutel trägt oder eine Begegnung im aktuellen Storyabschnitt zugänglich ist. Angaben zu Gegenständen und Fundorten beziehen sich auf die Originalbelegung.

| Quelle | Schrift | Fundort |
| --- | --- | --- |
| Truhe | Mega-Formel | Das Schloss des Biestes · Belles Gemach |
| Truhe | Sternenformel | Schloss Disney · Innenhof |
| Truhe | Erholungsformel | Das Land der Drachen · Hochland-Pass |
| Truhe | Expertenformel | Hollow Bastion / Radiant Garden · Ansems Arbeitszimmer |
| Truhe | Schutzformel | Hundertmorgenwald · Abenteuer in der Gruselhöhle |
| Truhe | Künstlerformel | Hundertmorgenwald · Abschied unterm Sternenhimmel |
| Truhe | Mondformel | Hollow Bastion / Radiant Garden · Wiederaufbaugelände |
| Truhe | Königinnenformel | Das Land der Drachen · Thronsaal |
| Truhe | Königsformel | Port Royal · Schiffsfriedhof: Trümmerkuppel |
| Truhe | Ultima-Formel | Twilight Town · Herrenhaus: Kellergang |
| Puzzle | Seltenes Pergament | Zwiespalt in Jiminys Tagebuch, 12 Teile |
| Abwesende Silhouette | Arkanblitz-Formel | Larxene · Port Royal · Isla de Muerta: Felsweg |
| Abwesende Silhouette | Schattenschrift-Formel | Zexion · Arena des Olymps · Höhle der Toten: Innere Kammer |
| Abwesende Silhouette | Äonenfauna-Formel | Marluxia · Das Schloss des Biestes · Gemach des Biestes |
| Abwesende Silhouette | Kraftexpansions-Formel | Lexaeus · Twilight Town · Turnierplatz |
| Abwesende Silhouette | Experimentierfreude-Formel | Vexen · Agrabah · Beim Trödler |

## Herkunft und Prüfung

Der Prüfer liest die 30 Originalrezepte aus `reci` in `menu/{us,gr}/mixdata.bar`. Der Freischalttyp 0 bezeichnet die 16 Rezeptschriften. Die anderen 14 gehören zur freien Entwicklung. Die Namen der Schriften und Produkte stammen aus `03system.bin/item` und den US-/DE-Systemnachrichten. Das ursprüngliche `trsr` verknüpft zehn als physisch markierte Truhen eindeutig über die Item-ID. Ihr Ort stammt aus der Welt und Raumnummer dieser Zeile, die Raumbezeichnung aus den jeweiligen `place.bin`- und Systemnachrichten.

Das Tagebuch enthält genau eine passende Puzzlebelohnung. In `puzz` trägt Bild 2 den Gegenstand 469, das Format 3 × 4 und den Titel „Zwiespalt“ bzw. „Duality“. Die Fundplatzdaten in `15jigsaw.bin` enthalten genau die zwölf unterschiedlichen Teilindizes 0 bis 11 für dieses Bild.

Für die fünf Ereignisse verfolgt der Prüfer jeden Einstieg aus dem benannten Raum. Das Arealskript wechselt über ein HB-LocalSet in den Intro und von dort ins Kampfprogramm. Dort benennt das Original die Mission. Derselbe Programmindex verknüpft ihren erfolgreichen Abschluss mit der Tagebuchbedingung „Die Abwesende Silhouette untersuchen“. Das Folgeprogramm enthält je zwei Inventar-IDs 544/549 bis 548/553 und die Rückkehr zum Einstiegsraum. Der benannte Tagebuch-Rematch setzt ein eigenes Ziel-Flag und verwendet dieselbe Mission. So lässt sich zu jedem der fünf Namen der Erstbesieg separat zuordnen. Larxenes zwei Originalvarianten `ca08` und `ca16` tragen in beiden Sprachen denselben Ortsnamen. Beide Räume bleiben bei der Auswahl berücksichtigt. `recipe-source-proof.json` enthält für alle sechs Wege die Programm- und Flagschlüssel sowie die 33 Hashes der gelesenen Archive.

In der Steam-EXE läuft die Inventarliste in der Bereichseinstellung bei RVA `3F61D5` über 32-Bit-IDs. Bei `3F61F8` ruft das Spiel die Suche `3A1A60` auf, die den 12-Byte-Eintrag vom Typ 1 mit *derselben Tabellen-ID* zurückgibt. Über `3A1E70` landet das Ergebnis in `3A1B60`. Der Grant liest die Item-ID bei Zeilenoffset +2 und übergibt sie bei `3A1C16` an die Inventarfunktion. Die IDs 544–548 sind damit Belohnungszeilen, die auf die fünf Schrift-Item-IDs 464–468 verweisen. Der Prüfer gleicht vier in IDA gelesene Bytefolgen mit den PE-Abschnitten der lokalen Steam-EXE und deren vollständiger SHA-256 ab.

Der vorhandene native Syntheseplaner veröffentlicht in Slot 307 die Workshop- und Rezeptbits eines geladenen Sora-Spielstands. Das Rezept mit Tabellenordinal i verwendet im Workshopwort Bit 10+i. Der Trainer übergibt den bereits vorhandenen, frischen Snapshot an die neue Auswahl. Es gibt keinen zusätzlichen Spielaufruf. Der Twitch-Test simuliert jedes einzeln fehlende Rezept, beide Sprachen, unbekannte Raumdaten, veraltete und ungültige Publikationen, einen geänderten Spielstand vor der Einlösung sowie die vollständige Sammlung. Der WPF-Test wechselt die sichtbare Rezeptauswahl und Sprache und prüft das Verschwinden der Fundortzeile bei freier Entwicklung.

## Reproduzieren

Mit PowerShell 7.x, der originalen Steam-Installation und den OpenKh-Assemblies unter `Modding/openkh` ausführen. Die Ausgabe in einem separaten Ordner erzeugen und `RecipeSources.json` byteweise mit der gleichnamigen Core-Ressource vergleichen.

```powershell
./extract-recipe-sources.ps1 -Game 'E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-' -OutputDir './recheck'
Get-FileHash './recheck/RecipeSources.json'
```

Der geprüfte SHA-256 der Core-Ressource ist `d026bd9dba3d492e188dea87a786daebdfde3222bf9a5276f71a616078f7fcf2`. Die UI- und Twitch-Prüfungen liefen mit synthetischen Spielständen.
