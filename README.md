# OpenEarable Case

Ein selbst entwickeltes Ladecase für OpenEarable-2-Kopfhörer mit automatischer Ladeversorgung, Akkuüberwachung, integrierter Sensorik und Bluetooth-Anbindung an die angepasste OpenWearables-App.

<p align="center">
  <img src="docs/images/case-with-earables.jpg" alt="Geöffnetes Ladecase mit zwei eingesetzten OpenEarables 2.0" width="480">
</p>

Dieses Repository enthält die Elektronik- und Gehäusedateien, Firmware, App-Anpassungen sowie die Anleitungen zum Nachbauen und Einrichten des Cases.

Das Case ist ein Entwicklungsprototyp. Der Nachbau erfordert Erfahrung mit Elektronik, Löten und der Programmierung von Mikrocontrollern. Die [Sicherheitshinweise](docs/SAFETY.md) sind vor Aufbau und Inbetriebnahme zu beachten.

**Firmwarestand: 0.5.14 (Eaton-NTC). Firmwaredokumentation: 07.12.2026.**

## Benötigte Bauteile

| Bauteil | Menge / Ausführung |
| --- | --- |
| Case-Hauptplatine | 1×, bestückt gemäß PCB-Stückliste |
| Raytac-Modul | 1× MDBT53-1M, sofern nicht bereits bestückt |
| Akku | 1× Jauch LP523450JU mit Schutzschaltung, Artikel 246513 |
| Akku-Temperatursensor | 1× Eaton NRBG104F3950B1F; ersetzt den Festwiderstand R24 |
| Hall-Sensor | 1× TI DRV5032DUDBZR |
| USB-C-Breakout | 1× SparkFun BOB-15100 |
| Kühlkörper | 1× Fischer Elektronik ICK SMD A 5 SA |
| Magnete | Je 1× 5 × 5 × 2 mm und 10 × 5 × 2 mm |
| Gedruckte Gehäuseteile | Vier Teile: Gehäusekörper, Deckel, Hauptinlay und Deckelinlay |
| Montagematerial | Leitungen, Lötmaterial, Wärmeleitpad sowie Isolier- und Kupferklebeband |

Die [PCB-Stückliste](hardware/electronics/manufacturing/BOM-nordic.csv)
enthält die auf der Hauptplatine vorgesehenen Komponenten. Externe Bauteile
und Änderungen am tatsächlichen Aufbau sind zusätzlich in der
[Hardwareübersicht](docs/HARDWARE.md) beschrieben.

## Benötigte Werkzeuge

- Lötwerkzeug für Bestückung und Anschlussarbeiten.
- Multimeter zur Prüfung von Polung, Verbindungen und Versorgungsspannungen.
- J-Link mit passenden SWD-Anschlussleitungen für die Erstprogrammierung.
- Rechner mit Nordic-Entwicklungsumgebung und USB-Datenkabel.
- Zugang zu einem 3D-Drucker oder Druckdienstleister.

## 1. Platine fertigen und bestücken

Die [Fertigungsunterlagen](hardware/electronics/manufacturing/) enthalten Gerber-Dateien, Stückliste (BOM) und Bestückungspositionen (CPL). Die bearbeitbaren KiCad-Dateien liegen im [Elektronikordner](hardware/electronics/).

Vor der Bestellung die dokumentierten Abweichungen berücksichtigen:

- Der Akku-NTC ersetzt den Festwiderstand R24.
- Das Raytac-Modul MDBT53-1M muss vollständig spezifiziert beziehungsweise separat beschafft und bestückt werden.

Nach der Bestückung die Platine auf Kurzschlüsse, Lötfehler und korrekte Bauteilorientierung prüfen.

## 2. Gehäuse drucken

Die [Mechanikunterlagen](hardware/mechanics/) enthalten STL- und STEP-Dateien sowie ein [Bambu-Studio-Druckprojekt](hardware/mechanics/printing/) mit Einstellungen des Prototypdrucks.

| Einstellung | Verwendeter Wert |
| --- | --- |
| Drucker / Düse | Bambu Lab X1 Carbon / 0,4 mm |
| Material | PLA |
| Schichthöhe | 0,20 mm |
| Infill | 15 %, Grid |
| Wandlinien | 2 |

**Für den Druck des Inlays sind Stützstrukturen erforderlich.**

Bei anderen Druckern müssen die Einstellungen entsprechend angepasst werden. Vor dem Einbau der Elektronik die Passung der Gehäuseteile, Scharniere und Kopfhöreraufnahmen prüfen.

## 3. Montage und Verdrahtung

Alle Löt- und Verdrahtungsarbeiten zunächst bei getrenntem Akku und abgezogenem USB-Kabel durchführen.

1. **Platine auf Kurzschlüsse prüfen:** Vor allen weiteren Montageschritten die bestückte Platine sichtprüfen und mit dem Multimeter auf unbeabsichtigte Verbindungen zwischen Versorgungsschienen und GND prüfen. Lötbrücken und andere Fehler vor dem Anschluss einer Spannungsquelle beheben. Ein kurzer Durchgangston durch das Aufladen von Kondensatoren ist nicht automatisch ein Kurzschluss.
2. **Elektronik vorbereiten:** Akku-NTC anstelle von R24 anschließen. USB-C-Breakout und Hall-Sensor gemäß Schaltplan mit der Hauptplatine verbinden. Beim Breakout werden neben VBUS/GND auch CC1/CC2 und die USB-Datenleitungen angeschlossen.
3. **SWD-Leitungen vorbereiten:** Anschlussleitungen für SWDIO, SWDCLK, GND und VTref an die vorgesehenen Pads der Platine anlöten; optional zusätzlich nRESET. Die Zuordnung zum verwendeten J-Link anhand der [Erstprogrammierungsanleitung](docs/FIRST_FLASH.md) prüfen. VTref dient zur Erkennung der Zielspannung und ist keine Versorgung der Platine. Die Leitungen für die Erstprogrammierung zugänglich lassen.
4. **Temperaturüberwachung befestigen:** Den NTC mittig am Akku mit Isolierband und Kupferklebeband befestigen. Die Anschlussbeinchen des NTC müssen vollständig isoliert sein, damit sie keine anderen Bauteile oder leitfähigen Flächen berühren. Das leitfähige Kupferband darf keine elektrischen Anschlüsse überbrücken.
5. **Kühlkörper montieren:** Den Kühlkörper mit einem Wärmeleitpad auf der Gehäuseoberseite des nPM1300 befestigen und thermisch ankoppeln.
6. **Verdrahtung erneut prüfen:** Anschlussbelegung und Polung kontrollieren. Die noch unversorgte Baugruppe erneut auf Kurzschlüsse prüfen.
7. **Akku anlöten:** Die tatsächliche Polarität der Akkuleitungen mit dem Multimeter feststellen. Anschließend die Anschlussleitungen des Akkupacks an die vorgesehenen BAT- und GND-Pads der Platine anlöten. Freie Leitungsenden einzeln isoliert halten und Kurzschlüsse vermeiden. Ab diesem Schritt ist die Platine als versorgt zu behandeln, weitere Lötarbeiten nur nach erneutem Trennen des Akkus durchführen.
8. **Erstprogrammierung und Funktionsprüfung:** Firmware gemäß Erstprogrammierungsanleitung installieren. Versorgungsspannungen, Temperaturwerte, Deckelerkennung sowie Lade- und Ausgangsfunktionen prüfen, bevor die Elektronik endgültig eingebaut wird.
9. **Bauteile einsetzen:** USB-C-Breakout, Hauptplatine und Akku in den vorgesehenen Haltestrukturen des Gehäuses positionieren. Leitungen dürfen nicht gequetscht oder durch scharfe Kanten beschädigt werden.
10. **Hall-Sensor und Magnete einsetzen:** Den Hall-Sensor in die vorgesehene Aufnahme im Hauptinlay einsetzen. Die Gehäuseoberseite zeigt nach oben zum Deckelmagneten. Den 5 × 5 × 2-mm-Magneten im Hauptinlay und den 10 × 5 × 2-mm-Magneten im Deckel positionieren; der Deckelmagnet wird durch das Deckelinlay gehalten. Vor dem endgültigen Befestigen die Funktion prüfen: Deckel geöffnet → `HALL RAW:1`, Deckel geschlossen → `HALL RAW:0`. Beide Zustände müssen stabil erkannt werden.
11. **Gehäuse zusammensetzen:** Die vier Druckteile Gehäusekörper, Deckel, Hauptinlay und Deckelinlay zusammenfügen. Die Scharniergeometrien sind in Gehäusekörper und Deckel integriert und werden ineinandergesteckt. Die Kopfhörer müssen ohne übermäßigen Druck auf die Ladeanschlüsse passen.

Widerstands- und Durchgangsmessungen nur an der spannungsfreien Baugruppe durchführen. Nach dem Zusammenbau Deckelerkennung und Ladefunktion erneut prüfen.

Fotos und ausführliche Montagehinweise stehen in der [Montageanleitung](docs/ASSEMBLY.md).

## 4. Firmware installieren

### Erstprogrammierung einer neuen Platine

Eine unprogrammierte Platine wird über J-Link und die vorbereiteten SWD-Leitungen eingerichtet. Dafür werden MCUboot, die Case-Anwendung und die passende Firmware für den Network-Core des nRF5340 benötigt.

Die [Erstprogrammierungsanleitung](docs/FIRST_FLASH.md) beschreibt die Entwicklungsumgebung, Anschlussprüfung, benötigten Dateien und Programmierbefehle. Ein signiertes USB-Update allein reicht für eine leere Platine nicht aus.

Nach erfolgreicher Erstprogrammierung und Funktionsprüfung können die SWD-Anschlussleitungen wieder abgelötet werden. Dafür Akku, USB und J-Link trennen. Die Platinenpads bleiben erhalten; spätere reguläre Updates erfolgen über USB-C. Falls eine Wiederherstellung über J-Link notwendig wird, müssen die SWD-Leitungen erneut angeschlossen werden.

### Spätere Updates über USB-C

Nach erfolgreicher Erstprogrammierung kann die Case-Anwendung über USB-C mit `mcumgr` aktualisiert werden. Vor dem Update Logger und App vom Case trennen.

Die Firmware muss zum tatsächlich eingebauten Akku-Temperatursensor passen. Version 0.5.14 ist für den Eaton NRBG104F3950B1F vorgesehen.

Nach dem Update die aktive Firmwareversion prüfen und anschließend Temperaturwerte, Deckelerkennung und Ladefunktion kontrollieren.

Die vollständigen Build- und Updatebefehle stehen in der [Einrichtungsanleitung](docs/SETUP.md).

## 5. App einrichten und mit dem Case verbinden

Die angepasste OpenWearables-App und die zugehörige OpenEarable-Gerätebibliothek sind im Repository enthalten. Die App stellt den Case-Akkustand, Lade- und Versorgungszustände sowie den Deckelzustand dar. Zusätzlich stehen Sensor- und Debugansichten zur Verfügung.

Die Einrichtung und der Build der App sind in der [Einrichtungsanleitung](docs/SETUP.md#web-app) beschrieben.

### Verbindung herstellen

1. Das Case einschalten beziehungsweise durch Anschließen von USB-C aufwecken.
2. Den Deckel öffnen.
3. In der App nach Bluetooth-Geräten suchen und das Case auswählen.

Der Bluetooth-Name `Case-Product-0400` ist historisch und entspricht nicht zwingend der installierten Firmwareversion. Maßgeblich ist die Versionsangabe im Produktstatus.

Im ECO-Modus wird die Bluetooth-Verbindung bei geschlossenem Deckel beendet. Die Ladeautomatik bleibt aktiv. Die Option „dauerhaft verbunden“ hält Bluetooth auch bei geschlossenem Deckel verfügbar.

## 6. Bedienung und LED-Anzeigen

Die Case-Ladung startet bei geeigneter USB-Versorgung automatisch. Die Kopfhörerversorgung erhält beim gemeinsamen Laden Vorrang, der Case-Ladestrom wird abhängig von Versorgung und Temperatur angepasst.

Das Öffnen des Deckels kann ein Kopfhörer-Ladefenster starten. Eine Lastprüfung kann die Versorgung vorher abschalten, spätestens nach 90 Minuten endet das Fenster im normalen Produktbetrieb. Nach 24 Stunden wird eine erneute Ladeprüfung angeboten.

### LED-Anzeigen

| Anzeige | Bedeutung |
| --- | --- |
| Zweimal kurz grün | USB-C-Versorgung erkannt |
| Einmal kurz rot beim Öffnen des Deckels | Geschätzter Case-Akkustand bis einschließlich 20 % |
| Einmal kurz gelb beim Öffnen des Deckels | Geschätzter Case-Akkustand über 20 % bis einschließlich 80 % |
| Einmal kurz grün beim Öffnen des Deckels | Geschätzter Case-Akkustand über 80 % |
| Gelb/Orange, langsam blinkend – etwa 3 s an, 1 s aus | Case-Akku wird geladen |
| Dauerhaft grün bei angeschlossenem USB | Case-Ladung abgeschlossen |
| Gelb/Orange blinkend – etwa 1 s an, 1 s aus | Kopfhörerversorgung aus dem Case-Akku eingeschaltet |
| Rot blinkend | Fehler- oder Schutzzustand; Ursache über App oder Logger prüfen |
| Aus | Keine der genannten Anzeigen aktiv; allein kein Nachweis für einen leeren Akku oder Ship-Modus |

Fehleranzeigen haben Vorrang. Das zweimalige grüne USB-Signal wird kurz eingeblendet, anschließend erscheint wieder die normale Zustandsanzeige.

Die Akkustandsanzeige dauert 500 ms mit kurzen dunklen Abständen zur normalen
Anzeige. Sie erscheint einmal je bestätigter Deckelöffnung, sofern ein gültiger
Schätzwert vorliegt. Eine laufende USB-Anschlussanzeige wird zuerst beendet.

Die LED bestätigt nicht den Ladezustand einzelner Kopfhörer. Auch „Kopfhörerversorgung an“ bedeutet nicht automatisch, dass tatsächlich Ladestrom in einen Kopfhörer fließt.

## 7. Sicherheit und bekannte Grenzen

Das Case ist ein Entwicklungsprototyp. Aufbau und erste Inbetriebnahme müssen beaufsichtigt geprüft werden. Dieser Stand ist keine Freigabe für unbeaufsichtigten Betrieb.

- Nur einen geeigneten Akku mit Schutzschaltung und korrekt befestigtem Temperaturfühler verwenden.
- Kurzschlüsse, Verpolung und mechanische Beschädigung des Akkus vermeiden.
- Firmware und Temperaturfühler müssen zusammenpassen.
- Die Akkuprozentanzeige ist ein Modellwert und keine Grundlage der Schutzabschaltungen.
- Ein Verbindungsabbruch beendet nicht automatisch die Lade- oder Kopfhörerversorgung. Auch das Schließen der App ist kein Not-Aus.
- Der Bootloader bietet keinen automatischen Rollback. Bei einem fehlgeschlagenen Update kann eine Wiederherstellung über J-Link erforderlich sein.

Weitere Einschränkungen und offene Prüfungen stehen in den [Sicherheitshinweisen](docs/SAFETY.md).

## Repository-Struktur

| Ordner | Inhalt |
| --- | --- |
| `case_product_candidate/` | Firmwarekandidat 0.5.14 (Eaton-NTC), Board-/Flash-Konfiguration, Build-Skript, Tests und CSV-Logger-Quellcode |
| `openwearables_app_reference/` | Angepasste OpenWearables-App |
| `open_earable_flutter_reference/` | Lokale Gerätebibliothek für die App |
| `hardware/electronics/` | KiCad-Projekt, Projektbibliotheken und Fertigungsdaten |
| `hardware/mechanics/` | STL-Archive, 20 STEP-Dateien und bestätigtes Bambu-Studio-Druckprojekt |
| `battery-model/` | Hinweise zum separat lizenzierten Firmware-Modell; keine Forschungs-Rohdaten |
| `releases/` | Signierter Firmwarekandidat, kein Freigabenachweis |
| `docs/` | Einrichtung, Bedienung, Schnittstelle, Herkunft und offene Punkte |
| `bluetooth-bridge/` | Getestete Musik-/Telefonie-Brücke: Nordic-Quellen, Images, Tests und Anleitung; CYBT-Teil aus Lizenzgründen nur lokal |

Die Namen der beiden App-Verzeichnisse bleiben erhalten, damit die relative
Flutter-Paketabhängigkeit funktioniert. Es sind **keine verschachtelten
Git-Repositories** und keine automatischen Deployments enthalten.

## Weitere Unterlagen

- [Betriebsmodi und BLE-Schnittstelle](docs/PROTOCOL.md)
- [Lokale KiCad-Bibliotheken](hardware/electronics/LIBRARIES.md)
- [Firmware 0.5.14: Akkustandsanzeige, Prüfungen und Update-Image](docs/FIRMWARE_0514.md)
- [Firmwarebasis 0.5.13: Ladefunktionen, Prüfungen und Grenzen](docs/FIRMWARE_0513.md)
- [CSV-Logger für Ladeversuche](case_product_candidate/tools/CHARGE_LOGGER.md)
- [Logger für den Acht-Stunden-Funktionstest](case_product_candidate/tools/RUNTIME_LOGGER.md)
- [Projektstatus und offene Nachbaupunkte](docs/PROJECT_STATUS.md)
- [Herkunft der Projektbestandteile](docs/PROVENANCE.md)
- [Datenschutzbereinigung und Grenzen der Veröffentlichung](docs/PUBLICATION.md)

Messdaten, Auswertungen und historische Entwicklungsstände sind nicht Teil
dieses auf den Nachbau beschränkten Veröffentlichungssnapshots.
Ein erfolgreicher Build oder Softwaretest ersetzt keine Hardware-Sicherheitsprüfung.

## Lizenz

Die eigenen Projektanteile sind unter der [MIT-Lizenz](LICENSE) veröffentlicht. Dazu gehören die eigenen Firmwarebeiträge, Elektronik- und Gehäuseentwürfe sowie die eigene Dokumentation.

Übernommene Software, Herstellerdateien und externe Bibliotheken behalten ihre jeweiligen Lizenzbedingungen. Die genaue Zuordnung steht in der [Lizenzübersicht](LICENSES.md).
