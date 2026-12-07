# Firmware-Images

Aktueller Evaluationskandidat: **0.5.14+0, Eaton-NTC**.

- Datei: `case_product_candidate_0.5.14_signed.bin`
- [Änderungen, Softwareprüfungen und bestätigte Anzeigefarben](../docs/FIRMWARE_0514.md)
- [USB-Updateanleitung](../docs/SETUP.md#firmware-update-per-usb)
- Datei-Prüfsummen: `SHA256SUMS.txt` (vom Repository-Stamm prüfen)

```bash
shasum -a 256 -c releases/SHA256SUMS.txt
```

Der MCUboot-Image-Hash für `image test` ist nicht die Datei-Prüfsumme:
`1b3217fd1b15b281043214ca360a72f6ffdd2e7153ea8fe9865155e081683b75`.

`case_product_candidate_0.5.13_signed.bin` bleibt unverändert als Referenz
für die damit durchgeführten Messungen erhalten. Die zugehörigen Angaben
stehen in [FIRMWARE_0513.md](../docs/FIRMWARE_0513.md). Die zusätzliche
Akkustandsanzeige von 0.5.14 verändert die Lade- und Schutzentscheidungen nicht.

Nur bei tatsächlich montiertem Eaton-Akku-NTC verwenden. Eine früher
installierte TDK-Firmware 0.5.4+1 beweist nicht, welcher Sensor aktuell
montiert ist. Die signierten Images sind Entwicklungsstände mit öffentlichem
SDK-Entwicklungsschlüssel, keine Sicherheits- oder Produktfreigabe.

Weitere ältere Update-Images und ihre Entwicklungsunterlagen gehören zum
privaten Archiv und werden hier nicht verteilt.
`factory_0.4.4/` ist die getrennte Erstprogrammierungsbasis für eine leere
Platine. Ein signiertes USB-Update ersetzt keine vollständige Erstprogrammierung.
