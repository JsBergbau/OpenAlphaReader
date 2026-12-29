#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
"""Exercise actual ADC stop/start, flash preflight and snapshot code with a DMA model."""
import os,pathlib,subprocess
root=pathlib.Path(__file__).resolve().parents[1]
s=(root/'OpenAlphaReader/sampling.h').read_text()
body=s[s.index('static uint32_t adc_dma_mask(){'):s.index('void setup1(){')]
buffers=s[s.index('static constexpr unsigned DMA_COUNT='):s.index('static int dch[2]')]
loop=s[s.index('void loop1(){'):]
assert 'time_us_64()+100000' in loop and 'flash_service_core1()){recover_adc' in loop
assert 'receivers[n].input(decode_samples[k]&4095' in loop
assert 'if(block==AdcBlock::Ready)break;' in loop and '++adc_dma_overruns;recover_adc(i,true);return;' in loop
assert 'dma_channel_set_write_addr' not in loop and 'dma_channel_set_trans_count' not in loop
shim=r'''
#include <cassert>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include "../OpenAlphaReader/stability.h"
enum { DMA_SIZE_16=1, DREQ_ADC=2, ADC_FCS_OVER_BITS=4, ADC_FCS_UNDER_BITS=8, DMA_CH0_CTRL_TRIG_EN_BITS=1, ADC_CS_READY_BITS=2 };
static oar::AdcPhase phase; static void adc_set_phase(oar::AdcPhase p){phase=p;}
static oar::ParkState flash_park;
static std::atomic<bool> adc_running{false};
static unsigned adc_abort_failures=0,adc_timeouts=0,adc_flash_interruptions=0;
static uint64_t ticks=0;
static bool stalled=false,adc_on=false,aborted=false;
static unsigned configured=0,started=0,parked=0;
static int dch[2]={2,4};static bool two_sensors=false;
'''
mock=r'''
struct Chan {
    uint32_t al1_ctrl=1;bool busy=false;bool quiet=false;
    uintptr_t base=0,addr=0;
    unsigned ring=0, count=0, left=0, chain=0;
};
struct Abort {void operator=(uint32_t mask);};
struct Irq {
    uint32_t bits=0;void (*on_ack)()=nullptr;
    operator uint32_t() const{return bits;}
    void operator=(uint32_t mask){if(on_ack){auto cb=on_ack;on_ack=nullptr;cb();}bits&=~mask;}
};
struct DMA {Chan ch[8];Abort abort;Irq intr;} dma;static DMA* dma_hw=&dma;
struct ADC{unsigned fcs=0,fifo=0,cs=ADC_CS_READY_BITS,level=0;}adc;static ADC* adc_hw=&adc;
static constexpr uint32_t pair_mask=(1u<<2)|(1u<<4);
static constexpr uint32_t unrelated_irq=1u<<7;
static void (*stop_hook)()=nullptr;
void Abort::operator=(uint32_t mask){
    assert(!adc_on);assert(!(dma.ch[2].al1_ctrl&1)&&!(dma.ch[4].al1_ctrl&1));
    assert(mask==pair_mask);aborted=true;
    if(!stalled)dma.ch[2].busy=dma.ch[4].busy=false;
    if(stop_hook){auto f=stop_hook;stop_hook=nullptr;f();}
}
static void adc_run(bool en){if(en)assert(started&&configured==2);adc_on=en;}
static void hw_clear_bits(uint32_t*p,uint32_t bits){assert(!adc_on);*p&=~bits;}
static uint64_t time_us_64(){return ticks+=10000;}
static bool dma_channel_is_busy(int ch){return dma.ch[ch].busy;}
static void tight_loop_contents(){}
static bool adc_fifo_is_empty(){return adc.level==0;}
static uint16_t adc_fifo_get(){assert(adc.level);--adc.level;return 0;}
static void adc_set_round_robin(unsigned){} static void adc_select_input(unsigned){}
static void adc_set_clkdiv(float){} static void adc_fifo_setup(bool,bool,unsigned,bool,bool){adc.fcs=0;}
struct dma_channel_config{bool write=false,read=true,ring_write=false,quiet=true;unsigned ring=0,chain=0;};
static dma_channel_config dma_channel_get_default_config(int){return{};}
static void channel_config_set_transfer_data_size(dma_channel_config*,int n){assert(n==DMA_SIZE_16);}
static void channel_config_set_read_increment(dma_channel_config*c,bool n){c->read=n;}
static void channel_config_set_write_increment(dma_channel_config*c,bool n){c->write=n;}
static void channel_config_set_ring(dma_channel_config*c,bool write,unsigned bits){c->ring_write=write;c->ring=bits;}
static void channel_config_set_irq_quiet(dma_channel_config*c,bool v){c->quiet=v;}
static void channel_config_set_dreq(dma_channel_config*,int n){assert(n==DREQ_ADC);}
static void channel_config_set_chain_to(dma_channel_config*c,int n){c->chain=n;}
static unsigned dma_encode_transfer_count(unsigned n){return n;}
static void dma_channel_configure(int ch,dma_channel_config*c,uint16_t* p,unsigned*,unsigned n,bool trigger){
    assert(aborted&&!stalled&&!trigger&&adc.cs&ADC_CS_READY_BITS);assert(adc.level==0);
    assert(c->write&&!c->read&&c->ring_write&&c->ring==12&&!c->quiet);
    assert(n==DMA_COUNT&&reinterpret_cast<uintptr_t>(p)%4096==0);
    Chan&d=dma.ch[ch];d={};d.base=d.addr=reinterpret_cast<uintptr_t>(p);
    d.ring=c->ring;d.count=n;d.chain=c->chain;d.quiet=c->quiet;++configured;
}
static void start(int ch){
    auto &d=dma.ch[ch];assert(d.al1_ctrl&1);assert(!d.busy);d.busy=true;d.left=d.count;
    // The hardware reloads count but never the address.
}
static void dma_start_channel_mask(uint32_t mask){assert(configured==2&&mask==(1u<<2));++started;start(2);}
static void transfer(int ch,uint16_t value,unsigned n){
    auto& d=dma.ch[ch];assert(adc_on&&d.busy&&n<=d.left);
    const uintptr_t mask=(uintptr_t(1)<<d.ring)-1;
    while(n--){
        assert(d.addr>=d.base&&d.addr+sizeof(uint16_t)<=d.base+4096);
        *reinterpret_cast<uint16_t*>(d.addr)=value;
        d.addr=(d.addr&~mask)|((d.addr+2)&mask);
        if(!--d.left){d.busy=false;if(!d.quiet)dma.intr.bits|=1u<<ch;start(d.chain);}
    }
}
static void (*barrier_hook)(unsigned)=nullptr;static unsigned barriers=0;
static void __dmb(){++barriers;if(barrier_hook)barrier_hook(barriers);}
static bool flash_park_core1(){
    using oar::Park;
    if(flash_park.get()!=Park::Requested)return false;
    assert(!adc_on&&!dma.ch[2].busy&&!dma.ch[4].busy);
    assert((dma.intr.bits&pair_mask)==0);
    assert(flash_park.transition(Park::Requested,Park::Parked));++parked;
    assert(flash_park.transition(Park::Parked,Park::Release));flash_park.idle();return true;
}
'''
main=r'''
static void fresh(){
    configured=started=0;adc.cs=ADC_CS_READY_BITS;adc.level=0;barrier_hook=nullptr;barriers=0;stalled=false;
    assert(begin_adc());assert(adc_running&&adc_on&&phase==oar::AdcPhase::Wait);
    assert(dma.ch[2].busy&&!dma.ch[4].busy);
}
int main(){
    using oar::Park;
    assert(uintptr_t(samples[0])%4096==0&&uintptr_t(samples[1])%4096==0);
    dma.intr.bits=unrelated_irq;
    dch[0]=dch[1]=-1;
    assert(flash_park.transition(Park::Idle,Park::Requested));assert(flash_service_core1()&&parked==1);
    dch[0]=2;dch[1]=4;
    fresh();assert(dma.intr.bits==unrelated_irq);
    // Normal blocks, alternating channels, no write-address SW re-arm.
    assert(copy_adc_block(0)==AdcBlock::Pending);
    transfer(2,13,DMA_COUNT);assert(copy_adc_block(0)==AdcBlock::Ready);
    for(auto x:decode_samples)assert(x==13);
    assert(dma.intr.bits==unrelated_irq);
    transfer(4,23,DMA_COUNT);transfer(2,99,1);
    assert(decode_samples[0]==13);
    assert(copy_adc_block(1)==AdcBlock::Ready);for(auto x:decode_samples)assert(x==23);
    transfer(2,33,DMA_COUNT-1);assert(copy_adc_block(0)==AdcBlock::Ready);
    assert(decode_samples[0]==99&&decode_samples[1]==33);
    // CPU stalled across 1000 complete pairs. Sticky flags show the gap;
    // simulated hardware never writes a sample beyond the configured block.
    fresh();
    for(unsigned i=0;i<1000;++i){transfer(2,13,DMA_COUNT);transfer(4,13,DMA_COUNT);}
    assert(dma.ch[2].addr==dma.ch[2].base&&dma.ch[4].addr==dma.ch[4].base);
    assert(copy_adc_block(0)==AdcBlock::Overrun);
    // Race between completion test and ACK: partner and original complete
    // again before ACK. The partner flag is preserved and rejects the copy.
    fresh();transfer(2,13,DMA_COUNT);
    dma.intr.on_ack=[](){transfer(4,23,DMA_COUNT);transfer(2,99,DMA_COUNT);};
    assert(copy_adc_block(0)==AdcBlock::Overrun);
    // Race between ACK and copy: original source already being overwritten.
    fresh();transfer(2,13,DMA_COUNT);barriers=0;
    barrier_hook=[](unsigned n){if(n==1){transfer(4,23,DMA_COUNT);transfer(2,99,100);}};
    assert(copy_adc_block(0)==AdcBlock::Overrun);
    // Race at end of copy: conservatively reject even if all reads finished.
    fresh();transfer(2,13,DMA_COUNT);barriers=0;
    barrier_hook=[](unsigned n){if(n==2){transfer(4,23,DMA_COUNT);transfer(2,99,DMA_COUNT);}};
    assert(copy_adc_block(0)==AdcBlock::Overrun);
    fresh();dma.intr.bits|=1u<<4;assert(copy_adc_block(0)==AdcBlock::Overrun);
    fresh();adc.fcs|=ADC_FCS_OVER_BITS;assert(copy_adc_block(0)==AdcBlock::Overrun);
    fresh();adc.fcs|=ADC_FCS_UNDER_BITS;assert(copy_adc_block(0)==AdcBlock::Overrun);
    // Flash park stops ADC and both DMA channels before ACK, and discards a
    // partial dual-Sensor block. Restart after the simulated release.
    two_sensors=true;fresh();transfer(2,17,17);adc.level=3;
    assert(flash_park.transition(Park::Idle,Park::Requested));
    assert(flash_service_core1()&&parked==2&&adc_flash_interruptions==1&&!adc_running);
    assert(!adc_on&&!dma.ch[2].busy&&!dma.ch[4].busy&&adc.level==0);
    fresh();assert(adc_running);
    // A cancelled park still requires restart if DMA has been stopped.
    assert(flash_park.transition(Park::Idle,Park::Requested));
    stop_hook=[](){assert(flash_park.transition(Park::Requested,Park::Idle));};
    assert(flash_service_core1()&&parked==2&&adc_flash_interruptions==2&&!adc_running);
    fresh();
    // Stuck DMA prevents park acknowledgement and restart while busy.
    stalled=true;assert(flash_park.transition(Park::Idle,Park::Requested));
    assert(flash_service_core1()&&parked==2&&flash_park.get()==Park::Idle);
    assert(!adc_running&&!adc_on&&adc_abort_failures==1&&phase==oar::AdcPhase::Fault);
    configured=started=0;assert(!begin_adc()&&!configured&&!started&&adc_abort_failures==2);
    fresh();
    // ADC still converting past deadline also prevents acknowledgement.
    adc.cs=0;assert(flash_park.transition(Park::Idle,Park::Requested));
    assert(flash_service_core1()&&parked==2&&flash_park.get()==Park::Idle);
    assert(!adc_running&&!adc_on&&adc_timeouts==1&&phase==oar::AdcPhase::Fault);
    fresh();assert(adc_running&&phase==oar::AdcPhase::Wait);
    puts("PASS: actual ADC DMA stop/start, 4 KiB aligned hardware rings, 1000 stalled pairs, sticky IRQ/copy races, unrelated IRQ preservation, flash park/cancel and abort/ADC timeout recovery");
}
'''
b=root/'tests/.build';b.mkdir(exist_ok=True)
p=b/'test_dma_recovery.cpp'
p.write_text(shim.replace('#include "../OpenAlphaReader/stability.h"','#include "../../OpenAlphaReader/stability.h"')+buffers+mock+body+main)
exe=b/'test_dma_recovery'
subprocess.run([os.environ.get('CXX','g++'),'-std=c++17','-Wall','-Wextra','-O2',str(p),'-o',str(exe)],check=True)
subprocess.run([str(exe)],check=True)
