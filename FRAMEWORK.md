# OpenAlphaReader – Arduino-Pico-Framework

[README](README.md) · [Entwicklung](DEVELOPMENT.md) · [API](API.md)

OpenAlphaReader verwendet Arduino-Pico **6.5.0**. Der Build lädt die
festgelegte Version in `.toolchain/` und führt `patch_core.py` aus.
Das Skript prüft die Version und die erwarteten Quelltextstellen und
kann erneut ausgeführt werden. Eine systemweite Arduino-Installation
wird nicht verändert. Das Pico SDK ist Bestandteil des Framework-Pakets.

## 1. Native A/B-Firmwareupdates

Arduino-Pico unterstützt grundsätzlich einen eigenen OTA-Kopiermechanismus
mit einem einzelnen Anwendungsplatz. OpenAlphaReader verwendet stattdessen
die A/B-Bootauswahl des RP2350-ROMs und zwei gleich große
Firmwarepartitionen (je 2036 KiB). Dafür entfernt das Patchskript aus
`lib/rp2350/memmap_default.ld` den Abschnitt `.ota` und aus
`platform.txt` das Linken der Arduino-OTA-Kopierstub-Datei `ota.o`.
Das Buildskript begrenzt `build.flash_length` und die maximale
Uploadgröße auf eine Partition. Die Anwendung schreibt das Image in
den inaktiven Slot, prüft es und bestätigt einen neuen Boot erst nach
den Startprüfungen. ROM-Rollback und Anti-Rollback sind unterschiedliche
Mechanismen: Es wird kein OTP-Anti-Rollback oder Secure-Boot aktiviert.

## 2. Abgrenzung von Stack und Heap

Der Startstack von Core 0 erhält einen fest reservierten, separaten
8-KiB-Bereich am oberen Ende des Haupt-SRAM
(`0x2007e000` bis exklusiv `0x20080000`). Dazu ändert
`lib/rp2350/memmap_default.ld` die RAM-Länge, reserviert
`OAR_STACK`, platziert den Stack darin und setzt
`__StackTop` sowie `__StackBottom` entsprechend. Eine Linker-Assertion
prüft die Übereinstimmung von Heap- und Stackgrenze. Der zweite Kern
verwendet einen eigenen 8-KiB-Stack; der SRAM-Verlaufspuffer liegt in
einem nicht initialisierten, vom Linker reservierten Bereich.

Dadurch begrenzt die Speicheraufteilung den dynamischen Heap auf den
verbleibenden Speicher. Ein Stacküberlauf kann bei verschachtelten
Aufrufen, beispielsweise beim HTTP-Server, Speicherbereiche außerhalb
seiner Reservierung überschreiben. Das ist keine absichtliche gemeinsame
Nutzung von HTTP- und ADC-Daten. `verify_stability.py` prüft die
tatsächlichen Symboladressen, Stack-/Heapgrenzen, die DMA-Puffer und den
SRAM-Puffer im erzeugten ELF.

## 3. NTP über DHCP

In `include/lwipopts.h` wird die Verarbeitung der DHCP-Option 42
aktiviert (`LWIP_DHCP_GET_NTP_SRV=1`, maximal zwei Server).
`SNTP_GET_SERVERS_FROM_DHCP=0` verhindert, dass lwIP-SNTP automatisch
die vom DHCP-Server angebotene Liste auswählt. OpenAlphaReader übernimmt
die Liste und entscheidet anhand der konfigurierten NTP-Betriebsart.

Arduino-Pico schützt lwIP-Aufrufe durch Wrapper. Die fünf generierten
Dateien `cores/rp2040/lwip-wrappers/wrap_dhcp_{functions,externs,cases,structs,enums}.inc`
binden den DHCP-NTP-Wrapper ursprünglich an
`SNTP_GET_SERVERS_FROM_DHCP`. Das Patchskript knüpft die Bedingung
stattdessen an `LWIP_DHCP_GET_NTP_SRV`, damit der vorhandene
Mutex-geschützte Wrapper auch bei der eigenen Serverauswahl benutzt
wird.

In derselben Optionsdatei wird `SNTP_SET_SYSTEM_TIME_US` auf
`oar_sntp_set_time` umgeleitet. Die Anwendung erhält dadurch jede vom
SNTP-Client akzeptierte Zeitaktualisierung und kann den Zeitpunkt und
Zustand der letzten Synchronisation erfassen. Mit
`SNTP_CHECK_RESPONSE=1` prüft lwIP außerdem die Absenderadresse und den
Absenderport der Antwort. Die normale SNTP-Anfrage- und
Wiederholungslogik bleibt bestehen.

## 4. WLAN (CYW43)

In `libraries/lwIP_CYW43/src/utility/CYW43shim.cpp` werden zwei
Aufrufe zum WLAN-Verbindungsaufbau abgesichert. Ein offenes WLAN
benötigt kein Passwort; der Passwortzeiger darf daher null sein.
Die Passwortlänge wird entsprechend mit null statt mit
`strlen(nullptr)` übergeben.

Die abschließende Handshake-Warteschleife kann andernfalls unbegrenzt
laufen. Das Patchskript begrenzt diese zusätzliche Wartezeit auf ein
weiteres konfiguriertes Timeout-Fenster. Dies ist insbesondere bei
nicht erreichbaren oder fehlerhaft konfigurierten Netzwerken wichtig,
damit der synchrone Hauptloop nicht unnötig lange blockiert. Die
WLAN-/AP-Implementierung in `WiFiClass.cpp` bleibt unverändert.

## 5. Bluetooth-Flash-Speicher

BLE wird nur für unverbundene Advertisements verwendet. Permanente
Pairing-Schlüssel und ein separater Bluetooth-Flash-Datenspeicher
sind dafür nicht erforderlich. Damit BTstack nicht auf Flash in den
von OpenAlphaReader verwalteten Partitionen zugreift, leitet
`ble_tlv.cpp` mit zwei Linker-`--wrap`-Optionen die Funktionen
`btstack_tlv_flash_bank_init_instance` und
`pico_flash_bank_instance` auf die offizielle BTstack-TLV-none-Variante
bzw. einen inaktiven Flash-Zugriff um. Die Framework-Datei
`btstack_flash_bank.cpp` bleibt unverändert. Der Build prüft die
tatsächlich verlinkten Symbole und bricht bei einem persistenten
Bluetooth-Flash-Backend ab.

## Pflege der Anpassungen

Die Eingriffe sind gezielt und an die geprüfte Frameworkversion
gebunden. Ein Wechsel der Arduino-Pico-Version erfordert eine
Überprüfung aller Quelltextstellen, Linkergrenzen und Laufzeitpfade.
Ein Patch ist entbehrlich, wenn die betreffende Funktion im
Framework ohne Patch dieselben Anforderungen erfüllt. Die
Anwendung nutzt weiterhin den normalen synchronen WebServer;
ein asynchroner Server oder eine eigene AP-Implementierung ist
nicht erforderlich.

Siehe [Entwicklungsdokumentation](DEVELOPMENT.md) für den Build,
[Diagnose](DIAGNOSE.md) für die Laufzeitdiagnose und
[Fremdlizenzen](licenses/README.md) für die Lizenzhinweise.
