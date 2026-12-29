// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
#pragma once
#include <Arduino.h>
#include <hardware/flash.h>
constexpr uint32_t XIP_BASE=0x10000000u;
constexpr int BOOTROM_ERROR_INVALID_ARG=-5,BOOTROM_ERROR_LOCK_REQUIRED=-19;
constexpr int BOOTROM_LOCK_FLASH_OP=1,ROM_FUNC_FLASH_OP=0,ROM_FUNC_EXPLICIT_BUY=1;
constexpr int CFLASH_SECLEVEL_VALUE_SECURE=1,CFLASH_SECLEVEL_LSB=8,CFLASH_OP_VALUE_READ=2,CFLASH_OP_LSB=16;
constexpr int BOOT_TBYB_AND_UPDATE_FLAG_BUY_PENDING=1,PT_INFO_PARTITION_LOCATION_AND_FLAGS=4;
struct cflash_flags_t {uint32_t flags;};
inline int mock_read_rc=0;inline uint32_t mock_fail_offset=0;
inline int mock_read(cflash_flags_t f,uintptr_t address,uint32_t count,uint8_t*data){
    assert(mock_lock&&mock_irq&&mock_idle);
    assert(f.flags==0x20100);assert(address>=XIP_BASE&&address-XIP_BASE+count<=sizeof(mock_flash));
    if(mock_read_rc&&address-XIP_BASE==mock_fail_offset)return mock_read_rc;
    memcpy(data,mock_flash+address-XIP_BASE,count);return 0;
}
inline int mock_buy(uint8_t*,uint32_t){return 0;}
using rom_flash_op_fn=decltype(&mock_read);
using rom_explicit_buy_fn=decltype(&mock_buy);
inline void* rom_func_lookup_inline(int f){return f==ROM_FUNC_FLASH_OP?(void*)&mock_read:(void*)&mock_buy;}
inline bool bootrom_try_acquire_lock(int){if(!mock_lock_available||mock_lock)return false;mock_lock=true;return true;}
inline void bootrom_release_lock(int){assert(mock_lock);mock_lock=false;}
struct resident_partition_t{uint32_t permissions_and_location,flags;};
struct boot_info_t{int partition,tbyb_and_update_info;};
inline int rom_get_uf2_target_partition(uint8_t*,size_t,uint32_t,resident_partition_t*){return -1;}
inline bool rom_get_boot_info(boot_info_t*){return false;}
inline uintptr_t rom_flash_runtime_to_storage_addr(uintptr_t){return 0;}
inline int rom_load_partition_table(uint8_t*,size_t,bool){return 0;}
inline int rom_get_partition_table_info(uint32_t*,size_t,int){return 0;}
