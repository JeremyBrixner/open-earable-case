# 0.5.13 – Dynamisches Ladebudget mit Kopfhörervorrang

Stand 20.11.2026, Eaton-NTC, auf Basis 0.5.12. Nicht für TDK-NTC.
Die Bereitstellung im Repository installiert diese Version nicht auf einem Case.

## Verdrahtung und Quellen

Die exportierte Netzliste von `hardware/electronics/nordic.kicad_sch`
bestätigt CC1: Testpad CC1/1 zu U3/23 und CC2: Testpad CC2/1 zu U3/24.
Das PCB enthält dieselben Netze an den nPM-Pins CC1_23 und CC2_24. Damit
stimmt der dokumentierte Platinenanschluss. Die tatsächlich angelöteten
externen Leitungen sind dadurch nicht elektrisch durchgemessen; deren
Anschluss wurde vom Nutzer bestätigt.

Die Verbindungen können mit einem eigenen Netzlistenexport der enthaltenen
KiCad-Schaltpläne geprüft werden. Die Top-Netzliste enthält die externen
Testpads; die Nordic-Netzliste enthält zusätzlich die PMIC-Verbindungen.

Primärquellen:

- [Nordic USB-Port-Erkennung](https://docs.nordicsemi.com/r/bundle/ps_npm1300/page/vbusin.html-usb-port-detection)
- [Nordic Produktdatenblatt, Register USBCDETECTSTATUS / VBUSINILIM0](https://docs-be.nordicsemi.com/bundle/nPM1300_PS_v1.0/raw/resource/enus/nPM1300_PS_v1.0.pdf)
- [Nordic ADC-Einzelmessungen](https://docs.nordicsemi.com/r/bundle/ps_npm1300/page/chapters/core_components/saadc/doc/frontpage.html-ad-hoc)

## Quellenfreigabe

CC1 und CC2 werden aus 0x0205 gelesen (je zwei Bits). Genau eine aktive
Leitung mit Code 2 oder 3 erlaubt nach drei zeitlich getrennten Bestätigungen
eine auf 1000 mA begrenzte Eingangseinstellung. Portwechsel setzt den Zähler
zurück. Keine Verbindung, Default-USB, widersprüchliche Leitungen oder
unbekannte Bits erlauben keine Erhöhung. Die bisherige 500-mA-Einstellung
bleibt in diesen Fällen bestehen; dies ist keine neue Zusicherung einer
vollständigen USB-Enumeration-/Suspend-Konformität.

Die Registereinstellung wird zurückgelesen und der PMIC-Eingangsselektor
erneut gesetzt, auch nach Kabelwechsel mit erhaltenem Registerwert. Bei
Quellenabstufung wird eine aktive gemeinsame Case-Ladung zuerst ohne erneutes
Einschalten auf eine überwachte Pause/32-mA-Wiederanlaufstufe gebracht.
Lesefehler erlauben keinen Weiterbetrieb mit ungeprüfter erhöhter Freigabe:
500-mA-Rückstellung wird versucht, anschließend greift der sichere Fehlerpfad.
CC wird auch bei FULL und Kopfhörer-Versorgung weiter überwacht. Eine exklusive
USB-Lastprüfung setzt die neue Quellen-/Spannungsabfrage aus.

Es wird weder USB-PD ausgehandelt noch eine höhere Spannung angefordert.
Auch eine 3-A-Ankündigung wird zunächst nur mit 1 A genutzt. Die dauerhafte
thermische Eignung der eigenen Platine bei erhöhtem Eingangsstrom muss am
realen Aufbau geprüft werden; die PMIC-Spezifikation allein beweist sie nicht.

## Dynamisches gemeinsames Laden

Vor Zuschalten unbekannter Kopfhörerlast bleibt die sofortige Begrenzung
der Case-Ladung auf höchstens 100 mA bestehen. Danach darf die vorhandene
thermische Automatik nach geeigneten Messfolgen schrittweise bis maximal
400 mA erhöhen. Das ist keine Garantie eines dauerhaft erreichten Stroms.

Der VBUS-Einzelmessauftrag wird ohne blockierende Wartezeit ausgelöst und bei
der nächsten Quellenabfrage ausgewertet. Nur das eigene Ready-Bit 0x80 wird
gelöscht/geprüft; Auto-ADC-Timing, Modus und IBAT-Ready-Bit bleiben unberührt.
Fehlende, ungültige oder über eine lange Prüfpause veraltete Ergebnisse werden
nicht als Reserve interpretiert. Ohne frische Spannungsmessung darf die
gemeinsame Case-Ladung nicht über 100 mA liegen; es wird keine neue Erhöhung
freigegeben. Die normale Abfrageperiode beträgt etwa eine Sekunde.

- VBUS-Eingangslimit aktiv oder frische VBUS-Messung unter 4700 mV:
  Case-Ladestrom um mindestens eine Stufe reduzieren, nie eine strengere
  Temperaturabsenkung überschreiben. Integrator/Hochzählung zurücksetzen.
- Bei weiterhin fehlender Reserve an der 32-mA-Stufe: nur den Case-Lader
  ausschalten und `PAUSE:INPUT` melden; der Kopfhörerausgang bleibt versorgt.
- Wiederaufnahme erst nach zehn zeitlich getrennten geeigneten Prüfungen mit
  frischem VBUS >=4800 mV, ohne aktive Eingangsbegrenzung und mit bestandenen
  Temperatur-/Spannungs-/PMIC-Prüfungen; Neustart bei 32 mA, dann normale Rampe.
- Echte Unter-/Überspannung, Temperatur- oder andere Sicherheitsfehler bleiben
  vorrangig und dürfen weiterhin beide Ausgänge abschalten. Priorität für
  Kopfhörer bedeutet keine Garantie unter beliebig schwacher Versorgung.

Der ursprüngliche Acht-Stunden-Ladedeadline wird weder bei Quellenwechsel noch
bei der Eingangspause neu gesetzt. Nach Ablauf darf kein Wiederanlauf erfolgen.
USB-Lastprüfung 15+45 s, 90-min-Kopfhörerfenster, 24-h-Prüfung, Tiefentlade-/
Ship-Schutz und die hardwarebasierte 10-%-Ladeende-Erkennung bleiben erhalten.

## Diagnose und kurzer Hardware-Gegencheck

Der [selbst gebaute CSV-Logger](../case_product_candidate/tools/CHARGE_LOGGER.md)
unterstützt `USB STATUS` auch
im normalen Produktmodus. Die Antwort enthält LIM (eingestellte Obergrenze,
kein Strommesswert), CC (Rohwert), N (Bestätigungen), VB (VBUS in mV), FRESH
und IP (Eingangspause). C nennt den programmierten Case-Ladestrom, keinen
zusätzlichen Strommesswert; G ist die Reglerkennung. Die Abfrage ist rein
lesend und bricht die Lastprüfung nicht ab.

USB und noch nicht volle Kopfhörer anschließen, `MODE ALWAYS` für durchgehende
Daten nutzen und `USB STATUS` lesen. Nicht DEBUG ON einschalten: das würde
die Produkt-Kopfhörerversorgung bewusst abschalten. Gesucht sind HP=ON,
FAULT=0, plausible Quellenfreigabe und eine adaptive Case-Ladung. Bei bekannter
leistungsfähiger Type-C-Quelle sollte LIM=1000 erst nach Bestätigung erscheinen;
bei Defaultquelle LIM=500. Vor erhöhter Dauerlast Temperaturentwicklung prüfen.
Ein Quellenwechsel darf keine ungeprüfte 1-A-Freigabe übernehmen.

## Prüfergebnis und Artefakt

Alle 17 Host-Testgruppen bestanden, zusätzlich Charge-Manager einschließlich
neuer Fälle unter AddressSanitizer/UndefinedBehaviorSanitizer. Geprüft wurden
alle 256 CC-Rohbytes, Steckerorientierungen, widersprüchliche Angaben,
Bestätigungsabstände, Quellenabstufung vor der Limitänderung, I2C-Ausfall,
Input-Limit und Spannungseinbruch, Eingangspause mit laufendem Boost,
zehnsekündige Erholung, fehlende/veraltete ADC-Werte, Erhalt des IBAT-Ready-Bits,
Vorrang thermischer Absenkung und kein Wiederanlauf nach Session-Deadline.
Die vorhandenen Probe-/90-min-/Ship-Tests bestehen weiterhin. Firmware-Build,
Logger-Build und RSA-Signaturprüfung sind erfolgreich. Bootloader und
Network-Core sind bytegleich zu 0.5.12. Keine Hardware-Freigabe durch Hosttests.

Image: `releases/case_product_candidate_0.5.13_signed.bin`, Version 0.5.13+0.

Datei-SHA256:
`381e82f9d4659223403db54735c15b5fdf0ff47ac19e595e42ce44d73b529c43`

MCUboot-Image-Digest für `image test`:
`1c7aa9fbe67dcf988482f34f95c653f7d9ad6ff5a5dede7d9ef2e7e9493fd0d5`

Softwaretests und Build auf dem eigenen Rechner gemäß SETUP.md ausführen;
lokale Ergebnisdateien sind nicht Bestandteil dieses Repositories.
