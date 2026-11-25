# Wiederhergestellte lokale KiCad-Bibliotheken

Stand 30.10.2026, KiCad 10.0.3. Die drei fehlenden Symbolbibliotheken wurden
aus dem `lib_symbols`-Cache von `nordic.kicad_sch` wiederhergestellt. Das
bereits vorhandene `New_Library.kicad_sym` bleibt unverändert. Vier
Footprintbibliotheken stammen aus den im PCB gespeicherten Bauteilen:

| Bibliothek | Footprint | Pads |
| --- | --- | ---: |
| MDBT53.pretty | MDBT53 | 65 |
| footprints_TPS61023.pretty | DRL0006A | 6 |
| footprints_NPM1300.pretty | QFN32_5X5_NOR | 33 |
| footprints_BMI270.pretty | BMI270_BOS | 14 |

Die Footprints wurden mit KiCads eigenem Export auf Bauteilseite F.Cu und
Ursprung 0/0 normalisiert. Padnummern, -positionen, -größen, -formen und
-orientierungen wurden nach erneutem Einlesen gegen die normalisierte
Speicherdarstellung verglichen. Das ist ein Format-/Geometrie-Roundtrip,
keine erneute elektrische oder fertigungstechnische Bauteilprüfung.
Rundungs-/Exportänderungen betreffen nur die wiederhergestellten Libraries.

Die Library-Tabellen verwenden `${KIPRJMOD}`. Der ungenutzte absolute
FSC-BT631D-Pfad wurde entfernt; der alte Defaultname `MDBT53_230719` bleibt
als Alias auf dieselbe lokale MDBT53-Bibliothek auflösbar. In den drei
wiederhergestellten Symbolen wurde der zuvor nicht qualifizierte
Footprint-Default auf die jeweilige lokale Bibliothek gesetzt.
Standard-KiCad-Bibliotheken und 3D-Modelle werden separat mit KiCad installiert.

**PCB, beide Schaltpläne und historische Fertigungsdaten wurden dabei nicht
gespeichert oder verändert.** Die neu hinzugefügten Libraries entsprechen
dem gespeicherten Entwurfsstand, nicht automatisch aktuellen Herstellerbibliotheken.
Bei tatsächlichem Aktualisieren eines PCBs aus Libraries deshalb Unterschiede
prüfen und keine blinde Übernahme durchführen.

## Herkunfts- und Rechteprüfung vom 25.11.2026

Die ursprünglichen Downloadpakete wurden mit den enthaltenen Projektmodellen
verglichen. Geprüft wurden elektrische Pin-Signaturen und Padgeometrien,
nicht nur ähnliche Dateinamen. Unterschiedliche Reihenfolgen der Layerliste
und geometrisch gleichwertige 180-Grad-Drehungen rechteckiger Pads wurden
bei diesem Vergleich normalisiert. Die Projektdateien selbst wurden nicht verändert.

| Projektmodell | Gefundene Ausgangsquelle | Ergebnis |
| --- | --- | --- |
| nPM1300: `2026-06-17_09-33-19.kicad_sym`, `QFN32_5X5_NOR` | Ultra-Librarian-Paket `ul_NPM1300-QEAA-R7` | Pin-Signaturen und alle 33 Padgeometrien stimmen überein. |
| TPS61023: `2026-06-08_09-30-11.kicad_sym`, `DRL0006A` | Ultra-Librarian-Paket `ul_TPS61023DRLR` | Pin-Signaturen und alle 6 Padgeometrien stimmen überein. |
| BMI270: `2026-06-18_08-59-48.kicad_sym`, `BMI270_BOS` | Downloadarchiv `BMI270.zip`; Downloadmetadaten verweisen auf DigiKey. Die frühere Zuordnung als direkter Bosch-Download ist damit nicht belegt. | Pin-Signaturen und alle 14 Padgeometrien stimmen überein. Das Archiv enthält keinen Lizenznachweis für die Weitergabe. |
| Raytac MDBT53: `New_Library.kicad_sym`, `MDBT53` | Laut ausdrücklicher Nutzerbestätigung vom 25.11.2026 Symbol und Footprint selbst in KiCad anhand der Pinbelegung und Maße des Raytac-Datenblatts erstellt, keine fertige Bibliothek importiert | Als eigener Projektbeitrag unter Root-MIT eingeordnet, auf Grundlage dieser Nutzerbestätigung. Das fremde Datenblatt und die Raytac-Originalbibliothek werden dadurch nicht unter MIT gestellt. |

Der Vergleich mit der vorhandenen Herstellerdatei `MDBT53_230719.lbr` ergab
übereinstimmende Nummern, Positionen und Größen aller 65 Pads sowie Namen,
Nummern und Positionen aller 65 Symbolpins. Er belegt die geometrische und
elektrische Übereinstimmung, nicht den Erstellungsweg oder die Person des
Urhebers. Die frühere Schlussfolgerung eines nachgewiesenen Imports war zu
bestimmt. Die Herkunftseinordnung oben beruht auf der anschließend ausdrücklich
bestätigten Eigenerstellung. Vorhandene technische Beschreibungen werden
nicht als zusätzliche Freigabe fremder Texte, Logos oder Originaldateien verstanden.

Ultra Librarian erlaubt in
[Abschnitt 2 der bereitgestellten Nutzungsbedingungen](https://cad.ultralibrarian.com/orcad/Home/Part?partUuid=8ac98a0b-2296-11eb-9033-0a34d6323d74)
die Einbindung rechtmäßig bezogener Modelle in eigene Entwürfe und die
Weitergabe dieser Entwürfe auch für Open-Source-Zwecke. Die Beschränkungen
für die Verteilung allgemeiner Komponentenbibliotheken bleiben bestehen.
Die enthaltenen Dateien sind Projektabhängigkeiten dieses konkreten Cases,
keine separat unter MIT angebotene Herstellerbibliothek. Bestehende Rechte
und Hinweise bleiben erhalten.

### Projektumfang nach dem OE2-Vorbild

Die zum Nachbau benötigten Symbole und Footprints bleiben Bestandteil dieses
Platinenprojekts. Es wird keine eigenständige allgemeine Komponentenbibliothek
angeboten. Als strukturelles Vorbild dient das
[offizielle OE2-Main-PCB-Paket](https://open-earable.teco.edu/assets/blob/OpenEarable-PCB-main-2.0.zip):
Das am 25.11.2026 geprüfte Paket enthält ein `.epro`-Projekt mit 146 Symbolen
und 41 Footprints. Eine separate Lizenzdatei oder komponentenbezogene
Rechteaufstellung wurde darin nicht gefunden. Daraus lässt sich keine
Weitergabeerlaubnis für die hier verwendeten Downloads ableiten.

**Verbleibende Rechtefrage:** Für das BMI270-Modell ist die öffentliche
Weitergabe nicht abschließend belegt. Das Modell bleibt als gekennzeichnete
Projektabhängigkeit enthalten und wird nicht unter MIT neu lizenziert. Die
[aktuelle DigiKey-Modellvereinbarung](https://www.digikey.com/en/models/9974486)
nennt die Nutzung für interne Geschäftszwecke; eine ausdrückliche Erlaubnis
zur öffentlichen Weitergabe konnte nicht festgestellt werden. Die zum
ursprünglichen Download gehörenden Bedingungen bleiben zu klären. Die
Orientierung an OE2 ersetzt diese Klärung nicht und ist kein Nachweis einer
vollständigen Rechtefreigabe.

Zusätzlicher Hinweis für die Klärung: Ultra Librarian bietet ein
[BMI270-Modell](https://cad.ultralibrarian.com/orcad/Home/Part?partUuid=3819b1a2-c3d2-11ec-9033-0a34d6323d74)
an. Dieses Angebot belegt nicht automatisch die Bedingungen des vorhandenen
Downloadarchivs.

Standard-KiCad-Bibliotheken werden separat installiert. Für sie gilt die
[KiCad-Bibliothekslizenz mit Entwurfsausnahme](https://www.kicad.org/libraries/license/),
nicht automatisch dieselbe Einordnung für beliebige Herstellerdownloads.

SHA-256 der gefundenen Ausgangsdateien (Symbol / Footprint):

| Quelle | Symbol | Footprint |
| --- | --- | --- |
| nPM1300 | `777be50b4c5da2dff661303956894c35a4828e17f8f215c973195f8304277264` | `7630e333d280625e2a76245a39f0567cfbb5a3335c4e9ba1b7950a69e8d79fab` |
| TPS61023 | `df31da578090d49da7d7a72e8b971a38352696ac5746d45901bee1773bccebd1` | `8bac0c4a9daca4cf8c34179fc627db17191fe02aa8c8874ad140a713097feedb` |
| BMI270 | `408a5d952c64344d468c89fa0573bd2851d5c666d1c5d39c82f71cbfcfd9b2f3` | `d90e5d9d21fb03e6ab27744818c14676da6141d9ac35458d1c4c2bc7b5a6e0aa` |

Prüfung: `tools/recover_kicad_libraries.py` mit dem Python-Interpreter
einer KiCad-10-Installation ausführen. Standardmäßig liest und prüft es nur.
`--write-missing` erstellt fehlende wiederhergestellte Libraries; abweichende
vorhandene Dateien werden nicht überschrieben. Es prüft Quell-Hashes. Unter macOS kann die
headless-SWIG-Schnittstelle eine wx-Standardpfad-Warnung ausgeben; entscheidend
sind erfolgreicher Roundtrip und unveränderte Quelldateien.

Unveränderte Quellen (SHA-256):

```
cb8e82e9fb2b64b57b32c876d830f5c88f3c1619275eba70265d1c8a3f61d9ab  nordic.kicad_pcb
531a8186432bcfa2bc267522fe5d397944810191ab13feaa06e27cdeefe68baa  nordic.kicad_sch
3a504c70003f30e4e92b2f3cd8b1b8d00f09ad2ee0eb429ed99bb0c7a6bb30d9  top.kicad_sch
```
