# Lizenzzuordnung

## Eigene Beiträge: MIT

Copyright (c) 2026 Jeremy Brixner. Die MIT-Lizenz in `LICENSE` gilt für
die eigenen, von Jeremy Brixner zur Verfügung gestellten Beiträge dieses
Projekts, soweit keine abweichenden Rechte oder Hinweise angegeben sind:

- eigene Case-Firmware, Build-/Testskripte und Logger in
  `case_product_candidate/`, ohne etwaige übernommene Drittbestandteile;
- eigene Änderungen an OpenWearables-App und OpenEarable-Flutter-Bibliothek;
- eigene Schaltplan-/PCB-Entwürfe, Konstruktionen und mechanische Designdateien
  in `hardware/`, einschließlich eigener STEP-/STL-Dateien, sobald aufgenommen;
- eigene Projektdokumentation, Fotos und Versuchsaufzeichnungen, soweit keine
  fremden Inhalte enthalten sind.

Dies folgt der im OpenEarable-2.0-Paper beschriebenen MIT-Lizenzierung der
eigenen Entwicklungsressourcen. Es wird damit nicht behauptet, dass sämtliche
OpenEarable- oder Herstellerkomponenten unter MIT stehen. Eigene Dateien dürfen
auch kommerziell verwendet und verändert werden, unter Erhaltung der von MIT
geforderten Hinweise. Die Lizenz für Entwurfsdateien ist keine Freigabe oder
Sicherheitszertifizierung physischer Geräte und keine Übertragung fremder
Patent-, Marken- oder anderer Rechte.

## Bestehende und externe Lizenzen bleiben erhalten

| Bereich | Einordnung |
| --- | --- |
| `openwearables_app_reference/` | Bestehende MIT-Lizenz und OpenEarable-Copyright bleiben erhalten; eigene Änderungen ebenfalls MIT. |
| `open_earable_flutter_reference/` | Bestehende MIT-Lizenz und OpenEarable-Copyright bleiben erhalten; eigene Änderungen ebenfalls MIT. |
| `bluetooth-bridge/` | Übernommene Adapterquellen bleiben Apache-2.0; verlinkte Herstellerkomponenten behalten ihre eigenen Bedingungen. Siehe dort `THIRD_PARTY.md`, `LICENSE` und `licenses/`. |
| Nordic NCS, Zephyr, nrfxlib, Controller, LC3, Fuel Gauge | Jeweilige Originalbedingungen; keine Neulizenzierung durch die MIT-Datei dieses Repositories. SDKs werden separat bezogen. |
| Signierte Case-Images und Bridge-Images | Enthalten eigene und verlinkte fremde Komponenten; nicht pauschal als reine MIT-Binaries behandeln. |
| Herstellerdatenblätter | Das Jauch-PDF wird nicht mehr gebündelt; stattdessen ist die Herstellerquelle verlinkt. |
| Projektbezogene CAD-/KiCad-Bibliotheken | nPM1300/TPS61023 sind auf Ultra-Librarian-Pakete zurückgeführt. Für BMI270 ist der erneute Bezug über Ultra Librarian vom 07.12.2026 dokumentiert; die Einbindung in diesen veröffentlichten Entwurf erfolgt unter den dortigen Nutzungsbedingungen, nicht unter MIT. Siehe [BMI270-Bezugsnachweis](hardware/electronics/BMI270_PROVENANCE.md). Raytac-Symbol und -Footprint laut ausdrücklicher Nutzerbestätigung selbst anhand des Datenblatts erstellt: eigene Beiträge unter MIT. Standard-KiCad-Modelle wie BME280 behalten die KiCad-Bibliothekslizenz mit Entwurfsausnahme. Weitere Zuordnung: `hardware/electronics/LIBRARIES.md`. |
| Forschungsdaten und historische Stände | Nicht Teil des Veröffentlichungssnapshots. Private Rohmessungen, PowerUP-Exporte, Ergebnisberichte und frühere Update-Images werden nicht verteilt. |
| `case_product_candidate/src/LP523450JUNEU_25C.inc` | Enthält bereits `LicenseRef-Nordic-5-Clause`, bleibt unverändert unter dieser Lizenz und ist von Root-MIT ausgenommen. Volltext: `bluetooth-bridge/licenses/Nordic-5-Clause.txt`. Nutzung nur mit Nordic-Hardware gemäß Lizenz. |
| CYBT-Quellen und -Images | Nicht im veröffentlichten Bridge-Ordner enthalten; lokale Fundorte/Hashes dokumentiert. Keine MIT-Freigabe dieser Herstellerdateien. |

Bei gemischten Dateien gelten die eigenen Lizenzbedingungen nur für die
eigenen Beiträge; bestehende Hinweise und Bedingungen für übernommene Teile
bleiben wirksam. Ungeklärte Drittbestandteile nicht allein aufgrund der
Root-Lizenz weiterveröffentlichen.

## Grundlage und verbleibende Prüfung

Nutzerangaben vom 30.10.2026: Gehäuse und Platine selbst entworfen; keine
angegebenen Arbeits-/Projekt-/Geheimhaltungs- oder Rechtevereinbarungen;
keine weiteren Beteiligten mit eigenen Beiträgen. Lizenzentscheidung:
MIT-Modell für eigene Projektanteile wie im OpenEarable-Paper, anstelle der
zuvor vorgeschlagenen Aufteilung MIT / CERN-OHL-P / CC BY.

Referenz: OpenEarable 2.0, Abschnitt 3.1, Seite 16:6:
https://publikationen.bibliothek.kit.edu/1000180676/159683121

Die aktuellen konkreten Lizenzdateien der Abhängigkeiten sind maßgeblich.
Insbesondere enthält das OE2-Firmware-Repository derzeit einen speziellen
Packetcraft-/Nordic-Lizenztext für das Audiosubsystem, keine pauschale MIT-
Freigabe aller Dateien:
https://github.com/OpenEarable/open-earable-2/blob/main/LICENSE

Die Lizenzentscheidung beseitigt nicht die noch dokumentierten technischen
Nachbaulücken oder offene Rechtefragen einzelner Drittdateien. Eine vollständige
Prüfung aller eingebetteten und generierten Drittbestandteile steht noch aus.

Bereinigung vom 25.11.2026: ungeklärte externe PDF-/PowerUP-Exporte und
nicht benötigte Design-/Debugdateien wurden auch aus dem Git-Verlauf entfernt.
Dies ersetzt keine Rechteklärung bei noch nicht einzeln zugeordneten
KiCad-Modellen. Vor öffentlicher Freigabe diese verbleibende Grenze beachten;
siehe `docs/PUBLICATION.md`.
