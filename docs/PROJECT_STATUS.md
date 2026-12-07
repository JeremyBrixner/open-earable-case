# Veröffentlichungsstand

Firmwarestand: 07.12.2026. Aktuelle Case-Firmware: **0.5.14, Eaton-NTC**.

Dieses Repository ist ein auf den Nachbau ausgerichteter Entwicklungsstand.
Es enthält Case-Firmware, angepasste App, Gerätebibliothek, Elektronik- und
Gehäusedateien, aktuelle Build-/Montageanleitungen und ausführbare Softwaretests.

## Enthalten

- Case-Firmware 0.5.14 mit Tests, CSV-Logger-Quellen und signiertem USB-Image.
  Die drei Akkustandsfarben beim Öffnen wurden vom Nutzer am Case bestätigt.
  Das 0.5.13-Image bleibt als Referenz für frühere Messungen erhalten.
- Erstflashpaket 0.4.4 für MCUboot/Application-/Network-Core als getrennte Basis.
  Nach Erstprogrammierung anhand der Anleitung auf den aktuellen Stand aktualisieren.
- OpenWearables-App mit lokaler OpenEarable-Gerätebibliothek.
- KiCad-Projekt, Fertigungsdaten und projektbezogene Komponentenbibliotheken.
- STL-/STEP-Dateien und Bambu-Studio-Druckprojekt.
- Getrennte Nordic-Stände der Bluetooth-Bridge für Musik und CVSD-Telefonie.

## Nicht Teil des Veröffentlichungsbestands

Messreihen, Versuchsprotokolle, Auswertungen und historische Firmwarestände
werden privat archiviert. Die frühere Git-Entwicklungshistorie gehört ebenfalls
nicht zum neuen Veröffentlichungssnapshot. Benötigte Softwaretests bleiben
enthalten; das Entfernen von Versuchsunterlagen ist kein Nachweis einer
Hardwarevalidierung.

## Grenzen

Der Stand ist ein Entwicklungsprototyp, keine Produkt- oder Sicherheitsfreigabe.
Ein unabhängiger vollständiger Nachbau auf einer neuen Platine ist nicht als
durchgeführt belegt. Thermik, Quellenwechsel, Schutzpfade und Fehlerfälle
müssen am eigenen Aufbau geprüft werden. Bekannte Grenzen stehen in
[SAFETY.md](SAFETY.md).

Die native Onshape-Historie ist nicht enthalten. Der Prototyp benötigt vier
gedruckte Gehäuseteile; die Zuordnung der einzelnen nummerierten
CAD-Exportkörper zu diesen Fertigungsteilen ist nicht vollständig beschrieben.
Zusätzliche mechanische Zugentlastung ist im Referenzaufbau nicht vorhanden.

Die CYBT-Seite der Audio-Bridge muss separat rechtmäßig bezogen werden.
Herkunft und Nutzungsbedingungen der projektbezogenen KiCad-Modelle stehen in
[den Bibliothekshinweisen](../hardware/electronics/LIBRARIES.md).
Der erneute BMI270-Bezug über Ultra Librarian vom 07.12.2026 ist dort mit
Prüfsummen und den Bedingungen für die Einbindung in diesen Entwurf dokumentiert.
Die MIT-Lizenz eigener Beiträge ersetzt keine fremden Rechte.

Für die öffentliche Freigabe außerdem [PUBLICATION.md](PUBLICATION.md) beachten.
