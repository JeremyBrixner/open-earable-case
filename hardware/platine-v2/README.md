# Platine V2 – Routing-Zwischenstand

Das Projekt mit **KiCad 10** über `nordic.kicad_pro` öffnen.
`nordic.kicad_sch` ist der Hauptschaltplan; `top.kicad_sch` und
`usb_input_v2.kicad_sch` sind seine benötigten Unterschaltpläne.

Die lokalen Symbol-/Footprintbibliotheken, `fp-lib-table`, `sym-lib-table`
und `nordic.kicad_dru` gehören zum Projekt und dürfen nicht entfernt werden.
Die Standardbibliotheken und Standard-3D-Modelle werden mit KiCad installiert.

## Gespeicherter Stand

- 120 Bauteile; sechs Kupferlagen; Platinenabmessungen 20 × 44,85 mm.
- LED D1 wieder an der V1-Position und gesperrt; beide Earable-Stecker unverändert.
- **26 offene Verbindungen. Nicht vollständig geroutet, keine Fertigungsfreigabe.**
- Die Prüfung dieses Snapshots meldet keine Kurzschluss-, Kupferabstands- oder
  Bohrabstandsfehler. Weitere DRC-Hinweise und offene Versorgungspfade bestehen.
- Der USB-C-Sperrbereich wurde nur auf F.Cu aufgehoben. Die Herstellerfreigabe
  für diese Ausnahme ist nicht bestätigt. Steckermontage und Lagenaufbau sind
  noch fertigungstechnisch zu qualifizieren.

Dies ist der zuletzt geprüfte Snapshot, nicht der spätere ungeprüfte Routingversuch.
Historische Stände, Hilfsskripte, Routerdateien, Prüfberichte und Gerber sind
absichtlich nicht enthalten. Die Platine V1 im Nachbarordner bleibt unverändert.

## Lizenz und Bibliotheken

Die beiliegende MIT-Lizenz gilt für eigene Projektanteile. Übernommene
Herstellerbibliotheken behalten ihre Bedingungen; sie sind Abhängigkeiten
dieses konkreten Entwurfs, keine eigenständig unter MIT angebotene Bibliothek.
Die bestehende [Lizenzzuordnung](../../LICENSES.md) und die
[Herkunftshinweise der gemeinsamen Modelle](../electronics/LIBRARIES.md)
gelten weiterhin. Diese Hinweise sind auch im
[Git-Repository](https://github.com/JeremyBrixner/open-earable-case/blob/main/hardware/electronics/LIBRARIES.md)
nachlesbar.
