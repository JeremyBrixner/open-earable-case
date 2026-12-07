# Montage und Verdrahtung – nachvollziehbarer Zwischenstand

Diese Anleitung sammelt belegte Angaben und trennt sie von noch fehlenden
Montagedetails. Keine Freigabe für ungeprüfte Fertigung oder unbeaufsichtigten
Betrieb. Ist-Bauteile und Abweichungen stehen in HARDWARE.md.

## 1. Mechanik vorbereiten

**Vor allen weiteren Montagearbeiten:** Die bestückte, spannungsfreie Platine
sichtprüfen und Versorgungsschienen gegen GND auf Kurzschlüsse prüfen. Akku,
USB und sonstige Versorgungen müssen getrennt sein. Ein kurzer Durchgangston
durch das Aufladen von Kondensatoren ist nicht automatisch ein Kurzschluss.

Originale STL-Archive und ergänzende STEP-Dateien stehen in
`hardware/mechanics/`; Zuordnung in dessen README.md. Der Prototyp besteht
aus **vier gedruckten Gehäuseteilen: Gehäusekörper, Deckel, Hauptinlay und
Deckelinlay**. Die Scharniergeometrien werden mit Gehäusekörper und Deckel
gedruckt. Die Anzahl einzelner CAD-Exportkörper ist keine Stückzahl der
benötigten Druckteile. Namen wie „Part 6“ oder „magnet“ bleiben unverändert;
daraus wird keine sichere Einbauposition abgeleitet. STEP enthält keine
Onshape-Historie.

Vor Montage Passung von Body, Top, Scharniergeometrien und Earable-Aufnahmen
spannungsfrei prüfen. Das gelieferte Bambu-Studio-Projekt enthält Profile,
Ausrichtungen und Platzierung; die ausgelesenen
Druckeinstellungen wurden am 30.10.2026 vom Nutzer als tatsächlich verwendet
bestätigt. Werte stehen in `hardware/mechanics/printing/README.md`.
Die funktionale Montage ist in der Ausarbeitung beschrieben:

- Gehäuseboden: Haltestrukturen für USB-C-Breakout und Hauptplatine;
  zwei zusätzliche Wände begrenzen die Akkuposition.
- Hauptinlay: führt die beiden Earables zu den auf der Platine sitzenden
  USB-C-Steckern und schließt den Elektronikraum ab. Es hält gemeinsam mit
  den Gehäusehaltern Akku und Platine in Position. Kleine Stege bestimmen
  den Abstand zwischen Platine und Inlay.
- Das Hauptinlay wird an der Gehäusewand geklemmt; der obere Gehäuserand
  dient als Anschlag. Es enthält die Aufnahmen für Hall-Sensor und Magnet.
- Deckel und Gehäuse werden über die integrierten gedruckten
  Scharniergeometrien ineinandergesteckt.
- Deckelmagnet: 10 × 5 × 2 mm, durch das separate Deckelinlay gehalten.
  Dieses sitzt geklemmt im Deckel und wird durch einen Überstand gehalten.
- Gegenmagnet im Hauptinlay: 5 × 5 × 2 mm. Der Hall-Sensor sitzt geklemmt
  in seiner Aufnahme im Hauptinlay und erfasst den Deckelmagneten. Nach
  Nutzerbestätigung vom 25.11.2026 zeigt seine Gehäuseoberseite nach oben
  zum Deckelmagneten. Vor endgültigem Befestigen stabilen RAW-Wert prüfen:
  Deckel offen = 1, geschlossen = 0.

Diese Funktionsbeschreibung ersetzt keine noch unbelegte Einzelzuordnung
jedes exportierten Namens „Part …“ zu einer Einbauposition. Die einzelnen
CAD-Teilvolumen sind nicht automatisch eigenständige Montagebaugruppen.

## 2. Elektronik bestücken und prüfen

KiCad-Projekt mit KiCad 10 öffnen; Standardbibliotheken installieren,
Projektbibliotheken siehe `hardware/electronics/LIBRARIES.md`. Historische
Gerber/BOM/CPL nicht stillschweigend mit einem neu exportierten Stand mischen.
Tatsächlich bestückten MDBT53-1M, DRV5032DUDBZR, NTC, Kühlkörper und weitere
Abweichungen gegen die Ist-BOM prüfen. Original-R24-Festwiderstand ist nicht
gleichbedeutend mit dem extern montierten Akku-NTC.

Foto des dokumentierten Prototypstands, kein Beleg aller späteren Änderungen:

![Bestückte Platine](images/pcb-components.jpg)

## 3. Verbindungen nach Schaltplan herstellen

### Anschlussübersicht

![Gezielt markierte Anschluss-Pads auf dem Originalfoto](images/pcb-connections-annotated-clean.png)

[Vektorfassung (SVG)](images/pcb-connections-annotated-clean.svg) ·
[Padreferenzen, Netze und Koordinaten](images/pcb-connections-pads.json)

Der Bildinhalt des Originalfotos bleibt unverändert; GPS-/EXIF-Metadaten
wurden für die Veröffentlichung entfernt. Die Beschriftung liegt als separate
Vektorebene darüber. Die 18 Padreferenzen, Netznamen und Layoutpositionen
wurden gegen `hardware/electronics/nordic.kicad_pcb` abgeglichen. Orientierung
wie abgebildet: Stecker-/Padseite, Antenne rechts. Nicht von der Bauteilseite
aus spiegelverkehrt anschließen. Das Foto zeigt den historischen Prototyp;
vor Arbeiten an einer anderen Revision die Netze erneut prüfen.

| Anschluss | Markierungen / Gegenstelle |
| --- | --- |
| SparkFun-USB-C-Breakout | 1 = VBUS, 2 = GND, 3 = D+, 4 = D−, 5 = CC1, 6 = CC2; jeweils gleichnamige Breakout-Anschlüsse verwenden |
| Akkupack | 7 = BAT+, 8 = BAT−/GND; tatsächliche Leitungs-Polarität vor Anschluss messen |
| Externer NTC statt R24 | 9 = R24/1, NTC-Netz; 10 = R24/2, GND; Widerstand R24 nicht parallel belassen |
| Hall-Sensor | 11 = Versorgung 3,3 V, 12 = GND, 13 = OUT; Sensor-Pinbelegung nach Datenblatt beachten |
| J-Link/SWD | 14 = SWDIO, 15 = SWCLK (SWDCLK), 16 = nRESET optional, 17 = VTref 3,3 V, 18 = GND |

Die Nummern sind **Markierungen im Bild, keine Pin-Nummern am J-Link-Stecker**.
Die physische Pinbelegung des verwendeten SEGGER J-Link BASE Compact V13
steht in [FIRST_FLASH.md](FIRST_FLASH.md#segger-j-link-base-compact-v13-anschließen).
Bei einem Adapter dessen Belegung zusätzlich prüfen.
VTref ist eine Referenz, kein Versorgungsausgang. Sämtliche
Lötarbeiten nur mit getrenntem Akku, USB und J-Link durchführen.

### Verdrahtung und Prüfhinweise

| Baugruppe | Gesicherte Funktion / notwendige Prüfung |
| --- | --- |
| Jauch-Akku | An vorgesehenes BAT/GND, Polung vor Verbindung prüfen; kein Ersatz des Akkuschutzes durch Software. |
| Akku-NTC | Laut Ausarbeitung an die bisherigen R24-Anschlüsse angeschlossen: NTC-Eingang und GND. R24 wird ersetzt, nicht parallel belassen. Mit Isolierband und Kupferklebeband mittig am Akku befestigen; Anschlussbeinchen vollständig gegen andere Bauteile und leitfähige Flächen isolieren (Nutzerergänzung 25.11.2026). Kupferklebeband ist leitfähig; es darf keine Anschlüsse überbrücken oder die elektrische Isolation ersetzen. |
| SparkFun BOB-15100 | VBUS/GND zum Versorgungseingang der Hauptplatine, CC1/CC2 zu den entsprechenden nPM1300-Anschlüssen; D+/D− separat zum Raytac-Modul. Physische Pads: Markierungen 1–6 der Anschlussübersicht. |
| Zwei Earable-USB-Stecker | Vorgesehene geregelte Boost-5-V-/GND-Zweige; Richtung/Polung spannungsfrei und vor Einsetzen der OE2 prüfen. Nicht mit Akkuanschlüssen verwechseln. |
| Hall-Sensor / Magnete | Positionen und Größen siehe Abschnitt 1. Getestete Zuordnung RAW 1 offen / RAW 0 geschlossen; Magnetpolung bei Montage entsprechend prüfen. |
| Kühlkörper | Fischer ICK SMD A 5 SA; mit einem Wärmeleitpad auf der Gehäuseoberseite des nPM1300 befestigt und thermisch angekoppelt. Das Innenaufbau-Foto unten zeigt den schwarzen Rippenkühlkörper auf der Bauteilseite nahe dem angeschlossenen USB-/Akkuleitungsbündel. Eine genaue Produktbezeichnung des verwendeten Pads ist nicht festgelegt. Keine leitfähigen Kontakte kurzschließen. |
| SWD | SWDIO, SWDCLK, GND, VTref und optional nRESET gemäß Schaltplan; Erstflash siehe FIRST_FLASH.md. |

Die SWD-Leitungen vor dem Akkuanschluss an die vorgesehenen Pads anlöten und
für den J-Link zugänglich lassen. VTref ist eine Spannungsreferenz, keine
Versorgung. Nach den übrigen Verdrahtungsarbeiten erneut Polung und
Kurzschlussfreiheit der spannungsfreien Baugruppe prüfen. Erst danach die
Anschlussleitungen des Akkupacks an BAT/GND anlöten; Polarität zuvor messen,
freie Leitungsenden einzeln isoliert halten. Ab Akkuanschluss gilt die
Platine als versorgt. Weitere Lötarbeiten nur bei wieder getrenntem Akku
und USB; Widerstands-/Durchgangsmessungen ausschließlich spannungsfrei.

Drahtquerschnitte/-typen, Längen und Lötpunkte mit Referenzen sind nicht
vollständig dokumentiert. Eine zusätzliche mechanische Zugentlastung ist
nach Nutzerangabe vom 30.10.2026 nicht vorhanden. Deshalb ist diese
Tabelle **kein vollständiger Pin-zu-Pin-Verdrahtungsplan**. Diese Angaben
nicht aus einem äußeren Gehäusefoto erraten.

![Steckerseite des Prototyps](images/pcb-connectors.jpg)

![Innenaufbau mit seitlich sichtbarem schwarzem Rippenkühlkörper](images/case-internal-heatsink.jpg)

Originalaufnahme aus den Präsentationsunterlagen: Der Kühlkörper ragt im
Bild links von der schräg stehenden Hauptplatine heraus, direkt unter dem
Leitungsbündel. Die Klebestelle ist im Foto verdeckt; laut Nutzerbestätigung
sitzt der Kühlkörper auf der Gehäuseoberseite des nPM1300; die Befestigung
und thermische Ankopplung erfolgen über ein Wärmeleitpad.

## 4. Isolieren, befestigen und Deckel prüfen

Akku vor scharfen Kanten, beweglichen Scharnierteilen, Quetschung und
leitfähigen Platinenunterseiten schützen. NTC-Befestigung und Leitungen nicht
beim Schließen belasten. Haltestrukturen und Klemmungen gemäß Abschnitt 1
montieren. Die bestätigten Befestigungsmaterialien für NTC und Kühlkörper
stehen in Abschnitt 3; daraus wird keine geprüfte elektrische Isolation
abgeleitet. Vor elektrischen Versuchen Hall-Funktion mehrfach prüfen.

![Leeres Prototypgehäuse](images/case-empty.jpg)

![Prototyp mit Earables](images/case-loaded.jpg)

## 5. Inbetriebnahme

Erstflash/Recovery ausschließlich nach FIRST_FLASH.md und geprüftem Ziel.
Anschließend Versorgung, Temperaturen, Hall, USB/BLE und Ausgänge gezielt
prüfen. Erst danach leere Earables anschließen und Ladeverlauf beaufsichtigen.
Keinen mechanischen oder elektrischen Erfolg allein aus einem Build ableiten.

## Bildherkunft und offene Bestätigung

Die fünf eingebundenen Case-/PCB-Aufnahmen sind eigene Prototypfotos und
unter der Lizenzzuordnung für eigene Beiträge enthalten. Sie dokumentieren
den gezeigten Aufbau, nicht automatisch jede spätere Bestückungsänderung.
Fremde Vergleichsbilder wurden nicht übernommen. Die Innenaufbau-Aufnahme
zeigt die sichtbare Kühlkörper-Einbaulage.
Bei allen fünf Fotos und dem in der SVG eingebetteten Original wurden GPS-
und persönliche EXIF-Metadaten entfernt. Nur die technisch notwendige
Bildausrichtung bleibt gegebenenfalls erhalten. Historische Dateihashes ändern
sich dadurch, die dekodierten Bildpixel und die angezeigte Ausrichtung bleiben gleich.

## Prüfumfang und verbleibende Montagedetails

Build- und Erstprogrammierungsanleitungen sind vorhanden (SETUP.md und
FIRST_FLASH.md). Bisherige Builds, J-Link-Recovery und USB-Updates am
Prototyp sind von einem unabhängigen vollständigen Nachbau nach dieser
Anleitung zu unterscheiden; letzterer ist hier nicht als durchgeführt belegt.
Nutzerergänzung vom 30.10.2026: keine zusätzliche Zugentlastung; NTC mit
Isolierband und Kupferklebeband. Für die Kühlkörperbefestigung gilt die
Klarstellung vom 25.11.2026: Wärmeleitpad auf der Gehäuseoberseite des nPM1300.
Die benötigten Platinenpads sind jetzt in der Anschlussübersicht zugeordnet.
Der SEGGER J-Link BASE Compact V13 und seine direkte 20-polige SWD-Belegung
sind in FIRST_FLASH.md dokumentiert. Die Kühlkörpermontage direkt auf dem
nPM1300 ist durch Nutzerangabe vom 25.11.2026 bestätigt. Noch zu ergänzen bleibt
die Einzelzuordnung der nummerierten Exportteile, soweit für die Montage
erforderlich. Nicht spezifizierte Kabel- und Klebertypen werden nicht erfunden.
