# Fremdlizenzen

[Projekt-README](../README.md)

OpenAlphaReader-Projektquellcode: [GPLv3](../LICENSE) (GPL-3.0-only) mit [zusätzlicher Linking-Erlaubnis](../LICENSE-EXCEPTION)
nach Abschnitt 7 GPLv3 für BTstack und CYW43.
Framework, SDK, Bibliotheken, Werkzeuge und Firmware des Funkcontrollers
unterliegen ihren eigenen Lizenzen. Die Hinweise in diesem Verzeichnis
stammen aus genau dem zum Build verwendeten Arduino-Pico-6.5.0-Paket.
Sie ersetzen nicht die Lizenzhinweise der einzelnen Upstream-Quelldateien
und erteilen keine weitergehenden Rechte an fremder Software.

| Komponente | Hinweis |
|---|---|
| Arduino-Pico | [LGPL 2.1](Arduino-Pico-LGPL-2.1.txt) |
| ArduinoCore-API | [Lizenz](ArduinoCore-API.txt) |
| Pico SDK | [Lizenz](Pico-SDK.txt) |
| lwIP | [Lizenz](lwIP.txt) |
| BTstack | [Upstream](BTstack.txt), [Raspberry-Pi-Hardwarelizenz](BTstack-Raspberry-Pi.txt) |
| CYW43-Treiber / Funkfirmware | [Upstream](CYW43.txt), [Raspberry-Pi-Hardwarelizenz](CYW43-Raspberry-Pi.txt), [Firmwarehinweis](CYW43-firmware-notice.txt) |
| TinyUSB | [Lizenz](TinyUSB.txt) |
| http-parser | [Lizenz](http-parser.txt) |
| littlefs | [Lizenz](littlefs.txt) |
| libb64 | [Lizenz](libb64.txt) |

Festgelegtes Framework-Archiv einschließlich SDK-Quellcode und Originalhinweisen:
[rp2040-6.5.0.zip](https://github.com/earlephilhower/arduino-pico/releases/download/6.5.0/rp2040-6.5.0.zip).
SHA-256 aus dem offiziellen Board-Paketindex:

```text
87c6437523300457c18ccfa915142386497e7a05f8357dc9fcba328a4c413d21
```

Build-Werkzeuge und versionsgebundene Änderungen sind in der
[Entwicklungsdokumentation](../DEVELOPMENT.md) erklärt. Projektquellcode
und Patchskript sind enthalten; vorhandene Copyright-Hinweise beim Patchen
und Weitergeben von Abhängigkeiten nicht entfernen.

**Weitergabe der Binärdateien:** Die gezielte Linking-Erlaubnis
gestattet die Kombination des Projektquellcodes mit BTstack und CYW43
unter deren jeweils geltenden Lizenzbedingungen. Sie ändert keine
Fremdlizenz und hebt Hardwarebeschränkungen nicht auf. Die Firmware ist
für den Raspberry Pi Pico 2 W (RP2350) vorgesehen. Bei Weitergabe
müssen die vollständigen Lizenzhinweise und der zugehörige Quellcode
für den konkreten Build nach den jeweils geltenden Bedingungen
bereitgestellt werden. Dazu gehören die exakte OpenAlphaReader-Quelle,
das oben bezeichnete Framework einschließlich SDK/Bibliotheken und
die Build- und Patchskripte; beim Spiegeln von Quellen die
Fremdlizenzen beachten. Die Ausnahme kann nur für Code gewährt werden,
für den die Projekturheber diese Rechte besitzen.
