// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
#pragma once
#include <hardware/timer.h>
#include <hardware/irq.h>
static constexpr uint32_t OAR_MAGIC=0x100ad109;
static RuntimeEvidence former;
static volatile uint32_t last_feed_us;
static int sample_alarm=-1;
static bool previous_ok=false;
static int32_t diag_rssi=0;
static void diag_init(bool watchdog){
    previous_ok=watchdog && retained.marker==OAR_MAGIC;
    if(previous_ok)memcpy(&former,(const void*)&retained,sizeof former);
    memset((void*)&retained,0,sizeof retained);
    retained.marker=OAR_MAGIC;
}
#define OAR_RAM __attribute__((section(".time_critical.oar_diag"),noinline,used))
#define FRAME_ASM "tst lr,#4\n ite eq\n mrseq r0,msp\n mrsne r0,psp\n"
extern "C" OAR_RAM void oar_fault(uint32_t *frame){
    retained.fault_core=*(volatile uint32_t*)0xd0000000;
    retained.sp=uintptr_t(frame);
    retained.cfsr=*(volatile uint32_t*)0xe000ed28;
    retained.hfsr=*(volatile uint32_t*)0xe000ed2c;
    if(retained.cfsr&0x8000)retained.bfar=*(volatile uint32_t*)0xe000ed38;
    if(!(retained.cfsr&0x1010) && uintptr_t(frame)-0x20000000u<=0x81fe0u && !(uintptr_t(frame)&3)){
        retained.pc=frame[6];retained.lr=frame[5];
    }
    retained.fault_valid=1;
    for(;;)__asm volatile("wfi");
}
extern "C" OAR_RAM __attribute__((naked)) void isr_hardfault(){
    __asm volatile(FRAME_ASM "b oar_fault");
}
// Read only the exception frame. Neither interrupt refreshes the watchdog.
extern "C" OAR_RAM void oar_sample(uint32_t *frame){
    auto timer=PICO_DEFAULT_TIMER_INSTANCE();
    timer->intr=1u<<sample_alarm;
    uint32_t t=timer->timerawl;
    timer->alarm[sample_alarm]=t+250000;
    uint32_t age=t-last_feed_us;
    if(age>=5500000 && uintptr_t(frame)-0x20000000u<=0x81fe0u){
        retained.sample_pc=frame[6];retained.sample_lr=frame[5];
        retained.sample_age_ms=age/1000;
    }
}
extern "C" OAR_RAM __attribute__((naked)) void oar_alarm_irq(){
    __asm volatile(FRAME_ASM "b oar_sample");
}
static void diag_timer(){
    sample_alarm=hardware_alarm_claim_unused(false);
    if(sample_alarm<0)return;
    auto timer=PICO_DEFAULT_TIMER_INSTANCE();
    uint irq=hardware_alarm_get_irq_num(sample_alarm);
    irq_set_exclusive_handler(irq,oar_alarm_irq);
    timer->intr=1u<<sample_alarm;
    hw_set_bits(&timer->inte,1u<<sample_alarm);
    irq_set_enabled(irq,true);
    timer->alarm[sample_alarm]=timer->timerawl+250000;
}
static const char* const diag_paths[]={"other","/","/api/state","/api/history","/api/raw","/api/config","/api/reset","/api/reboot","/api/wifi/scan","/api/update","/api/update/start","/api/update/status","/api/update/chunk","/api/update/finish","/api/update/cancel","/api/diag","/api/pumps"};
static const char* const diag_calls[]={"none","timeout","sync","connected","availableForWrite","write","delay","stop","feed","handleClient","mqtt.loop","mqtt.connect","mqtt.publish","RSSI","wifi.loop","idle.delay","HTTP returned","MQTT returned","write returned"};
static void diag_json_part(String& j,const RuntimeEvidence& e){
    j+="{\"route\":\"";j+=diag_paths[e.route<sizeof(diag_paths)/sizeof(*diag_paths)?e.route:0];
    j+="\",\"call\":\"";j+=diag_calls[e.call<sizeof(diag_calls)/sizeof(*diag_calls)?e.call:0];j+="\"";
#define D(k) j+=",\"" #k "\":";j+=String(e.k)
    D(bytes);D(max_write_ms);D(max_loop_ms);D(min_heap);D(wifi_losses);D(mqtt_losses);D(mqtt_tries);D(max_connect_ms);
    D(adc_dma_overruns);D(adc_flash_interruptions);
    D(http_cache_hits);D(http_page_loads);D(http_read_timeouts);D(http_waiting_peers);D(http_close_count);
    D(sample_pc);D(sample_lr);D(sample_age_ms);D(fault_valid);D(fault_core);D(pc);D(lr);D(sp);D(cfsr);D(hfsr);D(bfar);
#undef D
    j+=",\"flash\":{\"stage\":";j+=String(e.flash.stage);
#define D(k) j+=",\"" #k "\":";j+=String(e.flash.k)
    D(offset);D(generation);D(actual_generation);D(erase_read_rc);D(non_ff);D(programmed);D(first_diff);D(different);D(old_match);D(config_crc_ok);D(record_crc_ok);D(valid);D(second_rc);D(second_equal);D(second_valid);D(rc);
#undef D
    j+="},\"http_routes\":{";
    static const char* const names[]={"other","/","/api/state","/api/history"};
    for(unsigned i=0;i<4;++i){
        if(i)j+=",";
        j+="\"";j+=names[i];j+="\":{\"requests\":";j+=String(e.http[i].requests);
#define H(k) j+=",\"" #k "\":";j+=String(e.http[i].k)
        H(max_wait_read_ms);H(max_parse_ms);H(max_prepare_ms);H(max_send_ms);H(max_close_ms);H(max_total_ms);H(aborts);
#undef H
        j+="}";
    }
    j+="}}";
}
static String diag_json(){
    RuntimeEvidence snapshot;memcpy(&snapshot,(const void*)&retained,sizeof snapshot);
    snapshot.adc_dma_overruns=adc_dma_overruns.load(std::memory_order_relaxed);
    snapshot.adc_flash_interruptions=adc_flash_interruptions.load(std::memory_order_relaxed);
    String j;j.reserve(4600);j="{\"firmware\":\"";j+=VERSION;j+="\",\"sampler\":";
    j+=(sample_alarm>=0?"true":"false");j+=",\"rssi_dbm\":";j+=diag_rssi?String(diag_rssi):String("null");
    j+=",\"previous\":";if(previous_ok)diag_json_part(j,former);else j+="null";
    j+=",\"current\":";diag_json_part(j,snapshot);j+="}";return j;
}
