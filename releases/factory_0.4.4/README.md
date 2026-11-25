# Erstflash-Basis für eine neue Case-Platine: Version 0.4.4

Für eine neue Case-Platine mit MDBT53-1M / nRF5340. Nicht für ein OE2 oder das
DK der Bluetooth-Bridge. Die Dateien stammen unverändert aus dem vorhandenen
0.4.4-Sysbuild und wurden am 30.10.2026 erneut geprüft.

| Datei | Ziel |
| --- | --- |
| `case_app_mcuboot_0.4.4.hex` | Application-Core: MCUboot ab 0x00000 und signierte Anwendung 0.4.4 im primären Slot ab 0x10000 |
| `case_network_hci_ipc.hex` | Network-Core: passender BLE-Controller ab 0x01000000 |

Beide HEX-Dateien sind nötig. Eine `signed.bin` allein ist kein Erstflashpaket.
Bootloader und Network-Core-Binaries stimmen byteweise mit dem lokalen
0.5.0-Build überein. Der Bootloader akzeptiert den unveränderten öffentlichen
SDK-Entwicklungsschlüssel; dies ist keine abgesicherte Produktversion.

## Anschluss

Nur die **neue** Platine an den J-Link anschließen. Das bereits funktionierende
Case nicht als Ziel verwenden. SWDIO, SWDCLK, GND und VTref gemäß Schaltplan,
optional nRESET. VTref ist eine Referenzmessung, keine automatische Speisung.
Neue Platine separat über den vorgesehenen Versorgungsweg betreiben.
Intakten Akku und NTC anschließen; zunächst keine Kopfhörer einsetzen.

Für den Erstflash muss die Hardwarebestückung zum dokumentierten Case passen.
0.4.4 setzt insbesondere eine funktionierende Sensor-/I2C-Initialisierung
voraus. Diese Basis dient nur zur Erstprogrammierung; nach der Anschluss-
und Funktionsprüfung auf den aktuellen Eaton-Stand 0.5.13 aktualisieren.

## Über J-Link mit nrfjprog programmieren

`nrfjprog` verwendet den angeschlossenen J-Link. Seriennummer zunächst nur
auflisten:

```bash
nrfjprog --ids
```

Die tatsächlich angezeigte Nummer in `CASE_JLINK` setzen; keine fremde
Beispiel-Seriennummer übernehmen.
Vom Repository-Hauptordner aus zunächst Prüfsummen kontrollieren:

```bash
cd releases/factory_0.4.4
shasum -a 256 -c SHA256SUMS.txt
```

Die folgenden Befehle **schreiben und löschen Ziel-Flashseiten**. Nur nach
Zielidentifikation ausführen; nach einem Fehler nicht mit der nächsten Zeile
fortfahren. Network-Core zuerst, Application-Core danach:

```bash
nrfjprog -f NRF53 --snr "${CASE_JLINK:?Zuerst die J-Link-Seriennummer setzen}" \
  --coprocessor CP_NETWORK --program case_network_hci_ipc.hex --sectorerase --verify
nrfjprog -f NRF53 --snr "${CASE_JLINK:?Zuerst die J-Link-Seriennummer setzen}" \
  --coprocessor CP_APPLICATION --program case_app_mcuboot_0.4.4.hex --sectorerase --verify
nrfjprog -f NRF53 --snr "${CASE_JLINK:?Zuerst die J-Link-Seriennummer setzen}" \
  --coprocessor CP_APPLICATION --reset
```

Kein pauschales `recover` oder Komplettlöschen. Bei Debugschutz oder
SEGGER-Verbindungsfehlern erst die konkrete Meldung klären.

## Erststart und nachfolgendes Update

1. J-Link angeschlossen lassen, bis der Erststart geprüft ist. USB-Datenkabel
   zum Mac, `ls /dev/cu.usbmodem*`, tatsächlichen Port setzen.
2. Mit mcumgr `image list` Version **0.4.4** kontrollieren. Erwarteter Digest:
   `1d569db26f911df085bd1532f3bbc3d439e1b260c21c01a4d728826303bebcc0`.
3. Deckel öffnen; `Case-Product-0400` sollte auffindbar sein. Spannungen,
   Akku-/Chiptemperaturen und Hall-Zustand prüfen. Automatisches Case-Laden
   kann bei gültigem USB beginnen; kein unbeaufsichtigter Erststart.
4. Erst danach auf den aktuellen Eaton-Kandidaten 0.5.13 über USB aktualisieren,
   siehe `../../docs/SETUP.md` und `../../docs/FIRMWARE_0513.md`.

Die Dateiprüfung belegt keinen unabhängigen erfolgreichen Nachbau.
MCUboot ist overwrite-only, ohne automatischen
Rollback; SWD/J-Link als Wiederherstellungsweg zunächst verfügbar halten.
