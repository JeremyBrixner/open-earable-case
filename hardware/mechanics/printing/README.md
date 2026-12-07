# Gespeichertes Bambu-Studio-Druckprojekt

Quelle: vom Nutzer am 30.10.2026 gelieferte Datei
[`Part Studio 1 - Body.3mf`](<Part Studio 1 - Body.3mf>), unverändert kopiert.
Archiv-Zeitstempel der Einträge: 04.10.2026. Die enthaltenen Metadaten nennen
Bambu Studio `02.07.01.62`. Am 30.10.2026 hat der Nutzer ausdrücklich
bestätigt, dass **genau diese Einstellungen für den Druck verwendet wurden**.
Die Bestätigung der tatsächlichen Nutzung stammt vom Nutzer.

## Ausgelesene Einstellungen

**Ergänzung zur Druckpraxis (Nutzerbestätigung 25.11.2026): Für den Druck
des Inlays sind Stützstrukturen erforderlich.** Die unten aufgeführten
deaktivierten Stützen beschreiben ausschließlich den gespeicherten Zustand
der unveränderten 3MF-Datei, nicht eine Vorgabe für sämtliche Gehäuseteile.
Für das Inlay müssen Stützen im Slicer aktiviert werden. Stützenart und
weitere Stützparameter wurden bisher nicht separat angegeben.

Aus `Metadata/project_settings.config`; in `model_settings.config` sind keine
abweichenden Schicht-/Infill-/Stützeinstellungen je Objekt ausgewiesen.

| Einstellung | Gespeicherter Wert |
| --- | --- |
| Druckerprofil | Bambu Lab X1 Carbon 0.4 nozzle |
| Düse | 0,4 mm |
| Prozessprofil | 0.20mm Standard @BBL X1C |
| Schichthöhe / erste Schicht | 0,20 mm / 0,20 mm |
| Filamentprofil | Bambu PLA Basic @BBL X1C; Materialtyp PLA |
| Düsentemperatur / erste Schicht | 220 °C / 220 °C |
| Gewählte Druckplatte | Textured PEI Plate |
| Gespeicherte Temperatur dieser Platte | 55 °C |
| Wandlinien | 2 |
| Infill | 15 %, Grid |
| Obere / untere Schichten | 5 / 3 |
| Stützstrukturen | deaktiviert (`enable_support=0`) |
| Brim | Auto-Brim; gespeicherte Breite 5 mm, tatsächliche Erzeugung slicerabhängig |

Es sind fünf PLA-Basic-Filamentprofile mit verschiedenen Farben hinterlegt;
die Objekte wählen Extruder 1. Daraus lässt sich die tatsächlich eingelegte
Filamentfarbe oder Materialcharge nicht sicher ableiten. Die gespeicherte
Stützenart `tree(auto)` ist bei ausgeschalteter Stützfunktion nicht als
aktiv verwendete Baumstütze zu interpretieren.

## Platte und Geometrie

Eine Druckplatte mit drei Objektgruppen und insgesamt 17 Teilvolumen:

| Objektgruppe | Teilvolumen |
| --- | --- |
| Part Studio 1 - Part 26.stl | Part 26 |
| Part Studio 1 - Hinge Left | Hinge Left, Hinge Mid, Hinge Right und Top |
| Part Studio 1 - Body | Body und Part 15/16/17/18/19/20/21/22/23/24/27 |

Ausrichtungen, Transformationen und Platzierung sind im 3MF-Projekt
gespeichert. Es wurde weder neu angeordnet noch neu gesliced. Die Namen
mehrteiliger Objektgruppen sind nicht mit einzeln gedruckten STL-Dateien
gleichzusetzen. Enthalten sind auch Vorschaubilder der Druckplatte.

Diese Inventarliste beschreibt den gespeicherten 3MF-Inhalt, nicht die
Fertigungsstückliste des montierten Cases. Dieses benötigt vier Druckteile:
Gehäusekörper, Deckel, Hauptinlay und Deckelinlay. Einzelne Teilvolumen
dürfen nicht als zusätzliche separat zu druckende Gehäuseteile gezählt werden.

Das Archiv enthält keinen `.gcode` und kein belastbares Druckabschluss-
protokoll. Druckdauer und verbrauchte Filamentmenge sind darin nicht belegt.

SHA-256 des unveränderten 3MF-Projekts:

```
218ac26c3708e2d7b00df55a58c9a76a493ee5f34d5ae5bc5e67624752eed547
```
