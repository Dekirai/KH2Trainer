# KH2 Trainer 0.12.43

**Sora → Shortcuts** zeigt alle vier Kurzbefehle. Die Sprache der Übersicht und der Auswahlfelder lässt sich hier zwischen Deutsch und Englisch umstellen. Insgesamt enthält der Trainer 662 Einträge und 171 Twitch-Rewards.

## Die vier Plätze

**Gespeichert** zeigt die Belegung deines aktuellen Spielstands im Arbeitsspeicher. **Aktiv** berücksichtigt die aktuelle Form. In der Limit-Form ersetzt das Spiel Zauber und freie Plätze durch Limitklatsche, Amok-Arkana, Tontaube oder Ragnarök. Items bleiben an ihrem Platz. Die Spalten **Angelegt** und **Beutel** trennen direkt nutzbare Items von den Reserven. Der Status stammt aus der Befehlsliste. Auch bei „Bereit“ kann das Spiel die Aktion wegen eines fehlenden Ziels oder anderer Regeln ablehnen.

Die Zahlen 1 bis 4 folgen der Reihenfolge des Spiels. Die physische Taste hängt von deiner Steuerung ab. Der Trainer verändert keine Tastatureinstellungen.

## Manuell ändern

1. Lade eine Szene mit Sora in Grundform und warte, bis du außerhalb eines Kampfes wieder frei spielen kannst.
2. Wähle einen Platz und anschließend einen erlernten Zauber, ein angelegtes Item, „Platz leeren“ oder „Tauschen mit …“.
3. Klicke auf **Anwenden**. Wenn sich die zugrunde liegenden Daten ändern, wähle den Befehl erneut aus.

**Speicherwirkung** – Beim nächsten Speichern im Spiel wird die geänderte Belegung übernommen. Du kannst sie im Spiel oder hier wieder zurückstellen. „Reset All“ beendet laufende Effekte und lässt die manuelle Belegung bestehen. Die Menüprüfung kann länger warten als das Spiel, zum Beispiel wenn noch ein Kampfziel oder ein Magieeffekt eingetragen ist.

## Vorübergehende Runde

Wähle ein verfügbares Paar oder **Alle vier sperren**. Die manuelle Runde endet nach 30 Sekunden und lässt sich vorzeitig stoppen. Bei einem Tausch aktiviert die Eingabe des ersten Platzes den zweiten Befehl und umgekehrt. Die Befehlsübersicht kann weiterhin die normale Belegung zeigen. **Aktuelle Runde** zeigt das Paar und die Wirkung. Das normale Befehlsmenü bleibt verfügbar. In dieser Runde ändert der Trainer weder den Speicherstand noch das Inventar. Wenn du im Spiel ein Item oder einen Zauber verwendest, gelten die normalen Kosten.

| Twitch-Reward | Standardpreis | Wirkung |
| --- | ---: | --- |
| Kurzbefehls-Check | 300 | Zeigt die vier regulären Plätze für Sora oder Roxas im Overlay. Bei leerer Belegung gibt es die Punkte zurück. |
| Kurzbefehle tauschen | 1.500 | Vertauscht für 30 aktive Sekunden ein zufälliges Paar verschiedener nutzbarer Befehle. Die Nummern stehen im Overlay. |
| Kurzbefehle sperren | 2.000 | Sperrt alle vier Kurzbefehle für 30 aktive Sekunden. Mindestens ein Platz muss nutzbar sein. |

Beide Twitch-Runden warten bis zu 60 Sekunden auf steuerbaren Sora in Grundform, verfügbare Kurzbefehle und das Ende laufender Drive- oder Befehlsherausforderungen. Nur der auslösende Reward kann seine Runde freigeben. Dafür gibt es **Twitch → Live**. Eine andere Form, ein Szenenwechsel, eine neue Belegung oder der Verlust der Trainerverbindung können die Runde vorzeitig beenden. Neue Rewards schaltest du in **Twitch → Rewards** selbst ein.

## Prüfstand

Für die unterstützte Steam-Fassung wurden die originalen Befehlsdaten, die Menüroutinen und die Eingabeverarbeitung mit IDA und lokalen Prüfprogrammen verglichen. Getestet wurden künstliche Spielzustände, die gerenderte Oberfläche und simulierte Twitch-Einlösungen. Das tatsächliche Timing im Spiel, Tastenbelegung und Verhalten mit anderen Mods bleiben unbestätigt. Es gab keinen Eingriff in einen laufenden Spielstand und keine echte Twitch-Einlösung.

Falls in der aktuellen Spielsitzung bereits eine ältere Trainerkomponente geladen ist, speichere und starte KH2 vor dem Verbinden neu.

[Datentabellen](research/shortcuts-data-20261212/README.md) · [Menü und manuelle Belegung](research/shortcuts-native-20261212/README.md) · [Temporäre Eingaben](research/shortcut-round-20261212/README.md)
