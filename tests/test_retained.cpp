// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
#include "../OpenAlphaReader/retained_history.h"
#include <cassert>
#include <cstdio>
using namespace oar;
int main(){
    Record storage[5]{};
    HistoryCheckpoint h{};
    Ring<Record> r;assert(r.attach(storage,5));
    Record pair[2]{};
    pair[0].seq=pair[1].seq=1;pair[0].source_boot=pair[1].source_boot=10;
    pair[0].mono_ms=pair[1].mono_ms=1000;pair[1].pump=1;
    r.push_group(pair,2);r.mark_attempted(1);r.mark(1);
    pair[0].seq=pair[1].seq=2;pair[0].mono_ms=pair[1].mono_ms=2000;
    pair[0].timestamp=pair[1].timestamp=1700000000;
    r.push_group(pair,2);r.mark_attempted(2);
    Record one{};one.seq=3;one.source_boot=10;one.mono_ms=3000;
    r.push_group(&one,1);
    one.seq=4;one.mono_ms=4000;r.push_group(&one,1);
    assert(r.start_index()==2&&r.size()==4&&r.lost==0);
    uint64_t seq=0,offset=0;
    auto tick=[](){};
    seal_history(h,r,storage,4,5000,44,1,tick);
    auto valid=h;
    auto recover=[&](HistoryCheckpoint& checkpoint,bool regular,uint64_t build,uint32_t slot){
        Ring<Record> out;assert(out.attach(storage,5));
        bool ok=restore_history(checkpoint,out,storage,regular,build,slot,seq,offset,tick);
        assert(checkpoint.magic==0);if(!ok)assert(out.size()==0);
        if(ok){
            assert(out.size()==4&&out.pending_groups()==3&&out.lost==0);
            assert(out.at(0).source_boot==10&&out.at(0).attempted&&!out.at(0).sent);
            assert(out.at(0).timestamp==1700000000&&out.at(1).pump==1&&out.at(3).seq==4);
            assert(seq==4&&offset==6000);
        }
        return ok;
    };
    assert(recover(h,true,44,1));
    assert(!recover(h,true,44,1)); // one shot
    h=valid;assert(!recover(h,false,44,1)); // watchdog/power/update
    h=valid;assert(!recover(h,true,45,1)); // changed build
    h=valid;assert(!recover(h,true,44,0)); // changed slot
    h=valid;h.count=6;assert(!recover(h,true,44,1)); // bounds, before CRC
    h=valid;h.lost=9;assert(!recover(h,true,44,1));
    h=valid;storage[2].id[0]^=1;assert(!recover(h,true,44,1)); // corrupted live row
    storage[2].id[0]^=1;
    h=valid;assert(recover(h,true,44,1));
    // Append after restoration and preserve original source boot IDs.
    h=valid;Ring<Record> out;assert(out.attach(storage,5));
    assert(restore_history(h,out,storage,true,44,1,seq,offset,tick));
    one.seq=++seq;one.source_boot=11;one.mono_ms=offset+1000;out.push_group(&one,1);
    assert(out.at(0).source_boot==10&&out.at(4).source_boot==11);
    seal_history(h,out,storage,seq,8000,44,1,tick);
    Ring<Record> again;assert(again.attach(storage,5));
    assert(restore_history(h,again,storage,true,44,1,seq,offset,tick));
    assert(again.size()==5&&seq==5&&offset==9000&&again.pending_groups()==4);
    printf("PASS: fixed SRAM ring; CRC, wrap, MQTT attempts, one-shot restore, build/slot/reset gating, repeated restart and record provenance (%zu bytes/row)\n",sizeof(Record));
}
