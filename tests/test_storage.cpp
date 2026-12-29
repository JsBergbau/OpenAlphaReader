// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
#include "../OpenAlphaReader/config_store.h"
#include <cassert>
#include <cstdio>
static void reboot_config(){
    cfg=Config{};config_slot=-1;config_generation=0;config_loaded=false;config_read_ok=false;
    load_config();
}
static void unlocked(){assert(!mock_lock&&!mock_idle&&!mock_irq);}
int main(){
    memset(mock_flash,0xff,sizeof(mock_flash));
    memset(mock_flash+0x3fe000,0x55,8192);
    memset(mock_flash+APP_A,0x66,4096);memset(mock_flash+APP_B,0x77,4096);
    flash_layout_ok=true;confirmed_boot=true;boot_slot=1;
    reboot_config();assert(config_read_ok&&!config_loaded&&config_generation==0);
    assert(cfg.interval==20&&cfg.ntp_mode==1&&!mqtt_diagnostics(cfg)&&!mqtt_counters(cfg));
    Config c=cfg;c.interval=10;strcpy(c.ssid,"Local WLAN");strcpy(c.wifi_pass,"TestPassword");
    assert(store_config(c));assert(config_slot==0&&config_generation==1);
    assert(retained.flash.valid&&retained.flash.config_crc_ok&&retained.flash.record_crc_ok&&retained.flash.different==0);
    unlocked();reboot_config();assert(config_loaded&&strcmp(cfg.ssid,c.ssid)==0);
    c=cfg;strcpy(c.broker,"192.168.1.25");strcpy(c.mqtt_pass,"MQTTPass");
    c.ntp_mode=2;c.ntp[0]=0;set_mqtt_options(c,true,false);
    assert(store_config(c));assert(config_slot==1&&config_generation==2);
    reboot_config();assert(!strcmp(cfg.broker,"192.168.1.25")&&cfg.ntp_mode==2&&mqtt_diagnostics(cfg)&&!mqtt_counters(cfg)&&!strcmp(cfg.wifi_pass,"TestPassword"));
    unsigned writes=mock_writes;
    c=cfg;c.interval=30;
    mock_lock_available=false;
    assert(!store_config(c)&&mock_writes==writes&&cfg.interval==10&&flash_last_rc==BOOTROM_ERROR_LOCK_REQUIRED);
    mock_lock_available=true;unlocked();
    mock_park_available=false;assert(!store_config(c)&&mock_writes==writes&&cfg.interval==10&&flash_last_rc==FLASH_PARK_FAILED);unlocked();
    mock_park_available=true;
    mock_read_rc=-10;mock_fail_offset=CONFIG_B;
    assert(!store_config(c,true)&&mock_writes==writes);unlocked();mock_read_rc=0;
    mock_corrupt_write=true;
    assert(!store_config(c)&&flash_last_rc==FLASH_VERIFY_FAILED);unlocked();
    assert(retained.flash.stage==5&&retained.flash.rc==-1001&&retained.flash.different==1&&retained.flash.first_diff==0);
    assert(retained.flash.second_equal&&!retained.flash.second_valid&&!retained.flash.non_ff);
    mock_corrupt_write=false;reboot_config();assert(config_loaded&&config_slot==1&&cfg.interval==10);
    // Reset must wipe exactly the two current sectors. A new default record
    // is written into A; B is zero. Reserved sectors and images untouched.
    writes=mock_writes;assert(store_config(Config{},true));assert(mock_writes==writes+3);
    reboot_config();assert(config_loaded&&config_generation==1&&cfg.ssid[0]==0&&cfg.wifi_pass[0]==0&&cfg.mqtt_pass[0]==0&&cfg.broker[0]==0&&cfg.interval==20&&cfg.ntp_mode==1&&!mqtt_diagnostics(cfg)&&!mqtt_counters(cfg));
    for(unsigned n=0;n<4096;n++){assert(mock_flash[CONFIG_B+n]==0);assert(mock_flash[APP_A+n]==0x66);assert(mock_flash[APP_B+n]==0x77);}
    for(unsigned n=0;n<8192;n++)assert(mock_flash[0x3fe000+n]==0x55);
    assert(writable_offset(APP_A)&&!writable_offset(APP_B)&&!writable_offset(0)&&!writable_offset(0x3fe000));
    boot_slot=0;assert(writable_offset(APP_B)&&!writable_offset(APP_A));
    unlocked();
    puts("PASS: locking and restoration, A/B configuration save/reload, error injection, exact reset scope, reserved/active firmware protection");
}
