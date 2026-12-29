# OpenAlphaReader – Diagnose

[README](README.md) · [API](API.md)

Die Diagnose ist optional für Fehlersuche und Wartung. Sie läuft auf dem
Gerät ohne separate Diagnoseanwendung. Auf einem Gerät im eigenen Netz
unter normaler Last `/api/state` und `/api/diag` sichern, falls unerwartete
Neustarts auftreten, bevor ein weiterer Reset oder Stromverlust die
Momentaufnahme überschreibt. Bei gesetztem Web-Passwort `-u admin` ergänzen; curl fragt dann das Passwort interaktiv ab.

```bash
url=http://192.168.4.1
curl -sS "$url/api/state" > state.json
curl -sS "$url/api/diag" > diag.json
```

Alternativ `curl -u 'admin:PASSWORT' "$url/api/diag"` verwenden, mit
führendem Leerzeichen vor dem Befehl: Bei Bash mit
`HISTCONTROL=ignorespace` oder `ignoreboth` wird er nicht in die History
übernommen. Das Passwort kann dennoch zeitweise in der Prozessliste
sichtbar sein. Daher vorzugsweise die interaktive Abfrage verwenden.

Vor Weitergabe auf lokale IP-Adressen und Gerätekennungen prüfen. Die
Diagnose enthält keine abgefragten Passwortfelder, aber interne Zustände
und Prozessoradressen. Die Schnittstelle hat denselben optionalen
HTTP-Passwortschutz wie die Weboberfläche und darf nicht öffentlich
erreichbar sein.

ELF und MAP desselben Builds für Fehleranalysen aufbewahren. Mit
`python3 resolve.py diag.json` und dem passenden ELF im Ordner `firmware/`
können PC/LR-Adressen unter Linux auf Symbole und Quellzeilen aufgelöst werden.
ROM-Adressen oder optimierter Bibliothekscode sind nicht immer auflösbar.

## GET /api/diag

Es gilt der reguläre Passwortschutz der API. Dieser Endpunkt enthält die detaillierte Absturzdiagnose. Die ADC-Zähler stehen zusätzlich in /api/state.stability. Die Werte unter previous kommen aus einem kleinen uninitialisierten SRAM-Bereich, sofern die Firmware nach einem Watchdog-Reset ihre Kennung findet. Kein Flashprotokoll. Ein weiterer Reset ersetzt diese Momentaufnahme. Bei fehlenden Daten ist previous null. Die Daten sind Indizien, keine garantierte vollständige Aufzeichnung.

- route gibt die zuletzt beim Senden erkannte Route ohne Parameter an. call ist der letzte markierte Schritt. bytes zählt die vom TCP-Client angenommenen Bytes der Antwort einschließlich HTTP-Header. Der letzte Schritt allein beweist keine Fehlerursache.
- max_write_ms, max_loop_ms und max_connect_ms erfassen die längsten zurückgekehrten TCP-Schreibaufrufe, Schleifendurchläufe und MQTT-Verbindungsaufrufe. min_heap ist eine Stichprobe. Kein verlässlicher Wert für den größten freien Einzelblock verfügbar. wifi_losses und mqtt_losses zählen beobachtete Übergänge, mqtt_tries die Versuche. rssi_dbm ist die letzte WLAN-Stichprobe.
- adc_dma_overruns und adc_flash_interruptions siehe /api/state.stability. current enthält die aktuellen Zähler, previous den letzten auf Core 0 gespeicherten Checkpoint vor dem Watchdog-Reset. Die Werte werden bei Phasenwechseln aktualisiert; bei einem unvorhergesehenen Absturz können die letzten Ereignisse fehlen.
- sampler zeigt die Reservierung eines freien Hardwarealarms. Alle 250 ms prüft dieser auf Core 0 die Zeit seit der Watchdog-Aktualisierung. Ab 5,5 Sekunden werden sample_pc und sample_lr aktualisiert. Nur bei positivem sample_age_ms auswerten. Während gesperrter Interrupts kann die Probe ausfallen. Sie zeigt die unterbrochene Instruktion, keinen vollständigen Aufrufstapel.
- fault_valid markiert einen HardFault. fault_core, sp, cfsr, hfsr sowie gegebenenfalls pc und lr sind Rohwerte. bfar nur bei gesetztem CFSR-Bit 15 werten. Bei Stapelfehlern können PC und LR fehlen. Der Handler wartet auf den weiterhin aktiven Watchdog. Es gibt keine Garantie für ein vollständiges Protokoll nach einem schweren Fehler.
- flash.stage ist 0 ohne Protokoll, 1 vor Schreiben, 2 nach Löschprüfung, 3 bei Zugriffsausfall, 4 während der Fehlerprüfung und 5 nach Vergleich. Werte nur mit passender Stufe interpretieren. Die Diagnose betrifft das Speichern eines neuen Konfigurationssatzes. offset ist der physische Sektor, generation und actual_generation sind Soll und Ist. erase_read_rc und non_ff beschreiben den zusätzlichen Löschtest im gesperrten Bereich. programmed zählt Bytes ungleich 255 nach dem Programmieren. different und first_diff vergleichen alle 4096 Bytes, 4096 als erster Index bedeutet keine Differenz. old_match vergleicht den Datensatz mit dem vorigen Inhalt des Zielsektors. config_crc_ok, record_crc_ok und valid prüfen beide CRCs und die Gültigkeit. Bei Abweichung erfolgt eine zweite Lesung des Datensatzes mit second_rc, second_equal und second_valid. -999 bedeutet ausstehend oder übersprungen. rc ist der Diagnosecode, der ursprüngliche Speicherentscheid bleibt unverändert. Keine Byteinhalte oder Konfigurations-Hashes werden ausgegeben.


## HTTP- und SRAM-Diagnose

`current.http_routes` enthält getrennte Maximalwerte und Summenzähler für
`/`, `/api/state`, `/api/history` sowie `other`:
- requests: bearbeitete HTTP-Anfragen, inklusive Parserfehler. Das sind
  nicht nur Aufrufe von /api/diag; /api/pumps fällt in die Gruppe other.
  Ein sichtbarer Browser-Tab fragt den Status ungefähr alle drei Sekunden
  ab, ein ausgeblendeter Tab etwa alle 30 Sekunden. Verlaufsabfragen
  erfolgen bei geänderten Daten oder Zeitfenstern. Mehrere Tabs und
  externe HTTP-Clients erhöhen die Summe. MQTT ruft intern keine
  HTTP-Endpunkte auf.
- max_wait_read_ms: Zeit ab Übernahme einer TCP-Verbindung bis verfügbare
  Anfragedaten (keine Messung der davorliegenden Warteschlange).
- max_parse_ms: Dauer des vorhandenen HTTP-Parsers, ggf. inklusive Raw-OTA-Callback.
- max_prepare_ms: Zeit nach Parserabschluss bis zum ersten Antwort-Schreibaufruf.
- max_send_ms: Zeit vom ersten Schreibaufruf bis Ende des Handlers;
  nicht gleichbedeutend mit vollständig empfangenen TCP-ACKs.
- max_close_ms: Zeit für Freigabe des eigenen Client-Objekts, welches den
  normalen TCP-FIN veranlasst. Keine Messung des Netzwerks bis zum FIN-ACK.
- max_total_ms: gesamte Bearbeitung ab Parserstart bis Client-Freigabe.
- aborts: gezählte HTTP-Sendeabbrüche.

`http_cache_hits` zählt 304-Antworten, `http_page_loads` volle
Webseitenantworten. `http_read_timeouts` zählt abgelaufene Wartezeiten
auf Request-Daten; `http_waiting_peers` zählt nach einer Bearbeitung
beobachtete weitere wartende Clients. `http_close_count` zählt
bearbeitete und freigegebene Verbindungen. `min_heap` bleibt eine
Stichprobe, keine lückenlose Messung.

Direkter Test (bei Passwortschutz `-u admin` ergänzen):

    curl --compressed -sS -D headers.txt -o page.html http://192.168.4.1/
    etag=$(awk 'tolower($1)=="etag:" {sub(/\r$/,"",$2);print $2}' headers.txt)
    curl --compressed -sS -D - -o /dev/null -H "If-None-Match: $etag" http://192.168.4.1/

Erwartet: 200 mit Content-Encoding gzip und ETag, dann 304 ohne Body.
Beide Anfragen müssen dieselbe Darstellung anfordern. Bei Browser-Reload
kann ein erzwungener Reload den Cache bewusst umgehen.

SRAM-Test: Vor dem Neustart `count`, `pending`, `lost`, letzte Boot-ID
und Verlauf sichern. Neustart über System auslösen. Danach neue Boot-ID,
`history_restored=true` und `history_restored_count` in /api/diag prüfen.
Bei nicht bestätigten MQTT-Paketen ist ein erneuter Versand möglich.
Bei `history_restored=false` wurde kein gültiger Checkpoint übernommen;
dies ist bei Stromverlust, Firmwarewechsel oder Watchdog-Reset vorgesehen.
Die Wiederherstellung ist nur bei gültigem SRAM-Checkpoint vorgesehen.
