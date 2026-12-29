# OpenAlphaReader – Entwicklung

[README](README.md) · [API](API.md)

## Lokaler Build

Voraussetzungen: Linux x86_64 (für diesen Build getestet); AArch64 ist
im Skript vorgesehen, hier aber ungetestet. Bash, curl, tar, Python 3,
sha256sum, Internetzugang beim ersten Build und mehrere GB freier Speicher.
Kein root und keine Arduino IDE erforderlich. Für Host-Tests zusätzlich
C++17-Compiler (g++) und Node.js. Unter Debian/Ubuntu die entsprechenden
Pakete curl, tar, python3, coreutils, g++ und nodejs installieren.

```bash
bash build.sh
bash tests/run.sh
(cd firmware && sha256sum -c SHA256SUMS)
```

Das Skript verwendet fest Arduino CLI 1.2.2, Arduino-Pico 6.5.0 und den
Raspberry Pi Pico 2 W mit 4 MB Flash (ARM). Downloads liegen ausschließlich
in `.toolchain/`, mit eigener Paketkonfiguration. Das Arduino-Pico-Paket
enthält bereits das Pico SDK; es sind keine zwei unabhängigen
Laufzeitumgebungen. Mit `JOBS=2 bash build.sh` den Parallelismus begrenzen.

Quellcode in `OpenAlphaReader/` (minimaler Arduino-.ino-Einstieg,
Implementierung in main.cpp und den weiteren Modulen). Host-Tests sind
kein Ersatz für Hardwaretests. Build, fertiges ELF und Images mit Integritätshash
werden geprüft; WLAN, NTP, Bluetooth, Sensor und OTA müssen zusätzlich
auf dem Pico 2 W getestet werden.

## Architektur

Die notwendigen Änderungen am Arduino-Pico-Framework einschließlich
Linker- und BLE-Integration sind in [FRAMEWORK.md](FRAMEWORK.md) separat
dokumentiert. Das Buildskript wendet sie automatisch an.

Der zweite Kern erfasst per ADC/DMA 192 kS/s je aktiviertem Sensor,
unabhängig von synchronen Webanfragen. Das optische Protokoll nutzt
9600 8N1 und CRC-Prüfung; ein digitaler 11-Sample-Mittelwert ergänzt
den analogen RC-Tiefpass. Siehe [Frequenzgang im README](README.md#signalfilterung).
Je Sensor arbeitet der gleitende Mittelwert mit elf aufeinanderfolgenden
Abtastwerten. Seine erste Nullstelle liegt bei 192 kHz / 11 ≈ 17,45 kHz;
die feste Gruppenlaufzeit beträgt fünf Abtastperioden (ca. 26 µs).
Bei 4,8 kHz beträgt die theoretische Dämpfung beider Filter zusammen
rund 2,7 dB. Bei 17,9 kHz sind es zusammen rund 40 dB, bei 20 kHz rund
27 dB. Dies sind Modellwerte, keine Rekonstruktion einer Messung. Flash-Lösch- und Schreibvorgänge parken ADC/DMA vorübergehend, damit beide Kerne während des Flash-Zugriffs sicher bleiben.
Die Watchdog-Aktualisierung auf Core 0 hängt vom ADC-Fortschritt ab.
Der synchrone HTTP-Server begrenzt Sendezeiten und gibt Verbindungen
nach Bearbeitung frei; ein asynchroner Webserver ist nicht erforderlich.

Der Verlaufspuffer mit rund 4.500 Sensordatensätzen zu je 64 Byte liegt in einem nicht initialisierten
SRAM-Bereich. Ein CRC-geschützter Checkpoint prüft Build und Slot und
wird nur bei einem beabsichtigten regulären Neustart übernommen. Ein Watchdog-Reset, Stromverlust oder Firmwarewechsel ist kein regulärer Neustart; dann wird kein Verlauf wiederhergestellt.

## Python-Werkzeuge

| Datei | Aufgabe | Benötigt für |
|---|---|---|
| generate_web.py | Extrahiert eingebettete Webseite, erzeugt deterministisches Gzip, SHA-256-ETags je Darstellung und Quellcode-Build-ID in web_generated.h. | Build |
| patch_core.py | Prüft die Frameworkversion und nimmt die in [FRAMEWORK.md](FRAMEWORK.md) erklärten Integrationsänderungen vor. | Build |
| seal_firmware.py | Erzeugt und prüft mit picotool RP2350-A/B-Partitionstabelle, BIN mit Hash und TBYB-Bootmetadaten sowie Anwendungs-UF2. | Build |
| verify_stability.py | Prüft mit ARM-nm/objdump die echten ELF-Speicheradressen, DMA-Ausrichtung/-Trennung, SRAM-Parkcode, Stackschutz, SRAM-Verlaufspuffer und minimalen Linker-Heap. | Build |
| resolve.py | Übersetzt Prozessoradressen aus Diagnose-JSON mit passendem ELF und arm-none-eabi-addr2line in Symbole/Quellzeilen. | Nur Fehlersuche |
| tests/test_dma_recovery.py | Kompiliert echten extrahierten Samplingcode mit Hardwareattrappen; prüft DMA-Wiederanlauf, Ringausrichtung und Flash-Park-Rennen. | Automatische Tests |
| tests/test_mqtt_payload.py | Prüft MQTT- und Live-Pumpen-Serializer für eine/zwei Pumpen, null, optionale Zähler, Paket-IDs und EEPROM. | Automatische Tests |
| tests/test_mqtt_client.py | Simuliert die MQTT-Verbindung mit Keepalive, Ping, Timeout und regelmäßigen Publikationen. | Automatische Tests |
| tests/test_web_build.py | Prüft Gzip-Bytes, Hashes, Cache und Antwortlogik. | Automatische Tests |
| tests/test_server_lifecycle.py | Testet synchronen HTTP-Scheduler mit simulierten TCP-Clients. | Automatische Tests |
| tests/replay_rigol.py | Optionales Offline-Einspielen eigener Rigol-Oszilloskop-CSV über simulierten RC-Filter und C++-Decoder. Benötigt NumPy und SciPy; keine Messdateien enthalten. | Optionale Protokollanalyse |

`tests/run.sh` kompiliert und startet zusätzlich C++-Host-Tests und
Node.js-Tests der Browserlogik. Es baut auch das Replay-Werkzeug;
`python3 tests/replay_rigol.py /pfad/zur/messung.csv` bei Bedarf separat
aufrufen.

## Build-Dateien

| Datei in firmware/ | Zweck |
|---|---|
| PartitionTable.uf2 | Nur Erstinstallation; native A/B-Partitionstabelle |
| OpenAlphaReader.uf2 | USB-Installation oder Webupdate |
| OpenAlphaReader.bin | Direktes OTA-Image / empfohlenes Webupdate |
| OpenAlphaReader.elf | Exaktes Programm mit Symbolen/Debug-Informationen; nicht auf Pico installieren |
| OpenAlphaReader.map | Speicher- und Symbolübersicht des Linkers; nicht installieren |
| SHA256SUMS | Prüfsummen der Dateien |
| ImageVerification.txt | picotool-Prüfung von Image-Metadaten/Hash/Partitionstabelle |

Flash-Offsets (relativ zum physischen Flash-Anfang): 0x000000–0x001fff
Partitionstabellenbereich, Slot A 0x002000–0x1fefff, Slot B
0x1ff000–0x3fbfff, Konfigurationssektoren 0x3fc000 und 0x3fd000,
Reserve 0x3fe000–0x3fffff. Beide Firmware-Slots sind 2036 KiB groß.
Das ELF enthält Symbole und Debug-Informationen zum genauen Build.
Der Linker-MAP zeigt Speicherbelegung und Symboladressen. Der Hash schützt
vor unbemerkter Veränderung, nicht vor fremder Firmware; ein privater
Signaturschlüssel ist nicht erforderlich.

Konfigurationsschreibvorgänge sind von der aktiven Firmware getrennt,
werden rückgelesen und mit CRC und Generation versehen.

Siehe [Diagnose](DIAGNOSE.md) für die Erläuterung der Flash-, ADC- und HTTP-Zähler.
