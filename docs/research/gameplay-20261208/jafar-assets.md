# Dschafars Flugwege in den Ruinen im Sand

Im Agrabah-Raum `al14` tritt das Kampfobjekt `N_AL070_BTL` in drei verschiedenen Missionsaufstellungen auf. Zwei davon enthalten einen Flugweg. Der jeweils höchste Zielindex aus dem Objektskript entspricht dem letzten gespeicherten Wegpunkt. Die Daten stammen aus den Originalressourcen der lokalen Steam-Installation.

| Kampfprogramm | Mission | Angeforderte Spawn-Sets | Gruppe mit Objekt 1593 | Entity-Serial | Argument 1 | Pfad in dieser Gruppe |
| --- | --- | --- | ---: | ---: | ---: | --- |
| `0x0A` | `AL14_MS_K` | `b_60` | 12 | 55 | 0 | Kein Pfad |
| `0x0B` | `AL14_MS_L` | `b_62`, `b_92` | 279 in `b_62` | 42 | 1 | ID 0, Serial 381, Flag 0, 14 Punkte |
| `0x0C` | `AL14_MS_M` | `b_63`, `b_93` | 300 in `b_63` | 45 | 2 | ID 0, Serial 493, Flag 0, 3 Punkte |

OpenKh liest die Programmauswahl aus dem BAR-Eintrag `btl` vom Typ `AreaDataScript`, die Objekte und die zugehörigen Wege aus `AreaDataSpawn` mit `SpawnPoint.Read`. Die Missionsarchive L und M enthalten denselben 594 Byte langen `al14`-BDX-Eintrag (SHA-256 `fd3a5c4d9f35d15688bdcb5c668e5654cbf2b9558f2e5b000e63e661f9fd147a`). Ihre Kampfprogramme laden verschiedene Aufstellungen. Mission K enthält dagegen den 648 Byte langen `ms_d`-Eintrag.

## Wegziele im Objektskript

Der `Bdx`-Eintrag `n_al` in `obj/N_AL070_BTL.mdlx` ist 10 468 Byte lang und hat SHA-256 `5c2f3097009299f8d33c24cdd16734196f6c2306393a675df8d3b73aad0161ea`. Event 1 steigt an Wort-PC 873 ein. An PC 909 und 1185 fragt das Skript über Bank 1, Funktion 39 den indizierten Actor-Wert 1 ab. Bei Wert 1 wählt der Helfer an PC 1500 abhängig von seinem weiteren Argument ein Ziel. Unter 2 ergibt sich Index 4, von 2 bis unter 4 Index 9, ab 4 Index 13. Der Aufruf an PC 1154 übergibt das Ergebnis an Bank 5, Funktion 13. Bei Actor-Wert 2 und einem gesonderten Helferergebnis über `1000.0` übergibt PC 1218 Ziel 2. In beiden Pfaden folgt ein Aufruf von Bank 5, Funktion 3 mit `10.0` (PC 1163 und 1227).

| Missionsaufstellung | Zielindex | Koordinaten X, Y, Z in Spielwelteinheiten, auf zwei Stellen gerundet |
| --- | ---: | --- |
| `b_62` | 4 | −5769.68, −752.13, −16248.79 |
| `b_62` | 9 | 4622.61, −1796.14, −23282.83 |
| `b_62` | 13 (letzter Punkt) | −9987.24, −833.20, 904.61 |
| `b_63` | 2 (letzter Punkt) | −25940.04, −6411.00, 11399.32 |

Der native Setter bei RVA `0x551840` schreibt den gewünschten Index in das Pfadobjekt bei `+152`. Die Wegaktualisierung bei `0x54FC84` liest den aktuellen Gleitkomma-Cursor bei `+24` und vergleicht seine ganzzahlige Komponente mit dem Ziel. Die gespeicherten Spawnargumente 1 und 2 passen zu beiden Skriptzweigen. Die vollständige Übertragung von `Entity.Argument1` in den dort gelesenen Actor-Wert und die tatsächliche Ankunft am Endpunkt wurden in diesem Durchgang nicht beobachtet. Das Erreichen des letzten Arrayelements allein belegt keinen Missionsabschluss. Die unveränderten nativen Codebereiche sind in [ida-spans.json](ida-spans.json) erfasst.

## Namen und Abdeckung

`00place.bin` ordnet `al[14]` die Nachrichtenkennung `0x8200` zu. Die Nachricht `0x0200` in den Systemtabellen heißt „Ruinen im Sand“ und „Sandswept Ruins“. Die Objekttabelle führt 1593 als `N_AL070_BTL` und 137 als `N_AL070_MATSU`. Der Jiminy-Charaktereintrag 212 verweist ausdrücklich auf **137**. Sein Titel `0x2D9C` lautet „Dschafar“ beziehungsweise „Jafar“. Die Zuordnung der Kampfvariante stützt sich auf die gemeinsame Modellkennung `N_AL070`; der Tagebucheintrag nennt direkt die andere Variante.

Der Prüflauf untersucht alle 16 US-Raumarchive `al00` bis `al15`. OpenKh konnte 220 von 224 Spawn-Sets vollständig lesen. Alle drei Treffer lagen in `al14`; `al08` blieb für `m_00`, `m_10`, `m_11` und `m_20` offen. Es gab keinen Spielstart und keine Änderung von Spiel- oder Speicherdaten.

## Reproduktion

In PowerShell 7 `./verify-jafar-assets.ps1 -Game 'E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-'` im Verzeichnis dieses Berichts ausführen. [Das Prüfskript](verify-jafar-assets.ps1) liest 27 Originaldateien direkt aus `Image/dt` über die HED-Verzeichnisse und PKG-Archive. Es gibt deren SHA-256, lokalisierte Texte, alle Wegkoordinaten, die drei Kampfprogramme und die relevanten BDX-Instruktionen als JSON auf der Konsole aus. SHA-256 des ursprünglichen `ard/us/al14.ard` ist `52ba9b10b88f112590d78cc619f1eee95bbff4e755174183e07456cb60213ad7`.
