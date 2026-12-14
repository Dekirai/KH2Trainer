# Händler, Preise und Standorte

Die Steam-Fassung von KH2 Final Mix enthält 21 benannte Händler mit 59 unterschiedlichen käuflichen Waren. Der Händlerberater lässt sich auf Deutsch und Englisch nach einem Gegenstand durchsuchen und zeigt Händler, Orte und Preise. Ein geladener Sora-Spielstand ergänzt die bereits besuchten Händler und die freigeschalteten Materialien. Als Twitch-Einkaufstipp erscheint im Overlay eine Ware, die ein bereits besuchter Händler einem solchen Spielstand anbieten würde, zusammen mit Kaufpreis und Standort. Der Tipp prüft das Sortiment. Die Zahlungsfähigkeit des Spielers und die momentane Erreichbarkeit eines Raums sind davon getrennt.

## Beispiele aus den Spieldaten

| Ware | Kaufpreis | Verkaufspreis | Händler und Bedingung |
|---|---:|---:|---|
| Ability-Ring | 80 Taler | 40 Taler | Jessies Accessoire-Laden führt den Ring von Anfang an. Ihr Laden steht in Twilight Town in der Einkaufspromenade am Tram-Forum. |
| Äther | 120 Taler | 30 Taler | Tick, Trick und Tracks Item-Laden führt Äther im Grundsortiment. Wantz’ Item-Laden kann ihn von bereits besuchten Mogry-Läden übernehmen. |
| Pyropsplitter | 100 Taler | Unverkäuflich | 13 Mogry-Läden und Werkstätten führen ihn, sobald das Sammelziel von 30 abgegebenen Pyropsplittern freigeschaltet wurde. |

Alle 24 freischaltbaren Synthesematerialien haben den Verkaufswert null. Die native Menüprüfung sperrt den Verkauf bei diesem Wert. Deshalb zeigt die Oberfläche „Unverkäuflich“ an.

## Originaltabellen und Menücode

Die BAR-Einträge `03system.bin:shop`, `item` und `cmd`, die englischen und deutschen Systemnachrichten, die beiden Ortstabellen und 21 originale US-Raumarchive stammen aus den installierten HED/PKG-Dateien. Die Materialbedingungen stammen aus `menu/us/mixdata.bar:cond`. Die sieben regionalen Kopien dieser Tabelle sind im Synthese-Bericht als bytegleich belegt.

| Originalfund | Bedeutung |
|---|---|
| Shop-Tabelle, Version 7, Kennung `TZSH` | 21 Einträge zu je 24 Byte, 333 Inventargruppen zu je acht Byte, 404 Produktverweise zu je zwei Byte. Ein Gruppenoffset und die zugehörige Länge begrenzen das Sortiment jedes Händlers. |
| RVA `2FBA40` | Findet den gewählten Händler über das Command-Argument und setzt dessen Besuchsflag. Es übernimmt die Waren einer eigenen Gruppe mit negativer Bedingung (`0xFFFF`) oder gesetztem Gruppenflag. |
| RVA `2FBBB0`, `2FB7E0` | Acht Fachhändler mit Maskenbit 7 übernehmen zusätzliche Basiswaren aus bereits besuchten Mogry-Läden und Werkstätten. Der Warentyp muss zur Maske passen. Waffen, Rüstungen, Accessoires, Gebrauchsitems und Synthesematerialien haben die Masken 1, 2, 4, 8 und 16. Die 24 bedingten Materialgruppen werden von den Fachhändlern nicht übernommen. Doppelte Produkt-IDs erscheinen einmal. |
| RVA `3E38F0`, `3E3930` | Der Getter liest ein Einzelbit in DWORDs ab RVA `0x9ABC40` (`Save + 0x2390`). Der Setter setzt dieses Bit beim Laden eines Shops. Besuchsflags sind 41–56, 63–66 und 72. Die Materialfreischaltungen 73–96 entsprechen den 24 `cond.ShopUnlock`-Prämien. |
| RVA `2A17F0`, `2A254B`, `29CE96` | Der Shop verwendet das ausgewählte Command-Argument und den Original-Itemdatensatz. Die Preisanzeige und die Multiplikation mit der Stückzahl lesen bei Kauf das Word +12 und bei Verkauf das Word +14. |
| RVA `2A0680`, `29CFA0` | Für Einkauf prüft das Menü verfügbares Geld und die Grenze 99. Beim Verkauf muss der Verkaufswert positiv sein. Der native Abschluss verrechnet Gegenstand und Geld etwa bei `29D16D` und `29D188`. Der Trainer beobachtet die gespeicherten Freischaltungen. |

Die fünf Bits einer Warentypmaske und das Besuchsflag spielen unterschiedliche Rollen. Beispielsweise verkauft ein besuchter Mogry Äther als Teil seines eigenen Grundsortiments. Dadurch kann der Item-Fachhändler Wantz Äther zusätzlich führen, während das Grundsortiment eines Waffenhändlers durch diesen Besuch nur um Waffen erweitert wird.

## Standorte und Reichweite

Für jeden Händler verbindet der Extraktor dessen eindeutiges Shop-Argument mit einer `cmd`-Zeile des Ausführungstyps 127. Anschließend sucht er dieselbe Command-ID am Interaktionsobjekt eines zugehörigen Raums. Der Spawn-Satz muss von mindestens einem Area-Programm geladen werden. Die Texte der belegten Räume stammen aus `msg/{us,gr}/place.bin` und `msg/{us,gr}/sys.bar`. Die Weltnamen verwendet der Trainer aus dem bereits belegten Weltwörterbuch.

Es ergeben sich 28 Händler-Raum-Paare, 30 platzierte Interaktionsobjekte und 198 Programmverweise. Bei zwei unterschiedlichen Raum-IDs mit gleichem Originalnamen zeigt die Oberfläche den Namen einmal. Beispiele sind die zwei Dorf-Varianten im Land der Drachen und die zwei Varianten von „Beim Trödler“ in Agrabah. Die Einzelbelege bleiben mit Bereichs-SHA, Objekt, Command, Spawn-Satz, Raum-ID und Programm-ID in `src/KH2Trainer.Core/Data/MerchantStores.json` erhalten. Ein Händler kann abhängig von der Story in verschiedenen Räumen auftreten.

## Reproduktion

PowerShell 7 und die beiden mit der lokalen Modding-Installation verfügbaren OpenKh-Datenleser werden für die Archivextraktion benötigt. Die Befehle im Dokumentationsordner lesen die installierten Archive erneut und vergleichen das Ergebnis mit den tatsächlich eingebetteten Daten und 16 mit IDA beobachteten Stellen der Original-EXE.

```powershell
& .\read-shop.ps1 | Set-Content -Encoding utf8 -LiteralPath "$env:TEMP\kh2-shops.json"
& .\read-shop.ps1 -AreaLocale gr | Set-Content -Encoding utf8 -LiteralPath "$env:TEMP\kh2-shops-gr.json"
python verify-shop.py --originals "$env:TEMP\kh2-shops.json" --german "$env:TEMP\kh2-shops-gr.json"
```

Die Gegenprobe mit den 21 deutschen Raumarchiven ergab dieselben Händlerobjekte, Command-IDs und 198 Programmverweise. Der native Test isoliert alle 128 Einzelbits des betreffenden Bereichs in einem synthetischen Spielstand und prüft die exakte Übertragung der 45 ausgewählten Bits. Die WPF-Prüfungen vergleichen die angezeigten Sortimente aller Händler bei acht verschiedenen Flagkombinationen mit dem ursprünglichen Auswahlverfahren. Die Twitch-Prüfungen verwenden einen simulierten Spielstand und testen Kaufpreis, Standort, Sprache, Overlay-Text und Rückerstattungen.
