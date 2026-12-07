# 0.5.14 – Akkustandsanzeige beim Öffnen

Firmwarestand vom 05.12.2026 auf Basis 0.5.13, Eaton-NTC.
Bereitstellung und Dokumentationsabgleich: 07.12.2026.
Der Nutzer bestätigte nach Installation am eigenen Case die rote, gelbe und
grüne Akkustandsanzeige beim Öffnen des Deckels. Diese Bestätigung betrifft
die drei Anzeigefarben, nicht sämtliche Sonder- und Fehlerfälle.
Die vorhandene 0.5.13-Datei bleibt als Referenz für die bisherigen Messungen
erhalten. Die Bereitstellung im Repository installiert keine Firmware am Case.

## Anzeige

Nach einem bestätigten Wechsel von geschlossenem zu offenem Deckel wird der
geschätzte Case-Ladezustand einmal kurz angezeigt:

| Geschätzter Case-Ladezustand | Farbe |
| --- | --- |
| 0 bis einschließlich 20 % | Rot |
| Über 20 % bis einschließlich 80 % | Gelb |
| Über 80 % bis einschließlich 100 % | Grün |

Die Firmware wertet Zehntelprozent aus: 20,0 % ist rot, 20,1 % bereits gelb;
80,0 % ist gelb, 80,1 % grün. Die Farbe leuchtet 500 ms. Vorher und nachher
liegen jeweils 150 ms Dunkelzeit, damit auch über einer grünen oder gelben
Dauer-/Ladeanzeige ein einzelner Impuls erkennbar ist. Anschließend gilt wieder
die bisherige Zustandsanzeige.

Ein dauerhaft offener Deckel löst keine Wiederholung aus. Ein Start mit
offenem Deckel oder ein ungültiges Hall-Signal wird nicht als Öffnung gewertet.
Die vorhandene Hall-Entprellung bleibt erhalten. Bei zunächst ungültigem
Fuel-Gauge-Wert wird höchstens fünf Sekunden auf einen gültigen Wert gewartet.
Danach entfällt die Anzeige für diese Öffnung. Prozentwerte außerhalb von
0 bis 100 % werden verworfen. Ein bestätigtes Schließen verwirft die Anzeige.

Fehleranzeigen haben Vorrang und verwerfen die Akkustandsanzeige für diese
Öffnung. Eine bereits laufende USB-Anschlussanzeige wird zuerst beendet.
Ein während des Akkuimpulses neu auftretendes USB-Ereignis verdrängt den
Akkuimpuls. Es wird keine verspätete Akkufarbe nach einem Fehler nachgeholt.

Die Einblendung läuft als kurze LED-Arbeit ohne Wartezeit im Supervisor.
Sie verändert weder den Fuel Gauge noch Lade-, Boost-, USB-, Temperatur-,
Spannungs-, Zeit- oder Ship-Entscheidungen. Ein LED-Schreibfehler darf weiterhin
keine Leistungsentscheidung auslösen.

## Softwareprüfung

Die Hosttests prüfen die Grenzen 20,0/20,1 und 80,0/80,1 %, ungültige Werte,
einmalige Auslösung, Dunkelzeiten, 500-ms-Impuls, Rückkehr zur vorherigen
Anzeige, fehlende Fuel-Gauge-Werte, ungültigen Hall, USB-Vorrang, Fehler-Vorrang
und LED-I2C-Ausfälle. Die bestehende Testsammlung bleibt Teil der Prüfung.

Am 05.12.2026 bestanden alle 18 Host-Testgruppen. Die neue Anzeigepolicy
und der LED-Treiber bestanden zusätzlich AddressSanitizer/UndefinedBehaviorSanitizer.
Der vollständige Firmware-Build und die Prüfung der MCUboot-Signatur waren
erfolgreich. Image-Version: `0.5.14+0`. Es wird weiterhin der öffentliche
SDK-Entwicklungsschlüssel verwendet; daraus folgt keine Produktfreigabe.
Diese Softwareprüfungen programmieren kein Case. Die anschließende
Installation und Prüfung der drei Farben wurden vom Nutzer bestätigt.

Das lokale Build-Ergebnis ist
`case_product_candidate/build/case_product_candidate/zephyr/zephyr.signed.bin`.
Die bisher veröffentlichten 0.5.13-Dateien wurden nicht ersetzt.

Am 07.12.2026 wurden alle 18 Host-Testgruppen, die beiden oben genannten
Sanitizer-Prüfungen sowie Firmware-Build und Signaturprüfung erneut erfolgreich
ausgeführt. Das unten bereitgestellte Image stammt aus diesem erneuten Build.

## Bereitgestelltes USB-Update

Image: `releases/case_product_candidate_0.5.14_signed.bin`, Version `0.5.14+0`.

Datei-SHA256:
`a685d1e1f9e2141ebbb59fa51984d52c53ffef7dbb1c44cb170e2a0f8b7acb60`

MCUboot-Image-Digest für `image test`:
`1b3217fd1b15b281043214ca360a72f6ffdd2e7153ea8fe9865155e081683b75`

Updatebefehle und Wiederherstellungshinweise stehen in [SETUP.md](SETUP.md).
Das Image ist ein Anwendungsupdate, kein vollständiges Erstflashpaket.

## Prüfung am realen Case

Vom Nutzer bestätigt: rote, gelbe und grüne Kurzrückmeldung beim Öffnen des
Deckels. Eine unabhängige Messung der Anzeigedauer oder eine vollständige
Hardwareprüfung aller Prioritätsfälle wird damit nicht behauptet.
Die Nutzerbestätigung bezieht sich auf den vorherigen lokalen 0.5.14-Build
vom 05.12.2026 (Datei-SHA256
`9c75e126f0cb2647ca5dc438d5c1cb308e3a7de22155a783cc0fea9eb70e18c9`).
Der erneute Build vom 07.12.2026 verwendet dieselben Firmware-Quelländerungen,
ist jedoch nicht bytegleich. Er wurde bei dieser Bereitstellung nicht auf
ein Case programmiert.

Zusätzlich am jeweiligen Aufbau zu prüfen:

- Erkennbarkeit und Dauer der Anzeige.
- Einmalige Auslösung je tatsächlicher Deckelöffnung und keine Wiederholung
  bei länger offenem Deckel; unveränderte normale Lade- und Zustandsanzeige.
- Vorrang von Fehler- und USB-Anschlussmeldungen sowie Rückkehr nach Ende
  des Impulses. Keine gefährlichen Akku-Fehlerbedingungen künstlich erzeugen.
- Ob beim Öffnen rechtzeitig ein gültiger geschätzter Ladezustand verfügbar ist.

Die Nutzerbestätigung ergänzt die Softwaretests um den Funktionsnachweis der
drei Anzeigefarben am Prototyp. Sie ist keine allgemeine Sicherheits- oder
Produktfreigabe. Bestehende Versuche mit 0.5.13 bleiben dieser Version zugeordnet.
