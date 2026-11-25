# Externe CYBT-Firmware und Buildvoraussetzungen

## Was dieses Repository bereitstellt

Dieses Repository enthält die Nordic-Seite der Bluetooth-Bridge für Musik
und CVSD-Telefonie. Die zugehörige CYBT-Seite für das **CYBT-413055-EVAL**
ist eine zusätzliche, separat benötigte Firmware. CYBT-Herstellerquellen,
SDK-Kopien, Flashbackups und CYBT-Images werden wegen ihrer abweichenden
Weitergabebedingungen nicht mitgeliefert. Der Nordic-Ordner allein ist daher
kein vollständiges Zwei-Board-Flashpaket.

## Erforderliche Komponenten

- Infineon ModusToolbox und die zur CYBT-Anwendung passenden BTSDK-Abhängigkeiten:
  [offizieller Einstieg](https://www.infineon.com/modustoolbox).
- Für Musik eine zum I²S-Signalweg kompatible A2DP-Sink-Anwendung.
  Der ursprüngliche Build erzeugte `BT_A2DP_Sink_download.hex` beziehungsweise
  `BT_A2DP_Sink_download.hcd`.
- Für Telefonie eine passende HFP/CVSD-Anwendung mit 8-kHz-I²S-Schnittstelle.
  Der ursprüngliche Build erzeugte `BT_Handsfree_download.hex` beziehungsweise
  `BT_Handsfree_download.hcd`.

Die Dateinamen dienen nur zur Zuordnung. Ein beliebiges Herstellerbeispiel
mit ähnlichem Namen ersetzt nicht automatisch die projektspezifische
CYBT-Anpassung. Eine öffentliche Bezugsquelle für genau diese angepassten
CYBT-Anwendungen ist derzeit nicht Bestandteil dieses Repositories.

## Wenn eine rechtmäßig bezogene passende CYBT-Anwendung vorliegt

1. Das Projekt mit seinen eigenen Abhängigkeitsbeschreibungen `deps/*.mtb`
   und `libs/*.mtb` öffnen und die dort festgelegten SDK-Versionen beziehen.
2. Rechnerabhängige SDK-Pfade an die eigene Installation anpassen.
3. Mit der zum Projekt gehörenden ModusToolbox-Anleitung bauen. In der
   ursprünglichen Make-basierten Umgebung diente `make build` zum Bauen.
4. Vor einem Flashbefehl Zielboard, Anwendungsprofil und Verdrahtung prüfen.
   `make qprogram` schreibt tatsächlich auf angeschlossene Hardware.

Verdrahtung und die zu verwendenden Nordic-HEX-Dateien stehen in
[README.md](README.md). Musik und Telefonie verwenden getrennte Stände;
Dateien oder Signalraten nicht ungeprüft mischen.

## Weitergabe

Benötigte Infineon-/Cypress-Bestandteile direkt aus der autorisierten Quelle
beziehen und deren Bedingungen beachten. Die Root-MIT-Lizenz des Case-Projekts
erteilt keine zusätzliche Erlaubnis zur Weitergabe dieser Bestandteile.
