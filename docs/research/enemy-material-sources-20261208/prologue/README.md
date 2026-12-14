# Die Beute der drei Niemande im Prolog

Die regulären Beutezeilen werden beim Laden des Gegners ausgewählt. Sobald Roxas’ Prolog endet, gelten die in der ersten Datenspalte angegebenen Basiswahrscheinlichkeiten. Eine bestimmte Angriffsart oder ein bestimmter Finisher wird in den drei registrierten Todesaktionen nicht abgefragt.

| Gegner | Außerhalb von Roxas’ Prolog | Während Roxas’ Prolog |
|---|---|---|
| Dämmerling / Dusk | Zwielichtsplitter / Twilight Shard, 10 % | Potion, 10 %, ab dem Schatzkistenereignis am Ort der inneren Ruhe. Davor enthalten beide verwendeten Preiszeilen keine Gegenstände. |
| Kriecher / Creeper | Duktilsplitter / Dense Shard, 8 % | Die Preiszeile enthält keine Gegenstände. |
| Meuchler / Assassin | Zwielichtstein / Twilight Gem, 12 % | Hi-Potion, 5 %. |

Das Modell prüft die Geschichte beim Initialisieren. Das gilt auch bei abweichender Spielfigur. Der Raumkatalog weist mögliche Begegnungen aus. Ob ein bestimmtes Kampfprogramm gerade geladen ist, welche Gegner im Kampf erscheinen und ob die allgemeine Beuteausgabe greift, bleibt spielzustandsabhängig. Die Preise betreffen Gegenstandsplätze. Andere Belohnungen, etwa Kugeln, haben eigene Felder.

## Originalnachweis

* Das Objektverzeichnis, Bar-Mitglied m_ex und das Jiminy-Tagebuch binden die drei Skripte an die Objekt-IDs 318, 317 und 309. Die Raumprogramme nennen diese IDs in 41, 17 und 14 Räumen.
* BDX-Aufruf 0:15 ruft über den nativen Deskriptor bei RVA 0x752EF0 den Handler bei RVA 0x41DB60 auf. Dieser gibt das von RVA 0x39A980 gelesene Fortschrittsbit zurück. IDA und der portable PE-Prüfer bestätigen die Adresse. Die Marker 2267 und 2256 tragen im originalen dbg/progress-tt.dbg die Namen ROXAS_START und ROXAS_END. Das Ausnahmefenster ist geöffnet, wenn der erste Marker gesetzt und der zweite ungesetzt ist.
* Beim Dämmerling hat Flag 2122 Vorrang vor Flag 2091. Flag 2122 trägt den Namen 313_END_L. Die US- und DE-Fassung von tt32 verbinden das Setzen mit Ereignis 313, Programm 155. Jiminy-Eintrag 18258 verbindet es mit der Schatzkiste, die die große Tür erscheinen lässt. Flag 2091 heißt SCENARIO_1_END. Seine exakte Spielerhandlung wurde hier nicht zugeordnet. Die betroffenen älteren Preiszeilen haben beide leere Gegenstandsplätze.
* Alle drei Modellskripte schreiben die Zeile in Objekt-Arbeitsfeld +28 und reichen denselben Wert in die Initialisierung zurück. Die registrierte Aktion dead gibt das Feld bei einem nichtnegativen Wert an BDX 1:92 weiter. Die ausführbare Datei führt die anschließende allgemeine Ausgabe durch.
* Alle 16 Kombinationen der vier Fortschrittsflags werden für jedes Modell aus den dekodierten Originalbefehlen ausgeführt. Dazu kommen Prüfungen der Modellhashes, der Originalgegenstände, der 72 Raumverweise sowie der drei deutsch/englischen Quellhinweise. Die 81 vom bisherigen Klassifizierer erkannten Modelle/Skripteinträge werden wie zuvor gezählt. Die drei zusätzlich geprüften bedingten Skripte kommen getrennt hinzu.

Die Daten der manuellen Materialsuche führen die drei möglichen regulären Drops mit dem Storyhinweis auf. Die Twitch-Materialjagd behält ihre Auswahl auf Quellen mit geklärter aktueller Bedingung beschränkt. Der Prologstatus wird für diese Erweiterung nicht live gelesen.

Die [maschinenlesbaren Originalbelege](reference.json) enthalten die acht Preiszeilen, Bezeichnungen, Fundwahrscheinlichkeiten, Journal- und Raumreferenzen, BDX-Adressen, Originalhashes und alle 48 Testfälle. Der [Gesamtlauf](../reproduce.ps1) erzeugt dieselben Daten direkt aus der Steam-Installation.

