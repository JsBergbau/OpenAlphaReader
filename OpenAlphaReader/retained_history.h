// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
#pragma once
#include "ring.h"
#include "measurement.h"
#include "ota_session.h"
#include <type_traits>
#include <atomic>

namespace oar {
// 288 KiB, reserved while leaving heap for network and BLE.
// Leave more heap for concurrent network connections, WiFi, MQTT and BLE.
constexpr size_t HISTORY_CAPACITY=4608;
// Layout and release-specific, also compared with the build fingerprint.
constexpr uint32_t HISTORY_MAGIC=0x4f415231u;
struct HistoryCheckpoint {
    uint64_t seq,now_ms,lost,build;
    uint32_t start,count,capacity,slot;
    uint32_t crc,magic;
};
static_assert(std::is_trivial<Record>::value && std::is_trivially_copyable<Record>::value,"SRAM history must be trivial");
static_assert(sizeof(HistoryCheckpoint)==56,"Checkpoint layout changed");
// Only checksum the live records, in chronological order. Bounds have
// already been checked before any array access. Chunk work to feed the
// existing ADC-gated watchdog when preparing an orderly restart.
template<class Tick>
uint32_t history_crc(const HistoryCheckpoint& h,const Record* data,Tick tick){
    uint32_t crc=crc32_step(~0u,reinterpret_cast<const uint8_t*>(&h),offsetof(HistoryCheckpoint,crc));
    for(size_t i=0;i<h.count;++i){
        if((i&63u)==0)tick();
        crc=crc32_step(crc,reinterpret_cast<const uint8_t*>(&data[(h.start+i)%h.capacity]),sizeof(Record));
    }
    return ~crc;
}
template<class Tick>
void seal_history(HistoryCheckpoint& h,const Ring<Record>&ring,const Record* data,uint64_t seq,uint64_t now,uint64_t build,uint32_t slot,Tick tick){
    h.magic=0;
    h.seq=seq;h.now_ms=now;h.lost=ring.lost;h.build=build;
    h.start=ring.start_index();h.count=ring.size();h.capacity=ring.capacity();h.slot=slot;
    h.crc=history_crc(h,data,tick);
    std::atomic_thread_fence(std::memory_order_release);
    h.magic=HISTORY_MAGIC;
}
// One-shot checkpoint: invalidate before checking. Failed boot, a second
// reset, power-on or OTA must never revive an older checkpoint.
template<class Tick>
bool restore_history(HistoryCheckpoint& h,Ring<Record>&ring,const Record* data,bool normal_restart,uint64_t build,uint32_t slot,uint64_t&seq,uint64_t&offset,Tick tick){
    const auto saved=h;h.magic=0;
    if(!normal_restart||saved.magic!=HISTORY_MAGIC||saved.build!=build||saved.slot!=slot||
       saved.capacity!=ring.capacity()||!saved.capacity||saved.start>=saved.capacity||
       saved.count>saved.capacity||saved.now_ms>0x1fffffffffffffull||saved.seq>0x1fffffffffffffull||
       saved.crc!=history_crc(saved,data,tick))return false;
    // The verified snapshot may contain previous-boot records, but all
    // rows are ordered and share one unambiguous series of sequence IDs.
    uint64_t prev_seq=0,prev_ms=0;
    for(size_t i=0;i<saved.count;++i){
        if((i&63u)==0)tick();
        const Record&r=data[(saved.start+i)%saved.capacity];
        if(!r.seq||r.seq>saved.seq||r.seq<prev_seq||r.mono_ms<prev_ms||r.mono_ms>saved.now_ms||r.pump>1)return false;
        prev_seq=r.seq;prev_ms=r.mono_ms;
    }
    if(!ring.restore(saved.start,saved.count,saved.lost))return false;
    seq=saved.seq;offset=saved.now_ms+1000; // restart gap at least 1 s; no invented wall-clock outage
    return true;
}
}
