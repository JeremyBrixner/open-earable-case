# Firmware-Images

Aktueller Evaluationskandidat: **0.5.13+0, Eaton-NTC**.

- Datei: `case_product_candidate_0.5.13_signed.bin`
- [Änderungen, Grenzen und Hardware-Gegencheck](../docs/FIRMWARE_0513.md)
- [USB-Updateanleitung](../docs/SETUP.md#firmware-update-per-usb)
- Datei-Prüfsummen: `SHA256SUMS.txt` (vom Repository-Stamm prüfen)

```bash
shasum -a 256 -c releases/SHA256SUMS.txt
```

Der MCUboot-Image-Hash für `image test` ist nicht die Datei-Prüfsumme:
`1c7aa9fbe67dcf988482f34f95c653f7d9ad6ff5a5dede7d9ef2e7e9493fd0d5`.

Nur bei tatsächlich montiertem Eaton-Akku-NTC verwenden. Eine früher
installierte TDK-Firmware 0.5.4+1 beweist nicht, welcher Sensor aktuell
montiert ist. Die signierten Images sind Entwicklungsstände mit öffentlichem
SDK-Entwicklungsschlüssel, keine Sicherheits- oder Produktfreigabe.

Ältere Update-Images und ihre Entwicklungsunterlagen gehören zum privaten
Archiv und werden hier nicht verteilt.
`factory_0.4.4/` ist die getrennte Erstprogrammierungsbasis für eine leere
Platine. Ein signiertes USB-Update ersetzt keine vollständige Erstprogrammierung.
