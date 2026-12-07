# Sicherheitsstatus und offene Freigabe

Dieser Stand ist ein beaufsichtigt zu prüfender Entwicklungskandidat.
Ein erfolgreicher Build, ein Hosttest oder eine plausible Akkuprozentanzeige
ersetzt keine Hardware-Sicherheitsprüfung.

Aktueller Eaton-Kandidat 0.5.14: Akkustandsanzeige beim Öffnen auf Basis der
Ladefunktionen von 0.5.13, siehe FIRMWARE_0514.md und FIRMWARE_0513.md.
Dynamische gemeinsame Ladung und bis 1 A CC-geprüfter USB-Eingang bleiben
unverändert. Die thermische Eignung des
realen Aufbaus und das Verhalten bei Quellenwechsel/Spannungseinbruch sind
weiter am Gerät zu prüfen. Softwaretests allein sind keine Hardwarefreigabe.
Das Eaton-Image nicht für TDK-NTC verwenden.

- Lade-/Boost-Entscheidungen verwenden Spannungs-, Temperatur-, Zeit- und
  Zustandsprüfungen. Die exakten Schwellen liegen in `src/charge_manager.c`,
  `src/low_battery.h`, `src/low_battery.c`, `src/power_safe.c` und `src/main.c`.
  Änderungen müssen Tests und physische Prüfungen umfassen.
- Fuel-Gauge-Anzeige ist nicht sicherheitsrelevant. Modell nur bei 25 °C
  profiliert; Verhalten bei anderen Temperaturen und nach Neustart weiter
  validieren. Eine angepasste Anzeige-Skala beweist keine neue Akkukapazität.
- Ship-Eintritt, Reststrom, USB-Wake, automatisches Wiederladen, Langzeitbetrieb,
  24-h-Wiederholung und Fehlerfälle sind für eine Produktfreigabe am realen
  Aufbau nachzuweisen. Nicht mit einem vollständigen Schutz gegen jede
  Tiefentladung gleichsetzen.
- Lastheuristik nutzt Gesamt-Akkustrom. Sie erkennt weder den Ladestand noch
  zuverlässig einzelne Earables. Mit USB-C wird tatsächliches Earable-Laden
  nicht sicher nachgewiesen; HP=ON bedeutet nur Versorgung eingeschaltet.
- Debug erlaubt manuelle Versuche. Beim Verlassen der Debug-Seite bleiben
  Modus/Ausgänge unverändert. Ein BLE-Abbruch ist kein sicherer Not-Aus.
- `ALL OFF` ist ein Softwarebefehl mit Rückmeldung, keine unabhängige
  Hardware-Schutzabschaltung. Bei Fehlern/Kommunikationsverlust reicht bloßes
  Abziehen von USB nicht unbedingt, wenn Boost aus dem Akku gespeist wird.
- MCUboot overwrite-only: **kein automatischer Rollback**. Wiederherstellung
  kann SWD/J-Link benötigen; vor neuen Firmwarestarts berücksichtigen.
- Signierung nutzt noch den öffentlichen Nordic/MCUboot-Entwicklungsschlüssel.
  Private Schlüssel sind nicht enthalten. Eigener Produktionsschlüssel,
  abgesicherter Updatepfad und authentifizierter Debugzugriff stehen aus.
- Vor öffentlicher Veröffentlichung historische Rohprotokolle auf persönliche
  Informationen prüfen. Keine Tokens/privaten Signierschlüssel einchecken.
