# Gegner-EXP, Erfahrungs-Boost und Verursacher

Die Vorschau lässt sich vor dem letzten Treffer nur bedingt vorhersagen. Die Sperre und die Bonushöhe stammen von der aktuell gesteuerten Figur. Ob KH2 den Bonus tatsächlich anwendet, entscheidet eine zweite Prüfung am gespeicherten Verursacher des Treffers. Ein Partner kann den normalen EXP-Ertrag auslösen, auch wenn sein Treffer die Bonusbedingung verfehlt.

## Aktive Höhe

Der Zugriff bei RVA `3D7470` liefert den Ability-Bereich bei STATUS +464. Die Initialisierung `4016B0` schreibt bei `4016CB` das DWORD `0x01010303` an Bereich +48. Das letzte Byte, STATUS +515, startet bei **1**. Die Sprungtabelle für Ability 401 erreicht bei `401893` ein einzelnes Byte-Inkrement. Eine aktive Kopie ergibt ×2, zwei ergeben ×3. Im geprüften Pfad gibt es keine ausdrückliche Obergrenze von ×3. Ein manipuliertes Byte oder doppelte Einträge belegen keine regulär erreichbare Kombination. Ein Nullwert ist nach regelgerechter Initialisierung verdächtig.

* `3C1D90` initialisiert den Bereich und berücksichtigt Ausrüstung über `3C1190`. `3E3EF0` liest den Werteindex je nach Gegenstandsart bei +6 oder +4. Die 151 Wertezeilen im Original enthalten je eine Quelle für Ability 401 und 404. Unter 535 Gegenstandszeilen führen diese Werte zu **Möwenflügel** (489, Werteindex 132, Erfahrungs-Boost) und **Siegesbeweis** (544, Werteindex 149, Keine Erfahrung).
* `4014A0` prüft 80 Charaktereinträge und bei vorhandener Form 24 Formeinträge. Das höchste Bit markiert die Aktivierung. Im Charakterpfad unterdrückt ein vorhandener Formdatensatz Einträge mit einem gesetzten Byte beim Item-Offset +6. Bei den Abilities 401 und 404 steht dort null. Soras reguläre Lernstufe für 401 ist 9 mit Schwert, 17 mit Schild und 7 mit Stab. Die Lernstufe allein garantiert keine Aktivierung.
* `401A35` löst die Ability-ID in der Gegenstandstabelle auf und setzt deren Flag. **Keine Erfahrung** (404) hat Flag 116. Der Test bei `3ED15E` liest STATUS +476 als DWORD und prüft Maske `0x100000`. Das sperrt den gesamten Gegner-EXP-Ertrag. Flag 113 von Erfahrungs-Boost verrät nur die Anwesenheit. Die Höhe steht bereits in STATUS +515.

## Verursacher und Ausnahmen

1. `3ED110` sperrt bei gesetztem Missionsbit `0x400` im WORD am Deskriptor +4. Der aktuell gesteuerte Actor muss in der laufenden Actor-Liste stehen und bei +288 die Maske `0x10080000` frei haben. Seine Charakter-ID aus dem Objekt bei +76 muss der von `3E2E60(0)` entsprechen. Dazu kommt die Prüfung auf Keine Erfahrung.
2. Der gewöhnliche Todespfad `410AF0` liest den gepackten Verursacher bei Gegner +3384. Der Konstruktor `410940` leert dieses Feld. `410700` und `411060` setzen es aus dem Attackeneintrag +12. `410D60` übernimmt über das verschachtelte Feld +28 und dann +12 denselben Quelltyp. `411300` schreibt auch explizit übergebenen Actor-Bezug, unter anderem beim Skriptaufruf 2:97 über `431EC0`. Das Nachbarfeld +3392 besitzt einen zusätzlichen Filter bei Actor +1244 und wird hier nicht zur EXP-Berechnung gelesen.
3. Der Attackenkonstruktor `3CF830` belegt +12 und +16 anfänglich mit Argument 2 und +20 mit Argument 3. In einem Sonderzweig ändert er +16 auf den aktuellen Spieler. Die unmittelbare Zuordnung der Quelle bei +12 bleibt davon getrennt. Bei Kopien oder Doppelgängern reicht die optische Ähnlichkeit für keine Vorhersage. Für eine konkrete Kopie müssten ihre gespeicherte Quelle und deren Flags beobachtet werden.
4. Die zwei direkten IDA-Aufrufer von `4109B0` bei `4273C9` und `427C9B` übergeben den aktuellen Spieler als Quelle. Die zwei DWORDs bei `5D5728` referenzieren Gegnerzeilen 36 und 37 mit 15 und 50 Prozent. Das bedeutet keine allgemeine Zuordnung aller Tode zum Spieler.
5. Beide Vergabewege prüfen den Quellen-Actor über `3BA720` und sein DWORD bei +1736 mit Maske `0x80`. Sie verlangen hier keine Zeigergleichheit mit dem aktuellen Spieler. Der Basiskonstruktor `3A7A40` setzt dieses Bit und registriert den Spieler. Nur bei bestandener Quellenprüfung und **aktuellen Spieler-HP höchstens 50 Prozent** wird der Bonus angewandt. Die Schwelle stammt aus `pref/sstm` +324 relativ zum Datenbeginn. Die HP bezieht die Vergabe aus dem Spieler-STATUS, den Multiplikator aus demselben STATUS.
6. Bei Mickey setzen `415670` und `4158C0` das Spielerbit über den Basiskonstruktor. Die Rettung nutzt über `3E2E40` den MEMT-Eintrag bei +36. Alle vorkommenden Rettungsmodelle (91, 792) haben Charakter-ID 4. In den 37 Originalzeilen kommen bei Hauptslot +16 nur die Charakter-IDs 1, 14 und 6000 (Cursor) vor. Deshalb scheitert die Rettung bei unverändertem Hauptslot schon am Charaktervergleich. Roxas (14) kann diesen mit passendem Hauptslot bestehen. Die Kontrolle verwendet die aktuelle Objekt-ID-Zuordnung und bleibt bei eigenen Mods von den tatsächlich geladenen Daten abhängig.

## Gutschrift und Grenzen der Prüfung

Zuerst wird der Ertrag aus Kampfstufenbasis und Gegnerprozentwert aufgerundet. Auf Veteran reduziert KH2 einen positiven Wert danach auf abgerundete 75 Prozent, mindestens 1. Erst dann multipliziert es bei bestandenen Bedingungen den Betrag. `3ECF30` addiert diesen auf den gemeinsamen Zähler bei RVA `9ACF90` und begrenzt die Summe auf 9.999.999. Die Stufenschleife endet bei 99. Die tatsächlich hinzugefügten Punkte können dadurch unter dem Betrag für die Anzeige liegen. Bei 600 Grund-EXP, Veteran und ×3 ergäbe sich ein möglicher Betrag von 1.350. Bei einem bisherigen Stand von 9.999.899 passen davon noch 100 in den Zähler.

## Reproduktion

Die Belege stammen aus einer eigenen IDA-Kopie und dem SHA-256-geprüften Steam-Original. Die drei Dateien neben dieser Anleitung prüfen 35 IDA-Bereiche mit 10.728 Bytes und lesen die Originalarchive über OpenKh. Das Ergebnis ist statisch. Es gab keinen Spielstart und keine Beobachtung eines konkreten Treffers. Gültige Actor-Zeiger in beliebigen Spielszenen, sämtliche indirekten Aufrufer und jede denkbare spätere Änderung einer Trefferquelle sind damit nicht nachgewiesen.

```powershell
python -B verify-bonus.py "E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-"
```

Der Aufruf verwendet PowerShell 7.4 oder neuer und das gemeinsame `../enemy-material-sources-20261208/native/original_pe.py`. Bei getrennter Ablage lässt sich der Ordner des gemeinsamen Helfers mit `--native` angeben.
