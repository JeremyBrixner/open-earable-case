# Einrichtung, Build und Betrieb

## Geltungsbereich und benötigte Software

Der dokumentierte Build wurde auf **macOS mit Bash** erprobt. Die folgenden
Schritte unterscheiden zwischen einer Installation auf einem neuen Rechner
und den Pfaden der ursprünglichen Entwicklungsumgebung. Windows-/Linux-
Builds werden damit nicht als getestet zugesichert. Die Firmware selbst
wird unverändert gebaut; ein Wechsel auf das neueste SDK ist kein Ersatz
für die hier festgelegte Projektversion.

| Vorhaben | Benötigte Software |
| --- | --- |
| Repository beziehen | Git |
| Case-Firmware selbst bauen | nRF Connect SDK **v3.3.3**, dazu passende Nordic-Toolchain mit CMake, Ninja, Python und west; für Hosttests zusätzlich ein C-Compiler |
| Neue Platine über SWD programmieren | SEGGER J-Link Software sowie `nrfjprog` für die in FIRST_FLASH.md dokumentierten Befehle |
| Vorbereitetes Firmware-Image über USB aktualisieren | `mcumgr`-CLI und USB-Datenkabel; dafür ist kein eigener Firmware-Build erforderlich |
| Angepasste Web-App bauen | Flutter **3.38.10** und dessen Dart-SDK, Python 3 für den lokalen Webserver |
| Mac-Logger selbst bauen | Clang mit macOS-SDK, Foundation und CoreBluetooth |

### 1. Repository beziehen

In einem frei gewählten, beschreibbaren Arbeitsordner:

```bash
git clone https://github.com/JeremyBrixner/open-earable-case.git
cd open-earable-case
```

Alle nachfolgenden relativen Pfade beziehen sich auf diesen Repository-Stamm,
sofern ein Abschnitt nicht ausdrücklich in einen anderen Ordner wechselt.
Die App und ihre lokale Gerätebibliothek müssen als benachbarte Ordner
erhalten bleiben; nur den App-Unterordner zu kopieren reicht nicht aus.

### 2. Nordic-Umgebung installieren

1. Visual Studio Code und die Nordic-Erweiterung **nRF Connect for VS Code**
   installieren. Die Erweiterung dient hier auch zur Verwaltung der SDKs
   und Toolchains; der eigentliche Projektbuild erfolgt mit dem Shellskript.
2. Über **Manage SDKs / Install SDK** die Projektversion **v3.3.3** mit der
   dazu passenden Toolchain installieren. Bei getrennter Installation SDK
   und Toolchain gezielt zuordnen. Nicht ungeprüft eine andere SDK-Version
   wählen, falls die Projektversion nicht angeboten wird.
3. In der Erweiterung für diese Installation ein **nRF Connect Terminal**
   öffnen und die tatsächlichen SDK-/Toolchain-Verzeichnisse feststellen.
   Den SDK-Workspace benötigen wir einschließlich `zephyr/`, `nrf/`,
   `nrfxlib/` und `.west/`, nicht nur einen einzelnen SDK-Unterordner.
4. Für die Erstprogrammierung zusätzlich die
   [SEGGER J-Link Software](https://www.segger.com/downloads/jlink/) und die
   [nRF Command Line Tools](https://www.nordicsemi.com/Products/Development-tools/nRF-Command-Line-Tools/Download)
   für das eigene Betriebssystem installieren. Die vorhandene Anleitung
   benutzt `nrfjprog`. Nordic hat dieses Werkzeug abgekündigt; `nrfutil`
   ist der Nachfolger, seine Befehle sind jedoch nicht identisch. Ein Wechsel
   des Erstflash-Ablaufs muss separat geprüft werden.

Die Menünamen können mit der Erweiterung variieren. Offizielle Anleitungen:
[SDK und Toolchain installieren](https://docs.nordicsemi.com/r/bundle/nrf-connect-vscode/page/get_started/quick_setup.html/installing-sdk-and-toolchain-for-the-first-time)
und [Toolchain-Terminal öffnen](https://docs.nordicsemi.com/r/bundle/nrf-connect-vscode/page/reference/ui_sidebar_welcome.html/manage-toolchains).

### 3. USB-Updatewerkzeug einrichten

Die verwendete CLI ist das [Apache-mcumgr-Werkzeug](https://github.com/apache/mynewt-mcumgr-cli).
Installation und Voraussetzungen stehen in dessen Originalanleitung. Für
eine Installation aus Go-Quellen wird zusätzlich Go benötigt; das Go-
Binärverzeichnis muss anschließend im PATH liegen oder das Programm muss
über seinen vollständigen eigenen Pfad aufgerufen werden.

Vor dem ersten USB-Update prüfen:

```bash
command -v mcumgr
mcumgr --help
```

Die CLI muss die hier verwendeten Optionen `--conntype` und `--connstring`
sowie `image upload/list/test` unterstützen. Für reine USB-Updates können
SDK-Installation und Firmware-Build übersprungen werden. Eine neue leere
Platine benötigt dagegen zuerst den SWD-Ablauf.

## Firmware

Aktueller beaufsichtigter Prüfkandidat: **0.5.14, Eaton-NTC**.
Änderungen, Softwaretests und Nutzerbestätigung der drei Akkustandsfarben:
[FIRMWARE_0514.md](FIRMWARE_0514.md). Die Ladefunktionen der Basisversion
sind in [FIRMWARE_0513.md](FIRMWARE_0513.md) beschrieben.
Frühere Prüfstände und Messauswertungen gehören zum privaten Entwicklungsarchiv.
Die TDK-Variante 0.5.4+1 ist nicht mit dem Eaton-Image austauschbar: den
tatsächlich montierten Akku-NTC vor dem Flashen prüfen.
Der ältere Kandidat 0.4.4 bleibt archiviert.

Ziel: `raytac_mdbt53_db_40/nrf5340/cpuapp` mit dem projektspezifischen Overlay,
nicht das Boardziel der OpenEarable-Kopfhörer. Das SDK/nrfxlib samt Nordic
Fuel-Gauge-Bibliothek ist eine externe Abhängigkeit und wird nicht mitkopiert.

### Lokale Pfade vor dem Build anpassen

Die bisher erprobte Installation verwendet:

| Bestandteil | Bisheriger Pfad – Beispiel, keine allgemeine Vorgabe |
| --- | --- |
| SDK-Workspace | `/opt/nordic/ncs/v3.3.3` |
| Nordic-Toolchain | `/opt/nordic/ncs/toolchains/0c0f19d91c` |
| Zephyr-Quellen | `/opt/nordic/ncs/v3.3.3/zephyr` |
| Nordic-Modul | `/opt/nordic/ncs/v3.3.3/nrf` |

**Die Pfade sind derzeit im Projekt eingetragen. Ein bloßer PATH-Export
stellt die Skripte nicht auf eine andere Installation um.** Falls die
eigene Installation abweicht, vor dem ersten Build diese Stellen bearbeiten:

| Datei | Anzupassende Stellen |
| --- | --- |
| `case_product_candidate/build_product.sh` | `toolchain_dir`, `ncs_zephyr`, `ncs_nrf` und der SDK-Workspace hinter `cd` in der Zeile `module_paths=...` |
| `case_product_candidate/nrf_module_view/CMakeLists.txt` | Absoluter Pfad im `include(.../nrf/CMakeLists.txt)`; die festgelegte SDK-Version beibehalten |
| `case_product_candidate/tests/run_tests.sh` | Include-Pfad zu `nrfxlib/nrf_fuel_gauge/include` |

Der Toolchain-Ordnername kann zwischen Installationen abweichen. Auch die
vom Buildskript erwarteten Programme `bin/cmake`, `bin/west`,
`opt/python@3.12/bin/python3.12` und `opt/zephyr-sdk` müssen zur tatsächlichen
Toolchain-Struktur passen; eine anders aufgebaute Toolchain benötigt weitere
Pfadanpassungen im Skript. Pfade mit Leerzeichen sorgfältig quotieren.

Für einen neuen Rechner vorzugsweise einen frischen Repository-Clone nutzen:
generierte SDK-Verknüpfungen und Buildverzeichnisse nicht vom alten Rechner
übernehmen. Sie sind absichtlich nicht Teil des Git-Repositories.

### Tests und Firmware bauen

Vom Repository-Stamm:

```bash
bash case_product_candidate/tests/run_tests.sh
bash case_product_candidate/build_product.sh
```

Der Build löscht ausschließlich sein generiertes `case_product_candidate/build`
und baut es neu. Er verbindet sich nicht mit Hardware. Ergebnis:
`case_product_candidate/build/case_product_candidate/zephyr/zephyr.signed.bin`.
Die zwei lokalen Einstiegspunkte in `nrf_module_view` sind Quellbestandteile;
weitere SDK-Verknüpfungen erzeugt das Build-Skript.

## Web-App

Getestet mit **Flutter 3.38.10, Intel/x64, macOS 13**. Die Upstream-Dateien
`.flutter_version` nennen einen anderen Stand; für die bisher getestete
Mac-Umgebung gilt die hier dokumentierte Version. SDK nicht ins Git kopieren.

Flutter 3.38.10 aus dem [offiziellen SDK-Archiv](https://docs.flutter.dev/install/archive)
beziehen und nach der [Installationsanleitung](https://docs.flutter.dev/install/manual)
einrichten. Für Intel-Macs das x64-Paket, für Apple Silicon das arm64-Paket
wählen; die bisherige lokale Erprobung bezieht sich nur auf Intel/x64.
Den eigenen Flutter-Ordner zu PATH hinzufügen und vor dem Build prüfen:

```bash
flutter --version
flutter doctor
python3 --version
```

Die Web-Version benötigt keine große Xcode-Vollinstallation zum Erstellen
einer nativen macOS-App; sie ist ein eigenständiges Web-Ziel. Etwaige
Anforderungen für iOS, Android oder native Desktop-Builds sind hiervon getrennt.
Für die Browserverbindung ist Web-Bluetooth-Unterstützung erforderlich.

Vom Repository-Stamm in den App-Ordner wechseln:

```bash
cd openwearables_app_reference/open_wearable
flutter pub get
flutter build web --release --no-wasm-dry-run
python3 -m http.server 8765 --bind 127.0.0.1 --directory build/web
```

App unter `http://127.0.0.1:8765/` öffnen. BLE im unterstützten Browser testen;
erfolgreicher Web-Build ist kein Nachweis, dass jeder Browser BLE unterstützt.
Deckel öffnen, konkurrierende iPhone-/Logger-Verbindung trennen und das Case
verbinden. Firmwareversion ist erst ab 0.4.4 im Produktstatus enthalten.
Sensormodus benötigt mindestens 0.4.3. Ein erneuter App-Build flasht kein Case.

## Terminal-Probe auf macOS

Hierfür muss `clang` mit macOS-SDK installiert sein. Unter macOS können
die Command Line Tools mit `xcode-select --install` eingerichtet werden;
eine vollständige Xcode-Installation ist für diese Terminal-Probe nicht nötig.
Diese Objective-C-Probe ist kein Windows-/Linux-Logger.

```bash
clang -fobjc-arc -framework Foundation -framework CoreBluetooth \
  case_product_candidate/tools/case_product_probe.m -o /private/tmp/case_product_probe
/private/tmp/case_product_probe
```

Dies ist eine Live-Probe, kein Ersatz für eine zeitgestempelte CSV-Aufzeichnung.
Der historische BLE-Name `Case-Product-0400` ist keine Versionsauskunft.

## Firmware-Update per USB

Für eine leere Platine zuerst [Erstprogrammierung über SWD](FIRST_FLASH.md)
beachten: passendes Network-Core-Image und MCUboot mit Anwendung sind nötig.
Der folgende mcumgr-Ablauf ist nur ein Update auf bereits eingerichteter Hardware.

**Vor Aktivierung:** Wiederherstellungsweg verfügbar halten und ersten Start
beaufsichtigen. Der vorhandene MCUboot arbeitet overwrite-only, nicht mit
automatischem Rollback. `image test` ist hier keine Rückfallgarantie.

Andere Programme, die den USB-Port benutzen, vorher schließen. Port mit
`ls /dev/cu.usbmodem*` ermitteln. `MCU` auf die lokale mcumgr-Datei setzen und
`CASE_PORT` auf den tatsächlich gefundenen Port. Danach vom Repository-Stamm:

Beispiel für macOS – bei mehreren Geräten den Port des richtigen Cases
auswählen, nicht pauschal den zuerst gefundenen Port verwenden:

```bash
ls /dev/cu.usbmodem*
MCU="$(command -v mcumgr)"
CASE_PORT=/dev/cu.usbmodem14301
```

`14301` ist nur ein Beispiel und muss zur eigenen Ausgabe passen. Falls
`command -v mcumgr` leer bleibt, erst die CLI installieren beziehungsweise
deren eigenen vollständigen Pfad als MCU setzen. Temporäre Dateien aus
`/private/tmp` sind keine Voraussetzung; das folgende Image liegt dauerhaft
im Repository. Unter Linux/Windows gelten andere Portnamen und gegebenenfalls
andere Shell-/Berechtigungsschritte; sie wurden hier nicht erprobt.

```bash
"$MCU" --conntype=serial --connstring="dev=$CASE_PORT,baud=115200" image list
"$MCU" --conntype=serial --connstring="dev=$CASE_PORT,baud=115200" image upload -u releases/case_product_candidate_0.5.14_signed.bin
"$MCU" --conntype=serial --connstring="dev=$CASE_PORT,baud=115200" image list
```

Nur fortfahren, wenn Slot 1 tatsächlich 0.5.14 und genau diesen **Image-Hash** meldet:
`1b3217fd1b15b281043214ca360a72f6ffdd2e7153ea8fe9865155e081683b75`.
Datei-SHA256 und MCUboot-Image-Hash sind unterschiedliche Werte.

```bash
"$MCU" --conntype=serial --connstring="dev=$CASE_PORT,baud=115200" image test 1b3217fd1b15b281043214ca360a72f6ffdd2e7153ea8fe9865155e081683b75
"$MCU" --conntype=serial --connstring="dev=$CASE_PORT,baud=115200" image list
```

Nach Kontrolle von `pending`, mit vorbereitetem Wiederherstellungsweg:

```bash
"$MCU" --conntype=serial --connstring="dev=$CASE_PORT,baud=115200" reset
```

USB darf während des Neustarts kurz verschwinden oder eine neue Portnummer
erhalten. Anschließend Version/Flags mit `image list` prüfen, App neu verbinden
und Produktstatus sowie Sensor-/Debug-Wechsel kontrollieren. Bei fehlendem
USB und BLE nicht wiederholt blind flashen: SWD/J-Link-Recovery nach der
tatsächlichen Bootloader-/Partitionskonfiguration verwenden. Keine pauschalen
Flash-Adressen oder Mass-Erase-Befehle aus alten Laborständen übernehmen.
