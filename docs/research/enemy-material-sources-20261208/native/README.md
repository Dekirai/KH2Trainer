# Standardbeute von Klappersoldat und Schattenlurch

Die deutsche Jiminy-Liste benennt Originalobjekt 301 als Klappersoldat (Text 11932) und 302 als Schattenlurch (11934). Auf Englisch heißen sie Soldier und Shadow. Der Klappersoldat hat im Standardwurf zwei unabhängige Materialplätze mit 8 % Finstersplitter und 4 % Lunasplitter. Der Schattenlurch würfelt auf 4 % Finstersplitter. Das sind Basiswerte vor Gruppenboni und Sonderregeln.

## Ursprung der ID

| Objektmodell | Registrierung in OBJ_INIT | Konfiguration im Skript | Todesroutine | Preis-ID |
|---|---|---|---|---:|
| M_EX010, 301 | Aktion `dead` → L1939 | L4413, Kampfblatt 33, anschließend Work+28 = 1 | L1939 → L1946 | 1 |
| M_EX020, 302 | Aktion `dead` → L1601 | L4838, Kampfblatt 34, anschließend Work+28 = 2 | L1601 → L1608 | 2 |

Die Initialisierung setzt Work+28 zuerst auf −1. Der Konfigurationshelfer nimmt getrennte Argumente für das Kampfblatt und die Beute entgegen. Der Handler ruft Trap 1/92 nur auf, wenn Work+28 nicht negativ ist. Die Trap-Registrierung, die Übergabe durch den VM-Wrapper und die vier Kontrolltransfers sind gegen die hashgeprüfte Original-EXE verifiziert. `verify-shadow-soldier.py` reproduziert dies und prüft die tatsächliche BAR-Skriptidentität für vier M_EX010- und sechs M_EX020-Modelle einschließlich der eigenständigen Halloween-Variante. Für die zusätzlichen Modellversionen ist dies eine Bestätigung der Beute, nicht des angezeigten Namens.

## Native Entscheidung

* Die native Todesroutine RVA 0x410AF0 verarbeitet das Kampfparameterfeld an +0x58 als optionalen zweiten Eingang. Das Feld ist in allen 229 Original-ENMP-Einträgen null. Die eigenständige Skriptabfrage bestimmt die Standardbeute beider Gegner.
* Die VM-Trap bei 0x42C960 liest den Preisindex aus dem zweiten Argument. 0x3B6170 wählt den Ausgabeort am Objekt, 0x3DC170 verarbeitet die Beute und 0x3ECC70 sucht die PRZT-ID in der Tabelle mit 24 Byte pro Zeile. Bei unbekannter ID sucht das Spiel nach der Ersatz-ID 0x48.
* Der gewöhnliche Itemwurf erfolgt dreimal über die Item-/Prozentpaare ab PRZT+0x0C. Der Faktor beginnt bei 1 und addiert den Float-Wert +0x6C aus den Fähigkeitswerten jedes gültigen aktiven Gruppenmitglieds in den drei Plätzen. Jeder Platz erhält einen eigenen Zufallswurf. Der direkte Itemwurf wird übersprungen, wenn das globale Bit 0x400 gesetzt ist, beim alternativen Zweig mit Bit 0x200 oder wenn der aktive Spieler sein Objektflag 0x02000000 an +0x6C8 gesetzt hat. Die Spielerbezeichnungen für diese Flag-Zustände wurden hier nicht ermittelt.
* Die ursprünglichen Aktionen erfordern weder eine Beute-ID aus 00objentry noch aus mset oder memt. 00objentry ist für den Identitätsnachweis der Modelle relevant. Die EXE wurde statisch untersucht. Es wurde kein realer Kampf simuliert.

`native-prize-ida.json` enthält die IDA-Decompilierungen, `shadow-soldier-verified.json` die Rohbyte-Sprungziele der Originalfassung und die zehn Modell-/BDX-Hashes.

## Materialtruhen im Trainer

Quelle ist der originale 5.164-Byte-Abschnitt `03system.bin/trsr`, SHA-256 `a59fff0196b7607390abc72eecfd43f9eda21bd37a7c1b4a31b954878e3d36a4`. 160 der 317 physischen Truhen enthalten eines der 60 Material-Items. Ihre aufsteigend sortierten OverallChestIndex-Werte bilden vier Masken zu 40 Bits in den Slots 367, 374, 375 und 419. Der native Code vergleicht alle 430 Zeilen im bestehenden Auswertungsdurchgang mit den Originaldaten. Die Masken werden nur nach der bereits vorhandenen zweiten Prüfung von Save, Ort, Tabellenzeiger und Tabelleninhalt veröffentlicht. Die normale Schatzanzeige liest weiter das tatsächliche Item, auch bei Randomizern.

`verify-material-rows.py` prüft die Produktionskonstanten und die Fixtures. In synthetischem Gameplay-Speicher bestanden alle 252 Truhentests und alle 783 Bridge-Integrationsprüfungen. Der Mittelwert bei einer Originaltabelle mit 430 Einträgen lag bei 0,0267 ms über je 200 Veröffentlichungen. Eine unlesbare zweite Seite wurde nach rund 0,0007 ms verworfen. Die bestehende Referenz ohne Materialanzeige brauchte beim selben Messlauf je nach Tagebuchzustand 0,0272–0,0343 ms. Dies ist eine Mikrobenchmark des Speicherfensters, keine Spiel-FPS-Messung.

