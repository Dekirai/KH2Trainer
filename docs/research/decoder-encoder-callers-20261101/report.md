# Ptr32-Encoder: konkrete Aufrufer und Threadgrenzen

Der ausgewählte Motion-Workerpfad kodiert nicht nur Actor-Zeiger, sondern auch **Adressen temporärer Ereigniseinträge auf dem Worker-Stack**. Diese Kodierung findet bereits vor der Suche nach einem Event-27-Handler statt. Ein vorhandenes Event-27-Skript ist dafür also keine Voraussetzung. Der Befund benennt einen konkreten möglichen Registrierungsweg zur gemeinsamen 64-Slot-Regionstabelle; er beweist keinen tatsächlich aufgetretenen konkurrierenden Tabellenfehler.

Die bereits akzeptierte Abschlussbarriere bleibt unverändert: Vor der normalen Rückkehr von `3BEEC0` wartet `130130` auf die sechs Motion-Worker. Diese Grenze schließt den ausgewählten Motion-Batch ab. Sie sperrt weder beliebige andere Encoder-Aufrufer noch den separaten Ressourcenworker.

## Umfang und Belegqualität

Untersucht wurden 20 vollständige, bereits vorhandene IDA-Körper erneut gegen die Original-PE: **1.568 aufgezeichnete Instruktionen und 6.288 Körperbytes**. Davon sind 83 Bytes explizite Nichtinstruktionsbereiche. Es wurden keine neuen Körper als vollständige Neuanalyse ausgegeben. Die sieben Claims in `report.json` sind begrenzte Aussagen zu Encoder-Eingaben, Callreihenfolge und Threadgrenzen innerhalb dieser wiederverwendeten Körper.

Die vom Root bereitgestellten direkten Xref-Abfragen sind jetzt vollständig für ihren jeweiligen Abfrageumfang:

| Ziel-RVA | Seiten | Codeverweise | `.pdata`-Verweise | Einordnung |
|---|---:|---:|---:|---|
| `4AD240` | 19 | 1.822 | 1 | Nullable-Wrapper; jeder Codeverweis gegen Originalbytes geprüft |
| `4AD280` | 1 | 32 | 1 | Zweiter Nullable-Wrapper; hier keine zusätzliche Caller-Semantik geschlossen |
| `4AD390` | 1 | 2 | 0 | Tailjumps aus genau den beiden aufgezeichneten Wrappern |

Das sind insgesamt 1.856 bytegeprüfte direkte Codeverweise, keine 1.856 vollständig verstandenen Aufrufer. Die zwei `.pdata`-Referenzen sind als originale Runtime-Function-Einträge geprüft. Das alte `xrefs.json` enthält gekürzte Vorschauen für beide Wrapper; ausschließlich sein vollständiger Zwei-Zeilen-Unterabschnitt für `4AD390` wird verwendet. Die Wrapperdaten stammen aus den separaten vollständigen Dateien.

Der zusätzliche Scan von sechs ausdrücklich benannten älteren Belegdateien umfasst 165 unterschiedliche Körper und 71 direkte Encoderkanten. Er ist ein endliches Vorwissen-Inventar, keine zweite unabhängige Whole-Image-Closure. Beide Inventare und ihre Herkunft sind getrennt gespeichert.

## Ein Encoder-Aufruf ist nicht automatisch ein Tabellenstore

Die ausgewählten 20 Körper enthalten 29 Aufrufe von `4AD240`, außerdem die zwei Wrapper-Tailjumps zum Core. Alle 29 Aufrufe sind mit Eingabeankern und Zielstores in `evidence.json/encoderCallClassifications` einzeln eingeordnet:

| Eingabe | Anzahl | Bedeutung |
|---|---:|---|
| Explizit null | 13 | Der Wrapper gibt null zurück; Initialisierung und Encoder-Core werden nicht aufgerufen. |
| Dekodierter Listen-Nachfolger | 6 | Weitergabe eines bereits dekodierten Links; kann ebenfalls null sein. |
| Objekt-/Listenzeiger | 7 | Unter den gewöhnlichen gültigen Objektvorbedingungen ein Kandidat für Regionregistrierung. |
| Temporärer Stack-Ereigniszeiger | 1 | Der ausgewählte Workerpfad reicht einen Eintrag aus seinem eigenen Stack weiter. |
| BAR-Basis | 1 | Erstfixup kodiert die übergebene BAR-Adresse. |
| Berechnete Payload-Adresse | 1 | Dekodierte BAR-Basis plus roher Entry-Offset. |

Auch bei einer Nichtnull-Eingabe schreibt `4AD390` nur dann eine Regionsbasis, wenn sein Scan einen freien Slot erreicht. Ein vorhandener passender Slot wird ohne Store wiederverwendet. Null-Resets, gewöhnliche Linkübertragungen und echte mögliche Erstregistrierungen dürfen deshalb nicht als gleichartige Writer gezählt werden. Die akzeptierte Init-/Abort-/CRT-Analyse wird hier nicht erneut geöffnet.

## Controller- und Actor-Listen

`3C8000` kodiert beim Anhängen den neuen Knoten und schreibt das Ergebnis nach `vorherigerTail+68`; die übrigen beiden Encoderstellen setzen den Knoten-Link auf null. `3C73C0` kopiert bei Entfernung einen dekodierten Nachfolger in den Vorgänger und setzt den entfernten Link auf null. Diese `+68`-Stores betreffen Listenknoten, nicht allein aufgrund des gleichen Offsets das Controller-Framefeld.

Der Actor-Queuepfad in `3BFD30` arbeitet entsprechend mit `Actor+2708`: ein Actor-Encode und zwei Null-Resets. `3BEEC0` enthält im synchronen und im späteren Batchabschnitt jeweils eine Decode→Encode-Übertragung und einen Null-Reset.

Für die Nebenläufigkeitsfrage ist die Reihenfolge entscheidend: Nach dem Fünferdispatch bei `3BF199` kann der aufrufende Pfad noch `3BF201` erreichen, bevor er bei `3BF284` die abschließende Barriere aufruft. Der Worker nimmt den kopierten Job unter seinem Queue-Mutex, gibt diesen bei `1300D1` frei und ruft erst danach bei `1300E5` den Callback auf. Dieser Queue-Mutex umfasst die Encoderarbeit des Callbacks somit nicht. Eine echte zeitliche Überschneidung zweier Erstregistrierungen wurde nicht beobachtet.

## Der zusätzliche Stack-Encoder auf dem Worker

Die vollständigen Körper schließen die ausgewählte Kette:

`3BEEC0 → 12FDB0 / 130030 → 3BF4E0 → 3BFAB0 → 3C6AA0 → 3B5E80`

`3C6AA0` verwendet Ereigniseinträge ab `RSP+0x60` mit Schrittweite `0x20`. Bei einem gesetzten Ereignisflag und einer gegenüber der vorherigen ID-Liste neuen ID übergibt es den Actor in `RCX` und den lokalen Eintrag in `R8`. Ist `Actor+1456` nicht null, kodiert `3B5EB0` den Actor, `3B5ED0` den Ereigniszeiger. Die Ergebnisse werden als `@ADR`, die ID als `@INT` in drei Argumenten angeordnet. Erst danach ruft `3B5F00` die Event-27-Routine `3E1840` auf.

Die Suche nach dem passenden Handler erfolgt erst innerhalb von `3E1840` bei `3E186B`. Daher muss kein Event-27-Handler existieren, damit die beiden Argumentzeiger kodiert werden. Der Stack des aktuellen Motion-Workers ist eine konkrete zusätzliche Eingabequelle für den Encoder. Daraus folgt weder eine eigene 32-MiB-Region für jeden Worker noch, dass seine Region zu diesem Zeitpunkt noch nicht registriert ist.

Nur die weitere Route `3E1840 → 3E1C80` benötigt ein positives Handlerergebnis. Die dortige Entfernung eines abgeschlossenen nicht-ersten VM-Kindes enthält eine weitere Decode→Encode-Linkübertragung und einen Null-Reset. Das ist eine zusätzliche bedingte Route; sie ist keine Voraussetzung für die beiden vorangehenden Argument-Encodes.

## Cache, Requestabschluss und BAR-Fixup

`39DD70` kodiert in seiner sortierten Liste vorhandene Köpfe und neue Knoten, überträgt einen dekodierten Nachfolger und setzt leere Links auf null. `3A0710` lädt den alten Requestkopf in `RCX`: Auf dem leeren Zweig bleibt der getestete Nullwert über zwei reine Speicherstores hinweg bis zum Encoder-Aufruf erhalten. Auf dem nichtleeren Zweig wird genau der geladene Kopf kodiert. Ein unmittelbar davorstehendes `xor ecx,ecx` ist deshalb kein notwendiges Merkmal eines beweisbaren Null-Encodes.

Beim gewöhnlichen abgeschlossenen Kind-1-Request ruft `3A0790` zuerst `3A6840` auf, danach den Requestcallback und erst dann die Unlink-/Free-Schritte mit weiteren Encoderaufrufen. Der vom Worker veröffentlichte Zustand 2 beendet dieses Intervall noch nicht. Für den bereits akzeptierten unveränderten Requesttask mit Kontext 0 gilt: Consumer-Return liegt vor dem ausgewählten originalen Update-Return und `OnFrame`. Die Bedingungen desselben Managers, Callbacks und Taskkontexts bleiben bestehen. Der Worker kann unabhängig weiter an Requests im Zustand 0/1 arbeiten; ein Callback kann neue Arbeit einstellen.

`3A6840` kodiert beim ersten Fixup die BAR-Basis nach Header+8. Ein Entry mit Größe 0 erhält einen Nullwert; sonst wird `Decode(BAR+8) + roherOffset` kodiert und der Entry-Zeiger ersetzt. Bestimmte Typen rufen denselben Fixup rekursiv auf. Andere typabhängige Callees bleiben hier undurchsichtig.

Die 83 Tailbytes dieses Körpers sind anhand des gepinnten ursprünglichen Source-Spans getrennt: ein Alignmentbyte, neun Sprungtabellen-DWORDs und 46 Fallindexbytes. Der Verifier prüft sämtliche Originalbytes, Indexgrenzen, Sprungziele und die rekursiven Fälle `1,17,20,30,46`; er zählt diese Bytes nicht als Instruktionen.

## Konsequenz für einen späteren Kopierscope

Die Motion-Barriere und der unveränderte synchrone Consumer-Return sind brauchbare Grenzen für ihre jeweiligen ausgewählten Routen. `g_gameThread`, ein leeres lokales Observer-Zählwerk oder Requestzustand 2 reichen dagegen nicht als globale Decoder-Serialisierung aus. Vor einer Produktionsfreigabe muss ein Anbieter tatsächliche relevante Registrierungen und die bereits bekannte Initialisierung erfassen oder ausschließen. Bei nachträglicher Installation bleiben ältere ungezählte Aufrufe gesondert zu behandeln.

Von den 1.854 direkten Wrapper-Codeverweisen sind hier 29 lokal klassifiziert; die übrigen 1.825 erhalten keine pauschale Threadzuordnung. Insbesondere schließt diese Studie weder alle indirekten Calls noch Ressourcenaliase, Fiber-/Yieldpfade, fremde Modifikationen oder Bootstrap vollständig. Keine native Funktion wurde ausgeführt, kein Spiel/Twitch/Save verändert und keine Produkt- oder globale Forschungsdatei bearbeitet.

## Reproduzierbare Prüfung

Im Repository ausführen:

```
py -3 -B artifacts/decoder-encoder-callers-20261101/scan-known.py --check
py -3 -B artifacts/decoder-encoder-callers-20261101/verify.py --check
```

Die Prüfungen binden die Original-EXE mit SHA256 `9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed`, die wiederverwendeten Quellen, vollständige Xref-Seiten, sämtliche ausgewählten Körperbytes, Instruktionsgrenzen, 85 ausdrückliche Anker, 29 Callklassifikationen und 35 Claim-Referenzen. `manifest.json` friert die Dateien dieses Studienordners ein. Der frühere `CHECKPOINT.md` bleibt als ausdrücklich überholter Unterbrechungsstand erhalten.


## Documentation import and independent review

The frozen study and independent review, including both manifests, are preserved byte-for-byte in `evidence.zip`. `provenance.json` maps each normalized body to its archived source. Existing complete IDA instruction lists are wrapped as one page; the original bytes, data and alignment spans remain separate from instruction counts. No new capture or semantic assertion is added.

The imported report contains 7 bounded claim records backed by 20 complete bodies, including reused evidence. These are occurrence counts; global coverage deduplicates by function address. `EvidenceNormalization` records every link adaptation, including sections preserved in `evidence.json` and raw files retained inside the archive. Run `verify.py --check` for read-only archive, original-PE, normalization and reference checks. The archived scripts retain their original paths.
