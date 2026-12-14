# MP, verbleibende Aufladung und Einmalaktionen

Die Auswertung vom 12. Dezember 2026 bezieht sich auf das Steam-Original mit dem SHA-256-Wert `9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed`. IDA wurde mit einer separaten Kopie der Datenbank benutzt. Alle Codeadressen sind hexadezimale RVAs. Die Feldoffsets im Text sind dezimal.

## Erste Auswahl, spätere Abbuchung

Die [Zaubertabelle](../magic-data-20261212/README.md) und die [Menüauswahl](../magic-native-20261212/README.md) bestimmen die Anzeige. Eine weitere Verfolgung der Aufrufe erklärt, warum sich die MP einer laufenden Aktion verändern können.

1. `3B1E90` und `3B22D0` nehmen nach der Zielprüfung `3B6950` den Befehl über `3D7F30` in den Auftrag ab +8 auf. Das Kostenbyte der CMD-Zeile bei +28 geht an +13, also +5 innerhalb des Auftrags.
2. `3A89A0` übergibt den Auftrag aus der Steuerstruktur des Akteurs an `3D6FC0`. Bei Ausführungsart 2 kopiert der Magiepfad das Kostenbyte nach Actor+3416 und startet `3A9DD0`. Andere Befehlstypen haben andere Wege. Ein gesetztes Byte allein identifiziert keinen Zauber.
3. `3C6150` und `42BE40` prüfen das Bit 4 in Actor+1736. `3D7E90` übergibt den negierten Bytewert an `3D3CF0` und löscht den vorgemerkten Betrag. Die neue Aktion wartet bei einem noch gesetzten Betrag.
4. `3D3CF0` liest den Status an Actor+1472. Die Feldsumme aus MP und vorzeichenbehafteter Änderung wird bei `3D3D6A` mit JNS geprüft. Bei genau null folgt in dieser Funktion die normale Addition `3C0890`. Erst ein negativer Saldo ruft `3C20A0` auf. Die Dauer kommt aus dem Float an [Actor+328]+28, im Maschinenbefehl nach XMM1 geladen. Eine spätere Änderung durch andere Spielroutinen bleibt möglich.
5. `3C20A0` initialisiert STATUS+448 und +444 mit der Dauer und setzt MP bei +384 auf null. `3C1D10` prüft +448 > 0. `3C20E0` bildet den Quotienten aus +444 und +448. `3C0DE0` addiert XMM1 zu +444, begrenzt auf 0 bis +448 und führt nur bei null die abschließende Auffüllung aus. `3C0890` verrechnet positive MP während einer Aufladung anders als im Leerlauf. Die MP-Spende steht daher nur außerhalb einer Aufladung zur Verfügung.

## Vertrag und Grenzen

Der veröffentlichte Slot 666 enthält einen einmal verwendbaren ganzzahligen Wert unter 2⁵². Er gehört zur beobachteten Figur, Sitzung, Szene, Magieauswahl und MP-Leiste. Der verbleibende Timer darf weiterlaufen. Eine neue Dauer, eine Zunahme der Restzeit, ein geänderter MP-Wert oder ein Wechsel von Spieler oder Gebiet verwerfen den Auftrag. Der native Handler prüft den Zustand erneut und vergleicht danach das Ergebnis. Der Test der normalen MP-Verrechnung nutzt die bereits geprüften Bytes von `PlayerHealthPins.inl`. Für den Timer kommt der gesamte 77 Byte lange Abschnitt aus `MagicTimerPin.inl` hinzu.

Befehl 1666 erwartet den Einmalwert und die Auswahl 0, 1 oder 2. Die restlichen sechs Felder müssen null sein. Nur steuerbarer Sora in Grundform mit bestätigter MP-Leiste ist zulässig. Eine Magiesperre des Trainers, die Gebietssperre oder dauerhaft volle MP verhindern die Aktion. Der Aufruf wechselt keine Form und ändert kein Regelbit.

| Auswahl | Bedingung | Ergebnis |
| --- | --- | --- |
| 0 | Kein Aufladen, MP unter Maximum | Vorzeichenbehaftete Addition bis höchstens +30 und höchstens zum Maximum |
| 1 | Kein Aufladen, mindestens 2 MP | Hälfte abgerundet. Mindestens 1 MP bleibt erhalten |
| 2 | Aktive Aufladung, mindestens 10 % Restzeit | Die Hälfte der zum Aufrufzeitpunkt verbleibenden Zeit wird abgezogen. Die Gesamtdauer bleibt gleich |

Eine sehr kleine Restzeit unter 0,0001 internen Einheiten ist ausgeschlossen. Die Prozentanzeige wird abgerundet. Ein inaktiv wirkender Restwert null bei noch positiver Gesamtdauer gilt weiterhin als laufende Aufladung. Bei ausbleibender Bestätigung wird eine Twitch-Einlösung nicht erneut gesendet. Eine Erstattung kann bei verlorener Bestätigung auch nach schon ausgeführter Aktion erfolgen.

## Reproduktion

Vom Projektstamm aus in PowerShell mit dem Pfad der originalen EXE als `$Exe` ausführen.

```powershell
python -B docs/research/magic-pulse-20261212/verify.py $Exe
.\tests\KH2Trainer.Bridge.Tests\run-tests.ps1 -Suite MagicPlannerTests,MagicPulseTests,PlayerBridgeTests
```

Der Prüfer vergleicht 22 IDA-Bereiche, zehn direkte Aufrufe und Sprünge, vier vollständige Bytefolgen und drei Instruktionsfolgen gegen das Original. Die Tests verwenden synthetischen Speicher und Ersatzfunktionen für die Spielaufrufe. Getestet wurden unter anderem die MP-Grenzen, ein fortschreitender Timer, Zustandswechsel, Mehrfachzustellung, abweichende Codebytes und unbestätigte Änderungen. Eine Messung im laufenden Spiel und echte Twitch-Einlösungen stehen aus.