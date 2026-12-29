# OpenAlphaReader – HTTP-API und MQTT

[README](README.md)

Basis-URL: `http://192.168.4.1/` am Einrichtungs-AP, sonst die
im WLAN zugeteilte IP. HTTP, kein HTTPS. Bei gesetztem Web-Passwort
ist auf allen regulären Endpunkten HTTP Basic Auth (Benutzer `admin`)
erforderlich. Ohne Passwort ist die API frei zugänglich. Ein unbekannter
Pfad ergibt nur eine generische 404-Antwort.

Lesende Requests sind GET. Ändernde POST-Requests benötigen zusätzlich
`token` aus GET /api/config (zufälliger Token pro Start, nicht dauerhaft).
Parameter als URL-encoded Formularwerte; OTA-Datenblöcke sind rohe Binärdaten mit eigenen Headern.
Keine Passwörter werden von GET /api/config zurückgegeben; die Felder `wifi_password_set`, `mqtt_password_set` und `web_password_set` zeigen mit 0/1 an, ob sie gesetzt sind.
Das HTTP-API-Format ist umfangreicher als das MQTT-Format.

| Methode | Pfad | Inhalt |
|---|---|---|
| GET | / | HTML, CSS, JS inklusive Übersetzung und Diagramm |
| GET | /api/state | Geräte- und Sensorzustand, Diagnose, Puffer |
| GET | /api/pumps | Nur aktuelle Pumpenwerte mit Zeitstempel |
| GET | /api/config | Gespeicherte Einstellungen ohne Passwörter, Änderungstoken und Boot-ID |
| POST | /api/config | Teiländerung der Konfiguration, sofortige Übernahme |
| GET | /api/history?seconds=900 | Zeitfenster des Ringpuffers, 0 = gesamter Puffer |
| GET | /api/raw?pump=1 | Letztes Rohtelegramm, EEPROM und Gültigkeitskarte |
| POST | /api/wifi/scan | Einmalige asynchrone WLAN-Suche starten |
| GET | /api/wifi/scan | Status und einmalig abrufbare Ergebnisse |
| POST | /api/reboot | Neustart |
| POST | /api/reset | Werksreset beider aktuellen Konfigurationssektoren |
| POST | /api/update/start | Update-Sitzung initialisieren |
| POST | /api/update/chunk | Einen BIN-Block (max. 4096 Bytes) senden |
| GET | /api/update/status | Sitzung, Phase, Fortschritt, Heap und Flash-Diagnose |
| POST | /api/update/finish | Image prüfen, Header freigeben, Neustart veranlassen |
| POST | /api/update/cancel | Aktive Sitzung abbrechen |
| GET | /api/diag | Detaillierte Diagnose |

## HTTP-Cache

GET / unterstützt gzip und identity. Der Response enthält
`Cache-Control: private, no-cache`, `Vary: Accept-Encoding` und einen SHA-256-ETag
über die tatsächlich übertragene Darstellung. Bei passendem `If-None-Match` folgt
nach Passwortprüfung HTTP 304 ohne Body. Live-APIs sind nicht cachebar. Gzip wird
beim Build erzeugt.

## Status

`/api/state` liefert u. a. device, firmware, wifi, ap, ip, mqtt, ble,
ntp (gültige Zeit), timestamp (Unix-Sekunden UTC oder null),
ntp_mode, ntp_source, ntp_servers (Array der aktuell ausgewählten
Serveradressen), ntp_server (erste Adresse oder null),
ntp_current_source_synced (Antwort seit Quellenauswahl),
ntp_sync_age_s (letzte akzeptierte NTP-Antwort), uptime_s, slot (0=A, 1=B),
layout_ok, boot_confirmed, config_generation, config_loaded, config_read_ok,
config_read_a_rc, config_read_b_rc, flash_last_op, flash_last_rc,
flash_last_offset, adc_blocks, capacity, count, pending, lost, record_bytes,
buffer_bytes, heap_free, history_seconds und pumps; außerdem `boot_id`, `reset` und `ota` (siehe unten).

`history_seq` (letzte Messsequenz), `history_now_s` (monotone
Historienzeit in Sekunden, kann größer als uptime_s sein),
`history_restored` (SRAM-Checkpoint beim Start übernommen).

`capacity/count/lost` zählen Sensor-Datenpunkte; `pending` zählt noch nicht
bestätigte logische MQTT-Pakete. `history_seconds` ist die geschätzte
Kapazitätsdauer mit aktuellem Intervall und Sensoranzahl.

Beispiel des Inhalts von `pumps[0]`:

```json
{"pump":1,"receiving":true,"flow_l_h":107.57,"head_m":1.055,"mode":4,"pump_id":"123456","crc_errors":2,"valid_frames":214,"adc_overruns":0,"age_ms":15,"adc_min":4,"adc_max":62,"adc_span":30,"adc_raw_span":58,"eeprom_words":128}
```

ADC-Werte in Counts (12 Bit); Browser rechnet mit nominal 3,3 V um.
CRC-Quote = 100 × crc_errors / (crc_errors + valid_frames).
Ohne Empfang sind die vier Pumpenwerte null und receiving false.
Bei aktivierter zweiter Pumpe enthält pumps ein zweites Objekt.

### Kompakte Pumpenwerte

`GET /api/pumps` liefert die Momentanwerte ohne Geräte- und Diagnosefelder.
Der Endpunkt verwendet dieselbe Erfassung, Skalierung und
Empfangsprüfung wie `/api/state`. 

```json
{"timestamp":1760000000,"pumps":[{"pump":1,"receiving":true,"flow_l_h":107.57,"head_m":1.055,"mode":4,"pump_id":"123456"}]}
```

`timestamp` ist UTC in Unix-Sekunden oder null, wenn keine gültige
Uhrzeit verfügbar ist. Bei aktivierter zweiter Pumpe enthält das Array
auch ein Objekt mit `pump: 2`. Ohne Empfang lauten `receiving` false und
die vier Pumpenwerte null. Die Werte werden nicht über das
MQTT-Intervall gemittelt.

## Konfiguration

| Parameter | Werte |
|---|---|
| ssid, wifi_pass | WLAN-Name, Passwort; leer bei gleicher SSID = Passwort behalten |
| clear_wifi | 1 löscht WLAN-Passwort, z. B. offenes Netz |
| ntp_mode | 0 manuell, 1 Auto/Fallback (Standard), 2 DHCP-only, 3 aus |
| ntp | Server bzw. Ersatzserver |
| broker, port, user, mqtt_pass, topic | MQTT-Verbindung, Port 1–65535; leerer Broker deaktiviert MQTT |
| clear_mqtt | 1 löscht MQTT-Passwort |
| interval, qos | 1–3600 s (Standard 20 s), 0 oder 1 (Standard 0) |
| mqtt_diag, mqtt_counters, ee_mqtt, average | je 0/1; voneinander unabhängig |
| second, ble | je 0/1, zweiter Sensor bzw. BLE |
| timeout | 1–60 s ohne gültiges Telegramm |
| threshold1, threshold2 | −1 automatisch, sonst 0–4095 ADC-Counts |
| scale1, scale2 | 0 ursprüngliches Profil, 1 doppelte Skalierung |
| web_pass, clear_web | Neues Web-Passwort / 1 zum Löschen |
| token | Pflicht bei POST |

Nur gesendete Felder werden geändert. Bei Wechsel der SSID und leerem
Passwort wird ein zuvor gespeichertes WLAN-Passwort nicht übernommen.
Bei erfolgreichem Speichern: `{"ok":true,"reboot":false}`.
Bei Fehler HTTP 400, 403, 409 oder 500 mit Fehlerbeschreibung. Der Browser
verwendet URL-encoded Daten.

Beispiel mit curl und jq (Passwort wird bei `-u admin` interaktiv abgefragt):

```bash
url=http://192.168.4.1
curl -u admin "$url/api/state"
token=$(curl -s -u admin "$url/api/config" | jq -r .token)
curl -u admin -X POST "$url/api/config" \
  --data-urlencode "token=$token" --data "interval=30&mqtt_counters=1"
```

Ohne gesetztes Passwort `-u admin` weglassen. Alternativ lässt sich das
Passwort direkt angeben:

```bash
 curl -u 'admin:PASSWORT' "$url/api/pumps"
```

Das führende Leerzeichen verhindert bei Bash mit `HISTCONTROL=ignorespace`
oder `ignoreboth` den History-Eintrag. Trotzdem kann das Passwort als
Kommandozeilenargument zeitweise in der Prozessliste stehen und von
anderen ausgelesen werden. Die interaktive Abfrage ist vorzuziehen.

## Verlauf und Rohdaten

History: JSON-Array von Zeilen
`[monotone_sekunden, pumpennummer, flow_l_h, head_m, gesendet_0_oder_1]`.
Monotone Historiensekunden (kein Unix-Zeitstempel). Nach SRAM-Wiederherstellung laufen sie näherungsweise weiter; die Dauer der Neustartunterbrechung ist nicht exakt bekannt. Der HTTP-Header
`X-OAR-Data-Points` enthält die Anzahl der Datenpunkte vor der
Schrittweitenreduktion. Werte ohne Empfang sind null. seconds=0 für
den gesamten Puffer, andere Werte bis 86400. API kann mehrere Pumpen
in einer Antwort enthalten. Der Browser übersetzt mithilfe des
Zeitstatus die x-Achse in die lokale Zeit. Weitere Header:
- `X-OAR-History-Seq`: letzte Messsequenz im Snapshot.
- `X-OAR-Boot-ID`: aktuelle Boot-ID.
- `X-OAR-History-Next`: nächste ganze Historiensekunde, ab der ein Wert aus dem Fenster fallen kann; 0 wenn nicht relevant.

`POST /api/reboot` sichert beim regulären Neustart den SRAM-Checkpoint ohne
zusätzlichen Flash-Zugriff. Nach Neustart ist `history_restored` prüfbar.
OTA, Werksreset, Stromverlust und Watchdog-Reset sind nicht zur Wiederherstellung
vorgesehen. Gepufferte MQTT-Pakete behalten ursprüngliche Boot-ID und Zeitstempel.

Raw: frame (88 Bytes Hex oder null), memory_address, memory_block (16 Bytes),
eeprom_address, eeprom_data (4 Bytes), eeprom_known_words (0–128),
eeprom_hex (512 Bytes), eeprom_valid_map (128 Bytes; ein Gültigkeitsbyte
pro 4-Byte-Wort). Pumpe 2 deaktiviert: HTTP 404.

## WLAN-Suche

POST erzeugt eine temporäre Suche mit Antwort `{"scanning":true}`.
GET während der Suche: HTTP 202 mit scanning true; bei Abschluss HTTP 200
mit `{"scanning":false,"networks":[{"ssid":"Beispiel","rssi":-52,"open":false}]}`.
Maximal 64 Einträge in der Antwort; der Treiber erkennt die Verschlüsselung
nur näherungsweise. Der Abruf gibt danach den Speicher frei. Nicht automatisch
regelmäßig aufrufen. Bei längerem Scan HTTP 503; bei Abschluss ohne Abruf wird
die Ergebnisliste nach Ablauf ihrer Lebensdauer freigegeben.

## Firmware-Update (OTA)

Weboberfläche: BIN und UF2 (Browser wandelt UF2 in BIN um).
Direkt via API nur die BIN-Datei mit Integritätshash, nicht die Partitionstabelle
und nicht die UF2-Datei. Der Upgrade-Slot muss inaktiv, das Abbild kompatibel
und der Bootzustand bestätigt sein. Alle OTA-Endpunkte nutzen die normale
Web-Authentifizierung und die ändernden Requests zusätzlich CSRF-Schutz.

1. GET `/api/config` für einen frischen `token`.
2. POST `/api/update/start`, Formularparameter `token`, `size` (Bytezahl der BIN),
   `crc32` (unsigned IEEE CRC32 der vollständigen BIN als Dezimalzahl).
   Antwort: `{ "session": "...", "block_size": 4096, "ota": { ... } }`.
3. POST `/api/update/chunk`, Content-Type `application/octet-stream`. Body:
   exakt ein Bereich von 4096 Bytes (letzter Bereich darf kürzer sein). Der Server
   liest die Content-Length. Header `X-OAR-Token`, `X-OAR-Session`, `X-OAR-Offset`
   (dezimal, ab 0), `X-OAR-CRC32` (dezimal, CRC32 nur dieses Blocks). Antwort:
   das OTA-Statusobjekt; `received` ist der nächste erwartete Offset. Erst nach
   positiver Bestätigung den nächsten Block senden. Dieselbe zuletzt bestätigte
   Blockposition mit gleicher Länge/CRC32 ist wiederholbar; kein erneuter Schreibvorgang.
4. POST `/api/update/finish` mit `token` und `session` (Formular). Nur wenn alle
   Blöcke bestätigt wurden, wird der erste Sektor geschrieben und der Neustart
   geplant. Antwort: `{"ok":true,"reboot":true}`. Bestätigte Übertragung ist
   noch kein bestätigter Boot. Danach neue `boot_id`, `slot`, `boot_confirmed`
   und `firmware` aus `/api/state` kontrollieren.
5. Alternativ POST `/api/update/cancel` mit `token` und `session`, solange das
   Image nicht freigegeben ist. Konfigurationsänderungen, WLAN-Scan sowie
   Web-Neustart/Reset sind während eines laufenden Updates gesperrt.

`GET /api/update/status` und das `ota`-Objekt unter `/api/state`: `active`,
`phase` (idle/select/preflight/ready/receive/invalidate/write/verify/check/commit/
reboot/failed/cancelled), `error`, `target_slot`, `size`, `received`, `offset`,
`min_heap` (kleinster beobachteter freier Heap in Bytes seit Sitzungsbeginn,
kein kontinuierlicher High-Water-Mark, null vor Sitzungsbeginn), `heap_free`,
`last_chunk_ms`, `committed`, `flash_last_op`, `flash_last_rc`, `flash_last_offset`.
`received` bestätigt verarbeitete Firmwarebytes, einschließlich des ersten im RAM
gehaltenen Header-Blocks. `committed` bedeutet, dass auch dieser im Flash liegt.
Unvollständige Übertragung nach 120 s Inaktivität wird abgebrochen. Bei zu großer
oder ungültiger Content-Length kann die Verbindung direkt geschlossen werden.
Der Pfad POST /api/update ist keine Updateschnittstelle (HTTP 410). Bei Netzwerkfehler keinen POST nach einem Neustart wiederholen. Status neu abrufen;
bei Neustart ist die Sitzung ungültig. Neue Sitzung erst mit frischem Token beginnen.

`reset` enthält `watchdog`, `watchdog_sdk_timeout`, `watchdog_reason` (Rohregister),
`boot_type` (ROM-Wert) und `previous_ota` (null oder `phase`, `offset`, `size`,
`target_slot`, aus POWMAN-Scratch, best effort über Softreset). Diese Diagnose
ist nicht im Flash gespeichert und über Stromverlust nicht garantiert.

A/B-Verfahren schützt vor unbestätigtem Fehlstart, nicht vor Fehlern nach
Bestätigung. Ein Anti-Rollback-Schutz ist nicht aktiviert; ältere kompatible
Firmware kann auch über die Weboberfläche aufgespielt werden. SHA-256 im Boot-ROM und Transport-CRC32 sind keine kryptografische
Authentifizierung einer Firmwarequelle. HTTP bleibt unverschlüsselt.

## Stabilitätsdiagnose

`/api/state.reset.previous_runtime` ist null, wenn kein gültiger Checkpoint
eines SDK-Watchdog-Zeitablaufs erhalten blieb. Andernfalls: `phase` (z. B. wifi,
ble, mqtt, http_state, config, flash_pause, flash_read, flash_erase, flash_program,
flash_resume, idle), `adc_phase`, `adc_feed_refused` (ADC-Fortschritt fehlte
und die Fütterung wurde verweigert), `at_ms` (monotone Boot-Laufzeit am letzten
Checkpoint), `adc_blocks`, `adc_progress_age_ms`. Diese Werte sind eine Momentaufnahme
des letzten Checkpoints, nicht zwingend der genaue Absturzzeitpunkt.

`stability`: `stack_size` (8192 Byte Core 0), `stack_peak_estimate` (Byte oder
null, Füllmuster-Schätzung inklusive Sicherheitsmarge, nicht momentaner Stack),
`adc_phase`, `adc_restarts` (auch erwartete Wiederanläufe nach Flash-Zugriff),
`adc_timeouts` (DMA-Wartefrist oder ADC-Stoppfrist), `adc_abort_failures`
(DMA-Abbruchfrist), `adc_dma_overruns` (seit Boot erkannte ungeplante
ADC/DMA-Datenverlustereignisse; mehrere verlorene Blöcke können ein Ereignis
ergeben), `adc_flash_interruptions` (Unterbrechungen laufender Erfassung
für Flash-Anforderungen, auch bei abgebrochenem Parken), `flash_pauses`
(erfolgreich bestätigte Parks für Flash-Zugriffe einschließlich geschützter
Lesezugriffe und Bootbestätigung), `flash_pause_errors` (fehlgeschlagene
Park- oder Freigabequittungen),
`adc_progress_age_ms`, `adc_feed_refused`, `last_watchdog_feed_age_ms`.
Diese zusätzlichen Diagnosewerte werden **nicht** per MQTT übertragen.
Die Parkbestätigung wird erst nach erfolgreichem ADC/DMA-Stopp erteilt.
Bei fehlgeschlagener Core-1-Parkbestätigung meldet Flash-Code -1006 einen Fehler
und führt keinen Flash-Schreibvorgang aus. Bei fehlender Freigabequittung kann
ein bereits ausgeführter Schreibvorgang vorhanden sein; Status prüfen und
keinen POST blind wiederholen.

## HTTP-Sendediagnose

`/api/history` liefert den JSON-Array-Verlauf mit Header
`X-OAR-Data-Points` und exakter `Content-Length` ohne
Transfer-Encoding: chunked. Abgebrochene Antworten können im Browser einen
Netzwerkfehler auslösen; die Messdaten bleiben davon unberührt.
`stability.http_tx_aborts` zählt abgebrochene HTTP-Antworten seit Start.
`stability.http_tx_last_error` enthält den letzten Fehler (none, disconnected,
stalled, deadline, short_write), unabhängig von später erfolgreichen Antworten.
`stability.http_tx_max_ms` ist die größte beobachtete Antwort-Sendezeit
vom ersten Header-Schreibvorgang bis zum letzten Fortschritt bzw. vor Abbruch;
noch laufende/aktuelle Antwort wird erst beim Senden erfasst. Kein Messwert
für die TCP-Paketlaufzeit oder die Dauer der Request-Verarbeitung.
Die Checkpoint-Phasen `http_history_write` und `http_write` unterscheiden
das Senden von der übrigen Verarbeitung. Bei tatsächlichem Netzwerk-Treiber-
Deadlock bleibt der ADC-abhängige Hardwarewatchdog zuständig.

## GET /api/diag

Siehe [Diagnosefelder und Grenzen](DIAGNOSE.md). Gleiche Authentifizierung wie /api/state.

## MQTT

Standard: Topic `openalphareader/data`, QoS 0, Intervall 20 s (1–3600 s).
Bei bestehenden gespeicherten Einstellungen gilt das eingestellte Intervall.
Die MQTT-Verbindung verwendet 120 s Keepalive; nach 60 s ohne MQTT-Verkehr
wird ein PINGREQ gesendet. Ein regelmäßiger Versand von Messpaketen hält
die Verbindung bereits aktiv.
Ein Paket je Intervall, ggf. mit zwei Pumpen. QoS 1 markiert Pakete erst nach
PUBACK als gesendet; Duplikate sind möglich. Bei vollem SRAM-Puffer werden
die ältesten zusammengehörigen Zeilen überschrieben; ungesendete Verluste
werden gezählt. MQTT ist nicht TLS-verschlüsselt.

```json
{"timestamp":1760000000,"flow_l_h":107.57,"head_m":1.055,"mode":4,"pump_id":"123456"}
```

Ohne Empfang nach `timeout` sind die vier Pumpenwerte null statt 0; ohne
gültige Zeit ist timestamp null. Pumpe 2 ergänzt `p2_flow_l_h`, `p2_head_m`,
`p2_mode`, `p2_pump_id` (jeweils null ohne Empfang). Optionale, unabhängig
aktivierbare Felder:

- `mqtt_diag`: `device`, `boot_id`, `seq`; Boot-ID und Sequenz helfen der Duplikaterkennung.
- `mqtt_counters`: `valid_frames`, `crc_errors`, ggf. `p2_valid_frames`, `p2_crc_errors`, kumulativ seit Erfassung/Neustart.
- `ee_mqtt`: `eeprom` und ggf. `p2_eeprom`; null oder z. B. `{"address":20,"data":"c05ef32a"}`. Zyklisch bekannte vier Byte EEPROM; ältere Datensätze können null enthalten.

**Mittelwertbildung:** `average` ist eine Einstellung (0/1) in
`/api/config`, kein MQTT-JSON-Feld. Bei aktiviertem Mittelwert enthalten
die vorhandenen Felder `flow_l_h` und `head_m` (entsprechend für Pumpe 2)
zeitgewichtete Mittelwerte des Messintervalls; Empfangslücken über
300 ms werden nicht aufgefüllt. Gibt es keine gültige Integrationsdauer,
wird bei aktuellem Empfang der Momentanwert verwendet. Ohne Empfang zum
Abtastzeitpunkt bleiben die Pumpenwerte null. Live-API und BLE zeigen
weiterhin Momentanwerte.

Bei aktivem NTP wartet die erste Veröffentlichung höchstens 10 s ab
Erstellung des ersten Datensatzes auf gültige Zeit. Noch nie versuchte
Datensätze aus dem aktuellen Boot mit null-Zeit können nach der Synchronisation
rückdatiert werden. Ursprüngliche Zeitstempel und Boot-ID wiederhergestellter
Pakete bleiben bestehen. Die Betriebsart ist eine numerische Pumpenkennung,
keine universell garantierte Modusbezeichnung. Skalierungsprofil 0:
q/6,5534 l/h, h/3276,7 m; Profil 1: q/3,2767 l/h, h/1638,35 m.

Siehe [README](README.md), [Diagnose](DIAGNOSE.md) und
[Entwicklungsdokumentation](DEVELOPMENT.md).
