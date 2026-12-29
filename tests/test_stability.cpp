// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
#include "../OpenAlphaReader/stability.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace oar;
int main(){
    ParkState p;assert(p.get()==Park::Idle);
    // Normal request, acknowledgement, release and peer acknowledgement.
    for(int k=0;k<10000;k++){
        assert(p.transition(Park::Idle,Park::Requested));
        assert(!p.transition(Park::Idle,Park::Requested));
        assert(p.transition(Park::Requested,Park::Parked));
        assert(!p.transition(Park::Requested,Park::Idle));
        assert(p.transition(Park::Parked,Park::Release));
        assert(!p.transition(Park::Idle,Park::Requested));
        p.idle();assert(p.get()==Park::Idle);
    }
    // Cancellation before acknowledgement cannot park a peer with a stale request.
    assert(p.transition(Park::Idle,Park::Requested));assert(p.transition(Park::Requested,Park::Idle));
    assert(!p.transition(Park::Requested,Park::Parked));assert(p.get()==Park::Idle);
    // If acknowledgement wins the timeout race, requestor must release instead.
    assert(p.transition(Park::Idle,Park::Requested));assert(p.transition(Park::Requested,Park::Parked));
    assert(!p.transition(Park::Requested,Park::Idle));assert(p.transition(Park::Parked,Park::Release));p.idle();
    for(unsigned ph=1;ph<=unsigned(Phase::HistoryWrite);++ph)for(unsigned ap=0;ap<=unsigned(AdcPhase::Fault);++ap)for(bool stopped:{false,true}){
        auto w=trace_word(Phase(ph),AdcPhase(ap),stopped);assert(trace_valid(w));assert((w&255u)==ph);assert(((w>>8)&127u)==ap);assert(bool(w&0x8000u)==stopped);
    }
    assert(!trace_valid(0)&&!trace_valid(0xffffffffu)&&!trace_valid(TRACE_MAGIC));
    puts("PASS: flash park handshake, timeout cancellation/ack race, no new request before release ACK; trace checkpoint encoding");
}
