# BMI270: Bezugs- und Lizenznachweis

Stand: 07.12.2026. Gilt für das BMI270-Schaltplansymbol und den Footprint
dieses Platinenprojekts, nicht für Sensortreiber oder den Sensorchip selbst.

## Bezug und Bedingungen

Der Projektinhaber hat am 07.12.2026 nach Anmeldung am regulären
Ultra-Librarian-Portal das Paket `ul_BMI270` im Format **KiCAD v6+**
heruntergeladen und für den Vergleich bereitgestellt.

- Herstellerbauteil: Bosch Sensortec BMI270.
- Modellanbieter laut Modellseite: Ultra Librarian.
- Modellkennung: `3819b1a2-c3d2-11ec-9033-0a34d6323d74`.
- [Modellseite und dort angezeigte Nutzungsbedingungen](https://app.ultralibrarian.com/details/3819b1a2-c3d2-11ec-9033-0a34d6323d74/Bosch-Sensortec/BMI270), geprüft am 07.12.2026.
- Maßgebliche angezeigte Vereinbarung: Ultra Librarian End User Subscription Agreement.

Abschnitt 2 erlaubt die Einbindung rechtmäßig bezogener Modelle in Entwürfe,
die auch kommerziell, für Bildungszwecke oder als Open Source weitergegeben
werden dürfen. Das ist keine Neulizenzierung der Modelle unter MIT und keine
allgemeine Freigabe als eigenständige Komponentenbibliothek. Die Rechte der
Modellanbieter und die Beschränkungen der Vereinbarung bleiben bestehen.
Abschnitt 3 untersagt das Entfernen oder Verdecken vorhandener Copyright-Hinweise.
Diese Zusammenfassung ersetzt nicht die verlinkte Vereinbarung.

Die Projektdateien enthalten das Modell als Abhängigkeit des konkreten
Ladecase-Entwurfs. Die Root-MIT-Lizenz gilt nicht für die übernommenen
Modellanteile. Der neue Bezug bildet die dokumentierte Grundlage ihrer
Einbindung im Veröffentlichungsstand. Er klärt nicht rückwirkend die
Vertragsbedingungen des älteren, über DigiKey zugeordneten Downloads.

## Originaldateien des neuen Downloads

Pfade relativ zum entpackten Ordner `ul_BMI270/`. Das Paket enthält keinen
separaten Lizenzvolltext, deshalb sind die beim Bezug angezeigte Vereinbarung
und ihr Fundort oben ausdrücklich zugeordnet. Zugangsdaten und Kontoinformationen
werden nicht veröffentlicht. Die Downloadoriginale wurden nicht verändert.

| Datei | SHA-256 |
| --- | --- |
| `KiCADv6/2026-12-07_10-40-28.kicad_sym` | `408a5d952c64344d468c89fa0573bd2851d5c666d1c5d39c82f71cbfcfd9b2f3` |
| `KiCADv6/footprints.pretty/BMI270_BOS.kicad_mod` | `d90e5d9d21fb03e6ab27744818c14676da6141d9ac35458d1c4c2bc7b5a6e0aa` |
| `KiCADv6/footprints.pretty/BMI270_BOS-M.kicad_mod` | `c9dee13657197ba66a0f8ab995902aef727ec60811aa18744705dcf240d2da6d` |
| `KiCADv6/footprints.pretty/BMI270_BOS-L.kicad_mod` | `9049ee0c823a7e3415bdf5b81e6ae04b673b85fb65875e741855327b0a7001f4` |
| `readme.txt` | `42c49e0b7d58cc7852873aeafccfb5b6e1bf70f5d7aec2da8bf94545b8fd6c91` |
| `ImportGuides.html` | `0ae16b35ee001060ba57ee5b4029491fdca72839f0bb127049aad64eaf1d57df` |
| `KiCADv6/ImportGuide.html` | `3279e31732796ac055acebdea20836e8e3eaf36c4afb3dac6fe81a3175659480` |

Im Projekt wird ausschließlich der Standard-Footprint `BMI270_BOS` verwendet,
nicht die ebenfalls heruntergeladenen Varianten `BMI270_BOS-M` oder `BMI270_BOS-L`.

## Vergleich mit dem bestehenden Projekt

Prüfung mit KiCad 10.0.3 und einem strukturellen Vergleich der Symboldaten:

- Alle 14 Pins stimmen in Nummer, Name, elektrischem Typ, Darstellungsform,
  Position, Orientierung und Länge überein.
- Alle 14 Pads stimmen in Nummer, Position, Größe, Form, Orientierung und
  Kupfer-, Pasten- und Maskenlagen überein. Unterschiedliche Reihenfolge
  derselben Lagen sowie geometrisch gleichwertige 180-Grad-Drehungen
  rechteckiger Pads werden dabei normalisiert.
- Die Padgeometrie stimmt auch mit dem gespeicherten PCB überein, nachdem
  dessen Bauteil in KiCad nur im Speicher auf F.Cu, Ursprung 0/0 und
  Orientierung 0 normalisiert wurde.
- Die SHA-256-Werte von neuem Originalsymbol und Standard-Footprint sind
  identisch mit den am 25.11.2026 dokumentierten Downloadoriginalen.
- Die vorhandenen projektbezogenen Dateien sind bereits auf das aktuelle
  KiCad-Format und die projektlokalen Bibliotheksnamen angepasst. Deshalb
  unterscheiden sich ihre Datei-Prüfsummen von den Downloadoriginalen.

| Unverändert beibehaltenes Projektmodell | SHA-256 |
| --- | --- |
| `2026-06-18_08-59-48.kicad_sym` | `dc8e3974da13edc0c3dfb8f213aba611b454ef5cff81208594a1c390f7f6fa1f` |
| `footprints_BMI270.pretty/BMI270_BOS.kicad_mod` | `ed6132feff8e8505847bfdac3db988cb6daae37893c87b73e10c70fb5567a0d7` |

Der Vergleich belegt die beschriebene technische Übereinstimmung. Er ist
keine erneute elektrische oder fertigungstechnische Validierung und ersetzt
nicht die Zuordnung der Nutzungsbedingungen. Schaltpläne, Leiterplatte,
Bibliotheksmodelle, Fertigungsdaten und Firmware wurden für diese
Dokumentationsänderung nicht verändert.

SHA-256 der unveränderten Entwurfsdateien:

```text
cb8e82e9fb2b64b57b32c876d830f5c88f3c1619275eba70265d1c8a3f61d9ab  nordic.kicad_pcb
531a8186432bcfa2bc267522fe5d397944810191ab13feaa06e27cdeefe68baa  nordic.kicad_sch
3a504c70003f30e4e92b2f3cd8b1b8d00f09ad2ee0eb429ed99bb0c7a6bb30d9  top.kicad_sch
```

Weitere Projektmodelle und ihre Zuordnung: [LIBRARIES.md](LIBRARIES.md).
