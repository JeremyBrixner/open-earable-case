# Case-Mechanik

## Gehäuserevisionen

Die bisherigen STL-/STEP-Exporte und das bisherige Druckprojekt bleiben als
vorherige Ausführung erhalten. Die neue Revision mit Filament-Scharnierachse
und zusätzlichem Magnetverschluss liegt getrennt unter
[Gehäuse v2](<Gehäuse v2/README.md>).
Dort sind vier passend benannte STL-Dateien, ihre Quellen und die Änderungen
der Montage dokumentiert. Die alten STEP-Dateien und Druckeinstellungen
sind nicht automatisch der Revision v2 zugeordnet.

Für den aufgebauten Prototyp werden vier Gehäuseteile gedruckt:
Gehäusekörper, Deckel, Hauptinlay und Deckelinlay. Die Scharniergeometrien
sind in Gehäusekörper und Deckel integriert. Dieser Druckumfang entspricht
der Klarstellung des Nutzers vom 25.11.2026 und der Ausarbeitung.

Die nachfolgend aufgeführten 20 STEP-Dateien und die STL-Archive bilden den
vorhandenen CAD-Exportbestand ab. Ihre Dateizahl ist nicht die Anzahl der
separat zu druckenden Gehäuseteile. Nummerierte Exportkörper dürfen deshalb
nicht pauschal als zusätzliche Fertigungsteile interpretiert werden.
Die Originaldateien und ihre Namen bleiben unverändert erhalten.

| Dateien | Inhalt |
| --- | --- |
| `Part Studio 1-47.zip` | 18 ursprüngliche STL-Dateien: Body, Top, Hinge Left/Right/Mid, magnet sowie Part 15/16/17/18/19/20/21/22/23/24/25/27. |
| `Part Studio 1-48.zip` | Zwei ursprüngliche STL-Dateien: Part 6 und Part 7. |
| `step/studio-10/` | STEP-Dateien Part 6 und Part 7, aus dem neu gelieferten Ordner Part Studio 1-10. |
| `step/studio-11/` | 18 STEP-Dateien mit zu den STL-Originalnamen passenden Bauteilen, aus Part Studio 1-11. |
| `manifest.json` | STEP-zu-STL-Dateinamen-Zuordnung, STEP-Prüfsummen und separat dokumentierter Druckumfang des Prototyps. |
| `printing/` | Bambu-Studio-3MF mit vom Nutzer bestätigten Druckeinstellungen. |

Die STEP-Dateien und STL-Archive wurden unverändert übernommen.

STEP ist ein bearbeitbares Austauschformat, enthält hier aber nicht den
ursprünglichen Onshape-Featurebaum mit Skizzen und Parametern. Die vollständige
parametrische Quelle bzw. ein versionierter, kopierbarer Onshape-Link bleibt
noch zu ergänzen. Native Konstruktionshistorie nicht als vorhanden behaupten.

Druckeinstellungen und Ausrichtungen sind für das zusätzlich gelieferte
3MF dokumentiert und wurden am 30.10.2026 vom Nutzer als tatsächlich beim
Druck verwendet bestätigt (siehe `printing/README.md`).
Die funktionale Montage der vier Gehäuseteile, Klemmhalterungen und
Magnetzuordnung sind in `docs/ASSEMBLY.md` beschrieben. Die Zuordnung jedes
nummerierten Exportkörpers zu den vier Fertigungsteilen ist davon getrennt
noch nicht vollständig dokumentiert.
Der Geometriename `magnet` ist kein Ersatz für die in HARDWARE.md
beschriebenen realen Magnete. Prototypfotos und Montagehinweise:
[`docs/ASSEMBLY.md`](../../docs/ASSEMBLY.md).

Eigene Konstruktionsanteile unter MIT; fremde Rechte und mögliche
Herstelleranteile bleiben ausgenommen, siehe `../../LICENSES.md`.
