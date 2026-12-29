// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
#pragma once
#include <Arduino.h>
#include <hardware/adc.h>
#include <hardware/dma.h>
#include <hardware/regs/adc.h>
#include <hardware/structs/adc.h>
#include <hardware/regs/dma.h>
#include "flash_guard.h"
#include <pico/mutex.h>
#include <atomic>
#include "protocol.h"

struct PumpLive {
    oar::Reading reading{};
    uint8_t raw[oar::FRAME_LEN]={},eeprom[512]={},known[128]={};
    uint32_t valid=0,crc_errors=0,last_ms=0,overruns=0;
    uint16_t adc_min=0,adc_max=0,adc_span=0;
    uint16_t eeprom_words=0;
    int64_t q_integral=0,h_integral=0;
    uint32_t valid_ms=0,avg_frames=0,integrated_until=0;
};
static PumpLive live[2];
static mutex_t live_lock;
static std::atomic<bool> sampler_ready{false};
static bool two_sensors=false;
static std::atomic<int> threshold_adc[2]{{-1},{-1}};
static std::atomic<bool> requested_two{false},adc_running{false};
static std::atomic<uint32_t> adc_blocks{0},adc_restarts{0},adc_timeouts{0},adc_abort_failures{0};
// Unexpected discontinuities are counted once per recovery, not estimated
// from coalesced DMA completion flags. Intentional flash pauses are separate.
static std::atomic<uint32_t> adc_dma_overruns{0},adc_flash_interruptions{0};
static oar::Receiver receivers[2];
static constexpr unsigned DMA_COUNT=2048;
static constexpr unsigned DMA_RING_BITS=12;
alignas(1u<<DMA_RING_BITS) static uint16_t samples[2][DMA_COUNT];
static_assert(sizeof samples[0]==(1u<<DMA_RING_BITS),"DMA write ring must equal one block");
// DMA never targets this copy. The decoder only sees a validated snapshot.
alignas(4) static uint16_t decode_samples[DMA_COUNT];
static int dch[2]={-1,-1};

static void frame_received(unsigned n,const uint8_t*p,bool ok){
    mutex_enter_blocking(&live_lock);
    PumpLive &s=live[n];
    if(ok){
        uint32_t now=millis(),dt=now-s.last_ms;
        if(s.valid && dt<=300){
            uint32_t covered=now-s.integrated_until;if(covered<dt)dt=covered;
            s.q_integral+=int64_t(s.reading.q)*dt;s.h_integral+=int64_t(s.reading.h)*dt;s.valid_ms+=dt;
        }
        s.integrated_until=now;
        ++s.avg_frames;
        s.reading=oar::parse(p);
        if(s.valid&&memcmp(s.reading.id,s.raw+22,3)!=0){
            memset(s.eeprom,0,sizeof(s.eeprom));memset(s.known,0,sizeof(s.known));s.eeprom_words=0;
        }
        memcpy(s.raw,p,oar::FRAME_LEN);++s.valid;s.last_ms=millis();
        uint16_t offset=s.reading.eeprom_address;
        if(oar::eeprom_address_valid(offset)){
            memcpy(s.eeprom+offset,s.reading.eeprom_data,4);
            if(!s.known[offset/4]){s.known[offset/4]=1;++s.eeprom_words;}
        }
    }else ++s.crc_errors;
    mutex_exit(&live_lock);
}
// Only the primary core uses these caller-owned snapshots.
static void snapshot(unsigned n,PumpLive& p){
    mutex_enter_blocking(&live_lock);p=live[n];mutex_exit(&live_lock);
}
static void take_window(unsigned n,PumpLive& p){
    mutex_enter_blocking(&live_lock);
    PumpLive &s=live[n];uint32_t now=millis(),dt=now-s.last_ms;
    if(s.valid&&dt<=300){
        uint32_t covered=now-s.integrated_until;if(covered<dt)dt=covered;
        s.q_integral+=int64_t(s.reading.q)*dt;s.h_integral+=int64_t(s.reading.h)*dt;s.valid_ms+=dt;
    }
    s.integrated_until=now;p=s;
    live[n].q_integral=live[n].h_integral=0;live[n].valid_ms=live[n].avg_frames=0;
    mutex_exit(&live_lock);
}
static uint32_t adc_dma_mask(){return (1u<<dch[0])|(1u<<dch[1]);}
// Stop both channels before any flash park acknowledgement or reconfiguration.
// RP2350-E5: both channels must be disabled before aborting either.
static bool stop_adc(){
    adc_running.store(false,std::memory_order_relaxed);
    adc_run(false);
    for(int i=0;i<2;i++)hw_clear_bits(&dma_hw->ch[dch[i]].al1_ctrl,DMA_CH0_CTRL_TRIG_EN_BITS);
    dma_hw->abort=adc_dma_mask();
    const uint64_t deadline=time_us_64()+50000;
    while(dma_channel_is_busy(dch[0])||dma_channel_is_busy(dch[1])){
        if(time_us_64()>=deadline){++adc_abort_failures;adc_set_phase(oar::AdcPhase::Fault);return false;}
        tight_loop_contents();
    }
    // START_MANY may leave a conversion in progress. Do not acknowledge parking
    // until it is finished and the ADC FIFO has been drained, with a bound.
    while(!(adc_hw->cs & ADC_CS_READY_BITS)||!adc_fifo_is_empty()){
        if(time_us_64()>=deadline){++adc_timeouts;adc_set_phase(oar::AdcPhase::Fault);return false;}
        if(!adc_fifo_is_empty())(void)adc_fifo_get();
        tight_loop_contents();
    }
    dma_hw->intr=adc_dma_mask();
    adc_hw->fcs |= ADC_FCS_OVER_BITS | ADC_FCS_UNDER_BITS;
    return true;
}
static bool begin_adc(){
    adc_set_phase(oar::AdcPhase::Init);
    if(!stop_adc())return false;
    adc_set_round_robin(0);
    adc_select_input(0);
    adc_set_round_robin(two_sensors?3:0);
    // ADC clock 48 MHz. One conversion / 250 (single) or / 125 clocks (dual).
    adc_set_clkdiv(two_sensors?124.0f:249.0f);
    adc_fifo_setup(true,true,1,false,false);
    for(int i=0;i<2;i++){
        dma_channel_config c=dma_channel_get_default_config(dch[i]);
        channel_config_set_transfer_data_size(&c,DMA_SIZE_16);
        channel_config_set_read_increment(&c,false);channel_config_set_write_increment(&c,true);
        // RP2350 chains reload the count, not the address. Hardware wrap
        // constrains every transfer to its own naturally aligned 4096 B block.
        channel_config_set_ring(&c,true,DMA_RING_BITS);
        channel_config_set_irq_quiet(&c,false);
        channel_config_set_dreq(&c,DREQ_ADC);channel_config_set_chain_to(&c,dch[1-i]);
        dma_channel_configure(dch[i],&c,samples[i],&adc_hw->fifo,dma_encode_transfer_count(DMA_COUNT),false);
    }
    __dmb();
    dma_start_channel_mask(1u<<dch[0]);adc_run(true);adc_running.store(true);adc_set_phase(oar::AdcPhase::Wait);return true;
}
// During startup, flash configuration reads can request a park before ADC
// initialization. After channels are claimed, acknowledge only after stop_adc.
static bool flash_service_core1(){
    using oar::Park;
    if(flash_park.get()!=Park::Requested)return false;
    if(dch[0]<0||dch[1]<0)return flash_park_core1();
    const bool running=adc_running.load(std::memory_order_relaxed);
    if(!stop_adc()){
        flash_park.transition(Park::Requested,Park::Idle);
        return true; // Caller recovers, but core 0 never receives a park ACK.
    }
    if(running)++adc_flash_interruptions;
    flash_park_core1();
    // Even if core 0 cancelled before acknowledgement, DMA was stopped.
    // Always restart the pair and reset the decoder after this interruption.
    return true;
}
enum class AdcBlock{Pending,Ready,Overrun};
static AdcBlock copy_adc_block(unsigned i){
    const uint32_t mask=adc_dma_mask(),expected=1u<<dch[i],other=mask^expected;
    const uint32_t completed=dma_hw->intr&mask;
    // Raw completion bits are sticky, even if a channel was chained back to
    // BUSY. A second completion before the expected one is consumed is a gap.
    if((completed&other)||(adc_hw->fcs&(ADC_FCS_OVER_BITS|ADC_FCS_UNDER_BITS)))return AdcBlock::Overrun;
    if(!(completed&expected))return AdcBlock::Pending;
    if(dma_channel_is_busy(dch[i]))return AdcBlock::Overrun;
    // Clear ONLY this completion before copying. The partner's completion
    // remains sticky, including if the partner finishes during memcpy or both
    // channels complete multiple further blocks before this core runs again.
    dma_hw->intr=expected;
    __dmb();
    memcpy(decode_samples,samples[i],sizeof decode_samples);
    __dmb();
    // The partner completing could start overwriting our source. Reject the
    // copy before touching the decoder if this happened during the snapshot.
    if(dma_channel_is_busy(dch[i])||(dma_hw->intr&mask)||
       (adc_hw->fcs&(ADC_FCS_OVER_BITS|ADC_FCS_UNDER_BITS)))return AdcBlock::Overrun;
    return AdcBlock::Ready;
}
void setup1(){
    while(!sampler_ready.load(std::memory_order_acquire)){flash_service_core1();delay(1);}
    adc_init();adc_gpio_init(26);adc_gpio_init(27);two_sensors=requested_two.load();
    dch[0]=dma_claim_unused_channel(true);dch[1]=dma_claim_unused_channel(true);
    begin_adc();
}
// The flash pause may intentionally interrupt a DMA block; reset decoders
// and restart the pair after release instead of treating it as stuck data.
static bool recover_adc(unsigned& i,bool overrun){
    adc_set_phase(oar::AdcPhase::Recover);++adc_restarts;
    for(unsigned n=0;n<2;++n)receivers[n].reset();
    if(overrun){mutex_enter_blocking(&live_lock);for(unsigned n=0;n<(two_sensors?2u:1u);n++)++live[n].overruns;mutex_exit(&live_lock);}
    i=0;return begin_adc();
}
void loop1(){
    static unsigned i=0;
    static uint32_t diag_at=millis();
    if(flash_service_core1()){recover_adc(i,false);return;}
    if(two_sensors!=requested_two.load()){
        two_sensors=requested_two.load();
        mutex_enter_blocking(&live_lock);live[1]=PumpLive{};mutex_exit(&live_lock);
        recover_adc(i,false);return;
    }
    if(!adc_running.load()){recover_adc(i,false);return;}
    adc_set_phase(oar::AdcPhase::Wait);
    const uint64_t deadline=time_us_64()+100000;
    for(;;){
        if(flash_service_core1()){recover_adc(i,false);return;}
        const auto block=copy_adc_block(i);
        if(block==AdcBlock::Ready)break;
        if(block==AdcBlock::Overrun){++adc_dma_overruns;recover_adc(i,true);return;}
        if(time_us_64()>=deadline){++adc_timeouts;recover_adc(i,true);return;}
        tight_loop_contents();
    }
    adc_set_phase(oar::AdcPhase::Process);
    for(unsigned k=0;k<DMA_COUNT;k++){
        unsigned n=two_sensors?k%2:0;
        receivers[n].input(decode_samples[k]&4095,threshold_adc[n].load(std::memory_order_relaxed),[n](const uint8_t*p,bool ok){frame_received(n,p,ok);});
    }
    if(uint32_t(millis()-diag_at)>=1000){diag_at=millis();
    for(unsigned n=0;n<(two_sensors?2u:1u);n++){
        auto &r=receivers[n];
        mutex_enter_blocking(&live_lock);
        live[n].adc_min=r.min_adc;live[n].adc_max=r.max_adc;live[n].adc_span=r.span;
        mutex_exit(&live_lock);
        r.min_adc=4095;r.max_adc=0;
    }}
    adc_blocks.fetch_add(1,std::memory_order_relaxed);
    // Address and count now reload in hardware; never rewrite a live channel.
    i=1-i;
}
