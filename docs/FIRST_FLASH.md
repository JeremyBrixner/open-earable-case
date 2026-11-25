# Erstprogrammierung über SWD – dokumentierter Entwicklungsablauf

Für eine leere **Case-Platine mit Raytac MDBT53-1M/nRF5340**, nicht für das
nRF5340-DK der Audiobrücke und nicht für die OE2. Der bestehende USB-mcumgr-
Updateweg setzt bereits MCUboot und eine funktionierende Anwendung voraus.
Diese Anleitung ergänzt ihn; sie ist noch nicht an einer neuen leeren
Nachbauplatine durch eine zweite Person validiert.

## Vorbereiten

- Platine mit Hardwareunterlagen, Ist-BOM und Polung abgleichen. Intakter
  spezifizierter Akku/Temperaturüberwachung; keine Earables/Boost-Last.
- J-Link mit SWDIO, SWDCLK, GND und VTref des **Case-Zielboards** verbinden.
  VTref ist die Referenz der Zielspannung, nicht automatisch eine Versorgung.
  Optional nRESET. Die [markierte Anschlussübersicht](ASSEMBLY.md#anschlussübersicht)
  zeigt die Pads: 14 SWDIO, 15 SWCLK/SWDCLK, 16 nRESET, 17 VTref/3,3 V,
  18 GND. Diese Bildnummern sind keine J-Link-Steckerpin-Nummern. Die
  Zuordnung zum verwendeten Debugger steht im folgenden Abschnitt.
- Case über den vorgesehenen Versorgungsweg betreiben. Keine zweite
  widersprüchliche Versorgung einspeisen. Kurzschluss-/Verpolungsschutz prüfen.
- J-Link, nrfjprog und die in SETUP.md genannte SDK-Umgebung installieren;
  andere Nordic-Zielboards trennen und die richtige Seriennummer auswählen.
- Bestehende Zielgeräte vorher sichern; Programmieren löscht die beschriebenen
  Flash-Seiten. Es ist kein zerstörungsfreier Diagnosebefehl.

## SEGGER J-Link BASE Compact V13 anschließen

Verwendetes Modell laut Nutzerangabe vom 25.11.2026: **SEGGER J-Link BASE
Compact V13**. Die folgende Zuordnung gilt direkt für dessen **20-poligen
JTAG/SWD-Anschluss**, nicht für einen dazwischengeschalteten Adapter.

| Case-Pad / Markierung im Foto | Signal | Pin am 20-poligen J-Link-Anschluss |
| --- | --- | --- |
| 14 | SWDIO | 7 |
| 15 | SWCLK / SWDCLK | 9 |
| 16 | nRESET, optional | 15 |
| 17 | 3,3 V als VTref | 1 |
| 18 | GND | 4 |

Vor dem Anschließen Pin 1 und Steckerorientierung anhand der
[offiziellen SEGGER-SWD-Belegung](https://kb.segger.com/20-pin_J-Link_Connector#Pinout_for_SWD)
prüfen. Bei einem Adapter dessen eigene Belegung verwenden. **Pin 19 ist
ein 5-V-Versorgungsausgang und bleibt hier unverbunden.** Nicht an das
3,3-V-/VTref-Pad anschließen. Das Case benötigt seine eigene Versorgung;
VTref meldet dem Debugger lediglich die vorhandene Zielspannung.

Modellanschluss bestätigt durch die
[SEGGER-Modellspezifikation](https://kb.segger.com/J-Link_BASE_Compact_V13).
Leitungen nur bei getrenntem Akku, USB und J-Link anlöten.

## Frisch bauen und Images prüfen

Vom Repository-Hauptordner:

```bash
bash case_product_candidate/tests/run_tests.sh
bash case_product_candidate/build_product.sh
python3 tools/inspect_factory_images.py case_product_candidate/build
```

Der Sysbuild erzeugt:

| Datei unter `case_product_candidate/build/` | Ziel/Inhalt |
| --- | --- |
| `merged.hex` | Application-Core: MCUboot ab 0x00000 und signierte Anwendung im primären Slot ab 0x10000 (Programmvektoren ab 0x10200). |
| `hci_ipc/zephyr/zephyr.hex` | Network-Core: passender BLE-HCI-IPC-Controller, HEX-Adressen ab 0x01000000. |
| `case_product_candidate/zephyr/zephyr.signed.bin` | Spätere App-Updates über MCUboot/mcumgr, **kein** vollständiges Erstflashpaket. |

Das Prüfskript kontrolliert HEX-Prüfsummen, Adressbereiche, Vektoren,
Anwendungsheader und Dateihashes. Es programmiert nichts und ersetzt weder
Signaturprüfung noch Hardwaretest. `domains.yaml` des geprüften Builds gibt
Network-Core vor Application-Core als Flash-Reihenfolge an; die dortigen
Runner benutzen für den Application-Core `build/merged.hex`.

## Nur am eindeutig identifizierten Ziel programmieren

Die folgenden Befehle schreiben tatsächlich Hardware. `CASE_JLINK` mit der
Seriennummer des angeschlossenen J-Link ersetzen. Nicht während laufender
Kapazitätsversuche verwenden. Zuerst Imageprüfung und Zielidentifikation,
dann die beiden Programmierbefehle jeweils erfolgreich abschließen lassen:

```bash
CASE_JLINK=DEINE_JLINK_SERIENNUMMER
nrfjprog -f NRF53 --snr "$CASE_JLINK" --coprocessor CP_NETWORK \
  --program case_product_candidate/build/hci_ipc/zephyr/zephyr.hex --sectorerase --verify
nrfjprog -f NRF53 --snr "$CASE_JLINK" --coprocessor CP_APPLICATION \
  --program case_product_candidate/build/merged.hex --sectorerase --verify
nrfjprog -f NRF53 --snr "$CASE_JLINK" --coprocessor CP_APPLICATION --reset
```

Kein pauschales `--recover`, `--eraseall` oder `--chiperase`: Solche Schritte
würden zusätzliche Daten/UICR löschen und sind kein Standardteil dieser
Anleitung. Bei Debugschutz oder Verbindungsfehlern Ursache separat klären.
Ein unbekanntes Ziel nicht durch wiederholtes Löschen „reparieren“.

## Erststart prüfen

Start beaufsichtigen. USB-Port ermitteln und mit mcumgr `image list` prüfen;
BLE-Name allein ist keine Versionsauskunft. Akku-/Temperatur-/USB-Werte,
Deckelzustand, ausgeschaltete Ausgänge vor einem gezielten Test sowie
Sensor-/Debugwechsel prüfen. Produkt-Automatik kann beim Öffnen starten;
Verhalten vor Anschluss einer Last kontrollieren. Weitere Updates stehen in
SETUP.md. MCUboot ist overwrite-only: kein garantierter automatischer Rollback.

## SWD-Leitungen nach erfolgreicher Einrichtung entfernen

Nach erfolgreicher Erstprogrammierung und Funktionsprüfung können die
angelöteten SWD-Anschlussleitungen wieder entfernt werden. Vor dem Ablöten
Akku, USB und J-Link trennen; die Platine muss spannungsfrei sein. Die Pads
bleiben erhalten. Reguläre spätere Updates erfolgen über USB-C/mcumgr.
Bei einer notwendigen SWD-Wiederherstellung müssen die Leitungen erneut
angeschlossen werden. Das Entfernen der Leitungen ändert nichts daran,
dass der Bootloader keinen automatischen Rollback bietet.

## Signierschlüssel: Entwicklungsstand

Der bisher untersuchte 0.4.4-Build verwendet den **öffentlich bekannten
MCUboot-RSA-Beispielschlüssel des SDKs**. Das ermöglicht reproduzierbare
Entwicklungsbuilds, ist aber keine sichere Produkt-Authentisierung. Keine
geheimen persönlichen Schlüssel werden ins Repository aufgenommen.

Vor einer abgesicherten Produktveröffentlichung eigenen Schlüssel erzeugen,
Bootloader und Signierprozess konsistent darauf umstellen und den
Wiederherstellungs-/Updateweg erneut prüfen. Dies wird hier nicht an der
laufenden Hardware verändert. Ein Wechsel des Signierschlüssels ist kein
gewöhnliches App-only-Update auf einen unveränderten Bootloader.
