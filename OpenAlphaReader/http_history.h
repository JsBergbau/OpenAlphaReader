// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include "protocol.h"
#include "measurement.h"
#include "ring.h"
namespace oar {
// Select the time window and downsample without losing the last rows.
struct HistoryRange {size_t start,count,stride;};
inline HistoryRange history_range(const Ring<Record>&ring,uint64_t now,unsigned seconds,bool second){
    if(seconds>86400)seconds=86400;
    size_t start=0;
    while(start<ring.size()&&seconds&&ring.at(start).mono_ms+uint64_t(seconds)*1000<now)++start;
    size_t count=ring.size()-start,stride=(count+479)/480;if(!stride)stride=1;
    if(second&&stride>1&&stride%2)++stride;
    return {start,count,stride};
}
// Emits JSON twice: once for exact Content-Length, then bounded chunks.
// No copy of the ring or full JSON output; core 0 owns and freezes the ring
// for the duration of this synchronous handler.
template<class Emit,class Tick>
bool history_emit(const Ring<Record>&ring,const HistoryRange&range,Emit emit,Tick tick){
    if(!emit("[",1))return false;
    bool comma=false;size_t group=0;
    for(size_t i=range.start;i<ring.size();++i){
        if((i-range.start)%64==0)tick();
        const auto&r=ring.at(i);
        if(i>range.start&&r.seq!=ring.at(i-1).seq)++group;
        if(range.stride>1&&group%range.stride&&i+2<ring.size())continue;
        // The source is bounded signed optical measurements, not arbitrary
        // user-supplied floats. Refuse truncation rather than emit broken JSON.
        char line[96];int n;
        if(r.active)
            n=snprintf(line,sizeof(line),"%s[%llu,%u,%.2f,%.4f,%u]",comma?",":"",
                (unsigned long long)(r.mono_ms/1000),unsigned(r.pump+1),
                double(flow(r.q,r.profile)),double(head(r.h,r.profile)),unsigned(r.sent));
        else
            n=snprintf(line,sizeof(line),"%s[%llu,%u,null,null,%u]",comma?",":"",
                (unsigned long long)(r.mono_ms/1000),unsigned(r.pump+1),unsigned(r.sent));
        if(n<0||size_t(n)>=sizeof(line)||!emit(line,size_t(n)))return false;
        comma=true;
    }
    return emit("]",1);
}
}
