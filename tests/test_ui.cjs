// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
const fs=require("fs"),assert=require("assert"),path=require("path");
const src=fs.readFileSync(path.join(__dirname,"../OpenAlphaReader/web.h"),"utf8");
const js=src.match(/<script>([\s\S]*?)<\/script>/)[1];
new Function(js);
const english=js.match(/const EN=(.*?);\n/)[1];
const functions=["const fmt=","function duration(","const age=","const errorPct="].map(k=>js.split("\n").find(x=>x.startsWith(k))).join("\n");
for(const en of [false,true]){
 const f=new Function("english","locale","t",functions+";return {age,duration,errorPct}")(en,en?"en-GB":"de-DE",s=>s);
 assert.equal(f.age({age_ms:null}),"–");
 assert.equal(f.age({age_ms:200}),en?"0.2 s ago":"vor 0,2 s");
 assert.equal(f.duration(90061),"1 d 1 h 1 min 1 s");
 assert.equal(f.errorPct({crc_errors:0,valid_frames:0}),"–");
 assert.equal(f.errorPct({crc_errors:1,valid_frames:3}),en?"25.00 %":"25,00 %");
}
const dict=JSON.parse(english);
for(const label of ["Übersicht","Förderhöhe","Datenpunkte","WLAN suchen","CRC-Fehlerquote","Alpha-Reader kompatible BLE-Pakete (Pumpe 1)"])assert(dict[label]);
assert(!src.includes('row("Letzter Empfang"'));
assert(dict["ADC-DMA-Datenverlust-Ereignisse"]&&dict["ADC-Flash-Unterbrechungen"]);
assert(src.includes('href="/api/diag"')&&!src.includes('stabilityDeviceRows'));
assert(src.includes('p.receiving')&&!src.includes('p.status'));
assert(src.includes('s.ntp_servers.join(", ")'));
assert(src.includes('name="mqtt_diag"')&&src.includes('name="mqtt_counters"'));
assert(src.includes('for(const k of [2,3])')&&src.includes('X-OAR-Data-Points'));
const range=src.match(/<select id="range".*?<\/select>/s)[0];
assert.deepEqual([...range.matchAll(/value="(\d+)"/g)].map(x=>+x[1]),[60,300,900,1800,3600,7200,14400,21600,43200,86400,0]);
const options=src.match(/<select name="ntp_mode">(.*?)<\/select>/s)[1];
assert.equal((options.match(/<option /g)||[]).length,4);assert(options.includes('value="1" selected'));
const visibility=src.match(/function ntpHostVisible\(\)\{.*?\}/)[0];
for(const [mode,hidden] of [["0",false],["1",false],["2",true],["3",true]]){
 const host={hidden:null},form={elements:{namedItem:()=>({value:mode})}};
 new Function("$",visibility+";ntpHostVisible();")(id=>id==="config"?form:host);assert.equal(host.hidden,hidden);
}
console.log("PASS: JS syntax, DE/EN age/uptime/CRC rate, NTP modes, range selector, two graph series, receiving and independent diagnostics");
const crcFn=js.match(/function otaCrc32\(data\)\{.*?\}\n/s)[0];
const crc=new Function(crcFn+';return otaCrc32')();
assert.equal(crc(Buffer.from('123456789')),0xcbf43926);
assert(src.includes('"/api/update/start"')&&src.includes('"/api/update/chunk"')&&src.includes('"/api/update/finish"')&&src.includes('"/api/update/status"')&&src.includes('"/api/update/cancel"'));
assert(src.includes('"X-OAR-Token":token')&&src.includes('"X-OAR-Session":session')&&src.includes('"X-OAR-Offset":String(pos)')&&src.includes('"X-OAR-CRC32":String(otaCrc32(block))'));
assert(src.includes('token=(await otaApi("/api/config")).token')&&!src.includes('new FormData()'));
assert(src.includes('st.boot_id===old.boot_id')&&src.includes('st.slot!==target')&&src.includes('st.boot_confirmed'));
console.log('PASS: OTA JS CRC32, fresh token, sector headers, no multipart, boot ID/slot/confirmation checks');
