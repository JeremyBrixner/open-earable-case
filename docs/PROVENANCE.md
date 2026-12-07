# Herkunft und Lizenzgrenzen

Stand: 25.11.2026. Diese Übersicht beschreibt den aktuellen Nachbaustand.
Private Versuchsaufzeichnungen und alte Entwicklungsstände werden nicht verteilt.
Ergänzung vom 07.12.2026: erneuter BMI270-Modellbezug über Ultra Librarian.

| Bestandteil | Quelle / Basis |
| --- | --- |
| Case-Firmware | Eigene Projektbeiträge; aktueller Stand 0.5.13, Eaton-NTC. Externe Nordic-/Zephyr-Komponenten behalten ihre Lizenzen. |
| App | https://github.com/OpenEarable/app.git, Basiscommit `86d7126971c813131f61889c2c899c4c050e7fc7` plus eigene Case-Anpassungen. |
| Gerätebibliothek | https://github.com/OpenEarable/open_earable_flutter.git, Basiscommit `fec08981e70a16c52d4f73144966150964a4bd59` plus eigene Case-Anpassungen. |
| Elektronik | Eigener Schaltungs-/PCB-Entwurf mit eingebundenen Komponentenmodellen. Herkunft je Modell: `hardware/electronics/LIBRARIES.md`. |
| BMI270-KiCad-Modell | Ultra-Librarian-Paket `ul_BMI270`, erneut bezogen am 07.12.2026 im Format KiCAD v6+. Originaldateien und Projektzuordnung sind im [Bezugsnachweis](../hardware/electronics/BMI270_PROVENANCE.md) dokumentiert. Keine MIT-Neulizenzierung. |
| Mechanik | Eigene STL-/STEP-Entwürfe; Dateizuordnung in `hardware/mechanics/manifest.json`. |
| Druckprojekt | Bambu-Studio-Projekt des Referenzdrucks. Einstellungen und Hinweise unter `hardware/mechanics/printing/`. |
| Montagefotos | Eigene Prototypaufnahmen. GPS-/persönliche EXIF-Metadaten entfernt; Bildinhalt und technische Ausrichtung erhalten. |
| Batteriemodell | `case_product_candidate/src/LP523450JUNEU_25C.inc`, mit bestehendem Nordic-Copyright und `LicenseRef-Nordic-5-Clause`; keine MIT-Neulizenzierung. |
| Bluetooth-Bridge | Apache-2.0-Adapterbasis und externe Herstellerkomponenten. Quellen und Rechte stehen in `bluetooth-bridge/THIRD_PARTY.md`. |

Die vorhandenen Upstream-MIT-Lizenztexte der App und Gerätebibliothek bleiben
erhalten. Die separate Bibliotheks-Demo ist nicht enthalten. Die beiden
App-Quellverzeichnisse sind keine verschachtelten Git-Repositories.

Externe Buildabhängigkeiten: Nordic NCS v3.3.3 samt nrfxlib/Fuel Gauge,
passende Toolchain und Flutter gemäß [SETUP.md](SETUP.md).
SDKs, geheime Signierschlüssel und GitHub-Zugangsdaten werden nicht gebündelt.

Das Akkudatenblatt wird nur beim Hersteller verlinkt:
https://www.jauch.com/downloadfile/5bf529f04a63911ea283ee57b9c7f2385/lp523450ju.pdf

Eigene Beiträge stehen unter MIT. Fremde Bibliotheken, Modelle und verlinkte
Bestandteile behalten ihre Bedingungen. Die genaue Zuordnung steht in
[LICENSES.md](../LICENSES.md). Bei nicht abschließend zugeordneten
Herstellerdownloads wird keine Weitergabeerlaubnis behauptet.

Prüfsummen unter `releases/` und `bluetooth-bridge/` gelten für die jeweils
bereitgestellten Dateien. Ein Hash belegt Dateiintegrität, keine Gerätesicherheit.
