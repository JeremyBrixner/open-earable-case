# Bereitgestellter Softwarestand

## Case-Firmware 0.5.13, Eaton-NTC

- Automatische Case-Ladung bis maximal 400 mA mit temperaturabhängiger Regelung.
- Kopfhörerversorgung hat beim gemeinsamen Laden Vorrang. Fehlende
  Versorgungsreserve reduziert beziehungsweise pausiert zuerst die Case-Ladung.
- USB-Eingangsgrenze höchstens 1 A nur nach bestätigter CC-Ankündigung,
  sonst 500-mA-Politik. Keine USB-PD-Spannungserhöhung.
- USB-Lastprüfung mit 15-s-Erstfenster und bei geringer Last weiteren 45 s.
  Strikte 90-min-Obergrenze der Produkt-Kopfhörerversorgung.
- ECO/ALWAYS, Sensor- und Debugmodus, Fuel-Gauge-Anzeige und USB-Diagnose.
- Spannungs-, Temperatur-, Zeit- und Ship-Schutzpfade bleiben vorrangig.

Aktuelle Funktionen und Prüfgrenzen:
[Versionsbeschreibung](docs/FIRMWARE_0513.md),
[BLE-Schnittstelle](docs/PROTOCOL.md) und
[Sicherheitshinweise](docs/SAFETY.md).

Das Repository enthält zusätzlich die benötigte Erstflash-Basis 0.4.4 sowie
getrennte Nordic-Audiobrücken für Musik und CVSD-Telefonie. Es bietet keine
pauschale Produktfreigabe. Messdaten und historische Zwischenstände gehören
zum privaten Entwicklungsarchiv, nicht zum Veröffentlichungssnapshot.
