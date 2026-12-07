# Hardware und ergänzende Ist-Stückliste

Basis ist das vom Nutzer am 29.10.2026 als final übergebene `case_pcb_final`.
Die unveränderte Fertigungs-BOM unter `hardware/electronics/manufacturing/`
ist eine **PCB-BOM**, nicht die vollständige System-/Ist-BOM.

Der Referenzabgleich ergab 57 BOM-Positionen, die im PCB vorhanden sind.
Weitere 49 Positionen sind Test-/Anschlusspads. Das ist keine Bestätigung des
tatsächlichen Bestückungszustands und keine elektrische Freigabe.

| Bauteil | Bestätigter Stand / Herkunft |
| --- | --- |
| MDBT1 | Raytac MDBT53-1M; Nutzerangabe 29.10.2026. In Fertigungs-BOM bisher unvollständig bezeichnet. |
| Akku | Jauch LP523450JU, Artikel 246513, spezifizierte Packvariante mit PCM; [Datenblatt beim Hersteller](https://www.jauch.com/downloadfile/5bf529f04a63911ea283ee57b9c7f2385/lp523450ju.pdf). |
| NTC statt Festwiderstand R24 | Eaton Bussmann **NRBG104F3950B1F**, radial; am 25.09.2026 ausdrücklich als eingebaut genannt. Nicht den alten B57164K übernehmen. Firmware verwendet bereits 10 kΩ/3950 K. |
| Hall-Sensor | TI **DRV5032DUDBZR**, Nutzerangabe 07.10.2026. Digitaler Hall-Eingang; RAW 1 offen, RAW 0 geschlossen im getesteten Aufbau. |
| USB-C-Eingang | SparkFun **BOB-15100**, Händler SF15100svg, EAN 4060137053450; Nutzerbestätigung 29.10.2026. Nicht die nur empfohlenen Alternativen BOB-23055/BOB-16998. |
| Magnete | 5×5×2 mm im Hauptinlay, 10×5×2 mm im Deckel, dort durch Deckelinlay gehalten; Zuordnung aus der Ausarbeitung. Material/Güte noch nicht benannt. |
| Kühlkörper | Fischer Elektronik **ICK SMD A 5 SA**, am 25.09.2026 als vorhanden genannt. |
| Wärmeleitpad | Befestigung und thermische Ankopplung des Kühlkörpers auf der Gehäuseoberseite des nPM1300. Eine genaue Produktbezeichnung des verwendeten Pads ist nicht festgelegt. |
| Befestigungsmaterialien | NTC mit Isolierband und Kupferklebeband am Akku; Kühlkörper mit Wärmeleitpad montiert, gemäß Klarstellung vom 25.11.2026. Keine zusätzliche Zugentlastung vorhanden. |

Platine enthält nPM1300, TPS61023, BMI270, BME280, RGB-LED, passive Bauteile und
zwei Earable-USB-Stecker laut Fertigungs-BOM. Der optionale externe BME680 ist
in der aktuellen Produktfirmware deaktiviert und kein erforderliches Produktteil.

## Offene Nachbaupunkte

- Am 30.10.2026 wurden vier fehlende `.pretty`-Bibliotheken aus dem PCB und
  drei Symbolbibliotheken aus dem Schaltplancache wiederhergestellt.
  `fp-lib-table` und die neue `sym-lib-table` verwenden Projektpfade; der
  alte absolute FSC-BT631D-Pfad ist entfernt. Details, Quell-Hashes und
  Prüfgrenzen: `hardware/electronics/LIBRARIES.md`. Standardbibliotheken
  weiterhin separat mit KiCad installieren. Herkunftsrechte der Cache-
  Bestandteile und ein unabhängiger Nachbautest bleiben zu prüfen.
- Fertigungs-BOM nennt R24 als 10-kΩ-Festwiderstand; tatsächlichen externen NTC
  als Abweichung dokumentieren und nicht unbemerkt die historische BOM ändern.
- Montagehinweise und vier historische Prototypfotos stehen in ASSEMBLY.md.
  Haltestrukturen/Klemmungen, Hall-/Magnetposition und funktionale externe
  Verdrahtung wurden aus der Ausarbeitung ergänzt. Befestigungsmaterialien
  und das Fehlen einer zusätzlichen Zugentlastung sind durch Nutzerangabe
  dokumentiert. Die markierte Padliste steht jetzt in ASSEMBLY.md; genaue
  Kühlkörper-Einbaulage zeigt das ergänzte Innenaufbau-Foto; laut Nutzerangabe
  vom 25.11.2026 ist er mit einem Wärmeleitpad auf der Gehäuseoberseite des
  nPM1300 befestigt und thermisch angekoppelt.
  Die direkte 20-polige SWD-Belegung des
  verwendeten SEGGER J-Link BASE Compact V13 steht in FIRST_FLASH.md.
- Zwei ursprüngliche STL-Archive und 20 ergänzende STEP-Dateien sind
  nach Dateinamen zugeordnet. Der Prototyp benötigt vier gedruckte
  Gehäuseteile: Gehäusekörper, Deckel, Hauptinlay und Deckelinlay.
  Die Zuordnung der nummerierten CAD-Exportkörper zu diesen Fertigungsteilen
  bleibt zu präzisieren. Die Druckeinstellungen
  im Bambu-Studio-Projekt wurden vom Nutzer bestätigt; siehe
  `hardware/mechanics/printing/README.md` im Repository.
- Onshape-Featurebaum bzw. zugängliche versionierte Originalquelle fehlt
  weiterhin; STEP ersetzt nicht die parametrische Historie.

Schaltplan, PCB und tatsächlicher Aufbau müssen vor Fertigung/Änderungen
gemeinsam geprüft werden. Bestellnummern hier sind Nutzer-/Chatbelege, keine
aktuelle Beschaffbarkeitsauskunft oder neue Bauteilempfehlung.
