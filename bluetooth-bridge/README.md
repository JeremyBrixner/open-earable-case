# Bluetooth-Bridge: Musik und Telefonie

Getrennte Nordic-Stände für Musik und CVSD-Telefonie. Keine gemeinsame Firmware mit
automatischer Musik-/Telefonie-Umschaltung und keine Produktfreigabe.

| Stand | Funktion und Signalweg |
| --- | --- |
| `music/` | iPhone → Classic A2DP/SBC → CYBT → I²S 44,1 kHz → nRF5340 DK → LC3/LE Audio 48 kHz → beide OE2. |
| `telephony/` | iPhone ↔ HFP/CVSD 8 kHz ↔ CYBT ↔ I²S ↔ nRF5340 DK ↔ LE Audio 16 kHz ↔ OE2. Mikrofon vom linken Earable. |

## Inhalt und wichtige Lücke

Je Stand: `firmware/nrf/` und `common/` (Nordic-Quellen),
`firmware-images/` (zusammengehörige App-/Network-HEX), `tools/`, `tests/`.
Die Telefonie-Quellen und -Images gehören zum CVSD-/8-kHz-Profil.
Firmwarelogik gegenüber dem gesicherten Stand unverändert übernommen.

**CYBT-Quellen und CYBT-Images fehlen hier bewusst:** Die vorhandene
Cypress/Infineon-Lizenz verlangt Vertraulichkeit des Quellcodes und schränkt
die Verteilung von Firmware ein. Der Ordner ist deshalb allein kein
vollständiges Zwei-Board-Flashpaket. Benötigte externe Komponenten und
Einrichtung stehen in [CYBT_LOCAL.md](CYBT_LOCAL.md).
Vor Veröffentlichung dieses Teils müssen die Weitergaberechte geklärt werden.
SDKs, Toolchains, Flash-Komplettbackups und Kopplungsschlüssel sind nicht enthalten.

## Hardware und Verdrahtung

nRF5340 DK **PCA10095**, **CYBT-413055-EVAL**, zwei OpenEarables OE2 und iPhone
(Testgerät: iPhone 16). Diese Images sind **nicht für die Case-Platine** bestimmt.
Die OE2 wurden beim Nachweis nicht neu geflasht; ihre genaue Firmwareversion
wurde nicht ausgelesen. Änderungen daran können einen erneuten Test erfordern.

Verdrahtung nur spannungsfrei ändern; gemeinsame Masse, keine Verbindung der
Versorgungsschienen. Beide Boards separat über ihre vorgesehenen USB-Anschlüsse
versorgen. CYBT ist I²S-Master, Nordic I²S-Slave.

| CYBT-Pin | nRF5340 DK | Funktion |
| --- | --- | --- |
| P0 | P1.04 | I²S-Bittakt |
| P2 | P1.05 | I²S-Kanaltakt |
| P29 | P1.06 | Audio CYBT → DK |
| GND | GND | Masse |
| P38 | P1.07 | Mikrofon DK → CYBT, **nur Telefonie** |

## Benutzen

1. Auf **beiden Boards denselben Anwendungsfall** verwenden: Musik oder Telefonie.
2. Boards versorgen und beide OE2 einschalten. DK BUTTON1 kurz drücken, um das
   gespeicherte Paar wiederzuverbinden; fünf Sekunden halten für ein neues Paar.
3. iPhone koppeln: Musik mit **„wiced a2dp sink“**, Telefonie mit
   **„CYBT HFP Probe“**. Nach einem Profilwechsel alte iPhone-Kopplung ggf.
   ignorieren und neu koppeln. Anrufe am iPhone annehmen und CYBT als Audioziel wählen.
4. Wiedergabe zunächst leise starten. Bei Telefonie beide Gesprächsrichtungen prüfen.

Die DK-Konsole nutzt 115200 Baud; `PAIR`, `RECONNECT`, `SUSPEND`, `RADIO` und
`CAPTURE` sind Diagnosebefehle. `RESET` löscht die gespeicherte Earable-Paarung
und ist **kein allgemeiner Hardware-Reset**. Musik startet mit 44,1-kHz-Eingang;
`RATE 48000` nur bei tatsächlich ausgehandelten 48 kHz. Telefonie nutzt 8 kHz.

## Bauen, Prüfen und Programmieren

Getestete Buildumgebung: nRF Connect SDK **3.3.3**, Nordic-Toolchain
**0c0f19d91c**. Vom Repository-Hauptordner:

```bash
bash bluetooth-bridge/music/tools/build.sh
# ODER, nicht gleichzeitig auf dieselbe Hardware:
bash bluetooth-bridge/telephony/tools/build.sh
python3 bluetooth-bridge/tools/check_files.py
bash bluetooth-bridge/tools/test_host.sh
```

Die Buildskripte akzeptieren SDK-Pfad, Toolchain-Pfad und Buildordner als
Positionsargumente. Sie programmieren keine Hardware. Standard-Buildordner:
`/private/tmp/oe-cybt-le-build` bzw. `/private/tmp/oe-cybt-call-build`.
Hosttests brauchen Clang, Prüfsummenprüfung Python 3. Tests ersetzen keinen Hörtest.

Die gesicherten HEX-Dateien sind normale DK-Images, **keine MCUboot-/mcumgr-
Updates für das Case**. Zum Programmieren mit Nordic Programmer oder J-Link
die zum Stand gehörige `application.hex` auf den Application-Core und
`network.hex` auf den Network-Core des DK laden und verifizieren. Vorher die
DK-Seriennummer prüfen und andere Nordic-Zielgeräte trennen. Nicht zwischen
Ständen mischen. Ein Wechsel kann gespeicherte Kopplungen zurücksetzen.
CYBT separat mit dessen passendem, lokalem ModusToolbox-Projekt programmieren;
die Herstellerabhängigkeiten müssen vorhanden sein (siehe CYBT_LOCAL.md).

## Grenzen

Musik: kein Mikrofonrückkanal, keine Sensorweiterleitung. Telefonie: CVSD-
Sprachbandbreite; keine Weiterleitung der iPhone-HFP-Lautstärkeregelung und
keine Anrufbedienung über OE2-Tasten. Der erfolglose mSBC-Test beweist keine
grundsätzliche Hardware-Unmöglichkeit von mSBC.

Dies ist keine Validierung von Langzeitbetrieb, Reichweite, gemessener Latenz
oder objektiver Audioqualität. Frühere Versuchsprotokolle bleiben privat archiviert.
Lizenzen und Herkunft: [THIRD_PARTY.md](THIRD_PARTY.md).

Veröffentlichungsumfang: Keine ELF-Debugdateien, privaten Arbeitsordner,
Messprotokolle oder Ergebnisdateien. Die flashbaren HEX-Dateien bleiben
bytegleich erhalten. Die Paketprüfsummen beziehen sich auf diesen Nachbaustand.
