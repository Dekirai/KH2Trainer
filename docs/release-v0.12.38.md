# KH2 Trainer 0.12.38

Die Version enthält 649 Trainereinträge und 156 Twitch-Rewards. Falls bereits eine frühere Trainer-Version mit KH2 verbunden war, starte das Spiel neu, bevor du die neue EXE verbindest. Die frühere Komponente bleibt bis zum Spielende geladen.

## EXP vor dem letzten Treffer

Öffne **Combat → Practice → Enemy EXP forecast** und visiere mit Sora oder Roxas einen lebenden Gegner manuell an. Du siehst den regulären EXP-Wert, die Kampfstufe und den Faktor dieses Gegners. Bei Sora kannst du zwischen der nächsten Stufe und der nächsten Fähigkeit wählen. Die geschätzte Anzahl an Siegen setzt gleichbleibende Bedingungen voraus.

Bei höchstens halben HP zeigt der Trainer den möglichen Erfahrungs-Boost getrennt an. Nur ein passender letzter Treffer bringt den Bonus. Bei 400 Basis-EXP und einem Gegnerfaktor von 150 % würden regulär 600 EXP anfallen, auf Veteran 450. Mit aktivem doppeltem Boost wären auf Veteran bis zu 900 möglich. Partner, geänderte HP und geskriptete Belohnungen können das Ergebnis beeinflussen. Bei „Keine Erfahrung“ oder einer Gebietssperre erklärt die Anzeige den fehlenden Ertrag.

## Wo lohnt sich Training?

**World → Travel & Party → World battle levels** vergleicht die aktive Kampfstufe mit den regulären Werten von 13 Welten. Feste Gebietsvorgaben können abweichen. Die EXP-Basis aller 99 Kampfstufen lässt sich offline nachschlagen. Ab Stufe 50 bleibt sie bei 400. Für den tatsächlichen Ertrag ist die Gegnerauswahl weiterhin wichtig.

## Eine Stufe verschenken

Unter **Progression → Forms & Summons** findest du **Next Drive form level** und **Next summon level**. Beide Aktionen erhöhen die jeweilige Stufe genau einmal innerhalb der regulären Grenze. Für die Drive-Form zählt eine freigeschaltete, regulär betretene Form. Anti-Form und durch diesen Trainer erzwungene Formen sind ausgeschlossen. Vor einem neuen Versuch nach einer erzwungenen Form muss der Trainer Sora in Grundform erkennen. Die Herkunft von Verwandlungen aus fremden Programmen kann er nicht zuverlässig feststellen.

Für die gemeinsame Beschwörungsstufe brauchst du mindestens ein Amulett und Sora in Grundform oder mit aktiver Beschwörung. **Beim Speichern bleiben Aufstieg und regulär gewährte Fähigkeiten erhalten.** Lege einen getrennten Spielstand an, wenn du den bisherigen Fortschritt behalten willst.

## Vier Twitch-Rewards

| Reward | Standardpreis | Wirkung |
| --- | ---: | --- |
| EXP-Check / EXP Check (`enemy-exp`) | 300 | Zeigt die Vorschau für das manuell anvisierte Ziel, ohne EXP zu vergeben. |
| Trainingswelt / Training World (`training-world`) | 300 | Nennt eine Welt mit höchstens fünf Stufen Abstand zu Sora und einen Beispielraum. |
| Drive-Form +1 Stufe / Drive Level +1 (`form-level-gift`) | 5.000 | Erhöht die bei der Einlösung aktive, reguläre Drive-Form um eine Stufe. |
| Beschwörung +1 Stufe / Summon Level +1 (`summon-level-gift`) | 5.000 | Erhöht die gemeinsame Beschwörungsstufe um eins. |

Für die Trainingswelt gelten der aktuelle reguläre Aufenthalt oder eine geöffnete Materialtruhe als Besuchshinweis. Ob die Welt erreichbar ist und welche Gegner erscheinen, hängt vom Storyfortschritt ab.

Die beiden Stufengeschenke müssen ausdrücklich freigeschaltet werden. Bei fehlendem Ziel, zwischenzeitlichem Wechsel oder ausbleibender Bestätigung werden Punkte erstattet. Der Trainer wiederholt ein unbestätigtes Geschenk nicht. Prüfe vor einem neuen Versuch die Stufe im Spiel. Eine verloren gegangene Rückmeldung kann auch nach einem erfolgreichen Aufstieg auftreten.

## Prüfung

Die neuen Funktionen wurden anhand der Originaldateien und mit simulierten Spielszenen, Twitch-Einlösungen und gerenderten Oberflächen überprüft. Es gab keinen Test im laufenden Spiel und keine echte Twitch-Einlösung.

[EXP und Zielprüfung](research/enemy-exp-20261212/README.md) · [Erfahrungs-Boost](research/bonus-multiplier-20261212/README.md) · [Weltstufen](research/world-levels-20261212/README.md) · [Stufengeschenke](research/training-gifts-20261212/README.md)
