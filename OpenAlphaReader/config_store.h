// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
#pragma once
#include "flash_store.h"
#include "ntp_policy.h"
#include "protocol.h"
#include <hardware/watchdog.h>

constexpr uint32_t MAGIC=0x4f415231,CONFIG_VERSION=2;
struct __attribute__((packed)) Config {
    uint32_t magic=MAGIC,version=CONFIG_VERSION;
    char ssid[33]={},wifi_pass[65]={},broker[96]={},user[65]={},mqtt_pass[65]={};
    char topic[129]="openalphareader/data",web_pass[65]={},ntp[96]="pool.ntp.org";
    uint16_t port=1883,interval=20,timeout=3;
    int16_t threshold[2]={-1,-1};
    int32_t reserved=-1;
    uint8_t second=0,ble=1,ee_mqtt=0,qos=0,scale5[2]={0,0};
    uint8_t average=0,ntp_mode=1;
    uint16_t checksum=0;
};
// Encode MQTT flags in a fixed-size configuration field; -1 means both off.
static bool mqtt_diagnostics(const Config&c){return c.reserved!=-1&&(uint32_t(c.reserved)&1u);}
static bool mqtt_counters(const Config&c){return c.reserved!=-1&&(uint32_t(c.reserved)&2u);}
static void set_mqtt_options(Config&c,bool diag,bool counters){c.reserved=(diag?1:0)|(counters?2:0);}
static Config cfg;
static void (*config_watchdog_feed)()=watchdog_update;
static uint16_t cfg_crc(const Config &c){return oar::crc16((const uint8_t*)&c,offsetof(Config,checksum));}
static bool sane(const Config &c){
    return c.magic==MAGIC&&c.version==CONFIG_VERSION&&c.checksum==cfg_crc(c)&&
        c.ssid[32]==0&&c.wifi_pass[64]==0&&c.broker[95]==0&&c.user[64]==0&&c.mqtt_pass[64]==0&&
        c.topic[128]==0&&c.web_pass[64]==0&&c.ntp[95]==0&&c.port&&c.interval>=1&&c.interval<=3600&&
        c.timeout>=1&&c.timeout<=60&&c.qos<=1&&c.second<=1&&c.ble<=1&&c.ee_mqtt<=1&&
        c.scale5[0]<=1&&c.scale5[1]<=1&&c.threshold[0]>=-1&&c.threshold[0]<=4095&&
        c.threshold[1]>=-1&&c.threshold[1]<=4095&&c.average<=1&&c.ntp_mode<=3&&(!oar::ntp_needs_host(oar::NtpMode(c.ntp_mode))||c.ntp[0]);
}
struct __attribute__((packed)) ConfigRecord {
    uint32_t generation=0;
    Config config{};
    uint16_t checksum=0;
};
static int config_slot=-1;
static uint32_t config_generation=0;
static bool config_loaded=false;
static bool config_read_ok=false;
static int config_read_a_rc=-999,config_read_b_rc=-999;
static bool config_record_valid(const ConfigRecord&r){
    return sane(r.config)&&r.checksum==oar::crc16((const uint8_t*)&r,offsetof(ConfigRecord,checksum));
}
static void load_config(){
    ConfigRecord a{},b{};
    if(!flash_layout_ok)return;
    const bool ar=physical_read(CONFIG_A,&a,sizeof(a));config_read_a_rc=flash_last_rc;
    const bool br=physical_read(CONFIG_B,&b,sizeof(b));config_read_b_rc=flash_last_rc;
    config_read_ok=ar&&br;
    bool va=ar&&config_record_valid(a);
    bool vb=br&&config_record_valid(b);
    if(va||vb){
        bool use_b=vb&&(!va||int32_t(b.generation-a.generation)>0);
        const auto&r=use_b?b:a;cfg=r.config;config_slot=use_b?1:0;config_generation=r.generation;config_loaded=true;
    }
}
// Confirm both storage sectors are readable BEFORE erasing anything.
static bool config_preflight(){
    const bool ar=physical_read(CONFIG_A,flash_work,4096);config_read_a_rc=flash_last_rc;
    const bool br=physical_read(CONFIG_B,flash_work,4096);config_read_b_rc=flash_last_rc;
    config_read_ok=ar&&br;
    if(!ar)return flash_result("config A read",CONFIG_A,config_read_a_rc);
    return br;
}
static bool store_config(const Config& input,bool wipe=false){
    static Config c; c=input;
    c.checksum=cfg_crc(c);
    if(!flash_layout_ok)return flash_result("config layout",0,FLASH_LAYOUT_REJECTED);
    if(!confirmed_boot)return flash_result("config boot",0,FLASH_BOOT_UNCONFIRMED);
    if(!sane(c))return flash_result("config validation",0,FLASH_CONFIG_INVALID);
    if(!config_preflight())return false;
    alignas(4) static uint8_t data[4096];
    if(wipe){
        memset(data,0,sizeof(data));
        for(auto offset:{CONFIG_A,CONFIG_B}){
            config_watchdog_feed();
            if(!physical_write_sector(offset,data)||!physical_read(offset,flash_work,sizeof(flash_work)))return false;
            if(memcmp(data,flash_work,4096))return flash_result("reset verify",offset,FLASH_VERIFY_FAILED);
        }
        config_slot=-1;config_generation=0;config_loaded=false;
    }
    if(!wipe&&config_slot>=0&&memcmp(&c,&cfg,sizeof(c))==0)return true;
    static ConfigRecord r;r.generation=config_generation+1;r.config=c;
    r.checksum=oar::crc16((const uint8_t*)&r,offsetof(ConfigRecord,checksum));
    memset(data,0xff,sizeof(data));memcpy(data,&r,sizeof(r));
    int next=config_slot==0?1:0;
    uint32_t offset=next?CONFIG_B:CONFIG_A;
    static ConfigRecord check;
    static uint8_t before[sizeof(ConfigRecord)];
    if(!physical_read(offset,before,sizeof before))return false;
    flash_ev={};flash_ev.stage=1;flash_ev.offset=offset;flash_ev.generation=r.generation;
    flash_ev.first_diff=4096;flash_ev.erase_read_rc=flash_ev.second_rc=-999;save_evidence();
    config_watchdog_feed();
    if(!physical_write_sector(offset,data)||!physical_read(offset,&check,sizeof(check))){
        flash_ev.rc=flash_last_rc;flash_ev.stage=3;save_evidence();return false;
    }
    flash_ev.stage=4;flash_ev.valid=config_record_valid(check);
    flash_ev.old_match=!memcmp(&check,before,sizeof check);
    flash_ev.actual_generation=check.generation;
    flash_ev.config_crc_ok=cfg_crc(check.config)==check.config.checksum;
    flash_ev.record_crc_ok=check.checksum==oar::crc16((uint8_t*)&check,offsetof(ConfigRecord,checksum));
    for(unsigned i=0;i<4096;i++){
        flash_ev.programmed+=flash_work[i]!=255;
        if(data[i]!=flash_work[i] && !flash_ev.different++)flash_ev.first_diff=i;
    }
    if(!flash_ev.valid||flash_ev.different){
        flash_ev.rc=FLASH_VERIFY_FAILED;save_evidence();
        static ConfigRecord again;
        if(physical_read(offset,&again,sizeof again)){
            flash_ev.second_equal=!memcmp(&again,&check,sizeof again);
            flash_ev.second_valid=config_record_valid(again);
        }
        flash_ev.second_rc=flash_last_rc;
    }
    flash_ev.stage=5;save_evidence();
    memset(before,0,sizeof before);
    if(!config_record_valid(check)||memcmp(&r,&check,sizeof(r)))return flash_result("config verify",offset,FLASH_VERIFY_FAILED);
    config_slot=next;config_generation=r.generation;config_loaded=true;cfg=c;
    return flash_result("config saved",offset,0);
}
