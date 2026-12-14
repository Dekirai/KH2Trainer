# KH2 Trainer 0.12.41

Unter **Sora → Movement → Movement ranks and jump preview** findest du die fünf Bewegungsfähigkeiten und einen Sprungvergleich. Mit den drei neuen Twitch-Rewards umfasst der Katalog 655 Trainereinträge und 164 Rewards. Alle Ergänzungen in dieser Version lesen ausschließlich Daten.

## Warum verändert der Mondsprung manchmal die Sprunghöhe nicht?

Die Grundhöhe kann zum Beispiel auf 160 stehen, während Sportsfreund auf Stufe 1 einen Wert von 235 liefert. Wenn die normale Sprungroutine Sportsfreund wählt, ersetzt dieser Wert die Grundhöhe. Auch „Mondsprung“ und „Schwere Sprünge“ ändern nur die Grundhöhe und die Fallgeschwindigkeitsgrenze. Aktionen, Hindernisse und die aktuelle Szene bestimmen mit, wie hoch der tatsächliche Sprung ausfällt.

Die erste Tabelle vergleicht den aktuellen Charakterstatus mit der Stufe, die das Spiel für die Bewegung abfragt. **MAX entspricht Stufe 4.** In einem Sonderraum oder bei gesetzter Sonderregel liefern alle fünf Abfragen Stufe 5. Dadurch erlernst du keine zusätzliche Fähigkeit. Ob die Bewegung gerade ausgeführt werden kann, hängt von weiteren Bedingungen ab.

## Die fünf Bewegungen vergleichen

Über das Dropdown kannst du die fünf Originalstufen auch ohne laufendes Spiel vergleichen. Im Spiel steht bei bestätigtem Trainingsstand zusätzlich, welche Form Sora für die nächste Verbesserung trainieren muss. Die Formstufen 3, 5 und 7 geben Sora jeweils eine neue Bewegungsstufe. Ist das Ziel aktuell gesperrt, zeigt die Ansicht die Einschränkung an.

| Bewegung | Form | Was die Vorschau zeigt |
| --- | --- | --- |
| Sportsfreund | Helden-Form | Sprunghöhe und AP. MAX und Sonderstufe 5 verwenden beide 585. |
| Sprint | Weisen-Form | Anfangstempo und Timer. |
| Luftsprung | Meister-Form | Höhenwert und Vorwärtswert. Zwischen MAX und Sonderstufe 5 steigt der Höhenwert von 300 auf 1.700. |
| Gleiter | Über-Form | Stelle in der Vorschau Höhe und Tempo ein und vergleiche die Startschwelle, das Tempo im nächsten Schritt und den Sinkwert. |
| Ausweichrolle | Limit-Form | Timer und AP. Der Timer ist derselbe wie beim Sprint, die Startwerte unterscheiden sich. |

Beim Gleiten muss die geprüfte Höhendifferenz über 60 liegen, in der Sonderstufe über 20. Das ist eine von mehreren Startbedingungen. Die Regler simulieren nur einen Vorwärtsschritt vor der Zeitskalierung. Alle Zahlen sind interne Spielwerte. Eine garantierte Flugstrecke oder Schutzdauer in Sekunden lässt sich daraus nicht ableiten.

## Twitch

| Reward | Vorgabe | Anzeige |
| --- | ---: | --- |
| Bewegungsstufen / Movement Ranks (`movement-ranks`) | 300 Punkte | Die fünf wirksamen Stufen von Sora oder Roxas. Bei der Sonderregel erscheint ein gemeinsamer Hinweis. |
| Sprung-Check / Jump Check (`jump-check`) | 300 Punkte | Auswahl der normalen Sprungroutine bei Sora oder Roxas und der zugehörige Höhenwert. |
| Bewegungsziel / Growth Goal (`growth-goal`) | 300 Punkte | Nächstes Bewegungsziel der aktuell aktiven Drive-Form von Sora einschließlich der fehlenden EXP. |

Für das Bewegungsziel gibt es bei gesperrtem oder unerreichbarem Ziel die Punkte zurück. Bei fehlenden aktuellen Daten warten die Rewards höchstens 15 Sekunden. Kein Reward wechselt die Form oder vergibt EXP.

## Prüfstand

Die Prüfungen nutzen das Steam-Original, synthetische Spielszenen, simulierte Twitch-Einlösungen und gerenderte Oberflächen. Der Test im laufenden Spiel und echte Twitch-Einlösungen stehen aus. Wenn du bereits mit einer älteren Trainer-Version verbunden warst, starte KH2 vor dem Verbinden neu.

[Rangabfragen](research/movement-native-20261212/README.md) · [Originaltabelle](research/movement-data-20261212/README.md) · [Gleiter-Berechnung](research/glide-20261212/README.md)
