# Gehäuse v2

Separat bereitgestellte mechanische Überarbeitung des Ladecases, zugeordnet
am 07.12.2026. Die bisherigen Gehäusedateien im übergeordneten Verzeichnis
bleiben unverändert erhalten. Die Nutzerstudie und die bisherigen mechanischen
Prüfungen beziehen sich auf die vorherige Ausführung, nicht auf diese Revision.

## Vier Gehäuseteile

| Datei | Teil und Herkunft |
| --- | --- |
| [Gehaeusekoerper_v2.stl](Gehaeusekoerper_v2.stl) | Gehäusekörper einschließlich seiner Haltestrukturen. Aus `Body` und zwölf zugehörigen Teilvolumen des gelieferten ZIP-Exports zusammengefasst. |
| [Deckel_v2.stl](Deckel_v2.stl) | Deckel einschließlich der beiden äußeren Scharnierstege. Aus `Top`, `Hinge Left` und `Hinge Right` des ZIP-Exports zusammengefasst. |
| [Hauptinlay_v2.stl](Hauptinlay_v2.stl) | Separat gelieferte Datei `Part Studio 1 - Part 1 17.stl`, unverändert übernommen und passend benannt. |
| [Deckelinlay_v2.stl](Deckelinlay_v2.stl) | Separat gelieferte Datei `Part Studio 1 - magnet-4.stl`, unverändert übernommen und passend benannt. |

Der ZIP-Export enthält mehrere CAD-Teilvolumen, nicht 17 separat zu druckende
Gehäuseteile. Für Gehäusekörper und Deckel wurden die ursprünglichen
Dreiecksdatensätze bei unveränderten Koordinaten in jeweils einer STL-Datei
zusammengefasst. Es erfolgten keine Skalierung, Verschiebung, Rotation,
Reparatur oder boolesche Vereinigung. Beide Dateien enthalten deshalb
weiterhin mehrere Teilvolumen und sind im Slicer als jeweils gemeinsames
Gehäuseteil zu behandeln. Nicht automatisch in separat zu platzierende
Objekte zerlegen. Beim Import Millimeter verwenden und vor dem Druck die
Schichtvorschau sowie die Verbindung der Teilvolumen kontrollieren.

## Änderungen gegenüber der vorherigen Ausführung

- Der mittlere Scharniersteg am Deckel entfällt, die beiden äußeren Stege
  wurden verbreitert.
- Die Scharnierstege an Deckel und Gehäusekörper sind rohrförmig ausgeführt.
  Ein durchgeschobenes Stück Filament mit 1,75 mm Durchmesser bildet die Achse.
- Zusätzliche Magnete mit 5 × 5 × 2 mm an den beiden Deckelecken und den
  gegenüberliegenden Positionen des Inlays sollen die Zuhaltekraft bei
  montierten Earwings erhöhen.

Diese Angaben beschreiben die vom Projektinhaber mitgeteilte Überarbeitung.
Aus ihnen wird keine erneute Bewertung durch die Teilnehmenden oder eine
quantitativ nachgewiesene höhere Scharnierfestigkeit bzw. Zuhaltekraft abgeleitet.

## Quellen und Druckhinweise

Der ursprüngliche Export liegt unverändert unter
[`quellen/Part Studio 1-54.zip`](<quellen/Part Studio 1-54.zip>).
Die darin enthaltene ältere Datei `Part Studio 1 - magnet.stl` wurde nicht
in die vier aktuellen Gehäuseteile übernommen. Maßgeblich für das Deckelinlay
dieser Revision ist die separat gelieferte Variante `magnet-4`, hier
`Deckelinlay_v2.stl`. Die Einzeldateien im Quellenarchiv sind nicht zusätzlich
als weitere Gehäuseteile zu drucken.

[manifest.json](manifest.json) dokumentiert die Originalzuordnung,
Zusammenfassung, Dreieckszahlen und SHA-256-Prüfsummen.
Neue STEP-Dateien, eine parametrische CAD-Historie und ein V2-Druckprojekt
wurden für diesen Dateisatz nicht mitgeliefert. Die älteren STEP-Dateien und
das ältere Bambu-Studio-Projekt dürfen daher nicht als aktuelle V2-Dateien
interpretiert werden. Druckausrichtung und erforderliche Stützstrukturen
sind anhand der neuen Geometrien im Slicer zu prüfen.

Bei der Montage Magnetpolung, mechanische Passung und freie Bewegung des
Deckels kontrollieren. Die magnetische Deckelerkennung nach dem Einsetzen
aller Magnete erneut prüfen: `HALL RAW:1` bei geöffnetem und `HALL RAW:0`
bei geschlossenem Deckel. Die grundlegende Elektronikmontage ist in
[ASSEMBLY.md](../../../docs/ASSEMBLY.md) beschrieben; deren ältere
Scharniermontage ohne Filamentachse gilt nicht für v2.

Eigene Konstruktionsanteile unter MIT, siehe
[LICENSES.md](../../../LICENSES.md). Die Veröffentlichung der Dateien ist
keine Produkt- oder Sicherheitsfreigabe.
