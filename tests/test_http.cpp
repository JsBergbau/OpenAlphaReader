// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
#include "../OpenAlphaReader/http_tx.h"
#include "../OpenAlphaReader/http_history.h"
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>
#include <algorithm>
#include <initializer_list>
using namespace oar;
struct Client {
    uint32_t& now;
    bool connected_=true, sync=true, partial=false;
    int room=2048;
    unsigned timeout=0,stops=0,writes=0,write_ms=1,stop_ms=1;
    size_t max_write=0;
    uint32_t drop_at=0;
    std::string data;
    explicit Client(uint32_t&t):now(t){}
    void setTimeout(unsigned t){timeout=t;}
    void setSync(bool s){sync=s;}
    bool connected(){return connected_&&(!drop_at||int32_t(now-drop_at)<0);}
    int availableForWrite(){return room;}
    size_t write(const uint8_t*p,size_t n){
        assert(connected());assert(n<=size_t(room));
        ++writes;now+=write_ms;max_write=std::max(max_write,n);
        if(partial)--n;
        data.append(reinterpret_cast<const char*>(p),n);
        return n;
    }
    void stop(unsigned t){assert(t==1);++stops;connected_=false;now+=stop_ms;}
};
int main(){
    uint32_t now=0,feeds=0;
    auto clock=[&](){return now;};auto feed=[&](){++feeds;};auto pause=[&](){++now;};
    HttpTx tx;
    const std::string payload(20000,'x');
    Client ok(now);ok.room=297;
    assert(tx.write(ok,payload.data(),payload.size(),clock,feed,pause)==payload.size());
    assert(ok.data==payload&&ok.max_write<=297&&ok.timeout==HttpTx::SOCKET_MS&&!ok.sync);
    assert(!tx.failed&&tx.aborts==0&&feeds>=ok.writes*2&&tx.max_ms>0);
    tx.reset();Client stalled(now);stalled.room=0;uint32_t t=now;
    assert(tx.write(stalled,"x",1,clock,feed,pause)==0);
    assert(tx.failed&&tx.last_error==HttpTxError::Stalled&&stalled.stops==1&&now-t==1001);
    // Library may keep calling its write hooks after an error; don't wait again.
    assert(tx.write(stalled,payload.data(),payload.size(),clock,feed,pause)==0);
    assert(stalled.stops==1&&tx.aborts==1);
    tx.reset();Client shortwrite(now);shortwrite.partial=true;
    assert(tx.write(shortwrite,"abcd",4,clock,feed,pause)==3);
    assert(tx.last_error==HttpTxError::ShortWrite&&shortwrite.stops==1&&tx.aborts==2);
    tx.reset();Client drop(now);drop.room=0;drop.drop_at=now+11;
    assert(tx.write(drop,"x",1,clock,feed,pause)==0);
    assert(tx.last_error==HttpTxError::Disconnected&&drop.stops==1);
    tx.reset();Client slow(now);slow.room=4;slow.write_ms=100;
    t=now;assert(tx.write(slow,payload.data(),payload.size(),clock,feed,pause)<payload.size());
    assert(tx.last_error==HttpTxError::Deadline&&now-t==5001);
    tx.reset();Client multi(now);multi.room=512;multi.write_ms=1000;
    assert(tx.write(multi,"head",4,clock,feed,pause)==4);
    assert(tx.write(multi,"body",4,clock,feed,pause)==4);
    now+=3000;
    assert(tx.write(multi,"tail",4,clock,feed,pause)==0);
    assert(tx.last_error==HttpTxError::Deadline&&multi.stops==1);
    tx.reset();now=0xfffffff0;Client wrap(now);wrap.room=0;t=now;
    assert(tx.write(wrap,"a",1,clock,feed,pause)==0);
    assert(tx.last_error==HttpTxError::Stalled&&uint32_t(now-t)==1001);
    tx.reset();Client after(now);
    assert(tx.write(after,"ok",2,clock,feed,pause)==2&&!tx.failed);
    // HTTP callback does not independently feed the hardware watchdog.
    // The existing 3-second ADC gate can still deny it throughout a response.
    tx.reset();Client noadc(now);noadc.room=1;noadc.write_ms=100;
    AdcWatchdog adc;adc.start(now,42);unsigned granted=0,refused=0;
    auto gate=[&](){if(adc.healthy(now,42))++granted;else ++refused;};
    tx.write(noadc,payload.data(),payload.size(),clock,gate,pause);
    assert(granted>0&&refused>0&&tx.last_error==HttpTxError::Deadline);
    // Exact history bytes and Content-Length (two passes), including zero
    // records, negative values, nulls, wrap, downsampling, two sensors.
    Ring<Record> ring;assert(ring.allocate(5000));
    auto render=[&](HistoryRange range){
        size_t length=0;unsigned ticks=0;
        assert(history_emit(ring,range,[&](const char*,size_t len){length+=len;return true;},[&](){++ticks;}));
        std::string body;
        assert(history_emit(ring,range,[&](const char*p,size_t n){body.append(p,n);return true;},[](){}));
        assert(body.size()==length);
        return body;
    };
    assert(render(history_range(ring,0,0,false))=="[]");
    Record r{};r.mono_ms=123000;r.seq=1;r.profile=1;r.active=true;r.q=-65.534f;r.h=3276.7f;r.sent=true;ring.push(r);
    r.seq=2;r.mono_ms=124000;r.active=false;ring.push(r);
    assert(render(history_range(ring,124000,0,false))=="[[123,1,-10.00,1.0000,1],[124,1,null,null,1]]");
    assert(render(history_range(ring,124000,0,true)).size()>2);
    for(unsigned i=3;i<2803;++i){
        Record rows[2]{};
        for(unsigned j=0;j<2;j++){rows[j].seq=i;rows[j].mono_ms=uint64_t(i)*1000;rows[j].pump=j;}
        ring.push_group(rows,2);
    }
    auto range=history_range(ring,2802000,0,true);
    auto body=render(range);
    assert(range.count==ring.size()&&range.stride%2==0);
    assert(body.find("[2802,1,null,null,0],[2802,2,null,null,0]]")!=std::string::npos);
    assert(std::count(body.begin(),body.end(),'[')<=483);
    auto short_range=history_range(ring,2802000,60,true);
    assert(short_range.count==122&&short_range.stride==1);
    auto short_body=render(short_range);assert(short_body.find("[2742,1")!=std::string::npos);
    unsigned calls=0;
    assert(!history_emit(ring,range,[&](const char*,size_t){return ++calls<3;},[](){}));
    assert(calls==3);
    puts("PASS: bounded HTTP sends, short/disconnected/stalled writes, response deadline across calls, rollover, new response, ADC-gated feed; exact history Content-Length and one/two-pump downsampling");
}
