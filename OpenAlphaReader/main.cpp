// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <WebServer.h>
#include <pico/cyw43_arch.h>
#include <lwip/dhcp.h>
#include <lwip/apps/sntp.h>
#include "flash_store.h"
#include "ntp_policy.h"
#include "config_store.h"
#include <BluetoothLock.h>
#include <btstack.h>
#include <pico/rand.h>
#include <hardware/watchdog.h>
#include <hardware/structs/powman.h>
#include "ota_session.h"
#include <time.h>
#include "sampling.h"
#include "ring.h"
#include "measurement.h"
#include "net_mqtt.h"
#include "web.h"
#include "web_generated.h"
#include "http_cache.h"
#include "retained_history.h"
constexpr char VERSION[]="1.0.0";
#include "diag_runtime.h"
#include "http_tx.h"
#include "http_history.h"

bool core1_separate_stack = true;

constexpr char IMAGE_MARKER[]="OpenAlphaReader-RP2350-PICO2W-ARM-AB-v2";
constexpr int BUTTON=22;
static char device[32],token[17];
static uint32_t reboot_at=0,ap_start=0,last_wifi_try=0,last_mqtt_try=0;
static bool ap=false,ap_window=false,station=false,station_previous=false;
static bool first_wifi_try=true,first_mqtt_try=true,first_ntp_try=true;
static Mqtt mqtt;
static uint64_t boot_id=0,inflight_seq=0,seq=0;
static bool inflight=false;
static uint32_t last_flush=0;
static uint32_t wifi_apply_at=0;
static bool wifi_reconfigure=false;
static IPAddress dhcp_ntp[2];static unsigned dhcp_ntp_count=0;
static bool dhcp_ntp_changed=false;
static oar::NtpPolicy ntp_policy;
static uint32_t ntp_sync_count=0,ntp_seen_count=0;
static uint64_t ntp_last_sync_ms=0;
static int64_t ntp_last_sync_epoch_ms=0;
static bool ntp_ever_synced=false;
static char ntp_source[16]="–"; static IPAddress ntp_server,ntp_server2;
alignas(4) static uint8_t ota_sector[oar::OTA_BLOCK],ota_verify[oar::OTA_BLOCK];
static oar::OtaSession ota;
static bool ota_commit_pending=false;
static char ota_id[17]={};
static uint32_t ota_last_activity=0,ota_min_heap=0,ota_last_chunk_ms=0,ota_flash_pos=0;
enum class OtaPhase:uint8_t { Idle, Select, Preflight, Ready, Receive, Invalidate, Write, Verify, Check, Commit, Reboot, Failed, Cancelled };
static OtaPhase ota_phase=OtaPhase::Idle;
static const char* ota_error="";
static const char* ota_phase_name(OtaPhase p){
    switch(p){
    case OtaPhase::Idle:return "idle";case OtaPhase::Select:return "select";
    case OtaPhase::Preflight:return "preflight";case OtaPhase::Ready:return "ready";
    case OtaPhase::Receive:return "receive";case OtaPhase::Invalidate:return "invalidate";
    case OtaPhase::Write:return "write";case OtaPhase::Verify:return "verify";
    case OtaPhase::Check:return "check";case OtaPhase::Commit:return "commit";
    case OtaPhase::Reboot:return "reboot";case OtaPhase::Failed:return "failed";
    case OtaPhase::Cancelled:return "cancelled";default:return "unknown";
    }
}
// General-purpose POWMAN scratch (not BOOT registers or SDK watchdog scratch).
// Magic + checksum distinguish a complete checkpoint. Best effort across a soft
// reset, without writing credentials, tokens or history to flash.
constexpr uint32_t OTA_DIAG_MAGIC=0x4f415233u;
static uint32_t previous_ota_meta=0,previous_ota_offset=0,previous_ota_total=0;
static bool previous_ota_valid=false,reset_watchdog=false,reset_sdk_watchdog=false;
static uint32_t previous_trace_word=0,previous_trace_ms=0,previous_trace_adc=0,previous_trace_age=0;
static bool previous_trace_valid=false;
static uint32_t reset_watchdog_raw=0;
static int last_boot_type=-1;
static bool ota_busy(){return ota.active||ota_commit_pending;}
static void ota_save_phase(OtaPhase phase,uint32_t offset=0){
    ota_phase=phase;ota_flash_pos=offset;
    uint32_t meta=uint32_t(phase)|(ota.target==APP_A?0x100u:ota.target==APP_B?0x200u:0);
    uint32_t total=ota.total;
    powman_hw->scratch[0]=0;
    powman_hw->scratch[1]=meta;powman_hw->scratch[2]=offset;powman_hw->scratch[3]=total;
    powman_hw->scratch[0]=OTA_DIAG_MAGIC^meta^offset^total;
}
static void capture_reset_info(){
    reset_watchdog_raw=watchdog_hw->reason;reset_watchdog=watchdog_caused_reboot();
    reset_sdk_watchdog=watchdog_enable_caused_reboot()&&(reset_watchdog_raw&1u);
    previous_ota_meta=powman_hw->scratch[1];previous_ota_offset=powman_hw->scratch[2];previous_ota_total=powman_hw->scratch[3];
    previous_ota_valid=(powman_hw->scratch[0]==(OTA_DIAG_MAGIC^previous_ota_meta^previous_ota_offset^previous_ota_total))
        &&(previous_ota_meta&255)<=uint32_t(OtaPhase::Cancelled)&&(previous_ota_meta&255)!=0;
    // A checkpoint is reported once, and never mistaken for a later unrelated reset.
    if(previous_ota_valid)powman_hw->scratch[0]=0;
    previous_trace_word=powman_hw->scratch[4];previous_trace_ms=powman_hw->scratch[5];
    previous_trace_adc=powman_hw->scratch[6];previous_trace_age=powman_hw->scratch[7];
    previous_trace_valid=reset_sdk_watchdog&&oar::trace_valid(previous_trace_word);
    powman_hw->scratch[4]=0;
}
static void ota_heap(){
    uint32_t n=rp2040.getFreeHeap();if(!ota_min_heap||n<ota_min_heap)ota_min_heap=n;
}
static void ota_debug(const char* detail){
    Serial.printf("OTA %s: %s pos=%lu target=0x%06lx received=%lu/%lu heap_min=%lu flash_rc=%d\n",
                  ota_phase_name(ota_phase),detail,(unsigned long)ota_flash_pos,(unsigned long)ota.target,
                  (unsigned long)ota.written,(unsigned long)ota.total,(unsigned long)ota_min_heap,flash_last_rc);
}
static void ota_fail(const char* reason){
    ota_error=reason;ota.cancel();ota_save_phase(OtaPhase::Failed,ota_flash_pos);ota_heap();ota_debug(reason);
}


using oar::Record;
static oar::Ring<Record> ring;
alignas(8) static Record history_rows[oar::HISTORY_CAPACITY] __attribute__((section(".uninitialized_data.oar_history"),used));
static oar::HistoryCheckpoint history_checkpoint __attribute__((section(".uninitialized_data.oar_history"),used));
static uint64_t history_offset_ms=0;
static bool history_restored=false;
static uint32_t history_restored_count=0;
static uint8_t ee_cursor[2]={};
static uint64_t now_ms(){return time_us_64()/1000;}
static uint64_t history_now_ms(){return history_offset_ms+now_ms();}
static bool elapsed(uint32_t now,uint32_t prev,uint32_t interval){return uint32_t(now-prev)>=interval;}
static bool active(const PumpLive&s){return s.valid && !elapsed(millis(),s.last_ms,uint32_t(cfg.timeout)*1000);}
static unsigned version_for(unsigned n){return cfg.scale5[n]?5:1;}
static int64_t unix_now(){time_t t=time(nullptr);return t>=1577836800?int64_t(t):0;}
static oar::AdcWatchdog adc_health;
static bool runtime_watchdog=false,adc_feed_refused=false;
static oar::Phase current_phase=oar::Phase::Boot;
static uint32_t last_watchdog_feed=0;
static PumpLive core0_snapshot;
extern "C" char __StackBottom, __StackTop;
constexpr uint32_t STACK_CANARY=0x5a83c419u;
static bool stack_probe_ready=false;
static void stack_probe_init(){
    // Only fill untouched stack below the current SP, with interrupts off.
    uint32_t irq=save_and_disable_interrupts();uintptr_t sp;
    __asm volatile("mov %0, sp":"=r"(sp));
    const uintptr_t bottom=reinterpret_cast<uintptr_t>(&__StackBottom);
    const uintptr_t top=reinterpret_cast<uintptr_t>(&__StackTop);
    if(top-bottom==8192&&sp>bottom+512&&sp<=top){
        for(uintptr_t p=bottom;p+256<sp;p+=4)*reinterpret_cast<volatile uint32_t*>(p)=STACK_CANARY;
        uintptr_t limit=bottom+64;__asm volatile("msr msplim, %0"::"r"(limit):"memory");
        stack_probe_ready=true;
    }
    restore_interrupts(irq);
}
static uint32_t stack_size(){return uintptr_t(&__StackTop)-uintptr_t(&__StackBottom);}
static uint32_t stack_peak(){
    if(!stack_probe_ready)return 0;
    uintptr_t p=uintptr_t(&__StackBottom),top=uintptr_t(&__StackTop);
    while(p<top&&*reinterpret_cast<volatile uint32_t*>(p)==STACK_CANARY)p+=4;
    return top-p; // estimated high-water mark including 256 B initial safety margin
}
static void trace_phase(oar::Phase phase){
    current_phase=phase;
    const uint32_t now=millis();
    // POWMAN scratch register writes, not flash. Mark incomplete checkpoints invalid.
    powman_hw->scratch[4]=0;powman_hw->scratch[5]=now;
    powman_hw->scratch[6]=adc_blocks.load(std::memory_order_relaxed);
    powman_hw->scratch[7]=runtime_watchdog?uint32_t(now-adc_health.last_progress):0;
    retained.adc_dma_overruns=adc_dma_overruns.load(std::memory_order_relaxed);
    retained.adc_flash_interruptions=adc_flash_interruptions.load(std::memory_order_relaxed);
    powman_hw->scratch[4]=oar::trace_word(phase,oar::AdcPhase(adc_phase.load(std::memory_order_relaxed)),adc_feed_refused);
}
static oar::Phase get_phase(){return current_phase;}
struct PhaseScope {oar::Phase old;explicit PhaseScope(oar::Phase p):old(current_phase){trace_phase(p);}~PhaseScope(){trace_phase(old);}};
static void feed_watchdog(){
    // A/B trial has its own watchdog. Do not feed it before explicit buy.
    if(!runtime_watchdog)return;
    uint32_t now=millis();bool healthy=adc_health.healthy(now,adc_blocks.load(std::memory_order_relaxed));
    if(adc_feed_refused==healthy){adc_feed_refused=!healthy;trace_phase(current_phase);}
    if(healthy){watchdog_update();last_feed_us=time_us_32();retained.sample_age_ms=0;last_watchdog_feed=now;}
}
static void step(oar::Phase p){trace_phase(p);feed_watchdog();}
// Keep the Arduino-Pico HTTP parser, router and response helpers.
// Only the synchronous connection lifecycle changes: the server advertises
// Connection: close, so after sending a complete response it releases its
// owned WiFiClient instead of waiting up to five seconds for the peer.
// In the pinned 6.5.0 core, setSync(false) uses TCP_WRITE_FLAG_COPY;
// the WiFiClient destructor releases the Context, whose tcp_close queues FIN
// behind unsent bytes. No stop()/flush() wait on the successful path.
class BoundedWebServer:public WebServer {
    uint32_t request_start=0,parse_end=0,first_write=0;
    static void maximum(volatile uint32_t& v,uint32_t n){if(n>v)v=n;}
    void release_client(){
        delete _currentClient;_currentClient=nullptr;
        _currentStatus=HC_NONE;_currentUpload.reset();_currentRaw.reset();
    }
    void route_id(){
        retained.route=0;
        for(unsigned i=1;i<sizeof(diag_paths)/sizeof(*diag_paths);++i)
            if(_currentUri==diag_paths[i]){retained.route=i;break;}
    }
public:
    using WebServer::WebServer;
    oar::HttpTx tx;
    void handleClient()override{
        retained.call=9;
        if(_currentStatus==HC_NONE){
            if(!getServer().hasClient()){retained.call=16;return;}
            _currentClient=new WiFiClient(getServer().accept());
            if(!_currentClient){retained.call=16;return;}
            _currentStatus=HC_WAIT_READ;_statusChange=millis();
        }
        if(!_currentClient||!_currentClient->connected()){
            release_client();retained.call=16;return;
        }
        if(!_currentClient->available()){
            const uint32_t age=millis()-_statusChange;
            if(age>HTTP_MAX_DATA_WAIT||((getServer().hasClientData()||getServer().hasMaxPendingClients())&&age>HTTP_MAX_DATA_AVAILABLE_WAIT)){
                ++retained.http_read_timeouts;release_client();
            }
            retained.call=16;return;
        }
        tx.reset();_currentUri="";first_write=0;retained.bytes=0;retained.route=0;
        request_start=millis();
        const uint32_t wait_read=request_start-_statusChange;
        _currentClient->setTimeout(HTTP_MAX_SEND_WAIT);
        const auto result=_parseRequest(_currentClient);
        parse_end=millis();
        if(!tx.started)route_id(); // parser may already have sent an error
        const unsigned route=retained.route<=3?retained.route:0;
        auto& m=retained.http[route];++m.requests;
        maximum(m.max_wait_read_ms,wait_read);
        maximum(m.max_parse_ms,parse_end-request_start);
        if(result==CLIENT_REQUEST_CAN_CONTINUE){
            _contentLength=CONTENT_LENGTH_NOT_SET;
            _handleRequest();
        }
        // CLIENT_REQUEST_IS_HANDLED has already sent a response. For
        // CLIENT_MUST_STOP release the bad request; CLIENT_IS_GIVEN retains
        // any independent reference exactly as the upstream server does.
        const uint32_t end=millis();
        if(tx.started){
            if(int32_t(first_write-parse_end)>=0)maximum(m.max_prepare_ms,first_write-parse_end);
            maximum(m.max_send_ms,end-first_write);
            if(tx.failed)++m.aborts;
        }
        if(getServer().hasClientData())++retained.http_waiting_peers;
        const uint32_t closing=millis();
        release_client();
        const uint32_t finished=millis();
        ++retained.http_close_count;
        maximum(m.max_close_ms,finished-closing);
        maximum(m.max_total_ms,finished-request_start);
        uint32_t heap=rp2040.getFreeHeap();if(!retained.min_heap||heap<retained.min_heap)retained.min_heap=heap;
        retained.call=16;
    }
protected:
    size_t _currentClientWrite(const char* b,size_t n)override{
        if(!n||tx.failed)return 0;
        if(!tx.started){first_write=millis();route_id();}
        PhaseScope scope(current_phase==oar::Phase::History?oar::Phase::HistoryWrite:oar::Phase::HttpWrite);
        return tx.write(client(),b,n,[](){return uint32_t(millis());},feed_watchdog,[](){delay(1);});
    }
    size_t _currentClientWrite_P(PGM_P b,size_t n)override{return _currentClientWrite(b,n);}
};
static BoundedWebServer web(80);

static void flash_error_response(int status,const char*context){
    char msg[196];
    snprintf(msg,sizeof(msg),"{\"error\":\"%s: %s, rc=%d, offset=0x%06lx\"}",context,flash_last_op,flash_last_rc,(unsigned long)flash_last_offset);
    web.sendHeader("Cache-Control","no-store");web.send(status,"application/json",msg);
}
static void reset_factory(bool from_web=false){
    PhaseScope scope(oar::Phase::Config);
    if(ota_busy()){if(from_web){web.send(409,"application/json","{\"error\":\"OTA in progress\"}");return;}ota.cancel();ota_commit_pending=false;reboot_at=0;ota_save_phase(OtaPhase::Cancelled,ota.written);}
    if(!store_config(Config{},true)){Serial.println("Factory reset failed");if(from_web)flash_error_response(500,"Werksreset fehlgeschlagen");return;}
    if(from_web){web.send(200,"application/json","{\"ok\":true}");delay(150);}
    // Overwrite verified, then reboot (RAM buffers cleared, credentials reloaded).
    for(int i=0;i<6;i++){digitalWrite(LED_BUILTIN,i%2==0);feed_watchdog();delay(130);}
    history_checkpoint.magic=0;
    digitalWrite(LED_BUILTIN,LOW);rp2040.reboot();
}
static String quote(const char*s){
    String r="\"";
    for(;*s;s++){
        uint8_t c=*s;if(c=='"'||c=='\\'){r+='\\';r+=char(c);}
        else if(c<32){char b[7];snprintf(b,sizeof(b),"\\u%04x",c);r+=b;}
        else r+=char(c);
    }
    r+='"';return r;
}
static String num64(uint64_t n){char b[24];snprintf(b,sizeof(b),"%llu",(unsigned long long)n);return String(b);}
static String hexbytes(const uint8_t*b,size_t n){const char*h="0123456789abcdef";String s;s.reserve(n*2);while(n--){s+=h[*b>>4];s+=h[*b&15];++b;}return s;}
static String timestamp_json(int64_t t){return t?num64(t):String("null");}
static void add_pump_fields(String&j,const Record&r,const char*prefix,bool counters,bool eeprom){
    String p=prefix;
    j+=",\""+p+"flow_l_h\":"+(r.active?String(oar::flow(r.q,r.profile),2):String("null"));
    j+=",\""+p+"head_m\":"+(r.active?String(oar::head(r.h,r.profile),4):String("null"));
    j+=",\""+p+"mode\":"+(r.active?String(r.mode):String("null"));
    j+=",\""+p+"pump_id\":"+(r.active?quote(hexbytes(r.id,3).c_str()):String("null"));
    if(counters){j+=",\""+p+"crc_errors\":"+String(r.crc)+",\""+p+"valid_frames\":"+String(r.valid);}
    if(eeprom){
        j+=",\""+p+"eeprom\":";
        if(r.active&&r.ee_known)j+="{\"address\":"+String(r.eeprom_addr)+",\"data\":"+quote(hexbytes(r.eeprom_data,4).c_str())+"}";
        else j+="null";
    }
}
static String mqtt_json(const Record&r,const Record*second){
    String j;j.reserve(550);
    j="{\"timestamp\":"+timestamp_json(r.timestamp);
    if(mqtt_diagnostics(cfg))j+=",\"device\":"+quote(device)+",\"boot_id\":"+num64(r.source_boot)+",\"seq\":"+num64(r.seq);
    add_pump_fields(j,r,"",mqtt_counters(cfg),cfg.ee_mqtt);
    if(second)add_pump_fields(j,*second,"p2_",mqtt_counters(cfg),cfg.ee_mqtt);
    j+="}";return j;
}
static Record sample(unsigned n,bool advance){
    if(advance)take_window(n,core0_snapshot);else snapshot(n,core0_snapshot);
    const auto& s=core0_snapshot;
    Record r{};
    r.mono_ms=history_now_ms();r.source_boot=boot_id;r.timestamp=unix_now();r.crc=s.crc_errors;r.valid=s.valid;
    r.pump=n;r.active=active(s);r.profile=version_for(n);r.q=s.reading.q;r.h=s.reading.h;
    memcpy(r.id,s.reading.id,3);r.mode=s.reading.mode;
    if(advance && cfg.average && r.active && s.valid_ms){
        r.q=float(s.q_integral)/s.valid_ms;r.h=float(s.h_integral)/s.valid_ms;
    }
    if(advance&&cfg.ee_mqtt&&s.eeprom_words){
        for(unsigned tries=0;tries<128;tries++){
            unsigned w=ee_cursor[n];ee_cursor[n]=(w+1)%128;
            if(s.known[w]){r.ee_known=true;r.eeprom_addr=w*4;memcpy(r.eeprom_data,s.eeprom+w*4,4);break;}
        }
    }else if(!advance){
        r.ee_known=s.valid&&oar::eeprom_address_valid(s.reading.eeprom_address);
        r.eeprom_addr=s.reading.eeprom_address;memcpy(r.eeprom_data,s.reading.eeprom_data,4);
    }
    return r;
}
static bool record_started=false,first_publish_attempted=false;
static uint32_t last_record=0;
static uint64_t first_record_due=0;
static void record_loop(){
    uint32_t now=millis();
    if(record_started&&!elapsed(now,last_record,uint32_t(cfg.interval)*1000u))return;
    const unsigned count=cfg.second?2:1;
    Record r[2]{};
    const uint64_t mono=history_now_ms();const int64_t timestamp=unix_now();const uint64_t id=++seq;
    for(unsigned n=0;n<count;++n){
        r[n]=sample(n,true);r[n].seq=id;r[n].mono_ms=mono;r[n].timestamp=timestamp;
    }
    ring.push_group(r,count);
    if(!record_started)first_record_due=now_ms();
    record_started=true;last_record=now;
}
static uint32_t backfill_sync=0;
static void backfill_timestamps(){
    cyw43_arch_lwip_begin();
    const uint32_t sync=ntp_sync_count;const uint64_t mono=ntp_last_sync_ms;const int64_t epoch=ntp_last_sync_epoch_ms;
    cyw43_arch_lwip_end();
    if(!sync||sync==backfill_sync)return;
    for(size_t i=0;i<ring.size();++i){
        auto&r=ring.at(i);
        if(r.source_boot==boot_id&&!r.sent&&!r.attempted&&!r.timestamp)r.timestamp=oar::estimate_timestamp(r.mono_ms,mono+history_offset_ms,epoch);
    }
    backfill_sync=sync;
}
static void mqtt_loop(){
    if(!station||!cfg.broker[0]){if(mqtt.online||inflight)mqtt.stop();inflight=false;return;}
    retained.call=10;mqtt.loop();
    if(mqtt.take_ack()&&inflight){ring.mark(inflight_seq);inflight=false;}
    if(!mqtt.online)inflight=false;
    uint32_t now=millis();
    if(!mqtt.online&&(first_mqtt_try||elapsed(now,last_mqtt_try,10000))){
        first_mqtt_try=false;last_mqtt_try=now;feed_watchdog();
        retained.call=11;++retained.mqtt_tries;uint32_t t_connect=millis();mqtt.connect(cfg.broker,cfg.port,device,cfg.user,cfg.mqtt_pass);
        uint32_t duration=millis()-t_connect;if(duration>retained.max_connect_ms)retained.max_connect_ms=duration;
        feed_watchdog();
    }
    if(!mqtt.ready()||!elapsed(now,last_flush,100))return;
    Record *r=ring.first_pending();if(!r)return;
    if(oar::initial_time_wait(cfg.ntp_mode!=3,first_publish_attempted,unix_now()!=0,now_ms(),first_record_due))return;
    // A sync could occur during the MQTT connect (network callbacks run asynchronously).
    backfill_timestamps();
    last_flush=now;
    uint64_t id=r->seq;
    String j=mqtt_json(*r,ring.find(id,1));
    retained.call=12;if(mqtt.publish(cfg.topic,j.c_str(),cfg.qos)){
        first_publish_attempted=true;ring.mark_attempted(id);
        if(cfg.qos){inflight=true;inflight_seq=id;}
        else ring.mark(id);
    }
}
static void open_ap(){
    if(!ap){
        WiFi.mode(WIFI_AP_STA);
        WiFi.softAPConfig(IPAddress(192,168,4,1),IPAddress(192,168,4,1),IPAddress(255,255,255,0));
        ap=WiFi.softAP(device);
        if(ap)WiFi.mode(WIFI_AP_STA);
        Serial.printf("AP %s %s\n",device,ap?WiFi.softAPIP().toString().c_str():"failed");
    }
}
static void start_ap_window(){ap_window=true;ap_start=millis();open_ap();}
static void close_ap(){
    if(ap){WiFi.softAPdisconnect(false);ap=false;}
    ap_window=false;WiFi.mode(WIFI_STA);
}
static void ntp_disconnect(){
    cyw43_arch_lwip_begin();dhcp_ntp_count=0;dhcp_ntp_changed=false;
    sntp_stop();sntp_setserver(0,nullptr);sntp_setserver(1,nullptr);
    cyw43_arch_lwip_end();
    ntp_policy.reset();ntp_server=ntp_server2=IPAddress();strcpy(ntp_source,"–");first_ntp_try=true;
}
// A scan is explicitly requested through the authenticated setup page.
static bool wifi_scan_pending=false;
static uint32_t wifi_scan_started=0;
static constexpr uint32_t SCAN_LIFETIME_MS=30000;
static bool scan_blocks_reconnect(){
    return wifi_scan_pending&&!elapsed(millis(),wifi_scan_started,15000)&&WiFi.scanComplete()==-1;
}
static void wifi_scan_cleanup(){
    if(wifi_scan_pending&&elapsed(millis(),wifi_scan_started,SCAN_LIFETIME_MS)&&WiFi.scanComplete()!=-1){
        WiFi.scanDelete();wifi_scan_pending=false;
    }
}
static void wifi_loop(){
    uint32_t now=millis();
    if(wifi_reconfigure && int32_t(now-wifi_apply_at)>=0){
        wifi_reconfigure=false;WiFi.disconnect();station=station_previous=false;
        mqtt.stop();inflight=false;first_wifi_try=true;start_ap_window();
        ntp_disconnect();
    }
    station=cfg.ssid[0]&&WiFi.status()==WL_CONNECTED&&WiFi.localIP().isSet();
    if(station&&!station_previous){Serial.printf("WLAN IP %s\n",WiFi.localIP().toString().c_str());first_ntp_try=true;first_mqtt_try=true;if(ap)close_ap();}
    if(!station&&station_previous){mqtt.stop();inflight=false;first_wifi_try=true;start_ap_window();
        ntp_disconnect();}
    station_previous=station;
    wifi_scan_cleanup();
    if(!station&&cfg.ssid[0]&&!scan_blocks_reconnect()&&(first_wifi_try||elapsed(now,last_wifi_try,60000))){
        first_wifi_try=false;last_wifi_try=now;
        if(ap)WiFi.mode(WIFI_AP_STA);else WiFi.mode(WIFI_STA);
        feed_watchdog();
        if(cfg.wifi_pass[0])WiFi.beginNoBlock(cfg.ssid,cfg.wifi_pass);else WiFi.beginNoBlock(cfg.ssid);
        if(ap)WiFi.mode(WIFI_AP_STA);
        feed_watchdog();
    }
    if(ap_window&&elapsed(now,ap_start,300000))close_ap();
    else if(ap_window&&!ap&&!station)open_ap();
}
// DHCP option 42 and accepted SNTP responses are reported by the local framework.
extern "C" void dhcp_set_ntp_servers(u8_t n,const ip4_addr_t *servers){
    IPAddress next[2];unsigned count=0;
    for(unsigned i=0;i<n&&count<2;i++){
        IPAddress ip(servers[i].addr);
        if(ip.isSet()&&ip!=IPAddress(255,255,255,255))next[count++]=ip;
    }
    if(count!=dhcp_ntp_count||next[0]!=dhcp_ntp[0]||next[1]!=dhcp_ntp[1])dhcp_ntp_changed=true;
    dhcp_ntp_count=count;dhcp_ntp[0]=next[0];dhcp_ntp[1]=next[1];
}
extern "C" void __setSystemTime(unsigned long long sec,unsigned long usec);
extern "C" void oar_sntp_set_time(unsigned long long sec,unsigned long usec){
    // Do not treat Unix epoch or invalid time as a successful response.
    if(sec<1577836800ULL||usec>=1000000)return;
    __setSystemTime(sec,usec);++ntp_sync_count;ntp_ever_synced=true;ntp_last_sync_ms=time_us_64()/1000;ntp_last_sync_epoch_ms=int64_t(sec)*1000+usec/1000;
}
static void stop_ntp_servers(){
    sntp_stop();sntp_setserver(0,nullptr);sntp_setserver(1,nullptr);
}
static void start_ntp_servers(IPAddress primary,IPAddress secondary=IPAddress()){
    cyw43_arch_lwip_begin();
    stop_ntp_servers();
    if(primary.isSet()){
        sntp_setserver(0,primary);
        if(secondary.isSet())sntp_setserver(1,secondary);
        sntp_setoperatingmode(SNTP_OPMODE_POLL);sntp_init();
    }
    cyw43_arch_lwip_end();
}
static void ntp_loop(){
    using namespace oar;
    if(!station)return;
    const NtpMode mode=NtpMode(cfg.ntp_mode);
    const uint32_t now=millis();
    IPAddress offered[2];unsigned count;bool changed,response;
    cyw43_arch_lwip_begin();
    count=dhcp_ntp_count;offered[0]=dhcp_ntp[0];offered[1]=dhcp_ntp[1];
    changed=dhcp_ntp_changed;dhcp_ntp_changed=false;
    response=ntp_seen_count!=ntp_sync_count;ntp_seen_count=ntp_sync_count;
    cyw43_arch_lwip_end();
    const bool restart=first_ntp_try||(changed&&ntp_uses_dhcp(mode));first_ntp_try=false;
    const NtpChoice action=ntp_policy.step(mode,count!=0,restart,now,response);
    if(action==NtpChoice::None)return;
    // Stop old requests before DNS resolution; no fallback is installed during DHCP use.
    start_ntp_servers(IPAddress());
    ntp_server=ntp_server2=IPAddress();
    switch(action){
    case NtpChoice::Disabled:strcpy(ntp_source,"Deaktiviert");return;
    case NtpChoice::WaitingDhcp:strcpy(ntp_source,"Kein DHCP-NTP");return;
    case NtpChoice::Dhcp:
        ntp_server=offered[0];if(count>1)ntp_server2=offered[1];strcpy(ntp_source,"DHCP");
        start_ntp_servers(offered[0],count>1?offered[1]:IPAddress());return;
    case NtpChoice::Manual:
    case NtpChoice::Fallback:{
        strcpy(ntp_source,action==NtpChoice::Manual?"Manuell":"Fallback");
        IPAddress resolved;
        if(WiFi.hostByName(cfg.ntp,resolved,1500)&&resolved.isSet()&&resolved!=IPAddress(255,255,255,255)){
            ntp_server=resolved;start_ntp_servers(resolved);
        }
        return;
    }
    default:return;
    }
}
static btstack_packet_callback_registration_t bt_handler;
static volatile bool bt_ready=false;
static bool adv_on=false;
static uint8_t adv[31],ble_seq=0,ble_word=0;
static uint32_t last_adv=0;
static void bt_event(uint8_t kind,uint16_t channel,uint8_t*packet,uint16_t size){
    (void)channel;(void)size;
    if(kind==HCI_EVENT_PACKET&&hci_event_packet_get_type(packet)==BTSTACK_EVENT_STATE)bt_ready=btstack_event_state_get_state(packet)==HCI_STATE_WORKING;
}
static void ble_init(){
    BluetoothLock guard;bt_handler.callback=bt_event;hci_add_event_handler(&bt_handler);hci_power_control(HCI_POWER_ON);
}
static void ble_loop(){
    if(!bt_ready)return;
    if(!cfg.ble){if(adv_on){BluetoothLock guard;gap_advertisements_enable(0);adv_on=false;}return;}
    if(!elapsed(millis(),last_adv,1000))return;
    last_adv=millis();snapshot(0,core0_snapshot);const auto& p=core0_snapshot;auto r=p.reading;uint8_t data[4]={};uint16_t addr=0;
    if(p.eeprom_words){
        for(unsigned tries=0;tries<128;tries++){
            unsigned w=ble_word;ble_word=(ble_word+1)%128;
            if(p.known[w]){addr=w*4;memcpy(data,p.eeprom+addr,4);break;}
        }
    }
    BluetoothLock guard;
    if(!adv_on){bd_addr_t null_addr={};gap_advertisements_set_params(160,160,3,0,null_addr,7,0);}
    size_t len=oar::advertisement(adv,active(p),++ble_seq,version_for(0),r,addr,data);
    gap_advertisements_set_data(len,adv);
    if(!adv_on){gap_advertisements_enable(1);adv_on=true;}
}
static bool auth(){
    if(!cfg.web_pass[0]||web.authenticate("admin",cfg.web_pass))return true;
    web.sendHeader("Cache-Control","no-store");web.requestAuthentication();return false;
}
static bool csrf(){return web.hasArg("token")&&web.arg("token")==token;}
static void response(int code,const char*body){web.sendHeader("Cache-Control","no-store");web.send(code,"application/json",body);}
static bool authorize_change(){
    if(!auth())return false;
    if(!csrf()){response(403,"{\"error\":\"Invalid token\"}");return false;}return true;
}
static void scan_start(){
    PhaseScope scope(oar::Phase::Scan);
    if(!authorize_change())return;
    if(ota_busy()){response(409,"{\"error\":\"OTA in progress\"}");return;}
    if(wifi_scan_pending&&WiFi.scanComplete()==-1){response(202,"{\"scanning\":true}");return;}
    WiFi.scanDelete();
    // Library keeps results only until the browser collects them.
    const int n=WiFi.scanNetworks(true);
    wifi_scan_started=millis();wifi_scan_pending=true;
    response(n==-1?202:200,"{\"scanning\":true}");
}
static void scan_results(){
    if(!auth())return;
    if(!wifi_scan_pending){response(200,"{\"scanning\":false,\"networks\":[]}");return;}
    int n=WiFi.scanComplete();
    if(n==-1){
        if(elapsed(millis(),wifi_scan_started,15000))response(503,"{\"error\":\"Scan timed out\"}");
        else response(202,"{\"scanning\":true}");
        return;
    }
    String j="{\"scanning\":false,\"networks\":[";bool comma=false;
    // Scan results are bounded in the response; 32-byte SSIDs may not
    // have a terminating NUL. The driver reports a best-effort auth type.
    for(int i=0;i<n&&i<64;++i){
        const char*name=WiFi.SSID(i);if(!name||!name[0])continue;
        char ssid[33]={};memcpy(ssid,name,strnlen(name,32));
        if(comma)j+=",";comma=true;
        j+="{\"ssid\":"+quote(ssid)+",\"rssi\":"+String(WiFi.RSSI(i))+",\"open\":"+String(WiFi.encryptionType(i)==ENC_TYPE_NONE?"true":"false")+"}";
    }
    j+="]}";WiFi.scanDelete();wifi_scan_pending=false;
    response(200,j.c_str());
}
static String setting_json(){
    String j="{\"token\":"+quote(token)+",\"boot_id\":"+num64(boot_id)+",\"ssid\":"+quote(cfg.ssid)+",\"broker\":"+quote(cfg.broker)+",\"user\":"+quote(cfg.user);
    j+=",\"topic\":"+quote(cfg.topic)+",\"ntp\":"+quote(cfg.ntp)+",\"port\":"+String(cfg.port)+",\"interval\":"+String(cfg.interval)+",\"timeout\":"+String(cfg.timeout);
    j+=",\"second\":"+String(cfg.second)+",\"ble\":"+String(cfg.ble)+",\"ee_mqtt\":"+String(cfg.ee_mqtt)+",\"qos\":"+String(cfg.qos)+",\"scale1\":"+String(cfg.scale5[0])+",\"scale2\":"+String(cfg.scale5[1]);
    j+=",\"threshold1\":"+String(cfg.threshold[0])+",\"threshold2\":"+String(cfg.threshold[1])+",\"average\":"+String(cfg.average)+",\"ntp_mode\":"+String(cfg.ntp_mode);
    j+=",\"mqtt_diag\":"+String(mqtt_diagnostics(cfg)?1:0)+",\"mqtt_counters\":"+String(mqtt_counters(cfg)?1:0);
    j+=",\"wifi_password_set\":"+String(cfg.wifi_pass[0]?1:0)+",\"mqtt_password_set\":"+String(cfg.mqtt_pass[0]?1:0)+",\"web_password_set\":"+String(cfg.web_pass[0]?1:0)+"}";
    return j;
}
template<size_t N>static bool read_field(const char*name,char(&dest)[N],bool secret=false){
    if(!web.hasArg(name))return true;
    String s=web.arg(name);
    if(secret&&!s.length())return true;
    if(s.length()>=N || strlen(s.c_str())!=s.length())return false;
    memset(dest,0,N);memcpy(dest,s.c_str(),s.length());return true;
}
static bool read_int(const char*name,long min,long max,long &v){
    if(!web.hasArg(name))return false;
    String s=web.arg(name);char*end=nullptr;long n=strtol(s.c_str(),&end,10);
    if(!s.length()||*end||n<min||n>max)return false;v=n;return true;
}
static void update_config(){
    if(!authorize_change())return;
    if(ota_busy()){response(409,"{\"error\":\"OTA in progress\"}");return;}
    PhaseScope scope(oar::Phase::Config);
    static Config c; c=cfg;long v;
    bool ok=read_field("ssid",c.ssid)&&read_field("wifi_pass",c.wifi_pass,true)&&
        read_field("broker",c.broker)&&read_field("user",c.user)&&read_field("mqtt_pass",c.mqtt_pass,true)&&
        read_field("topic",c.topic)&&read_field("web_pass",c.web_pass,true)&&read_field("ntp",c.ntp);
    if(web.arg("clear_wifi")=="1"||(web.hasArg("ssid")&&strcmp(c.ssid,cfg.ssid)&&!web.arg("wifi_pass").length()))memset(c.wifi_pass,0,sizeof(c.wifi_pass));
    if(web.arg("clear_mqtt")=="1")memset(c.mqtt_pass,0,sizeof(c.mqtt_pass));
    if(web.arg("clear_web")=="1")memset(c.web_pass,0,sizeof(c.web_pass));
    #define READ_NUM(name,field,min,max) do{if(web.hasArg(name)){if(read_int(name,min,max,v))c.field=v;else ok=false;}}while(0)
    READ_NUM("port",port,1,65535);READ_NUM("interval",interval,1,3600);READ_NUM("timeout",timeout,1,60);
    READ_NUM("second",second,0,1);READ_NUM("ble",ble,0,1);READ_NUM("ee_mqtt",ee_mqtt,0,1);READ_NUM("qos",qos,0,1);
    READ_NUM("scale1",scale5[0],0,1);READ_NUM("scale2",scale5[1],0,1);
    READ_NUM("threshold1",threshold[0],-1,4095);READ_NUM("threshold2",threshold[1],-1,4095);READ_NUM("average",average,0,1);READ_NUM("ntp_mode",ntp_mode,0,3);
    bool diag=mqtt_diagnostics(c),counters=mqtt_counters(c);
    if(web.hasArg("mqtt_diag")){if(read_int("mqtt_diag",0,1,v))diag=v;else ok=false;}
    if(web.hasArg("mqtt_counters")){if(read_int("mqtt_counters",0,1,v))counters=v;else ok=false;}
    if(web.hasArg("mqtt_diag")||web.hasArg("mqtt_counters"))set_mqtt_options(c,diag,counters);
    #undef READ_NUM
    if(!c.topic[0]||strchr(c.topic,'#')||strchr(c.topic,'+')||(oar::ntp_needs_host(oar::NtpMode(c.ntp_mode))&&!c.ntp[0]))ok=false;
    if(!ok){response(400,"{\"error\":\"Invalid settings\"}");return;}
    static Config old;old=cfg;
    if(!store_config(c)){flash_error_response(500,"Speichern fehlgeschlagen");return;}
    trace_phase(oar::Phase::ConfigApply);
    if(strcmp(old.ssid,cfg.ssid)||strcmp(old.wifi_pass,cfg.wifi_pass)){wifi_reconfigure=true;wifi_apply_at=millis()+1000;}
    if(strcmp(old.broker,cfg.broker)||strcmp(old.user,cfg.user)||strcmp(old.mqtt_pass,cfg.mqtt_pass)||old.port!=cfg.port||old.qos!=cfg.qos||strcmp(old.topic,cfg.topic)){
        mqtt.stop();inflight=false;first_mqtt_try=true;
    }
    if(strcmp(old.ntp,cfg.ntp)||old.ntp_mode!=cfg.ntp_mode)first_ntp_try=true;
    if(old.second!=cfg.second){requested_two.store(cfg.second);take_window(0,core0_snapshot);take_window(1,core0_snapshot);}
    for(unsigned n=0;n<2;n++){
        threshold_adc[n].store(cfg.threshold[n]);
        if(old.interval!=cfg.interval||old.average!=cfg.average||old.scale5[n]!=cfg.scale5[n]){take_window(n,core0_snapshot);last_record=millis();}
    }
    response(200,"{\"ok\":true,\"reboot\":false}");

}
static String ota_status_json(){
    String j="{\"active\":"+String(ota_busy()?"true":"false")+",\"phase\":"+quote(ota_phase_name(ota_phase))+",\"error\":"+quote(ota_error);
    j+=",\"target_slot\":"+(ota.target==APP_A?String("0"):ota.target==APP_B?String("1"):String("null"));
    j+=",\"size\":"+String(ota.total)+",\"received\":"+String(ota.written)+",\"offset\":"+String(ota_flash_pos);
    j+=",\"min_heap\":"+(ota_min_heap?String(ota_min_heap):String("null"))+",\"heap_free\":"+String(rp2040.getFreeHeap());
    j+=",\"last_chunk_ms\":"+String(ota_last_chunk_ms)+",\"committed\":"+String(ota.committed?"true":"false");
    j+=",\"flash_last_op\":"+quote(flash_last_op)+",\"flash_last_rc\":"+String(flash_last_rc)+",\"flash_last_offset\":"+String(flash_last_offset);
    j+="}";return j;
}
static String reset_json(){
    String j="{\"watchdog\":"+String(reset_watchdog?"true":"false")+",\"watchdog_sdk_timeout\":"+String(reset_sdk_watchdog?"true":"false");
    j+=",\"watchdog_reason\":"+String(reset_watchdog_raw)+",\"boot_type\":"+String(last_boot_type);
    j+=",\"previous_ota\":";
    if(previous_ota_valid){
        j+="{\"phase\":"+quote(ota_phase_name(OtaPhase(previous_ota_meta&255)))+",\"offset\":"+String(previous_ota_offset)+",\"size\":"+String(previous_ota_total);
        j+=",\"target_slot\":"+((previous_ota_meta&0x300)==0x100?String("0"):(previous_ota_meta&0x300)==0x200?String("1"):String("null"))+"}";
    }else j+="null";
    j+=",\"previous_runtime\":";
    if(previous_trace_valid){
        j+="{\"phase\":"+quote(oar::phase_name(oar::Phase(previous_trace_word&255u)));
        j+=",\"adc_phase\":"+quote(oar::adc_phase_name(oar::AdcPhase((previous_trace_word>>8)&0x7fu)));
        j+=",\"adc_feed_refused\":"+String((previous_trace_word&0x8000u)?"true":"false");
        j+=",\"at_ms\":"+String(previous_trace_ms)+",\"adc_blocks\":"+String(previous_trace_adc)+",\"adc_progress_age_ms\":"+String(previous_trace_age)+"}";
    }else j+="null";
    j+="}";return j;
}
static String stability_json(){
    String j="{\"stack_size\":"+String(stack_size())+",\"stack_peak_estimate\":"+(stack_probe_ready?String(stack_peak()):String("null"));
    j+=",\"adc_phase\":"+quote(oar::adc_phase_name(oar::AdcPhase(adc_phase.load())));
    j+=",\"adc_restarts\":"+String(adc_restarts.load())+",\"adc_timeouts\":"+String(adc_timeouts.load())+",\"adc_abort_failures\":"+String(adc_abort_failures.load());
    j+=",\"adc_dma_overruns\":"+String(adc_dma_overruns.load())+",\"adc_flash_interruptions\":"+String(adc_flash_interruptions.load());
    j+=",\"flash_pauses\":"+String(flash_pauses)+",\"flash_pause_errors\":"+String(flash_pause_errors);
    j+=",\"adc_progress_age_ms\":"+String(uint32_t(millis()-adc_health.last_progress));
    j+=",\"adc_feed_refused\":"+String(adc_feed_refused?"true":"false")+",\"last_watchdog_feed_age_ms\":"+String(uint32_t(millis()-last_watchdog_feed));
    j+=",\"http_tx_aborts\":"+String(web.tx.aborts)+",\"http_tx_last_error\":"+quote(oar::http_tx_error_name(web.tx.last_error))+",\"http_tx_max_ms\":"+String(web.tx.max_ms)+"}";
    return j;
}
static void append_live_pumps(String& j,bool diagnostics){
    j+=",\"pumps\":[";
    for(unsigned n=0;n<(cfg.second?2u:1u);n++){
        if(n)j+=',';
        Record r=sample(n,false);const auto& p=core0_snapshot;
        j+="{\"pump\":"+String(n+1)+",\"receiving\":"+String(r.active?"true":"false");
        add_pump_fields(j,r,"",diagnostics,false);
        if(diagnostics){
            j+=",\"adc_overruns\":"+String(p.overruns)+",\"age_ms\":"+(p.valid?String(millis()-p.last_ms):String("null"))+",\"adc_min\":"+String(p.adc_min)+",\"adc_max\":"+String(p.adc_max);
            j+=",\"adc_span\":"+String(p.adc_span)+",\"adc_raw_span\":"+String(p.adc_max>=p.adc_min?p.adc_max-p.adc_min:0)+",\"eeprom_words\":"+String(p.eeprom_words);
        }
        j+="}";
    }
    j+="]";
}
static void pumps_json(){
    PhaseScope scope(oar::Phase::State);
    if(!auth())return;
    String j;j.reserve(384);
    j="{\"timestamp\":"+timestamp_json(unix_now());
    append_live_pumps(j,false);
    j+="}";web.sendHeader("Cache-Control","no-store");web.send(200,"application/json",j);
}
static void state_json(){
    PhaseScope scope(oar::Phase::State);
    if(!auth())return;
    String j="{\"device\":"+quote(device)+",\"firmware\":"+quote(VERSION)+",\"wifi\":"+String(station?"true":"false")+",\"ap\":"+String(ap?"true":"false");
    j+=",\"ip\":"+quote((station?WiFi.localIP():WiFi.softAPIP()).toString().c_str())+",\"mqtt\":"+String(mqtt.online?"true":"false");
    j+=",\"ble\":"+String(adv_on?"true":"false")+",\"ntp\":"+String(unix_now()?"true":"false")+",\"timestamp\":"+timestamp_json(unix_now());
    j+=",\"ntp_source\":"+quote(ntp_source)+",\"ntp_server\":"+(ntp_server.isSet()?quote(ntp_server.toString().c_str()):String("null"))+",\"slot\":"+String(boot_slot)+",\"layout_ok\":"+String(flash_layout_ok?"true":"false")+",\"config_generation\":"+String(config_generation)+",\"config_loaded\":"+String(config_loaded?"true":"false");
    j+=",\"ntp_servers\":[";
    if(ntp_server.isSet())j+=quote(ntp_server.toString().c_str());
    if(ntp_server2.isSet())j+=","+quote(ntp_server2.toString().c_str());
    j+="]";
    j+=",\"ntp_mode\":"+String(cfg.ntp_mode)+",\"ntp_current_source_synced\":"+String(ntp_policy.synced?"true":"false");
    cyw43_arch_lwip_begin();const bool ever_sync=ntp_ever_synced;const uint64_t last_sync=ntp_last_sync_ms;cyw43_arch_lwip_end();
    j+=",\"ntp_sync_age_s\":"+(ever_sync?num64((now_ms()-last_sync)/1000):String("null"));
    j+=",\"boot_confirmed\":"+String(confirmed_boot?"true":"false")+",\"config_read_ok\":"+String(config_read_ok?"true":"false")+",\"config_read_a_rc\":"+String(config_read_a_rc)+",\"config_read_b_rc\":"+String(config_read_b_rc);
    j+=",\"flash_last_op\":"+quote(flash_last_op)+",\"flash_last_rc\":"+String(flash_last_rc)+",\"flash_last_offset\":"+String(flash_last_offset);
    j+=",\"boot_id\":"+num64(boot_id)+",\"reset\":"+reset_json()+",\"ota\":"+ota_status_json()+",\"stability\":"+stability_json();
    j+=",\"history_seq\":"+num64(seq)+",\"history_now_s\":"+num64(history_now_ms()/1000)+",\"history_restored\":"+(history_restored?String("true"):String("false"));
    j+=",\"uptime_s\":"+num64(now_ms()/1000)+",\"capacity\":"+String(ring.capacity())+",\"count\":"+String(ring.size())+",\"pending\":"+String(ring.pending_groups());
    j+=",\"lost\":"+num64(ring.lost)+",\"record_bytes\":"+String(sizeof(Record))+",\"buffer_bytes\":"+String(ring.capacity()*sizeof(Record));
    j+=",\"adc_blocks\":"+String(adc_blocks.load())+",\"heap_free\":"+String(rp2040.getFreeHeap())+",\"history_seconds\":"+num64(ring.capacity()*uint64_t(cfg.interval)/(cfg.second?2:1));
    append_live_pumps(j,true);
    j+="}";web.sendHeader("Cache-Control","no-store");web.send(200,"application/json",j);
}
static void history_json(){
    PhaseScope scope(oar::Phase::History);
    if(!auth())return;
    unsigned seconds=web.hasArg("seconds")?web.arg("seconds").toInt():900;
    const auto range=oar::history_range(ring,history_now_ms(),seconds,cfg.second);
    size_t total=0;
    if(!oar::history_emit(ring,range,[&](const char*,size_t n){total+=n;return true;},feed_watchdog)){
        response(503,"{\"error\":\"History formatting failed\"}");return;
    }
    web.sendHeader("X-OAR-Data-Points",String(range.count));
    web.sendHeader("X-OAR-History-Seq",num64(seq));
    web.sendHeader("X-OAR-Boot-ID",num64(boot_id));
    const unsigned span=seconds>86400?86400:seconds;
    const uint64_t next_change=span&&range.count?(ring.at(range.start).mono_ms/1000+span+1):0;
    web.sendHeader("X-OAR-History-Next",num64(next_change));
    web.sendHeader("Cache-Control","no-store");
    web.setContentLength(total);web.send(200,"application/json","");
    if(web.tx.failed)return;
    char chunk[1024];size_t used=0;
    auto flush=[&](){
        if(used){web.sendContent(chunk,used);used=0;}
        return !web.tx.failed;
    };
    bool ok=oar::history_emit(ring,range,[&](const char*data,size_t n){
        if(used+n>sizeof(chunk)&&!flush())return false;
        memcpy(chunk+used,data,n);used+=n;return true;
    },feed_watchdog);
    if(!ok){
        // Content-Length is already on the wire. Abort instead of delivering
        // a malformed success response or continuing to send after failure.
        if(!web.tx.failed)web.tx.abort(web.client(),oar::HttpTxError::ShortWrite,[](){return uint32_t(millis());},feed_watchdog);
        return;
    }
    flush();
}
static void raw_json(){
    PhaseScope scope(oar::Phase::Raw);
    if(!auth())return;
    unsigned n=web.arg("pump")=="2"?1:0;
    if(n&&!cfg.second){response(404,"{\"error\":\"Pump 2 disabled\"}");return;}
    snapshot(n,core0_snapshot);const auto& p=core0_snapshot;
    String j="{\"frame\":"+(p.valid?quote(hexbytes(p.raw,88).c_str()):String("null"))+",\"memory_address\":"+String(p.reading.address)+",\"memory_block\":"+quote(hexbytes(p.reading.block,16).c_str())+",\"eeprom_address\":"+String(p.reading.eeprom_address)+",\"eeprom_data\":"+quote(hexbytes(p.reading.eeprom_data,4).c_str())+",\"eeprom_known_words\":"+String(p.eeprom_words)+",\"eeprom_hex\":"+quote(hexbytes(p.eeprom,512).c_str())+",\"eeprom_valid_map\":"+quote(hexbytes(p.known,128).c_str())+"}";
    web.send(200,"application/json",j);
}
static bool parse_u32(const String&str,uint32_t&out){
    if(!str.length()||str.length()>10)return false;
    uint32_t n=0;for(unsigned i=0;i<str.length();++i){char c=str[i];if(c<'0'||c>'9')return false;
        uint32_t d=c-'0';if(n>(UINT32_MAX-d)/10)return false;n=n*10+d;}
    out=n;return true;
}
static void ota_reply_error(int status,const char* msg){
    String j="{\"error\":"+quote(msg)+",\"ota\":"+ota_status_json()+"}";
    response(status,j.c_str());
}
static bool ota_session_form(){
    if(!authorize_change())return false;
    if(!ota_id[0]||web.arg("session")!=ota_id){ota_reply_error(409,"Invalid OTA session");return false;}
    return true;
}
static bool ota_write(uint32_t pos,const uint8_t*data,bool invalidate){
    const uint32_t physical=ota.target+pos;
    // Independently check verified layout, active slot and sector bounds.
    if((ota.target!=APP_A&&ota.target!=APP_B)||ota.target!=(boot_slot==0?APP_B:APP_A)||
       pos>=APP_SIZE||pos%oar::OTA_BLOCK||!writable_offset(physical))
        return flash_result("OTA bounds",physical,FLASH_LAYOUT_REJECTED);
    ota_save_phase(invalidate?OtaPhase::Invalidate:(pos==0?OtaPhase::Commit:OtaPhase::Write),pos);
    feed_watchdog();
    if(!physical_write_sector(physical,data))return false;
    ota_save_phase(OtaPhase::Verify,pos);
    if(!physical_read(physical,ota_verify,oar::OTA_BLOCK))return false;
    if(memcmp(data,ota_verify,oar::OTA_BLOCK))return flash_result("update verify",physical,FLASH_VERIFY_FAILED);
    ota_heap();feed_watchdog();return true;
}
static void ota_start(){
    PhaseScope scope(oar::Phase::Ota);
    if(!authorize_change())return;
    if(ota_busy()||reboot_at||wifi_reconfigure||scan_blocks_reconnect()){ota_reply_error(409,"Device busy");return;}
    uint32_t bytes,check;
    if(!parse_u32(web.arg("size"),bytes)||bytes<oar::OTA_BLOCK||bytes>APP_SIZE||
       !parse_u32(web.arg("crc32"),check)){ota_reply_error(400,"Invalid image size or CRC32");return;}
    ota.cancel();ota.committed=false;ota.target=0;ota.total=bytes;ota.written=0;ota_error="";ota_id[0]=0;
    ota_min_heap=rp2040.getFreeHeap();ota_last_chunk_ms=0;
    if(!confirmed_boot||!flash_layout_ok){
        flash_result("update boot/layout",0,!flash_layout_ok?FLASH_LAYOUT_REJECTED:FLASH_BOOT_UNCONFIRMED);
        ota_fail("Boot not confirmed or invalid partition layout");ota_reply_error(409,ota_error);return;
    }
    ota_save_phase(OtaPhase::Select);ota_debug("ROM target selection");feed_watchdog();
    uint32_t target=inactive_slot();
    if(!target){ota_fail("Inactive target selection failed");ota_reply_error(500,ota_error);return;}
    ota.target=target;ota_save_phase(OtaPhase::Preflight);feed_watchdog();
    if(!physical_read(target,ota_verify,oar::OTA_BLOCK)){
        ota_fail("Target read failed");ota_reply_error(500,ota_error);return;
    }
    ota.begin(target,bytes,check);
    snprintf(ota_id,sizeof(ota_id),"%08lx%08lx",(unsigned long)get_rand_32(),(unsigned long)get_rand_32());
    ota_last_activity=millis();ota_save_phase(OtaPhase::Ready);ota_heap();ota_debug("initialized (no flash writes yet)");
    String j="{\"session\":"+quote(ota_id)+",\"block_size\":"+String(oar::OTA_BLOCK)+",\"ota\":"+ota_status_json()+"}";
    response(200,j.c_str());
}
struct OtaRequest {
    bool end=false;
    int status=400;
    const char* error="Invalid raw request";
    uint32_t offset=0,crc=0,length=0,used=0,started=0;
};
static OtaRequest ota_request;
static void ota_raw(HTTPRaw&raw){
    feed_watchdog();
    if(raw.status==RAW_START){
        ota_request=OtaRequest{};auto&r=ota_request;r.started=millis();
        // Arduino-Pico raw reader asks for full 1436-byte buffers even for the
        // final partial buffer. Bound the last read and restore normal timeout
        // after the body. Raw requests do not parse URL query arguments.
        web.client().setTimeout(250);
        int n=web.clientContentLength();
        if(n<1||n>int(oar::OTA_BLOCK)){
            r.status=413;r.error="Block must contain 1 to 4096 bytes";
            // Avoid draining an unbounded or negative Content-Length.
            // The parser may still try to drain this length; close promptly.
            web.client().stop();return;
        }
        if(cfg.web_pass[0]&&!web.authenticate("admin",cfg.web_pass)){r.status=401;r.error="Authentication required";return;}
        if(!web.header("Content-Type").equalsIgnoreCase("application/octet-stream")){r.status=415;r.error="Expected application/octet-stream";return;}
        if(web.header("X-OAR-Token")!=token){r.status=403;r.error="Invalid token (chunk start)";return;}
        if(!ota.active||!ota_id[0]||web.header("X-OAR-Session")!=ota_id){r.status=409;r.error="Invalid OTA session";return;}
        if(!parse_u32(web.header("X-OAR-Offset"),r.offset)||!parse_u32(web.header("X-OAR-CRC32"),r.crc)){
            r.status=400;r.error="Invalid block offset or CRC32";return;
        }
        r.length=n;r.status=200;r.error="";ota_last_activity=millis();
        memset(ota_sector,0xff,sizeof(ota_sector));ota_save_phase(OtaPhase::Receive,r.offset);ota_heap();
    }else if(raw.status==RAW_WRITE){
        auto&r=ota_request;if(r.status!=200)return;
        if(raw.currentSize>r.length-r.used){r.status=400;r.error="Block too long";return;}
        memcpy(ota_sector+r.used,raw.buf,raw.currentSize);r.used+=raw.currentSize;ota_heap();
        // A trickle of bytes is not allowed to starve the rest of the firmware.
        if(elapsed(millis(),r.started,5000)){r.status=408;r.error="Block timeout";web.client().stop();}
    }else if(raw.status==RAW_END){
        ota_request.end=true;web.client().setTimeout(5000);
    }else if(raw.status==RAW_ABORTED){
        ota_request.end=false;ota_request.status=408;ota_request.error="Block interrupted";web.client().setTimeout(5000);
        if(ota.active){ota_error="Block interrupted";ota_save_phase(OtaPhase::Ready,ota.written);ota_debug(ota_error);}
    }
}
static const char* ota_result_error(oar::OtaResult r){
    using R=oar::OtaResult;
    switch(r){case R::Inactive:return "No active OTA session";case R::Offset:return "Unexpected block offset";
    case R::Length:return "Unexpected block length";case R::Crc:return "CRC32 mismatch";
    case R::Header:return "Invalid A/B firmware header";case R::Marker:return "OpenAlphaReader image marker missing";
    case R::Flash:return "Flash write or readback failed";case R::Incomplete:return "Firmware incomplete";
    default:return "Unknown OTA error";}
}
static void ota_chunk_done(){
    PhaseScope scope(oar::Phase::Ota);
    auto&r=ota_request;
    if(!web.header("Content-Type").equalsIgnoreCase("application/octet-stream")){
        if(auth())ota_reply_error(415,"Expected application/octet-stream");return;
    }
    if(r.status==401){web.requestAuthentication();r.end=false;return;}
    if(!r.end){ota_reply_error(400,"Incomplete raw request");return;}
    r.end=false;
    // Authorization is tied to this request at RAW_START, not to mutable
    // arguments copied/reallocated by multipart parsing at the end.
    if(r.status!=200){ota_reply_error(r.status,r.error);return;}
    if(r.used!=r.length){ota_reply_error(400,"Block size mismatch");return;}
    auto result=ota.push(r.offset,ota_sector,r.length,r.crc,IMAGE_MARKER,ota_write);
    ota_last_chunk_ms=millis()-r.started;ota_last_activity=millis();ota_heap();
    using R=oar::OtaResult;
    if(result!=R::Ok&&result!=R::Duplicate){
        const char*msg=ota_result_error(result);
        if(!ota.active||result==R::Header){ota_fail(msg);}
        else{ota_error=msg;ota_save_phase(OtaPhase::Ready,ota.written);ota_debug(msg);}
        ota_reply_error(result==R::Flash?500:result==R::Offset?409:400,msg);return;
    }
    ota_error="";ota_save_phase(OtaPhase::Ready,ota.written);
    if(result==R::Duplicate||ota.written%65536==0||ota.written==ota.total)ota_debug("block verified");
    String j=ota_status_json();response(200,j.c_str());
}
// Only raw upload is supported at this route. The standard FunctionRequestHandler
// dispatches both raw AND multipart to one callback, hence an explicit handler.
class OtaChunkHandler:public RequestHandler {
public:
    bool canHandle(HTTPServer&,HTTPMethod method,String uri) override{return method==HTTP_POST&&uri=="/api/update/chunk";}
    bool canRaw(HTTPServer&,String uri) override{return uri=="/api/update/chunk";}
    void raw(HTTPServer&,String,HTTPRaw&raw) override{ota_raw(raw);}
    bool handle(HTTPServer&,HTTPMethod method,String uri) override{
        if(method!=HTTP_POST||uri!="/api/update/chunk")return false;
        ota_chunk_done();return true;
    }
};
static void ota_finish(){
    PhaseScope scope(oar::Phase::Ota);
    if(!ota_session_form())return;
    if(ota_commit_pending){response(200,"{\"ok\":true,\"reboot\":true}");return;}
    if(!ota.active){ota_reply_error(409,"No active OTA session");return;}
    ota_save_phase(OtaPhase::Check,ota.written);ota_debug("checking entire image CRC, marker and header");feed_watchdog();
    auto result=ota.finish(ota_write);
    if(result!=oar::OtaResult::Ok){
        const char*msg=ota_result_error(result);
        if(!ota.active)ota_fail(msg);else{ota_error=msg;ota_save_phase(OtaPhase::Ready,ota.written);}
        ota_reply_error(result==oar::OtaResult::Flash?500:400,msg);return;
    }
    ota_error="";ota_commit_pending=true;ota_save_phase(OtaPhase::Reboot,ota.written);ota_debug("image committed");
    response(200,"{\"ok\":true,\"reboot\":true}");reboot_at=millis()+1500;
}
static void ota_cancel(){
    if(!ota_session_form())return;
    if(ota_commit_pending||ota.committed){ota_reply_error(409,"Image already committed");return;}
    // Preserve failure diagnostics if the client cancels an already failed session.
    if(ota.active){ota.cancel();ota_error="";ota_save_phase(OtaPhase::Cancelled,ota.written);ota_debug("cancelled");}
    response(200,"{\"ok\":true}");
}
static void ota_loop(){
    if(ota.active&&elapsed(millis(),ota_last_activity,120000)){
        ota.cancel();ota_error="OTA session expired";ota_save_phase(OtaPhase::Cancelled,ota.written);ota_debug(ota_error);
    }
}
static void root_page(){
    if(!auth())return;
    const auto encoding=oar::web_encoding(web.header("Accept-Encoding").c_str());
    web.sendHeader("Vary","Accept-Encoding");
    if(encoding==oar::WebEncoding::NotAcceptable){response(406,"{\"error\":\"No acceptable content encoding\"}");return;}
    const bool gzip=encoding==oar::WebEncoding::Gzip;
    const char* tag=gzip?WEB_GZIP_ETAG:WEB_ETAG;
    const char* data=gzip?reinterpret_cast<const char*>(WEB_GZIP):WEB_PAGE;
    const size_t length=gzip?sizeof WEB_GZIP:sizeof WEB_PAGE-1;
    web.sendHeader("Cache-Control","private, no-cache");
    web.sendHeader("ETag",tag);
    if(gzip)web.sendHeader("Content-Encoding","gzip");
    if(oar::etag_matches(web.header("If-None-Match").c_str(),tag)){
        ++retained.http_cache_hits;
        web.setContentLength(length);
        web.send(304,"text/html; charset=utf-8","");
        return;
    }
    ++retained.http_page_loads;
    web.send(200,"text/html; charset=utf-8",data,length);
}
static void setup_web(){
    web.collectHeaders("Content-Type","X-OAR-Token","X-OAR-Session","X-OAR-Offset","X-OAR-CRC32","Accept-Encoding","If-None-Match");
    web.on("/",HTTP_GET,root_page);
    web.on("/api/diag",HTTP_GET,[]{if(auth()){
        String json=diag_json();json.remove(json.length()-1);
        json+=",\"reset\":"+reset_json()+",\"ota\":"+ota_status_json()+",\"stability\":"+stability_json();
        json+=",\"adc_blocks\":"+String(adc_blocks.load())+",\"history_restored\":"+(history_restored?String("true"):String("false"));
        json+=",\"history_restored_count\":"+String(history_restored_count)+",\"history_now_s\":"+num64(history_now_ms()/1000)+"}";
        response(200,json.c_str());
    }});
    web.on("/api/state",HTTP_GET,state_json);
    web.on("/api/pumps",HTTP_GET,pumps_json);
    web.on("/api/config",HTTP_GET,[]{if(auth()){web.sendHeader("Cache-Control","no-store");web.send(200,"application/json",setting_json());}});
    web.on("/api/config",HTTP_POST,update_config);
    web.on("/api/wifi/scan",HTTP_POST,scan_start);
    web.on("/api/wifi/scan",HTTP_GET,scan_results);
    web.on("/api/history",HTTP_GET,history_json);
    web.on("/api/raw",HTTP_GET,raw_json);
    web.on("/api/reset",HTTP_POST,[]{if(authorize_change())reset_factory(true);});
    web.on("/api/reboot",HTTP_POST,[]{if(authorize_change()){if(ota_busy()){response(409,"{\"error\":\"OTA in progress\"}");return;}response(200,"{\"ok\":true}");reboot_at=millis()+800;}});
    web.on("/api/update",HTTP_POST,[]{if(auth())response(410,"{\"error\":\"Use the block OTA API /api/update/start\"}");});
    web.on("/api/update/start",HTTP_POST,ota_start);
    web.addHandler(new OtaChunkHandler());
    web.on("/api/update/status",HTTP_GET,[]{if(auth()){String j=ota_status_json();response(200,j.c_str());}});
    web.on("/api/update/finish",HTTP_POST,ota_finish);
    web.on("/api/update/cancel",HTTP_POST,ota_cancel);
    web.onNotFound([]{response(404,"{\"error\":\"Not found\"}");});
    web.begin();
}
static void button_loop(){
    static uint32_t down=0;static bool held=false,done=false;
    bool pressed=digitalRead(BUTTON)==LOW;
    if(pressed&&!held){held=true;done=false;down=millis();}
    if(pressed&&held&&!done&&elapsed(millis(),down,15000)){done=true;reset_factory();}
    if(!pressed&&held){held=false;if(!done&&elapsed(millis(),down,50))start_ap_window();}
}
void setup(){
    capture_reset_info();diag_init(reset_sdk_watchdog);stack_probe_init();
    flash_phase_hook=trace_phase;flash_phase_get=get_phase;trace_phase(oar::Phase::Boot);
    Serial.begin(115200);pinMode(BUTTON,INPUT_PULLUP);pinMode(LED_BUILTIN,OUTPUT);
    check_layout();last_boot_type=rom_get_last_boot_type();load_config();
    boot_id=get_rand_64()&0x1fffffffffffffull;
    ring.attach(history_rows,oar::HISTORY_CAPACITY);
    history_restored=oar::restore_history(history_checkpoint,ring,history_rows,
        reset_watchdog&&!reset_sdk_watchdog&&!trial_boot&&last_boot_type==0&&flash_layout_ok,
        OAR_BUILD_ID,uint32_t(boot_slot),seq,history_offset_ms,[](){});
    history_restored_count=ring.size();
    snprintf(token,sizeof(token),"%08lx%08lx",(unsigned long)get_rand_32(),(unsigned long)get_rand_32());
    Serial.printf("\nOpenAlphaReader firmware %s (%s)\n",VERSION,IMAGE_MARKER);
    Serial.printf("Reset: watchdog=%d sdk_timeout=%d raw=0x%lx boot_type=%d previous_ota=%s pos=%lu\n",reset_watchdog,reset_sdk_watchdog,(unsigned long)reset_watchdog_raw,last_boot_type,previous_ota_valid?ota_phase_name(OtaPhase(previous_ota_meta&255)):"unknown",(unsigned long)previous_ota_offset);
    if(previous_trace_valid)Serial.printf("Previous watchdog checkpoint: phase=%s adc=%s refused=%d at_ms=%lu blocks=%lu adc_age=%lu\n",oar::phase_name(oar::Phase(previous_trace_word&255u)),oar::adc_phase_name(oar::AdcPhase((previous_trace_word>>8)&0x7fu)),bool(previous_trace_word&0x8000u),(unsigned long)previous_trace_ms,(unsigned long)previous_trace_adc,(unsigned long)previous_trace_age);
    Serial.printf("Core0 stack=%lu bytes, probe=%d\n",(unsigned long)stack_size(),stack_probe_ready);
    Serial.printf("Boot: slot=%d, trial=%d, layout=%d, config_loaded=%d, config_generation=%lu\n",
                  boot_slot,trial_boot,flash_layout_ok,config_loaded,(unsigned long)config_generation);
    Serial.printf("Config read: A rc=%d B rc=%d\n",config_read_a_rc,config_read_b_rc);
    Serial.printf("Boot details: mapping=0x%08lx, table_rc=%d, info_words=%d, info_flags=0x%08lx\n",
                  (unsigned long)boot_mapping,boot_table_rc,boot_info_words,(unsigned long)boot_info_flags);
    mutex_init(&live_lock);requested_two.store(cfg.second);threshold_adc[0].store(cfg.threshold[0]);threshold_adc[1].store(cfg.threshold[1]);
    sampler_ready.store(true,std::memory_order_release);
    WiFi.setTimeout(2500);WiFi.mode(WIFI_STA);
    // Station MAC (not AP MAC or flash UID); available before joining a network.
    uint8_t mac[6]={};WiFi.macAddress(mac);
    snprintf(device,sizeof(device),"OpenAlphaReader-%02X%02X%02X",mac[3],mac[4],mac[5]);
    WiFi.setHostname(device);
    Serial.printf("Device: %s\n",device);
    ble_init();
    if(cfg.ssid[0]){if(cfg.wifi_pass[0])WiFi.beginNoBlock(cfg.ssid,cfg.wifi_pass);else WiFi.beginNoBlock(cfg.ssid);last_wifi_try=millis();first_wifi_try=false;}
    if(!cfg.ssid[0]||WiFi.status()!=WL_CONNECTED)start_ap_window();
    setup_web();
    // Fixed NOLOAD history leaves the remaining heap for network and BLE.
    delay(200);
    Serial.printf("Ring: %u records, %u bytes, free heap %u\n",unsigned(ring.capacity()),unsigned(ring.capacity()*sizeof(Record)),unsigned(rp2040.getFreeHeap()));
    // ROM trial watchdog must not be fed or replaced before explicit buy.
    uint32_t wait=millis();
    while((adc_blocks.load()<3||(!ap&&WiFi.status()!=WL_CONNECTED))&&millis()-wait<3500)delay(1);
    if(flash_layout_ok&&(!trial_boot||(config_read_ok&&adc_blocks.load()>=3&&((ap&&WiFi.softAPIP().isSet())||WiFi.status()==WL_CONNECTED)))&&confirm_trial()){
        Serial.printf("Boot confirmed: slot=%d, trial=%d, buy_result=%d\n",boot_slot,trial_boot,boot_buy_rc);
        watchdog_enable(8000,true);
    }else if(!trial_boot){watchdog_enable(8000,true);}
    else {
        // Trial must not be bought or kept alive if the startup checks fail.
        // Repeated serial reports can be captured after USB CDC enumerates.
        while(true){
            Serial.printf("Trial NOT confirmed: slot=%d layout=%d mapping=0x%08lx table_rc=%d info_words=%d info_flags=0x%08lx ADC_blocks=%lu AP=%d WLAN=%d buy_rc=%d config_A_rc=%d config_B_rc=%d\n",
                boot_slot,flash_layout_ok,(unsigned long)boot_mapping,boot_table_rc,boot_info_words,(unsigned long)boot_info_flags,
                (unsigned long)adc_blocks.load(),ap,int(WiFi.status()),boot_buy_rc,config_read_a_rc,config_read_b_rc);
            delay(500);
        }
    }
    adc_health.start(millis(),adc_blocks.load());runtime_watchdog=true;config_watchdog_feed=feed_watchdog;feed_watchdog();diag_timer();
}
void loop(){
    // Feed at bounded work boundaries, but never mask a stalled ADC core.
    static uint32_t last_loop=0,metrics=0;
    static bool was_wifi=false,was_mqtt=false;
    uint32_t t_diag=millis();
    if(last_loop&&t_diag-last_loop>retained.max_loop_ms)retained.max_loop_ms=t_diag-last_loop;
    last_loop=t_diag;
    if(t_diag-metrics>=3000){
        metrics=t_diag;retained.call=13;diag_rssi=station?WiFi.RSSI():0;
        uint32_t free_now=rp2040.getFreeHeap();
        if(!retained.min_heap||free_now<retained.min_heap)retained.min_heap=free_now;
    }
    retained.call=14;step(oar::Phase::Wifi);wifi_loop();retained.call=0;step(oar::Phase::Ble);ble_loop();
    step(oar::Phase::Ntp);ntp_loop();step(oar::Phase::Record);record_loop();
    step(oar::Phase::Backfill);backfill_timestamps();step(oar::Phase::Mqtt);mqtt_loop();retained.call=17;
    if(was_wifi&&!station)++retained.wifi_losses;
    if(was_mqtt&&!mqtt.online)++retained.mqtt_losses;
    was_wifi=station;was_mqtt=mqtt.online;
    step(oar::Phase::Ota);ota_loop();step(oar::Phase::Http);web.handleClient();
    step(oar::Phase::Button);button_loop();
    if(reboot_at&&int32_t(millis()-reboot_at)>=0){
        trace_phase(oar::Phase::Reboot);
        if(ota_commit_pending){
            history_checkpoint.magic=0;
            ota_save_phase(OtaPhase::Reboot,ota.written);ota_debug("ROM flash-update reboot");
            // NO_RETURN_ON_SUCCESS; do not silently substitute an ordinary
            // reboot if ROM rejects the requested A/B flash-update boot.
            int rc=rom_reboot(0x104u,10,XIP_BASE+ota.target,0);
            reboot_at=0;ota_commit_pending=false;flash_result("OTA reboot",ota.target,rc);
            ota_fail("ROM flash-update reboot failed");
        }else{
            oar::seal_history(history_checkpoint,ring,history_rows,seq,history_now_ms(),OAR_BUILD_ID,uint32_t(boot_slot),feed_watchdog);
            rp2040.reboot();
        }
    }
    trace_phase(oar::Phase::Idle);retained.call=15;delay(1);
}
