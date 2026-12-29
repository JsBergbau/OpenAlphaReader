// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
#include "../OpenAlphaReader/measurement.h"
#include "../OpenAlphaReader/ring.h"
#include <cassert>
#include <cstdio>
using namespace oar;
int main(){
    Ring<Record> r;assert(r.allocate(5));
    Record pair[2]{};pair[0].seq=pair[1].seq=1;pair[1].pump=1;
    r.push_group(pair,2);assert(r.size()==2&&r.pending_groups()==1&&r.find(1,1));
    r.mark_attempted(1);assert(r.at(0).attempted&&r.at(1).attempted);
    r.mark(1);assert(r.pending_groups()==0);
    pair[0].seq=pair[1].seq=2;r.push_group(pair,2);
    Record one{};one.seq=3;r.push_group(&one,1);
    pair[0].seq=pair[1].seq=4;r.push_group(pair,2);
    assert(r.size()==5&&r.at(0).seq==2&&r.pending_groups()==3&&r.lost==0);
    one.seq=5;r.push_group(&one,1);
    assert(r.at(0).seq==3&&r.size()==4&&r.lost==2&&r.pending_groups()==3);
    assert(r.first_pending()->seq==3&&!r.find(3,1));
    constexpr int64_t anchor=1700000010250LL;
    assert(estimate_timestamp(330,10330,anchor)==1700000000);
    assert(estimate_timestamp(10330,10330,anchor)==1700000010);
    assert(estimate_timestamp(11330,10330,anchor)==1700000011);
    assert(initial_time_wait(true,false,false,10299,300));
    assert(!initial_time_wait(true,false,false,10300,300));
    assert(!initial_time_wait(false,false,false,301,300));
    assert(!initial_time_wait(true,false,true,301,300));
    assert(!initial_time_wait(true,true,false,301,300));
    AdcWatchdog wd;wd.start(0xfffffff0,100);
    assert(wd.healthy(100,100));assert(!wd.healthy(3000,100));
    assert(wd.healthy(3001,101));assert(wd.healthy(6000,101));
    assert(!wd.healthy(6001,101));assert(wd.healthy(6002,0));
    printf("PASS: atomic pump grouping, loss, ACK, time backfill, 10 s first-send deadline, ADC watchdog including rollover; Record %zu bytes\n",sizeof(Record));
}
