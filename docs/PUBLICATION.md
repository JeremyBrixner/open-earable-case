# Veröffentlichung: Umfang und offene Freigabepunkte

Stand: 25.11.2026. Die Repository-Sichtbarkeit wird durch diese Dateibereinigung
nicht geändert. Ein Entwicklungsprototyp ist keine freigegebene Produktfirmware.
Ergänzung vom 07.12.2026: BMI270-Bezug und Modellbedingungen aktualisiert.

## Nachbau-Snapshot statt Forschungsarchiv

Der bereitgestellte Stand umfasst aktuelle Firmware 0.5.13, Erstflash-Basis,
App, Gerätebibliothek, Elektronik, Mechanik und aktuelle Anleitungen.
Ausführbare Softwaretests und Sicherheitshinweise bleiben enthalten.

Messdaten, Versuchsprotokolle, Ergebnisberichte und alte Update-Images gehören
nicht zum Veröffentlichungssnapshot. Die frühere Git-Historie wird nicht
mitveröffentlicht. Sie ist samt Forschungsdaten vollständig in einer privaten
lokalen Sicherung außerhalb des Repositories archiviert. Firmware- und
Hardwarefunktion wurden durch diese Auswahl nicht geändert.

Alte Arbeitskopien nicht wieder in den Veröffentlichungssnapshot zusammenführen.
Dafür neu klonen oder gezielt bereinigen. Private Sicherungen und ausgesonderte
Originale niemals als zusätzliche Dateien hochladen.

## Datenschutz

GPS-/persönliche EXIF-Metadaten wurden aus eigenen Fotos und dem eingebetteten
SVG-Foto entfernt. Bildpixel und technische Ausrichtung bleiben erhalten.
Commit-Metadaten verwenden eine No-Reply-Adresse. Private Schlüssel,
SDK-Komplettkopien und persönliche Arbeitsordner werden nicht mitgeliefert.

Neue Fotos und Protokolle vor jedem Hinzufügen erneut prüfen. Eine automatische
Mustersuche ist kein Beweis, dass jede denkbare Form sensibler Daten ausgeschlossen ist.

## Modellrechte

nPM1300 und TPS61023 konnten anhand der ursprünglichen Ultra-Librarian-Pakete
zugeordnet werden. Die dortigen Bedingungen erlauben die Einbindung rechtmäßig
bezogener Modelle in eigene Entwürfe auch für Open-Source-Zwecke. Das ist keine
MIT-Neulizenzierung der Modelle und keine allgemeine Bibliotheksfreigabe.

Die projektbezogenen Symbole und Footprints bleiben nach dem strukturellen
Vorbild des offiziellen OE2-Hardwarepakets im Platinenprojekt enthalten.
Dies ist keine pauschale Lizenzfreigabe fremder Modelle.

Für BMI270 wurde am 07.12.2026 ein neues KiCad-v6+-Paket über das reguläre
Ultra-Librarian-Portal bezogen. Symbol und Standard-Footprint sind bytegleich
mit den zuvor geprüften Downloadoriginalen. Die Pinbelegung und Padgeometrie
stimmen mit den projektbezogenen Bibliotheken überein. Abschnitt 2 der beim
neuen Bezug angezeigten Bedingungen erlaubt die Einbindung rechtmäßig
bezogener Modelle in Entwürfe, die auch für Open-Source-Zwecke verteilt werden.
Diese Bedingungen sind die dokumentierte Grundlage für die Einbindung des
BMI270-Modells im Veröffentlichungsstand, nicht eine Freigabe aufgrund des
OE2-Vorbilds oder der früheren DigiKey-Metadaten. Das Modell bleibt von der
Root-MIT-Lizenz ausgenommen. Quelle, Bedingungen und Prüfsummen stehen im
[BMI270-Bezugsnachweis](../hardware/electronics/BMI270_PROVENANCE.md).

Für Raytac bestätigte der Nutzer am 25.11.2026 ausdrücklich die eigene Zeichnung
von Symbol und Footprint in KiCad auf Grundlage des Datenblatts, ohne Import
einer fertigen Bibliothek. Die eigenen Modellbeiträge sind auf dieser Grundlage
der Root-MIT-Lizenz zugeordnet. Die Übereinstimmung mit der vorhandenen
Herstellerbibliothek beweist keinen Import. Herstellerdatenblatt und fremde
Originaldateien erhalten dadurch keine neue Lizenz.

Details: [Bibliothekshinweise](../hardware/electronics/LIBRARIES.md).
Allgemeine Lizenzzuordnung: [LICENSES.md](../LICENSES.md).
CYBT-Herstellerquellen und -Images bleiben ausgeschlossen.

## Alte GitHub-Ansichten

Das Ersetzen des Branchverlaufs entfernt nicht automatisch fremde Klone,
Forks, Pull-Request-Referenzen und zwischengespeicherte alte Commitansichten.
Für sensible Altansichten gegebenenfalls GitHub Support einschalten.

Quelle: [GitHub: Removing sensitive data](https://docs.github.com/en/authentication/keeping-your-account-and-data-secure/removing-sensitive-data-from-a-repository).
