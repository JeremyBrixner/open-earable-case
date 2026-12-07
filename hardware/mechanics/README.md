# Case-Mechanik

## Gehäuserevisionen

Die bisherigen STL-/STEP-Exporte und das bisherige Druckprojekt bleiben als
vorherige Ausführung erhalten. Die neue Revision mit Filament-Scharnierachse
und zusätzlichem Magnetverschluss liegt getrennt unter
[Gehäuse v2](<Gehäuse v2/README.md>).
Dort sind vier passend benannte STL-Dateien, ihre Quellen und die Änderungen
der Montage dokumentiert. Die alten STEP-Dateien und Druckeinstellungen
sind nicht automatisch der Revision v2 zugeordnet.

Alle vom Nutzer gelieferten Teile sind nach seiner Klarstellung vom
30.10.2026 zum Drucken vorgesehen. Die frühere Annahme von vier Druckteilen
wird nicht weiterverwendet. Einzelne Originalnamen sind noch funktional
zuzuordnen; die Namen werden nicht eigenmächtig umgedeutet oder gelöscht.

| Dateien | Inhalt |
| --- | --- |
| `Part Studio 1-47.zip` | 18 ursprüngliche STL-Dateien: Body, Top, Hinge Left/Right/Mid, magnet sowie Part 15/16/17/18/19/20/21/22/23/24/25/27. |
| `Part Studio 1-48.zip` | Zwei ursprüngliche STL-Dateien: Part 6 und Part 7. |
| `step/studio-10/` | STEP-Dateien Part 6 und Part 7, aus dem neu gelieferten Ordner Part Studio 1-10. |
| `step/studio-11/` | 18 STEP-Dateien mit zu den STL-Originalnamen passenden Bauteilen, aus Part Studio 1-11. |
| `manifest.json` | Eindeutige STEP-zu-STL-Dateinamen-Zuordnung, STEP-Prüfsummen und dokumentierte Druckabsicht. |
| `printing/` | Bambu-Studio-3MF mit vom Nutzer bestätigten Druckeinstellungen. |

Die STEP-Dateien und STL-Archive wurden unverändert übernommen.

STEP ist ein bearbeitbares Austauschformat, enthält hier aber nicht den
ursprünglichen Onshape-Featurebaum mit Skizzen und Parametern. Die vollständige
parametrische Quelle bzw. ein versionierter, kopierbarer Onshape-Link bleibt
noch zu ergänzen. Native Konstruktionshistorie nicht als vorhanden behaupten.

Druckeinstellungen und Ausrichtungen sind für das zusätzlich gelieferte
3MF dokumentiert und wurden am 30.10.2026 vom Nutzer als tatsächlich beim
Druck verwendet bestätigt (siehe `printing/README.md`).
Die funktionale Montage, Klemmhalterungen und Magnetzuordnung sind aus der
Ausarbeitung in `docs/ASSEMBLY.md` übernommen. Die Einzelzuordnung jedes
nummerierten Exportteils ist davon getrennt noch nicht vollständig belegt.
Der Geometriename `magnet` ist kein Ersatz für die in HARDWARE.md
beschriebenen realen Magnete. Prototypfotos und Montagehinweise:
[`docs/ASSEMBLY.md`](../../docs/ASSEMBLY.md).

Eigene Konstruktionsanteile unter MIT; fremde Rechte und mögliche
Herstelleranteile bleiben ausgenommen, siehe `../../LICENSES.md`.
