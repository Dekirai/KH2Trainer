# Weitere direkte ResourceEntry-Verbraucher

## Ergebnis

Die vier untersuchten Lookup-Einstiege führen in den erfassten direkten Aufrufern erneut zu Texturpfaden. Zwei davon wählen benannte Texturen für `title_2ld` und `camp_2ld`: Der ResourceEntry dient zur Suche eines Replacement-Knotens; dessen Texturobjektzeiger wird anschließend im Zielobjekt bei Offset72 gespeichert. Ein weiterer Verbraucher verwendet die ResourceEntry-Suche nur als Entscheidung, ob ein Texturobjekt aufgeräumt wird.

Diese Pfade belegen keine gewöhnliche MSET-Reservation oder sichere Motion-Payloadlesung. Sie schließen aber die zuvor fehlenden direkten Verbraucher dieser vier konkreten Lookup-Abfragen enger ein.

## Direkte Referenzen

Alle Zahlen sind RVAs zum Image `0x140000000`; Feldoffsets im Text sind dezimal.

| Lookup | Erfasste direkte Codecaller | Lokales Ergebnis |
|---|---|---|
| `12DDA0` | `12A200` | Bereits geprüfter Texturaufbau; dessen vollständiger Body wird wiederverwendet. |
| `12DE20` | `2B40D0`, `303CD0` | Benannte title-/camp-Texturen; je ein ResourceEntry wird an den Replacement-Namensvergleich weitergegeben. |
| `12E230` | `12B770`, `12B960`, `12BA80` | Texturcleanup anhand kopierter Identifikatorwerte; der bisher fehlende mittlere Caller ist jetzt vollständig erfasst. |
| `12E310` | keine | Eine `.pdata`-Referenz ist nachgewiesen. Sie beweist keinen erreichbaren Verbraucher. |

Die Abfrage enthält sechs direkte Codekanten und zwei Datenreferenzen. Die Datenreferenzen sind im Original-PE als zwölfbytegroße `.pdata`-Einträge geprüft. Computed Calls, geänderte Laufzeitcodes und weitere Aliasübergaben sind von dieser endlichen Abfrage nicht abgedeckt.

## Konkrete Pointerfolge

1. `2B40D0` beziehungsweise der frühe ausgewählte Zweig von `303CD0` ruft `12DE20("title_2ld")` bzw. `12DE20("camp_2ld")` auf.
2. Bei Erfolg erhält `2B4200` den ResourceEntry und den gewählten PNG-Namen. Die Auswahlwerte1/2/3 nehmen title9/10/11 bzw. camp1/2/3; der Default nimmt title8 bzw. camp0.
3. `2B4200` beginnt bei ResourceEntry+1648, folgt ReplacementNode+8 und vergleicht den Namen ab ReplacementNode+16 byteweise bis zur Null. Es gibt den passenden Knoten oder null zurück. Der Body ruft keine Funktion auf und schreibt weder Liste noch Referenzzähler.
4. Die Caller lesen QWORD ReplacementNode+112 und übergeben diesen Zeiger an `191330`. Das andere Argument kommt aus `190970(...,8)` beziehungsweise `190970(...,0)`.
5. `191330` besteht vollständig aus `mov [rcx+72],rdx; ret`. Das Ziel speichert somit den Texturobjektzeiger. Der ResourceEntry wird auf diesen untersuchten Pfaden nicht selbst im Zielobjekt gespeichert.

Die jeweilige globale Auswahl wird bereits vor der ResourceEntry-Suche geschrieben. Das lokale Scheitern der Suche oder des Namensvergleichs rollt diesen Wert nicht zurück. Ob andere Spielpfade eine erneute Aktualisierung veranlassen, wird hier nicht untersucht.

Die späteren Rendering-/Zielobjektfunktionen sind nicht aufgeklärt. Insbesondere ist nicht belegt, wann Ziel+72 gelöscht wird oder ob das Ziel die Texturlebensdauer anderweitig besitzt. Ein nackter Zeigerstore ist keine Lifetime-Lease.

## Dritter Identifikator-Cleanupcaller

`12B960` traversiert die Texturliste ab Manager+24. Es überspringt Zustand DWORD+180 == -1. Sonst wird die Adresse Texture+88 an `12E230` gegeben; diese Lookupfunktion vergleicht zwei QWORDs mit ResourceEntry+520/+528. Ein nichtnull Ergebnis überspringt das Cleanup. Der Caller speichert oder dereferenziert diesen zurückgegebenen ResourceEntry nicht.

Beim null Ergebnis kann Byte+152 == 0 das Freigeben von Texture+104 erlauben; danach wird+104 nullgesetzt. `119A40` erhält Texture+112, anschließend wird+112 gelöscht. `12C930` wird aufgerufen; der Body entfernt die Textur bei vorhandenem Listeneintrag aus Manager+24/+32 und verringert Manager+40. Anschließend folgt Vtableslot0 mit zweitem Argument1. Rendererhelper und Destruktor bleiben eigene Grenzen. Die kopierten Identifikatoren ersetzen keine Allokationsgeneration.

## Belegumfang

- **5 frische vollständige Bodies:**735 Instruktionen,2.870 Originalbytes.
- **7 wiederverwendete vollständige Bodies:**601 Instruktionen,2.275 Originalbytes; Quelldateihashes stehen in `evidence.json`.
- **Gesamt:**12 Bodies,1.336 Instruktionen,5.145 Bytes; keine separat ausgesparten Nichtinstruktionsbytes in diesen zwölf Bodies.
- Zehn Originalstrings und zwei `.pdata`-Einträge:12 Datenbereiche,161 Bytes.
- 25 genaue Maschineninstruktionsanker, sechs verifizierte direkte Lookupkanten.
- Fünf begrenzte Funktionsclaims mit26 Referenzen in `report.json`; diese Zahl ist keine Aussage über fünf neu verstandene Funktionen im globalen Bestand.

Die lange Funktion `303CD0` ist in fünf Seiten mit120/120/120/120/66 Zeilen erfasst. Die ersten vier Antworten tragen `truncated=true`, obwohl ihr Cursor `done=true` meldet. Vollständigkeit folgt hier aus der lückenlosen, nicht überlappenden Instruktionsdeckung bis zum erfassten Funktionsende und dem Vergleich mit dem Original-PE. Der Decompilerkommentar an303DC1 ordnet einen Aufruf ungenau zu: Die Maschine ruft `2B4200` bei303DBC auf;303DC1 übernimmt erst RAX nach RBX.

IDA verwendete die bestehende gespeicherte Datenbank `KH2_round_20261007_lifetime.i64`; `session.json` hält den Ready-Zustand und die Herkunft fest. Die ausgewählten Bodies und Daten wurden unabhängig davon gegen die Original-EXE mit SHA256 `9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed` verglichen. Ready-Status und vorhandene Namenslabels beweisen keine vollständige Semantik des Spiels.

## Verwendung und nächste Grenze

Die Folge ResourceEntry → ReplacementNode → Texturobjekt → Ziel+72 beschreibt einen konkreten Ansatzpunkt für spätere UI-Texturmods. Vor einer Umsetzung müssen Ziel-/Texturlebensdauer und spätere Nutzung geklärt sein. Für Motion ist nun klarer, welche dieser direkten Lookupwege lediglich Texturen betreffen; die tatsächlichen MSET-Verbraucher und ihre zurückbehaltenen Aliase bleiben die nächste Frage.

Reproduktion: `py -3 -B artifacts/resource-lookup-consumers-20261101/verify.py --check`. Das prüft vollständige Bodies, Originalbytes, Abfrageseiten, Daten, direkte Kanten, Anker und Claimreferenzen. Es ist kein Laufzeit-, Race-, Gameplay- oder globaler Ownershipbeweis. Keine Produkt-, Dokumentations- oder Coverageintegration und keine Spiel-/Save-/Twitchänderung sind Teil dieser Studie.


## Documentation import and independent review

The frozen study and independent review, including both manifests, are preserved byte-for-byte in `evidence.zip`. `provenance.json` maps each normalized body to its archived source. Existing complete IDA instruction lists are wrapped as one page; the original bytes, data and alignment spans remain separate from instruction counts. No new capture or semantic assertion is added.

The imported report contains 5 bounded claim records backed by 12 complete bodies, including reused evidence. These are occurrence counts; global coverage deduplicates by function address. `EvidenceNormalization` records every link adaptation, including sections preserved in `evidence.json` and raw files retained inside the archive. Run `verify.py --check` for read-only archive, original-PE, normalization and reference checks. The archived scripts retain their original paths.
