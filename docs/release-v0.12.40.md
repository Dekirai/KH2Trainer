# KH2 Trainer 0.12.40

Diese Version ergänzt drei Funktionen für AP und Fähigkeiten sowie drei Twitch-Rewards. Der Katalog umfasst damit 654 Trainereinträge und 161 Rewards.

## Fähigkeiten planen

Unter **Progression → Abilities → Ability planner** kannst du alle 171 Originaleinträge durchsuchen. Die Suche versteht deutsche und englische Namen sowie die Gegenstands-ID. Der Katalog funktioniert auch offline. Im Spiel kannst du die gelernten Kopien von Sora und Roxas nach ihrem Schaltzustand filtern.

Die Anzeige unterscheidet zwei Grenzen. AP bestimmen, welche Kopien du einschalten kannst. Die 80 Lernplätze bestimmen, ob noch eine neue Fähigkeit in die Liste passt. Ausschalten gibt AP frei und lässt den Platz belegt. In einer Form können Fähigkeiten pausieren, obwohl die AP weiter belegt sind. Die eigenen Fähigkeiten der Form und der Ausrüstung stehen in separaten Listen.

Bei bekannter Levelroute zeigt der Planer Soras nächste Fähigkeit und warnt vor der ersten Stufenbelohnung, für die kein Platz mehr bliebe. Diese Vorschau berücksichtigt nur weitere Stufenaufstiege. Andere Quellen und manuelle Änderungen können das Ergebnis verschieben. Dass eine Meldung trotz voller Liste erscheinen kann, ergibt sich aus dem Programmablauf. Ein solcher Fall wurde bisher nicht im laufenden Spiel beobachtet.

## Freie AP nutzen

**Progression → Equipment → Accessory AP comparison** vergleicht bei Sora und Roxas in Normalform einen ausgerüsteten Platz mit einem Accessoire im Beutel. Du siehst Änderungen an AP, Angriff, Magie und der durch die Ausrüstung gewährten Fähigkeit. Der Trainer berücksichtigt den Platz für die Rückgabe des alten Gegenstands. Er rüstet nichts um.

Unter **Progression → Abilities → Enable support ability** wählst du anhand der Platznummer eine bereits gelernte, ausgeschaltete Kopie aus. Die letzte Zahl gibt die freien AP nach der Aktivierung an. Erst **Enable** schaltet die Kopie ein. Zur Auswahl stehen 19 unterstützende Fähigkeiten, wenn Sora in Normalform steuerbar ist und die AP ausreichen.

**Speicherwirkung**  Beim nächsten Speichern bleibt die Fähigkeit eingeschaltet. Du kannst sie im Spiel wieder ausschalten. „Disable All“ macht die Aktion nicht rückgängig. Die normale Statusaktualisierung von KH2 synchronisiert auch HP, MP, Drive und Ladezeiten. Dabei können Zeitwerte auf ganze Sekunden abgerundet werden.

## Twitch

| Reward | Vorgabe | Wirkung |
| --- | ---: | --- |
| AP-Check / AP Check (`ap-check`) | 300 Punkte | Zeigt die belegten AP und Lernplätze für Sora oder Roxas. |
| AP-Accessoire / AP Accessory (`accessory-ap`) | 300 Punkte | Empfiehlt einen passenden einzelnen Tausch mit dem größten AP-Gewinn und zeigt die Nebenwirkungen an. |
| Ability-Los / Support Draw (`support-draw`) | 2.000 Punkte | Schaltet eine zufällige passende Kopie ein. Jede verfügbare Kopie hat die gleiche Chance. |

Das Ability-Los musst du in den Rewards ausdrücklich aktivieren. Die Auswahl wird beim Eingang der Einlösung festgelegt. Eine geänderte Auswahl, eine abgelaufene Einlösung oder fehlende Bestätigung führt zur Erstattung. Es gibt keinen automatischen zweiten Versuch. Prüfe bei fehlender Bestätigung die Liste im Spiel, denn die Aktivierung kann bereits ausgeführt worden sein.

## Prüfstand

Die Prüfungen nutzen das Steam-Original, synthetische Spielszenen, simulierte Twitch-Einlösungen und gerenderte Oberflächen. Der Test im laufenden Spiel und echte Twitch-Einlösungen stehen aus. Wenn du bereits mit einer älteren Trainer-Version verbunden warst, starte KH2 vor dem Verbinden neu.

[Herleitung und Datenformat](research/ability-planner-20261212/README.md) · [AP-Menü](research/ap-costs-20261212/README.md) · [Accessoires](research/accessory-20261212/README.md)
