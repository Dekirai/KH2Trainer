# KH2 Trainer 0.12.37

Die drei neuen Ansichten zeigen die Originaldaten auf Deutsch und Englisch. Du kannst sie auch ohne Spielverbindung durchsuchen. Mit einer passenden Spielszene erscheinen dein Fortschritt und die nächsten regulären Belohnungen. Die Vorschau verändert weder den Spielstand noch die gewählte Form.

## Soras Level-Fähigkeiten

Unter **Progression → EXP & Munny → Sora's level abilities** kannst du Schwert, Schild und Stab über 99 Level vergleichen. Die 23 Lernstufen ergeben 69 Einträge. Auf Stufe 7 bei insgesamt 620 EXP gibt das Schwert Combo-Boost, der Schild Item-Boost und der Stab Erfahrungs-Boost. Die Auswahl im Trainer ändert nur die Ansicht. Der persönliche Hinweis nutzt Soras tatsächlichen Pfad.

## Drive-Formen und Beschwörungen

**Sora → Drive Forms → Drive & summon training** zeigt die nächste Stufe, die noch benötigten EXP und die regulären Fähigkeiten. Die hervorgehobene Zeile zeigt die bereits gesammelten EXP und die Kosten dieser Stufe. Alle anderen Zeilen zeigen die vollen Kosten. Automatisch folgt die Ansicht der aktiven Form oder Beschwörung. Du kannst im Dropdown jede der sechs Reihen direkt auswählen.

* Helden-, Weisen-, Limit-, Meister- und Über-Form haben eine gemeinsame Stufengrenze. Sie beginnt bei 2 und steigt für jede regulär freigeschaltete Form um eins. Eine erzwungene Verwandlung zählt nicht als Freischaltung. Die Anti-Form hat keine reguläre EXP-Reihe.
* Für Beschwörungen heben die vier Amulette die Grenze auf 3, 4, 5 und 7. Schalte **Keep Summon Timer Full** aus, damit der Balken für reguläre EXP herunterzählt.
* Beispiel für die Über-Form auf Stufe 2 mit 18 von 24 EXP. Nach weiteren 6 EXP sieht die Originaltabelle Gleiter LV. 1 für Sora und Gleiter LV. 2 für die Form vor. Bei manuell geänderten Fähigkeiten kann eine benötigte Vorstufe fehlen.

## Kampfbonus-Vorschau

**World → Missions → Battle bonus preview** zeigt 62 Kämpfe in 13 Welten. Die 60 einmaligen Boni teilen sich teilweise einen Fortschrittsstand. Du siehst, welche Boni schon vergeben wurden. Auf Veteran halbiert das Spiel die HP- und MP-Erhöhung für Sora, Donald, Goofy und Roxas und rundet ab. Ein Bonus von 5 HP ergibt hier 2 HP. Neun weitere Charakterzeilen ohne gesicherte Missionszuordnung bleiben ausgeblendet.

## Twitch

Die drei neuen Hinweise kosten standardmäßig je 300 Kanalpunkte. Sie zeigen das Ergebnis im Overlay und geben bei fehlenden Voraussetzungen die Punkte zurück. Bei vorübergehend fehlenden Daten warten sie bis zu 15 Sekunden.

* **Nächste Level-Ability** (`next-ability`) zeigt Soras nächste Fähigkeit, Stufe und fehlende EXP.
* **Drive-Training** (`drive-training`) bevorzugt die aktive trainierbare Form oder Beschwörung. Andernfalls wählt es eine andere freigeschaltete Reihe unterhalb der aktuellen Grenze. Der Hinweis löst keine Verwandlung aus. Bei festgehaltenem Timer sind Beschwörungen ausgeschlossen.
* **Kampfbonus-Vorschau** (`battle-bonus`) verrät den einmaligen Bonus für Sora oder Roxas im aktuellen Kampf.

Die Prüfung nutzt originale Steam-Dateien, simulierte Spielzustände, WPF und ein lokales Chromium-Overlay. Ein Test im laufenden Spiel und echte Twitch-Einlösungen stehen aus. Bei einer älteren geladenen Trainerkomponente KH2 vor dem Verbinden einmal neu starten.
