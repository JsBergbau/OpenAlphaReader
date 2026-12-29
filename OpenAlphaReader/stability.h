// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
#pragma once
#include <stdint.h>
#include <atomic>

namespace oar {
// No flash storage; bit-packed diagnostic checkpoint recorded only by core 0.
enum class Phase:uint8_t { Boot=1, Wifi, Ble, Ntp, Record, Backfill, Mqtt, Http, State, History, Raw, Config, ConfigApply, FlashPause, FlashRead, FlashErase, FlashProgram, FlashResume, BootConfirm, Ota, Button, Idle, Reboot, Scan, HttpWrite, HistoryWrite };
inline const char* phase_name(Phase p){
    switch(p){
    case Phase::Boot:return "boot";case Phase::Wifi:return "wifi";case Phase::Ble:return "ble";
    case Phase::Ntp:return "ntp";case Phase::Record:return "record";case Phase::Backfill:return "backfill";
    case Phase::Mqtt:return "mqtt";case Phase::Http:return "http";case Phase::State:return "http_state";
    case Phase::History:return "http_history";case Phase::Raw:return "http_raw";case Phase::Config:return "config";
    case Phase::ConfigApply:return "config_apply";case Phase::FlashPause:return "flash_pause";case Phase::FlashRead:return "flash_read";
    case Phase::FlashErase:return "flash_erase";case Phase::FlashProgram:return "flash_program";case Phase::FlashResume:return "flash_resume";
    case Phase::BootConfirm:return "boot_confirm";case Phase::Ota:return "ota";case Phase::Button:return "button";
    case Phase::Idle:return "idle";case Phase::Reboot:return "reboot";case Phase::Scan:return "wifi_scan";case Phase::HttpWrite:return "http_write";case Phase::HistoryWrite:return "http_history_write";
    default:return "unknown";
    }
}
enum class AdcPhase:uint8_t { Startup, Init, Wait, Process, Parked, Recover, Fault };
inline const char* adc_phase_name(AdcPhase p){switch(p){case AdcPhase::Startup:return "startup";case AdcPhase::Init:return "init";case AdcPhase::Wait:return "wait";case AdcPhase::Process:return "process";case AdcPhase::Parked:return "parked";case AdcPhase::Recover:return "recover";case AdcPhase::Fault:return "fault";default:return "unknown";}}
constexpr uint32_t TRACE_MAGIC=0x4f320000u;
inline uint32_t trace_word(Phase p,AdcPhase adc,bool stalled){return TRACE_MAGIC|uint32_t(p)|(uint32_t(adc)<<8)|(stalled?0x8000u:0);}
inline bool trace_valid(uint32_t w){return (w&0xffff0000u)==TRACE_MAGIC&&(w&255u)>=uint32_t(Phase::Boot)&&(w&255u)<=uint32_t(Phase::HistoryWrite)&&((w>>8)&0x7fu)<=uint32_t(AdcPhase::Fault);}
// Four-state handshake: the requester cannot accidentally re-park a peer
// that has not acknowledged release, or lose an interrupt-based wakeup.
enum class Park:uint32_t { Idle, Requested, Parked, Release };
struct ParkState {
    std::atomic<uint32_t> state{uint32_t(Park::Idle)};
    Park get()const{return Park(state.load(std::memory_order_acquire));}
    bool transition(Park from,Park to){uint32_t v=uint32_t(from);return state.compare_exchange_strong(v,uint32_t(to),std::memory_order_acq_rel);}
    void idle(){state.store(uint32_t(Park::Idle),std::memory_order_release);}
};
}
