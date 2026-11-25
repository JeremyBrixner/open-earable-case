# Logger für aktive Sensor- und Laufzeitprüfungen

Der macOS-Logger zeichnet Bewegung, Umgebungstemperatur, Feuchte, Luftdruck,
Akkuspannung, Gesamtakkustrom, Akku-/Chiptemperatur, SoC, Hall und Betriebsstatus
auf. Externe BME680-Sensoren sind nicht erforderlich.

## Bauen und starten

Vom Repository-Hauptordner:

```bash
clang -fobjc-arc -fmodules -fmodules-cache-path=/private/tmp/case-runtime-logger-modules \
  -framework Foundation -framework CoreBluetooth \
  case_product_candidate/tools/case_runtime_logger.m -o /private/tmp/case_runtime_logger
cd "$HOME/Downloads"
caffeinate -i /private/tmp/case_runtime_logger
```

Die Ausgabe nennt die CSV-Dateien im aktuellen Arbeitsordner. App/Web-App
vorher trennen. Mac nicht zuklappen. Für einen reinen Akkubetriebstest
Case-USB trennen und keine Kopfhörerlast verwenden.

## Vorbereitung einer aktiven Messung

Deckel offen lassen. Im Logger einzeln senden und passende Antworten abwarten:

```text
DEBUG ON
ALL OFF
MODE ALWAYS
SENSORS ON
STATUS
```

Mindestens fünf Sekunden auf frische numerische Sensordaten warten.
Erwartet sind Debug aktiv, ALWAYS, Boost aus und für den reinen Akkutest USB=0.
S=0 im Produktstatus bezeichnet den separaten Sensormodus und bedeutet im
Debugmodus nicht automatisch ausgeschaltete Sensorik.

`START 8H` beginnt die lokale Zeitmessung erst nach geeigneten aktuellen Daten.
Dieser Befehl schaltet keine Hardwareausgänge ein.
`TEST STATUS` zeigt Zeit und Datenabdeckung, `MARK <Notiz>` ergänzt Beobachtungen.

## Beenden und Grenzen

`END TEST` beendet die lokale Testzeitmessung. Anschließend mit `STATUS`
und gegebenenfalls `ALL OFF` den sicheren Ausgangszustand kontrollieren.
Erst danach `quit` verwenden. `DEBUG OFF` ist kein Abschaltbefehl: Es aktiviert
die Produktlogik erneut und kann ein Versorgungsfenster starten.

Die Acht-Stunden-Meldung ist lediglich eine Zeitmarke, keine automatische
Freigabe oder Abschaltung. Der Logger erfasst Verbindungsabbrüche und fehlende
Werte. Zeitliche Datenabdeckung ist kein Nachweis einer lückenlosen MCU-Ausführung.
Gesamtakkustrom und Fuel Gauge sind keine kalibrierte Energiebilanz.

Versuchsdauer und Abbruchkriterien passend zum eigenen Aufbau festlegen.
Schutzmechanismen der Firmware bleiben aktiv; ein Mac-Logger ersetzt keine
unabhängige Sicherheitsüberwachung. Siehe [SAFETY.md](../../docs/SAFETY.md).
