// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
#include "../OpenAlphaReader/ntp_policy.h"
#include <cassert>
#include <cstdio>
using namespace oar;
int main(){
    NtpPolicy p;
    using M=NtpMode;using C=NtpChoice;
    assert(p.step(M::AutoFallback,true,true,0,false)==C::Dhcp);
    assert(p.step(M::AutoFallback,true,false,59999,false)==C::None);
    assert(p.step(M::AutoFallback,true,false,60000,false)==C::Fallback);
    assert(p.step(M::AutoFallback,true,false,60001,true)==C::None&&p.synced);
    assert(p.step(M::AutoFallback,true,false,359999,false)==C::None);
    assert(p.step(M::AutoFallback,true,false,360000,false)==C::Dhcp);
    assert(p.step(M::AutoFallback,true,false,361000,true)==C::None);
    assert(p.step(M::AutoFallback,true,false,4020999,false)==C::None);
    assert(p.step(M::AutoFallback,true,false,4021000,false)==C::Fallback);
    assert(p.step(M::AutoFallback,true,false,4021001,false)==C::None);
    assert(p.step(M::AutoFallback,false,true,4100000,false)==C::Fallback);
    assert(p.step(M::AutoFallback,false,false,4159999,false)==C::None);
    assert(p.step(M::AutoFallback,false,false,4160000,false)==C::Fallback);
    assert(p.step(M::AutoFallback,true,true,4161000,false)==C::Dhcp);
    assert(p.step(M::DhcpOnly,false,true,5000000,false)==C::WaitingDhcp);
    assert(p.step(M::DhcpOnly,false,false,6000000,false)==C::None);
    assert(p.step(M::DhcpOnly,true,true,6000001,false)==C::Dhcp);
    assert(p.step(M::DhcpOnly,true,false,9000000,false)==C::None);
    assert(p.step(M::Manual,true,true,9000001,false)==C::Manual);
    assert(p.step(M::Disabled,true,true,9000002,false)==C::Disabled);
    assert(p.step(M::Disabled,true,false,10000000,false)==C::None);
    assert(p.step(M::AutoFallback,true,true,0xfffffff0u,false)==C::Dhcp);
    assert(p.step(M::AutoFallback,true,false,0xfffffff0u+60000u,false)==C::Fallback);
    puts("PASS: all NTP modes, 60s timeout, preferred retry, actual sync events, DHCP changes, millis rollover");
}
