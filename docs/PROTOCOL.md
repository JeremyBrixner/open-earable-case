# Betriebsmodi und BLE-Kurzreferenz

## Oberfläche und Modi

- Normalbetrieb: automatische Case-Ladung bei geeigneter USB-Versorgung;
  Kopfhörer-Versorgungsfenster bei Deckelöffnung und 24-h-Wiederholung.
- Auf Akku nutzt Boost eine Lastheuristik. Auf USB ergänzt seit 0.5.10 eine
  standardmäßig aktive, kontrollierte Quellenumschaltung die Lastprüfung;
  seit 0.5.11: 15 s Erstfenster plus bei geringer Last 45 s Bestätigung.
  Erste Prüfung frühestens nach 60 s, folgende frühestens fünf Minuten nach
  Prüfende. Die 90-min-Obergrenze gilt unabhängig von erkannter Last weiter.
  Dies ist kein sicherer Kopfhörer-Ladenachweis.
- Seit 0.5.13: dynamisches gemeinsames Laden mit Kopfhörervorrang und bis
  400 mA Case-Ladung, abhängig von Temperatur und Versorgungsreserve.
  Die USB-Eingangsgrenze wird nur bei bestätigter CC-Freigabe von den bisherigen
  500 mA auf maximal 1 A erhöht. Details: FIRMWARE_0513.md.
- ECO: BLE nur bei offenem Deckel. ALWAYS: BLE auch bei geschlossenem Deckel.
- Seit 0.5.14: eine kurze Akkustandsanzeige nach bestätigter
  Deckelöffnung. Bis einschließlich 20 % rot, über 20 % bis einschließlich
  80 % gelb, über 80 % grün. Grundlage ist der geschätzte Case-Ladezustand.
  Fehleranzeigen bleiben vorrangig; eine laufende USB-Anschlussanzeige wird
  zuerst beendet. Bei unbekanntem Ladezustand wird keine Farbe angenommen.
  Das ist eine Anzeigeergänzung, keine Änderung der Lade-/Schutzgrenzen.
- Sensormodus (`SENSOR MODE ON/OFF`, ab 0.4.3): reine Messwertfreigabe, keine
  Freigabe manueller Ladebefehle; Produkt-Ladeautomatik bleibt aktiv.
  Ende bei geschlossenem Deckel, ungültigem Hall, Debugstart oder Neustart.
- Debug (`DEBUG ON`): automatische Kopfhörerversorgung gestoppt; laufendes
  sicheres Case-Laden bleibt unverändert. Manuelle Befehle werden freigegeben.
  `DEBUG OFF` erfordert Boost aus und stellt Produktlogik/ECO wieder her.
- Der vorhandene Recorder bleibt die Aufnahmefunktion. Diagrammauswahl ist
  nur Sichtbarkeit, weder Hardware-Abschaltung noch Recorder-Auswahl.

## GATT

Service `c35e0000-5340-4b35-8a01-112233445566`.
Characteristic-Nummer n: `c35eNNNN-5340-4b35-8a01-112233445566`, NNNN in Hex.
Textwerte werden als UTF-8 übertragen; keine Rückschlüsse aus dem historischen
Gerätenamen `Case-Product-0400` auf die tatsächlich aktive Version ziehen.

| n (dezimal) | Inhalt / Einheit |
| --- | --- |
| 1 / 2 | Beschleunigung XYZ mm/s² / Gyroskop XYZ mrad/s |
| 3 / 4 | Temperatur °C, Feuchte % / Druck hPa |
| 5 / 6 | VBAT, VSYS mV / VBUS mV, vorhanden 0/1 |
| 7 / 8 | Akku-NTC °C mit Diagnosefeldern / PMIC °C mit Diagnosefeldern |
| 9 | Detaillierter Ladestatus |
| 10 | Befehle schreiben und Antwort lesen |
| 11 / 12 | Steuerzustand / ungefährer Akkustrom mA, VBAT, ADC, Status |
| 13 / 14 | Hall RAW / externer Sensor aktuell deaktiviert |
| 15 | RAM-Historie über LOG NEXT / LOG ACK |
| 16 | Fuel Gauge, z.B. EST:44.7,MODEL=LP523450JUNEU_25C |
| 17 | Kompakter Produktstatus |
| 18 / 19 | Lokaler Bewegungsereignispuffer / Supervisor-Diagnose |
| 20 | Automatikmeldungen, getrennt von Befehlsantworten (ab 0.5.2) |

Standardzugriff: 10,16,17. Sensormodus gibt 1–8 frei. Debug gibt weitere
Diagnosewerte frei. Nicht verfügbare Felder nicht als Nullmessung interpretieren.
Während Ladung kann Feld 5 nur VBAT enthalten; die App zeichnet keinen
erfundenen VSYS-Wert auf. Strom-/Statusfelder haben zusätzliche Diagnosebits.

Produktstatus: `SOC,CASE,USB,HP,LID,LOW,FAULT`; ab 0.4.3 zusätzlich
`M=A/E,D=0/1,S=0/1`; ab 0.4.4 `V` mit laufender Firmware-Version.
`HP=ON` heißt **Kopfhörerversorgung an**, nicht „Kopfhörer nachweislich lädt“.

Öffentliche Befehle: STATUS, MODE ALWAYS/ECO, SENSOR MODE ON/OFF, DEBUG ON.
Hinzu kommen PROBE STATUS/NOW/OFF und ab 0.5.13 USB STATUS. PROBE NOW kann
bei ungeeignetem Zustand BUSY melden; PROBE OFF gilt nur bis zum Neustart.
USB STATUS ist rein lesend, erfordert kein Debug und unterbricht keine Probe.
Antwortfelder: LIM (eingestellte Eingangsgrenze, mA), CC (Rohbyte), N
(Bestätigungen), VB (USB-Eingangsspannung, mV), FRESH (Aktualität), IP
(Eingangspause), C (programmierter Case-Ladestrom, nicht gemessener Strom),
G (Reglerkennung). Die Einschaltreserve von 100 mA vor Boost ist keine
dauerhafte gemeinsame Ladeobergrenze mehr.
Im Debug zusätzlich u.a. CHARGE ON/OFF, BOOST ON/OFF, ALL OFF, LOG STATUS/NEXT,
LOG ACK n und HELP-Folgeseiten. Befehlsfreigabe ist keine Authentifizierung.

Ein akzeptierter GATT-Write oder QUEUED ist keine Erfolgsbestätigung.
Erst passendes OK bestätigt den Befehl; ERR/Timeout sind Fehlerzustände.
Die App zeigt nur verfügbare aktuelle Werte; alte Firmware ohne Versionsfeld
wird nicht auf Grundlage eines Namens oder eines Schalters erraten.
