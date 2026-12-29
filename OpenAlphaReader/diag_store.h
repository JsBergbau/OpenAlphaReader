// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
#pragma once
#include <stdint.h>
struct FlashEvidence {
    uint32_t offset,generation,stage,non_ff,programmed,first_diff,different,actual_generation;
    uint32_t old_match,config_crc_ok,record_crc_ok,valid,second_equal,second_valid;
    int32_t rc,erase_read_rc,second_rc;
};
static FlashEvidence flash_ev;
struct HttpRouteEvidence {
    uint32_t requests,max_wait_read_ms,max_parse_ms,max_prepare_ms,max_send_ms,max_close_ms,max_total_ms,aborts;
};
struct RuntimeEvidence {
    uint32_t marker,route,call,bytes,max_write_ms,max_loop_ms,min_heap,wifi_losses,mqtt_losses,mqtt_tries,max_connect_ms;
    FlashEvidence flash;
    uint32_t sample_pc,sample_lr,sample_age_ms;
    uint32_t fault_core,pc,lr,sp,cfsr,hfsr,bfar,fault_valid;
    uint32_t adc_dma_overruns,adc_flash_interruptions;
    uint32_t http_cache_hits,http_page_loads,http_read_timeouts,http_waiting_peers,http_close_count;
    HttpRouteEvidence http[4];
};
#ifdef OAR_HOST_TEST
static volatile RuntimeEvidence retained;
#else
static volatile RuntimeEvidence retained __attribute__((section(".uninitialized_data.oar100"),used));
#endif
static void save_evidence(){
    volatile unsigned char *dst=(volatile unsigned char*)&retained.flash;
    auto src=(const unsigned char*)&flash_ev;
    retained.flash.stage=0;
    for(unsigned i=0;i<sizeof flash_ev;i++)
        if(i<offsetof(FlashEvidence,stage)||i>=offsetof(FlashEvidence,stage)+4)dst[i]=src[i];
    retained.flash.stage=flash_ev.stage;
}
