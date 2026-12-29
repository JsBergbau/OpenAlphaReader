#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
"""Compile the actual synchronous scheduler with a WiFiServer/HTTP parser shim.
The real TCP FIN and retransmission behavior needs a Pico hardware test."""
from pathlib import Path
import subprocess,os
root=Path(__file__).resolve().parents[1]
src=(root/'OpenAlphaReader/main.cpp').read_text()
body=src[src.index('class BoundedWebServer:'):src.index('static BoundedWebServer web(80);')]
shim=r'''
#include <cassert>
#include <cstdio>
#include <deque>
#include <string>
#include <memory>
#include <cstdint>
#include "http_tx.h"
#include "diag_store.h"
using PGM_P=const char*;
static uint32_t clock_ms=100,closed=0,stopped=0,feeds=0,parsed_count=0,handled=0;
uint32_t millis(){return clock_ms;}
void delay(unsigned n){clock_ms+=n;}
void feed_watchdog(){++feeds;}
struct {uint32_t getFreeHeap(){return 70000;}} rp2040;
enum HTTPClientStatus{HC_NONE,HC_WAIT_READ,HC_WAIT_CLOSE};
constexpr int HTTP_MAX_SEND_WAIT=5000,HTTP_MAX_DATA_WAIT=5000,HTTP_MAX_DATA_AVAILABLE_WAIT=30,CONTENT_LENGTH_NOT_SET=0;
enum ClientFuture{CLIENT_REQUEST_CAN_CONTINUE,CLIENT_REQUEST_IS_HANDLED,CLIENT_MUST_STOP,CLIENT_IS_GIVEN};
struct ClientData{std::string uri;bool ready=true,conn=true,short_write=false;};
struct WiFiClient{
 std::shared_ptr<ClientData> d;
 explicit WiFiClient(std::shared_ptr<ClientData>x):d(x){}
 WiFiClient(WiFiClient&&o):d(std::move(o.d)){}
 ~WiFiClient(){if(d){++closed;clock_ms+=1;}}
 bool connected(){return d&&d->conn;}
 int available(){return d&&d->ready?1:0;}
 void setTimeout(unsigned){}
 void setSync(bool){}
 int availableForWrite(){return 2048;}
 size_t write(const uint8_t*,size_t n){clock_ms+=2;return d->short_write?n-1:n;}
 void stop(unsigned){++stopped;d->conn=false;}
};
struct FakeServer{
 std::deque<std::shared_ptr<ClientData>> pending;
 bool hasClient(){return !pending.empty();}
 bool hasClientData(){for(auto&c:pending)if(c->ready)return true;return false;}
 bool hasMaxPendingClients(){return pending.size()>5;}
 WiFiClient accept(){auto d=pending.front();pending.pop_front();return WiFiClient(d);}
};
class WebServer{
protected:
 WiFiClient*_currentClient=nullptr;
 HTTPClientStatus _currentStatus=HC_NONE;
 unsigned long _statusChange=0;
 int _contentLength=0;
 std::unique_ptr<int> _currentUpload,_currentRaw;
 std::string _currentUri;
 FakeServer server;
 virtual size_t _currentClientWrite(const char*,size_t)=0;
 virtual size_t _currentClientWrite_P(PGM_P,size_t)=0;
 ClientFuture _parseRequest(WiFiClient*c){clock_ms+=3;++parsed_count;_currentUri=c->d->uri;return CLIENT_REQUEST_CAN_CONTINUE;}
 void _handleRequest(){clock_ms+=5;++handled;_currentClientWrite("header",6);_currentClientWrite("body",4);_currentUri="";}
public:
 explicit WebServer(int){}
 virtual void handleClient(){}
 WiFiClient&client(){return *_currentClient;}
 FakeServer&getServer(){return server;}
};
namespace oar {enum class Phase{History,HistoryWrite,HttpWrite,Http};}
oar::Phase current_phase=oar::Phase::Http;
struct PhaseScope{explicit PhaseScope(oar::Phase){}};
static const char* const diag_paths[]={"other","/","/api/state","/api/history"};
'''
main=r'''
int main(){
 BoundedWebServer web(80);
 auto enqueue=[&](const char*path,bool ready=true,bool partial=false){
  auto p=std::make_shared<ClientData>();p->uri=path;p->ready=ready;p->short_write=partial;
  web.getServer().pending.push_back(p);return p;
 };
 enqueue("/");enqueue("/api/state");
 web.handleClient();
 assert(handled==1&&closed==1&&stopped==0&&retained.http_waiting_peers==1);
 web.handleClient();
 assert(handled==2&&closed==2&&stopped==0);
 assert(retained.http[1].requests==1&&retained.http[2].requests==1);
 assert(retained.http[1].max_parse_ms==3&&retained.http[1].max_prepare_ms==5&&retained.http[1].max_close_ms==1);
 assert(retained.http[1].max_send_ms==4&&retained.http[1].max_total_ms==13);
 // Slow request: allow a wait when alone, but no blocking of a ready peer.
 enqueue("/",false);web.handleClient();assert(closed==2);
 enqueue("/api/history");clock_ms+=31;web.handleClient();
 assert(closed==3&&retained.http_read_timeouts==1);
 web.handleClient();assert(handled==3&&closed==4&&retained.http[3].requests==1);
 // Partial write: bounded HttpTx aborts, and next ready request still runs.
 enqueue("/",true,true);enqueue("/api/state");
 web.handleClient();assert(stopped==1&&retained.http[1].aborts==1);
 web.handleClient();assert(handled==5&&closed==6&&retained.http[2].requests==2);
 printf("PASS: actual synchronous HTTP scheduler: immediate client release, queued peers, slow-read eviction, partial write recovery, per-route timings\n");
}
'''
b=root/'tests/.build';b.mkdir(exist_ok=True)
cpp=b/'test_server_generated.cpp';cpp.write_text(shim+body+main)
binary=b/'test_server_generated'
subprocess.run([os.environ.get('CXX','g++'),'-std=c++17','-DOAR_HOST_TEST','-I',str(root/'OpenAlphaReader'),str(cpp),'-o',str(binary)],check=True)
subprocess.run([str(binary)],check=True)
