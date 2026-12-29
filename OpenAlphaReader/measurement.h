// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
#pragma once
#include <stdint.h>
#include <stddef.h>

namespace oar {
// One row per enabled sensor, two adjacent rows with equal sequence form one
// logical MQTT packet. Keep the RAM cost of a single sensor small.
// Trivial representation: usable in a linker NOLOAD region without
// a static constructor. Always value-initialize new records (Record{}).
struct Record {
    uint64_t seq,mono_ms,source_boot;
    int64_t timestamp;
    uint32_t crc,valid;
    float q,h;
    uint16_t eeprom_addr;
    uint8_t eeprom_data[4],id[3],pump,mode,profile;
    bool active,sent,attempted,ee_known;
};
static_assert(sizeof(Record)==64,"Record layout changed");
constexpr uint32_t FIRST_NTP_WAIT_MS=10000;
inline int64_t estimate_timestamp(uint64_t sample_ms,uint64_t sync_mono_ms,int64_t sync_epoch_ms){
    // Avoid unsigned underflow on records made before the first NTP reply.
    const int64_t t=sync_epoch_ms+(int64_t(sample_ms)-int64_t(sync_mono_ms));
    return t>=1577836800000LL?t/1000:0;
}
inline bool initial_time_wait(bool enabled,bool attempted,bool clock_valid,uint64_t now,uint64_t first_due){
    return enabled&&!attempted&&!clock_valid&&now-first_due<FIRST_NTP_WAIT_MS;
}
struct AdcWatchdog {
    uint32_t last_count=0,last_progress=0;
    void start(uint32_t now,uint32_t count){last_progress=now;last_count=count;}
    bool healthy(uint32_t now,uint32_t count){
        if(count!=last_count){last_count=count;last_progress=now;}
        return uint32_t(now-last_progress)<3000;
    }
};
}
