# CSV-Logger für Lade- und Diagnoseversuche

Der macOS-Logger nutzt CoreBluetooth und zeichnet Case-Status, verfügbare
Messwerte und Ereignisse auf. Er sendet keine Steuerbefehle von selbst.
Ergebnisse und frühere Messreihen sind nicht Bestandteil dieses Pakets.

## Bauen und starten

Vom Repository-Hauptordner:

```bash
clang -fobjc-arc -fmodules -fmodules-cache-path=/private/tmp/case-charge-logger-modules \
  -framework Foundation -framework CoreBluetooth \
  case_product_candidate/tools/case_charge_logger.m -o /private/tmp/case_charge_logger
cd "$HOME/Downloads"
caffeinate -i /private/tmp/case_charge_logger
```

Die Ausgabe nennt die erzeugten `_samples.csv`- und `_events.csv`-Dateien.
Der aktuelle Arbeitsordner bestimmt den Speicherort. Die Uhrzeit der CSVs
ist UTC. Die Live-Anzeige erscheint etwa alle fünf Sekunden, CSV-Zeilen
etwa jede Sekunde. Nicht verfügbare beziehungsweise veraltete Werte bleiben leer.

Deckel zum Verbinden öffnen und App/Web-App vom Case trennen. Nur das
gewünschte Case in Reichweite beziehungsweise eindeutig identifizierbar halten.
Den Mac nicht zuklappen; `caffeinate` verhindert keinen Ruhezustand durch Zuklappen.

## Normalen Produktbetrieb beobachten

`STATUS` liest den Zustand. Für eine Verbindung bei geschlossenem Deckel
`MODE ALWAYS` senden und die passende OK-Antwort abwarten.
Für automatische Case-Ladung USB angeschlossen lassen; **nicht ALL OFF**
als vermeintlichen Logger-Startbefehl verwenden.

`USB STATUS` liest die eingestellte USB-Eingangsgrenze, CC-Erkennung und
Spannungs-/Budgetdiagnose. Es aktiviert keinen Debugmodus und unterbricht
keine Lastprüfung. Die angezeigte Eingangsgrenze ist kein gemessener Eingangsstrom.

Die automatische USB-Lastprüfung ist im Produktmodus aktiv: erste Prüfung
frühestens nach 60 s, folgende frühestens fünf Minuten nach Prüfende.
Messfenster 15 s, bei geringer Last weitere 45 s. Die 90-min-Obergrenze bleibt
unabhängig davon wirksam. `PROBE STATUS` ist lesend, `PROBE NOW` fordert eine
Prüfung an, `PROBE OFF` deaktiviert weitere Prüfungen für diese Laufzeit.
Schutz- und Zustandsprüfungen können einen Start ablehnen.

## Manuelle Versuche

`DEBUG ON` stoppt die automatische Produkt-Kopfhörerversorgung, lässt eine
sichere laufende Case-Ladung unverändert und gibt manuelle Befehle frei.
`ALL OFF` schaltet Lade-/Boost-Anforderungen ab; es ist kein unabhängiger
Hardware-Not-Aus. `BOOST AUTO ON` startet im geeigneten Debugzustand die
lastgeprüfte Kopfhörerversorgung. Befehle einzeln senden und jeweils die
passende OK-/ERR-Antwort abwarten. QUEUED allein bestätigt keinen Erfolg.

Vor `quit` manuell aktivierte Ausgänge gezielt abschalten und den Zustand
prüfen. Das Logger-Ende oder ein BLE-Abbruch schaltet das Case nicht automatisch
aus. Die Produkt-Ladeautomatik kann ohne Logger weiterarbeiten.

## Markierungen und Aussagegrenzen

`MARK <Notiz>` setzt eine Zeitmarke im Ereignisprotokoll. Beobachtete
Kopfhörer-LEDs oder App-Prozentanzeigen sind externe Beobachtungen, keine
vom Case gemessenen Ladestände.

Der Akkustrom ist ein ungefährer Gesamtwert des nPM1300, kein getrennt
gemessener Strom je Kopfhörer oder USB-Eingang. HP=ON bestätigt nur eine
eingeschaltete Versorgung. Loggerdaten ersetzen keine externe
Sicherheitsüberwachung oder kalibrierte Energiebilanz.

Aktuelle Befehle und Sicherheitsgrenzen: [PROTOCOL.md](../../docs/PROTOCOL.md)
und [SAFETY.md](../../docs/SAFETY.md).
