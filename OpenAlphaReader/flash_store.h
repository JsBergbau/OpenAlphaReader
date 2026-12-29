// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
#pragma once
#include <Arduino.h>
#include <hardware/flash.h>
#include <hardware/sync.h>
#include <pico/bootrom.h>
#include "flash_guard.h"
#include "diag_store.h"
// RP2350 bootrom partition location bitfields (boot/picobin.h).
constexpr uint32_t PICOBIN_PARTITION_LOCATION_FIRST_SECTOR_BITS=0x1fff;
constexpr uint32_t PICOBIN_PARTITION_LOCATION_LAST_SECTOR_BITS=0x03ffe000;
constexpr uint32_t PICOBIN_PARTITION_LOCATION_LAST_SECTOR_LSB=13;

// These are physical offsets (not XIP runtime addresses). Slots are outside both app partitions.
constexpr uint32_t CONFIG_A=0x3fc000, CONFIG_B=0x3fd000;
constexpr uint32_t APP_A=0x2000, APP_B=0x1ff000, APP_SIZE=2036*1024;
static bool flash_layout_ok=false;
static int boot_slot=-1;
static bool trial_boot=false;
static bool confirmed_boot=false;
// Boot diagnostics and physical flash error reporting.
static uintptr_t boot_mapping=0;
static int boot_table_rc=-999,boot_info_words=-999,boot_buy_rc=-999;
static uint32_t boot_info_flags=0;
alignas(4) static uint8_t flash_work[4096];
// Cooperatively park core 1 in SRAM with an acknowledged release, and claim
// the RP2350 hardware boot lock. Do not nest the SDK flash-lockout wrapper.
static int flash_last_rc=0;
static uint32_t flash_last_offset=0;
static const char* flash_last_op="none";
static bool flash_result(const char*op,uint32_t offset,int rc){
    flash_last_op=op;flash_last_offset=offset;flash_last_rc=rc;
    if(rc)Serial.printf("Flash %s offset=0x%06lx rc=%d\n",op,(unsigned long)offset,rc);
    return rc==0;
}
static constexpr int FLASH_VERIFY_FAILED=-1001, FLASH_LAYOUT_REJECTED=-1002,
    FLASH_BOOT_UNCONFIRMED=-1003, FLASH_CONFIG_INVALID=-1004, FLASH_READ_UNAVAILABLE=-1005, FLASH_PARK_FAILED=-1006;
static bool physical_read(uint32_t offset,void*dest,size_t bytes){
    if(offset%4096 || !dest || bytes>4096 || offset>4*1024*1024u-4096)
        return flash_result("read bounds",offset,BOOTROM_ERROR_INVALID_ARG);
    auto fn=(rom_flash_op_fn)rom_func_lookup_inline(ROM_FUNC_FLASH_OP);
    if(!fn)return flash_result("read ROM",offset,FLASH_READ_UNAVAILABLE);
    if(!bootrom_try_acquire_lock(BOOTROM_LOCK_FLASH_OP))
        return flash_result("read lock",offset,BOOTROM_ERROR_LOCK_REQUIRED);
    cflash_flags_t flags{(CFLASH_SECLEVEL_VALUE_SECURE<<CFLASH_SECLEVEL_LSB)|(CFLASH_OP_VALUE_READ<<CFLASH_OP_LSB)};
    FlashTrace trace;
    if(!flash_pause()){bootrom_release_lock(BOOTROM_LOCK_FLASH_OP);return flash_result("read park",offset,FLASH_PARK_FAILED);}
    flash_phase(oar::Phase::FlashRead);uint32_t ints=save_and_disable_interrupts();
    int rc=fn(flags,XIP_BASE+offset,4096,flash_work);
    restore_interrupts(ints);bool resumed=flash_resume();
    bootrom_release_lock(BOOTROM_LOCK_FLASH_OP);
    if(!resumed)return flash_result("read resume",offset,FLASH_PARK_FAILED);
    if(rc==0&&dest!=flash_work)memcpy(dest,flash_work,bytes);
    return flash_result("read",offset,rc);
}
static bool writable_offset(uint32_t offset){
    if(!flash_layout_ok || (offset&4095))return false;
    if(offset==CONFIG_A||offset==CONFIG_B)return true;
    if(boot_slot!=0&&boot_slot!=1)return false;
    const uint32_t inactive=boot_slot==0?APP_B:APP_A;
    return offset>=inactive && offset<=inactive+APP_SIZE-4096;
}
static bool physical_write_sector(uint32_t offset,const uint8_t *sector){
    if(!writable_offset(offset)||!sector)
        return flash_result("write bounds",offset,FLASH_LAYOUT_REJECTED);
    if(!bootrom_try_acquire_lock(BOOTROM_LOCK_FLASH_OP))
        return flash_result("write lock",offset,BOOTROM_ERROR_LOCK_REQUIRED);
    FlashTrace trace;
    if(!flash_pause()){bootrom_release_lock(BOOTROM_LOCK_FLASH_OP);return flash_result("write park",offset,FLASH_PARK_FAILED);}
    flash_phase(oar::Phase::FlashErase);uint32_t ints=save_and_disable_interrupts();
    flash_range_erase(offset,4096);
    // Reuse the already-held lock and parked core, no nested physical_read().
    if(flash_ev.stage==1 && flash_ev.offset==offset){
        auto fn=(rom_flash_op_fn)rom_func_lookup_inline(ROM_FUNC_FLASH_OP);
        cflash_flags_t flags{(CFLASH_SECLEVEL_VALUE_SECURE<<CFLASH_SECLEVEL_LSB)|(CFLASH_OP_VALUE_READ<<CFLASH_OP_LSB)};
        flash_ev.erase_read_rc=fn?fn(flags,XIP_BASE+offset,4096,flash_work):FLASH_READ_UNAVAILABLE;
        if(!flash_ev.erase_read_rc)for(auto v:flash_work)flash_ev.non_ff+=(v!=255);
        flash_ev.stage=2;save_evidence();
    }
    flash_phase(oar::Phase::FlashProgram);flash_range_program(offset,sector,4096);
    restore_interrupts(ints);bool resumed=flash_resume();
    bootrom_release_lock(BOOTROM_LOCK_FLASH_OP);
    if(!resumed)return flash_result("write resume",offset,FLASH_PARK_FAILED);
    // SDK erase/program return void; actual success must be verified by readback.
    return flash_result("write",offset,0);
}
static unsigned target_first(const resident_partition_t&p){
    return (p.permissions_and_location&PICOBIN_PARTITION_LOCATION_FIRST_SECTOR_BITS)*4096u;
}
static unsigned target_size(const resident_partition_t&p){
    const unsigned last=(p.permissions_and_location&PICOBIN_PARTITION_LOCATION_LAST_SECTOR_BITS)>>PICOBIN_PARTITION_LOCATION_LAST_SECTOR_LSB;
    return (last+1)*4096u-target_first(p);
}
static uint32_t inactive_slot(){
    if(!flash_layout_ok)return 0;
    resident_partition_t pt{};
    int idx=rom_get_uf2_target_partition(flash_work,sizeof(flash_work),0xe48bff59u,&pt);
    uint32_t start=target_first(pt);
    if(idx<0){flash_result("OTA target ROM",0,idx);return 0;}
    if(idx!=(1-boot_slot)||target_size(pt)!=APP_SIZE||start!=(boot_slot==0?APP_B:APP_A)){flash_result("OTA target mismatch",start,FLASH_LAYOUT_REJECTED);return 0;}
    flash_result("OTA target",start,0);
    return start;
}
static void check_layout(){
    boot_info_t bi{};
    if(!rom_get_boot_info(&bi))return;
    boot_slot=bi.partition;
    trial_boot=(bi.tbyb_and_update_info&BOOT_TBYB_AND_UPDATE_FLAG_BUY_PENDING);
    // Verify actual current mapping. No flash writes if the table is unexpected.
    uintptr_t base=boot_mapping=rom_flash_runtime_to_storage_addr(XIP_BASE);
    bool mapping=(boot_slot==0&&base==XIP_BASE+APP_A)||(boot_slot==1&&base==XIP_BASE+APP_B);
    // A watchdog-origin boot may have no resident partition table yet.
    boot_table_rc=rom_load_partition_table(flash_work,sizeof(flash_work),false);
    if(boot_table_rc!=0)return;
    uint32_t info[5]={};
    int words=boot_info_words=rom_get_partition_table_info(info,5,PT_INFO_PARTITION_LOCATION_AND_FLAGS);
    boot_info_flags=info[0];
    resident_partition_t pa{info[1],info[2]},pb{info[3],info[4]};
    flash_layout_ok=mapping&&words==5&&info[0]==PT_INFO_PARTITION_LOCATION_AND_FLAGS&&
        target_first(pa)==APP_A&&target_size(pa)==APP_SIZE&&target_first(pb)==APP_B&&target_size(pb)==APP_SIZE;
}
static bool confirm_trial(){
    if(!flash_layout_ok)return false;
    if(!trial_boot){confirmed_boot=true;return true;}
    auto fn=(rom_explicit_buy_fn)rom_func_lookup_inline(ROM_FUNC_EXPLICIT_BUY);
    FlashTrace trace;
    if(!fn||!flash_pause()){boot_buy_rc=FLASH_PARK_FAILED;return false;}
    flash_phase(oar::Phase::BootConfirm);uint32_t ints=save_and_disable_interrupts();
    int rc=fn(flash_work,sizeof(flash_work));
    restore_interrupts(ints);bool resumed=flash_resume();
    // A successful explicit buy is irreversible for this trial; even if the
    // release ACK is missing, arm the normal watchdog rather than waiting
    // forever for a ROM trial watchdog which may already be disabled.
    if(!resumed)flash_result("boot confirm resume",0,FLASH_PARK_FAILED);
    boot_buy_rc=rc;confirmed_boot=rc==0;return confirmed_boot;
}
