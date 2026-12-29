// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
#pragma once
static const char WEB_PAGE[] PROGMEM=R"OARHTML(<!doctype html>
<html lang="de"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>OpenAlphaReader</title>
<link rel="icon" href="data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 48 48'%3E%3Cpath fill='%2318b7a2' d='M24 2C19 11 7 22 7 31a17 17 0 0 0 34 0C41 22 29 11 24 2Z'/%3E%3Cpath d='M10 28h8v-7h9v12h9v-5h5' stroke='%230f2530' stroke-width='3' fill='none'/%3E%3C/svg%3E">
<style>
:root{color-scheme:light dark;--bg:#f3f6f8;--card:#fff;--ink:#172b35;--soft:#667985;--line:#dce4e8;--nav:#0f2530;--accent:#0b8d7f;--good:#15803d;--warn:#ad6100;--bad:#b91c1c}
@media(prefers-color-scheme:dark){:root{--bg:#111d24;--card:#1b2c36;--ink:#e7f2f4;--soft:#a0b4bf;--line:#334650;--accent:#42d7bf;--good:#6ee7a1;--warn:#f5b34c;--bad:#fca5a5}}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--ink);font:15px/1.5 system-ui,sans-serif}
header{background:var(--nav);color:#fff;padding:19px max(5vw,16px);display:flex;align-items:center;gap:12px}header svg{width:42px;height:42px;flex-shrink:0}header h1{font-size:21px;line-height:1.15;margin:0}header small{color:#a7c3ca}header .fw{margin-left:auto;color:#a7c3ca;font-size:12px}
main{max-width:1100px;margin:auto;padding:20px 16px 48px}nav{display:flex;gap:5px;border-bottom:1px solid var(--line);margin-bottom:20px;overflow:auto}nav button{background:none;color:var(--soft);border:0;border-bottom:3px solid transparent;border-radius:0;padding:10px 12px;white-space:nowrap}nav button.sel{border-color:var(--accent);color:var(--accent)}
button,input,select{font:inherit}button{background:var(--accent);color:#fff;border:0;border-radius:8px;padding:10px 15px;cursor:pointer;font-weight:650}button.secondary{color:var(--ink);background:var(--bg);border:1px solid var(--line)}button.danger{background:#a62222}button:disabled{opacity:.5;cursor:wait}input,select{width:100%;padding:10px;border:1px solid var(--line);border-radius:8px;background:var(--card);color:var(--ink)}input[type=checkbox]{width:auto;margin-right:8px}label{display:block;color:var(--soft);font-size:13px;font-weight:600}label input,label select{display:block;margin:4px 0 13px}label.check{display:flex;align-items:center;color:var(--ink);font-weight:500;gap:5px;margin:6px 0}label.check input{margin:0}
[hidden]{display:none!important}.card{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:18px;margin:0 0 15px;box-shadow:0 3px 12px #00000005}.card h2,.card h3{margin:0 0 12px}.card h2{font-size:19px}.card h3{font-size:16px}.row{display:flex;justify-content:space-between;align-items:center;gap:8px;flex-wrap:wrap}.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(280px,1fr));gap:15px}.metrics{display:grid;grid-template-columns:1fr 1fr;gap:10px}.metric{border:1px solid var(--line);padding:12px;border-radius:10px}.metric strong{display:block;color:var(--accent);font-size:28px;line-height:1.2;font-variant-numeric:tabular-nums}.sub,small{font-size:13px;color:var(--soft)}.badge{border:1px solid currentColor;border-radius:20px;padding:3px 9px;font-size:12px;font-weight:650}.ok{color:var(--good)}.off{color:var(--warn)}.bad{color:var(--bad)}.chips{display:grid;grid-template-columns:repeat(4,1fr);gap:10px;margin-bottom:15px}.chip{text-align:center;background:var(--card);border:1px solid var(--line);padding:11px 6px;border-radius:10px}.chip b{display:block;font-size:12px;color:var(--soft)}.chip span{font-weight:700;font-size:13px}.kv{display:flex;justify-content:space-between;gap:10px;padding:8px 0;border-bottom:1px solid var(--line)}.kv:last-child{border:0}.kv span:first-child{color:var(--soft)}.kv span:last-child{text-align:right;font-variant-numeric:tabular-nums}.bar{height:8px;border-radius:100px;background:var(--line);overflow:hidden;margin:12px 0}.bar div{height:100%;background:#18b7a2;transition:width .25s}.bar .pending{background:#f5b34c}.notice{font-size:13px;padding:12px;background:var(--bg);border-radius:8px;color:var(--soft);margin:12px 0}.alert{position:sticky;top:8px;z-index:5;padding:12px 15px;background:var(--card);border:1px solid var(--line);border-radius:9px;margin:8px 0}canvas{width:100%;height:240px;display:block}pre{white-space:pre-wrap;word-break:break-all;background:var(--bg);padding:12px;border-radius:8px;font-size:12px;max-height:320px;overflow:auto}.fields{display:grid;grid-template-columns:repeat(auto-fit,minmax(210px,1fr));gap:12px}.fields>*{min-width:0}.actions{display:flex;gap:10px;flex-wrap:wrap}a{color:var(--accent)}@media(max-width:500px){.chips{grid-template-columns:repeat(2,1fr)}.metric strong{font-size:24px}.card{padding:14px}header h1{font-size:18px}}
</style></head>
<body><header><svg viewBox="0 0 48 48" aria-hidden="true"><path fill="#18b7a2" d="M24 2C19 11 7 22 7 31a17 17 0 0 0 34 0C41 22 29 11 24 2Z"/><path d="M10 28h8v-7h9v12h9v-5h5" stroke="#0f2530" stroke-width="3" fill="none" stroke-linecap="round" stroke-linejoin="round"/></svg><div><h1>OpenAlphaReader</h1><small>Grundfos Alpha optisch auslesen</small></div><div class="fw" id="fw">…</div></header>
<main><nav aria-label="Navigation"><button class="sel" data-page="overview">Übersicht</button><button data-page="settings">Konfiguration</button><button data-page="diagnostics">Diagnose</button><button data-page="system">System</button></nav>
<div id="alert" class="alert" role="status" hidden></div>
<section id="overview">
<div class="chips" id="chips"></div><div class="grid" id="pumps"></div>
<div class="card"><div class="row"><h3>Volumenstrom und Förderhöhe – Verlauf</h3><select id="range" style="width:auto" aria-label="Zeitraum"><option value="60">1 min</option><option value="300">5 min</option><option value="900" selected>15 min</option><option value="1800">30 min</option><option value="3600">1 Stunde</option><option value="7200">2 Stunden</option><option value="14400">4 Stunden</option><option value="21600">6 Stunden</option><option value="43200">12 Stunden</option><option value="86400">24 Stunden</option><option value="0">Gesamter Puffer</option></select></div><canvas id="chart" aria-label="Verlauf von Volumenstrom und Förderhöhe"></canvas><div class="row sub"><span>Türkis: Pumpe 1 · Blau: Pumpe 2 · Durchgezogen: Volumenstrom · Gestrichelt: Förderhöhe</span><span id="chartinfo">Keine Daten</span></div></div>
<div class="card"><div class="row"><h3>MQTT-Ringpuffer</h3><span id="bufpct">–</span></div><div class="bar"><div id="fill" style="width:0%"></div></div><div id="buffer"></div></div>
</section>
<section id="settings" hidden><form id="config">
<div class="card"><h2>WLAN</h2><div class="fields"><label>SSID<input name="ssid" maxlength="32" autocomplete="off"></label><label>WLAN-Passwort<input name="wifi_pass" type="password" maxlength="64" placeholder="Leer: beibehalten" autocomplete="new-password"></label></div><button type="button" class="secondary" id="scanbtn">WLAN suchen</button><div id="scanresults" class="notice" hidden></div><label class="check"><input type="checkbox" name="clear_wifi"> WLAN-Passwort löschen (offenes Netz)</label><div class="fields"><label>NTP-Modus<select name="ntp_mode"><option value="1" selected>Automatisch mit Ersatzserver (Standard)</option><option value="2">Automatisch (nur DHCP)</option><option value="0">Manuell</option><option value="3">Deaktiviert</option></select></label><label id="ntpHost">NTP-Server / Ersatzserver<input name="ntp" maxlength="95" placeholder="pool.ntp.org"></label></div><button type="submit" formnovalidate>WLAN / NTP speichern</button></div>
<div class="card"><h2>MQTT</h2><div class="fields"><label>Broker / IP<input name="broker" maxlength="95" placeholder="Leer: MQTT deaktiviert"></label><label>Port<input type="number" name="port" min="1" max="65535" required></label><label>Benutzer<input name="user" maxlength="64"></label><label>Passwort<input type="password" name="mqtt_pass" maxlength="64" placeholder="Leer: beibehalten" autocomplete="new-password"></label><label>Topic<input name="topic" maxlength="128" required></label><label>Intervall (Sekunden)<input type="number" name="interval" min="1" max="3600" required></label><label>QoS<select name="qos"><option value="0">0 · ohne Broker-Bestätigung</option><option value="1">1 · mit Broker-Bestätigung</option></select></label></div><label class="check"><input type="checkbox" name="clear_mqtt"> MQTT-Passwort löschen</label><label class="check"><input type="checkbox" name="mqtt_diag"> Erweiterte MQTT-Diagnose (Gerät, Boot-ID, Sequenznummer)</label><label class="check"><input type="checkbox" name="mqtt_counters"> Anzahl gültiger Telegramme und CRC-Fehler per MQTT senden</label><label class="check"><input type="checkbox" name="ee_mqtt"> EEPROM-Daten mitsenden</label><label class="check"><input type="checkbox" name="average"> Volumenstrom und Förderhöhe über das MQTT-Intervall mitteln</label><div class="notice">Nur Zeitabschnitte mit gültigem Empfang werden gemittelt. Die Übersicht zeigt weiterhin den aktuellen Messwert.</div><button type="submit" formnovalidate>MQTT speichern</button></div>
<div class="card"><h2>Sensoren und Bluetooth</h2><label class="check"><input type="checkbox" name="second"> Zweiten OPT101 aktivieren (GP27)</label><label class="check"><input type="checkbox" name="ble"> Alpha-Reader kompatible BLE-Pakete (Pumpe 1)</label><div class="fields"><label>Kein Telegramm nach (Sekunden)<input type="number" name="timeout" min="1" max="60" required></label><label>Schwelle ADC 1 (−1 automatisch)<input type="number" name="threshold1" min="-1" max="4095" required></label><label>Schwelle ADC 2 (−1 automatisch)<input type="number" name="threshold2" min="-1" max="4095" required></label><label>Skalierung Pumpe 1<select name="scale1"><option value="0">Standard (Protokoll &lt; 5)</option><option value="1">Doppelte Skalierung (≥ 5)</option></select></label><label>Skalierung Pumpe 2<select name="scale2"><option value="0">Standard (Protokoll &lt; 5)</option><option value="1">Doppelte Skalierung (≥ 5)</option></select></label></div><button type="submit" formnovalidate>Sensoren / Bluetooth speichern</button></div>
<div class="card"><h2>Weboberfläche</h2><label>Neues Passwort (Benutzer admin)<input type="password" name="web_pass" maxlength="64" placeholder="Leer: beibehalten" autocomplete="new-password"></label><label class="check"><input name="clear_web" type="checkbox"> Web-Passwort entfernen</label><p class="notice">HTTP und MQTT sind unverschlüsselt. Das offene Einrichtungs-WLAN gewährt ohne Web-Passwort Zugriff. Nur im vertrauenswürdigen Netz betreiben.</p><button type="submit" formnovalidate>Web-Passwort speichern</button></div></form></section>
<section id="diagnostics" hidden><div class="grid" id="diag"></div><div class="card"><h2>Systemdiagnose</h2><p><a href="/api/diag" target="_blank" rel="noopener">Erweiterte Diagnose (JSON)</a></p></div><div class="card"><div class="row"><h3>Optisches Rohtelegramm</h3><select id="rawpump" style="width:auto"><option value="1">Pumpe 1</option><option value="2">Pumpe 2</option></select><button class="secondary" id="rawbtn">Abrufen</button></div><pre id="raw">Noch nicht abgerufen.</pre></div></section>
<section id="system" hidden><div class="card"><h2>Gerät</h2><div id="device"></div></div><div class="card"><h2>Firmware-Update</h2><p class="sub">Nur passende OpenAlphaReader-Firmware benutzen. Die neue Firmware wird in den inaktiven A/B-Slot geschrieben. Das Gerät startet sie probeweise; bestätigt sie ihren Start nicht, soll der RP2350 zur alten Version zurückkehren. Nur A/B-kompatible OpenAlphaReader-Dateien verwenden.</p><input type="file" id="file" accept=".bin,.uf2"><div class="actions" style="margin-top:12px"><button id="upload">Firmware hochladen</button><button id="otacancel" class="secondary" disabled>Update abbrechen</button></div><progress id="progress" max="100" value="0" style="width:100%;margin-top:12px"></progress><p id="otainfo" class="sub" role="status" aria-live="polite"></p></div><div class="card"><h2>Wartung</h2><div class="actions"><button id="restart" class="secondary">Neustart</button><button id="reset" class="danger">Werksreset</button></div><p class="sub">Ein Werksreset überschreibt beide aktuellen Konfigurationssektoren im Flash und verwirft den Messdatenpuffer. Bei einem regulären Neustart bleibt der Puffer nach Möglichkeit erhalten.</p></div></section>
</main><script>
"use strict";
const $=id=>document.getElementById(id);
const EN={"Regulärer Neustart":"Orderly restart","Systemdiagnose":"System diagnostics","Erweiterte Diagnose (JSON)":"Extended diagnostics (JSON)","Verlauf konnte nicht geladen werden: ":"Could not load history: ","Lesefehler":"Read error","Fehler":"Error","Byte":"bytes","Grundfos Alpha optisch auslesen":"Optical reading of Grundfos Alpha pumps","Navigation":"Navigation","Übersicht":"Overview","Konfiguration":"Settings","Diagnose":"Diagnostics","System":"System","Volumenstrom und Förderhöhe – Verlauf":"Flow and head – history","Zeitraum":"Time range","1 Stunde":"1 hour","2 Stunden":"2 hours","4 Stunden":"4 hours","6 Stunden":"6 hours","12 Stunden":"12 hours","24 Stunden":"24 hours","Gesamter Puffer":"Entire buffer","Verlauf von Volumenstrom und Förderhöhe":"Flow and head history","Türkis: Pumpe 1 · Blau: Pumpe 2 · Durchgezogen: Volumenstrom · Gestrichelt: Förderhöhe":"Teal: pump 1 · Blue: pump 2 · Solid: flow · Dashed: head","Keine Daten":"No data","MQTT-Ringpuffer":"MQTT ring buffer","WLAN":"Wi-Fi","WLAN-Passwort":"Wi-Fi password","Leer: beibehalten":"Blank: keep unchanged","WLAN suchen":"Scan Wi-Fi networks","WLAN-Passwort löschen (offenes Netz)":"Clear Wi-Fi password (open network)","NTP-Modus":"NTP mode","Automatisch mit Ersatzserver (Standard)":"Automatic with fallback (default)","Automatisch (nur DHCP)":"Automatic (DHCP only)","Manuell":"Manual","Deaktiviert":"Disabled","NTP-Server / Ersatzserver":"NTP server / fallback","WLAN / NTP speichern":"Save Wi-Fi / NTP","Leer: MQTT deaktiviert":"Blank: MQTT disabled","Benutzer":"Username","Passwort":"Password","Intervall (Sekunden)":"Interval (seconds)","0 · ohne Broker-Bestätigung":"0 · no broker acknowledgement","1 · mit Broker-Bestätigung":"1 · broker acknowledgement","MQTT-Passwort löschen":"Clear MQTT password","Erweiterte MQTT-Diagnose (Gerät, Boot-ID, Sequenznummer)":"Extended MQTT diagnostics (device, boot ID, sequence number)","Anzahl gültiger Telegramme und CRC-Fehler per MQTT senden":"Send valid frame and CRC error counts over MQTT","EEPROM-Daten mitsenden":"Include EEPROM data","Volumenstrom und Förderhöhe über das MQTT-Intervall mitteln":"Average flow and head over the MQTT interval","Nur Zeitabschnitte mit gültigem Empfang werden gemittelt. Die Übersicht zeigt weiterhin den aktuellen Messwert.":"Only periods with valid reception are averaged. The overview still shows the current reading.","MQTT speichern":"Save MQTT","Sensoren und Bluetooth":"Sensors and Bluetooth","Zweiten OPT101 aktivieren (GP27)":"Enable second OPT101 (GP27)","Alpha-Reader kompatible BLE-Pakete (Pumpe 1)":"Alpha Reader compatible BLE packets (pump 1)","Kein Telegramm nach (Sekunden)":"No frame timeout (seconds)","Schwelle ADC 1 (−1 automatisch)":"ADC 1 threshold (−1 automatic)","Schwelle ADC 2 (−1 automatisch)":"ADC 2 threshold (−1 automatic)","Skalierung Pumpe 1":"Pump 1 scaling","Skalierung Pumpe 2":"Pump 2 scaling","Standard (Protokoll < 5)":"Default (protocol < 5)","Doppelte Skalierung (≥ 5)":"Double scaling (≥ 5)","Sensoren / Bluetooth speichern":"Save sensors / Bluetooth","Weboberfläche":"Web interface","Neues Passwort (Benutzer admin)":"New password (username admin)","Web-Passwort entfernen":"Remove web password","HTTP und MQTT sind unverschlüsselt. Das offene Einrichtungs-WLAN gewährt ohne Web-Passwort Zugriff. Nur im vertrauenswürdigen Netz betreiben.":"HTTP and MQTT are unencrypted. The open setup network allows access without a web password. Use only on trusted networks.","Web-Passwort speichern":"Save web password","Optisches Rohtelegramm":"Raw optical frame","Pumpe 1":"Pump 1","Pumpe 2":"Pump 2","Abrufen":"Fetch","Noch nicht abgerufen.":"Not fetched yet.","Gerät":"Device","Firmware-Update":"Firmware update","Nur passende OpenAlphaReader-Firmware benutzen. Die neue Firmware wird in den inaktiven A/B-Slot geschrieben. Das Gerät startet sie probeweise; bestätigt sie ihren Start nicht, soll der RP2350 zur alten Version zurückkehren. Nur A/B-kompatible OpenAlphaReader-Dateien verwenden.":"Use matching A/B-compatible OpenAlphaReader firmware only. The new firmware is written to the inactive slot and started in trial mode. The RP2350 should revert to the old version if the new one fails to confirm its boot.","Firmware hochladen":"Upload firmware","Wartung":"Maintenance","Neustart":"Restart","Werksreset":"Factory reset","Ein Werksreset überschreibt beide aktuellen Konfigurationssektoren im Flash und verwirft den Messdatenpuffer. Bei einem regulären Neustart bleibt der Puffer nach Möglichkeit erhalten.":"A factory reset overwrites both configuration sectors in flash and discards buffered data. An orderly restart retains the buffer if possible.","Verbunden":"Connected","Einrichtung":"Setup","Getrennt":"Disconnected","Aktiv":"Active","Aus / startet":"Off / starting","Zeit gültig":"Time valid","Keine Zeit":"No time","Datenempfang aktiv":"Receiving data","Kein Datenempfang":"No data reception","Volumenstrom":"Flow","Förderhöhe":"Head","Pumpenmodus":"Pump mode","Unbekannt":"Unknown","Letzter Messwert":"Last reading","vor":"ago","Gespeicherte Datenpunkte":"Stored data points","Ausstehende MQTT-Pakete":"Pending MQTT packets","Verlorene ungesendete Datenpunkte":"Lost unsent data points","Reserviert":"Reserved","Datensatzgröße":"Record size","Maximale Dauer":"Maximum duration","Freier Heap":"Free heap","CRC-gültige Telegramme":"CRC-valid frames","CRC-Fehler":"CRC errors","CRC-Fehlerquote":"CRC error rate","ADC/DMA-Überläufe":"ADC/DMA overruns","ADC min / max (letzte Sekunde)":"ADC min / max (last second)","Ungefilterte Signalspanne":"Raw signal span","Gefilterter Signalhub (Schätzwert)":"Filtered signal amplitude (estimate)","EEPROM-Wörter bekannt":"Known EEPROM words","Pumpen-ID":"Pump ID","ADC: Spannungen berechnet aus 3,3 V Nennreferenz; Signalhub nach digitalem 11-Punkt-Mittelwert und Hüllkurvenschätzung.":"ADC: voltages calculated using the nominal 3.3 V reference; amplitude after digital 11-point moving average and envelope estimation.","Laufzeit":"Uptime","Laufzeit seit":"Running since","Zeit":"Time","Nicht synchronisiert":"Not synchronised","Nachgebildete AlphaReader-Firmwareversion (BLE)":"Emulated Alpha Reader firmware version (BLE)","NTP-Quelle":"NTP source","Letzte Zeitsynchronisation":"Last time synchronisation","Kein DHCP-NTP":"No DHCP NTP","Fallback":"Fallback","Firmware-Slot":"Firmware slot","Partitionstabelle fehlt / falsch":"Missing / incorrect partition table","Verarbeitete ADC/DMA-Blöcke":"Processed ADC/DMA blocks","Konfigurationsgeneration":"Configuration generation","Konfigurationsspeicher":"Configuration storage","Lesbar":"Readable","Boot bestätigt":"Boot confirmed","Ja":"Yes","Nein":"No","Letzter Flash-Zugriff":"Last flash access","Datenpunkte":"data points","Noch keine gültigen Messwerte":"No valid readings yet","Keine Verbindung zum Reader: ":"Cannot connect to reader: ","Gespeichert und übernommen. Kein Neustart erforderlich.":"Saved and applied. No restart required."," Bei geändertem WLAN gegebenenfalls neu verbinden.":" Reconnect if the Wi-Fi network changed.","Gerät startet neu.":"Device restarting.","Gerät neu starten?":"Restart device?","Alle Einstellungen und WLAN-Schlüssel wirklich überschreiben?":"Overwrite all settings and Wi-Fi credentials?","Firmware jetzt aktualisieren?":"Update firmware now?","Firmware angenommen, Gerät startet neu.":"Firmware accepted, device restarting.","Übertragung fehlgeschlagen":"Transfer failed","Ungültige UF2-Länge":"Invalid UF2 length","Ungültiger UF2-Block":"Invalid UF2 block","Nur zusammenhängende RP2350 ARM Secure UF2-Firmware unterstützt; bitte BIN verwenden.":"Only contiguous RP2350 ARM Secure UF2 firmware is supported; use BIN.","Inkonsistente UF2-Datei":"Inconsistent UF2 file","UF2 hat Lücken oder falsche Adressen; bitte BIN verwenden.":"UF2 has gaps or incorrect addresses; use BIN.","Suche läuft …":"Scanning …","Suche abgelaufen":"Scan timed out","Keine WLANs gefunden":"No networks found","Offen (laut Scan)":"Open (as reported)","Geschützt / unbekannt":"Protected / unknown","WLAN-Suche fehlgeschlagen: ":"Wi-Fi scan failed: ","Konstantdrehzahl Stufe 3":"Constant speed stage 3","Konstantdrehzahl Stufe 2":"Constant speed stage 2","Konstantdrehzahl Stufe 1":"Constant speed stage 1","Proportionaldruck Stufe 1":"Proportional pressure stage 1","Proportionaldruck Stufe 2":"Proportional pressure stage 2","Proportionaldruck Stufe 3":"Proportional pressure stage 3","Konstantdifferenzdruck Stufe 1":"Constant pressure stage 1","Konstantdifferenzdruck Stufe 2":"Constant pressure stage 2","Konstantdifferenzdruck Stufe 3":"Constant pressure stage 3","Update abbrechen":"Cancel update","Bereit":"Ready","Ziel-Slot wählen":"Select target slot","Ziel-Slot prüfen":"Check target slot","Block bestätigt / bereit":"Block acknowledged / ready","Block empfangen":"Receive block","Alten Ziel-Header löschen":"Erase old target header","Flash schreiben":"Write flash","Flash rücklesen":"Read back flash","Image prüfen":"Check image","Image freigeben":"Commit image","Neustart geplant":"Restart scheduled","Abgebrochen":"Cancelled","Neustartgrund":"Reset reason","Watchdog-Zeitüberschreitung":"Watchdog timeout","Watchdog / ROM-Neustart":"Watchdog / ROM restart","Kein Watchdog-Reset":"No watchdog reset","Boot-Typ (ROM)":"Boot type (ROM)","Vorherige OTA-Phase":"Previous OTA phase","OTA-Phase":"OTA phase","OTA-Daten":"OTA data","OTA: kleinster beobachteter freier Heap":"OTA: minimum observed free heap","OTA: Dauer letzter Block":"OTA: last block duration","Minimum":"Minimum","Abbruch nach dem aktuellen Block …":"Cancelling after current block …","Neustart fehlgeschlagen":"Restart failed","Alter Slot wieder gestartet; Update nicht bestätigt.":"Old slot restarted; update not confirmed.","Neuer Slot gestartet; warte auf Startbestätigung …":"New slot started; waiting for confirmation …","Neustart nicht bestätigt. IP-Adresse und Systemstatus prüfen.":"Restart not confirmed. Check IP address and system status.","Datei wird geprüft …":"Checking file …","Ungültige Firmwaregröße":"Invalid firmware size","Unerwarteter Ziel-Slot oder Blockgröße":"Unexpected target slot or block size","Blockbestätigung stimmt nicht":"Block acknowledgement mismatch","Update abgebrochen. Aktive Firmware unverändert.":"Update cancelled. Active firmware unchanged.","Image wird abschließend geprüft …":"Performing final image check …","Firmware angenommen oder Antwort unterbrochen. Start wird geprüft …":"Firmware accepted or response interrupted. Checking boot …","Start bestätigt":"Boot confirmed","Firmware gestartet und bestätigt. Seite neu laden.":"Firmware started and confirmed. Reload the page.","Update fehlgeschlagen: ":"Update failed: ","Gerät wurde neu gestartet.":"Device restarted.","Reader wurde neu gestartet. Einstellungen neu geladen; bitte erneut prüfen.":"Reader restarted. Settings reloaded; please review them again.","Token ungültig. Einstellungen neu geladen; bitte erneut prüfen.":"Invalid token. Settings reloaded; please review them again.","Letzte Phase vor Watchdog-Reset":"Last phase before watchdog reset","ADC-Phase vor Watchdog-Reset":"ADC phase before watchdog reset","ADC verhinderte Watchdog-Fütterung":"ADC prevented watchdog feeding","Laufzeit beim letzten Checkpoint":"Uptime at last checkpoint","ADC-Blockzähler vor Reset":"ADC block counter before reset","Alter ADC-Fortschritt vor Reset":"ADC progress age before reset","Core 0 Stack (Spitze, Schätzwert)":"Core 0 stack (estimated peak)","HTTP: Antwort senden":"HTTP: sending response","HTTP: Verlauf senden":"HTTP: sending history","ADC-DMA-Datenverlust-Ereignisse":"ADC DMA data-loss events","ADC-Flash-Unterbrechungen":"ADC flash interruptions","ADC-Neuinitialisierungen":"ADC restarts","ADC-DMA-Zeitüberschreitungen":"ADC DMA timeouts","DMA-Abbruchfehler":"DMA abort failures","Flash-Pausen / Fehler":"Flash pauses / errors","Start":"Startup","Messwert erfassen":"Record sample","Zeitstempel ergänzen":"Backfill timestamps","HTTP: Status":"HTTP: state","HTTP: Verlauf":"HTTP: history","HTTP: Rohdaten":"HTTP: raw data","Konfiguration speichern":"Save settings","Konfiguration übernehmen":"Apply settings","Flash: Core 1 anhalten":"Flash: park core 1","Flash lesen":"Read flash","Flash löschen":"Erase flash","Flash programmieren":"Program flash","Flash: Core 1 freigeben":"Flash: release core 1","Start bestätigen":"Confirm boot","Taster":"Button","Leerlauf":"Idle","WLAN-Suche":"Wi-Fi scan","Initialisierung":"Initialization","Warte auf DMA":"Waiting for DMA","Verarbeite DMA":"Processing DMA","Für Flash angehalten":"Parked for flash","Wiederherstellung":"Recovery"};
const english=!/^de(?:-|$)/i.test(navigator.language||"en"),locale=english?"en-GB":"de-DE";
const t=s=>english?(EN[s]??s):s;
document.documentElement.lang=english?"en":"de";
for(const e of document.querySelectorAll("body *")){if(e.tagName==="SCRIPT"||e.tagName==="STYLE")continue;for(const n of e.childNodes){if(n.nodeType!==3)continue;const v=n.nodeValue.trim();if(v&&EN[v])n.nodeValue=n.nodeValue.replace(v,t(v))}for(const a of ["placeholder","aria-label"]){if(e.hasAttribute(a))e.setAttribute(a,t(e.getAttribute(a)))}}
let config=null, view="overview", state=null, history=[], historyTotal=0, loading=false,busy=false,lastHistory=0,lastStateAt=0,historySeq=null,historyRange=null,historyNext=0;
const modes=["Konstantdrehzahl Stufe 3","Konstantdrehzahl Stufe 2","Konstantdrehzahl Stufe 1","AUTOADAPT","Proportionaldruck Stufe 1","Proportionaldruck Stufe 2","Proportionaldruck Stufe 3","Konstantdifferenzdruck Stufe 1","Konstantdifferenzdruck Stufe 2","Konstantdifferenzdruck Stufe 3"];
const mv=n=>fmt(n*3300/4095,1)+" mV";
const fmt=(n,d=0)=>n==null?"–":Number(n).toLocaleString(locale,{maximumFractionDigits:d,minimumFractionDigits:d});
function duration(sec){if(sec==null)return "–";let n=Math.max(0,Math.floor(sec)),out=[];for(const [size,label] of [[86400,"d"],[3600,"h"],[60,"min"],[1,"s"]]){const k=Math.floor(n/size);n%=size;if(k||out.length||size===1)out.push(fmt(k)+" "+label)}return out.join(" ")}
const age=p=>p.age_ms==null?"–":english?fmt(p.age_ms/1000,1)+" s ago":"vor "+fmt(p.age_ms/1000,1)+" s";
const errorPct=p=>p.crc_errors+p.valid_frames?fmt(100*p.crc_errors/(p.crc_errors+p.valid_frames),2)+" %":"–";
function note(msg){const a=$("alert");a.hidden=!msg;a.textContent=msg?t(msg):""}
async function api(url,opts={},headers=null){const ac=new AbortController(),timer=setTimeout(()=>ac.abort(),12000);try{const r=await fetch(url,{cache:"no-store",...opts,signal:ac.signal});if(headers)headers(r.headers);let j;try{j=await r.json()}catch{throw Error("HTTP "+r.status)}if(!r.ok){const e=Error(j.error||"HTTP "+r.status);e.httpStatus=r.status;throw e}return j}finally{clearTimeout(timer)}}
function row(k,v){const d=document.createElement("div");d.className="kv";for(const value of [k,v]){const s=document.createElement("span");s.textContent=t(value);d.append(s)}return d}
function rows(id,arr){$(id).replaceChildren(...arr.map(x=>row(...x)))}
function text(tag,s,cls=""){const e=document.createElement(tag);e.className=cls;e.textContent=t(s);return e}
function display(s){
 state=s;$("fw").textContent="v"+s.firmware;
 $("chips").replaceChildren(...[["WLAN",s.wifi?"Verbunden":s.ap?"Einrichtung":"Getrennt",s.wifi],["MQTT",s.mqtt?"Verbunden":"Offline",s.mqtt],["Bluetooth",s.ble?"Aktiv":"Aus / startet",s.ble],["NTP",s.ntp?"Zeit gültig":"Keine Zeit",s.ntp]].map(([k,v,ok])=>{let e=text("div","","chip");e.append(text("b",k),text("span",v,ok?"ok":"off"));return e}));
 if(view==="overview"){
 $("pumps").replaceChildren(...s.pumps.map(p=>{
 const c=text("article","","card"),head=text("div","","row");head.append(text("h2","Pumpe "+p.pump),text("span",p.receiving?"Datenempfang aktiv":"Kein Datenempfang","badge "+(p.receiving?"ok":"off")));c.append(head);
 const m=text("div","","metrics");for(const [k,v,u,d] of [["Volumenstrom",p.flow_l_h,"l/h",1],["Förderhöhe",p.head_m,"m",2]]){let a=text("div","","metric");a.append(text("span",k,"sub"),text("strong",fmt(v,d)),text("span",u,"sub"));m.append(a)}c.append(m,row("Pumpenmodus",p.mode==null?"–":t(modes[p.mode]??"Unbekannt")+" ("+p.mode+")"),row("Letzter Messwert",age(p)));return c}));
 const pct=s.capacity?100*s.count/s.capacity:0;$("fill").style.width=pct+"%";$("bufpct").textContent=fmt(pct,1)+" %";
 rows("buffer",[["Gespeicherte Datenpunkte",fmt(s.count)+" / "+fmt(s.capacity)],["Ausstehende MQTT-Pakete",fmt(s.pending)],["Verlorene ungesendete Datenpunkte",fmt(s.lost)],["Reserviert",fmt(s.buffer_bytes/1024,1)+" KiB"],["Datensatzgröße",s.record_bytes+" "+t("Byte")],["Maximale Dauer",duration(s.history_seconds)],["Freier Heap",fmt(s.heap_free/1024,1)+" KiB"]]);
 }
 if(view==="diagnostics")$("diag").replaceChildren(...s.pumps.map(p=>{let c=text("div","","card");c.append(text("h3","Pumpe "+p.pump),row("CRC-gültige Telegramme",fmt(p.valid_frames)),row("CRC-Fehler",fmt(p.crc_errors)),row("CRC-Fehlerquote",errorPct(p)),row("ADC/DMA-Überläufe",fmt(p.adc_overruns)),row("ADC min / max (letzte Sekunde)",mv(p.adc_min)+" / "+mv(p.adc_max)),row("Ungefilterte Signalspanne",mv(p.adc_raw_span)),row("Gefilterter Signalhub (Schätzwert)",mv(p.adc_span)),row("EEPROM-Wörter bekannt",p.eeprom_words+" / 128"),row("Pumpen-ID",p.pump_id??"–"));c.append(text("p","ADC: Spannungen berechnet aus 3,3 V Nennreferenz; Signalhub nach digitalem 11-Punkt-Mittelwert und Hüllkurvenschätzung.","sub"));return c}));
 if(view==="system")rows("device",[["Gerät",s.device],["Firmware",s.firmware],["IP",s.ip],["Laufzeit",duration(s.uptime_s)],["Laufzeit seit",s.timestamp==null?"–":new Date((s.timestamp-s.uptime_s)*1000).toLocaleString(locale)],["Zeit",s.timestamp==null?"Nicht synchronisiert":new Date(s.timestamp*1000).toLocaleString(locale)],["Nachgebildete AlphaReader-Firmwareversion (BLE)","17 (0x11)"],["NTP-Quelle",t(s.ntp_source)+(s.ntp_servers?.length?" · "+s.ntp_servers.join(", "):"")],["Letzte Zeitsynchronisation",s.ntp_sync_age_s==null?"–":(english?duration(s.ntp_sync_age_s)+" ago":"vor "+duration(s.ntp_sync_age_s))],["Firmware-Slot",s.layout_ok?(s.slot===0?"A":"B"):"Partitionstabelle fehlt / falsch"],["Konfigurationsgeneration",fmt(s.config_generation)],["Konfigurationsspeicher",s.config_read_ok?"Lesbar":t("Lesefehler")+" (A "+s.config_read_a_rc+", B "+s.config_read_b_rc+")"],["Boot bestätigt",s.boot_confirmed?"Ja":"Nein"],["Letzter Flash-Zugriff",s.flash_last_op+" · "+(s.flash_last_rc===0?"OK":t("Fehler")+" "+s.flash_last_rc)+" · 0x"+Number(s.flash_last_offset).toString(16)]].concat(resetDeviceRows(s)));
}
function draw(){
 const c=$("chart"),w=c.clientWidth,h=c.clientHeight;if(!w||!h)return;const d=devicePixelRatio||1;c.width=w*d;c.height=h*d;const x=c.getContext("2d");x.scale(d,d);x.clearRect(0,0,w,h);
 $("chartinfo").textContent=fmt(history.length)+" / "+fmt(historyTotal)+" "+t("Datenpunkte");
 const soft=getComputedStyle(c).getPropertyValue("--soft");x.fillStyle=soft;x.font="11px system-ui";
 if(!history.some(r=>r[2]!=null||r[3]!=null)){x.fillText(t("Noch keine gültigen Messwerte"),10,h/2);return}
 const a=history[0][0],b=Math.max(a+1,history[history.length-1][0]),left=54,right=w-50,top=23,bottom=h-27;
 const bounds=k=>{const v=history.filter(r=>r[k]!=null).map(r=>r[k]);const lo=Math.min(0,...v);return [lo,Math.max(lo+(k===2?1:0.1),...v)]};
 const [ql,qh]=bounds(2),[hl,hh]=bounds(3),xx=v=>left+(v-a)/(b-a)*(right-left),yy=(v,k)=>bottom-(v-(k===2?ql:hl))/(k===2?qh-ql:hh-hl)*(bottom-top);
 x.fillText("l/h",2,12);x.textAlign="right";x.fillText("m",w-2,12);x.textAlign="left";
 x.strokeStyle=getComputedStyle(c).getPropertyValue("--line");
 for(let i=0;i<5;i++){const y=bottom-i*(bottom-top)/4;x.beginPath();x.moveTo(left,y);x.lineTo(right,y);x.stroke();x.fillText(fmt(ql+(qh-ql)*i/4),2,y+4);x.textAlign="right";x.fillText(fmt(hl+(hh-hl)*i/4,2),w-2,y+4);x.textAlign="left"}
 for(const pump of [1,2])for(const k of [2,3]){
  let going=false;const color=pump===1?"#18b7a2":"#427eeb";x.strokeStyle=color;x.fillStyle=color;x.lineWidth=2;x.setLineDash(k===3?[5,4]:[]);x.beginPath();
  const dots=[];for(const r of history){if(r[1]!==pump)continue;if(r[k]==null){going=false;continue}const px=xx(r[0]),py=yy(r[k],k);if(!going){x.moveTo(px,py);dots.push([px,py])}else x.lineTo(px,py);going=true}x.stroke();x.setLineDash([]);for(const [px,py] of dots){x.beginPath();x.arc(px,py,2,0,Math.PI*2);x.fill()}
 }
 x.fillStyle=soft;x.textAlign="left";const stamp=v=>state?.timestamp!=null?new Date((state.timestamp-(state.history_now_s??state.uptime_s)+v)*1000).toLocaleTimeString(locale,{hour:"2-digit",minute:"2-digit"}):duration(Math.max(0,(state?.history_now_s??state?.uptime_s??b)-v));
 x.fillText(stamp(a),left,h-9);x.textAlign="right";x.fillText(stamp(b),right,h-9);
}
function ntpHostVisible(){const mode=$("config").elements.namedItem("ntp_mode").value;$("ntpHost").hidden=mode!=="0"&&mode!=="1"}
$("config").elements.namedItem("ntp_mode").onchange=ntpHostVisible;
function applyConfig(c){config=c;const f=$("config");for(const [k,v] of Object.entries(config)){const el=f.elements.namedItem(k);if(!el)continue;if(el.type==="checkbox")el.checked=!!v;else el.value=v}ntpHostVisible()}
async function loadConfig(){applyConfig(await api("/api/config"))}
// Do not submit a form prepared before a reboot. Reload it, then require
// explicit user action; no POST is automatically replayed.
async function freshConfig(){const latest=await api("/api/config");if(config&&config.boot_id!==latest.boot_id){applyConfig(latest);throw Error(t("Reader wurde neu gestartet. Einstellungen neu geladen; bitte erneut prüfen."))}config=latest;return latest}
$("scanbtn").onclick=async()=>{
 if(!config||busy)return;const btn=$("scanbtn"),box=$("scanresults"),f=$("config");btn.disabled=true;box.hidden=false;box.textContent=t("Suche läuft …");
 try{const current=await freshConfig();await api("/api/wifi/scan",{method:"POST",body:new URLSearchParams({token:current.token})});
 let result;const until=Date.now()+16000;
 do{await new Promise(r=>setTimeout(r,500));result=await api("/api/wifi/scan")}while(result.scanning&&Date.now()<until);
 if(result.scanning)throw Error(t("Suche abgelaufen"));
 const found=new Map();for(const n of result.networks??[]){if(!found.has(n.ssid)||found.get(n.ssid).rssi<n.rssi)found.set(n.ssid,n)}
 const nets=[...found.values()].sort((a,b)=>b.rssi-a.rssi);box.replaceChildren();
 if(!nets.length)box.textContent=t("Keine WLANs gefunden");
 for(const n of nets){const b=text("button",n.ssid+" · "+n.rssi+" dBm · "+t(n.open?"Offen (laut Scan)":"Geschützt / unbekannt"),"secondary");b.type="button";b.style.margin="3px";b.onclick=()=>{const ssid=f.elements.namedItem("ssid"),pw=f.elements.namedItem("wifi_pass"),clear=f.elements.namedItem("clear_wifi");if(ssid.value!==n.ssid){pw.value="";clear.checked=false}ssid.value=n.ssid;box.hidden=true;if(!n.open)pw.focus()};box.append(b)}
 }catch(e){box.textContent=t("WLAN-Suche fehlgeschlagen: ")+e.message}finally{btn.disabled=false}
};
$("config").elements.namedItem("wifi_pass").oninput=()=>{if($("config").elements.namedItem("wifi_pass").value)$("config").elements.namedItem("clear_wifi").checked=false};
// A single in-flight poll per tab. Refresh the graph only if its range,
// sample sequence or time-window membership changed. A failed transfer
// never replaces the most recent complete chart.
function needsHistory(next,range,now){
 return historyRange!==range||historySeq!==next.history_seq||
   (historyNext>0&&next.history_now_s>=historyNext)||
   (next.history_seq==null&&now-lastHistory>9000);
}
async function refresh(){
 if(loading||busy||(document.hidden&&Date.now()-lastStateAt<30000))return;
 loading=true;lastStateAt=Date.now();
 try{
  const next=await api("/api/state");
  const changed=state&&state.boot_id!==next.boot_id;
  if(changed){
   config=null;historySeq=null;historyRange=null;historyNext=0;lastHistory=0;
   if(!next.history_restored){history=[];historyTotal=0;}
   note("Gerät wurde neu gestartet.");
  }
  display(next);
  if(changed&&view==="overview")draw();
  if(view==="settings"&&!config&&!document.hidden){
   await loadConfig();if(changed)note("Reader wurde neu gestartet. Einstellungen neu geladen; bitte erneut prüfen.");
  }
  if($("alert").textContent.startsWith(t("Keine Verbindung zum Reader: ")))note("");
  const range=$("range").value;
  if(view==="overview"&&!document.hidden&&needsHistory(next,range,Date.now())){
   try{
    let total=0,sequence=next.history_seq,boot=next.boot_id,expires=0;
    const data=await api("/api/history?seconds="+range,{},h=>{
     total=Number(h.get("X-OAR-Data-Points")||0);
     if(h.has("X-OAR-History-Seq"))sequence=Number(h.get("X-OAR-History-Seq"));
     if(h.has("X-OAR-Boot-ID"))boot=Number(h.get("X-OAR-Boot-ID"));
     expires=Number(h.get("X-OAR-History-Next")||0);
    });
    if(!Array.isArray(data)||data.some(r=>!Array.isArray(r)||r.length!==5))throw Error("Invalid history");
    // Discard a response from a different boot or a superseded selector.
    if(boot===next.boot_id&&range===$("range").value){
     history=data;historyTotal=total;historySeq=sequence;historyRange=range;historyNext=expires;lastHistory=Date.now();draw();
     if($("alert").textContent.startsWith(t("Verlauf konnte nicht geladen werden: ")))note("");
    }
   }catch(e){note(t("Verlauf konnte nicht geladen werden: ")+e.message);}
  }else if(view==="overview"&&!document.hidden&&history.length){draw();}
 }catch(e){note(t("Keine Verbindung zum Reader: ")+e.message);}
 finally{loading=false;}
}
document.querySelectorAll("nav button").forEach(b=>b.onclick=async()=>{
 view=b.dataset.page;
 document.querySelectorAll("nav button").forEach(x=>x.classList.toggle("sel",x===b));
 document.querySelectorAll("main>section").forEach(s=>s.hidden=s.id!==view);
 if(state)display(state);if(view==="overview")draw();
 if(view==="settings")config=null;
 refresh();
});
$("range").onchange=()=>{historyRange=null;refresh()};
window.addEventListener("resize",draw);
document.addEventListener("visibilitychange",()=>{if(!document.hidden){lastStateAt=0;refresh()}});
$("config").onsubmit=async e=>{
 e.preventDefault();if(!config||busy)return;
 const section=e.submitter?.closest(".card");if(!section)return;
 const p=new URLSearchParams();for(const el of section.querySelectorAll("input[name],select[name]"))p.set(el.name,el.type==="checkbox"?(el.checked?"1":"0"):el.value);
 busy=true;e.submitter.disabled=true;
 try{const current=await freshConfig();p.set("token",current.token);await api("/api/config",{method:"POST",body:p});
 for(const el of section.querySelectorAll("input[type=password]"))el.value="";
 for(const el of section.querySelectorAll("input[name^=clear_]"))el.checked=false;
 note(t("Gespeichert und übernommen. Kein Neustart erforderlich.")+
 (p.has("ssid")?t(" Bei geändertem WLAN gegebenenfalls neu verbinden."):""));
 }catch(err){if(err.httpStatus===403)try{await loadConfig()}catch{}note(err.httpStatus===403?t("Token ungültig. Einstellungen neu geladen; bitte erneut prüfen."):err.message)}finally{busy=false;e.submitter.disabled=false;refresh()}
};

$("rawbtn").onclick=async()=>{try{$("raw").textContent=JSON.stringify(await api("/api/raw?pump="+$("rawpump").value),null,2)}catch(e){note(e.message)}};
async function action(path,msg){if(busy||!confirm(t(msg)))return;busy=true;try{const current=await freshConfig();await api(path,{method:"POST",body:new URLSearchParams({token:current.token})});note("Gerät startet neu.");config=null}catch(e){note(e.message)}finally{busy=false;refresh()}}
$("restart").onclick=()=>action("/api/reboot","Gerät neu starten?");
$("reset").onclick=()=>action("/api/reset","Alle Einstellungen und WLAN-Schlüssel wirklich überschreiben?");
async function uf2ToBin(f){
 const data=await f.arrayBuffer(),dv=new DataView(data);if(data.byteLength%512)throw Error(t("Ungültige UF2-Länge"));
 const chunks=[];let total=0,family=0;
 for(let off=0;off<data.byteLength;off+=512){
  if(dv.getUint32(off,true)!==0x0a324655||dv.getUint32(off+4,true)!==0x9e5d5157||dv.getUint32(off+508,true)!==0x0ab16f30)throw Error(t("Ungültiger UF2-Block"));
  const flags=dv.getUint32(off+8,true),addr=dv.getUint32(off+12,true),size=dv.getUint32(off+16,true),num=dv.getUint32(off+20,true),count=dv.getUint32(off+24,true),fam=dv.getUint32(off+28,true);
  // picotool adds one non-application absolute-address block for the
  // RP2350 boot ROM. It is not part of the BIN or the staged flash image.
  if(flags===0xa000&&fam===0xe48bff57&&addr===0x10ffff00&&size===256&&num===0&&count===2)continue;
  if(flags!==0x2000||fam!==0xe48bff59||size!==256||addr<0x10000000||addr>=0x101fd000)throw Error(t("Nur zusammenhängende RP2350 ARM Secure UF2-Firmware unterstützt; bitte BIN verwenden."));
  if(!total){total=count;family=fam}if(count!==total||fam!==family||num>=total)throw Error(t("Inkonsistente UF2-Datei"));
  chunks.push({addr,num,off});
 }
 chunks.sort((a,b)=>a.addr-b.addr);
 if(chunks.length!==total||!total||chunks.some((c,i)=>c.addr!==0x10000000+i*256||c.num!==i))throw Error(t("UF2 hat Lücken oder falsche Adressen; bitte BIN verwenden."));
 const out=new Uint8Array(chunks.length*256);chunks.forEach((c,i)=>out.set(new Uint8Array(data,c.off+32,256),i*256));return new File([out],f.name.replace(/\.uf2$/i,".bin"),{type:"application/octet-stream"});
}
// Update in bounded, independently acknowledged sectors. No multipart parser,
// no full image buffer on the Pico, no replay of a POST across a reboot.
const otaPhases={idle:"Bereit",select:"Ziel-Slot wählen",preflight:"Ziel-Slot prüfen",ready:"Block bestätigt / bereit",receive:"Block empfangen",invalidate:"Alten Ziel-Header löschen",write:"Flash schreiben",verify:"Flash rücklesen",check:"Image prüfen",commit:"Image freigeben",reboot:"Neustart geplant",failed:"Fehler",cancelled:"Abgebrochen"};
const otaPhase=p=>t(otaPhases[p]??p??"–");
const kib=n=>n==null?"–":fmt(n/1024,1)+" KiB";
function resetDeviceRows(s){
 const r=s.reset;if(!r)return [];
 return [["Neustartgrund",s.history_restored?t("Regulärer Neustart"):r.watchdog_sdk_timeout?t("Watchdog-Zeitüberschreitung"):r.watchdog?t("Watchdog / ROM-Neustart"):t("Kein Watchdog-Reset")],["Boot-Typ (ROM)",String(r.boot_type)]];
}
function otaCrc32(data){let c=0xffffffff;for(const b of data){c^=b;for(let i=0;i<8;i++)c=(c>>>1)^((c&1)?0xedb88320:0)}return (~c)>>>0}
const otaWait=ms=>new Promise(r=>setTimeout(r,ms));
async function otaApi(url,opts={},ms=15000){const ac=new AbortController(),timer=setTimeout(()=>ac.abort(),ms);
 try{const r=await fetch(url,{cache:"no-store",...opts,signal:ac.signal});let j;try{j=await r.json()}catch{const e=Error("HTTP "+r.status);if(!r.ok)e.httpStatus=r.status;throw e}if(!r.ok){const e=Error(j.error||"HTTP "+r.status);e.httpStatus=r.status;e.ota=j.ota;throw e}return j}finally{clearTimeout(timer)}}
function showOta(o){if(!o)return;$("progress").value=o.size?100*o.received/o.size:0;$("otainfo").textContent=otaPhase(o.phase)+" · "+fmt(o.received)+" / "+fmt(o.size)+" "+t("Byte")+" · "+t("Freier Heap")+": "+kib(o.heap_free)+" · "+t("Minimum")+": "+kib(o.min_heap)+(o.error?" · "+o.error:"");}
let otaCancelRequested=false;
$("otacancel").onclick=()=>{otaCancelRequested=true;$("otacancel").disabled=true;$("otainfo").textContent=t("Abbruch nach dem aktuellen Block …")};
async function otaWaitForBoot(old,target){const deadline=Date.now()+90000;
 while(Date.now()<deadline){await otaWait(1200);let st;try{st=await otaApi("/api/state",{},2500)}catch{continue}
  if(st.boot_id===old.boot_id){if(st.ota?.phase==="failed")throw Error(st.ota.error||t("Neustart fehlgeschlagen"));continue}
  if(!st.layout_ok)throw Error(t("Partitionstabelle fehlt / falsch"));
  if(st.slot!==target)throw Error(t("Alter Slot wieder gestartet; Update nicht bestätigt."));
  if(st.boot_confirmed)return st;
  $("otainfo").textContent=t("Neuer Slot gestartet; warte auf Startbestätigung …");
 }throw Error(t("Neustart nicht bestätigt. IP-Adresse und Systemstatus prüfen."));}
$("upload").onclick=async()=>{
 const f=$("file").files[0];if(!f||busy||!confirm(t("Firmware jetzt aktualisieren?")))return;
 busy=true;otaCancelRequested=false;$("upload").disabled=true;$("progress").value=0;let session=null,token=null,finishStarted=false;
 const post=(path,body)=>otaApi(path,{method:"POST",body:new URLSearchParams(body)});
 try{note("");$("otainfo").textContent=t("Datei wird geprüft …");const file=f.name.toLowerCase().endsWith(".uf2")?await uf2ToBin(f):f;
  const data=new Uint8Array(await file.arrayBuffer());if(data.length<4096||data.length>0x1fd000)throw Error(t("Ungültige Firmwaregröße"));
  const old=await otaApi("/api/state");token=(await otaApi("/api/config")).token;
  const init=await post("/api/update/start",{token,size:String(data.length),crc32:String(otaCrc32(data))});session=init.session;const target=init.ota.target_slot;
  if(init.block_size!==4096||target!==(old.slot===0?1:0))throw Error(t("Unerwarteter Ziel-Slot oder Blockgröße"));
  showOta(init.ota);$("otacancel").disabled=false;
  for(let pos=0;pos<data.length;pos+=4096){
   if(otaCancelRequested)break;
   const end=Math.min(pos+4096,data.length),block=data.subarray(pos,end),opts={method:"POST",headers:{"Content-Type":"application/octet-stream","X-OAR-Token":token,"X-OAR-Session":session,"X-OAR-Offset":String(pos),"X-OAR-CRC32":String(otaCrc32(block))},body:block};
   let result;try{result=await otaApi("/api/update/chunk",opts)}catch(e){if(e.httpStatus)throw e;
    // Lost reply: use acknowledged server position; retry at most once only
    // when the same session is still active and this sector was not accepted.
    const st=await otaApi("/api/update/status");if(!st.active||st.target_slot!==target)throw e;
    if(st.received===end)result=st;else if(st.received===pos)result=await otaApi("/api/update/chunk",opts);else throw e;
   }
   if(result.received!==end||!result.active)throw Error(t("Blockbestätigung stimmt nicht"));showOta(result);await otaWait(20);
  }
  $("otacancel").disabled=true;
  if(otaCancelRequested){await post("/api/update/cancel",{token,session});showOta(await otaApi("/api/update/status"));note("Update abgebrochen. Aktive Firmware unverändert.");return;}
  finishStarted=true;$("otainfo").textContent=t("Image wird abschließend geprüft …");
  try{await post("/api/update/finish",{token,session});}catch(e){if(e.httpStatus){finishStarted=false;throw e;}/* Reply may be lost during reboot; only poll GET now. */}
  note("Firmware angenommen oder Antwort unterbrochen. Start wird geprüft …");
  const st=await otaWaitForBoot(old,target);display(st);$("progress").value=100;$("otainfo").textContent=t("Start bestätigt")+" · v"+st.firmware+" · Slot "+(st.slot===0?"A":"B");note("Firmware gestartet und bestätigt. Seite neu laden.");config=null;
 }catch(e){if(e.ota)showOta(e.ota);if(session&&!finishStarted){try{await post("/api/update/cancel",{token,session})}catch{}}note(t("Update fehlgeschlagen: ")+e.message);}
 finally{busy=false;$("upload").disabled=false;$("otacancel").disabled=true;refresh();}
};
refresh();setInterval(refresh,3000);
</script></body></html>)OARHTML";
