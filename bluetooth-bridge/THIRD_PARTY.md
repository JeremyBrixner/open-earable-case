# Herkunft und Lizenzen

Die übernommenen Adapterquellen mit `SPDX-License-Identifier: Apache-2.0`
behalten diese Lizenz; Text in [LICENSE](LICENSE). Die BAP-Abfolge folgt dem
Zephyr-Beispiel `bap_unicast_client` (Nordic Semiconductor, 2021–2024).

Adapterbasis:
https://github.com/TobiasRoeddiger/openearable-devkit-bridge
Referenzcommit: `a62bb76f9e22dc57515b2c4ca68b8b6e3b68d351`.

Die Ordner `music/` und `telephony/` enthalten die projektspezifisch angepassten
Nordic-Quellen und zugehörige HEX-Dateien. Die gemeinsame Ordnerstruktur
`firmware/nrf/`, `common/`, `tools/` und `tests/` erlaubt den Build und die
Ausführung der enthaltenen Hosttests ohne Zugriff auf private Arbeitsordner.
Historische Laufzeitprotokolle und Testergebnisdateien werden nicht verteilt.

Buildgrundlage ist nRF Connect SDK 3.3.3 samt west-Abhängigkeiten, einschließlich
Zephyr, Nordic-Controller und LC3. SDKs und Toolchains sind nicht gebündelt.
Verlinkte SDK-Komponenten behalten ihre ursprünglichen Bedingungen und
Nordic-Hardwarebeschränkungen. Beigefügte Texte stehen unter `licenses/`.
Apache-2.0 oder die Root-MIT-Lizenz werden nicht pauschal auf Herstellerkomponenten
übertragen.

CYBT-Herstellerquellen und -Images sind wegen ihrer abweichenden
Cypress-/Infineon-Bedingungen nicht enthalten. Die benötigte externe Seite
und ihre Einrichtung beschreibt [CYBT_LOCAL.md](CYBT_LOCAL.md). Diese Lücke
verhindert, das Paket als vollständige Zwei-Board-Erstinstallation zu bezeichnen.

Eigene Beiträge und Ausnahmen: [LICENSES.md](../LICENSES.md).
