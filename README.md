# OpenAlphaReader

OpenAlphaReader is an open-source optical reader for compatible Grundfos ALPHA circulator pumps. Using a Raspberry Pi Pico 2 W and an OPT101 photodiode amplifier, it decodes optical pump telemetry such as flow rate, pump head, operating mode and pump ID, without an electrical connection to the pump. It provides a local web interface, HTTP REST API, MQTT integration for Home Assistant and other home automation systems, and Bluetooth Low Energy emulation of the Grundfos ALPHA Reader MI401 for hydraulic balancing with the Grundfos GO Balance app. No cloud service is required.

The detailed documentation is in German. Feel free to use the translation tool of your choice.

OpenAlphaReader ist ein lokaler, quelloffener optischer Leser für kompatible Grundfos-ALPHA-Umwälzpumpen. Ein Raspberry Pi Pico 2 W und ein OPT101-Fotodiodenverstärker empfangen die optische Telemetrie der Pumpe ohne elektrische Verbindung zur Pumpe. Der Reader dekodiert die Messwerte und stellt sie über WLAN, MQTT und Bluetooth Low Energy bereit.

## Funktionen

- Aktueller Volumenstrom (l/h), Förderhöhe (m), Betriebsmodus und Pumpen-ID; optional zweiter optischer Sensor.
- Lokale zweisprachige Weboberfläche mit Verlaufsgrafiken, Einstellungen, Rohtelegrammen und EEPROM-Anzeige. Ohne Cloudanbindung.
- MQTT mit einstellbarem Intervall (Standard: 20 s), QoS 0/1, optionaler Mittelwertbildung, Telegrammzählern, EEPROM und Paketkennzeichnung.
- SRAM-Verlaufspuffer mit ca. 4.500 Sensordatensätzen zu je 64 Byte; bei einem Sensor und 20 s Standardintervall rund 25 h, bei zwei Sensoren die Hälfte. Ausstehende Pakete werden in zeitlicher Reihenfolge nachgesendet. Bei regulärem Neustart über die Weboberfläche bleibt der Verlauf mit gültigem SRAM-Checkpoint erhalten.
- Nachbildung des BLE-Advertising-Formats des Grundfos ALPHA Reader MI401 für Pumpe 1 (nachgebildete Firmwareversion 17 / 0x11). BLE ist eigenständig abschaltbar. Die offizielle [Grundfos GO Balance App](https://play.google.com/store/apps/details?id=com.grundfos.go.balance&hl=de) erkennt OpenAlphaReader als ALPHA Reader, sodass damit ein hydraulischer Abgleich möglich ist. 
- IPv4-WLAN-Einrichtungs-AP, automatisches oder manuelles NTP, lokale HTTP-API sowie native RP2350-A/B-Firmwareupdates mit Bootbestätigung und Rückfall bei unbestätigtem Start.

Die Kompatibilität hängt vom optischen 88-Byte-Telegrammformat ab. Nicht jedes ALPHA-Modell und nicht jede App für den Originalreader wird zwangsläufig unterstützt. Es handelt sich um ein eigenständiges Projekt, nicht um ein Grundfos-Produkt. 



<a href="docs/Screenshot-OpenAlphaReader.webp">
  <img src="docs/Screenshot-OpenAlphaReader.webp" width="400" alt="Screenshot von OpenAlphaReader">
</a>

## Hardware

- Raspberry Pi Pico 2 W (RP2350, 4 MB Flash; ARM-Build)
- Ein OPT101-Sensor oder -Modul, optional ein zweiter
- Je Sensor: 2,2-kΩ-Widerstand, 10-nF-Kondensator, mindestens 100 nF zur Versorgungsabblockung
- Optionaler Schließer-Taster, USB-Stromversorgung, geeignete Lichtabschirmung und Befestigung

**Alle Arbeiten spannungsfrei durchführen. Pico und OPT101 niemals elektrisch mit der Pumpenelektronik oder Netzspannung verbinden.** Den Sensor über dem optischen Sendefenster der Pumpe platzieren und bei Bedarf gegen Fremdlicht abschirmen, ohne elektrischen Kontakt zur Pumpe.

| Pico-Signal | Physischer Pin | Anschluss |
|---|---:|---|
| 3V3(OUT) | 36 | Versorgung OPT101 (beide Sensoren) |
| AGND | 33 | Verifizierte Masse / Common des OPT101 |
| GP26 / ADC0 | 31 | OUT des ersten OPT101 über 2,2 kΩ |
| GP27 / ADC1 | 32 | OUT des optionalen zweiten OPT101 über 2,2 kΩ |
| GP22 | 29 | Optionaler Taster gegen GND |
| GND | 28 | Zweiter Tasteranschluss |

Je Sensor:

```text
OPT101 OUT ── 2,2 kΩ ───┬──── GP26 (bzw. GP27)
                        │
                      10 nF
                        │
OPT101 GND ─────────────┴──── AGND (Pin 33)
```

Den RC-Tiefpass (Grenzfrequenz ca. 7,23 kHz) bestücken; der 10-nF-Kondensator gehört möglichst direkt an den ADC-Pin. Je Sensor mindestens 100 nF direkt zwischen Versorgung und Sensormasse anschließen. Beim nackten OPT101 in Standardschaltung mit einer Versorgung: Pin 1 ist VS, Pin 3 (−V) und Pin 8 (Common) an Masse; Pin 4 und 5 für den internen 1-MΩ-Rückkopplungswiderstand verbinden. Modulanschlüsse können abweichen; Schaltplan prüfen und Masse verifizieren. Nicht blind unbestückte Lötbrücken verbinden.

**Die maximal zulässige Spannung am ADC-Eingang beträgt 3,3 V.** Den OPT101 wie beschrieben mit 3,3 V vom Pico versorgen, nicht mit 5 V oder einer höheren Spannung. Bei korrekter Versorgung und Beschaltung ist die Eingangsspannung auf den vorgesehenen Bereich begrenzt. Empfehlenswert sind kurze und/oder geschirmte Leitungen und bei Bedarf eine isolierte Abschirmung.

Eine 3D-Druckvorlage für ein passendes Gehäuse könnte später ergänzt werden.

### Praktischer Aufbau, Abschirmung und Befestigung

Beim hier verwendeten WCMCU-101-Modul wurden folgende Kontakte durch Lötbrücken verbunden:

- GND und −V
- COM und GND
- OUT und 1M zur Nutzung des internen 1-MΩ-Rückkopplungswiderstands

<a href="docs/opt101-loetbruecken-rueckseite.webp">
  <img src="docs/opt101-loetbruecken-rueckseite.webp" width="300" alt="Lötbrücken auf der Rückseite des OPT101-Moduls">
</a>

<a href="docs/opt101-loetbruecke-vorderseite.webp">
  <img src="docs/opt101-loetbruecke-vorderseite.webp" width="200" alt="Lötbrücke zwischen OUT und 1M">
</a>

Der 100-nF-Abblockkondensator (Aufschrift 104) wurde direkt auf der Rückseite des Moduls zwischen VCC und GND angelötet. Er dient der Stabilisierung der Versorgungsspannung und ist nicht Bestandteil des zuvor beschriebenen RC-Tiefpasses. Das Modul hat zwar bei C2 einen Anschluss für einen Kondensator. Allerdings sind die Kontakte nicht sehr fest und mir ermittelt dem Kondensator ausgerissen. Wenn man diesen verwendet, dann sollte man einen SMD Kondensator verwenden.

<a href="docs/opt101-abblockkondensator.webp">
  <img src="docs/opt101-abblockkondensator.webp" width="300" alt="Angelöteter 100-nF-Abblockkondensator">
</a>

Zur Abschirmung gegen elektromagnetische Störungen kann der Sensor mit Alufolie umwickelt werden. Vorher wurde das Modul mit Malerkrepp umwickelt, um Kurzschlüsse zwischen der leitfähigen Alufolie und den elektrischen Kontakten zu vermeiden.

Der COM-Pin wurde bewusst nach außen gebogen. Da dieser über die Lötbrücke mit GND verbunden ist, dient er als Kontaktfläche für die Alufolie und verbindet die Abschirmung mit der Sensormasse. Die Alufolie darf keine anderen elektrischen Kontakte berühren. Das optische Empfangsfenster muss frei bleiben.

<a href="docs/opt101-isolierung.webp">
  <img src="docs/opt101-isolierung.webp" width="200" alt="Mit Malerkrepp isolierter OPT101">
</a>

Zur Befestigung an der Pumpe eignet sich beispielsweise Klettband von der Rolle. Damit lässt sich der Sensor ohne dauerhafte Veränderung der Pumpe vor dem optischen Sendefenster fixieren und bei Bedarf wieder entfernen.

<a href="docs/openalphareader-montage-pumpe.webp">
  <img src="docs/openalphareader-montage-pumpe.webp" width="350" alt="Montage des abgeschirmten Sensors an der Pumpe mit Klettband">
</a>

Der Raspberry Pi Pico 2 W wurde zum einfachen mechanischen Schutz mit Bondage Tape umwickelt. Diese selbsthaftende Kunststofffolie kommt ohne Klebstoff aus und lässt sich rückstandsfrei entfernen. Sie dient hier als Schutz vor einem versehentlichen Kurzschluss durch Berührungen mit Metall.

### Signalfilterung

Der analoge RC-Tiefpass wird durch einen digitalen gleitenden Mittelwert über
elf ADC-Abtastwerte ergänzt. Bei 192 kS/s pro Sensor entsteht die erste
Sperrstelle (Notch) bei rund 17,45 kHz. Damit werden auch Störfrequenzen in
der Umgebung dieser Sperrstelle stark gedämpft, nicht nur eine exakt
festgelegte Frequenz. Im untersuchten Signal lag die Überlagerung bei
rund 17,9 kHz. Auch um 20 kHz wirkt das Filter noch deutlich; siehe
[Diskussion im AlphaRepeater-Projekt](https://github.com/JsBergbau/AlphaRepeater/issues/2).
Die eigentliche optische Datenübertragung mit
9600 Baud wird weiterhin dekodiert: Ein Bit dauert etwa 104 µs, das
Filterfenster etwa 57 µs. Die Grundfrequenz einer wechselnden Bitfolge
beträgt 4,8 kHz; diese wird deutlich weniger gedämpft als die Störung.

![Theoretischer Frequenzgang des analogen RC-Tiefpasses, des digitalen gleitenden Mittelwerts und beider Filter zusammen](docs/filter-frequenzgang.svg)

Theoretischer Frequenzgang, keine Messung. Die digitale Sperrstelle ist
nicht unabhängig von Abtastrate und Fensterlänge. Die kombinierte
Dämpfung gilt für Störungen vor dem analogen Filter. Die tatsächliche
Signalqualität hängt unter anderem von Sensorposition, Störfrequenz
und Amplitude ab. Die [Entwicklungsdokumentation](DEVELOPMENT.md)
erklärt die Implementierung. 

## Erstinstallation

Dateien aus derselben Veröffentlichung verwenden. Auf einem neuen Pico muss die Partitionstabelle vor der Anwendung installiert werden.

1. USB abziehen, integrierten **BOOTSEL**-Taster halten, USB anschließen und Taster loslassen.
2. **`PartitionTable.uf2`** auf das USB-Laufwerk RP2350/RPI-RP2 kopieren. Schreibvorgang und automatischen Neustart vollständig abwarten.
3. Der Raspberry Pi Pico 2 W wird wieder als Laufwerk erkannt. Andernfalls erneut auf dieselbe Weise BOOTSEL aufrufen.
4. **`OpenAlphaReader.uf2`** auf das Laufwerk kopieren. Start des Readers abwarten.
5. Mit dem WLAN **`OpenAlphaReader-XXXXXX`** (letzte drei Bytes der WLAN-Stations-MAC-Adresse, ohne Doppelpunkte) verbinden. Der Einrichtungs-AP ist zunächst offen. **http://192.168.4.1/** aufrufen.
6. WLAN-Einstellungen eingeben und speichern. Die zugeteilte IP-Adresse im Router nachsehen und im Browser öffnen. Der AP schließt bei WLAN-Verbindung zum gesetzten WLAN oder nach fünf Minuten. Der optionale Taster kann ihn erneut öffnen oder kurz die Stromversorgung trennen. 
7. Unter System Firmwareversion, Flash-Layout und Bootbestätigung prüfen; unter Diagnose auf steigende gültige Telegrammzähler achten und die Sensorposition optimieren. MQTT, NTP, BLE und bei Bedarf den zweiten Sensor konfigurieren. Ein Web-Passwort setzen.

Der Gerätename wird auch als DHCP-Hostname und MQTT-Client-ID verwendet;
bei aktivierter MQTT-Paketkennzeichnung erscheint er im Feld `device`.

Bei Verbindungsverlust versucht der Reader etwa einmal pro Minute, das konfigurierte WLAN erneut zu erreichen. Mit lokalem MQTT-Broker und Zeitserver (oder deaktiviertem NTP) ist kein Internetzugang erforderlich.

### Optionaler Taster (GP22)

Ein interner Pull-up ist aktiv. Einen Schließer direkt zwischen GP22 und GND anschließen. Ein Widerstand ist nicht erforderlich.

| Bedienung | Wirkung |
|---|---|
| Kurz drücken (mindestens 50 ms, weniger als 15 s) und loslassen | Einrichtungs-AP öffnen |
| 15 s gedrückt halten | Werksreset mit LED-Rückmeldung und Neustart nach geprüfter Speicherung der Werkseinstellungen |

Der Werksreset löscht gespeicherte Einstellungen, Zugangsdaten und Verlauf, nicht aber Firmware oder Partitionstabelle. Regulärer Neustart und Werksreset sind auch unter System verfügbar. Der integrierte BOOTSEL-Taster dient dem USB-Flashen, nicht dem Werksreset.

### Firmware-Updates (OTA)

Nach der Erstinstallation unter **System** die Datei `OpenAlphaReader.bin` oder `OpenAlphaReader.uf2` der gewünschten Veröffentlichung auswählen. **Nicht** `PartitionTable.uf2` für reguläre Updates hochladen. Stromversorgung und WLAN bis zum Ende des Updates und Neustarts belassen. Danach System erneut öffnen, Version und Bootbestätigung prüfen. Das Update wird in den inaktiven Firmware-Slot geschrieben; das ROM kann bei unbestätigtem Boot automatisch auf die vorherige Firmware zurückfallen (Rollback). Dies garantiert keine Wiederherstellung bei jedem Laufzeitfehler. Ein Anti-Rollback-Schutz wird nicht aktiviert: Auch eine ältere, kompatible OpenAlphaReader-Firmware kann über die Weboberfläche installiert werden. Die Firmware enthält einen Integritätshash, aber keine Signatur und keine OTP-Sperre gegen andere Firmware. USB-BOOTSEL bleibt der Wiederherstellungsweg; die Partitionstabelle nur bei Bedarf erneut installieren. Einstellungen bleiben bei kompatiblem Konfigurationsformat erhalten, die Historie nicht.

## Sicherheit

Die Web-API nutzt HTTP und optional Basic-Authentifizierung (Benutzer `admin`). Auch MQTT ist unverschlüsselt. Nur in einem vertrauenswürdigen lokalen Netz betreiben; keine Portweiterleitung oder Freigabe des Einrichtungs-AP bzw. HTTP/MQTT-Dienstes ins Internet. Der Einrichtungs-AP ist offen, auch nach einem Werksreset. Ein Passwort beschränkt den HTTP-Zugriff, verschlüsselt jedoch weder Zugangsdaten noch Verkehr. Firmware nur aus vertrauenswürdiger Quelle verwenden; Image-Hash und Transport-CRC sind Integritätsprüfungen, keine Herausgebersignatur. Diagnosedaten können Geräte- und Netzwerkkennungen enthalten; vor einer Weitergabe prüfen.

## Dokumentation und Quellcode

- [HTTP-API und MQTT](API.md)
- [Diagnose](DIAGNOSE.md)
- [Build, Tests und Python-Werkzeuge](DEVELOPMENT.md)
- [Anpassungen am Arduino-Pico-Framework](FRAMEWORK.md)
- [Lizenz](LICENSE) und [Fremdlizenzen](licenses/README.md)

Aktuelle Veröffentlichung: **1.0.0**, Arduino-Pico **6.5.0**. Der Quellcode steht in `OpenAlphaReader/`; `build.sh` baut die Software lokal unter Linux und erzeugt Installations- und OTA-Dateien. Der Projektquellcode steht unter GPLv3 mit einer gezielten [Linking-Ausnahme](LICENSE-EXCEPTION) für BTstack und CYW43. Die Lizenzen der Abhängigkeiten gelten unabhängig davon.

## Quellen

- [OPT101-Datenblatt](https://www.ti.com/lit/ds/symlink/opt101.pdf)
- [RP2350-Datenblatt](https://datasheets.raspberrypi.com/rp2350/rp2350-datasheet.pdf)
- [Arduino-Pico](https://github.com/earlephilhower/arduino-pico)
- [Natives OTA-Beispiel des Pico SDK](https://github.com/raspberrypi/pico-examples/tree/master/pico_w/wifi/ota_update)
- [AlphaDecoder](https://github.com/JsBergbau/AlphaDecoder) (BLE-Format, Skalierung, EEPROM)
- [ALPHA2-GO-Protokolluntersuchung](https://github.com/CDank/esphome-grundfos-alpha2go-component/blob/main/docs/protocol.md)
