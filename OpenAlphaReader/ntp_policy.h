// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
#pragma once
#include <stdint.h>
namespace oar {
// Values 0/1 and the storage layout are fixed; the remaining values extend them.
enum class NtpMode : uint8_t { Manual=0, AutoFallback=1, DhcpOnly=2, Disabled=3 };
enum class NtpChoice : uint8_t { None, Dhcp, Fallback, Manual, WaitingDhcp, Disabled };
constexpr uint32_t NTP_WAIT_MS=60000, NTP_POLL_MS=3600000, NTP_PREFERRED_RETRY_MS=300000;
inline bool ntp_uses_dhcp(NtpMode m){return m==NtpMode::AutoFallback||m==NtpMode::DhcpOnly;}
inline bool ntp_needs_host(NtpMode m){return m==NtpMode::AutoFallback||m==NtpMode::Manual;}
struct NtpPolicy {
    NtpChoice choice=NtpChoice::None;
    uint32_t started=0,last_sync=0,last_dhcp_attempt=0;
    bool synced=false;
    static bool elapsed(uint32_t now,uint32_t prev,uint32_t interval){return uint32_t(now-prev)>=interval;}
    NtpChoice start(NtpChoice target,uint32_t now){
        choice=target;started=now;synced=false;
        if(target==NtpChoice::Dhcp)last_dhcp_attempt=now;
        return target;
    }
    void reset(){*this=NtpPolicy{};}
    // Called with actual accepted SNTP response events, not "clock presently valid".
    NtpChoice step(NtpMode mode,bool have_dhcp,bool restart,uint32_t now,bool response){
        if(restart||choice==NtpChoice::None){
            if(mode==NtpMode::Disabled)return start(NtpChoice::Disabled,now);
            if(mode==NtpMode::Manual)return start(NtpChoice::Manual,now);
            if(have_dhcp)return start(NtpChoice::Dhcp,now);
            last_dhcp_attempt=now;
            return start(mode==NtpMode::AutoFallback?NtpChoice::Fallback:NtpChoice::WaitingDhcp,now);
        }
        if(response){synced=true;last_sync=now;}
        bool expired=synced?elapsed(now,last_sync,NTP_POLL_MS+NTP_WAIT_MS):elapsed(now,started,NTP_WAIT_MS);
        if(choice==NtpChoice::Dhcp&&mode==NtpMode::AutoFallback&&expired){
            // Begin the retry interval when switching away, even if DHCP had
            // been working for hours before its last poll stopped succeeding.
            last_dhcp_attempt=now;
            return start(NtpChoice::Fallback,now);
        }
        if(choice==NtpChoice::Fallback&&have_dhcp&&elapsed(now,last_dhcp_attempt,NTP_PREFERRED_RETRY_MS))
            return start(NtpChoice::Dhcp,now);
        if((choice==NtpChoice::Fallback||choice==NtpChoice::Manual)&&expired)
            return start(choice,now);
        return NtpChoice::None;
    }
};
}
