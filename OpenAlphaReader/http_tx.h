// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
#pragma once
#include <stdint.h>
#include <stddef.h>

#ifdef ARDUINO
#define MARK(x) retained.call=x
#else
#define MARK(x) ((void)0)
#endif
namespace oar {
// Limit response writes, not request parsing. No unconditional hardware
// watchdog feed here: the caller supplies the existing ADC-gated function.
enum class HttpTxError:uint8_t { None, Disconnected, Stalled, Deadline, ShortWrite };
inline const char* http_tx_error_name(HttpTxError e){
    switch(e){
    case HttpTxError::None:return "none";
    case HttpTxError::Disconnected:return "disconnected";
    case HttpTxError::Stalled:return "stalled";
    case HttpTxError::Deadline:return "deadline";
    case HttpTxError::ShortWrite:return "short_write";
    }
    return "unknown";
}
struct HttpTx {
    static constexpr uint32_t IDLE_MS=1000, RESPONSE_MS=5000, SOCKET_MS=250;
    static constexpr size_t SLICE=1024;
    bool started=false,failed=false;
    uint32_t first=0,progress=0,aborts=0,max_ms=0;
    HttpTxError last_error=HttpTxError::None;

    // handleClient executes each response synchronously on core 0.
    void reset(){started=false;failed=false;}
    void duration(uint32_t now){
        uint32_t ms=now-first;if(ms>max_ms)max_ms=ms;
    }
    template<class Client,class Clock,class Feed>
    void abort(Client& client,HttpTxError e,Clock clock,Feed feed){
        if(failed)return;
        failed=true;++aborts;last_error=e;duration(clock());
        MARK(8);feed();
        // Arduino-Pico stop() without a nonzero argument waits for ACKs using
        // its much longer default. Don't wait for an unresponsive browser.
        MARK(7);client.stop(1);
        MARK(8);feed();
    }
    template<class Client,class Clock,class Feed,class Pause>
    size_t write(Client& client,const char* data,size_t length,Clock clock,Feed feed,Pause pause){
        if(failed||!length)return 0;
        if(!started){
            started=true;first=progress=clock();
            MARK(1);client.setTimeout(SOCKET_MS);
            MARK(2);client.setSync(false);
        }
        size_t done=0;
        while(done<length){
            const uint32_t now=clock();
            if(uint32_t(now-first)>=RESPONSE_MS){abort(client,HttpTxError::Deadline,clock,feed);break;}
            MARK(3);if(!client.connected()){abort(client,HttpTxError::Disconnected,clock,feed);break;}
            if(uint32_t(now-progress)>=IDLE_MS){abort(client,HttpTxError::Stalled,clock,feed);break;}
            MARK(8);feed();
            MARK(4);int room=client.availableForWrite();
            if(room<=0){MARK(6);pause();continue;}
            size_t n=length-done;
            if(n>SLICE)n=SLICE;
            if(n>size_t(room))n=size_t(room);
            const uint32_t began=clock();MARK(5);size_t sent=client.write(reinterpret_cast<const uint8_t*>(data+done),n);
#ifdef ARDUINO
            MARK(18);retained.bytes+=sent;
            uint32_t dt=clock()-began;if(dt>retained.max_write_ms)retained.max_write_ms=dt;
#else
            (void)began;
#endif
            MARK(8);feed();
            if(sent!=n){
                if(sent<n)done+=sent;
                abort(client,HttpTxError::ShortWrite,clock,feed);break;
            }
            done+=n;progress=clock();duration(progress);
            if(uint32_t(progress-first)>=RESPONSE_MS){
                // Even with continuous partial progress, do not monopolize core 0.
                abort(client,HttpTxError::Deadline,clock,feed);break;
            }
        }
        return done;
    }
};
}

#undef MARK
