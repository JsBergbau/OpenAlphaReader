// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
#pragma once
#include <Arduino.h>
#include <hardware/sync.h>
#include "stability.h"
// Only core 0 performs flash transactions. Core 1 cooperatively parks in SRAM
// at safe points outside live_lock. No modification of the Arduino doorbell IRQ.
static uint32_t flash_pauses=0,flash_pause_errors=0;
static void (*flash_phase_hook)(oar::Phase)=nullptr;
static oar::Phase (*flash_phase_get)()=nullptr;
static void flash_phase(oar::Phase p){if(flash_phase_hook)flash_phase_hook(p);}
struct FlashTrace {
    oar::Phase before;
    FlashTrace():before(flash_phase_get?flash_phase_get():oar::Phase::Boot){}
    ~FlashTrace(){flash_phase(before);}
};
#ifdef OAR_HOST_TEST
static bool flash_pause(){flash_phase(oar::Phase::FlashPause);if(!mock_park_available){++flash_pause_errors;return false;}rp2040.idleOtherCore();++flash_pauses;return true;}
static bool flash_resume(){flash_phase(oar::Phase::FlashResume);rp2040.resumeOtherCore();return true;}
#else
#include <pico/time.h>
static oar::ParkState flash_park;
static_assert(std::atomic<uint32_t>::is_always_lock_free,"RP2350 ARM requires lock-free 32-bit atomics");
static std::atomic<uint32_t> adc_phase{uint32_t(oar::AdcPhase::Startup)};
static void adc_set_phase(oar::AdcPhase p){adc_phase.store(uint32_t(p),std::memory_order_relaxed);}
// Critical code from acknowledgement until release is in SRAM (check ELF).
// Never call a routine stored in flash while parked. No mutex is held here.
static bool __no_inline_not_in_flash_func(flash_park_core1)(){
    using oar::Park;
    if(flash_park.get()!=Park::Requested)return false;
    const uint32_t irq=save_and_disable_interrupts();
    const uint32_t old=adc_phase.load(std::memory_order_relaxed);
    adc_set_phase(oar::AdcPhase::Parked);
    if(!flash_park.transition(Park::Requested,Park::Parked)){
        adc_phase.store(old,std::memory_order_relaxed);restore_interrupts(irq);return false;
    }
    while(flash_park.get()==Park::Parked){__asm volatile("nop");}
    // Core0 only releases after the flash routine has returned and XIP is safe.
    adc_phase.store(old,std::memory_order_relaxed);restore_interrupts(irq);
    flash_park.idle();return true;
}
constexpr uint32_t PARK_TIMEOUT_US=250000;
static bool flash_wait(oar::Park wanted){
    const uint64_t deadline=time_us_64()+PARK_TIMEOUT_US;
    do{
        const auto state=flash_park.get();
        if(state==wanted)return true;
        if(wanted==oar::Park::Parked&&state==oar::Park::Idle)return false; // stop failed
        tight_loop_contents();
    }while(time_us_64()<deadline);
    return flash_park.get()==wanted;
}
static bool flash_pause(){
    using oar::Park;flash_phase(oar::Phase::FlashPause);
    if(!flash_park.transition(Park::Idle,Park::Requested)){++flash_pause_errors;return false;}
    if(flash_wait(Park::Parked)){++flash_pauses;return true;}
    // Race-safe cancellation: if peer just acknowledged, release it now.
    if(!flash_park.transition(Park::Requested,Park::Idle)){
        if(flash_park.transition(Park::Parked,Park::Release))flash_wait(Park::Idle);
    }
    ++flash_pause_errors;return false;
}
static bool flash_resume(){
    using oar::Park;flash_phase(oar::Phase::FlashResume);
    if(flash_park.transition(Park::Parked,Park::Release)&&flash_wait(Park::Idle))return true;
    ++flash_pause_errors;return false;
}
#endif
