# Platine V2 Routingstand vom 10. Dezember 2026

Das bereinigte Projekt mit **KiCad 10** über `nordic.kicad_pro` öffnen.
Der gespeicherte Stand hat **0 offene Verbindungen, keine gemeldeten losen
Leitungsenden/Vias und keine elektrischen DRC-Fehler**. Er ist noch nicht
zur Fertigung freigegeben: Vier mechanische Stecker-Courtyard-Befunde und
die unten genannten Fertigungsbedingungen bleiben zu klären.

## Änderungen

- 120 Bauteile, sechs Kupferlagen und unverändert 20 × 44,85 mm Platine.
- LED D1 und beide Earable-Stecker behalten ihre festgelegten Positionen,
  Orientierungen und Sperren. Der BMI270 wurde nicht versetzt.
- Abblockung von nPM1300 und Trennchip U8 enger angeordnet und neu verbunden.
- C19 mit kurzer direkter Masseanbindung zum nPM-Massepad; C22 auf der
  Rückseite näher am nPM. Seine örtliche In1-Brücke ist 3,10 mm lang.
- In4 bleibt unter den nPM-Leistungspfaden geschützt. Die Stichproben unter
  den drei Schaltpfaden fanden auch quer über die Leiterbahnbreite keine
  fehlende Massefläche. Das ersetzt keine EMV- oder Temperaturmessung.
- Antennen-Sperrbereich des MDBT53 über alle Kupferlagen erweitert.
- Überstehende Leitungsreste entfernt, echte Abzweigungen erhalten und
  anschließend das ausgelieferte Projekt erneut mit KiCad geprüft.

## Projektdateien

`nordic.kicad_sch` ist der Hauptschaltplan. `top.kicad_sch` und
`usb_input_v2.kicad_sch` sind seine benötigten Unterschaltpläne. Die lokalen
Symbol- und Footprintbibliotheken, `fp-lib-table`, `sym-lib-table` und
`nordic.kicad_dru` gehören zum Projekt und dürfen nicht entfernt werden.
Standardbibliotheken und Standard-3D-Modelle werden mit KiCad installiert.

Dieses Paket enthält keine Router-Versuche, Backups, privaten Unterlagen
oder Gerber zur Bestellung. Frühere Stände und Platine V1 bleiben erhalten.
GitHub wurde durch diesen lokalen Arbeitsschritt nicht aktualisiert.

## Vor der Bestellung

Die gegenseitige Steckermechanik, die 1,2-mm-Anker der GCT-Stecker auf
1,6-mm-PCB, die kleinen JAE-Langlöcher und die Ausnahme vom oberen
USB-Sperrbereich benötigen eine Fertigungsprüfung. Mehrere Durchkontaktierungen
liegen in Lötpads und benötigen **gefüllte, kupferüberkappte Vias als
Fertigungsoption**; bloßes Tenting genügt nicht. Konkreten Lagenaufbau,
Kupferdicke, Stromtragfähigkeit und thermisches Verhalten ebenfalls prüfen.
Details und Quellen stehen in [PRUEFSTATUS.txt](PRUEFSTATUS.txt).

## Lizenz und Bibliotheken

Die beiliegende MIT-Lizenz gilt für eigene Projektanteile. Übernommene
Herstellerbibliotheken behalten ihre Bedingungen und werden nicht als
eigenständige MIT-Bibliotheken angeboten. Die bestehende
[Lizenzzuordnung](https://github.com/JeremyBrixner/open-earable-case/blob/main/LICENSES.md)
und die [Herkunftshinweise](https://github.com/JeremyBrixner/open-earable-case/blob/main/hardware/electronics/LIBRARIES.md)
gelten weiterhin.
