# MSET-Holder: lokale Besitz- und Bereinigungsreihenfolge

Stand: 2026-11-01. Eingefrorener statischer Studienstand für unabhängigen Review; noch keine unabhängige Akzeptanz. Maßgebliche begrenzte Aussagen stehen in `report.json`; alle dortigen EvidenceRefs lösen innerhalb von `evidence.json` auf.

Der normale Actor hält seine MSET-Referenz im eingebetteten Holder. Sein Controller übernimmt dieselbe Basisadresse, ohne dafür eine zweite Cache-Referenz anzufordern. Der untersuchte spezielle Konstruktor kann zusätzlich eine eigene MSET-Referenz erwerben und als primäre Controller-Bank veröffentlichen. Zwei kleine Bereinigungsfunktionen geben die primäre Bank vor dem normalen Vorabbau frei. Diese lokalen Reihenfolgen sind belegt; daraus folgt keine vollständige Reihenfolge aller Actor-Callbacks und keine sichere Lebensdauer beliebig gespeicherter Zeiger.

## Eingabe und Methode

Original: `E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-\KINGDOM HEARTS II FINAL MIX.exe`, SHA-256 `9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed`, Imagebase `0x140000000`. Adressen im folgenden Text ohne Imagebase sind RVAs.

26 vollständige Bodies wurden aus den gepinnten Studien `motion-resource-binding-20261011`, `actor-destruction-boundary-20261013`, `app-timer-dispatch-20261008` und `drive-preconstructor-20261007` wiederverwendet. `motion-cache-read-scope-20261011` bleibt die unveränderte Vorarbeit zur Lesegültigkeit. Die acht Quelldateien stehen mit SHA-256 und Bytezahl in `dependencies.json`; jede wiederverwendete Funktion trägt zusätzlich ihren ursprünglichen Recordpfad und Recordhash.

Nur drei fehlende kleine Bodies wurden frisch über den Root-Proxy aus der bestehenden IDA-Session `kh2_motion_20261101` erfasst: `3E6230`, `3EF4A0`, `3EF990`. Die unveränderten Antworten enthalten vollständige `insn_query`-Seiten, Funktionsgrenzen, Bytes und Decompilertext. Sessionnachweise nennen den bereitstehenden Worker PID 5648, die bestehende Datenbank und das Analyse-Ready-Flag. Es wurde kein zusätzlicher IDA-Worker geöffnet und keine Datenbank verändert.

`prepare.py` überprüft den SHA-256 der Originaldatei, ordnet alle Bereiche über die PE-Sektionen zu und vergleicht jedes Bodybyte. Capstone 5.0.7 decodiert jede IDA-Instruktion erneut. Die Seitengrenzen, Zeilenzahlen und Vollständigkeitsflags werden geprüft; zusätzlich muss die tatsächliche Instruktionsabdeckung den gesamten Body erreichen. Ein alleiniger `cursor.done` genügt ausdrücklich nicht. Die aktuelle Stichprobe enthält keine separaten Nichtinstruktionsspannen innerhalb der Bodies.

| Umfang | Ergebnis |
|---|---:|
| Vollständige Bodies | 29, davon 3 frisch und 26 wiederverwendet |
| Instruktionen | 1.357 |
| Bodybytes / Instruktionsbytes | 6.226 / 6.226 |
| Nichtinstruktionsbytes innerhalb der Bodies | 0 |
| Descriptor-Daten | 2 Bereiche, zusammen 104 Bytes |
| Begrenzte Aussagen / EvidenceRefs | 12 / 50 |
| Exakte ASM-Anker | 105 |
| Explizite Operand- und Zielprüfungen | 152 |
| Vollständige abgefragte Xref-Listen | 7 |

Die gemeinsame Proxyantwort enthält außerdem 12 Bytes bei `5C5D38` für die parallele Controllerstudie. Sie werden ebenfalls gegen das Original geprüft, sind aber unter `auxiliaryData` ausdrücklich von den hiesigen Daten- und Claimzahlen ausgeschlossen. Die Zeichenkette `obj/%s.mset` wird zusätzlich unmittelbar über die originale RIP-relative Referenz gegen 12 PE-Bytes einschließlich Nullterminator geprüft. Das ist eine zusätzliche Prüfung der Namensreferenz, kein weiterer IDA-Datencapture.

## Holder und gewöhnlicher Actor

Hier ist `H = Actor+2320 (0x910)` und `C = Actor+344 (0x158)`. Der Holder enthält Kategorie bei `H+0`, Kennung/Flags bei `H+4`, den Objekt-Datensatz bei `H+8` und Ressourcenbasen bei `H+16`, `H+24`, `H+32`. Die optionale MSET liegt bei `H+32`, also `Actor+2352`.

`3E61C0` setzt Kategorie auf −1, Kennung und die drei Ressourcenzeiger auf null. Der vollständige Body schreibt nicht auf `H+8`. `3B3200` ruft diese Initialisierung vor `3E63D0` auf. Setup `3E63D0` gibt vorhandene `+16`, `+24`, `+32` in dieser Reihenfolge ab, setzt die Ressourcenfelder zurück, nimmt den übergebenen Objekt-Datensatz oder sucht ihn und veröffentlicht Kennung und Datensatz vor dem Sprung nach `3E6120`. Die zusätzliche bedingte Funktion `39D250` bleibt hier eine nicht aufgelöste Abhängigkeit.

`3E6120` erwirbt die Ressource für `H+16` und gegebenenfalls `H+24` mit der Holder-Kategorie. Beim optionalen MSET-Erwerb erhält `39CC40` dagegen Kategorie −1. Die Veröffentlichung an `H+32` folgt erst nach dessen Rückkehr. `39E1E0` behandelt −1 als Kategorie-Wildcard. `39CC40` erhöht das WORD bei Cacheknoten+2 und liefert dessen Basis bei +88. Der Body ist kein defensiver Loader für beliebige oder fehlende Ressourcen; eine gültige passende Cachebelegung ist eine notwendige Vorbedingung.

Der Kategorie-Wechsel `3E6370` gibt wiederum `H+16`, `H+24`, `H+32` ab, schreibt danach die neue Kategorie, nullt Kennung und Ressourcenfelder und springt nach `3E6120`. `H+8` bleibt dabei erhalten. Eine spätere gleiche Basisadresse beweist daher keine ununterbrochene Referenzhaltung.

Im gewöhnlichen Konstruktor `3DA940` wird `Actor+2352` gelesen und, falls ungleich null, an `3C8460(C, Basis)` übergeben. Der gesamte Setter besteht nur aus `mov [rcx],rdx; ret`. Die normale primäre Controller-Bank ist hier also ein geliehener Verweis auf die Holder-Referenz. Das ist keine Aussage über sämtliche späteren Primär- oder Override-Schreiber.

## Geliehene Motion- und Objektzeiger

Der frisch vervollständigte Holder-Getter `3E6230` liest `H+32`. Ist Header+12 Bit 0 gesetzt, versucht er bei nichtnegativer Variante zuerst Index `4*id+variant`; danach prüft er die Alternativen `4*id+3`, `+2`, `+1`, `+0`. Ohne dieses Headerbit nutzt er `id` direkt. Aus der gewählten verschachtelten BAR wird Type 9, Index 0 gesucht und der kodierte Zeiger aus Entry+8 dekodiert. Kein zusätzlicher Cache-Erwerb und keine Entry-Länge werden zurückgegeben. Die vollständige abgefragte Xref-Liste zeigt direkte Aufrufe aus `2FEB20`, `2FF480` und `2FF660`; deren Bodies und Bedeutung werden hier nicht geschlossen. Insbesondere wird kein direkter Einsatz dieses Getters für den gewöhnlichen Sora behauptet.

Die bereits belegten Getter `3E62E0` und `3E6310` liefern Type-4- beziehungsweise Type-7-Zeiger aus `H+16`, ebenfalls ohne eine weitere Cache-Referenz. `3B3200` speichert Type 4 bei `Actor+2696 (0xA88)`. Das Ergebnis dessen virtuellem +64-Callback wird bei `Actor+1968 (0x7B0)` gespeichert; es wird hier ausdrücklich nicht als weiterer direkter BAR-Zeiger ausgegeben. Der Type-7-Zeiger landet im vorhandenen Nichtnullpfad bei `Actor+2016 (0x7E0)`.

Frühe gemeinsame Bereinigung `3B43C0` gibt zuerst den Holder über `3E61E0` ab. Danach benutzt sie das gespeicherte Type-4-Objekt und `Actor+1968` für dessen virtuellen +72-Callback. Erst nach diesem Aufruf nullt sie `Actor+2696`. Der Descriptor-Einstieg `3B2DB0` zeigt dieselbe lokale Reihenfolge, erhält den Actor aber in RDX. Dies belegt die Verwendung gespeicherter Verweise nach dem Cache-Dekrement; es beweist weder deren unabhängige Lebensdauer noch eine bereits erfolgte physische Freigabe.

## Zusätzlicher MSET-Erwerb und spezieller Descriptor

`3EF750` ruft zuerst `3DA940`, setzt anschließend den speziellen Descriptor und lässt den eingebetteten Holder über `3E6370` neu erwerben. Bei nichtleerem ausgewähltem Namen formatiert es `obj/%s.mset`, ruft `39CC40` mit Kategorie −1, veröffentlicht die zurückgegebene Basis mit `3C8460` als `C+0` und ruft erst danach `3C8E90(parentC, childC)` auf. Das ist ein zusätzlicher Erwerb gegenüber dem Holder, auch wenn beide Erwerbe dieselbe Basis liefern sollten. Die genaue Child-Liste ist Gegenstand der parallelen Controllerstudie.

Der leere Namenszweig überspringt sowohl den zusätzlichen Erwerb als auch den primären Setter. Ob und unter welchen Aufrufer-Invarianten jede spätere primäre Freigabe mit einem erfolgreichen zusätzlichen Erwerb zusammenpasst, ist hier nicht bewiesen. Diese Pfadgrenze wird nicht durch eine angenommene erfolgreiche Konstruktion ersetzt.

Die Descriptor-Indirektion ist vollständig aufgeschlüsselt: `3EF79A` ist **LEA** auf `74E4A8`, kein Laden des dortigen QWORDs. Diese Descriptor-Objektadresse geht an den Pointer-Encoder `4AD240`; dessen Ergebnis wird an `Actor+0` geschrieben. Das erste QWORD des Descriptor-Objekts zeigt auf Tabelle `5C9408`. Die originalen 96 Tabellenbytes enthalten bei Offset +48 den Zeiger `3EF4A0` und bei +72 `3EF520`.

Der vollständige 34-Byte-Body `3EF4A0` erhält den Actor in RDX, ruft `3C7880(Actor+344)` auf und springt danach nach `3DABE0`, nun mit Actor in RCX. Der zweite vollständige 34-Byte-Body `3EF990` erhält den Actor direkt in RCX und zeigt dieselbe lokale Aufrufreihenfolge. Für `3EF990` wird hier keine bestimmte Descriptor- oder Konstruktoridentität behauptet. Bei beiden Wrappers sind die tatsächlichen Sprungadressen aus ASM maßgeblich; die Adressmarker des Decompilers stehen teilweise bereits auf dem davorliegenden Stackabbau.

`3C7880` gibt eine vorhandene primäre Bank über `39DA10` ab und nullt `C+0` erst nach der Rückkehr. Es nullt im vollständigen lokalen Body weder `C+8` noch `C+24` oder Holder-Felder. `39DA10` sucht den Cacheknoten anhand dessen Basis bei +88 und addiert `0xffff` zum WORD bei +2. Der Body enthält keine eigene Payload-Freigabe; er ist ebenso wenig ein defensiver Helfer für beliebige unbekannte Basen.

## Grenzen der Bereinigungsreihenfolge

Normaler Vorabbau `3DABE0` ruft zuerst `3C7300(C)`, danach über `3B43C0` die Holder-Freigabe auf. Die Controller-Bereinigung behandelt einen separaten DWORD-Zähler, Soundhandles, ihre Liste und einen optionalen Callback. Sie nullt lokal nicht ausdrücklich primäre Bank `C+0` oder Motion `C+24`; transitive Callback-Writes sind damit nicht ausgeschlossen.

Die gemeinsamen Destruktoren `3B3D60` und `3B2B80` zeigen eine andere lokale Reihenfolge: erst Holder-Freigabe, danach Controller-Destruktor `3C63C0`. Letzterer ruft erneut `3C7300` und springt anschließend zum hier nicht geschlossenen `3C7040`. Aus dieser Reihenfolge folgt nicht, dass ein vorheriger Vorabbau zur Laufzeit ausgefallen wäre.

Die +48-Tabellenzuordnung beweist keine globale Dispatch-Reihenfolge. Der +72-Eintrag `3EF520` und Child-Unlink werden getrennt untersucht. Ebenso bleiben andere Holder-Aufrufer, Unterklassen, Allokatorpfade, Rückruftransitivität und Namens-/Erfolgsinvarianten offen. Es wurde kein Live-Rennen, Use-after-free oder Absturz beobachtet.

Die bereits akzeptierte normale Barriere `3BEEC0 → 130030-Callbacks → 130130 wartet auf alle sechs Worker` bleibt bestehen. Ressourcen-Worker sind ein anderer Gültigkeitsbereich. Das Cache-WORD ist keine Relokationssperre; die Provider- und Lesebereichsanforderungen werden hier nicht gelockert. Der aktuelle 440-Byte-Controller-Vergleich bleibt unverändert; ein kleinerer 76-Byte-Zeuge bleibt ausschließlich ein Vorschlag.

## Nachprüfung und mögliche Verwendung

`py -3 -B artifacts/motion-holder-lifecycle-20261101/verify.py` prüft den eingefrorenen Stand einschließlich Manifestmitgliedschaft, Abhängigkeiten, Originalbytes, ASM-Ankern, entscheidenden Operanden und Sprungzielen sowie allen 50 EvidenceRefs. `freeze.py` prüft standardmäßig ebenfalls nur; ein vorhandenes Manifest wird nicht überschrieben. Der selbst ausgeführte Prüflauf steht in `verification.json`. Ein unabhängiger Review ist der nächste Schritt.

Die Ergebnisse eignen sich als Grundlage, um spätere Motion-Beobachtung, Ressourcenwechsel und Bereinigungsprüfungen an den richtigen Besitzer zu binden. Sie rechtfertigen noch keinen zusätzlichen Hook, keine Änderung an der produktiven Kopierfreigabe und keine dauerhafte Verwendung der zurückgegebenen Zeiger. Produktquellen, Pakete, Spiel, Saves, Twitch und globale Coverage wurden durch diese Studie nicht verändert.


## Documentation import and independent review

The frozen study and independent review, including both manifests, are preserved byte-for-byte in `evidence.zip`. `provenance.json` maps each normalized body to its archived source. Existing complete IDA instruction lists are wrapped as one page; the original bytes, data and alignment spans remain separate from instruction counts. No new capture or semantic assertion is added.

The imported report contains 12 bounded claim records backed by 29 complete bodies, including reused evidence. These are occurrence counts; global coverage deduplicates by function address. `EvidenceNormalization` records every link adaptation, including sections preserved in `evidence.json` and raw files retained inside the archive. Run `verify.py --check` for read-only archive, original-PE, normalization and reference checks. The archived scripts retain their original paths.
