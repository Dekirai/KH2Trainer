# Materialbelohnungen der XIII-Pilze

Im Minispiel-Tagebuch lassen sich die fünf Materialstufen für jeden der zwölf bewerteten XIII-Pilze ablesen. Der dreizehnte Pilz hat dort keinen eigenen Rekord. Beim ersten Pilz ruft das Spiel die erste Materialzeile ab 40 Punkten auf. Bei 70 Punkten sind vier Zeilen erreicht, darunter der erste Ruhekristall. Bei 90 Punkten kommt der zweite Kristall hinzu. Bei Nummer 4 endet der Versuch bei 100 Punkten. Die vierte Stufe gibt ab 85 Punkten einen Ruhekristall. Die im Skript hinterlegte fünfte Grenze von 999 Punkten ist im normalen Versuch unerreichbar. Für Nummer 8 sind die letzten beiden Materialgrenzen 85 und 95 Treffer. Der Waffenwurf benutzt zusätzliche Schwellen.

Die zwölf Originalskripte aus den jeweiligen MDLX-Dateien setzen ihre eigenen sechs Grenzwerte und den Punkte- oder Zeitmodus. Für die Materialstaffeln werden die ersten fünf Werte verwendet. Die Skripte vergleichen bei Punkten den Zähler von Mission 0 mit der Untergrenze und bei Zeiten die aufgerundete Sekundenzahl mit der Obergrenze. Bei jeder erreichten Stufe fordern sie ihre Preiszeile und alle niedrigeren Preiszeilen an. Ein eigener Zufallszweig behandelt die Waffen. Die Funde stammen aus den Standarddaten der Steam-Version 1.0.0.2.

Die Zeilen 166 bis 170 der Preistabelle von KH2 enthalten der Reihe nach Ruhesplitter, Ruhetropfen, Ruhestein, Ruhekristall und einen weiteren Ruhekristall. Für diese Gegenstände steht im Original jeweils 100 als Basisprozentsatz. Die Traineranzeige beschränkt sich auf Synthesematerialien. Zeile 166 kann außerdem ein Zelt und einen Driver, Zeile 169 einen weiteren Driver vergeben. Im Spiel werden die Gegenstände über den normalen Beutepfad erzeugt. Eine Missionsregel oder der Rettungsmodus kann Gegenstandsdrops unterdrücken.

## Reproduktion

Mit `read-mushroom-prizes.ps1 -Game <Spielordner> -Output <Arbeitsordner>` werden 17 Originalressourcen aus den Steam-Archiven gelesen. Das Skript benutzt die lokal installierten OpenKh-Bibliotheken und den BDX-Decoder. Es schreibt die dekodierten Skripte und ein kompaktes Belegverzeichnis in den angegebenen Arbeitsordner. Die Referenzfassung des Verzeichnisses ist `original-mushrooms.json`.

`python build-mushroom-prizes.py <Arbeitsordner> <Arbeitsordner>/original-mushrooms.json <Ausgabe.json>` prüft die Zuordnung der Argumente zum Schwellwertspeicher und die Kontrollflüsse aller 120 Punkte- und Zeitvergleiche einschließlich der angeforderten Preiszeilen. Sie vergleicht jedes Tagebuchziel mit dem Eintrag im Originaljournal und rekonstruiert die UI-Ressource. `verify-exe.py <EXE>` überprüft die in IDA gelesenen Codebereiche, den nativen Preisaufruf sowie den Missionszähler und die Zeitumrechnung.

## Grenzen der Gegnerzuordnung

Weitere Originaldaten wurden an 290 Feind- und Bossmodellen untersucht. Diese enthalten 237 unterschiedliche BDX-Skripte. Vom Ereigniseinstieg aus ließen sich 139 passende native Aufrufe in 17 Skripten über direkte Kontrollflüsse finden. 99 dieser Aufrufe besitzen unmittelbar davor ein eindeutiges konstantes Preisargument. Die Skripte können zusätzliche Aktionen per Namen registrieren. Die beschriebene Pilzroutine wurde deshalb auch in allen zwölf einzeln dekodierten Skripten geprüft.

Alle 229 fest installierten Gegnerparameterzeilen haben für den Beuteindex bei Offset 88 den Wert null. Ein generelles Dropversprechen für einen gewöhnlichen Gegner bräuchte den tatsächlich ausgewählten Wert aus seinem aktiven Skript oder dem Laufzeitkontext. Die Pilztabelle stützt sich auf die in den Originalskripten ausdrücklich angeforderten Preiszeilen.
