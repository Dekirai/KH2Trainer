# KH2 Trainer 0.12.42

Unter **Sora → Magic** findest du die MP-Aufladung für einzelne Zauber, drei einmalige MP-Aktionen und eine Vorschau. Die Sprachauswahl in der Magieübersicht stellt auch die beiden Aktionsfelder um. Der Trainer enthält jetzt 658 Einträge und 168 Twitch-Rewards.

## MP-Aufladung pro Zauber

Wähle die gewünschte Änderung im Dropdown und klicke auf **Anwenden**. Du kannst festlegen, ob Sora die restlichen MP verbrauchen darf, wenn sie für den Zauber nicht ausreichen. Das klappt mit erlernten Stufen von Feuer, Eis, Blitz, Magnet und Reflek. Vita verbraucht alle MP und hat dafür keine umschaltbare Einstellung.

Beispiel mit 12 MP und dem Zauber Eisga, der 15 MP kostet.

- **Eisga → MP aufladen** erlaubt, die übrigen 12 MP aufzubrauchen und die Aufladung zu starten.
- **Eisga → MP nicht aufladen** sperrt den Zauber bei 12 MP. Du kannst die MP für einen günstigeren Zauber aufsparen.

**Beim normalen Speichern im Spiel bleibt die gewählte Regel erhalten.** Du kannst die Gegenoption im Trainer oder die Einstellung im Magiemenü des Spiels verwenden, um sie zurückzunehmen. Reset All setzt diese Auswahl nicht zurück.

## MP einmalig ändern

Die Aktionen setzen steuerbaren Sora in Grundform voraus. Eine volle MP-Leiste verhindert die Spende. Wenn das Spiel gerade MP auflädt, kann nur die Schnellladung angeboten werden. Bei aktiver Magiesperre oder dauerhaft vollen MP bleiben die MP-Aktionen aus. Sie verändern weder die maximale MP-Menge noch die Magieregeln.

Bei 51 von 100 MP bringt dich die MP-Spende auf 81 MP. Halbe MP würde 25 MP übrig lassen. Die Schnellladung halbiert bei 60 % verbleibender Aufladung den Rest auf 30 %. Sora lädt anschließend normal weiter auf.

## Vorschau

Die Tabelle zeigt die aktuell erlernte Stufe jeder Familie. Die MP-Prüfung berücksichtigt die Kosten und die Regel bei MP-Mangel. Form, Szene und Aktion können Magie zusätzlich einschränken. Mit **MP simulieren** probierst du ein anderes Budget aus, ohne den Spielstand oder die laufende Aufladung zu berühren. Offline zeigt die Tabelle alle 18 Zauberstufen und rechnet mit erlaubter Aufladung.

## Twitch

Die Einlösungen kannst du auf der Registerkarte **Rewards** einzeln aktivieren. Die Preise sind Vorgaben.

| Reward | Punkte | Wirkung |
| --- | ---: | --- |
| MP-Spende / MP Gift | 200 | Gibt bis zu 30 MP. Bei voller Leiste oder laufender Aufladung gibt es die Punkte zurück. |
| Halbe MP / Half MP | 500 | Halbiert die aktuellen MP, abgerundet. Mindestens 2 MP nötig. Mindestens 1 MP bleibt übrig. |
| Schnellladung / Charge Boost | 200 | Halbiert die verbleibende Aufladung ab 10 % Rest. |
| Magie-Check / Spell Check | 300 | Zeigt erlernte Zauber und den MP-Stand, die Restaufladung oder eine Gebietssperre für Sora oder Roxas. Erstattung, wenn kein Zauber erlernt ist. |

Bei fehlenden aktuellen Daten warten die Rewards maximal 15 Sekunden. Der Trainer prüft für MP-Änderungen auch den Zeitpunkt der Einlösung. Bei fehlender Bestätigung erstattet er die Punkte und sendet den Befehl kein zweites Mal. Falls ausschließlich die Rückmeldung verloren ging, kann die Änderung im Spiel bereits ausgeführt worden sein.

## Prüfstand

94 native Testsuiten, 6.360 Core- und 8.458 Twitch-Prüfungen. Die WPF-Prüfung umfasst 25 neue Fälle für Magie und die Sprachumschaltung. Die Overlay-Tests vergleichen 47.900 neue Textvarianten auf Deutsch und Englisch. Die Originaldaten wurden aus der Steam-Version gelesen. Spielzustände und Twitch-Einlösungen waren simuliert. Ein Test im laufenden Spiel und echte Einlösungen stehen aus.

Wenn du KH2 schon mit einer früheren Trainerversion verbunden hast, starte das Spiel vor dem Verbinden mit dieser Version neu.

[Zaubernamen und Kosten](research/magic-data-20261212/README.md) · [Magie und Spielstand](research/magic-native-20261212/README.md) · [MP-Aktionen und IDA-Nachweise](research/magic-pulse-20261212/README.md)